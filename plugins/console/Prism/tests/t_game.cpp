// Prism GAME page engine test (place tables A/B with Between, Room Size, Magic Trail).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Prism/Source plugins/console/Prism/tests/t_game.cpp
#include "PrismDsp.h"
#include <cstdio>
#include <random>
using namespace prm;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0, PI2 = 6.283185307179586;
struct Rig { Dsp d; float v[kNumParams];
    Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pMix] = 100; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); } };
static double bin (const std::vector<double>& s, double f, int a, int b)
{ double re = 0, im = 0; for (int i = a; i < b; ++i) { re += s[(size_t) i] * std::cos (PI2 * f * i / SR); im += s[(size_t) i] * std::sin (PI2 * f * i / SR); } return 2 * std::sqrt (re * re + im * im) / (b - a); }
int main()
{
    std::mt19937 rng (4); std::normal_distribution<double> nd (0.0, 0.2); double o[8], in8[8];
    // 1. Between 0: B, Size 50 and Trail 0 change nothing (bit for bit)
    {
        Rig a, b; b.set (pBAngle0, 170); b.set (pBLvl1, -20); b.set (pBDistance, 10); bool same = true;
        for (int i = 0; i < 48000; ++i) { const double x = nd (rng); double o2[8]; a.d.process (x, 0.7 * x, o); b.d.process (x, 0.7 * x, o2); if (o[0] != o2[0] || o[1] != o2[1]) same = false; }
        check (same, "Between 0: table B has no effect, bit for bit");
    }
    // 2. Between 100: the lines sit at table B's angles (and the level follows)
    {
        Rig r; r.set (pLines, 4); r.set (pBAngle0, 150); r.set (pBAngle1, -150); r.set (pBAngle2, 90); r.set (pBAngle3, -90); r.set (pBLvl0, -12); r.set (pBetween, 100);
        for (int i = 0; i < 48000; ++i) { in8[0] = nd (rng); for (int c = 1; c < 8; ++c) in8[c] = in8[0]; r.d.processMulti (in8, 8, o); }
        Dsp::View vw; r.d.fillView (vw);
        std::printf("     angles %.1f %.1f %.1f %.1f, level 1 %.1f dB\n", vw.effAngle[0], vw.effAngle[1], vw.effAngle[2], vw.effAngle[3], vw.effLevelDb[0]);
        check (std::abs (vw.effAngle[0] - 150) < 0.5 && std::abs (vw.effAngle[1] + 150) < 0.5 && std::abs (vw.effAngle[2] - 90) < 0.5 && std::abs (vw.effLevelDb[0] + 12) < 0.2, "Between 100: angles and levels are table B's");
        check (std::abs (vw.lineAngle[0] - 150) < 0.5, "the lines are placed there in the room");
    }
    // 3. half way goes the short way round (170 to -170 passes through 180, not 0)
    {
        Rig r; r.set (pBAngle0, -170); r.set (pAngle0, 170); r.set (pBetween, 50);
        for (int i = 0; i < 96000; ++i) { const double x = nd (rng); r.d.process (x, x, o); }
        Dsp::View vw; r.d.fillView (vw);
        check (std::abs (std::abs (vw.effAngle[0]) - 180.0) < 1.0 || std::abs (vw.effAngle[0]) > 170.0, "Between takes the short way round the circle");
    }
    // 4. the move is smooth: no step bigger than the echoes already make
    {
        auto steps = [&] (bool jump)
        {
            std::mt19937 g (4); std::normal_distribution<double> n2 (0.0, 0.2);
            Rig r; r.set (pLines, 4); r.set (pBAngle0, 150); r.set (pBAngle1, -150); r.set (pBAngle2, 120); r.set (pBAngle3, -120); double prev = 0, mx = 0;
            for (int i = 0; i < 48000; ++i) { in8[0] = n2 (g); for (int c = 1; c < 8; ++c) in8[c] = in8[0]; r.d.processMulti (in8, 8, o); }
            if (jump) r.set (pBetween, 100);
            for (int i = 0; i < 48000; ++i) { for (int c = 0; c < 8; ++c) in8[c] = 0; r.d.processMulti (in8, 8, o); mx = std::max (mx, std::abs (o[0] - prev)); prev = o[0]; }
            return mx;
        };
        const double a = steps (false), b = steps (true); std::printf ("     biggest step %.3f without, %.3f with the jump\n", a, b);
        check (b < a * 1.6 + 0.02, "Between jumped 0 to 100 while echoes ring: no click");
    }
    // 5. Room Size scales the delay times
    {
        Rig a, b; a.set (pTime, 400); b.set (pTime, 400); b.set (pSize, 100); a.set (pSize, 0);
        for (int i = 0; i < 4800; ++i) { a.d.process (0, 0, o); b.d.process (0, 0, o); }
        const double ra = a.d.currentDelay (0), rb = b.d.currentDelay (0);
        std::printf ("     delay at Size 0: %.0f ms, at Size 100: %.0f ms\n", ra / SR * 1000, rb / SR * 1000);
        check (std::abs (rb / ra - 4.0) < 0.2, "Size 0 to 100 is 4 times the delay time (half to double)");
    }
    // 6. Magic Trail: rings notes of the scale, for about Trail Length, and only when asked
    {
        Rig r; r.set (pLines, 1); r.set (pMix, 100); r.set (pFeedback, 0); r.set (pTrail, 100); r.set (pTrailLen, 2.0f); r.set (pTime, 100); r.set (pTrailSpin, 0);
        std::vector<double> L; for (int i = 0; i < (int) (SR * 4); ++i) { const double x = i < 200 ? nd (rng) * 3.0 : 0.0; r.d.process (x, x, o); L.push_back (o[0]); }
        const double e1 = bin (L, 1046.5, (int) (0.2 * SR), (int) (0.6 * SR)), eoff = bin (L, 1200.0, (int) (0.2 * SR), (int) (0.6 * SR));
        const double late = bin (L, 1046.5, (int) (3.0 * SR), (int) (3.4 * SR)), early = bin (L, 1046.5, (int) (0.3 * SR), (int) (0.7 * SR));
        std::printf ("     C6 ring %.4f, off-note %.5f, early %.4f late %.6f\n", e1, eoff, early, late);
        check (e1 > 0.003 && e1 > 8.0 * eoff, "the trail rings the first note of the scale (and not a note between)");
        check (late < early * 0.05, "it dies away over the Trail Length (down 26 dB in 3 s at 2 s T60)");
        Rig q; q.set (pTrail, 0); q.set (pMix, 100); bool same = true; Rig z; z.set (pMix, 100);
        for (int i = 0; i < 24000; ++i) { const double x = nd (rng); double o2[8]; q.d.process (x, x, o); z.d.process (x, x, o2); if (o[0] != o2[0]) same = false; }
        check (same, "Trail 0: nothing added");
    }
    // 7. the trail is moderate in level next to the echoes
    {
        Rig a, b; for (Rig* r : { &a, &b }) { r->set (pLines, 2); r->set (pFeedback, 50); r->set (pMix, 50); }
        b.set (pTrail, 60); double ea = 0, eb = 0; std::mt19937 g (2); std::normal_distribution<double> n2 (0.0, 0.2);
        for (int i = 0; i < (int) (SR * 6); ++i) { const double x = (i % 24000) < 2000 ? n2 (g) : 0.0; double o2[8]; a.d.process (x, x, o); b.d.process (x, x, o2); if (i > SR) { ea += o[0] * o[0]; eb += o2[0] * o2[0]; } }
        std::printf ("     trail 60 adds %.1f dB to the output\n", 10 * std::log10 (eb / ea));
        check (10 * std::log10 (eb / ea) > 0.3 && 10 * std::log10 (eb / ea) < 6.0, "Trail 60: audible but not a different mix (0.3 to 6 dB)");
    }
    // 8. FIRE rings the trail with nothing coming in; the notes circle the room
    {
        Rig r; r.set (pLines, 1); r.set (pMix, 100); r.set (pTrail, 0); r.set (pTrailSpin, 90); r.d.setParams (r.v);
        double e0 = 0; for (int i = 0; i < 12000; ++i) { r.d.process (0, 0, o); e0 += o[0] * o[0] + o[1] * o[1]; }
        r.d.command (0); double e1 = 0, e2 = 0; Dsp::View v0, v1;
        for (int i = 0; i < (int) (SR * 1.5); ++i) { r.d.processMulti (in8, 2, o); if (i == 24000) r.d.fillView (v0); e1 += o[0] * o[0] + o[1] * o[1]; }
        for (int i = 0; i < 24000; ++i) { r.d.process (0, 0, o); } r.d.fillView (v1);
        std::printf("     FIRE: energy %.5f (before %.8f); angle moved %.1f deg\n", e1, e0, std::abs (v1.trailAng[0] - v0.trailAng[0]));
        check (e1 > 1e-3 && e0 < 1e-9, "FIRE rings the trail from silence");
        check (std::abs (v1.trailAng[0] - v0.trailAng[0]) > 30.0, "the notes circle at the Spin");
    }
    // 9. 5.1 and 7.1: the trail reaches every speaker, finite
    {
        bool fin = true; double e[8] = {};
        for (int n : { 6, 8 })
        {
            Rig r; r.set (pTrail, 100); r.set (pTrailSpin, 40); r.set (pMix, 100);
            for (int i = 0; i < (int) (SR * 4); ++i) { for (int c = 0; c < 8; ++c) in8[c] = c < n && i < 3000 ? nd (rng) : 0.0; r.d.processMulti (in8, n, o); for (int c = 0; c < 8; ++c) { if (! std::isfinite (o[c])) fin = false; if (n == 8 && i > SR) e[c] += o[c] * o[c]; } }
        }
        bool all = true; for (int c = 0; c < 8; ++c) if (c != 3 && e[c] < 1e-8) all = false;
        check (fin && all, "7.1: finite, the trail circles through every speaker");
    }
    // 10. all presets finite
    {
        bool fin = true; const auto& pr = presets();
        for (const auto& p : pr) { Rig r; for (int i = 0; i < kNumParams; ++i) r.v[i] = kParams[i].def; for (auto& kv : p.values) r.v[kv.first] = kv.second; r.d.setParams (r.v);
            for (int i = 0; i < (int) (SR * 2); ++i) { const double x = i < 4000 ? nd (rng) : 0.0; r.d.process (x, x, o); if (! std::isfinite (o[0])) fin = false; } }
        check (fin, "all presets finite");
    }
    std::printf ("%s (%d failed)\n", fails ? "FAILED" : "all passed", fails); return fails ? 1 : 0;
}
