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
            sp.end = len[cfg] > 0 ? len[cfg] / (kind == 2 ? 4.2 : 6.0) : 1.0; sp.seam = seam[cfg]; sp.match = match[cfg]; sp.smear = smear[cfg]; sp.start = cfg == 5 ? 0.5 : 0.0;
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

    // Breathe and Ghost: same length as the plain loop, no NaN, level held, a clean wrap, and 0 is exactly the plain loop
    for (int kind : { 0, 1, 3 })
    {
        auto a = make (kind, sr, 6.0);
        our::LoopBuilder::Spec sp; sp.end = 4.0 / 6.0; sp.seam = 0.3; sp.match = 0.9; sp.smear = 0.3;
        our::LoopBuilder plain; plain.prepare ((int) (30 * sr)); plain.begin (a.data(), (int) a.size(), sr, sp); plain.run();
        const struct { double br, gh; } sets[4] = { { 0.5, 0.0 }, { 1.0, 0.0 }, { 0.0, 0.7 }, { 1.0, 1.0 } };
        for (auto& st : sets)
        {
            our::LoopBuilder b; b.prepare ((int) (30 * sr)); auto s2 = sp; s2.breathe = st.br; s2.ghost = st.gh;
            auto t0 = std::chrono::steady_clock::now();
            b.begin (a.data(), (int) a.size(), sr, s2); b.run();
            const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
            const int N = b.length(); bool nan = false; double e = 0, ep = 0, mx = 0, typ = 0;
            for (int i = 0; i < N; ++i) { const double v = b.out[(size_t) i]; if (! std::isfinite (v)) nan = true; e += v * v; mx = std::max (mx, std::abs (v)); if (i) typ += std::abs (v - b.out[(size_t) i - 1]); }
            for (int i = 0; i < plain.length(); ++i) ep += (double) plain.out[(size_t) i] * plain.out[(size_t) i];
            typ /= N - 1;
            const double jump = std::abs (b.out[0] - b.out[(size_t) N - 1]);
            const bool same = N == plain.length() && b.good();
            const double lvl = std::sqrt (e / N) / std::max (1e-9, std::sqrt (ep / plain.length()));
            printf ("%-12s breathe %.1f ghost %.1f: N=%d (%s) rms %.3f vs plain %.3f  max %.2f  wrapJump/typ %.2f  %.0f ms %s\n", names[kind], st.br, st.gh, N, same ? "same length" : "LENGTH DIFFERS", std::sqrt (e / N), std::sqrt (ep / plain.length()), mx, jump / std::max (1e-9, typ), ms, nan ? "NAN" : "ok");
            if (nan || ! same || jump / std::max (1e-9, typ) > 8.0 || lvl < 0.6 || lvl > 1.5) ++bad;
            // it actually changed the loop
            bool diff = false; for (int i = 0; i < N && ! diff; ++i) diff = b.out[(size_t) i] != plain.out[(size_t) i];
            if (! diff) { printf ("  not different from the plain loop\n"); ++bad; }
        }
        // 0 / 0 is exactly the plain loop
        our::LoopBuilder z; z.prepare ((int) (30 * sr)); z.begin (a.data(), (int) a.size(), sr, sp); z.run();
        bool eq = z.length() == plain.length(); for (int i = 0; eq && i < z.length(); ++i) eq = z.out[(size_t) i] == plain.out[(size_t) i];
        printf ("%-12s breathe 0 ghost 0 is the plain loop: %s\n", names[kind], eq ? "yes" : "NO"); if (! eq) ++bad;
    }
    // the live engine with Breathe and Ghost: builds in slices, then plays
    {
        auto a = make (3, sr, 5.0);
        auto d = std::make_unique<our::Dsp>(); d->prepare (sr); d->setOutput (sk::OutMode::stereo, 0);
        std::vector<float> p (our::kNumParams); for (int i = 0; i < our::kNumParams; ++i) p[(size_t) i] = our::kParams[i].def;
        p[our::pBreathe] = 60; p[our::pGhost] = 40;
        d->setParams (p.data());
        std::copy (a.begin(), a.end(), d->memAudio().begin());
        d->memMeta()[0] = (float) a.size(); d->memMeta()[1] = 0.4f; d->memMeta()[2] = 1.0f; d->memorySwapped();
        d->command (our::cmdPlay);
        double o[8], rmsv = 0; bool nan = false; int firstOut = -1;
        auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < (int) (30 * sr); ++i)
        {
            d->process (0, 0, o);
            if (! std::isfinite (o[0])) nan = true;
            if (firstOut < 0 && std::abs (o[0]) > 1e-4) firstOut = i;
            if (i > (int) (28 * sr)) rmsv += o[0] * o[0];
        }
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        our::Dsp::View v; d->fillView (v);
        printf ("live+breathe: first sound at %.0f ms, rms %.3f, loop %.2fs, playing=%d, 30 s took %.0f ms (%.1f%% of one core) %s\n", firstOut * 1000.0 / sr, std::sqrt (rmsv / (2 * sr)), v.loopSec, (int) v.playing, ms, ms / 300.0, nan ? "NAN" : "ok");
        if (nan || firstOut < 0) ++bad;
    }
    printf (bad ? "FAIL\n" : "all ok\n");
    return bad;
}
