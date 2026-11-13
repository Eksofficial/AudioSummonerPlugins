// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Vessel/Source plugins/alternative/Vessel/tests/t_take.cpp
// Vessel 1.5: the master Remove / Add. 0 changes nothing, left removes (a loud tone drains, debris drains), right adds (the tone fills, the level rises).
#include <cstdio>
#include <cmath>
#include <vector>
#include <random>
#include <memory>
#include "VesselDsp.h"
using namespace vsl;
static const double sr = 48000;
static int fails = 0;
static void check (bool ok, const char* what, double a = 0, double b = 0) { printf ("%s %-60s %.4g %.4g\n", ok ? "ok  " : "FAIL", what, a, b); if (! ok) ++fails; }
static std::vector<float> defaults() { std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; p[pAmount] = 0; return p; }
struct Out { double toneDb = -200, rmsDb = -200; bool bad = false, same = true; };
// pink-ish noise at -30 dBFS plus a 1 kHz tone 12 dB above the noise's level in that band; returns the tone's level and the overall rms
static Out run (std::vector<float> p, bool silenceTest = false, const std::vector<double>* ref = nullptr, std::vector<double>* keep = nullptr)
{
    auto d = std::make_unique<Dsp>(); d->prepare (sr); d->setParams (p.data());
    std::mt19937 g (5); std::uniform_real_distribution<double> u (-1.0, 1.0);
    double b0 = 0, b1 = 0, b2 = 0, o[8]; Out r; double ss = 0, re = 0, im = 0; const int n = (int) (6 * sr), start = (int) (3 * sr);
    for (int i = 0; i < n; ++i)
    {
        const double w = u (g); b0 = 0.99765 * b0 + w * 0.0990460; b1 = 0.96300 * b1 + w * 0.2965164; b2 = 0.57000 * b2 + w * 1.0526913;
        const double pink = (b0 + b1 + b2 + w * 0.1848) * 0.03;
        const double x = silenceTest ? 0.0 : pink + 0.05 * std::sin (6.2831853 * 1000.0 * i / sr);
        d->process (x, x, o);
        if (! std::isfinite (o[0])) r.bad = true;
        if (i >= start)
        {
            ss += o[0] * o[0]; re += o[0] * std::cos (6.2831853 * 1000.0 * i / sr); im += o[0] * std::sin (6.2831853 * 1000.0 * i / sr);
            if (keep) keep->push_back (o[0]);
            if (ref && (size_t) (i - start) < ref->size() && (*ref)[(size_t) (i - start)] != o[0]) r.same = false;
        }
    }
    const double m = n - start;
    r.rmsDb = 20.0 * std::log10 (std::sqrt (ss / m) + 1e-12);
    r.toneDb = 20.0 * std::log10 (2.0 * std::sqrt (re * re + im * im) / m + 1e-12);
    return r;
}
int main()
{
    check (kParams[pTake].def == 0, "Remove / Add defaults to the middle");
    // 0 is bit-identical to the old behaviour (same input, same settings)
    for (int variant = 0; variant < 3; ++variant)
    {
        auto p = defaults();
        if (variant == 1) { p[pAmount] = -40; p[pLoudness] = 30; p[pSquash] = 20; p[pHush] = 15; }
        if (variant == 2) { p[pAmount] = 30; p[pLift] = 1; p[pSizzle] = 10; p[pStorm] = 20; }
        std::vector<double> a, b;
        auto r1 = run (p, false, nullptr, &a); p[pTake] = 0; auto r2 = run (p, false, &a, &b);
        check (r2.same && ! r1.bad, "take = 0 repeats the same output exactly");
    }
    auto base = run (defaults());
    auto rem = defaults(); rem[pTake] = -100; auto R = run (rem);
    auto add = defaults(); add[pTake] = 100; auto A = run (add);
    check (! R.bad && ! A.bad, "finite at both ends");
    check (R.toneDb < base.toneDb - 3.0, "Remove -100: the standing-out tone drains", R.toneDb, base.toneDb);
    check (A.toneDb > base.toneDb + 3.0, "Add +100: the standing-out tone fills", A.toneDb, base.toneDb);
    check (A.rmsDb > base.rmsDb + 1.0, "Add +100: louder overall", A.rmsDb, base.rmsDb);
    // half way is between
    auto h = defaults(); h[pTake] = -50; auto H = run (h);
    check (H.toneDb < base.toneDb - 0.5 && H.toneDb > R.toneDb - 0.01, "Remove -50 is between 0 and -100", H.toneDb);
    // silence stays silent at both ends
    auto sR = run (rem, true), sA = run (add, true);
    check (sR.rmsDb < -100 && sA.rmsDb < -100, "silence stays silent at both ends", sR.rmsDb, sA.rmsDb);
    printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
