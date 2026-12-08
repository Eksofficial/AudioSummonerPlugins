// Vane Orbit Hold test (the Orbit by hand).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Vane/Source plugins/console/Vane/tests/t_hold.cpp
#include "VaneDsp.h"
#include <cstdio>
#include <random>
using namespace vne;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig { Dsp d; float v[kNumParams];
    Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pCut] = 1200; v[pOrbit] = 3; v[pRate] = 60; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); } };
static void run (Rig& r, int n, int ch, std::mt19937& rng)
{ std::normal_distribution<double> nd (0.0, 0.2); double in8[8], o[8]; for (int i = 0; i < n; ++i) { for (int c = 0; c < 8; ++c) in8[c] = nd (rng); r.d.processMulti (in8, ch, o); } }
int main()
{
    std::mt19937 rng (3);
    { // 1. Hold off: the Orbit turns as before (bit for bit against a rig that never knew the new params)
        Rig a, b; b.set (pOrbAngle, 90); bool same = true; std::mt19937 r1 (1), r2 (1); std::normal_distribution<double> nd (0.0, 0.2); double i1[8], i2[8], o1[8], o2[8];
        for (int i = 0; i < 48000; ++i) { for (int c = 0; c < 8; ++c) i1[c] = i2[c] = nd (r1); a.d.processMulti (i1, 6, o1); b.d.processMulti (i2, 6, o2); for (int c = 0; c < 8; ++c) if (o1[c] != o2[c]) same = false; }
        check (same, "Hold off: the angle parameter changes nothing, bit for bit");
    }
    { // 2. Hold on: the bright spot stands at the angle, whatever the Rate
        Rig r; r.set (pOrbHold, 1); r.set (pOrbAngle, 90); run (r, 48000, 6, rng);
        Dsp::View v {}; r.d.fillView (v);
        check (std::abs (v.orbit - 1.5707963f) < 1.0e-3f, "Hold at 90 degrees: the spot is at 90 degrees after a second at 60 rpm");
        run (r, 24000, 6, rng); r.d.fillView (v);
        check (std::abs (v.orbit - 1.5707963f) < 1.0e-3f, "it has not moved");
        r.set (pOrbAngle, -90); run (r, 4800, 6, rng); r.d.fillView (v);
        check (std::abs (v.orbit - 4.712389f) < 1.0e-3f, "Angle -90 puts it at the left (4.71 rad)");
        // the speaker nearest the spot is the brightest
        double best = -1.0; int bi = -1; for (int k = 0; k < 6; ++k) if (k != 3 && v.cutHz[k] > best) { best = v.cutHz[k]; bi = k; }
        check (bi == 0 || bi == 4, "the brightest speaker is on the left side");
    }
    { // 3. Hold on a 7.1 host with Random path and a moved angle: finite, brightest where the spot is
        Rig r; r.set (pPath, 3); r.set (pOrbHold, 1); r.set (pOrbAngle, 180); run (r, 96000, 8, rng);
        Dsp::View v {}; r.d.fillView (v);
        check (v.cutHz[6] > v.cutHz[0] && v.cutHz[7] > v.cutHz[1], "Random path held at 180: the rears open, the fronts close");
    }
    { // 4. Hold off again: it turns from where it stood
        Rig r; r.set (pOrbHold, 1); r.set (pOrbAngle, 90); run (r, 9600, 6, rng); r.set (pOrbHold, 0); run (r, 4800, 6, rng);
        Dsp::View v {}; r.d.fillView (v); check (std::abs (v.orbit - 1.5707963f) > 0.05f, "released: the spot turns on again");
    }
    std::printf ("%s (%d failed)\n", fails ? "FAILED" : "all passed", fails); return fails ? 1 : 0;
}
