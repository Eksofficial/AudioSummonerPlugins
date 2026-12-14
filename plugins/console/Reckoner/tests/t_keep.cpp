// 1.22.2: the Fix Timeline survives Lock Randomness's restart (the kit swaps Multi::Kept out, copies the clean engine, swaps it back)
#include "ReckonerDsp.h"
#include <cstdio>
#include <memory>
#include <vector>
#include <cmath>
using namespace rkn;
int main()
{
    int fails = 0; auto check = [&] (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; };
    std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
    v[pFixOn] = 1; v[pFixRec] = 1;
    auto d = std::make_unique<Multi>(), pristine = std::make_unique<Multi>(); auto kept = std::make_unique<Multi::Kept>();
    d->prepare (48000); pristine->prepare (48000);
    d->setParams (v.data()); d->setTransport (120, 0, true);
    double out[8];
    for (long i = 0; i < 48000 * 2; ++i) { const double x = 0.3 * std::sin (6.283185307179586 * 3000.0 * i / 48000.0) * (i % 9600 < 2000 ? 1.0 : 0.1); double in[2] = { x, x }; d->processMulti (in, 2, out); }
    v[pFixRec] = 0; v[pFixMode] = 1; d->setParams (v.data());
    check (d->timelineRecorded(), "two seconds recorded");
    const std::string before = d->saveExtra();
    // what the kit's restartEngine does
    d->keepSwap (*kept); *d = *pristine; d->keepSwap (*kept);
    d->setParams (v.data());
    check (d->timelineRecorded() && d->saveExtra() == before, "after a restart the Timeline is the same");
    // and a second restart (the kept copy now holds the clean engine's table: same sizes)
    d->keepSwap (*kept); *d = *pristine; d->keepSwap (*kept); d->setParams (v.data());
    check (d->saveExtra() == before, "after a second restart, still the same");
    // a restart while recording does not wipe it either (REC stays on through the restart)
    v[pFixRec] = 1; d->setParams (v.data()); d->setTransport (120, 0, true);
    for (long i = 0; i < 48000; ++i) { double in[2] = { 0.2, 0.2 }; d->processMulti (in, 2, out); }
    const std::string rec1 = d->saveExtra();
    d->keepSwap (*kept); *d = *pristine; d->keepSwap (*kept); d->setParams (v.data());
    check (d->saveExtra() == rec1, "a restart during REC keeps what was recorded so far");
    std::printf ("%d failed\n", fails);
    return fails;
}
