// processFrames (runs of samples, as the plug-in calls the engine) against processMulti (one sample at a time): the same numbers, bit for bit, whatever the lengths of the
// runs, in every output mode, with doors and sources moving, sources coming and going, Mix crossing 100 and Coupling, Tail Position and Routes on. Synthetic noise.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Atlas/Source plugins/alternative/Atlas/tests/frames_test.cpp -o frames_test
#include "AtlasDsp.h"
#include <cstdio>
#include <cstring>
#include <random>
using namespace atl;
int main()
{
    int bad = 0, runs = 0; const auto& P = presets();
    const int lens[] = { 1, 32, 5, 17, 64, 33, 2, 31, 100, 3 };
    for (int mode = 0; mode < 4; ++mode)
        for (size_t k = (size_t) mode; k < P.size(); k += 9)
        {
            std::vector<float> p ((size_t) numParams());
            for (int i = 0; i < numParams(); ++i) p[(size_t) i] = params()[i].def;
            for (auto& kv : P[k].values) p[(size_t) kv.first] = kv.second;
            const double sr = k % 2 ? 48000.0 : 96000.0;
            Dsp a, b; for (Dsp* d : { &a, &b }) { d->prepare (sr); d->setOutput ((sk::OutMode) mode, 0.0); }
            std::mt19937 rng (5 + (unsigned) k); std::uniform_real_distribution<double> u (-0.3, 0.3);
            std::vector<double> in (800), x (800), y (800); long long at = 0, diff = 0; double pk = 0.0;
            const int numIn = k % 3 == 0 ? 8 : (k % 3 == 1 ? 2 : 1);
            for (int r = 0; at < 40000; ++r)
            {
                const int n = lens[r % 10];
                if (r % 4 == 0)
                {
                    const double t = (double) at / sr;
                    p[(size_t) pPortal (0, qfOpen)] = (float) (50.0 + 50.0 * std::sin (9.0 * t)); p[(size_t) pSource (0, sfX)] += 0.05f;
                    p[(size_t) pSource (1, sfOn)] = std::fmod (t, 0.2) < 0.1 ? 1.f : 0.f;       // voices die and are born
                    p[(size_t) pMix] = std::fmod (t, 0.3) < 0.2 ? 100.f : 60.f;                 // the voices dip and their delays jump
                    if (k % 2) { p[(size_t) pCoupling] = 100.f; p[(size_t) pTailPos] = 100.f; p[(size_t) pRoutes] = 3.f; }
                    a.setParams (p.data()); b.setParams (p.data());
                }
                for (int i = 0; i < 8 * n; ++i) in[(size_t) i] = u (rng);
                for (int i = 0; i < n; ++i) a.processMulti (in.data() + 8 * i, numIn, x.data() + 8 * i);
                b.processFrames (in.data(), numIn, y.data(), n);
                for (int i = 0; i < 8 * n; ++i) { diff += std::memcmp (&x[(size_t) i], &y[(size_t) i], sizeof (double)) != 0; pk = std::max (pk, std::abs (x[(size_t) i])); }
                at += n;
            }
            Dsp::View va, vb; a.fillView (va); b.fillView (vb);
            const bool ok = diff == 0 && va.voices == vb.voices && va.limitDb == vb.limitDb && pk > 1.0e-4 && std::isfinite (pk);
            ++runs; if (! ok) { ++bad; std::printf ("FAIL mode %d scene %zu: %lld samples differ, peak %.3f\n", mode, k, diff, pk); }
        }
    std::printf ("%d scenes, %d bad: %s\n", runs, bad, bad ? "FAILED" : "all ok");
    return bad != 0;
}
