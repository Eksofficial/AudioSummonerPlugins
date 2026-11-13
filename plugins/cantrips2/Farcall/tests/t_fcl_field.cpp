// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Farcall/Source plugins/cantrips2/Farcall/tests/t_fcl_field.cpp -o t_fcl_field
// Ground / Scatter (2.1): no NaN, level stays sane, Scatter flutters the level (std dev of the 50 ms RMS rises), Ground changes the spectrum.
#include <cstdio>
#include <memory>
#include "FarcallDsp.h"
using namespace fcl;
static void run (float ground, float scatter, double dist, double& rms, double& flutter, double& hf, bool& nan)
{
    const double SR = 48000; const int N = (int) (SR * 6);
    std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
    v[pDistance] = (float) dist; v[pRange] = 400; v[pGround] = ground; v[pScatter] = scatter; v[pAir] = 20;
    auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (v.data());
    sk::Rng r; r.seed (4);
    double o[8], s = 0, hs = 0, prev = 0, blk = 0; int bn = 0; std::vector<double> blocks; nan = false;
    for (int i = 0; i < N; ++i)
    {
        const double x = 0.2 * r.bip();
        d->process (x, x, o);
        if (! std::isfinite (o[0])) nan = true;
        if (i > SR) { s += o[0] * o[0]; hs += (o[0] - prev) * (o[0] - prev); blk += o[0] * o[0]; if (++bn == 2400) { blocks.push_back (std::sqrt (blk / bn)); blk = 0; bn = 0; } }
        prev = o[0];
    }
    rms = 10 * std::log10 (s / (N - SR) + 1e-18); hf = 10 * std::log10 (hs / (N - SR) + 1e-18);
    double m = 0, q = 0; for (double b : blocks) m += b; m /= blocks.size(); for (double b : blocks) q += (b - m) * (b - m);
    flutter = std::sqrt (q / blocks.size()) / (m + 1e-12);
}
int main()
{
    int bad = 0;
    for (double dist : { 20.0, 60.0, 100.0 })
    {
        double r0, f0, h0, r1, f1, h1, r2, f2, h2; bool n0, n1, n2;
        run (0, 0, dist, r0, f0, h0, n0); run (80, 0, dist, r1, f1, h1, n1); run (0, 90, dist, r2, f2, h2, n2);
        printf ("dist %3.0f%%: base %.1f dB flutter %.3f | ground %.1f dB hf %.1f->%.1f | scatter %.1f dB flutter %.3f\n", dist, r0, f0, r1, h0, h1, r2, f2);
        if (n0 || n1 || n2 || f2 < f0 * 1.5 || std::abs (r1 - r0) > 6 || (dist < 30 && std::abs (h1 - h0) < 0.05)) { ++bad; printf ("  ^ FAIL\n"); }
    }
    printf (bad ? "FAIL %d\n" : "ALL OK\n", bad); return bad != 0;
}
