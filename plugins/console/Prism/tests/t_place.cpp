// Prism direct placement test: each line's own distance, the placed angle the window draws (also while the Echo Path moves it), the stereo default pan.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Prism/Source plugins/console/Prism/tests/t_place.cpp
#include "PrismDsp.h"
#include <cstdio>
#include <random>
using namespace prm;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig { Dsp d; float v[kNumParams]; Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); } void set (int p, float x) { v[p] = x; d.setParams (v); } };
static std::vector<std::vector<double>> run (Rig& r, int slots, int n, uint32_t seed = 4)
{
    std::mt19937 rng (seed); std::uniform_real_distribution<double> u (-0.3, 0.3); std::vector<std::vector<double>> o (8, std::vector<double> ((size_t) n)); double in[8] = {}, out[8];
    for (int i = 0; i < n; ++i) { const double x = u (rng); for (int k = 0; k < 8; ++k) in[k] = x; r.d.processMulti (in, slots, out); for (int k = 0; k < 8; ++k) o[(size_t) k][(size_t) i] = out[k]; }
    return o;
}
static double rms (const std::vector<double>& x) { double e = 0; for (double v : x) e += v * v; return std::sqrt (e / (double) x.size()); }
int main()
{
    { // 1. default line distance: bit for bit the old sound (all four lines, 5.1, path on)
        Rig a, b; for (Rig* r : { &a, &b }) { r->set (pLines, 4); r->set (pPath, 1); r->set (pMix, 100); }
        b.set (pLDist0, 100); b.set (pLDist2, 100);
        auto x = run (a, 6, 60000), y = run (b, 6, 60000); bool same = true; for (int k = 0; k < 8; ++k) if (x[(size_t) k] != y[(size_t) k]) same = false;
        check (same, "line distance 100 (the default): bit for bit as before");
    }
    { // 2. a line pulled to the middle (distance 0) spreads over every speaker: the rear gets sound where a front line had none
        Rig a, b; for (Rig* r : { &a, &b }) { r->set (pLines, 1); r->set (pAngle0, 0); r->set (pSpread, 0); r->set (pMix, 100); r->set (pWobble, 0); r->set (pFeedback, 0); }
        b.set (pLDist0, 0);
        auto x = run (a, 8, 60000), y = run (b, 8, 60000);
        check (rms (y[6]) > 4.0 * rms (x[6]) + 1.0e-6, "distance 0 puts sound in the rear speakers a front line does not reach");
        check (rms (x[2]) > rms (y[2]), "distance 100 keeps the front line at the centre speaker");
    }
    { // 3. Line distance multiplies the global Distance
        Rig a, b; for (Rig* r : { &a, &b }) { r->set (pLines, 1); r->set (pAngle0, 0); r->set (pSpread, 0); r->set (pMix, 100); r->set (pWobble, 0); r->set (pFeedback, 0); }
        a.set (pDistance, 50); b.set (pDistance, 100); b.set (pLDist0, 50);
        auto x = run (a, 8, 40000), y = run (b, 8, 40000); bool same = true; for (int k = 0; k < 8; ++k) if (std::abs (rms (x[(size_t) k]) - rms (y[(size_t) k])) > 1.0e-9) same = false;
        check (same, "Distance 50 with Line distance 100 equals Distance 100 with Line distance 50");
    }
    { // 4. the view: placed angle stays at the dragged place while the Echo Path moves the line; the live angle moves
        Rig r; r.set (pLines, 1); r.set (pAngle0, 40); r.set (pPath, 1); r.set (pStep, 90); r.set (pTime, 100); r.set (pMix, 100);
        run (r, 6, 100000); Dsp::View v {}; r.d.fillView (v);
        check (std::abs (v.placedAngle[0] - 40.0f) < 0.5f, "placed angle = the angle you set, with Echo Path on");
        float lo = 1e9f, hi = -1e9f; for (int k = 0; k < 40; ++k) { run (r, 6, 3000); r.d.fillView (v); lo = std::min (lo, v.lineAngle[0]); hi = std::max (hi, v.lineAngle[0]); }
        check (hi - lo > 20.0f, "the live angle moves round on top of it");
    }
    { // 5. stereo, nothing moved: one line is centred in the picture (not at -60), two lines mirror
        Rig r; r.set (pLines, 1); run (r, 2, 30000); Dsp::View v {}; r.d.fillView (v);
        check (std::abs (v.placedAngle[0]) < 0.5f && std::abs (v.lineAngle[0]) < 0.5f, "stereo, one line, default angles: the dot is at 0 (centred)");
        Rig q; q.set (pLines, 2); run (q, 2, 30000); q.d.fillView (v);
        check (v.placedAngle[0] < -5.0f && v.placedAngle[1] > 5.0f, "two lines: left and right");
        Rig s; s.set (pLines, 1); s.set (pAngle0, -60); s.set (pAngle1, -21); s.set (pPath, 1); run (s, 2, 30000); s.d.fillView (v);   // 2.26.0: since 2.21.0 a table left at its defaults means the automatic places, so the test moves one more angle
        check (std::abs (v.placedAngle[0] + 60.0f) < 0.5f, "an angle set with a Path on is shown as set");
    }
    { // 6. nobody moved an angle: the default layout mirrors left and right on a stereo track and in a surround room, for 1 to 4 lines
        auto lr = [] (int lines, int slots) { Rig r; r.set (pLines, (float) lines); r.set (pMix, 100); r.set (pFeedback, 0); r.set (pWobble, 0); r.set (pSpread, 100); r.set (pTime, 120);
            auto o = run (r, slots, 240000); double L = 0, R = 0; const int a = 4800; for (int i = a; i < 240000; ++i) { L += o[0][(size_t) i] * o[0][(size_t) i] + o[4][(size_t) i] * o[4][(size_t) i]; R += o[1][(size_t) i] * o[1][(size_t) i] + o[5][(size_t) i] * o[5][(size_t) i]; }
            return 10.0 * std::log10 ((R + 1e-20) / (L + 1e-20)); };
        for (int slots : { 2, 6, 8 }) for (int lines = 1; lines <= 4; ++lines)
        { char w[120]; std::snprintf (w, sizeof w, "default layout, %d line%s on %d channels: left and right within 0.5 dB", lines, lines > 1 ? "s" : "", slots); const double db = lr (lines, slots); std::printf ("     %s %.2f\n", w, db); check (std::abs (db) < 0.5, w); }
        Rig r; r.set (pLines, 1); run (r, 8, 30000); Dsp::View v {}; r.d.fillView (v); check (std::abs (v.placedAngle[0]) < 0.5f && std::abs (v.lineAngle[0]) < 0.5f && std::abs (v.effAngle[0]) < 0.5f, "7.1, one line, default angles: it sits in front (0)");
        Rig q; q.set (pLines, 3); run (q, 8, 30000); q.d.fillView (v); check (std::abs (v.placedAngle[0]) < 0.5f && v.placedAngle[1] < -5.0f && v.placedAngle[2] > 5.0f && std::abs (v.placedAngle[1] + v.placedAngle[2]) < 0.5f, "7.1, three lines: the first in front, the others mirrored");
        Rig m; m.set (pLines, 1); m.set (pAngle0, -60); m.set (pAngle1, -21); run (m, 8, 30000); m.d.fillView (v); check (std::abs (v.placedAngle[0] + 60.0f) < 0.5f, "an angle you set is kept");
    }
    std::printf ("%s (%d failed)\n", fails ? "FAILED" : "all passed", fails); return fails ? 1 : 0;
}
