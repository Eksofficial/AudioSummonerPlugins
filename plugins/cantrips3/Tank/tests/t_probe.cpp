#include "tank_test.h"
int main()
{
    for (auto& pr : presets())
    {
        auto p = sk::presetValues (pr, kParams, kNumParams);
        Rig r (p); auto o = r.run (3.0, [] (int i) { return 0.4 * std::exp (-(i % 24000) / 3000.0) * std::sin (i * 0.05 + 3 * std::sin (i * 0.011)); });
        Rig k (p); auto q = k.run (3.0, {}, [] (int i, Rig& g) { if (i == 4800) g.d->command (cmdKick); });
        std::printf ("%-18s in: pk %5.1f rms %6.1f cpu %4.1f%% | kick pk %6.1f rms %6.1f fin %d%d\n", pr.name, db (o.peak), db (rms (o.c[0], 0, o.n())), o.seconds / 3 * 100, db (q.peak), db (rms (q.c[0], 4800, q.n())), o.finite, q.finite);
    }
}
