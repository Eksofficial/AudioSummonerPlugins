// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Glacier/Source plugins/alternative/Glacier/tests/t_glacier.cpp
#include "GlacierPresets.h"
#include "GlacierRender.h"
#include <algorithm>
#include <cstdio>
#include <chrono>
#include <memory>
#if defined(__SSE__)
 #include <xmmintrin.h>
#endif

using namespace glacier;
static int fails = 0;
#define CHECK(c, ...) do { const bool ok_ = (c); if (! ok_) ++fails; std::printf ("%s ", ok_ ? "ok  " : "FAIL"); std::printf (__VA_ARGS__); std::printf ("\n"); } while (0)

static std::vector<float> defaults() { std::vector<float> p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = params()[i].def; return p; }
static std::unique_ptr<Dsp> make (const std::vector<float>& p, double sr = 48000, unsigned seed = 7, sk::OutMode m = sk::OutMode::stereo)
{
    auto d = std::make_unique<Dsp>(); d->prepare (sr); d->regenerate (seed); d->setOutput (m, 0); d->setParams (p.data()); return d;
}
struct Stats { double peak = 0, rms = 0; bool finite = true; };
static Stats stats (const std::vector<double>& v, size_t a, size_t b)
{
    Stats s; for (size_t i = a; i < b && i < v.size(); ++i) { s.finite &= std::isfinite (v[i]); s.peak = std::max (s.peak, std::abs (v[i])); s.rms += v[i] * v[i]; }
    s.rms = std::sqrt (s.rms / std::max<size_t> (1, b - a)); return s;
}
// noise burst of 0.3 s every 2 s, or nothing
static double source (size_t i, double sr, sk::Rng& r) { return std::fmod (i / sr, 2.0) < 0.3 ? 0.3 * r.bip() : 0.0; }

int main()
{
#if defined(__SSE__)
    _MM_SET_FLUSH_ZERO_MODE (_MM_FLUSH_ZERO_ON);
#endif
    // 1. the convolver against a direct convolution (head and tail)
    for (int len : { 100, 4096, 4097, 20000 })
    {
        Convolver c; c.prepare (48000, 1.0); Bank* b = c.spare(); sk::Rng r; r.seed (3);
        for (int i = 0; i < len; ++i) b->ir[(size_t) i] = (float) (r.bip() * std::exp (-3.0 * i / len));
        Convolver::layout (*b, len); for (int p = 0; p < b->headParts + b->tailParts; ++p) c.transform (*b, p); b->gain = 1.0f; c.swapNow();
        std::vector<float> in (30000, 0.0f); for (int i = 0; i < 6000; ++i) in[(size_t) i] = (float) r.bip() * 0.1f;
        double worst = 0, big = 0;
        for (int n = 0; n < 30000; ++n)
        {
            const cf y = c.process (in[(size_t) n], -in[(size_t) n]);
            const int t = n - kB1; if (t < 0 || (n % 7) != 0) continue;
            double d = 0; for (int k = 0; k <= std::min (t, len - 1); ++k) d += (double) c.current().ir[(size_t) k] * in[(size_t) (t - k)];
            worst = std::max ({ worst, std::abs (y.real() - d), std::abs (y.imag() + d) }); big = std::max (big, std::abs (d));
        }
        CHECK (worst < 2.0e-4 * std::max (1.0, big), "convolver len %d: off by %.2e (signal up to %.2f)", len, worst, big);
    }

    // 2. every built-in ice, three rates, every layout: finite, a ring that is heard, and it ends
    for (double sr : { 44100.0, 96000.0 })
        for (int ice = 0; ice < kIceKinds; ++ice)
        {
            auto p = defaults(); p[pIce] = (float) ice; p[pMix] = 100; p[pShift] = 30; p[pCurrent] = 60;
            for (int m = 0; m < 4; ++m)
            {
                auto d = make (p, sr, 7, (sk::OutMode) m); sk::Rng r; r.seed (5); std::vector<double> x;
                for (size_t i = 0; i < (size_t) (16 * sr); ++i) { double o[8]; const double in = i < (size_t) (0.3 * sr) ? source (i, sr, r) : 0.0; d->process (in, in, o); x.push_back (std::abs (o[0]) + std::abs (o[1]) + std::abs (o[4]) + std::abs (o[5])); }
                const auto a = stats (x, 0, (size_t) (1.5 * sr)), z = stats (x, x.size() - (size_t) sr, x.size());
                if (! (a.finite && a.rms > 0.005 && z.rms < 0.002) || m == 0)
                    CHECK (a.finite && a.rms > 0.005 && z.rms < 0.002, "%.0f Hz %-10s layout %d: ring %.1f dB, after 15 s %.1f dB", sr, params()[pIce].choices[ice], m, 20 * std::log10 (a.rms + 1e-12), 20 * std::log10 (z.rms + 1e-12));
            }
        }

    // 3. the Current dies away at its worst
    for (int mode = 0; mode < 2; ++mode)
        for (float shift : { 0.0f, 2.0f, -40.0f })
        {
            auto p = defaults(); p[pCurrent] = 95; p[pMode] = (float) mode; p[pShift] = shift; p[pTide] = 60; p[pTone] = 18000; p[pLowCut] = 20; p[pMix] = 100;
            auto d = make (p); sk::Rng r; r.seed (5); std::vector<double> x;
            for (size_t i = 0; i < 48000 * 40; ++i) { double o[8]; const double in = i < 24000 ? 0.5 * r.bip() : 0.0; d->process (in, in, o); x.push_back (o[0]); }
            const auto a = stats (x, 0, 96000), z = stats (x, x.size() - 48000, x.size());
            CHECK (a.finite && z.rms < 0.001, "Current 95, mode %d shift %g: first %.1f dB, after 39 s %.1f dB", mode, shift, 20 * std::log10 (a.rms + 1e-12), 20 * std::log10 (z.rms + 1e-12));
        }

    // 4. a shifted sine comes out where it should
    {
        auto p = defaults(); p[pShift] = 50; p[pRange] = 1; p[pIce] = iceYours; p[pMix] = 100; p[pWidth] = 0;
        auto d = make (p);
        // "your sound" = one click, so the ring is the input itself
        d->memAudio()[0] = 1.0f; for (int i = 1; i < 64; ++i) d->memAudio()[(size_t) i] = 0.0f; d->memMeta()[0] = 64; d->memorySwapped();
        std::vector<double> x;
        for (size_t i = 0; i < 48000 * 3; ++i) { double o[8]; const double in = 0.2 * std::sin (sk::twoPi * 500.0 * i / 48000); d->process (in, in, o); x.push_back (o[0]); }
        auto power = [&] (double hz) { double c = 0, s = 0; for (size_t i = 96000; i < 144000; ++i) { c += x[i] * std::cos (sk::twoPi * hz * i / 48000); s += x[i] * std::sin (sk::twoPi * hz * i / 48000); } return std::sqrt (c * c + s * s) / 24000; };
        CHECK (power (600) > 0.03 && power (500) < power (600) * 0.03 && power (400) < power (600) * 0.05, "500 Hz up 100 Hz: 600 %.3f, 500 %.4f, 400 %.4f", power (600), power (500), power (400));
    }

    // 5. Freeze holds, sounds with no input too, and switching it does not click
    {
        auto p = defaults(); p[pMix] = 100;
        auto d = make (p); sk::Rng r; r.seed (5); std::vector<double> x;
        for (size_t i = 0; i < 48000 * 14; ++i)
        {
            if (i == 48000) { p[pFreeze] = 1; d->setParams (p.data()); }
            if (i == 48000 * 11) { p[pFreeze] = 0; d->setParams (p.data()); }
            double o[8]; const double in = i < 14400 ? 0.3 * r.bip() : 0.0; d->process (in, in, o); x.push_back (o[0]);
        }
        const auto a = stats (x, 48000 * 3, 48000 * 4), b = stats (x, 48000 * 10, 48000 * 11), c = stats (x, 48000 * 13, 48000 * 14);
        CHECK (a.rms > 0.01 && std::abs (20 * std::log10 (b.rms / a.rms)) < 8 && c.rms < 0.001, "Freeze: %.1f dB at 3 s, %.1f dB at 10 s, %.1f dB after it is let go", 20 * std::log10 (a.rms), 20 * std::log10 (b.rms), 20 * std::log10 (c.rms + 1e-12));
        auto q = defaults(); q[pMix] = 100; auto e = make (q); double step = 0, last = 0;
        for (size_t i = 0; i < 48000 * 4; ++i) { if (i % 24000 == 0) { q[pFreeze] = (i / 24000) % 2; e->setParams (q.data()); } double o[8]; e->process (0, 0, o); step = std::max (step, std::abs (o[0] - last)); last = o[0]; }
        CHECK (step < 0.12, "Freeze on and off: largest step %.3f", step);
    }

    // 6. changing the ice under a steady tone does not click
    {
        auto p = defaults(); p[pMix] = 100; p[pWidth] = 0;
        auto d = make (p); double last = 0, steady = 0, moving = 0;
        for (size_t i = 0; i < 48000 * 12; ++i)
        {
            if (i >= 48000 * 4 && i % 4096 == 0 && i < 48000 * 10) { const int k = (int) (i / 4096); p[pStart] = (float) (k % 40); p[pStretch] = (float) (80 + k % 90); p[pReverse] = (float) ((k / 11) % 2); p[pIce] = (float) (1 + (k / 29) % 5); d->setParams (p.data()); }
            double o[8]; const double in = 0.1 * std::sin (sk::twoPi * 220.0 * i / 48000); d->process (in, in, o);
            const double s = std::abs (o[0] - last); last = o[0]; if (i > 96000 && i < 48000 * 4) steady = std::max (steady, s); if (i >= 48000 * 4) moving = std::max (moving, s);
        }
        CHECK (moving < std::max (0.06, steady * 6), "ice changing: largest step %.4f (steady %.4f)", moving, steady);
    }

    // 7. the same seed repeats, another does not, and a restart repeats
    {
        auto p = defaults(); p[pFreeze] = 1; p[pMix] = 100;
        auto run = [&] (Dsp& d) { std::vector<double> x; for (int i = 0; i < 48000; ++i) { double o[8]; d.process (i < 100 ? 0.5 : 0.0, i < 100 ? 0.5 : 0.0, o); x.push_back (o[0]); } return x; };
        auto a = make (p), b = make (p), c = make (p, 48000, 8);
        const auto xa = run (*a), xb = run (*b), xc = run (*c); a->restart(); a->regenerate (7); const auto xr = run (*a);
        double r = 0; for (size_t i = 0; i < xa.size(); ++i) r = std::max (r, std::abs (xa[i] - xr[i]));
        CHECK (xa == xb && xa != xc, "seeds: same repeats, another differs");
        CHECK (r < 1.0e-6, "restart repeats (off by %.1e)", r);
    }

    // 8. cost, worst case: the longest ice, freeze, 7.1, the ice changing
    for (double sr : { 48000.0, 96000.0 })
    {
        auto p = defaults(); p[pIce] = iceSlab; p[pStretch] = 400; p[pFreeze] = 1; p[pDrift] = 100; p[pShift] = 20; p[pCurrent] = 50;
        auto d = make (p, sr, 7, sk::OutMode::surround71);
        double o[8]; for (int i = 0; i < 1000; ++i) d->process (0.1, 0.1, o);
        sk::Rng r; r.seed (2); const int block = 128, blocks = (int) (10 * sr / block); double total = 0; std::vector<double> took;
        for (int b = 0; b < blocks; ++b)
        {
            if (b % 600 == 300) { p[pStart] = (float) (b % 30); d->setParams (p.data()); }
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < block; ++i) { const double in = 0.2 * r.bip(); d->process (in, in, o); }
            const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); total += s; took.push_back (s);
        }
        std::sort (took.begin(), took.end());   // (the very slowest blocks are this machine stalling, not the engine)
        std::printf ("     CPU at %.0f Hz: %.1f %% on average, 999 of 1000 128-sample blocks under %.0f %% of their time\n", sr, 100 * total / (blocks * block / sr), 100 * took[took.size() * 999 / 1000] / (block / sr));
    }

    // 9. every preset: finite, heard, under the ceiling; and the export
    for (const auto& pre : presets())
    {
        const auto p = sk::presetValues (pre, params(), kNumParams);
        auto d = make (p); sk::Rng r; r.seed (5); std::vector<double> x;
        for (size_t i = 0; i < 48000 * 8; ++i) { double o[8]; const double in = i < 48000 * 6 ? source (i, 48000, r) : 0.0; d->process (in, in, o); x.push_back (o[0]); x.push_back (o[1]); }
        const auto a = stats (x, 0, x.size());
        CHECK (a.finite && a.rms > 0.01 && a.peak < 1.0, "preset %-18s rms %6.1f dB, peak %5.1f dB", pre.name, 20 * std::log10 (a.rms + 1e-12), 20 * std::log10 (a.peak + 1e-12));
    }
    {
        std::vector<float> snd (12000), L, R, L2, R2, L3, R3; sk::Rng r; r.seed (9); for (size_t i = 0; i < snd.size(); ++i) snd[i] = (float) (0.4 * r.bip() * std::exp (-(double) i / 3000));
        const auto p = defaults(); const std::vector<float> none;
        const bool a = renderVariation (p, 3, 48000, none, snd, L, R), b = renderVariation (p, 3, 48000, none, snd, L2, R2), c = renderVariation (p, 4, 48000, none, snd, L3, R3);
        CHECK (a && b && c && L == L2 && L != L3 && L.size() > 24000 && L.size() < 48000 * 20, "export: %.1f s, same seed repeats, another differs", L.size() / 48000.0);
    }

    std::printf ("%s (%d failed)\n", fails == 0 ? "All checks passed" : "FAILED", fails);
    return fails == 0 ? 0 : 1;
}
