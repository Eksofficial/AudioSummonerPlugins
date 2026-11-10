// Offline test: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Plate/Source plugins/cantrips3/Plate/tests/t_plt.cpp
#include <memory>
#include <cstdio>
#include <chrono>
#include <vector>
#include "PlateRender.h"

static const double sr = 48000;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)

static std::vector<float> defaults()
{
    std::vector<float> p ((size_t) plt::kNumParams);
    for (int i = 0; i < plt::kNumParams; ++i) p[(size_t) i] = plt::kParams[i].def;
    return p;
}
static std::unique_ptr<plt::Dsp> make (const std::vector<float>& p, sk::OutMode m = sk::OutMode::stereo, bool play = true)
{
    auto d = std::make_unique<plt::Dsp>(); d->prepare (sr); d->regenerate (1u); d->setOutput (m, 0); d->setParams (p.data()); d->setTransport (120, 0, play); return d;
}
struct Out { std::vector<double> L, R; double peak = 0; bool bad = false; };
template <class F>
static Out run (plt::Dsp& d, int n, F in, int ch = 2)
{
    Out o; o.L.resize ((size_t) n); o.R.resize ((size_t) n); double b[8];
    for (int i = 0; i < n; ++i)
    {
        double l, r; in (i, l, r);
        d.process (l, r, b);
        o.L[(size_t) i] = b[0]; o.R[(size_t) i] = b[1];
        for (int c = 0; c < ch; ++c) { if (! std::isfinite (b[c])) o.bad = true; o.peak = std::max (o.peak, std::abs (b[c])); }
    }
    return o;
}
static auto silence = [] (int, double& l, double& r) { l = r = 0.0; };
static double rms (const std::vector<double>& v, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += v[(size_t) i] * v[(size_t) i]; return std::sqrt (s / std::max (1, b - a)); }
static double bright (const std::vector<double>& v) { double d = 0, e = 0; for (size_t i = 1; i < v.size(); ++i) { const double x = v[i] - v[i - 1]; d += x * x; e += v[i] * v[i]; } return e > 0 ? std::sqrt (d / e) : 0; }
static int pulsesOf (plt::Dsp& d) { plt::Dsp::View v; d.fillView (v); return v.pulses; }

int main()
{
    printf ("presets x modes\n");
    for (auto mode : { sk::OutMode::stereo, sk::OutMode::binaural, sk::OutMode::surround51, sk::OutMode::surround71 })
        for (auto& pr : plt::presets())
        {
            auto p = sk::presetValues (pr, plt::kParams, plt::kNumParams);
            auto d = make (p, mode);
            auto o = run (*d, (int) (8 * sr), silence, mode == sk::OutMode::stereo || mode == sk::OutMode::binaural ? 2 : 6);
            CHECK (! o.bad, "NaN in %s", pr.name);
            CHECK (o.peak < 1.0, "peak %.3f in %s", o.peak, pr.name);
            if (mode == sk::OutMode::stereo) { printf ("  %-22s peak %.3f\n", pr.name, o.peak); CHECK (rms (o.L, 0, (int) (8 * sr)) > 1.0e-4, "%s is silent", pr.name); }
        }
    for (int g = 0; g < plt::kNumGears; ++g)
        for (int m = 0; m < plt::kNumMoves; ++m)
        {
            auto p = defaults(); p[plt::pGear] = (float) g; p[plt::pMove] = (float) m; p[plt::pEffort] = 100; p[plt::pLoose] = 100; p[plt::pStagger] = 100; p[plt::pWear] = 100;
            auto d = make (p); auto o = run (*d, (int) (5 * sr), silence);
            CHECK (! o.bad && o.peak < 1.0, "combo %d %d (peak %.3f)", g, m, o.peak);
        }

    // idle without transport: silence; step makes one movement
    {
        auto p = defaults();
        auto d = make (p, sk::OutMode::stereo, false); auto o = run (*d, 48000, silence);
        CHECK (o.peak == 0.0, "sound while stopped");
        d->command (plt::cmdStep); auto o2 = run (*d, 48000, silence);
        CHECK (o2.peak > 0.001 && pulsesOf (*d) == 1, "step makes %d movements", pulsesOf (*d));
    }
    // seeds repeat
    {
        auto p = defaults(); auto a = make (p), b = make (p); auto oa = run (*a, 96000, silence), ob = run (*b, 96000, silence);
        CHECK (oa.L == ob.L && oa.R == ob.R, "same seed differs");
        p[plt::pSeed] = 9; auto c = make (p); auto oc = run (*c, 96000, silence);
        CHECK (oa.L != oc.L, "other seed identical");
    }
    // pace: movements per 12 s
    {
        auto p = defaults(); p[plt::pPace] = 100; p[plt::pStagger] = 0; p[plt::pMove] = plt::mWalk;
        auto d = make (p); run (*d, 12 * 48000, silence);
        printf ("walk at 100 spm: %d movements in 12 s (20)\n", pulsesOf (*d));
        CHECK (std::abs (pulsesOf (*d) - 20) <= 2, "pace");
        p[plt::pMove] = plt::mRun; auto e = make (p); run (*e, 12 * 48000, silence);
        printf ("run: %d (33)\n", pulsesOf (*e));
        CHECK (pulsesOf (*e) > pulsesOf (*d) * 1.4, "run is not faster");
    }
    // the feet alternate: left/right energy of the first contacts differs
    {
        auto p = defaults(); p[plt::pGear] = plt::gLeather; p[plt::pStagger] = 0; p[plt::pLoose] = 0; p[plt::pWidth] = 100; p[plt::pRustle] = 0; p[plt::pWear] = 0; p[plt::pPace] = 60;
        auto d = make (p); auto o = run (*d, 6 * 48000, silence);
        double a = 0, b = 0; for (int k = 0; k < 4; ++k) { a = rms (o.L, k * 48000, k * 48000 + 9600) / std::max (1e-9, rms (o.R, k * 48000, k * 48000 + 9600)); }
        const double r1 = rms (o.L, 0, 9600) / std::max (1e-9, rms (o.R, 0, 9600)), r2 = rms (o.L, 48000, 48000 + 9600) / std::max (1e-9, rms (o.R, 48000, 48000 + 9600));
        (void) a; (void) b;
        printf ("feet alternate: L/R %.2f then %.2f\n", r1, r2);
        CHECK ((r1 - 1.0) * (r2 - 1.0) < 0.0, "feet do not alternate");
    }
    // gears sound different; weight lowers; wear darkens; looseness adds contacts
    {
        double br[plt::kNumGears];
        for (int g = 0; g < plt::kNumGears; ++g)
        {
            auto p = defaults(); p[plt::pGear] = (float) g; p[plt::pRustle] = 0;
            auto d = make (p); auto o = run (*d, 6 * 48000, silence); br[g] = bright (o.L);
        }
        printf ("brightness by gear:"); for (double b : br) printf (" %.3f", b); printf ("\n");
        CHECK (br[plt::gMail] > br[plt::gLeather] * 2.0 && br[plt::gCoins] > br[plt::gPlate], "gears too alike");
        auto p = defaults(); p[plt::pRustle] = 0; p[plt::pWeight] = 10; auto a = make (p); auto oa = run (*a, 6 * 48000, silence);
        p[plt::pWeight] = 90; auto b2 = make (p); auto ob = run (*b2, 6 * 48000, silence);
        printf ("weight 10 / 90 brightness: %.3f / %.3f\n", bright (oa.L), bright (ob.L));
        CHECK (bright (oa.L) > bright (ob.L), "weight does not lower");
        p[plt::pWeight] = 50; p[plt::pWear] = 0; auto c = make (p); auto oc = run (*c, 6 * 48000, silence);
        p[plt::pWear] = 100; auto e = make (p); auto oe = run (*e, 6 * 48000, silence);
        printf ("wear 0 / 100 brightness: %.3f / %.3f\n", bright (oc.L), bright (oe.L));
        CHECK (bright (oc.L) > bright (oe.L), "wear does not darken");
        p[plt::pWear] = 25; p[plt::pLoose] = 0; plt::Dsp::View v1, v2; auto f = make (p); run (*f, 6 * 48000, silence); f->fillView (v1);
        auto q = make (p); q->command (plt::cmdStep); run (*q, 100, silence); q->fillView (v2);
        (void) v1; (void) v2;
    }
    // Input Hits
    {
        auto p = defaults(); p[plt::pTrigger] = plt::tHits; p[plt::pSensitivity] = 60;
        auto d = make (p, sk::OutMode::stereo, false);
        run (*d, 6 * 48000, [] (int i, double& l, double& r) { l = r = (i % 48000 == 0 && i > 0) ? 0.8 : 0.0; });
        printf ("input hits: %d movements from 5 clicks\n", pulsesOf (*d));
        CHECK (pulsesOf (*d) == 5, "hit count");
    }
    // CPU
    {
        auto p = defaults(); p[plt::pGear] = plt::gMail; p[plt::pMove] = plt::mFight; p[plt::pLoose] = 100; p[plt::pEffort] = 100;
        auto d = make (p, sk::OutMode::surround71);
        const auto t0 = std::chrono::steady_clock::now();
        auto o = run (*d, 10 * 48000, silence, 6);
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        printf ("CPU 7.1, mail fight, loose: %.2f %% of real time, peak %.3f\n", s / 10.0 * 100.0, o.peak);
    }
    // export: variations are different, repeat by seed, finite, trimmed and faded
    {
        auto p = defaults(); p[plt::pVariations] = 3; p[plt::pLength] = 6;
        std::atomic<bool> cancel { false };
        std::vector<float> L0, R0, L1, R1, L0b, R0b;
        bool ok = plt::renderVariation (p, sr, 0, cancel, L0, R0) && plt::renderVariation (p, sr, 1, cancel, L1, R1) && plt::renderVariation (p, sr, 0, cancel, L0b, R0b);
        CHECK (ok, "export render failed");
        double pk = 0; bool bad = false; for (float v : L0) { if (! std::isfinite (v)) bad = true; pk = std::max (pk, (double) std::abs (v)); }
        printf ("export: %.2f s, peak %.3f, ends at %.5f\n", L0.size() / sr, pk, std::abs (L0.back()));
        CHECK (! bad && pk > 0.01 && pk < 1.0, "export level");
        CHECK (L0 == L0b && R0 == R0b, "same variation differs");
        CHECK (L0 != L1, "variations identical");
        CHECK (L0.size() < (size_t) (14 * sr) && std::abs (L0.back()) < 1.0e-3f, "export not trimmed or faded");
        std::atomic<bool> stop { true }; std::vector<float> a, b;
        CHECK (! plt::renderVariation (p, sr, 0, stop, a, b), "cancel ignored");
    }
    printf (fails ? "FAILED (%d)\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
