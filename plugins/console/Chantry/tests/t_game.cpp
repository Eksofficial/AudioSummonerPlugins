// Chantry GAME page engine test (Crowd, Menace).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Chantry/Source plugins/console/Chantry/tests/t_game.cpp
#include "ChantryDsp.h"
#include <cstdio>
#include <functional>
#include <random>
using namespace chn;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0, PI2 = 6.283185307179586;
struct Rig { Dsp d; float v[kNumParams];
    Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pMix] = 100; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); } };
static double bandE (const std::vector<double>& s, double f0, double f1)
{ sk::Biquad hp, lp; hp.highpass (SR, f0, 0.7071); lp.lowpass (SR, f1, 0.7071); double e = 0; for (double x : s) { const double y = lp.process (lp.process (hp.process (hp.process (x)))); e += y * y; } return e / std::max<size_t> (1, s.size()); }
static double dB (double x) { return 10 * std::log10 (std::max (1e-14, x)); }
// render the crowd alone: the lines off (Density 0 to 5 with Mix wet), the input noise
static std::vector<double> crowd (const std::function<void (Rig&)>& setup, int n = 2, int slot = 0)
{
    Rig r; r.set (pDensity, 0); r.set (pFeedback, 0); r.set (pModDepth, 0); for (int k = 0; k < 16; ++k) r.set (pLvl0 + k, -24); setup (r); std::mt19937 g (3); std::normal_distribution<double> nd (0.0, 0.2); std::vector<double> L; double in8[8], o[8];
    for (int i = 0; i < (int) (SR * 3); ++i) { for (int c = 0; c < 8; ++c) in8[c] = c < n ? nd (g) : 0.0; r.d.processMulti (in8, n, o); if (i > SR) L.push_back (o[slot]); }
    return L;
}
int main()
{
    std::mt19937 rng (6); std::normal_distribution<double> nd (0.0, 0.2); double in8[8], o[8];
    // 1. Crowd 0: nothing changes, bit for bit (the 38 old presets are compared in rend)
    {
        Rig a, b; b.set (pCrowdType, 3); b.set (pMenace, 100); b.set (pCrowdLvl, 6); bool same = true;
        for (int i = 0; i < 48000; ++i) { const double x = nd (rng); double o2[8]; a.d.process (x, 0.8 * x, o); b.d.process (x, 0.8 * x, o2); if (o[0] != o2[0] || o[1] != o2[1]) same = false; }
        check (same, "Crowd 0: the other crowd settings do nothing, bit for bit");
    }
    // 2. the crowd adds a wet sound, and 16 voices are not much louder than 4 (normalised)
    {
        const auto off = crowd ([] (Rig& r) { r.set (pMix, 100); r.set (pCrowd, 0); });
        const auto c4 = crowd ([] (Rig& r) { r.set (pCrowd, 4); r.set (pMix, 100); });
        const auto c16 = crowd ([] (Rig& r) { r.set (pCrowd, 16); r.set (pMix, 100); });
        const double e0 = dB (bandE (off, 20, 20000)), e4 = dB (bandE (c4, 20, 20000)), e16 = dB (bandE (c16, 20, 20000));
        std::printf ("     wet level: off %.1f dB, 4 voices %.1f dB, 16 voices %.1f dB\n", e0, e4, e16);
        check (e4 > e0 + 3.0, "4 voices add to the wet sound");
        check (std::abs (e16 - e4) < 4.0, "16 voices stay within 4 dB of 4 (kept even)");
    }
    // 3. the types: Whispers are thin (no lows), Horde is low and dark, Swarm is high
    {
        auto typeE = [&] (int t, double f0, double f1) { auto c = crowd ([t] (Rig& r) { r.set (pCrowd, 8); r.set (pCrowdType, (float) t); r.set (pMix, 100); }); return dB (bandE (c, f0, f1)); };
        const double wLo = typeE (0, 40, 300), wHi = typeE (0, 2000, 8000), hLo = typeE (2, 40, 300), hHi = typeE (2, 4000, 12000), sHi = typeE (3, 4000, 12000), sLo = typeE (3, 40, 300);
        std::printf ("     Whispers lows %.1f highs %.1f; Horde lows %.1f top %.1f; Swarm lows %.1f top %.1f\n", wLo, wHi, hLo, hHi, sLo, sHi);
        check (wLo < hLo - 6.0 && sLo < hLo - 10.0, "Horde has the lows; Whispers and Swarm are thin underneath (6 and 10 dB)");
        check (wHi > wLo + 8.0 && sHi > sLo + 12.0, "Whispers and Swarm sit up high");
        check (hHi < sHi - 2.0, "Horde is darker than the Swarm up top");
    }
    // 4. Menace: the Horde gets grittier (the third harmonic of a pure tone rises)
    {
        auto h3 = [&] (float men)
        {
            Rig r; r.set (pDensity, 0); for (int k = 0; k < 16; ++k) r.set (pLvl0 + k, -24); r.set (pCrowd, 1); r.set (pCrowdType, 2); r.set (pCrowdLvl, -18); r.set (pMenace, men); r.set (pMix, 100); r.set (pCrowdScatter, 0); r.set (pCrowdDetune, 0);
            std::vector<double> L; double o2[8];
            for (int i = 0; i < (int) (SR * 3); ++i) { const double x = 0.25 * std::sin (PI2 * 220 * i / SR); for (int c = 0; c < 8; ++c) in8[c] = x; r.d.processMulti (in8, 2, o2); if (i > SR) L.push_back (o2[0]); }
            auto bin = [&] (double f) { double re = 0, im = 0; for (size_t i = 0; i < L.size(); ++i) { re += L[i] * std::cos (PI2 * f * (double) i / SR); im += L[i] * std::sin (PI2 * f * (double) i / SR); } return 2 * std::sqrt (re * re + im * im) / (double) L.size(); };
            return 20 * std::log10 (bin (660) / bin (220));
        };
        const double a = h3 (0), b = h3 (100); std::printf ("     Horde on a 220 Hz tone: 3rd harmonic %.1f dB under the tone at Menace 0, %.1f at 100\n", a, b);
        check (b > a + 12.0, "Menace 100: the third harmonic is 12 dB or more higher (grit)");
    }
    // 5. the voices fade in one at a time (no click when Crowd jumps)
    {
        auto maxStep = [&] (bool jump)
        {
            Rig r; r.set (pDensity, 0); r.set (pMix, 100); double prev = 0, mx = 0; std::mt19937 g (2); std::normal_distribution<double> n2 (0.0, 0.2);
            for (int i = 0; i < 96000; ++i) { if (jump && i == 24000) r.set (pCrowd, 16); const double x = 0.3 * std::sin (PI2 * 300 * i / SR) + 0.0 * n2 (g); r.d.process (x, x, o); if (i > 20000) { mx = std::max (mx, std::abs (o[0] - prev)); } prev = o[0]; }
            return mx;
        };
        const double a = maxStep (false), b = maxStep (true); std::printf ("     biggest step %.3f without, %.3f with the crowd jumped to 16\n", a, b);
        check (b < a * 2.0 + 0.05, "Crowd 0 to 16 at once: no click");
    }
    // 6. 5.1 and 7.1: every speaker (not the LFE) hears the crowd; finite
    {
        bool fin = true; double e[8] = {};
        for (int n : { 6, 8 }) { Rig r; r.set (pDensity, 0); r.set (pCrowd, 12); r.set (pMix, 100); r.set (pSpread, 100);
            for (int i = 0; i < (int) (SR * 3); ++i) { for (int c = 0; c < 8; ++c) in8[c] = c < n ? nd (rng) : 0.0; r.d.processMulti (in8, n, o); for (int c = 0; c < 8; ++c) { if (! std::isfinite (o[c])) fin = false; if (n == 8 && i > SR) e[c] += (o[c] - in8[c] * 0.0) * (o[c]); } } }
        bool all = true; for (int c = 0; c < 8; ++c) if (c != 3 && e[c] < 1e-4) all = false;
        check (fin && all, "7.1: finite, the crowd is in every speaker");
    }
    {
        bool fin = true; const auto& pr = presets();
        for (const auto& p : pr) { Rig r; for (int i = 0; i < kNumParams; ++i) r.v[i] = kParams[i].def; for (auto& kv : p.values) r.v[kv.first] = kv.second; r.d.setParams (r.v);
            for (int i = 0; i < (int) (SR * 1.5); ++i) { const double x = nd (rng); r.d.process (x, x, o); if (! std::isfinite (o[0])) fin = false; } }
        check (fin, "all presets finite");
    }
    std::printf ("%s (%d failed)\n", fails ? "FAILED" : "all passed", fails); return fails ? 1 : 0;
}
