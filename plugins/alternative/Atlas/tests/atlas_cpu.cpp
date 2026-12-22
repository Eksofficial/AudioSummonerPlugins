// Atlas CPU harness: the worst case (8 moving sources, 4 rooms, 6 animated doors, 4 objects, a courtyard, a walking listener) per block.
// Prints the worst block, the 99.9th percentile and the mean as a fraction of the block's real time. Synthetic, timing depends on the machine.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Atlas/Source plugins/alternative/Atlas/tests/atlas_cpu.cpp -o atlas_cpu
// ./atlas_cpu [sr=48000] [block=512] [seconds=6] [extra: "all3" turns Coupling, Tail Position and Routes 3 on (when the build has them)]
#include "AtlasDsp.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
using namespace atl;

#ifndef ATL_FRAMES
#define ATL_FRAMES 1   // 0: one sample at a time (engines before 1.23.2)
#endif
#ifndef ATL_HAVE_ROOMS2
#define ATL_HAVE_ROOMS2 0
#endif

int main (int argc, char** argv)
{
    const double sr = argc > 1 ? std::atof (argv[1]) : 48000.0;
    const int block = argc > 2 ? std::atoi (argv[2]) : 512;
    const double secs = argc > 3 ? std::atof (argv[3]) : 6.0;
    const bool all3 = argc > 4 && std::strstr (argv[4], "all3") != nullptr;
    const bool heavy = argc > 4 && std::strstr (argv[4], "heavy") != nullptr;   // every source and the listener in one room (all echoes live)

    std::vector<float> p ((size_t) numParams());
    for (int i = 0; i < numParams(); ++i) p[(size_t) i] = params()[i].def;
    Vals v;
    room (v, 0, 0, 0, 12, 9, 4, sk::room::MatPlaster, sk::room::MatFlagstone, sk::room::MatWood);
    room (v, 1, 12, 0, 12, 9, 6, sk::room::MatStone, sk::room::MatStone, sk::room::MatVaultedStone);
    room (v, 2, 0, 9, 12, 9, 3, sk::room::MatTapestry, sk::room::MatCarpet, sk::room::MatPlaster);
    room (v, 3, 12, 9, 12, 9, 5, sk::room::MatWood, sk::room::MatWood, sk::room::MatWood);
    door (v, 0, 12.f, 4.5f, 1.2f, 1.f); door (v, 1, 6.f, 9.f, 1.2f, 1.f); door (v, 2, 18.f, 9.f, 1.2f, 1.f);
    door (v, 3, 12.f, 13.5f, 1.2f, 1.f); door (v, 4, 0.f, 4.5f, 1.2f, 1.f); door (v, 5, 24.f, 13.5f, 1.2f, 1.f);
    if (! heavy) { object (v, 0, 5, 3, 1, 1, sk::room::MatStone); object (v, 1, 17, 3, 1, 1, sk::room::MatWood); object (v, 2, 5, 12, 1, 1, sk::room::MatMetal); object (v, 3, 17, 12, 1, 1, sk::room::MatStone); }
    else { object (v, 0, 15, 3, 1, 1, sk::room::MatStone); object (v, 1, 20, 3, 1, 1, sk::room::MatWood); object (v, 2, 15, 6, 1, 1, sk::room::MatMetal); object (v, 3, 20, 6, 1, 1, sk::room::MatStone); }
    for (auto& kv : v) p[(size_t) kv.first] = kv.second;
    p[(size_t) pOutdoor] = 1; p[(size_t) pEchoOn] = 1; p[(size_t) pDoppler] = 1; p[(size_t) pEarlyOrder] = 3; p[(size_t) pKeepLevel] = 0;
    p[(size_t) pPathOn] = heavy ? 0 : 1; p[(size_t) pPathCount] = 4; p[(size_t) pPathLoop] = loopLoop;
    if (heavy) { p[(size_t) pLisX] = 16.f; p[(size_t) pLisY] = 4.f; }
    const float wx[4] = { 3, 20, 20, 3 }, wy[4] = { 3, 3, 15, 15 };
    for (int w = 0; w < 4; ++w) { p[(size_t) pWay (w, 0)] = wx[w]; p[(size_t) pWay (w, 1)] = wy[w]; p[(size_t) pWay (w, 2)] = 4.f * (float) w; }
    for (int s = 0; s < kSources; ++s) p[(size_t) pSource (s, sfOn)] = 1;
#if ATL_HAVE_ROOMS2
    if (all3) { const char* o = std::getenv ("ATL_ONLY"); const bool any = o == nullptr; if (any || std::strchr (o, 'c')) p[(size_t) pCoupling] = 100; if (any || std::strchr (o, 't')) p[(size_t) pTailPos] = 100; if (any || std::strchr (o, 'r')) p[(size_t) pRoutes] = 3; }   // ATL_ONLY=c, t, r or a mix: only those
#else
    (void) all3;
#endif

    const int reps = std::getenv ("ATL_REPS") ? std::atoi (std::getenv ("ATL_REPS")) : 3;   // every block is timed `reps` times on a fresh engine and the fastest run counts (the machine's own noise out)
    const long long total = (long long) (secs * sr);
    std::vector<double> times;
    for (int rep = 0; rep < reps; ++rep)
    {
        Dsp d; d.prepare (sr); d.setOutput (sk::OutMode::stereo, 0.0);
        std::mt19937 rng (7); std::uniform_real_distribution<double> u (-1, 1);
        double in[8], out[8]; size_t bi = 0;
        std::vector<float> q = p;
        for (long long i0 = 0; i0 + block <= total; i0 += block, ++bi)
        {
            const double t = (double) i0 / sr;
            for (int s = 0; s < kSources; ++s)
            {
                const double a = t * (0.9 + 0.2 * s) + s;
                q[(size_t) pSource (s, sfX)] = (float) (heavy ? 18.0 + 4.5 * std::cos (a) : 12.0 + 10.0 * std::cos (a) * (s % 2 ? 1.0 : 0.8));
                q[(size_t) pSource (s, sfY)] = (float) (heavy ? 4.5 + 3.0 * std::sin (a * 1.1) : 9.0 + 8.0 * std::sin (a * 1.1));
                q[(size_t) pSource (s, sfZ)] = 1.5f;
            }
            if (! std::getenv ("ATL_STATIC_DOORS")) for (int qd = 0; qd < kPortals; ++qd) q[(size_t) pPortal (qd, qfOpen)] = (float) (50.0 + 50.0 * std::sin (t * (1.0 + 0.3 * qd)));
            const auto t0 = std::chrono::steady_clock::now();
            d.setParams (q.data());
           #if ATL_FRAMES
            for (int i = 0; i < block; i += 32)   // as the plug-in calls it since 1.23.2
            {
                double fi[8 * 32], fo[8 * 32]; const int m = std::min (32, block - i);
                for (int c = 0; c < 8 * m; ++c) fi[c] = 0.1 * u (rng);
                d.processFrames (fi, 8, fo, m);
            }
            (void) in; (void) out;
           #else
            for (int i = 0; i < block; ++i)
            {
                for (int c = 0; c < 8; ++c) in[c] = 0.1 * u (rng);
                d.processMulti (in, 8, out);
            }
           #endif
            const double dt = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / ((double) block / sr);
            if (rep == 0) times.push_back (dt); else times[bi] = std::min (times[bi], dt);
        }
    }
    if (std::getenv ("ATL_DUMP")) for (size_t i = 0; i < times.size(); ++i) std::printf ("%zu %.1f\n", i, times[i] * 100);
    std::vector<double> s = times; std::sort (s.begin(), s.end());
    double mean = 0; for (double x : times) mean += x; mean /= (double) times.size();
    std::printf ("sr %6.0f block %4d: worst %5.1f %%  p99.9 %5.1f %%  p99 %5.1f %%  mean %5.1f %% of the block (%zu blocks)\n", sr, block, s.back() * 100, s[(size_t) ((double) s.size() * 0.999)] * 100, s[(size_t) ((double) s.size() * 0.99)] * 100, mean * 100, s.size());
    return 0;
}
