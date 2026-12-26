// Offline test of the noise engine (SpiritNoise.h): levels of each family and colour, seeds, rates, width, the resonance band.
#include "SpiritNoise.h"
#include "CabalParams.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>
using namespace cnc;
struct Out { double peak = 0, rms = 0, side = 0, ms = 0; bool bad = false; std::vector<float> l; };
static Out run (double sr, const float (&d)[kDials], int family, std::uint32_t seed, double secs = 3.0, bool strike = false)
{
    SpiritNoise s; s.prepare (sr, 2); NoteInfo n; s.start (n, nullptr, seed); Out o; float L[kBlock], R[kBlock], hz[kBlock]; for (auto& h : hz) h = 261.63f;
    const int blocks = (int) (secs * sr / kBlock); const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < blocks; ++i)
    {
        SpiritBlock b; b.pitchHz = hz; for (int k = 0; k < kDials; ++k) b.dial[k] = d[k]; b.opt[0] = (float) family; b.outL = L; b.outR = R; if (strike && i % 200 == 100) { b.strikeAt = 3; b.strikeVel = 1; }
        s.render (b);
        for (int k = 0; k < kBlock; ++k) { if (! std::isfinite (L[k]) || ! std::isfinite (R[k])) o.bad = true; o.peak = std::max (o.peak, (double) std::fabs (L[k])); o.rms += L[k] * L[k]; o.side += std::fabs (L[k] - R[k]); o.l.push_back (L[k]); }
    }
    o.ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count(); o.rms = std::sqrt (o.rms / std::max ((size_t) 1, o.l.size())); return o;
}
static double db (double x) { return 20 * std::log10 (x + 1e-9); }
int main()
{
    int fails = 0; auto check = [&] (bool ok, const char* what) { if (! ok) { ++fails; std::printf ("FAIL %s\n", what); } };
    float def[kDials]; for (int k = 0; k < kDials; ++k) def[k] = kDial[eNoise][k].def;
    static const char* const fam[] = { "Colours", "Tape", "Vinyl", "Space" };
    for (int f = 0; f < 4; ++f)
    {
        std::printf ("  %-8s", fam[f]);
        for (float colour : { 0.0f, 33.0f, 66.0f, 100.0f }) { float d[kDials]; for (int k = 0; k < kDials; ++k) d[k] = def[k]; d[0] = colour; const auto o = run (48000, d, f, 5); check (! o.bad && o.rms > 0.02 && o.rms < 0.5 && o.peak < 2.5, "level"); std::printf ("  colour %3.0f: rms %.1f dB peak %.2f", colour, db (o.rms), o.peak); }
        std::printf ("\n");
    }
    for (double sr : { 22050.0, 44100.0, 48000.0, 96000.0 }) for (int f = 0; f < 4; ++f)
    {
        float hi[kDials], lo[kDials]; for (int k = 0; k < kDials; ++k) { hi[k] = kDial[eNoise][k].hi; lo[k] = kDial[eNoise][k].lo; }
        const auto a = run (sr, def, f, 5), h = run (sr, hi, f, 5, 3.0, true), l = run (sr, lo, f, 5);
        check (! a.bad && ! h.bad && ! l.bad && h.peak <= 4.0 && l.peak <= 4.0, "extremes");
        if (sr >= 44100) std::printf ("  %6.0f Hz %-8s default %.1f dB, all up %.1f dB peak %.2f, %.2f %% of a core\n", sr, fam[f], db (a.rms), db (h.rms), h.peak, a.ms / 30.0);
    }
    for (int f = 0; f < 4; ++f) { check (run (48000, def, f, 9).l == run (48000, def, f, 9).l, "seed repeats"); check (run (48000, def, f, 9).l != run (48000, def, f, 10).l, "seeds differ"); }
    float d[kDials]; for (int k = 0; k < kDials; ++k) d[k] = def[k]; d[5] = 0; for (int f = 0; f < 4; ++f) check (run (48000, d, f, 3).side < 1e-3, "width 0 is mono"); d[5] = 100; check (run (48000, d, 0, 3).side > 100, "width 100");
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails); return fails != 0;
}
