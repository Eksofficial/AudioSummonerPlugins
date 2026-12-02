// Offline test: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Penrose/Source plugins/cantrips2/Penrose/tests/t_pen.cpp
#include <memory>
#include <cstdio>
#include <chrono>
#include <vector>
#include "PenroseDsp.h"
#include <xmmintrin.h>
#include <pmmintrin.h>

static const double sr = 48000;

static std::vector<float> source (int kind, double secs)
{
    const int n = (int) (secs * sr); std::vector<float> a ((size_t) n); sk::Rng r; r.seed (11);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr; double v = 0;
        if (kind == 0) v = 0.4 * std::sin (6.2831853 * 220.0 * t);                                                                  // a tone
        else if (kind == 1) v = r.bip() * 0.3;                                                                                       // noise
        else if (kind == 2) { const double ph = std::fmod (t, 0.5); v = r.bip() * 0.6 * std::exp (-ph * 18.0) + 0.3 * std::sin (6.2831853 * 90.0 * ph) * std::exp (-ph * 10.0); }   // drums
        else if (kind == 3) v = 0.25 * std::sin (6.2831853 * 261.6 * t) + 0.2 * std::sin (6.2831853 * 329.6 * t) + 0.2 * std::sin (6.2831853 * 392.0 * t) + 0.02 * r.bip();   // a chord
        else v = (std::fmod (t, 2.0) < 0.05) ? r.bip() * 0.8 : 0.0;                                                                  // a click burst
        a[(size_t) i] = (float) v;
    }
    return a;
}

static std::vector<float> defaults()
{
    std::vector<float> p ((size_t) pen::kNumParams);
    for (int i = 0; i < pen::kNumParams; ++i) p[(size_t) i] = pen::kParams[i].def;
    return p;
}

static std::unique_ptr<pen::Dsp> make (const std::vector<float>& p)
{
    auto d = std::make_unique<pen::Dsp>(); d->prepare (sr); d->setOutput (sk::OutMode::stereo, 0); d->setParams (p.data());
    return d;
}

static std::vector<double> run (pen::Dsp& d, const std::vector<float>& in, bool right = false)
{
    std::vector<double> o (in.size()); double buf[8];
    for (size_t i = 0; i < in.size(); ++i) { d.process (in[i], in[i] * 0.9, buf); o[i] = right ? buf[1] : buf[0]; }
    return o;
}

static void peaks (const std::vector<double>& o, double t, const char* tag)
{
    const int W = 8192, s0 = (int) (t * sr);
    std::vector<double> mag (300);
    for (int b = 0; b < 300; ++b)
    {
        const double f = 80 * std::pow (2.0, b / 300.0 * 6.0); double re = 0, im = 0;
        for (int i = 0; i < W; ++i) { const double x = o[(size_t) (s0 + i)] * (0.5 - 0.5 * std::cos (6.2831853 * i / W)); re += x * std::cos (6.2831853 * f * i / sr); im += x * std::sin (6.2831853 * f * i / sr); }
        mag[(size_t) b] = std::sqrt (re * re + im * im) / W;
    }
    printf ("  %s t=%.2f peaks:", tag, t);
    for (int b = 1; b < 299; ++b) if (mag[(size_t) b] > mag[(size_t) b - 1] && mag[(size_t) b] >= mag[(size_t) b + 1] && mag[(size_t) b] > 0.004) printf (" %.0f", 80 * std::pow (2.0, b / 300.0 * 6.0));
    printf ("\n");
}

int main()
{
    _mm_setcsr (_mm_getcsr() | 0x8040);   // flush denormals, as the plugin does (juce::ScopedNoDenormals)
    int bad = 0;
    const char* names[] = { "tone", "noise", "drums", "chord", "clicks" };

    // 1. Mix 0 is the input, late by the reported latency (minus the limiter's)
    {
        auto p = defaults(); p[pen::pMix] = 0; auto d = make (p);
        auto in = source (3, 1.0); auto o = run (*d, in);
        double bestE = 1e9; int bestLag = 0;
        for (int lag = 2000; lag < 4000; ++lag)
        {
            double e = 0, s = 0;
            for (int i = 20000; i < 30000; i += 3) { const double x = o[(size_t) i], y = in[(size_t) (i - lag)] * 0.8; e += (x - y) * (x - y); s += y * y; }
            if (e / s < bestE) { bestE = e / s; bestLag = lag; }
        }
        printf ("mix 0: output = input late by %d samples (engine latency %d incl. limiter), error %.5f %s\n", bestLag, d->getLatencySamples(), bestE, bestE < 0.01 ? "ok" : "BAD");
        if (bestE >= 0.01) ++bad;
    }

    // 2. Stack mode on a tone: the peaks climb (7 st/s default)
    {
        auto p = defaults(); p[pen::pClimb] = 12; p[pen::pReach] = 6; p[pen::pSpread] = 0; auto d = make (p);
        auto in = source (0, 6.0); auto o = run (*d, in);
        printf ("stack on a 220 Hz tone, 12 st/s:\n");
        for (double t : { 3.0, 3.25, 3.5 }) peaks (o, t, "");
    }

    // 3. Sweep mode on noise: a rising peak
    {
        auto p = defaults(); p[pen::pWeave] = 100; p[pen::pClimb] = 12; p[pen::pSharp] = 80; p[pen::pSpread] = 0; auto d = make (p);
        auto in = source (1, 6.0); auto o = run (*d, in);
        printf ("sweep on noise, 12 st/s:\n");
        for (double t : { 3.0, 3.25, 3.5 }) peaks (o, t, "");
    }

    // 4. every preset x every source: no NaN, level, CPU
    for (int kind = 0; kind < 5; ++kind)
    {
        auto in = source (kind, 6.0);
        double worstCpu = 0, minRms = 1e9, maxRms = 0, maxPk = 0; int nanCount = 0;
        for (int pi = 0; pi < (int) pen::presets().size(); ++pi)
        {
            auto p = defaults(); for (auto& kv : pen::presets()[(size_t) pi].values) p[(size_t) kv.first] = kv.second;
            auto d = make (p);
            auto t0 = std::chrono::steady_clock::now();
            auto o = run (*d, in);
            const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
            double e = 0, pk = 0; bool nan = false;
            for (size_t i = 0; i < o.size(); ++i) { if (! std::isfinite (o[i])) nan = true; if (i > 24000) { e += o[i] * o[i]; pk = std::max (pk, std::abs (o[i])); } }
            const double rms = std::sqrt (e / (o.size() - 24000));
            worstCpu = std::max (worstCpu, ms / 60.0); minRms = std::min (minRms, rms); maxRms = std::max (maxRms, rms); maxPk = std::max (maxPk, pk);
            if (nan) { ++nanCount; printf ("  NAN in preset %d (%s) on %s\n", pi, pen::presets()[(size_t) pi].name, names[kind]); }
        }
        printf ("%-7s all %d presets: rms %.3f..%.3f  peak <= %.2f  worst CPU %.1f%% of a core  %s\n", names[kind], (int) pen::presets().size(), minRms, maxRms, maxPk, worstCpu, nanCount ? "NAN" : "ok");
        bad += nanCount;
    }

    // 5. extremes: everything up, loudest feedback, tiny and huge echo, all reaches, freeze
    {
        int nanCount = 0;
        for (int cfg = 0; cfg < 8; ++cfg)
        {
            auto p = defaults();
            p[pen::pClimb] = cfg & 1 ? 48.0f : 0.0f; p[pen::pReach] = cfg & 2 ? 8.0f : 3.0f; p[pen::pFeed] = 90; p[pen::pEcho] = cfg & 4 ? 60.0f : 1000.0f;
            p[pen::pWeave] = cfg % 3 * 50.0f; p[pen::pSharp] = 100; p[pen::pBell] = 100; p[pen::pMix] = 100; p[pen::pCentre] = cfg & 1 ? 12.0f : -12.0f;
            auto d = make (p); auto in = source (cfg % 5, 8.0); auto o = run (*d, in);
            double pk = 0; bool nan = false; for (double v : o) { if (! std::isfinite (v)) nan = true; pk = std::max (pk, std::abs (v)); }
            printf ("extreme %d: peak %.2f %s\n", cfg, pk, nan ? "NAN" : "ok");
            if (nan || pk > 1.5) ++nanCount;
        }
        bad += nanCount;
    }

    // 6. Freeze: after the input stops, the climbing sound keeps going at a steady level, in both Stack and Sweep
    for (int weave : { 0, 100 })
    {
        auto p = defaults(); p[pen::pWeave] = (float) weave; p[pen::pFreeze] = 0; auto d = make (p);
        auto in = source (3, 4.0);
        for (int i = (int) (1.5 * sr); i < (int) in.size(); ++i) in[(size_t) i] = 0.0f;       // the input stops at 1.5 s
        std::vector<double> o (in.size()); double buf[8];
        for (size_t i = 0; i < in.size(); ++i)
        {
            if (i == (size_t) (1.4 * sr)) { p[pen::pFreeze] = 1; d->setParams (p.data()); }
            d->process (in[i], in[i], buf); o[i] = buf[0];
        }
        auto rms = [&] (double t) { double e = 0; const int s0 = (int) (t * sr), L = (int) (0.25 * sr); for (int i = 0; i < L; ++i) e += o[(size_t) (s0 + i)] * o[(size_t) (s0 + i)]; return std::sqrt (e / L); };
        const double a = rms (2.0), b = rms (3.5);
        printf ("freeze (%s): level at 2.0 s %.3f, at 3.5 s %.3f %s\n", weave ? "sweep" : "stack", a, b, (a > 0.01 && b > 0.5 * a) ? "holds" : "DIES");
        if (! (a > 0.01 && b > 0.5 * a)) ++bad;
    }

    // 7. Sync: the climb is the song position, so the same position gives the same sound, and jumping back repeats it exactly
    {
        auto p = defaults(); p[pen::pSync] = 1; p[pen::pBars] = 1; p[pen::pSpread] = 0; p[pen::pFeed] = 0;
        auto in = source (0, 3.0);
        std::vector<std::vector<double>> r2;
        for (int pass = 0; pass < 2; ++pass)
        {
            auto d = make (p);
            if (pass == 1) { double w[8]; for (int i = 0; i < 20000; ++i) d->process (0.1, 0.1, w); }   // a different history before the same transport position
            std::vector<double> o; double buf[8];
            for (size_t i = 0; i < in.size(); ++i)
            {
                if (i % 480 == 0) d->setTransport (120.0, 8.0 + (double) i / sr * 2.0, true);          // 120 bpm: 2 beats per second, from beat 8
                d->process (in[i], in[i], buf); o.push_back (buf[0]);
            }
            r2.push_back (o);
        }
        // the shifters' grain phase differs with history, so compare the climb, not the samples: both must show the same peaks
        printf ("sync (1 bar per octave, 120 bpm = 2 s per octave):\n");
        peaks (r2[0], 1.0, "pass A"); peaks (r2[1], 1.0, "pass B");
        peaks (r2[0], 2.0, "pass A"); peaks (r2[1], 2.0, "pass B");
    }

    // 2.0 audit: a 440 Hz tone through the stack must climb (or fall) for ever: the chroma of the strongest partial advances at the Climb rate, 19 steps of 0.5 s in a row
    for (int dir = 0; dir < 2; ++dir)
    {
        const double SR2 = 48000.0; auto d = std::make_unique<pen::Dsp>(); d->prepare (SR2); d->setOutput (sk::OutMode::stereo, 0);
        float p[pen::kNumParams]; for (int i = 0; i < pen::kNumParams; ++i) p[i] = pen::kParams[i].def;
        p[pen::pClimb] = 7; p[pen::pWeave] = 0; p[pen::pDir] = (float) dir; p[pen::pMix] = 100; p[pen::pSpread] = 0; d->setParams (p);
        const int N = (int) (12 * SR2); std::vector<double> y ((size_t) N); double o[8];
        for (int i = 0; i < N; ++i) { const double x = 0.3 * std::sin (6.2831853 * 440 * i / SR2); d->process (x, x, o); y[(size_t) i] = o[0]; }
        double prev = -1; int ok = 0, cnt = 0;
        for (double t0 = 2; t0 + 0.5 <= 12; t0 += 0.5)
        {
            const int a = (int) (t0 * SR2), n = (int) (0.5 * SR2); double best = -1; int bi = 0;
            for (int b = 0; b < 48; ++b)
            {
                double acc = 0;
                for (int oc = 0; oc < 7; ++oc) { const double f = 55 * std::pow (2.0, oc + b / 48.0); double re = 0, im = 0; for (int i = 0; i < n; i += 2) { const double w = 0.5 - 0.5 * std::cos (6.2831853 * i / n), ph = 6.2831853 * f * (a + i) / SR2; re += w * y[(size_t) (a + i)] * std::cos (ph); im += w * y[(size_t) (a + i)] * std::sin (ph); } acc += re * re + im * im; }
                if (acc > best) { best = acc; bi = b; }
            }
            const double phi = bi / 48.0;
            if (prev >= 0) { double dphi = phi - prev; if (dphi < -0.5) dphi += 1; if (dphi > 0.5) dphi -= 1; ++cnt; if (dphi * (dir == 1 ? -1 : 1) > 0) ++ok; }
            prev = phi;
        }
        printf ("endless %s on a 440 Hz tone: the chroma moves the right way in %d of %d steps %s\n", dir ? "fall" : "rise", ok, cnt, ok == cnt ? "ok" : "FAIL");
        if (ok != cnt) bad = true;
    }
    printf (bad ? "FAIL\n" : "all ok\n");
    return bad;
}
