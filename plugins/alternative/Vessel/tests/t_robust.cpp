// Robustness: bad input must not poison the engine, and odd signals must stay finite and under the ceiling.
//   g++ -std=c++17 -O2 -Wall -Wextra -I Common/Source/SummonerKit -I plugins/alternative/Vessel/Source plugins/alternative/Vessel/tests/t_robust.cpp -o t_robust
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <vector>
#define private public   // (test 4 corrupts the engine's state on purpose, to prove it recovers)
#include "VesselDsp.h"
#undef private
using namespace vsl;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)

static std::vector<float> params (std::initializer_list<std::pair<int, float>> kv = {})
{
    std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    for (auto& k : kv) p[(size_t) k.first] = k.second;
    return p;
}
struct Out { std::vector<double> l, r; bool finite = true; double peak = 0; };
static Out render (const std::vector<float>& p, int n, double rate, const std::function<void (int, double&, double&)>& in)
{
    Dsp d; d.prepare (rate); d.setParams (p.data()); Out o; double b[sk::MaxOut];
    for (int i = 0; i < n; ++i)
    {
        double x = 0, y = 0; in (i, x, y); d.process (x, y, b);
        o.l.push_back (b[0]); o.r.push_back (b[1]);
        if (! std::isfinite (b[0]) || ! std::isfinite (b[1])) o.finite = false; else o.peak = std::max (o.peak, std::max (std::abs (b[0]), std::abs (b[1])));
    }
    return o;
}

int main()
{
    const double sr = 48000; const int n = (int) (2 * sr);
    const double bad[3] = { std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity() };
    const char* badName[3] = { "NaN", "+Inf", "-Inf" };
    const std::vector<float> sets[3] = {
        params(),
        params ({ { pAmount, -100 }, { pFocus, 100 }, { pSpeed, 100 }, { pSquash, 60 }, { pSplash, 50 }, { pHush, 40 }, { pLoudness, 50 }, { pHeat, 60 }, { pSizzle, 50 }, { pStorm, 50 } }),
        params ({ { pAmount, 100 }, { pBands, 1 }, { pLiquid, 3 }, { pHeat, 100 }, { pHeatStyle, 2 } }),
    };
    auto sig = [] (int i) { return 0.3 * std::sin (2 * M_PI * 220.0 * i / 48000.0) + 0.1 * std::sin (2 * M_PI * 3100.0 * i / 48000.0); };

    // 1. one bad input sample (left, right, or both) behaves exactly like a zero sample: finite, and the rest of the render identical
    int combos = 0;
    for (int si = 0; si < 3; ++si)
        for (int b = 0; b < 3; ++b)
            for (int ch = 0; ch < 3; ++ch)
            {
                const int at = 20000;
                auto hit = [&] (double badv) { return [&, badv] (int i, double& x, double& y) { x = y = sig (i); if (i == at) { if (ch != 1) x = badv; if (ch != 0) y = badv; } }; };
                auto zero = [&] (int i, double& x, double& y) { x = y = sig (i); if (i == at) { if (ch != 1) x = 0.0; if (ch != 0) y = 0.0; } };
                const Out a = render (sets[si], n, sr, hit (bad[b])), z = render (sets[si], n, sr, zero);
                ++combos;
                CHECK (a.finite, "set %d, %s on channel %d: output went non-finite", si, badName[b], ch);
                bool same = a.l == z.l && a.r == z.r;
                CHECK (same, "set %d, %s on channel %d: output differs from a zero sample", si, badName[b], ch);
            }
    printf ("1. bad input samples (NaN, +-Inf; L, R, both; 3 settings): %d combinations\n", combos);

    // 2. a burst of NaN (a plugin before this one failing for a block) and then a normal signal: finite at once, and back to the clean render
    {
        auto burst = [&] (int i, double& x, double& y) { x = y = (i >= 10000 && i < 10512) ? bad[0] : sig (i); };
        auto zeros = [&] (int i, double& x, double& y) { x = y = (i >= 10000 && i < 10512) ? 0.0 : sig (i); };
        const Out a = render (sets[1], n, sr, burst), z = render (sets[1], n, sr, zeros);
        CHECK (a.finite, "512-sample NaN burst: output went non-finite");
        CHECK (a.l == z.l && a.r == z.r, "512-sample NaN burst: output differs from 512 zeros");
        printf ("2. 512-sample NaN burst: %s\n", a.finite && a.l == z.l ? "same as zeros" : "DIFFERENT");
    }

    // 3. odd but legal signals: finite and never above the ceiling (1e-300 denormals, DC, full-scale square, fs/2, a +-100 spike)
    {
        struct Sig { const char* name; std::function<void (int, double&, double&)> f; };
        const Sig sigs[] = {
            { "denormals 1e-300", [] (int i, double& x, double& y) { x = y = (i & 1) ? 1e-300 : -1e-300; } },
            { "DC +1",            [] (int, double& x, double& y) { x = y = 1.0; } },
            { "DC -1",            [] (int, double& x, double& y) { x = y = -1.0; } },
            { "full-scale square",[] (int i, double& x, double& y) { x = y = ((i / 240) & 1) ? 1.0 : -1.0; } },
            { "fs/2",             [] (int i, double& x, double& y) { x = y = (i & 1) ? 1.0 : -1.0; } },
            { "spike +-100",      [] (int i, double& x, double& y) { x = y = i % 9600 == 0 ? 100.0 : (i % 9600 == 1 ? -100.0 : 0.0); } },
        };
        int k = 0;
        for (const auto& s : sigs)
            for (int si = 0; si < 3; ++si)
                for (double rate : { 44100.0, 96000.0 })
                {
                    const Out o = render (sets[si], (int) rate, rate, s.f); ++k;
                    const double ceil = std::pow (10.0, sets[si][(size_t) pCeiling] / 20.0);
                    CHECK (o.finite, "%s, set %d, %.0f Hz: non-finite", s.name, si, rate);
                    CHECK (o.peak <= ceil + 1e-9, "%s, set %d, %.0f Hz: peak %.4f above the ceiling %.4f", s.name, si, rate, o.peak, ceil);
                }
        printf ("3. odd signals: %d combinations\n", k);
    }

    // 4. a state that went non-finite by some other road (here put there by hand) is cleaned within a tick and the output never carries it
    {
        for (int what = 0; what < 4; ++what)
        {
            Dsp d; d.prepare (sr); d.setParams (sets[1].data()); double b[sk::MaxOut]; bool fin = true; double lastBad = -1;
            for (int i = 0; i < n; ++i)
            {
                if (i == 20000)
                {
                    const double nan = std::numeric_limits<double>::quiet_NaN();
                    if (what == 0) d.h[10] = nan; else if (what == 1) d.pw[3] = nan; else if (what == 2) d.zone[1].g = nan; else d.gDb[5] = nan;
                }
                const double x = sig (i); d.process (x, x, b);
                if (! std::isfinite (b[0]) || ! std::isfinite (b[1])) { fin = false; lastBad = i; }
            }
            CHECK (fin, "state poisoned by hand (%d): output went non-finite (last at %g)", what, lastBad);
            CHECK (std::abs (b[0]) > 1e-4, "state poisoned by hand (%d): no sound again after 1.5 s", what);
        }
        printf ("4. state poisoned by hand (tank, analyser, zone, band gain): recovers\n");
    }

    printf (fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails ? 1 : 0;
}
