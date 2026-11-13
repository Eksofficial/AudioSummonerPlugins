// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Conflux/Source plugins/alternative/Conflux/tests/t_patterns.cpp -o t_patterns
// Pattern Length / Rotate / Chance / Shape (1.11): a Pattern pushes the Output control; the modulation it makes is read from the engine's output level.
#include "ConfluxDsp.h"
#include <cstdio>
#include <memory>
using namespace cfx;
static std::vector<double> run (int len, int rot, int chance, int shape, int mask, int div)
{
    const double SR = 48000;
    std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
    for (int s : { pSlot0, pSlot1, pSlot2, pSlot3, pSlot4, pSlot5, pSlot6, pSlot7, pLane0, pLane1, pLane2 }) v[(size_t) s] = sEmpty;
    v[(size_t) pMix] = 100; v[(size_t) pBpm] = 120;
    v[(size_t) patParam (0, 0)] = (float) mask; v[(size_t) patParam (0, 1)] = 4; v[(size_t) patParam (0, 2)] = (float) targetIndex (pMasPan); v[(size_t) patParam (0, 3)] = 100;
    v[(size_t) patParam (0, 4)] = (float) div; v[(size_t) patParam (0, 5)] = 0;
    v[(size_t) patExtraParam (0, 0)] = (float) len; v[(size_t) patExtraParam (0, 1)] = (float) rot; v[(size_t) patExtraParam (0, 2)] = (float) chance; v[(size_t) patExtraParam (0, 3)] = (float) shape;
    auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setTransport (120.0, 0.0, true); d->setParams (v.data());
    std::vector<double> levels; double o[8], acc = 0; int n = 0; bool nan = false;
    // one step (sixteenth) is 0.125 s at 120 bpm with div 2: sample the output level per step for 64 steps
    for (int i = 0; i < (int) (SR * 8.0); ++i)
    {
        const double x = 0.3 * std::sin (i * 0.05);
        d->process (x, x, o); if (! std::isfinite (o[0])) nan = true;
        acc += std::abs (o[0]); if (++n == (int) (SR * 0.125)) { levels.push_back (acc / n); acc = 0; n = 0; }
    }
    if (nan) levels.clear();
    return levels;
}
int main()
{
    int bad = 0;
    auto base = run (16, 0, 100, 0, 0x1111, 2);
    auto rot  = run (16, 1, 100, 0, 0x1111, 2);
    auto base3 = run (16, 0, 100, 0, 0x0111, 2);
    auto len8 = run (8, 0, 100, 0, 0x0111, 2);
    auto ch   = run (16, 0, 40, 0, 0xffff, 2);
    auto full = run (16, 0, 100, 0, 0xffff, 2);
    auto rise = run (16, 0, 100, 1, 0xffff, 2);
    if (base.size() < 48 || rot.size() < 48) { printf ("FAIL: no output\n"); return 1; }
    // the pattern lights steps 0, 4, 8, 12; rotating by one moves them to 1, 5, 9, 13: levels at step k of base equal level at step k+1 of rot
    double diffShift = 0, diffSame = 0;
    for (int k = 16; k < 40; ++k) { diffShift += std::abs (base[(size_t) k] - rot[(size_t) k + 1]); diffSame += std::abs (base[(size_t) k] - rot[(size_t) k]); }
    printf ("rotate: shifted diff %.4f vs unshifted %.4f\n", diffShift, diffSame); if (! (diffShift < 0.4 * diffSame)) { ++bad; printf ("FAIL rotate\n"); }
    double d8 = 0; for (int k = 16; k < 40; ++k) d8 += std::abs (len8[(size_t) k] - base3[(size_t) k]);
    printf ("length 8 differs from 16: %.4f\n", d8); if (d8 < 0.001) { ++bad; printf ("FAIL length\n"); }
    double mf = 0, mc = 0; for (int k = 16; k < 48; ++k) { mf += full[(size_t) k]; mc += ch[(size_t) k]; }
    printf ("chance 40: mean %.4f vs all steps %.4f\n", mc, mf); if (std::abs (mc - mf) < 1.0e-4) { ++bad; printf ("FAIL chance\n"); }
    double mr = 0; for (int k = 16; k < 48; ++k) mr += rise[(size_t) k];
    printf ("rise shape mean %.4f vs gate %.4f\n", mr, mf); if (std::abs (mr - mf) < 1.0e-4) { ++bad; printf ("FAIL shape\n"); }
    printf (bad ? "FAIL %d\n" : "ALL OK\n", bad); return bad != 0;
}
