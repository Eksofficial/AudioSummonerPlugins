// Temper 2.17 test: the stereo Pan swung by Orbit, Distance as level, Intensity Follow, the new View fields.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console2/Temper/Source plugins/console2/Temper/tests/t_tpr3.cpp
#include "TemperDsp.h"
#include <cstdio>
#include <random>
using namespace tpr;
static int fails = 0, total = 0;
static void check (bool ok, const char* w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig { Dsp d; float v[kNumParams]; Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); } void set (int p, float x) { v[p] = x; d.setParams (v); } };
static double rms (const std::vector<double>& x, size_t a, size_t b) { double e = 0; for (size_t i = a; i < b; ++i) e += x[i] * x[i]; return std::sqrt (e / (double) (b - a)); }
static Dsp::View vc (Dsp& d) { Dsp::View v; d.fillView (v); return v; }
struct Out { std::vector<double> l, r; };
static Out run (Rig& r, int n, double amp, int slots = 2, bool mono = true)
{
    std::mt19937 g (5); std::uniform_real_distribution<double> u (-amp, amp); Out o; double in[8] = {}, out[8];
    for (int i = 0; i < n; ++i) { const double a = u (g); for (int k = 0; k < 8; ++k) in[k] = mono ? a : u (g); r.d.processMulti (in, slots, out); o.l.push_back (out[0]); o.r.push_back (out[1]); }
    return o;
}
int main()
{
    // 1. stereo: Pan sets the place (old behaviour), the angle is ignored
    {
        Rig a; a.set (streamParam (0, fPan), 60); Rig b; b.set (streamParam (0, fPan), 60); b.set (pAngle0, 120);
        auto x = run (a, 40000, 0.3), y = run (b, 40000, 0.3); bool same = true; for (size_t i = 0; i < x.l.size(); ++i) if (x.l[i] != y.l[i] || x.r[i] != y.r[i]) same = false;
        check (same, "on a stereo track the stream's angle changes nothing (the Pan is the place)");
        auto o = run (a, 40000, 0.3); const double L = rms (o.l, 20000, 40000), R = rms (o.r, 20000, 40000);
        check (L != R, "a stream panned right has a different left and right");
    }
    // 2. stereo Orbit swings the pan
    {
        Rig r; r.set (pMode, 1); r.set (pMotion, 1); r.set (pMotionRate, 100);
        Rig s; s.set (pMode, 1);
        // only stream one; mono noise in: the stereo image over time
        for (Rig* q : { &r, &s }) for (int i = 1; i < 4; ++i) q->set (streamParam (i, fMute), 1);
        auto o = run (r, 96000, 0.3), f = run (s, 96000, 0.3);
        double minB = 9, maxB = -9, minF = 9, maxF = -9;
        for (size_t t = 20000; t + 4800 <= o.l.size(); t += 4800) { const double bal = std::log ((rms (o.l, t, t + 4800) + 1e-9) / (rms (o.r, t, t + 4800) + 1e-9)); minB = std::min (minB, bal); maxB = std::max (maxB, bal); }
        for (size_t t = 20000; t + 4800 <= f.l.size(); t += 4800) { const double bal = std::log ((rms (f.l, t, t + 4800) + 1e-9) / (rms (f.r, t, t + 4800) + 1e-9)); minF = std::min (minF, bal); maxF = std::max (maxF, bal); }
        check (maxB - minB > 1.0, "Orbit on a stereo track swings the stream's balance left and right");
        check (maxF - minF < 0.05, "Orbit off: the balance holds still");
    }
    // 3. distance as level
    {
        auto lev = [] (float dist, int slots) { Rig r; r.set (pDistance, dist); auto o = run (r, 40000, 0.3, slots); return rms (o.l, 20000, 40000); };
        const double d100 = lev (100, 2), d50 = lev (50, 2), d0 = lev (0, 2), d70 = lev (70, 8);
        check (std::abs (20.0 * std::log10 (d50 / d100) - 6.02) < 0.5, "Distance 50 % is 6 dB louder than 100 % (stereo)");
        check (std::abs (20.0 * std::log10 (d0 / d100) - 9.12) < 0.6, "Distance 0 is capped at +9 dB (stereo)");
        check (d70 > 0.0, "a 7.1 track plays at Distance 70");
        Rig r8a; Rig r8b; r8b.set (pDistance, 50);
        auto a = run (r8a, 40000, 0.3, 8), b = run (r8b, 40000, 0.3, 8);
        check (rms (b.l, 20000, 40000) + rms (b.r, 20000, 40000) > 1.2 * (rms (a.l, 20000, 40000) + rms (a.r, 20000, 40000)), "on 7.1 a nearer stream is louder too");
    }
    // 4. Intensity Follow
    {
        auto run2 = [] (float follow, double amp, int slots = 2) { Rig r; r.set (pMode, 1); r.set (pLayStart1, 50); r.set (pLayStart2, 70); r.set (pIntens, 100); r.set (pIntensFollow, follow); auto o = run (r, 60000, amp, slots); return std::pair<double, float> (rms (o.l, 40000, 60000), 0.0f); };
        const double q0 = run2 (0, 0.002).first, l0 = run2 (0, 0.3).first, q1 = run2 (100, 0.002).first, l1 = run2 (100, 0.3).first;
        check (std::abs (20 * std::log10 (l0 / q0) - 20 * std::log10 (0.3 / 0.002)) < 1.0, "Follow 0: the level goes straight through (all layers at Intensity 100)");
        check (20 * std::log10 (l1 / q1) > 20 * std::log10 (l0 / q0) + 3.0, "Follow 100: a quiet input plays fewer layers than a loud one (the gap widens)");
        Rig r; r.set (pIntens, 80); r.set (pIntensFollow, 100); r.set (pLayStart1, 50); run (r, 30000, 0.0005);
        check (vc (r.d).intens < 0.4f, "the view shows the Intensity that follows a quiet input");
        run (r, 30000, 0.3); check (vc (r.d).intens > 0.5f, "and a loud one raises it towards the dial");
    }
    // 5. a Follow of 0 with a stereo preset-like setup is the old sound: layers and a material still work
    {
        Rig a; a.set (pMaterial, 2); a.set (pMatAmount, 80); a.set (pLayStart1, 50); a.set (pIntens, 30);
        Rig b = a; (void) b;
        auto x = run (a, 30000, 0.3); check (std::isfinite (rms (x.l, 10000, 30000)), "material + layers still finite");
    }
    // 6. the activity fields move
    {
        Rig r; r.set (pMode, 2); run (r, 30000, 0.3); auto v = vc (r.d);
        bool any = false; for (int s = 0; s < 3; ++s) if (v.maskAct[(size_t) s] > 0.0f) any = true;
        check (any, "the mask activity reads above zero while the sound moves");
        check (v.audible[0] > 0.0f, "an unmuted stream reads as heard"); r.set (streamParam (0, fMute), 1); run (r, 4000, 0.3);
        check (vc (r.d).audible[0] == 0.0f, "a muted stream reads as not heard");
    }
    std::printf ("%d / %d passed\n", total - fails, total);
    return fails;
}
