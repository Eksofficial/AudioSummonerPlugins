// Vane GAME page engine test (Occlusion, Fly-by with Doppler).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Vane/Source plugins/console/Vane/tests/t_game.cpp
#include "VaneDsp.h"
#include <cstdio>
#include <random>
using namespace vne;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0, PI2 = 6.283185307179586;
struct Rig { Dsp d; float v[kNumParams];
    Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pCut] = 20000; v[pReso] = 0; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); } };
static double bandE (const std::vector<double>& s, bool hi)
{ sk::Biquad f; if (hi) f.highpass (SR, 6000, 0.7071); else f.lowpass (SR, 400, 0.7071); double e = 0; for (double x : s) { const double y = f.process (x); e += y * y; } return e / std::max<size_t> (1, s.size()); }
// the frequency of a sine, from the zero crossings in a window
static double freqOf (const std::vector<double>& s, int a, int b)
{ int zc = 0; for (int i = a + 1; i < b; ++i) if (s[(size_t) i - 1] < 0 && s[(size_t) i] >= 0) ++zc; return zc * SR / (b - a); }
int main()
{
    std::mt19937 rng (6); std::normal_distribution<double> nd (0.0, 0.2); double in8[8], o[8];
    // 1. Occlusion 0 with the other settings moved: unchanged (the 42 old presets compare bit for bit in rend)
    {
        Rig a, b; b.set (pOccSide, -90); b.set (pOccWidth, 300); b.set (pOccLeak, 0); b.set (pFlyDist, 2); bool same = true;
        for (int i = 0; i < 24000; ++i) { for (int c = 0; c < 8; ++c) in8[c] = nd (rng); double o2[8]; a.d.processMulti (in8, 6, o); b.d.processMulti (in8, 6, o2); for (int c = 0; c < 8; ++c) if (o[c] != o2[c]) same = false; }
        check (same, "Occlusion 0, Fly-by off: nothing changes, bit for bit");
    }
    // 2. Occlusion: the wall on the right dulls R and Rs and not L and Ls; the lows stay
    {
        Rig r; r.set (pOcc, 100); r.set (pOccSide, 90); r.set (pOccWidth, 140); r.set (pOccLeak, 10);
        std::vector<double> ch[8];
        for (int i = 0; i < 96000; ++i) { for (int c = 0; c < 8; ++c) in8[c] = nd (rng); r.d.processMulti (in8, 6, o); if (i > 24000) for (int c = 0; c < 6; ++c) ch[c].push_back (o[c]); }
        const double hiL = bandE (ch[0], true), hiR = bandE (ch[1], true), hiLs = bandE (ch[4], true), hiRs = bandE (ch[5], true), hiC = bandE (ch[2], true);
        const double loL = bandE (ch[0], false), loR = bandE (ch[1], false);
        std::printf ("     highs: L %.1f R %.1f Ls %.1f Rs %.1f C %.1f dB; lows L %.1f R %.1f dB\n", 10 * std::log10 (hiL), 10 * std::log10 (hiR), 10 * std::log10 (hiLs), 10 * std::log10 (hiRs), 10 * std::log10 (hiC), 10 * std::log10 (loL), 10 * std::log10 (loR));
        check (10 * std::log10 (hiL / hiR) > 12.0 && 10 * std::log10 (hiLs / hiRs) > 12.0, "the speakers on the wall side lose 12 dB or more of the highs");
        check (std::abs (10 * std::log10 (loL / loR)) < 3.0, "the lows stay within 3 dB (a wall dulls, it does not mute)");
        check (std::abs (10 * std::log10 (hiC / hiL)) < 1.0, "a speaker outside the wall's arc is untouched");
    }
    // 3. Leak: more leak, more highs get through
    {
        auto hi = [&] (float leak) { Rig r; r.set (pOcc, 100); r.set (pOccLeak, leak); std::vector<double> ch; std::mt19937 g (1); std::normal_distribution<double> n (0.0, 0.2);
            for (int i = 0; i < 72000; ++i) { for (int c = 0; c < 8; ++c) in8[c] = n (g); r.d.processMulti (in8, 2, o); if (i > 24000) ch.push_back (o[1]); } return 10 * std::log10 (bandE (ch, true)); };
        const double a = hi (0), b = hi (40); std::printf ("     R highs: leak 0 %.1f dB, leak 40 %.1f dB\n", a, b);
        check (b > a + 8.0, "Leak 40 lets the highs through (8 dB or more over Leak 0)");
    }
    // 4. the wall moves smoothly when the side changes (no click)
    {
        Rig r; r.set (pOcc, 100); double prev = 0, mx = 0, base = 0;
        for (int pass = 0; pass < 2; ++pass)
        {
            Rig q; q.set (pOcc, 100); prev = 0; mx = 0;
            for (int i = 0; i < 96000; ++i) { if (pass == 1 && i == 48000) q.set (pOccSide, -90); const double x = 0.3 * std::sin (PI2 * 500 * i / SR); for (int c = 0; c < 8; ++c) in8[c] = x; q.d.processMulti (in8, 2, o); if (i > 24000) { mx = std::max (mx, std::abs (o[0] - prev)); } prev = o[0]; }
            if (pass == 0) base = mx;
        }
        std::printf ("     biggest step %.4f without, %.4f with the wall swung round\n", base, mx);
        check (mx < base * 1.5 + 0.01, "swinging the wall from right to left: no click");
    }
    // 5. Fly-by: FIRE starts a pass: angle sweeps from -70 to +70, the level peaks mid-way
    {
        Rig r; r.set (pFly, 1); r.set (pFlyTime, 2.0f); r.set (pFlyDopp, 0); r.d.command (1);
        std::vector<double> L, R; double mxA = 0;
        std::vector<float> ang, gn;
        for (int i = 0; i < (int) (SR * 2.5); ++i) { const double x = 0.3 * std::sin (PI2 * 300 * i / SR); for (int c = 0; c < 8; ++c) in8[c] = x; r.d.processMulti (in8, 2, o); L.push_back (o[0]); R.push_back (o[1]);
            if (i % 4800 == 0) { Dsp::View v; r.d.fillView (v); ang.push_back (v.flyAngle); gn.push_back (v.flyGain); } (void) mxA; }
        std::printf ("     angle %.0f -> %.0f, gain at start %.2f, middle %.2f\n", ang[1], ang[ang.size() * 3 / 5], gn[1], gn[gn.size() * 2 / 5]);
        check (ang[1] < -40 && ang[(size_t) (ang.size() * 0.7)] > 20, "the source sweeps from the left, through the front, to the right");
        auto rms = [&] (const std::vector<double>& s, double t0, double t1) { double e = 0; int n = 0; for (int i = (int) (t0 * SR); i < (int) (t1 * SR); ++i) { e += s[(size_t) i] * s[(size_t) i]; ++n; } return std::sqrt (e / n); };
        const double lEarly = rms (L, 0.15, 0.35), rEarly = rms (R, 0.15, 0.35), lLate = rms (L, 1.65, 1.85), rLate = rms (R, 1.65, 1.85), mid = rms (L, 0.95, 1.05) + rms (R, 0.95, 1.05);
        std::printf ("     early L %.3f R %.3f, late L %.3f R %.3f, middle (L+R) %.3f\n", lEarly, rEarly, lLate, rLate, mid);
        check (lEarly > 3.0 * rEarly && rLate > 3.0 * lLate, "it is on the left first, then on the right");
        check (mid > (lEarly + rEarly) * 1.5, "it is loudest as it passes (distance)");
        const double after = rms (L, 2.3, 2.5), ref = 0.3 / std::sqrt (2.0); std::printf ("     after the pass L %.3f (dry %.3f)\n", after, ref);
        check (std::abs (after / ref - 1.0) < 0.12, "after the flight the sound is the plain sound again");
    }
    // 6. Doppler: up in pitch coming, down going; none at Doppler 0
    {
        auto pitches = [&] (float dopp, double& a, double& b)
        {
            Rig r; r.set (pFly, 1); r.set (pFlyTime, 3.0f); r.set (pFlyDopp, dopp); r.set (pFlyDist, 8); r.d.command (1); std::vector<double> L;
            for (int i = 0; i < (int) (SR * 3.2); ++i) { const double x = 0.3 * std::sin (PI2 * 1000 * i / SR); for (int c = 0; c < 8; ++c) in8[c] = x; r.d.processMulti (in8, 2, o); L.push_back (o[0] + o[1]); }
            a = freqOf (L, (int) (0.3 * SR), (int) (0.8 * SR)); b = freqOf (L, (int) (2.2 * SR), (int) (2.7 * SR));
        };
        double a, b; pitches (100, a, b); std::printf ("     Doppler 100: %.1f Hz approaching, %.1f Hz leaving\n", a, b);
        check (a > 1000.0 * 1.015 && b < 1000.0 * 0.985, "Doppler 100: pitch is up coming and down going (1.5 % or more)");
        double c, e; pitches (0, c, e); check (std::abs (c - 1000) < 8 && std::abs (e - 1000) < 8, "Doppler 0: no pitch change");
    }
    // 7. manual position: Auto off, Position sets where it is; the export hook
    {
        Rig r; r.set (pFly, 1); r.set (pFlyAuto, 0); r.set (pFlyPos, 100); for (int i = 0; i < 48000; ++i) { for (int c = 0; c < 8; ++c) in8[c] = 0.2 * nd (rng); r.d.processMulti (in8, 2, o); }
        Dsp::View v; r.d.fillView (v); check (v.flyAngle > 60.0f && v.flyOn > 0.9f, "Auto off: Fly Position 100 places it at the far right");
        Rig q; q.d.setFlyPosition (0.5, true); for (int i = 0; i < 24000; ++i) { for (int c = 0; c < 8; ++c) in8[c] = 0.2 * nd (rng); q.d.processMulti (in8, 2, o); } q.d.fillView (v);
        check (std::abs (v.flyAngle) < 3.0f, "setFlyPosition (the export) places it by hand");
    }
    // 8. 5.1 and 7.1: finite, the pass reaches the rear
    {
        bool fin = true; double e[8] = {};
        for (int n : { 6, 8 }) { Rig r; r.set (pFly, 1); r.set (pFlyTime, 2.0f); r.set (pFlyAxis, 180); r.set (pOcc, 60); r.d.command (1);
            for (int i = 0; i < (int) (SR * 2.5); ++i) { for (int c = 0; c < 8; ++c) in8[c] = c < n ? nd (rng) : 0.0; r.d.processMulti (in8, n, o); for (int c = 0; c < 8; ++c) { if (! std::isfinite (o[c])) fin = false; if (n == 8) e[c] += o[c] * o[c]; } } }
        check (fin && e[6] > 0.01 && e[7] > 0.01, "7.1: finite, a pass behind you sounds in the rear speakers");
    }
    {
        bool fin = true; const auto& pr = presets();
        for (const auto& p : pr) { Rig r; for (int i = 0; i < kNumParams; ++i) r.v[i] = kParams[i].def; for (auto& kv : p.values) r.v[kv.first] = kv.second; r.d.setParams (r.v); r.d.command (1);
            for (int i = 0; i < (int) (SR * 1.5); ++i) { const double x = nd (rng); for (int c = 0; c < 8; ++c) in8[c] = x; r.d.processMulti (in8, 6, o); for (int c = 0; c < 8; ++c) if (! std::isfinite (o[c])) fin = false; } }
        check (fin, "all presets finite");
    }
    std::printf ("%s (%d failed)\n", fails ? "FAILED" : "all passed", fails); return fails ? 1 : 0;
}
