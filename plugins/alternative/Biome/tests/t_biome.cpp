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
    if (a.size() < (size_t) d.memSlots() * (size_t) cap) a.resize ((size_t) d.memSlots() * (size_t) cap, 0.0f);   // (the engine holds none until something is loaded)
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
    // the time of day: every When is 0..1 and never jumps; day and night give way to each other and add up to one
    {
        for (int w = 0; w < 10; ++w) { double was = awakeAt (w, 0.0), most = 0.0, jump = 0.0; for (int i = 1; i <= 2400; ++i) { const double v = awakeAt (w, i * 0.01); CHECK (v >= 0.0 && v <= 1.0, "when %d at %.2f: %f", w, i * 0.01, v); jump = std::max (jump, std::abs (v - was)); was = v; most = std::max (most, v); } CHECK (jump < 0.03 && most > 0.99, "when %d: jump %f, most %f", w, jump, most); CHECK (std::abs (awakeAt (w, 0.0) - awakeAt (w, 24.0)) < 1e-9, "when %d wraps", w); }
        for (double h = 0; h <= 24; h += 0.1) CHECK (std::abs (awakeAt (1, h) + awakeAt (2, h) - 1.0) < 1e-9, "day + night at %.1f", h);
        CHECK (nightAir (12) == 0.0 && nightAir (18.4) == 0.0 && nightAir (23) == 1.0 && nightAir (2) == 1.0, "night air");
        auto n = one; n[pWhen0] = 3;                                     // a dawn sound
        const double at6 = (n[pHour] = 5.8f, rms (run (n, 60).L, 0, 60 * 48000)), at7 = (n[pHour] = 7.3f, rms (run (n, 60).L, 0, 60 * 48000));
        n[pHour] = 13; const double atNoon = run (n, 30).peak;
        std::printf ("dawn sound: 05:48 rms %.4f, 07:18 rms %.4f, 13:00 peak %.4f\n", at6, at7, atNoon); CHECK (at7 < at6 * 0.75 && atNoon < 1e-9, "a dawn sound fades with the morning");
        auto lp = defs(); for (int l = 0; l < kSounds; ++l) lp[(size_t) (pOn0 + l)] = l == 6; lp[pWhen0 + 6] = 5;   // a midday loop
        lp[pRoom] = 0; const double m12 = (lp[pHour] = 12.5f, rms (run (lp, 10).L, 48000, 10 * 48000)), m15 = (lp[pHour] = 14.7f, rms (run (lp, 10).L, 48000, 10 * 48000));
        std::printf ("midday loop: 14:42 is %.2f of 12:30\n", m15 / m12); CHECK (std::abs (m15 / m12 - awakeAt (5, 14.7) / awakeAt (5, 12.5)) < 0.05, "a loop's level follows");
    }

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
    // every Environment: finite, under the ceiling, and Room adds the place; with Room at 0 the Environment changes nothing
    {
        auto w = defs(); w[pActivity] = 150;
        auto dry = w; dry[pRoom] = 0;
        R first;
        for (int e = 0; e < 7; ++e)
        {
            auto a1 = w; a1[pEnv] = (float) e; a1[pRoom] = 100; auto a0 = dry; a0[pEnv] = (float) e;
            const R wet = run (a1, 20), none = run (a0, 20); if (e == 0) first = none;
            const double gain = 20.0 * std::log10 (rms (wet.L, 0, wet.L.size()) / rms (none.L, 0, none.L.size()));
            std::printf ("env %d: Room 100 adds %.1f dB, peak %.3f\n", e, gain, wet.peak);
            CHECK (wet.fin && wet.peak <= 0.9, "env %d peak %.3f", e, wet.peak);
            CHECK (gain > (e == 0 ? 0.1 : 0.3) && gain < 9.0, "env %d: room adds %.1f dB", e, gain);
            CHECK (none.L == first.L && none.R == first.R, "env %d: Room 0 is dry", e);
        }
    }
    // the reflections come from where the sound stands, and walking past a loop never clicks
    {
        sk::Spatial sp; sp.prepare (SR); room::Set l, r;
        room::work (l, 6, sp, SR, 16000, -8, 1, -3, 0, 0, 0); room::work (r, 6, sp, SR, 16000, 8, 1, -3, 0, 0, 0);
        CHECK (l.n == 4 && r.n == 4 && l.t[1].delay != r.t[1].delay, "a moved sound has other reflections (%d %d)", l.t[1].delay, r.t[1].delay);
        Dsp d; d.prepare (SR); loop (d, 6, 4.0, 100.0); ready (d);
        auto pp = defs(); for (int k = 0; k < kSounds; ++k) pp[(size_t) (pOn0 + k)] = k == 6; pp[pEnv] = 3; pp[pRoom] = 100; pp[pLvl0 + 6] = 0; pp[pRng0 + 6] = 100;
        d.setParams (pp.data()); d.reset();
        double o[8], last = 0, still = 0, walking = 0;
        for (long i = 0; i < 6 * 48000; ++i)
        {
            if (i >= 3 * 48000 && i % 2400 == 0) { pp[pEarX] += 0.15f; pp[pYaw] += 2.0f; d.setParams (pp.data()); }
            d.process (0, 0, o); const double step = std::abs (o[0] - last); last = o[0];
            if (i > 48000 && i < 3 * 48000) still = std::max (still, step); else if (i >= 3 * 48000) walking = std::max (walking, step);
        }
        std::printf ("largest step: standing %.5f, walking %.5f\n", still, walking);
        CHECK (walking < still * 2.0, "walking clicks");
    }
    // cost
    const auto t0 = std::chrono::steady_clock::now(); run (hi, 20, sk::OutMode::surround71); const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    std::printf ("cost: %.0f x real time (7.1, busy)\n", 20.0 / sec); CHECK (20.0 / sec > 15.0, "too slow");
    // ---- 2.8.0
    {   // the engine holds no sound memory until something is loaded
        Dsp d; d.prepare (SR); CHECK (d.memAudio().empty(), "%zu samples held empty", d.memAudio().size());
    }
    {   // a loop close behind you: turning across "straight behind" must not throw it from one ear to the other
        double l[2], r[2]; int k = 0;
        for (float yaw : { -1.0f, 1.0f })
        {
            Dsp d; d.prepare (SR); d.setOutput (sk::OutMode::stereo, 0.0); loop (d, 6, 4.0, 300.0); ready (d);
            auto p = defs(); for (int i = 0; i < kSounds; ++i) p[(size_t) (pOn0 + i)] = i == 6;
            p[pLoop0 + 6] = 1; p[pLvl0 + 6] = 0; p[pRng0 + 6] = 20; p[pWid0 + 6] = 0; p[pRoom] = 0; p[pEarX] = 0; p[pEarZ] = 0; p[pX0 + 6] = 0; p[pZ0 + 6] = 1.5f; p[pYaw] = yaw;
            d.setParams (p.data()); d.reset(); double o[8]; l[k] = r[k] = 0;
            for (long i = 0; i < (long) (2 * SR); ++i) { d.process (0, 0, o); if (i > SR) { l[k] += o[0] * o[0]; r[k] += o[1] * o[1]; } }
            ++k;
        }
        CHECK (std::abs (10 * std::log10 (l[0] / l[1])) < 1.0 && std::abs (10 * std::log10 (r[0] / r[1])) < 1.0, "behind: left %.1f dB, right %.1f dB apart", 10 * std::log10 (l[0] / l[1]), 10 * std::log10 (r[0] / r[1]));
    }
    {   // a second prepare leaves the room as the Environment says
        auto render = [] (bool twice)
        {
            Dsp d; d.prepare (SR); if (twice) d.prepare (SR); load (d, 0, 0.4, 440.0, 0.1); ready (d); d.regenerate (1);
            auto p = defs(); p[pRoom] = 100; d.setParams (p.data()); d.reset();
            std::vector<double> v; double o[8]; for (long i = 0; i < (long) (8 * SR); ++i) { d.process (0, 0, o); v.push_back (o[0]); } return v;
        };
        const auto a = render (false), b = render (true); double most = 0; for (size_t i = 0; i < a.size(); ++i) most = std::max (most, std::abs (a[i] - b[i]));
        CHECK (most < 1.0e-6, "a second prepare changes the room by %.6f", most);
    }
    for (double secs : { 0.5, 4.0, 8.0 })
    {   // one file is asked for as often as Density says
        Dsp d; d.prepare (SR); load (d, 0, secs, 440.0, secs / 6.0); ready (d);
        auto p = defs(); for (int i = 0; i < kSounds; ++i) p[(size_t) (pOn0 + i)] = i == 0; p[pDen0] = 30;
        d.regenerate (1); d.setParams (p.data()); d.reset(); double o[8]; for (long i = 0; i < (long) (300 * SR); ++i) d.process (0, 0, o);
        Dsp::View v; d.fillView (v); CHECK (v.fired > 135 && v.fired < 170, "%.1f s file at 30 a minute: %d in 5 minutes", secs, v.fired);
    }
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
