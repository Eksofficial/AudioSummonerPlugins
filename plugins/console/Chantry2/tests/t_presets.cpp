// Chantry 2 presets (synthetic sounds): finite, under the ceiling, near the input's level, clearly heard, all different, CPU at 96 kHz.
// g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/console/Chantry2/Source plugins/console/Chantry2/tests/t_presets.cpp -o t && ./t
#include "ChantryDsp.h"
#include "ChantryPresets.h"
#include "SkPairMulti.h"
#include "TestSounds.h"
#include <atomic>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>
#include <thread>
using namespace chy; using Eng = sk::PairMulti<Dsp, true>;
int main()
{
    const auto& P = presets(); const int n = (int) P.size(); int fails = 0;
    const auto snd = tst::sounds (48000.0); std::vector<double> in; for (const auto& s : snd) { tst::Loud l; l.prepare (48000.0); for (size_t i = 0; i < s.size(); i += 2) l.add (s[i], s[i + 1]); in.push_back (l.db()); }
    struct Out { double lv[5] {}, mean = 0, chg = 0, peak = 0, tail = 0, cpu = 0; bool fin = true; std::vector<float> y; }; std::vector<Out> o ((size_t) n);
    std::atomic<int> next { 0 };
    auto work = [&] { for (int p; (p = next++) < n;)
    {
        auto& O = o[(size_t) p]; const auto v = sk::presetValues (P[(size_t) p], params(), kNumParams);
        for (int m = 0; m < 5; ++m)
        {
            auto e = std::make_unique<Eng>(); e->prepare (48000.0); e->regenerate (1); e->setParams (v.data()); e->reset(); tst::Loud l; l.prepare (48000.0); const auto& x = snd[(size_t) m]; const int N = (int) x.size() / 2; double d = 0, r = 0, te = 0;
            for (int i = 0; i < N + 48000; ++i)
            {
                if (i % 512 == 0) e->setTransport (120.0, i / 48000.0 * 2.0, true);
                double a = i < N ? x[(size_t) i * 2] : 0, b = i < N ? x[(size_t) i * 2 + 1] : 0, y[8]; const double q[8] { a, b }; e->processMulti (q, 2, y);
                if (! std::isfinite (y[0] + y[1])) O.fin = false;
                O.peak = std::max ({ O.peak, std::abs (y[0]), std::abs (y[1]) });
                if (i < N) { l.add (y[0], y[1]); if (i >= 72) for (int c = 0; c < 2; ++c) { const double z = x[(size_t) (i - 72) * 2 + (size_t) c]; d += (y[c] - z) * (y[c] - z); r += z * z; } if (m < 3 && i % 3 == 0) O.y.push_back ((float) y[0]); }
                else te += y[0] * y[0] + y[1] * y[1];
            }
            O.lv[m] = l.db() - in[(size_t) m]; O.mean += O.lv[m] / 5; O.chg += std::sqrt (d / r) / 5; O.tail += 10 * std::log10 (te / r * 4 + 1e-10) / 5;
        }
        auto e = std::make_unique<Eng>(); e->prepare (96000.0); e->regenerate (1); e->setParams (v.data()); e->reset(); const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 96000; ++i) { double q[8] { snd[3][(size_t) (i / 2) * 2], snd[3][(size_t) (i / 2) * 2 + 1] }, y[8]; e->processMulti (q, 2, y); }
        O.cpu = 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    } };
    std::vector<std::thread> th; for (int i = 0; i < 4; ++i) th.emplace_back (work); for (auto& t : th) t.join();
    for (int p = 0; p < n; ++p)
    {
        const auto& O = o[(size_t) p]; double md[5]; std::copy (O.lv, O.lv + 5, md); std::sort (md, md + 5); const bool ok = O.fin && O.peak <= 0.8925 && std::abs (md[2]) < 1.6 /* the middle of the five sounds: a filter preset rightly takes the hits or the whoosh away */ && O.chg > 0.15;
        std::printf ("%s %2d %-20s level %+.1f (%+.1f %+.1f %+.1f %+.1f %+.1f)  change %.2f  tail %+.0f dB  peak %.2f  cpu96 %.1f %%\n", ok ? "ok  " : "FAIL", p, P[(size_t) p].name, O.mean, O.lv[0], O.lv[1], O.lv[2], O.lv[3], O.lv[4], O.chg, O.tail, O.peak, O.cpu); if (! ok) ++fails;
        for (int q = 0; q < p; ++q) { double d = 0, r = 0; for (size_t i = 0; i < O.y.size(); ++i) { const double z = O.y[i] - o[(size_t) q].y[i]; d += z * z; r += O.y[i] * O.y[i]; } if (d < 0.02 * r) { std::printf ("FAIL %s and %s sound the same\n", P[(size_t) p].name, P[(size_t) q].name); ++fails; } }
    }
    if ((int) std::strlen (presetGroups()) != n) { std::printf ("FAIL groups\n"); ++fails; }
    std::printf ("%d presets, %d failed\n", n, fails); return fails;
}
