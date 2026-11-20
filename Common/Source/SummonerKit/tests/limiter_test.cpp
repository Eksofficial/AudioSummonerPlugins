// Limiter test. Build: g++ -std=c++17 -O2 -I Common/Source/SummonerKit Common/Source/SummonerKit/tests/limiter_test.cpp
// With -DHASH_ONLY it prints a checksum of the default limiter's output (compare before and after a kit change: it must not move).
#include "SkDsp.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <cstdint>

static double sineBass (int i, double hz, double a) { return a * std::sin (6.283185307179586 * hz * i / 48000.0); }

int main()
{
#ifdef HASH_ONLY
    sk::Limiter l; l.prepare (48000.0); l.setCeiling (0.89);
    uint64_t h = 1469598103934665603ull;
    for (int i = 0; i < 96000; ++i)
    {
        double io[2] = { sineBass (i, 45.0, 1.6) + sineBass (i, 3100.0, 0.5), sineBass (i, 61.0, 1.4) };
        l.process (io, 2);
        for (double v : io) { int64_t q = (int64_t) std::llround (v * 1.0e9); h = (h ^ (uint64_t) q) * 1099511628211ull; }
    }
    std::printf ("%llu\n", (unsigned long long) h);
    return 0;
#else
    int fails = 0;
    auto check = [&] (bool ok, const char* what, double a, double b) { std::printf ("%s %s (%.4g, %.4g)\n", ok ? "ok  " : "FAIL", what, a, b); if (! ok) ++fails; };
    const double ceil = 0.8913;   // -1 dB
    // a 40 Hz bass that hits: 200 ms at 0.6, then 125 ms at 1.6 (+5 dB over the ceiling), repeated. The distortion is what is left in the
    // loud part (after its first 20 ms) once the 40 Hz is fitted out, against its energy. The true peak is read over the whole run
    // with the output upsampled 8x.
    auto run = [&] (bool safe, double& distortion, double& truePk, double& gr)
    {
        sk::Limiter l; if (safe) l.prepareBassSafe (48000.0); else l.prepare (48000.0);
        l.setCeiling (ceil);
        const int period = 9600 + 6000, reps = 9, n = period * reps, lat = l.latency();
        std::vector<double> out ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            const bool loud = (i % period) >= 9600;
            double io[2] = { sineBass (i, 40.0, loud ? 1.6 : 0.6), 0.0 }; l.process (io, 1); out[(size_t) i] = io[0];
        }
        double resid = 0.0, tot = 0.0;
        for (int r = 2; r < reps - 1; ++r)
        {
            const int a = r * period + 9600 + lat + 960;   // the loud part as it leaves the limiter, after the first 20 ms
            double sc = 0, ss = 0, e = 0;
            for (int i = a; i < a + 4800; ++i) { const double w = 6.283185307179586 * 40.0 * i / 48000.0; sc += out[(size_t) i] * std::cos (w); ss += out[(size_t) i] * std::sin (w); e += out[(size_t) i] * out[(size_t) i]; }
            sc *= 2.0 / 4800.0; ss *= 2.0 / 4800.0;
            resid += std::max (0.0, e - 0.5 * (sc * sc + ss * ss) * 4800.0); tot += e;
        }
        distortion = std::sqrt (resid / tot);
        truePk = 0.0;
        for (int i = 2; i < n - 2; ++i)
            for (int q = 0; q < 8; ++q)
            {
                const double f = q / 8.0, p0 = out[(size_t) i - 1], p1 = out[(size_t) i], p2 = out[(size_t) i + 1], p3 = out[(size_t) i + 2];
                truePk = std::max (truePk, std::abs (p1 + 0.5 * f * (p2 - p0 + f * (2 * p0 - 5 * p1 + 4 * p2 - p3 + f * (3 * (p1 - p2) + p3 - p0)))));
            }
        gr = l.gainReduction();
    };
    double d0, t0, g0, d1, t1, g1;
    run (false, d0, t0, g0); run (true, d1, t1, g1);
    std::printf ("default limiter: distortion %.2f %%, true peak %.4f ; bass-safe: distortion %.2f %%, true peak %.4f\n", 100 * d0, t0, 100 * d1, t1);
    check (d1 < 0.6 * d0, "bass-safe adds far less distortion to a loud 40 Hz", d1, d0);
    check (t1 <= ceil * 1.003, "bass-safe holds the true peak at the ceiling", t1, ceil);
    // inter-sample peaks: a tone at a quarter of the sample rate, 45 degrees off the samples, 1.2 high: every sample is 0.85 (under the ceiling), the wave reaches 1.2
    {
        auto tpOf = [&] (bool safe) {
            sk::Limiter l; if (safe) l.prepareBassSafe (48000.0); else l.prepare (48000.0); l.setCeiling (ceil);
            std::vector<double> o (48000);
            for (int i = 0; i < 48000; ++i) { double io[2] = { 1.2 * std::sin (6.283185307179586 * 12000.0 * i / 48000.0 + 0.7853981633974483), 0.0 }; l.process (io, 1); o[(size_t) i] = io[0]; }
            double pk = 0; for (int i = 24000; i < 47990; ++i) for (int q = 0; q < 8; ++q) { const double f = q / 8.0, p0 = o[(size_t) i - 1], p1 = o[(size_t) i], p2 = o[(size_t) i + 1], p3 = o[(size_t) i + 2];
                pk = std::max (pk, std::abs (p1 + 0.5 * f * (p2 - p0 + f * (2 * p0 - 5 * p1 + 4 * p2 - p3 + f * (3 * (p1 - p2) + p3 - p0))))); }
            return pk; };
        const double a = tpOf (false), b = tpOf (true);
        std::printf ("quarter-rate tone: true peak %.3f (default) vs %.3f (bass-safe)\n", a, b);
        check (b <= ceil * 1.01 && a > ceil * 1.05, "bass-safe catches the peak between samples that the default misses", b, a);
    }
    // latency
    { sk::Limiter l; l.prepareBassSafe (48000.0); check (l.latency() == 384, "bass-safe latency is 8 ms", l.latency(), 384); }
    // silence in, silence out; no NaN with dc and impulses
    { sk::Limiter l; l.prepareBassSafe (48000.0); l.setCeiling (0.5); bool ok = true;
      for (int i = 0; i < 48000; ++i) { double io[2] = { i % 977 == 0 ? 3.0 : 0.0, i < 2000 ? 2.0 : 0.0 }; l.process (io, 2); if (! std::isfinite (io[0]) || std::abs (io[0]) > 0.5 + 1e-9 || std::abs (io[1]) > 0.5 + 1e-9) ok = false; }
      check (ok, "impulses and dc stay finite and under the ceiling", 0, 0); }
    // release: back to unity within about a second after a loud burst
    { sk::Limiter l; l.prepareBassSafe (48000.0); l.setCeiling (0.5);
      for (int i = 0; i < 4800; ++i) { double io[2] = { 2.0 * std::sin (i * 0.05), 0.0 }; l.process (io, 2); }
      for (int i = 0; i < 48000; ++i) { double io[2] = { 0.1, 0.1 }; l.process (io, 2); }
      check (l.gainReduction() > 0.98, "gain is back to unity after a burst", l.gainReduction(), 1.0); }
    std::printf (fails ? "\n%d FAILED\n" : "\nall ok\n", fails);
    return fails ? 1 : 0;
#endif
}
