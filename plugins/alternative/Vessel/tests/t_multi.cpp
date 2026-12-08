// Surround (2.2.0): Multi runs one engine per channel pair. Checks: stereo and mono are bit for bit the single engine's output; a 5.1 and a 7.1
// track come out on every channel (finite, not silent, each channel following its own input); silence stays silent; the unused slots are 0; CPU.
//   g++ -std=c++17 -O2 -Wall -Wextra -I Common/Source/SummonerKit -I plugins/alternative/Vessel/Source plugins/alternative/Vessel/tests/t_multi.cpp -o t_multi
#include "VesselDsp.h"
#include <chrono>
#include <cstdio>
#include <random>
#include <vector>
using namespace vsl;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static std::vector<float> params()
{
    std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    p[(size_t) pAmount] = -60; p[(size_t) pSquash] = 40; p[(size_t) pDynThresh] = -30;
    return p;
}

int main()
{
    const double sr = 48000; const int n = (int) (1.5 * sr);
    const auto p = params();
    std::mt19937 rng (7); std::normal_distribution<double> nd (0.0, 0.1);

    // 1. stereo and mono: identical to the single engine
    {
        Dsp a; Multi m; a.prepare (sr); m.prepare (sr); a.setParams (p.data()); m.setParams (p.data());
        double worst = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double l = nd (rng), r = nd (rng); double oa[sk::MaxOut], om[8]; const double in2[2] = { l, r };
            a.process (l, r, oa); m.processMulti (in2, 2, om);
            worst = std::max (worst, std::max (std::abs (oa[0] - om[0]), std::abs (oa[1] - om[1])));
            for (int k = 2; k < 8; ++k) CHECK (om[k] == 0.0, "stereo slot %d not 0", k);
        }
        CHECK (worst == 0.0, "stereo differs by %g", worst);
        Dsp a1; Multi m1; a1.prepare (sr); m1.prepare (sr); a1.setParams (p.data()); m1.setParams (p.data());
        worst = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double l = nd (rng); double oa[sk::MaxOut], om[8]; const double in1[1] = { l };
            a1.process (l, l, oa); m1.processMulti (in1, 1, om);
            worst = std::max (worst, std::abs (oa[0] - om[0]));
        }
        CHECK (worst == 0.0, "mono differs by %g", worst);
    }

    // 2. 6 and 8 channels: each pair is bit for bit what a single engine gives for the same two inputs (a different level on every channel,
    //    so a swapped or shared channel shows), finite, and the unused slots are 0
    for (int ch : { 6, 8 })
    {
        Multi m; m.prepare (sr); m.setParams (p.data());
        const int pairs = ch >= 8 ? 5 : 4; const int a[5] = { 0, 2, 3, 4, 6 }, b[5] = { 1, -1, -1, 5, 7 };
        Dsp ref[5]; for (auto& r : ref) { r.prepare (sr); r.setParams (p.data()); }
        double worst = 0.0; bool fin = true; double e[8] = {};
        for (int i = 0; i < n; ++i)
        {
            double in[8] = {}, out[8];
            for (int k = 0; k < ch; ++k) in[k] = nd (rng) * (0.2 + 0.2 * k);
            m.processMulti (in, ch, out);
            for (int q = 0; q < pairs; ++q)
            {
                double o[sk::MaxOut]; ref[q].process (in[a[q]], b[q] >= 0 ? in[b[q]] : in[a[q]], o);
                worst = std::max (worst, std::abs (o[0] - out[a[q]])); if (b[q] >= 0) worst = std::max (worst, std::abs (o[1] - out[b[q]]));
            }
            for (int k = 0; k < 8; ++k) { e[k] += out[k] * out[k]; if (! std::isfinite (out[k])) fin = false; }
        }
        CHECK (fin, "%d ch: non-finite", ch);
        CHECK (worst == 0.0, "%d ch: a pair differs from a single engine by %g", ch, worst);
        for (int k = 0; k < 8; ++k) { if (k < ch) CHECK (e[k] > 1.0, "%d ch: slot %d is silent", ch, k); else CHECK (e[k] == 0.0, "%d ch: slot %d should be 0", ch, k); }
        std::printf ("%d ch ok\n", ch);
    }

    // 3. only the rear pair carries sound: only it comes out
    {
        Multi m; m.prepare (sr); m.setParams (p.data());
        double e[8] = {};
        for (int i = 0; i < n; ++i) { double in[8] = {}, out[8]; in[6] = nd (rng); in[7] = nd (rng); m.processMulti (in, 8, out); if (i > n / 2) for (int k = 0; k < 8; ++k) e[k] += out[k] * out[k]; }
        for (int k = 0; k < 6; ++k) CHECK (e[k] < 1e-12, "rear only: slot %d leaks (%g)", k, e[k]);
        CHECK (e[6] > 1.0 && e[7] > 1.0, "rear only: rears silent");
    }

    // 4. a pour reaches every pair (the same event to all), and CPU
    {
        Multi m; m.prepare (sr); m.setParams (p.data()); m.event (evPour, 0.5f, 0.0f, 2.0f); Multi::View v {}; m.fillView (v);
        CHECK (v.h[(int) (0.5 * Dsp::kN)] > 0.5f, "the pour did not land");
        const auto t0 = std::chrono::steady_clock::now(); double sink = 0.0;
        for (int i = 0; i < (int) (4 * sr); ++i) { double in[8], out[8]; for (int k = 0; k < 8; ++k) in[k] = nd (rng); m.processMulti (in, 8, out); sink += out[0]; }
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("7.1: %.1f %% of one core (4 s rendered in %.2f s; sink %.3f)\n", 100.0 * sec / 4.0, sec, sink);
    }
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
