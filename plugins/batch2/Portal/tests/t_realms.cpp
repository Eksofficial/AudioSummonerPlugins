// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch2/Portal/Source plugins/batch2/Portal/tests/t_realms.cpp -o t_realms
// Every realm x Strange 0 / 50 / 100 at Crossing 100: no NaN, sane level, repeatable with the seed, CPU.
#include <cstdio>
#include <chrono>
#include <memory>
#include "PortalDsp.h"
using namespace prt;
static double run (int realm, float strange, unsigned seed, double& rms, double& pk, bool& nan)
{
    const double SR = 48000; const int N = (int) (SR * 5);
    std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
    v[pCrossing] = 100; v[pRealm] = (float) realm; v[pWarp] = 100; v[pStrange] = strange;
    auto d = std::make_unique<Dsp>(); d->prepare (SR); d->regenerate (seed); d->setParams (v.data());
    double o[8], ph = 0, s = 0, chk = 0; pk = 0; nan = false;
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i)
    {
        const double t = i / SR; ph += (190 + 40 * std::sin (t * 3)) / SR; ph -= std::floor (ph);
        double sg = 0; for (int q = 1; q < 12; ++q) sg += std::sin (6.2832 * ph * q) / q;
        const double x = 0.3 * sg * (std::fmod (t, 0.5) < 0.3);
        d->process (x, x, o);
        if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) nan = true;
        pk = std::max (pk, std::max (std::abs (o[0]), std::abs (o[1]))); if (i > SR) s += o[0] * o[0]; chk += o[0] * (i % 7);
    }
    rms = 10 * std::log10 (s / (N - SR) + 1e-18);
    const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 5.0 * 100.0;
    (void) chk; return cpu;
}
int main()
{
    int bad = 0;
    for (int r = 0; r < 8; ++r)
        for (float st : { 0.0f, 50.0f, 100.0f })
        {
            double rms, pk; bool nan; const double cpu = run (r, st, 3, rms, pk, nan);
            double rms2, pk2; bool nan2; run (r, st, 3, rms2, pk2, nan2);
            printf ("%-9s strange %3.0f: rms %6.1f dB peak %.2f cpu %.1f%% %s\n", kRealms[r], st, rms, pk, cpu, rms == rms2 ? "repeats" : "DIFFERS");
            if (nan || nan2 || pk > 1.0 || rms < -60 || rms != rms2) { ++bad; printf ("  ^ FAIL\n"); }
        }
    printf (bad ? "FAIL %d\n" : "ALL OK\n", bad); return bad != 0;
}
