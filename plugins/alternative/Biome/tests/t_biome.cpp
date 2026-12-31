// Biome engine tests: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Biome/Source plugins/alternative/Biome/tests/t_biome.cpp
#include "BiomeDsp.h"
#include <chrono>
#include <cstdio>
using namespace bio;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL line %d: ", __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static const double SR = 48000;
static void load (Dsp& d, int slot, double secs, double hz, double decay)
{
    auto& a = d.memAudio(); auto& m = d.memMeta(); const int n = (int) (secs * SR); const int cap = d.memSlotCap();
    float pk = 0;
    for (int i = 0; i < n && i < cap; ++i) { const double t = i / SR; const float x = (float) (0.6 * std::sin (6.2831853 * hz * t) * std::exp (-t / decay)); a[(size_t) slot * cap + i] = x; pk = std::max (pk, std::abs (x)); }
    m[(size_t) slot * 3] = (float) n; m[(size_t) slot * 3 + 1] = pk; m[(size_t) slot * 3 + 2] = 1;
}
static void loop (Dsp& d, int sound, double secs, double hz) { load (d, bedFirst (sound), secs, hz, 100.0); d.memMeta()[(size_t) bedFirst (sound) * 3 + 2] = bedFlag (1, 1); }
static void ready (Dsp& d) { Dsp::prepareMemory (d.memAudio(), d.memMeta(), SR, d.memPrep()); d.memorySwapped(); }   // what SkProcessor does when sounds are loaded
struct R { std::vector<double> L, R; bool fin = true; double peak = 0; int fired = 0; Dsp::View v {}; };
static R run (std::vector<float> p, double secs, sk::OutMode mode = sk::OutMode::stereo, unsigned seed = 1, bool loadSounds = true)
{
    Dsp d; d.prepare (SR); d.regenerate (seed); d.setOutput (mode, 0.0);
    // sounds 0..5 are one-shots, 6 and 7 loops
    if (loadSounds) { for (int l = 0; l < 6; ++l) for (int i = 0; i < 3; ++i) load (d, spotFirst (l) + i, 0.4 + 0.2 * i, 400.0 + 300.0 * l + 50.0 * i, 0.1); for (int b = 6; b < 8; ++b) loop (d, b, 4.0, 200.0 + 40.0 * b); ready (d); }
    d.setParams (p.data()); d.reset();
    R r; double o[8]; const long n = (long) (secs * SR);
    for (long i = 0; i < n; ++i)
    {
        d.process (0, 0, o); if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) r.fin = false;
        r.L.push_back (o[0]); r.R.push_back (o[1]); r.peak = std::max (r.peak, std::max (std::abs (o[0]), std::abs (o[1])));
        if (i == n / 2) d.fillView (r.v);
    }
    return r;
}
static std::vector<float> defs()
{
    std::vector<float> p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    for (int l = 0; l < kSounds; ++l)
    {
        const auto L = (size_t) l;
        p[pOn0 + L] = l < 8; p[pLoop0 + L] = l == 6 || l == 7; p[pLvl0 + L] = l >= 6 ? -14.0f : 0.0f; p[pDen0 + L] = 14; p[pRng0 + L] = 40; p[pSpread0 + L] = 1; p[pWhen0 + L] = 0;
        p[pX0 + L] = (float) (6.0 * std::cos (l * 0.9)); p[pZ0 + L] = (float) (6.0 * std::sin (l * 0.9));
    }
    p[pEarX] = 0; p[pEarZ] = 0; p[pYaw] = 0; p[pHour] = 18;
    return p;
}
static double rms (const std::vector<double>& y, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < y.size(); ++i) s += y[i] * y[i]; return std::sqrt (s / std::max<size_t> (1, b - a)); }
int main()
{
    auto p = defs();
    const R a = run (p, 20), b = run (p, 20);
    CHECK (a.fin && a.peak > 0.01 && a.peak <= 0.9, "peak %.3f", a.peak);
    CHECK (a.L == b.L && a.R == b.R, "the same seed repeats");
    const R c = run (p, 20, sk::OutMode::stereo, 2);
    CHECK (a.L != c.L, "another seed differs");
    std::printf ("default: peak %.3f, rms %.4f, %d sounds fired in 20 s\n", a.peak, rms (a.L, 0, a.L.size()), a.v.n);
    // nothing loaded: silent
    const R e = run (p, 10, sk::OutMode::stereo, 1, false);
    CHECK (e.peak < 1e-9, "silent with no sounds (%g)", e.peak);
    // density: nothing firing and no loop is silent; more density fires more
    auto q = p; for (int l = 0; l < kSounds; ++l) q[(size_t) (pDen0 + l)] = 0; q[pLvl0 + 6] = -48; q[pLvl0 + 7] = -48;
    CHECK (run (q, 10).peak < 1e-9, "no density, no loop: silent");
    auto lo = p, hi = p; for (auto* v : { &lo, &hi }) { (*v)[pLvl0 + 6] = -48; (*v)[pLvl0 + 7] = -48; } lo[pActivity] = 30; hi[pActivity] = 200;
    const double rl = rms (run (lo, 40).L, 0, 40 * 48000), rh = rms (run (hi, 40).L, 0, 40 * 48000);
    std::printf ("activity 30 %%: rms %.4f, 200 %%: rms %.4f\n", rl, rh); CHECK (rh > rl * 1.3, "activity raises the level");
    // one sound: near is louder than far, and outside its range it is silent
    auto one = defs(); for (int l = 1; l < kSounds; ++l) one[(size_t) (pOn0 + l)] = 0; one[pSpread0] = 0; one[pDen0] = 40; one[pRoom] = 0; one[pRng0] = 100; one[pX0] = 0; one[pZ0] = -2;
    auto far = one; far[pZ0] = -20; auto gone = one; gone[pRng0] = 10; gone[pZ0] = -15;
    const double rn = rms (run (one, 30).L, 0, 30 * 48000), rf = rms (run (far, 30).L, 0, 30 * 48000);
    std::printf ("2 m: rms %.4f, 20 m: rms %.4f\n", rn, rf); CHECK (rf < rn * 0.6, "far is quieter"); CHECK (run (gone, 20).peak < 1e-9, "outside the range: silent");
    // facing: a sound ahead is in the middle, turned 90 degrees it is on one side
    { auto a1 = one; a1[pZ0] = -8; auto a2 = a1; a2[pYaw] = 90; const R f = run (a1, 20), g = run (a2, 20); const double l = rms (g.L, 0, g.L.size()), r = rms (g.R, 0, g.R.size()); std::printf ("ahead: L %.4f R %.4f, turned right: L %.4f R %.4f\n", rms (f.L, 0, f.L.size()), rms (f.R, 0, f.R.size()), l, r); CHECK (r > l * 1.5, "facing west, north is on the right"); }
    // night only is silent by day; a sound that is off is silent
    { auto n = one; n[pWhen0] = 2; CHECK (run (n, 20).peak < 1e-9, "night sound by day"); n[pHour] = 22; CHECK (run (n, 20).peak > 0.005, "night sound at night"); n[pOn0] = 0; CHECK (run (n, 20).peak < 1e-9, "off"); }
    // every output layout is finite, and 5.1 / 7.1 put sound in the rear channels
    for (auto m : { sk::OutMode::binaural, sk::OutMode::surround51, sk::OutMode::surround71 })
    {
        Dsp d; d.prepare (SR); d.setOutput (m, 0.0); for (int l = 0; l < 6; ++l) load (d, spotFirst (l), 0.5, 500.0 + 100.0 * l, 0.1); ready (d);
        auto pp = defs(); pp[(size_t) pActivity] = 200; for (int l = 0; l < kSounds; ++l) { pp[(size_t) (pRng0 + l)] = 100; } d.setParams (pp.data()); d.reset();
        double o[8], rear = 0, front = 0; bool fin = true;
        for (long i = 0; i < 30 * 48000; ++i) { d.process (0, 0, o); for (int k = 0; k < 8; ++k) fin = fin && std::isfinite (o[k]); rear += o[4] * o[4] + o[5] * o[5]; front += o[0] * o[0] + o[1] * o[1]; }
        std::printf ("layout %d: front %.3f rear %.3f\n", (int) m, front, rear);
        CHECK (fin, "finite in layout %d", (int) m);
        if (m != sk::OutMode::binaural) CHECK (rear > 0.05 * front, "rear channels used in layout %d", (int) m);
    }
    // cost
    const auto t0 = std::chrono::steady_clock::now(); run (hi, 20, sk::OutMode::surround71); const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    std::printf ("cost: %.0f x real time (7.1, busy)\n", 20.0 / sec); CHECK (20.0 / sec > 15.0, "too slow");
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
