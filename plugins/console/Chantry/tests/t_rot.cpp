// Chantry Rotate on a stereo track.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Chantry/Source plugins/console/Chantry/tests/t_rot.cpp
#include "ChantryDsp.h"
#include <cstdio>
#include <random>
using namespace chn;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig { Dsp d; float v[kNumParams]; Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pMix] = 100; v[pSpread] = 100; d.setParams (v); } void set (int p, float x) { v[p] = x; d.setParams (v); } };
static void run (Rig& r, int n, double& eL, double& eR, std::vector<double>* keep = nullptr)
{ std::mt19937 g (5); std::normal_distribution<double> nd (0.0, 0.2); double in[8] = {}, o[8]; eL = eR = 0;
  for (int i = 0; i < n; ++i) { in[0] = in[1] = nd (g); r.d.processMulti (in, 2, o); if (i > n / 2) { eL += o[0] * o[0]; eR += o[1] * o[1]; if (keep) { keep->push_back (o[0]); keep->push_back (o[1]); } } } }
int main()
{
    { Rig a, b; b.set (pRotate, 0); std::vector<double> x, y; double l, r; run (a, 48000, l, r, &x); run (b, 48000, l, r, &y); check (x == y, "Rotate 0: bit for bit the same"); }
    { Rig a; a.set (pDensity, 70); double l0, r0; run (a, 96000, l0, r0); check (std::abs (10 * std::log10 (l0 / r0)) < 1.5, "stereo, four lines: balanced at Rotate 0");
      Rig b; b.set (pDensity, 70); b.set (pRotate, 90); double l1, r1; run (b, 96000, l1, r1); check (10 * std::log10 (r1 / l1) > 6.0, "Rotate 90: the wet sound moves to the right");
      Rig c; c.set (pDensity, 70); c.set (pRotate, 270); double l2, r2; run (c, 96000, l2, r2); check (10 * std::log10 (l2 / r2) > 6.0, "Rotate 270: to the left");
      Rig e; e.set (pDensity, 70); e.set (pRotate, 180); double l3, r3; run (e, 96000, l3, r3); check (std::abs (10 * std::log10 (l3 / r3)) < 1.5, "Rotate 180: mirrored, still balanced"); }
    { Rig a; a.set (pRotate, 90); Dsp::View v {}; double l, r; run (a, 48000, l, r); a.d.fillView (v); check (std::abs (v.lineAng[0]) > 45.0f || std::abs (v.lineAng[1]) > 45.0f, "the room picture turns with Rotate"); }
    std::printf ("%s (%d failed)\n", fails ? "FAILED" : "all passed", fails); return fails ? 1 : 0;
}
