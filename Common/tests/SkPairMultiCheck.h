#pragma once
// Offline check for sk::PairMulti (SkPairMulti.h) on any stereo engine: plain C++, no JUCE.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/<group>/<Plugin>/Source plugins/<group>/<Plugin>/tests/t_multi.cpp
// What it checks, for every parameter set you give it:
//   stereo: out[0], out[1] are bit for bit the bare engine, out[2..7] are 0
//   mono:   out[0] is bit for bit the bare engine fed L = R, the rest 0
//   6 and 8 channels: every pair is bit for bit its own bare engine (seeds as PairMulti::seedFor), the LFE is the input delayed by the
//   latency when kLfePass, unused slots are 0
//   every sample finite; the CPU of 7.1 against real time
#include "SkPairMulti.h"
#include <chrono>
#include <memory>
#include <string>
#include <cstdio>
#include <cstring>
#include <vector>

namespace sk { namespace pmcheck
{
    struct Rng { unsigned s; double next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (double) (s & 0xFFFFFF) / 8388608.0 - 1.0; } };

    inline void makeInput (std::vector<double>* ch, int n, double sr)
    {
        for (int k = 0; k < 8; ++k)
        {
            ch[k].assign ((size_t) n, 0.0);
            Rng r { 0x1234567u + 7919u * (unsigned) k };
            for (int i = 0; i < n; ++i)
            {
                const double t = (double) i / sr;
                const double env = 0.5 + 0.5 * std::sin (6.2831853 * (0.7 + 0.3 * k) * t);
                ch[k][(size_t) i] = 0.25 * env * std::sin (6.2831853 * (110.0 * (k + 1)) * t) + 0.08 * r.next() * (0.3 + env);
            }
        }
    }

    template <class D, bool kLfePass>
    int run (const char* name, const std::vector<std::vector<float>>& sets, unsigned seed = 1234u, double sr = 48000.0, double seconds = 2.5)
    {
        using M = sk::PairMulti<D, kLfePass>;
        int fails = 0, checks = 0;
        auto check = [&] (bool ok, const char* what, int set)
        {
            ++checks;
            if (! ok) { ++fails; std::printf ("FAIL  %s, parameter set %d: %s\n", name, set, what); }
        };
        const int n = (int) (sr * seconds);
        std::vector<double> in[8];
        makeInput (in, n, sr);

        for (size_t s = 0; s < sets.size(); ++s)
        {
            const float* v = sets[s].data();
            const int si = (int) s;
            auto prepMulti = [&] (M& m) { m.prepare (sr); m.setOutput (sk::OutMode::stereo, 0.0); m.regenerate (seed); m.setParams (v); m.reset(); };
            auto prepSingle = [&] (D& e, int pair) { e.prepare (sr); e.setOutput (sk::OutMode::stereo, 0.0); e.regenerate (M::seedFor (seed, pair)); e.setParams (v); e.reset(); };

            for (int layout : { 1, 2, 6, 8 })
            {
                auto m = std::make_unique<M>();
                prepMulti (*m);
                std::vector<std::unique_ptr<D>> e;
                for (int p = 0; p < 5; ++p) { e.push_back (std::make_unique<D>()); prepSingle (*e[(size_t) p], p); }
                const int pairs = layout >= 8 ? 5 : (layout >= 6 ? 4 : 1);
                static const int a[5] = { 0, 2, 3, 4, 6 }, b[5] = { 1, -1, -1, 5, 7 };
                const int lat = e[0]->getLatencySamples();
                bool same = true, zeros = true, finite = true, latOk = true;
                double x[8], out[8], ev[sk::MaxOut];
                for (int i = 0; i < n; ++i)
                {
                    for (int k = 0; k < 8; ++k) x[k] = in[k][(size_t) i];
                    m->processMulti (x, layout, out);
                    double want[8] = {};
                    for (int p = 0; p < pairs; ++p)
                    {
                        const double l = x[a[p]], r = (layout >= 2 && b[p] >= 0) ? x[b[p]] : l;
                        if constexpr (kLfePass) if (p == 2) { want[3] = i - lat >= 0 ? in[3][(size_t) (i - lat)] : 0.0; continue; }
                        e[(size_t) p]->process (l, r, ev);
                        want[a[p]] = ev[0];
                        if (b[p] >= 0 && layout >= 2) want[b[p]] = ev[1];
                    }
                    for (int k = 0; k < 8; ++k)
                    {
                        const int slots = layout >= 8 ? 8 : (layout >= 6 ? 6 : layout);
                        if (k < slots) { if (! (out[k] == want[k])) same = false; if (kLfePass && k == 3 && ! (out[k] == want[k])) latOk = false; }
                        else if (out[k] != 0.0) zeros = false;
                        if (! std::isfinite (out[k])) finite = false;
                    }
                }
                const std::string tag = std::to_string (layout) + " channel(s)";
                check (same, (tag + ": a pair differs from its own bare engine").c_str(), si);
                check (zeros, (tag + ": an unused slot is not 0").c_str(), si);
                check (finite, (tag + ": a sample is not finite").c_str(), si);
                (void) latOk;
            }
        }

        // CPU at 7.1 on the first parameter set (the engine's work only: the input is made beforehand)
        {
            auto m = std::make_unique<M>();
            m->prepare (sr); m->setOutput (sk::OutMode::stereo, 0.0); m->regenerate (seed); m->setParams (sets[0].data()); m->reset();
            double x[8], out[8];
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < n; ++i) { for (int k = 0; k < 8; ++k) x[k] = in[k][(size_t) i]; m->processMulti (x, 8, out); }
            const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            std::printf ("%s: 7.1 uses %.1f %% of one core (%d sets, %d checks)\n", name, 100.0 * sec / seconds, (int) sets.size(), checks);
        }
        std::printf ("%s: %s\n", name, fails == 0 ? "all passed" : "FAILED");
        return fails == 0 ? 0 : 1;
    }
}}
