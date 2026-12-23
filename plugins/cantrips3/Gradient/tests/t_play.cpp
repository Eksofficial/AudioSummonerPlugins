// Gradient: every preset and mode played and exported, in two halves (argument 1 or 2; none = both).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Gradient/Source plugins/cantrips3/Gradient/tests/t_play.cpp
#include "grd_common.h"

static bool finite (const std::vector<float>& x) { for (float v : x) if (! std::isfinite (v)) return false; return true; }
static double peak (const std::vector<float>& x) { double p = 0; for (float v : x) p = std::max (p, (double) std::abs (v)); return p; }
// the largest jump in curvature against the usual: a click stands out far above it
static double click (const std::vector<float>& x, int a, int b)
{
    std::vector<double> d; for (int i = std::max (2, a); i < b; ++i) d.push_back (std::abs (x[(size_t) i] - 2.0 * x[(size_t) i - 1] + x[(size_t) i - 2]));
    auto s = d; const size_t k = (size_t) (0.999 * s.size()); std::nth_element (s.begin(), s.begin() + (long) k, s.end());
    return *std::max_element (d.begin(), d.end()) / (s[k] + 1e-6);
}
static Sources engine (double sr) { Sources s; s[0] = tone ({ 48, 500, 0.02, 0.012, 11, 4 }, sr); s[1] = tone ({ 76, 900, 0.03, 0.01, 22, 3 }, sr); s[2] = tone ({ 121, 2000, 0.05, 0.01, 33, 5 }, sr); return s; }
static Sources fire (double sr) { Sources s; s[0] = noise (40, 600, 0.03, 5, 4, sr, 4); s[1] = noise (60, 2500, 0.08, 6, 6, sr, 9); s[2] = noise (80, 7000, 0.2, 7, 2.5, sr, 14); return s; }
static Sources mixed (double sr) { Sources s; s[1] = noise (100, 3000, 0.05, 5, 0.6, sr); s[2] = tone ({ 110, 0, 0.0, 0.01, 4, 2, 0.2, 900 }, sr); s[4] = tone ({ 330, 0, 0.02, 0.0, 9, 1.2, 0.1, 3000 }, sr); return s; }
static Sources one (double sr) { Sources s; s[3] = tone ({ 65, 700, 0.03, 0.01, 14, 3 }, sr); return s; }

static void presetsAll()
{
    const double sr = 48000; std::vector<float> L, R;
    const Sources sets[4] = { engine (sr), fire (sr), mixed (sr), one (sr) }; const char* names[4] = { "engine", "fire", "mixed", "one sound" };
    double lo = 1e9, hi = -1e9;
    for (size_t k = 0; k < presets().size(); ++k)
    {
        std::printf ("%-20s", presets()[k].name);
        for (int q = 0; q < 4; ++q)
        {
            auto p = sk::presetValues (presets()[k], kParams, kNumParams); p[pSweep] = 0;
            Rig g (sr); g.load (sets[q]); const double t = g.make (sets[q], p); g.d->command (cmdPlay);
            double lv[3];
            for (int x = 0; x < 3; ++x) { p[pIntensity] = (float) (50 * x); if (x == 0) { g.d->setParams (p.data()); g.run (p, 96000, L, R); } g.run (p, 144000, L, R); CHECK (finite (L) && finite (R)); CHECK (peak (L) < 0.98 && peak (R) < 0.98); lv[x] = mean (levels (std::vector<float> (L.begin() + 96000, L.end()), 4800, 2400)); }
            std::printf (" | %s %.0f %.0f %.0f dB, %.1f s", names[q], lv[0], lv[1], lv[2], t);
            lo = std::min (lo, lv[2]); hi = std::max (hi, lv[2]); CHECK (lv[0] > -55 && lv[2] > -32); if (p[pEven] > 99) CHECK (lv[2] > lv[0] + 1.0);
            // the files are what is heard: each loop's own level, all one length, in order
            Ladder ld; ld.gain.assign (32, 0); ld.params (p.data()); ld.fit (*g.set); double last = -99; std::vector<float> a, b;
            for (int i = 0; i < (int) g.set->loops.size(); ++i) { renderLoop (*g.set, ld, i, a, b); CHECK ((int) a.size() == g.set->length && finite (a) && peak (a) < 0.98); const double v = mean (levels (a, 4800, 4800)); if (p[pEven] > 99 && p[pSwell] > 5 && p[pBrighten] < 50) CHECK (v > last - 2.5); last = v; }
        }
        std::printf ("\n");
    }
    std::printf ("the top of the ladder over all presets and sounds: %.1f to %.1f dB\n", lo, hi); CHECK (hi - lo < 9);
}

static void rest()
{
    std::vector<float> L, R, L2, R2;
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        const auto src = engine (sr); auto p = defaults(); p[pLength] = 8; p[pSteps] = 3; p[pGrit] = 40; p[pInertia] = 0;
        Rig g (sr); g.load (src); const double t = g.make (src, p); g.d->command (cmdPlay); p[pSweep] = 4;
        g.d->setParams (p.data()); const auto t0 = std::chrono::steady_clock::now(); g.run (p, (int) (8 * sr), L, R);
        const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 8;
        std::printf ("%.0f Hz: build of %d loops of 8 s %.1f s, engine %.2f %% of one core while sweeping, click factor %.1f\n", sr, (int) g.set->loops.size(), t, 100 * cpu, click (L, (int) (0.1 * sr), (int) L.size()));
        CHECK (finite (L) && g.set->length == (int) (8 * sr)); CHECK (cpu < 0.05); CHECK (click (L, (int) (0.1 * sr), (int) L.size()) < 6);
    }
    const double sr = 48000; const auto src = engine (sr);
    // the same seed the same loops, another seed another set; the block size does not matter
    {
        auto p = defaults(); p[pLength] = 8; p[pSweep] = 3; Rig a (sr), b (sr), c (sr); a.load (src); b.load (src); a.make (src, p, 5); b.make (src, p, 5); c.make (src, p, 6);
        CHECK (a.set->loops[0].L == b.set->loops[0].L && a.set->loops.back().R == b.set->loops.back().R); CHECK (a.set->loops[0].L != c.set->loops[0].L);
        a.d->setParams (p.data()); b.d->setParams (p.data()); a.d->command (cmdPlay); b.d->command (cmdPlay); a.run (p, 100000, L, R, 64); b.run (p, 100000, L2, R2, 1000); CHECK (L == L2 && R == R2);
        // the DAW's play: the same every time, silent when it stops
        a.d->command (cmdPlay); a.run (p, 48000, L, R); CHECK (peak (std::vector<float> (L.end() - 4800, L.end())) == 0);
        a.d->setTransport (120, 0, true); a.run (p, 60000, L, R); a.d->setTransport (120, 0, false); a.run (p, 48000, L2, R2); CHECK (peak (std::vector<float> (L2.end() - 4800, L2.end())) == 0);
        a.d->setTransport (120, 0, true); a.run (p, 60000, L2, R2); CHECK (peak (L) > 0.02 && L == L2);
    }
    // no sounds: silence
    { Rig g (sr); auto p = defaults(); g.d->setTransport (120, 0, true); g.run (p, 48000, L, R); CHECK (peak (L) == 0); }
    // clicks: play, a new set while it plays, Before, settings, presets in turn
    {
        Rig g (sr); g.load (src); auto p = defaults(); p[pInertia] = 5; g.make (src, p); g.d->command (cmdPlay); std::vector<float> all;
        auto add = [&] (int n) { g.run (p, n, L, R); all.insert (all.end(), L.begin(), L.end()); };
        add (48000); p[pGrit] = 60; p[pMode] = modeMatch; g.make (src, p); add (30000); p[pBefore] = 1; add (30000); p[pBefore] = 0; add (30000); p[pIntensity] = 100; add (30000); p[pIntensity] = 0; add (30000);
        p[pSwell] = 25; p[pOverlap] = 10; add (24000); p[pIntensity] = 50; add (24000); p[pOverlap] = 100; p[pSwell] = 0; p[pRise] = 12; add (24000); g.d->command (cmdPlay); add (24000);
        const double c = click (all, 2000, (int) all.size()); std::printf ("changing everything while it plays: click factor %.1f\n", c); CHECK (c < 8 && finite (all) && peak (all) < 0.98);
    }
    // recording a layer from the track
    {
        Rig g (sr); auto p = defaults(); g.d->setParams (p.data()); g.d->event (evArm, 2, 0, 0); const auto& in = src[1]; int n = 0; double o[8];
        for (int i = 0; i < 24000; ++i) g.d->process (0, 0, o);
        for (int i = 0; i < 96000; ++i, ++n) { g.d->setCaptureAllowed ((i / 512) % 5 != 0); g.d->process (in.L[(size_t) i], in.R[(size_t) i], o); }
        for (int i = 0; i < 48000; ++i) g.d->process (0, 0, o);
        Dsp::View v; g.d->fillView (v); std::printf ("recorded layer 3: %d samples of 96000 played, state %d\n", v.length[2], v.recState); CHECK (std::abs (v.length[2] - 96000) < 1500 && v.captures == 1 && v.recState == 0);
        const float* m = g.d->memAudio().data() + 4 * g.d->memSlotCap(); double e = 0; for (int i = 5000; i < 6000; ++i) { double best = 1; for (int s = 0; s < 300; ++s) best = std::min (best, (double) std::abs (m[i + s] - in.L[(size_t) i])); e = std::max (e, best); } CHECK (e < 0.02);
    }
    // odd sounds: very short, clipped, one side silent, steady, a click; and random settings
    {
        Sources odd; odd[0] = tone ({ 200, 2000, 0, 0, 3, 0.12 }, sr); odd[1] = tone ({ 60, 900, 0, 0.03, 3, 0.9, 3.0 }, sr); for (auto& x : odd[1].L) x = std::min (1.f, std::max (-1.f, x)); std::fill (odd[1].R.begin(), odd[1].R.end(), 0.f);
        odd[2].L.assign (20000, 0.5f); odd[2].R = odd[2].L; odd[3].L.assign (9000, 0.f); odd[3].L[100] = 1; odd[3].R = odd[3].L; odd[4] = tone ({ 1300, 6000, 0, 0, 7, 0.4 }, sr);
        for (auto& o : odd) o.rehash();
        sk::Rng r; r.seed (77); Rig g (sr); g.load (odd); g.d->command (cmdPlay); double worst = 0;
        for (int k = 0; k < 14; ++k)
        {
            std::vector<float> p; for (auto& i : kParams) { float v = i.lo + (i.hi - i.lo) * (float) r.uni(); if (i.kind != 0 || i.step >= 1) v = std::round (v); p.push_back (v); } p[pLength] = (float) (1 + (k % 3));
            if (k == 5) for (int m = 0; m < 5; ++m) p[(size_t) (pMute1 + m)] = 1;
            g.make (odd, p, 1 + (unsigned) k); g.run (p, 24000, L, R); CHECK (finite (L) && finite (R)); CHECK (peak (L) < 0.98 && peak (R) < 0.98); worst = std::max (worst, peak (L));
            for (auto& l : g.set->loops) CHECK (finite (l.L) && finite (l.R));
        }
        std::printf ("odd sounds with random settings: finite, peak %.2f\n", worst);
    }
    // cancelling a build
    { Cancel c { true }; Builder b; CHECK (b.build (src, BuildSettings::from (defaults().data(), 1), sr, &c) == nullptr); }
}

int main (int argc, char** argv)
{
    const int w = argc > 1 ? std::atoi (argv[1]) : 0;
    if (w != 2) presetsAll();
    if (w != 1) rest();
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
