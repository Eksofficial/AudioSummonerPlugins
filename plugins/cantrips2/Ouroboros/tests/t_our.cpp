// Offline test: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Ouroboros/Source plugins/cantrips2/Ouroboros/tests/t_our.cpp
#include <memory>
#include <cstdio>
#include <chrono>
#include "OuroborosDsp.h"

static std::vector<float> make (int kind, double sr, double secs)
{
    const int n = (int) (secs * sr); std::vector<float> a ((size_t) n); sk::Rng r; r.seed (7);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr; double v = 0;
        if (kind == 0) v = 0.4 * std::sin (6.2831853 * 220.0 * t * (1.0 + 0.01 * std::sin (t * 3.0))) * (1.0 - 0.6 * t / secs);   // fading tone
        else if (kind == 1) v = r.bip() * 0.3;                                                                                  // noise
        else if (kind == 2) { const double ph = std::fmod (t, 0.5); v = r.bip() * 0.6 * std::exp (-ph * 18.0) + 0.3 * std::sin (6.2831853 * 90.0 * ph) * std::exp (-ph * 10.0); } // drum pulse
        else if (kind == 3) v = 0.3 * std::sin (6.2831853 * 440.0 * t) + 0.2 * std::sin (6.2831853 * 660.0 * t + 1.0) + 0.05 * r.bip();   // chord
        else v = 0.5 * std::exp (-t * 3.0) * r.bip();                                                                           // single decaying hit
        a[(size_t) i] = (float) v;
    }
    return a;
}

int main()
{
    const double sr = 48000;
    const char* names[] = { "fading tone", "noise", "drum pulse", "chord", "one decaying hit" };
    int bad = 0;
    for (int kind = 0; kind < 5; ++kind)
        for (int cfg = 0; cfg < 6; ++cfg)
        {
            auto a = make (kind, sr, kind == 2 ? 4.2 : 6.0);
            our::LoopBuilder b; b.prepare ((int) (30 * sr));
            our::LoopBuilder::Spec sp;
            const double len[] = { 0, 2, 4, 0, 1, 2 }; const double seam[] = { .25, .25, .4, .1, .5, .05 };
            const double match[] = { .6, 1, .3, 1, .8, 0 }; const double smear[] = { .25, 0, 1, .5, .3, 0 };
            sp.lengthSec = len[cfg]; sp.seam = seam[cfg]; sp.match = match[cfg]; sp.smear = smear[cfg]; sp.start = cfg == 5 ? 0.5 : 0.0;
            auto t0 = std::chrono::steady_clock::now();
            b.begin (a.data(), (int) a.size(), sr, sp); b.run();
            const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
            if (! b.good()) { printf ("%-16s cfg%d FAILED\n", names[kind], cfg); ++bad; continue; }
            const int N = b.length();
            double mx = 0; bool nan = false;
            for (int i = 0; i < N; ++i) { if (! std::isfinite (b.out[(size_t) i])) nan = true; mx = std::max (mx, (double) std::abs (b.out[(size_t) i])); }
            // join: the step from the last sample to the first, against the typical step
            double typ = 0; for (int i = 1; i < N; ++i) typ += std::abs (b.out[(size_t) i] - b.out[(size_t) i - 1]);
            typ /= N - 1;
            const double jump = std::abs (b.out[0] - b.out[(size_t) N - 1]);
            // level around the seam vs elsewhere (rms of 50 ms windows)
            auto rms = [&] (int from, int w) { double s = 0; for (int i = 0; i < w; ++i) { double v = b.out[(size_t) ((from + i) % N)]; s += v * v; } return std::sqrt (s / w); };
            const int w = (int) (0.05 * sr);
            printf ("%-16s cfg%d N=%.3fs X=%.2fs ncc=%.2f  wrapJump/typ=%.2f  rms@wrap=%.3f rms@seam=%.3f rms@mid=%.3f  max=%.2f  %.0f ms %s\n", names[kind], cfg, N / sr, b.seamLength() / sr, b.joinScore(),
                    jump / std::max (1e-9, typ), rms (N - w / 2, w), rms (b.seamLength() / 2 - w / 2, w), rms (N / 2, w), mx, ms, nan ? "NAN" : "");
            if (nan) ++bad;
        }

    // the live engine: builds in slices while processing, then plays the loop
    {
        auto a = make (3, sr, 5.0);
        auto d = std::make_unique<our::Dsp>(); d->prepare (sr); d->setOutput (sk::OutMode::stereo, 0);
        std::vector<float> p (our::kNumParams); for (int i = 0; i < our::kNumParams; ++i) p[(size_t) i] = our::kParams[i].def;
        p[our::pPass] = 0;
        d->setParams (p.data());
        std::copy (a.begin(), a.end(), d->memAudio().begin());
        d->memMeta()[0] = (float) a.size(); d->memMeta()[1] = 0.4f; d->memMeta()[2] = 1.0f; d->memorySwapped();
        d->command (our::cmdPlay);
        double o[8], rmsv = 0; bool nan = false; int firstOut = -1;
        for (int i = 0; i < (int) (3 * sr); ++i)
        {
            d->process (0, 0, o);
            if (! std::isfinite (o[0])) nan = true;
            if (firstOut < 0 && std::abs (o[0]) > 1e-4) firstOut = i;
            if (i > (int) (2 * sr)) rmsv += o[0] * o[0];
        }
        our::Dsp::View v; d->fillView (v);
        printf ("live: first sound at %.0f ms, rms %.3f, loop %.2fs seam %.2fs join %.2f, playing=%d %s\n", firstOut * 1000.0 / sr, std::sqrt (rmsv / sr), v.loopSec, v.seamSec, v.join, (int) v.playing, nan ? "NAN" : "ok");
        if (nan || firstOut < 0) ++bad;
    }
    printf (bad ? "FAIL\n" : "all ok\n");
    return bad;
}
