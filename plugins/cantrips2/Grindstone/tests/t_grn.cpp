// Offline test: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Grindstone/Source plugins/cantrips2/Grindstone/tests/t_grn.cpp
#include <memory>
#include <cstdio>
#include <chrono>
#include "GrindstoneDsp.h"

int main()
{
    const double sr = 48000;
    const int n = (int) (6 * sr);
    std::vector<float> a ((size_t) n); sk::Rng r; r.seed (3);
    for (int i = 0; i < n; ++i) { const double t = i / sr; a[(size_t) i] = (float) (0.3 * std::sin (6.2831853 * 330.0 * t) * (0.6 + 0.4 * std::sin (t * 5.0)) + 0.1 * std::sin (6.2831853 * 1230.0 * t) + 0.02 * r.bip()); }
    int bad = 0;

    auto make = [&] (std::vector<float>& p)
    {
        auto d = std::make_unique<grn::Dsp>(); d->prepare (sr); d->setOutput (sk::OutMode::stereo, 0);
        p.assign ((size_t) grn::kNumParams, 0.0f); for (int i = 0; i < grn::kNumParams; ++i) p[(size_t) i] = grn::kParams[(size_t) i].def;
        std::copy (a.begin(), a.end(), d->memAudio().begin());
        d->memMeta()[0] = (float) n; d->memMeta()[1] = 0.4f; d->memMeta()[2] = 1.0f; d->memorySwapped();
        return d;
    };

    // 1. Run at 100 % speed, no pitch, no moths: it should give the recording back (late by about half a slice)
    {
        std::vector<float> p; auto d = make (p);
        p[grn::pRun] = 1; p[grn::pSpeed] = 100; p[grn::pGlide] = 0; p[grn::pWindow] = 60; p[grn::pPos] = 25;   // start at 1.5 s
        d->setParams (p.data());
        const int total = (int) (2 * sr);
        std::vector<double> o ((size_t) total);
        double buf[8];
        for (int i = 0; i < total; ++i) { d->process (0, 0, buf); o[(size_t) i] = buf[0]; }
        // find the best lag between the output and the source from 1.5 s
        double bestErr = 1e9; int bestLag = 0;
        const int from = (int) (0.5 * sr), w = (int) (0.5 * sr), start = (int) (1.5 * sr);
        for (int lag = -4000; lag < 4000; ++lag)
        {
            double e = 0, s = 0;
            for (int i = 0; i < w; i += 3) { const double x = o[(size_t) (from + i)], y = a[(size_t) (start + from + i - lag)]; e += (x - y * 0.8) * (x - y * 0.8); s += y * y * 0.64; }
            if (e / std::max (1e-9, s) < bestErr) { bestErr = e / std::max (1e-9, s); bestLag = lag; }
        }
        printf ("run@100%%: best lag %d samples (%.1f ms), relative error %.4f %s\n", bestLag, bestLag * 1000.0 / sr, bestErr, bestErr < 0.02 ? "(exact)" : "(NOT exact)");
        if (bestErr > 0.02) ++bad;
    }

    // 2. every preset: no NaN, levels, CPU; then the extremes
    for (int pi = 0; pi < (int) grn::presets().size() + 4; ++pi)
    {
        std::vector<float> p; auto d = make (p);
        if (pi < (int) grn::presets().size()) for (auto& kv : grn::presets()[(size_t) pi].values) p[(size_t) kv.first] = kv.second;
        else if (pi == (int) grn::presets().size()) { p[grn::pMoths] = 100; p[grn::pWander] = 100; p[grn::pWindow] = 400; p[grn::pPitch] = -24; }
        else if (pi == (int) grn::presets().size() + 1) { p[grn::pMoths] = 100; p[grn::pWindow] = 10; p[grn::pPitch] = 24; p[grn::pGlide] = 0; }
        else if (pi == (int) grn::presets().size() + 2) { p[grn::pPos] = 100; p[grn::pRun] = 1; p[grn::pSpeed] = 200; p[grn::pMoths] = 50; }
        else { p[grn::pPos] = 0; p[grn::pRun] = 1; p[grn::pSpeed] = -200; p[grn::pMoths] = 30; }
        d->setParams (p.data());
        double buf[8], rms = 0, pk = 0; bool nan = false; const int total = (int) (8 * sr);
        auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < total; ++i)
        {
            if ((i & 4095) == 0 && ! (pi < (int) grn::presets().size() && p[grn::pRun] > 0.5f)) { p[grn::pPos] = 100.0f * (float) std::fabs (std::sin (i / sr * 0.7)); d->setParams (p.data()); }   // scrub by hand
            d->process (0, 0, buf);
            if (! std::isfinite (buf[0]) || ! std::isfinite (buf[1])) nan = true;
            rms += buf[0] * buf[0] + buf[1] * buf[1]; pk = std::max (pk, std::max (std::abs (buf[0]), std::abs (buf[1])));
        }
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        printf ("%2d  rms=%.3f pk=%.2f  %.0f ms for 8 s (%.1f%% of one core) %s\n", pi, std::sqrt (rms / total / 2), pk, ms, ms / 80.0, nan ? "NAN" : "ok");
        if (nan) ++bad;
    }
    // 3. the same seed repeats
    {
        double sum[2] = { 0, 0 };
        for (int k = 0; k < 2; ++k)
        {
            std::vector<float> p; auto d = make (p); p[grn::pMoths] = 80; d->regenerate (99); d->setParams (p.data());
            double buf[8]; for (int i = 0; i < 96000; ++i) { d->process (0, 0, buf); sum[k] += buf[0] * (i % 7); }
        }
        printf ("seed repeats: %s\n", sum[0] == sum[1] ? "yes" : "NO"); if (sum[0] != sum[1]) ++bad;
    }
    printf (bad ? "FAIL\n" : "all ok\n");
    return bad;
}
