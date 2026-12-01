// Reckoner House Curve test. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Reckoner/Source plugins/cantrips3/Reckoner/tests/t_conform.cpp
#include "ReckonerConform.h"
#include <cstdio>
#include <random>
using namespace rkn; using namespace rkn::conform;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;

// noise tilted by `tilt` dB per octave (a one-pole low-pass cascade is enough: use a first-order shelf), at a level
static Item noise (double seconds, double lpHz, double level, unsigned seed)
{
    std::mt19937 rng (seed); std::uniform_real_distribution<double> u (-1.0, 1.0); Item it; it.sr = SR; const size_t n = (size_t) (seconds * SR);
    double s1 = 0, s2 = 0; const double k = 1.0 - std::exp (-6.283185307179586 * lpHz / SR);
    for (size_t i = 0; i < n; ++i) { const double x = u (rng); s1 += (x - s1) * k; s2 += (s1 - s2) * k; const double y = (lpHz > 20000 ? x : s2 * 3.0) * level; it.L.push_back ((float) y); it.R.push_back ((float) y); }
    return it;
}
static double dist (const Spectrum& a, const Spectrum& b) { double m = 0, e = 0; for (int i = 0; i < kB; ++i) m += a.db[(size_t) i] - b.db[(size_t) i]; m /= kB; for (int i = 0; i < kB; ++i) { const double d = a.db[(size_t) i] - b.db[(size_t) i] - m; e += d * d; } return std::sqrt (e / kB); }

int main()
{
    float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pCompOn] = 0;
    // 1. the spectrum of a known noise: a low-passed noise is dark; the analyser sees the difference
    {
        auto a = noise (6, 800, 0.1, 1), b = noise (6, 30000, 0.1, 2);
        const auto sa = analyse (a.L, a.R, SR), sb = analyse (b.L, b.R, SR);
        check (sa.valid && sb.valid && sb.db[40] - sa.db[40] > 15.0, "the analyser sees that a low-passed noise has less top end");
    }
    // 2. the batch pulls a bright sound towards a dark reference, and a dark one towards a bright reference
    {
        std::vector<Item> items; items.push_back (noise (6, 1500, 0.1, 1)); items.push_back (noise (6, 30000, 0.1, 2));
        const auto refS = analyse (items[0].L, items[0].R, SR); const auto before = analyse (items[1].L, items[1].R, SR);
        float p[kNumParams]; std::copy (v, v + kNumParams, p); p[pConform] = 1; p[pConformAmt] = 100; p[pMatch] = 1;
        auto rep = processBatch (items, p);
        const auto after = analyse (items[1].L, items[1].R, SR);
        const double d0 = dist (refS, before), d1 = dist (refS, after);
        std::printf ("     spectral distance to the reference: %.1f dB before, %.1f dB after (curve up to %.1f dB)\n", d0, d1, rep[1].maxCurveDb);
        check (d1 < 0.7 * d0 && rep[1].maxCurveDb > 5.0 && rep[1].maxCurveDb <= 8.01, "a bright sound is pulled towards a dark reference (at most 8 dB at any band)");
        const double lr = loudness (items[0].L, items[0].R, SR), lo = loudness (items[1].L, items[1].R, SR);
        std::printf ("     loudness: reference %.1f LUFS, matched %.1f LUFS (gain %.1f dB)\n", lr, lo, rep[1].gainDb);
        check (std::abs (lr - lo) < 0.8, "the loudness follows the reference");
    }
    // 3. the reference itself is only processed; with the house curve off the others are too
    {
        std::vector<Item> items; items.push_back (noise (3, 1500, 0.1, 1)); items.push_back (noise (3, 30000, 0.1, 2));
        const auto orig0 = items[0], orig1 = items[1];
        float p[kNumParams]; std::copy (v, v + kNumParams, p); p[pConform] = 0;
        processBatch (items, p);
        double e0 = 0, e1 = 0; for (size_t i = 100; i + 100 < items[0].L.size(); ++i) { e0 += std::pow (items[0].L[i] - orig0.L[i], 2.0); e1 += std::pow (items[1].L[i] - orig1.L[i], 2.0); }
        check (e0 < 1.0e-6 && e1 < 1.0e-6, "with the house curve off, neutral settings return every sound unchanged (aligned for the latency)");
    }
    // 4. amount 0 changes nothing but the loudness
    {
        std::vector<Item> items; items.push_back (noise (4, 1500, 0.1, 1)); items.push_back (noise (4, 30000, 0.1, 2));
        const auto orig1 = items[1];
        float p[kNumParams]; std::copy (v, v + kNumParams, p); p[pConform] = 1; p[pConformAmt] = 0; p[pMatch] = 0;
        processBatch (items, p);
        double e = 0, r = 0; for (size_t i = 2000; i + 2000 < items[1].L.size(); ++i) { e += std::pow (items[1].L[i] - orig1.L[i], 2.0); r += std::pow (orig1.L[i], 2.0); }
        check (e / r < 1.0e-4, "House Curve amount 0 and no loudness match leave a sound alone");
    }
    // 5. it works on sounds of different lengths and rates, and refuses to blow up on silence and very short sounds
    {
        std::vector<Item> items; items.push_back (noise (3, 1500, 0.1, 1)); Item s; s.sr = 44100.0; s.L.assign (100, 0.0f); s.R.assign (100, 0.0f); items.push_back (s);
        Item z; z.sr = 96000.0; z.L.assign (96000, 0.0f); z.R.assign (96000, 0.0f); items.push_back (z); items.push_back (noise (1, 30000, 0.2, 3));
        float p[kNumParams]; std::copy (v, v + kNumParams, p); p[pConform] = 1; p[pConformAmt] = 100; p[pMatch] = 1;
        auto rep = processBatch (items, p); bool fin = true;
        for (auto& it : items) for (float x : it.L) if (! std::isfinite (x)) fin = false;
        check (fin && rep.size() == 4, "short, silent and odd-rate sounds in a batch are handled");
    }
    // 6. the settings are applied before the matching (an EQ boost is in the reference and in the others)
    {
        std::vector<Item> items; items.push_back (noise (4, 30000, 0.1, 1)); items.push_back (noise (4, 30000, 0.1, 2));
        float p[kNumParams]; std::copy (v, v + kNumParams, p); p[pConform] = 1; p[pConformAmt] = 100; p[pG (4)] = 9; p[pF (4)] = 7500; p[pMatch] = 0;
        processBatch (items, p);
        const auto a = analyse (items[0].L, items[0].R, SR), b = analyse (items[1].L, items[1].R, SR);
        check (dist (a, b) < 2.0, "two equal sounds with the same EQ stay equal");
    }
    std::printf ("%d failed\n", fails);
    return fails ? 1 : 0;
}
