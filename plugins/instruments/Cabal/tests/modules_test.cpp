// Cabal: all 210 presets of one source or effect load (every id known, every value in range) and sound: finite, not silent, under the ceiling.
#include "rig.h"
#include "CabalModules.h"
#include <atomic>
#include <thread>
using namespace rig;

int main (int argc, char** argv)
{
    const bool quick = argc > 1 && std::string (argv[1]) == "-quick"; std::atomic<int> next { 0 }, bad { 0 };
    auto one = [&] (int i)
    {
        const bool fx = i >= kEngines * modules::kEach; const int of = fx ? (i - kEngines * modules::kEach) / modules::kEach : i / modules::kEach, n = i % modules::kEach;
        const auto& m = fx ? modules::effect (of, n) : modules::source (of, n);
        Rig r; if (fx) { r.engine (0, eLegion); r.st.set (layerS (0, sOpt), 16); r.st.set (layerS (0, sToF1), 0); r.st.set (layerS (0, sToFx), 1); }
        int unknown = 0, outside = 0;
        const bool all = modules::values (m, 0, [&] (int c, float v) { const auto& p = control (c); if (v < p.lo - 1e-3f || v > p.hi + 1e-3f) { ++outside; if (outside < 3) std::printf ("  %s: %s = %g outside %g..%g\n", m.name, p.id, v, p.lo, p.hi); } if (c < kNumParams) r.h[(size_t) c] = v; else r.st.set (c, v); });
        if (! all) ++unknown; if (! fx) modules::curves (m, 0, r.st);
        if (! fx && (of == eRelic || of == eCodex || of == eDust || of == eWitness)) r.d->setLayer (0, layerData (of));
        r.prepare(); r.on (48, 100); r.run (48000); r.off (48); r.run (quick ? 1000 : 48000);
        const double level = db (rms (r.L, 0, r.L.size())); const bool ok = ! unknown && ! outside && r.finite && r.peak <= 1.0f && level > -75;
        if (! ok) { ++bad; std::printf ("  FAIL %s: unknown %d, outside %d, finite %d, peak %.3f, level %.1f dB\n", m.name, unknown, outside, (int) r.finite, r.peak, level); }
    };
    std::vector<std::thread> th; for (int j = 0; j < 2; ++j) th.emplace_back ([&] { for (int i; (i = next++) < (kEngines + kFx) * modules::kEach;) one (i); }); for (auto& t : th) t.join();
    std::printf (bad ? "%d FAILED of 210\n" : "all 210 passed\n", (int) bad); return bad != 0;
}
