// Tank: springs that are pulled and let go are heard, in every preset, also when nothing rings in them (they used to move in silence).
#include "tank_test.h"

static double loud (const Out& o, size_t from = 0) { double m = 0; const size_t w = 9600; for (size_t a = from; a + w <= o.n(); a += w / 4) { double e = 0; for (auto& c : o.c) e += std::pow (rms (c, a, a + w), 2); m = std::max (m, e); } return std::max (-120.0, 10 * std::log10 (m + 1e-20)); }
static Prm of (const sk::Preset& p) { return sk::presetValues (p, kParams, kNumParams); }

int main()
{
    ftz(); const double sr = 48000;
    std::puts ("-- every preset, at rest: Pull on, Pull off, and a spring dragged and let go (loudest 0.2 s, all channels)");
    double lo = 99, hi = -99;
    for (auto& pr : presets())
    {
        Rig r (of (pr));
        auto on = r.run (0.5, {}, [] (int i, Rig& g) { g.p[pPull] = i >= 512 ? 1.0f : 0.0f; });
        Rig s (of (pr)); s.p[pPull] = 1.0f; s.run (0.3, {});      // (opened with Pull on: no sound yet)
        auto off = s.run (1.2, {}, [] (int i, Rig& g) { if (i == 512) g.p[pPull] = 0.0f; });
        Rig d (of (pr)); auto drag = d.run (1.5, {}, [] (int i, Rig& g) { if (i < 24000 && i % 1600 == 0) g.d->event (evPull, 0, 0.8f * (float) i / 24000.0f, 0); if (i == 24000) g.d->event (evLetGo, 0, 0, 0); });
        const double a = loud (on), b = loud (off), c = loud (drag); lo = std::min ({ lo, b, c }); hi = std::max ({ hi, b, c });
        const double top = std::max ({ on.peak, off.peak, drag.peak });
        CHECK (a > -32 && b > -24 && c > -24 && b < -5 && c < -5 && on.finite && off.finite && drag.finite && top <= sk::dbToLin (-1.0) + 1e-6, "%-18s on %6.1f dB   let go %6.1f dB   a spring let go %6.1f dB", pr.name, a, b, c);
    }
    std::printf ("       let go: %.1f to %.1f dB\n", lo, hi);

    std::puts ("-- how far, and when not");
    auto letGo = [&] (double boing) { Rig r (with ({ { pBoing, boing }, { pPull, 1 } })); r.run (0.3, {}); return loud (r.run (1, {}, [] (int i, Rig& g) { if (i == 512) g.p[pPull] = 0; })); };
    { const double a = letGo (15), b = letGo (50), c = letGo (100), z = letGo (0), n = letGo (-100); CHECK (a < b && b < c && a > -45 && n > -24 && z == -120, "Pull Amount 15, 50, 100: %.1f, %.1f, %.1f dB; -100 %.1f; 0 is silent", a, b, c, n); }
    { Rig r (with ({ { pPull, 1 } })); auto o = r.run (0.5, {}); CHECK (o.peak == 0.0, "a session that opens with Pull on is silent"); }
    {
        // (mended springs may knock once as they swing back, pulled or not)
        double more = 0; for (size_t i = 1; i < presets().size(); ++i) { double pk[2]; for (int k = 0; k < 2; ++k) { auto q = of (presets()[i - 1]); q[pPull] = (float) k; Rig r (q); r.run (0.2, {}); r.p = of (presets()[i]); pk[k] = r.run (0.4, {}).peak; } more = std::max (more, pk[1] - pk[0]); }
        CHECK (more < 0.01, "stepping to the next preset while pulled adds no sound (%.4f)", more);
        Rig r (with ({ { pPull, 1 } })); r.run (0.3, {}); auto o = r.run (1, {}, [] (int i, Rig& g) { if (i % 256 == 0) { g.p[pDecay] += 0.01f; g.p[pTone] += 0.2f; g.p[pWidth] -= 0.2f; g.p[pMix] += 0.2f; g.p[pChirp] += 0.2f; } if (i == 512) g.p[pPull] = 0; });
        CHECK (loud (o) > -24, "Pull automated off with five others moving is heard (%.1f dB)", loud (o));
    }
    {
        // while loud sound rings in them they only bend: no slap is added
        Rig r (defaults()); Dsp::View v; double sl = 0; const auto in = [&] (int i) { return 0.7 * std::sin (sk::twoPi * 500 * i / sr) + 0.5 * std::sin (sk::twoPi * 173 * i / sr); };
        r.run (1.5, in, [&] (int i, Rig& g) { g.p[pPull] = i > 24000 && i < 48000 ? 1.0f : 0.0f; if (i % 64 == 0) { g.d->fillView (v); for (auto& s : v.s) sl = std::max (sl, (double) s.slap); } });
        CHECK (sl == 0.0, "pulled and let go in a loud sound: nothing added");
    }
    for (double rate : { 44100.0, 96000.0, 192000.0 }) for (auto m : { sk::OutMode::stereo, sk::OutMode::binaural, sk::OutMode::surround51, sk::OutMode::surround71 })
    {
        Rig r (with ({ { pPull, 1 } }), rate, 1, m); r.run (0.2, {}); auto o = r.run (0.8, {}, [] (int i, Rig& g) { if (i == 512) g.p[pPull] = 0; }); const double l = loud (o); CHECK (o.finite && l > -24, "%6.0f Hz, layout %d: let go %.1f dB", rate, (int) m, l);
    }
    return finish();
}
