// Auditioning one layer alone: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Conjure/Source plugins/instruments/Conjure/tests/t_solo.cpp
#include "ConjureEngine.h"
#include <cstdio>
using namespace conjure;
static const double SR = 48000.0;
static double energy (Engine& eng, int solo)
{
    eng.reset(); eng.setPatch (0, makeEvent (2));
    eng.soloLayer = solo;
    eng.midiEvent (1, 1, 60, 100);
    eng.soloLayer = -1;   // (the solo only matters while a voice starts)
    double e = 0, l, r;
    for (int i = 0; i < (int) (SR * 1.5); ++i) { eng.process (l, r); e += l * l + r * r; }
    return e;
}
int main()
{
    Engine eng; eng.prepare (SR); eng.regenerate (7);
    const double all = energy (eng, -1);
    double sum = 0; int fails = 0;
    for (int k = 0; k < kLayers; ++k) { const double e = energy (eng, k); sum += e; std::printf ("layer %d alone: %.4g (all: %.4g)\n", k, e, all); if (e > all * 1.01) ++fails; }
    if (sum < all * 0.05 || all <= 0.0) { std::printf ("FAIL: layers alone make no sound\n"); ++fails; }
    std::printf (fails ? "%d FAILURES\n" : "all ok\n", fails);
    return fails != 0;
}
