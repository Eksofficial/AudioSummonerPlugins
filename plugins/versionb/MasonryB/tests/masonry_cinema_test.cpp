// Offline test for the 1.7 artistic controls: exaggerate, brightness, giant.
// g++ -std=c++17 -O2 -I plugins/standalones/Masonry/Source plugins/standalones/Masonry/tests/masonry_cinema_test.cpp
#include "MasonryDsp.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <memory>
#include <algorithm>
using namespace masonry;
static int failures = 0;
#define CHECK(c, ...) do { if (! (c)) { ++failures; std::printf ("  FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static View viewOf (const Params& p, std::vector<float>* wet = nullptr)
{
    auto e = std::make_unique<Engine>(); e->prepare (48000.0, 512); e->setParams (p); e->reset();
    std::vector<float> l (512, 0.f), r (512, 0.f), o[8]; float* op[8]; for (int c = 0; c < 8; ++c) { o[c].assign (512, 0.f); op[c] = o[c].data(); }
    for (int b = 0; b < 100; ++b)
    {
        std::fill (l.begin(), l.end(), 0.f); std::fill (r.begin(), r.end(), 0.f); if (b == 0) l[0] = r[0] = 1.f;
        e->process (l.data(), r.data(), op, 512);
        if (wet) for (int i = 0; i < 512; ++i) wet->push_back (o[0][(size_t) i]);
    }
    View v; e->fillView (v); return v;
}
int main()
{
    Params base;
    const View v0 = viewOf (base);
    std::printf ("base: %d taps, first %.1f ms\n", v0.numTaps, v0.firstReflectionMs);
    CHECK (v0.numTaps > 8, "no taps");
    { Params q = base; q.giant = 1.f; q.exaggerate = 0.f; q.brightness = 0.f; const View v = viewOf (q);
      bool same = v.numTaps == v0.numTaps; for (int i = 0; same && i < v.numTaps; ++i) same = v.taps[i].delayMs == v0.taps[i].delayMs && v.taps[i].levelDb == v0.taps[i].levelDb;
      CHECK (same, "defaults are not neutral"); }
    // Giant stretches the delays
    { Params q = base; q.giant = 3.f; const View v = viewOf (q);
      double r0 = 0, r1 = 0; int n = std::min (v.numTaps, v0.numTaps); for (int i = 0; i < n; ++i) { r0 += v0.taps[i].delayMs; r1 += v.taps[i].delayMs; }
      std::printf ("giant x3: mean delay %.1f -> %.1f ms\n", r0 / n, r1 / n);
      CHECK (r1 > r0 * 1.8 && v.firstReflectionMs > v0.firstReflectionMs * 1.5f, "giant does not stretch the room"); }
    // Exaggerate lifts the quiet taps most
    { Params q = base; q.exaggerate = 1.f; const View v = viewOf (q);
      std::vector<float> a, b; for (int i = 0; i < v0.numTaps; ++i) a.push_back (v0.taps[i].levelDb); for (int i = 0; i < v.numTaps; ++i) b.push_back (v.taps[i].levelDb);
      std::sort (a.begin(), a.end()); std::sort (b.begin(), b.end());
      const float quiet0 = a[a.size() / 8], quiet1 = b[b.size() / 8], loud0 = a.back(), loud1 = b.back();
      std::printf ("exaggerate 1: quietest-eighth %.1f -> %.1f dB, loudest %.1f -> %.1f dB\n", quiet0, quiet1, loud0, loud1);
      CHECK (quiet1 > quiet0 + 3.f, "quiet taps not lifted"); CHECK (loud1 < loud0 + 8.f, "loud taps raised too much"); }
    // Brightness changes the tone: compare high-frequency energy of the rendered wet sound
    for (int sign : { -1, 1 })
    {
        Params q = base; q.brightness = 100.f * (float) sign; std::vector<float> w0, w1; viewOf (base, &w0); viewOf (q, &w1);
        double h0 = 0, h1 = 0, e0 = 0, e1 = 0; for (size_t i = 1; i < w0.size(); ++i) { const double d0 = w0[i] - w0[i - 1], d1 = w1[i] - w1[i - 1]; h0 += d0 * d0; h1 += d1 * d1; e0 += (double) w0[i] * w0[i]; e1 += (double) w1[i] * w1[i]; }
        const double tilt0 = h0 / std::max (1e-30, e0), tilt1 = h1 / std::max (1e-30, e1);
        std::printf ("brightness %+d: high-frequency share %.4f -> %.4f\n", sign * 100, tilt0, tilt1);
        CHECK (sign > 0 ? tilt1 > tilt0 * 1.05 : tilt1 < tilt0 * 0.9, "brightness %+d does not change the tone the right way", sign * 100);
    }
    // everything at the extremes is finite and bounded
    { Params q = base; q.giant = 10.f; q.exaggerate = 1.f; q.brightness = 100.f; q.reflectPct = 200.f; std::vector<float> w; viewOf (q, &w);
      double pk = 0; bool bad = false; for (float x : w) { if (! std::isfinite (x)) bad = true; pk = std::max (pk, (double) std::fabs (x)); }
      std::printf ("extremes: peak %.3f\n", pk); CHECK (! bad && pk < 8.0, "extremes unstable (%.2f)", pk); }
    std::printf (failures ? "%d FAILED\n" : "all ok\n", failures);
    return failures != 0;
}
