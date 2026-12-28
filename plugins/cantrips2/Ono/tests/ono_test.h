#pragma once
// Helpers for Ono's offline tests. Build: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Ono/Source plugins/cantrips2/Ono/tests/<test>.cpp -lpthread
#include "OnoDsp.h"
#include <atomic>
#include <cstdio>
#include <thread>

inline std::atomic<int> fails { 0 }, checks { 0 };
#define CHECK(ok, ...) do { ++checks; if (! (ok)) { ++fails; std::printf ("FAIL %s:%d ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::puts (""); } } while (0)
inline int done (const char* name) { std::printf ("%s: %d checks, %d failed\n", name, (int) checks, (int) fails); return fails ? 1 : 0; }

// A made-up shout: glottal pulses through three resonances, a pitch that rises and falls, some hiss. Not a real voice.
inline std::vector<float> shout (double sr, double seconds, double hz, double peak, uint64_t seed)
{
    ono::Rng r (seed);
    const int n = (int) (seconds * sr);
    std::vector<float> x ((size_t) n);
    double ph = 0.0, s[3][2] = {}, top = 1.0e-9;
    const double F[3] = { 640.0, 1150.0, 2500.0 }, B[3] = { 90.0, 120.0, 200.0 };
    for (int i = 0; i < n; ++i)
    {
        const double u = (double) i / n, f = hz * std::pow (2.0, (4.0 * std::sin (3.1 * u) - 3.0 * u) / 12.0);
        ph += f / sr;
        double in = 0.02 * r.gauss();
        if (ph >= 1.0) { ph -= 1.0; in += 1.0 + 0.1 * r.gauss(); }
        double y = 0.0;
        for (int k = 0; k < 3; ++k)
        {
            const double R = std::exp (-ono::kPiOno * B[k] / sr), c = 2.0 * R * std::cos (2.0 * ono::kPiOno * F[k] / sr), v = in + c * s[k][0] - R * R * s[k][1];
            s[k][1] = s[k][0]; s[k][0] = v; y += v / (k + 1);
        }
        x[(size_t) i] = (float) (y * std::min (1.0, u / 0.03) * std::min (1.0, (1.0 - u) / 0.25));
        top = std::max (top, (double) std::abs (x[(size_t) i]));
    }
    for (auto& v : x) v *= (float) (peak / top);
    return x;
}
inline void add (std::vector<float>& to, const std::vector<float>& x) { to.insert (to.end(), x.begin(), x.end()); }
inline void quiet (std::vector<float>& to, double sr, double s) { to.insert (to.end(), (size_t) (s * sr), 0.0f); }
