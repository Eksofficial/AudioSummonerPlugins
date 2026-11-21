// Offline test of the fly-by presets: g++ -std=c++17 -O2 -I plugins/standalones/Pan71/Source plugins/standalones/Pan71/tests/flyby_test.cpp
// Renders each preset on a 1 kHz tone with the transport playing, and reports the length of the pass, the closest
// approach, where the level peaks and the Doppler shift before and after. Synthetic: it says the numbers are
// right, not that they sound right.
#include "PanFlyby.h"
#include <cmath>
#include <cstdio>
#include <vector>

using namespace pan71;

static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("\n"); } } while (0)

static double zeroCrossFreq (const std::vector<float>& x, size_t a, size_t b, double sr)
{
    int n = 0; double first = 0, last = 0;
    for (size_t i = a + 1; i < b && i < x.size(); ++i)
        if (x[i - 1] <= 0 && x[i] > 0) { const double t = (double) i / sr; if (! n) first = t; last = t; ++n; }
    return n > 2 ? (n - 1) / (last - first) : 0.0;
}

int main()
{
    const double sr = 48000.0, f0 = 1000.0;
    const int block = 256;
    for (int k = 0; k < kNumFlybys; ++k)
    {
        const auto& f = kFlybys[k];
        Params p; p.dist = 0.3f;                    // the plugin default distance
        applyFlyby (f, p);
        const double span = std::fabs (detail::wrap180 (f.pathB - f.pathA));
        const double passSec = f.sync ? f.beats * 0.5 : span / f.speed;     // 120 bpm: a beat is 0.5 s
        const double total = f.loop ? passSec : passSec;
        const int n = (int) (sr * (passSec + 1.0));

        Engine e; e.prepare (sr, block); e.setParams (p);
        std::vector<float> sum ((size_t) n, 0.f), in (block);
        double minM = 1e9, peakT = 0, peakDb = -1e9, movingUntil = 0;
        bool nan = false;
        for (int pos = 0; pos < n; pos += block)
        {
            const int len = std::min (block, n - pos);
            e.setTransport (120.0, (double) pos / sr * 2.0, true);
            for (int i = 0; i < len; ++i) in[(size_t) i] = 0.5f * (float) std::sin (2.0 * 3.14159265358979 * f0 * (double) (pos + i) / sr);
            std::vector<float> o[8]; float* op[8];
            for (int c = 0; c < 8; ++c) { o[c].assign ((size_t) len, 0.f); op[c] = o[c].data(); }
            e.process (in.data(), nullptr, op, len);
            for (int i = 0; i < len; ++i)
            {
                float s = 0; for (int c = 0; c < 8; ++c) { s += o[c][(size_t) i]; if (! std::isfinite (o[c][(size_t) i])) nan = true; }
                sum[(size_t) (pos + i)] = s;
            }
            View v {}; e.fillView (v);
            const double t = (double) pos / sr;
            if (v.distM < minM && t < passSec) minM = v.distM;
            if (v.levelDb > peakDb) { peakDb = v.levelDb; peakT = t; }
            if (v.moving) movingUntil = t;
        }
        // Doppler: pitch in the first and last fifth of the pass (skip the delay's first moments)
        const size_t a0 = (size_t) (sr * passSec * 0.10), a1 = (size_t) (sr * passSec * 0.28);
        const size_t b0 = (size_t) (sr * passSec * 0.72), b1 = (size_t) (sr * passSec * 0.90);
        const double fa = zeroCrossFreq (sum, a0, a1, sr), fb = zeroCrossFreq (sum, b0, b1, sr);
        std::printf ("%-36s pass %.2f s  closest %5.1f m  loudest at %4.0f%% of the pass (%.1f dB)  pitch %.0f -> %.0f Hz (%+.0f cents)%s\n",
                     f.name, passSec, minM, 100.0 * peakT / passSec, peakDb, fa, fb, fa > 0 && fb > 0 ? 1200.0 * std::log2 (fb / fa) : 0.0, nan ? "  NaN!" : "");
        CHECK (! nan, "NaN in %s", f.name);
        CHECK (std::fabs (movingUntil - passSec) < 0.15 || f.loop, "%s: motion ran %.2f s, expected %.2f s", f.name, movingUntil, passSec);
        CHECK (minM < 0.7 * 60.0 && minM > 0.0, "%s: closest %.1f m", f.name, minM);
        if (! f.loop) CHECK (std::fabs (peakT / passSec - 0.5) < 0.2, "%s: loudest at %.0f %%", f.name, 100.0 * peakT / passSec);
        if (f.pathA != -180.f) CHECK (fa > fb + 1.0, "%s: no Doppler drop (%.1f -> %.1f)", f.name, fa, fb);
        (void) total;
    }
    std::printf (fails ? "\n%d FAILURE(S)\n" : "\nALL PASSED\n", fails);
    return fails ? 1 : 0;
}
