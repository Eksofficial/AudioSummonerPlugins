// Offline test for the 1.4 cinematic overrides: decayMult, brightness, endless.
// g++ -std=c++17 -O2 -I plugins/standalones/Hollow/Source -I Common/Source/SummonerKit plugins/standalones/Hollow/tests/hollow_cinema_test.cpp
#include "HollowDsp.h"
#include <cstdio>
#include <cmath>
#include <vector>
using namespace hollow;
static int failures = 0;
#define CHECK(c, ...) do { if (! (c)) { ++failures; std::printf ("  FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static View viewOf (const Params& p, int blocks = 6)
{
    Engine e; e.prepare (48000.0, 512); e.setParams (p); e.reset();
    std::vector<float> in (512, 0.f), o[8]; float* op[8]; for (int c = 0; c < 8; ++c) { o[c].assign (512, 0.f); op[c] = o[c].data(); }
    for (int b = 0; b < blocks; ++b) { in[0] = b == 0 ? 1.f : 0.f; e.process (in.data(), in.data(), op, 512); }
    View v; e.fillView (v); return v;
}
int main()
{
    Params base; base.roomW = 9; base.roomD = 12; base.roomH = 5;
    const View v0 = viewOf (base);
    std::printf ("base RT low/mid/high %.2f %.2f %.2f s\n", v0.rt60[0], v0.rt60[1], v0.rt60[2]);
    // defaults are neutral: the same RTs with the new fields at their defaults as explicitly set
    { Params q = base; q.decayMult = 1.f; q.brightness = 0.f; q.endless = 0.f; const View v = viewOf (q); for (int b = 0; b < 3; ++b) CHECK (v.rt60[b] == v0.rt60[b], "defaults are not neutral (band %d)", b); }
    // decay multiplier scales every band
    for (float m : { 0.5f, 2.0f })
    {
        Params q = base; q.decayMult = m; const View v = viewOf (q);
        for (int b = 0; b < 3; ++b) { std::printf ("decay x%.1f band %d: %.2f (want %.2f)\n", m, b, v.rt60[b], v0.rt60[b] * m); CHECK (std::fabs (v.rt60[b] / (v0.rt60[b] * m) - 1.f) < 0.02f, "decay x%.1f band %d", m, b); }
    }
    // brightness: bright rings the highs and shortens the lows; dark does the reverse; mid untouched
    { Params q = base; q.brightness = 100.f; const View v = viewOf (q);
      CHECK (v.rt60[2] > v0.rt60[2] * 1.5f && v.rt60[0] < v0.rt60[0] * 0.7f && std::fabs (v.rt60[1] / v0.rt60[1] - 1.f) < 0.02f, "bright: %.2f/%.2f/%.2f vs %.2f/%.2f/%.2f", v.rt60[0], v.rt60[1], v.rt60[2], v0.rt60[0], v0.rt60[1], v0.rt60[2]); }
    { Params q = base; q.brightness = -100.f; const View v = viewOf (q);
      CHECK (v.rt60[2] < v0.rt60[2] * 0.6f && v.rt60[0] > v0.rt60[0] * 1.5f, "dark: %.2f/%.2f/%.2f", v.rt60[0], v.rt60[1], v.rt60[2]); }
    // endless: up to six times longer, past the old 30 s cap
    { Params q = base; q.endless = 1.f; const View v = viewOf (q); std::printf ("endless 1: %.1f %.1f %.1f s\n", v.rt60[0], v.rt60[1], v.rt60[2]);
      CHECK (v.rt60[1] > v0.rt60[1] * 5.5f && v.rt60[1] <= 120.01f, "endless mid %.2f", v.rt60[1]); }
    { Params q = base; q.roomW = 40; q.roomD = 60; q.roomH = 30; q.decayMult = 4.f; q.endless = 1.f; for (int i = 0; i < 6; ++i) q.material[i] = 0;   // a huge hard hall, everything at the top
      const View v = viewOf (q); std::printf ("huge, x4 and endless: %.1f %.1f %.1f s\n", v.rt60[0], v.rt60[1], v.rt60[2]);
      CHECK (v.rt60[0] <= 120.01f && v.rt60[1] <= 120.01f && v.rt60[2] <= 120.01f, "cap"); }
    // an audio check: the longest settings stay finite and bounded
    { Params q = base; q.endless = 1.f; q.decayMult = 4.f; q.brightness = 100.f;
      Engine e; e.prepare (48000.0, 512); e.setParams (q); e.reset();
      std::vector<float> in (512, 0.f), o[8]; float* op[8]; for (int c = 0; c < 8; ++c) { o[c].assign (512, 0.f); op[c] = o[c].data(); }
      double pk = 0; bool bad = false;
      for (int b = 0; b < 48000 * 20 / 512; ++b) { for (int i = 0; i < 512; ++i) in[(size_t) i] = (b < 40) ? 0.3f * std::sin (0.07f * (float) (b * 512 + i)) : 0.f; e.process (in.data(), in.data(), op, 512); for (int c = 0; c < 8; ++c) for (float x : o[c]) { if (! std::isfinite (x)) bad = true; pk = std::max (pk, (double) std::fabs (x)); } }
      std::printf ("endless x4 bright: peak %.3f over 20 s\n", pk); CHECK (! bad && pk < 4.0, "unstable: peak %.2f", pk); }
    std::printf (failures ? "%d FAILED\n" : "all ok\n", failures);
    return failures != 0;
}
