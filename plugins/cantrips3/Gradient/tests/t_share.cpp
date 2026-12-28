// Gradient: the lit cards. How much of the sound each layer is (heardAt) against the loudness of what is really played, and Marks' manners.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Gradient/Source plugins/cantrips3/Gradient/tests/t_share.cpp
#include "grd_common.h"

static double sum (const Heard& h) { double s = 0; for (float v : h.layer) s += v; return s; }

int main()
{
    const double sr = 48000;
    Sources five; const double hz[5] = { 34, 52, 81, 122, 176 }, br[5] = { 420, 700, 1200, 2200, 4000 };
    for (int i = 0; i < 5; ++i) five[(size_t) i] = tone ({ hz[i], br[i], 0.04, 0.01, (unsigned) (11 * i + 11), 1.5 }, sr);
    Sources lone; lone[3] = five[3];
    Rig g (sr);
    Ladder ld; ld.gain.assign ((size_t) Player::kMaxLoops, 0.0);
    double worst = 0;
    for (int steps = 0; steps < 4; ++steps) for (int kind = 0; kind < 4; ++kind)
    {   // all five; the middle one muted; one sound; trims and a big swell
        auto p = defaults(); p[pLength] = 1; p[pSteps] = (float) steps;
        if (kind == 1) p[pMute3] = 1;
        if (kind == 3) { p[pLevel2] = -24; p[pLevel4] = 12; p[pSwell] = 30; }
        const auto set = g.b.build (kind == 2 ? lone : five, BuildSettings::from (p.data(), 1), sr); ld.params (p.data()); ld.fit (*set);
        Player pl; pl.start (set.get(), 0);
        for (int k = 0; k <= 200; ++k) for (bool before : { false, true })
        {
            const double x = k / 200.0; const auto h = heardAt (*set, ld, x, before);
            CHECK (std::abs (sum (h) - 1) < 1.0e-4); for (float v : h.layer) CHECK (std::isfinite (v) && v >= 0 && v <= 1.0001f);
            if (kind == 1) CHECK (h.layer[2] == 0);
            if (kind == 2) CHECK (h.layer[3] > 0.9999f);
            if (before) continue;
            // against the player's own gains and each loop's measured level
            pl.fresh = true; pl.lv.fill (0); pl.aim (ld, x);
            double e[2] = {}, all = 0;
            for (int i = 0; i < (int) set->loops.size(); ++i) { const double q = pl.g[(size_t) i] * std::pow (10.0, set->loops[(size_t) i].db / 20.0); all += q * q; if (i == h.loop) e[0] = q * q; if (i == h.loop + 1) e[1] = q * q; }
            worst = std::max (worst, std::abs (e[0] / all - h.low)); CHECK (std::abs (e[0] + e[1] - all) < 1.0e-9 * all + 1.0e-20);
        }
        for (int i = 0; i < (int) set->loops.size(); ++i) if (kind != 2 && set->loops[(size_t) i].between <= 0) CHECK (heardAt (*set, ld, set->loops[(size_t) i].x, false).layer[(size_t) set->loops[(size_t) i].layer] > 0.999f);   // on a layer: that one alone
    }
    std::printf ("share against the player's gains: worst error %.6f\n", worst); CHECK (worst < 1.0e-4);
    { Heard h = heardAt (Set(), ld, 0.5, false); CHECK (sum (h) == 0 && h.loop == -1); }

    // the marks: at rest, halfway, stopped, a jump, sweeps
    using A = std::array<float, kLayers>;
    auto rest = [] (Marks& m, const A& a, bool playing) { for (int i = 0; i < 60; ++i) m.next (a, playing); };
    { Marks m; rest (m, { 0, 1, 0, 0, 0 }, true); CHECK (m.lead == 1 && m.solid[1] == 1 && m.edge[1] == 1 && m.bar[1] == 1 && m.solid[0] == 0 && m.edge[2] == 0); }
    { Marks m; rest (m, { 0, .5f, .5f, 0, 0 }, true); CHECK (m.solid[1] == 1 && m.solid[2] == 1); rest (m, { 0, .7f, .3f, 0, 0 }, true); CHECK (m.solid[1] == 1 && m.solid[2] == 0 && m.edge[2] == 1); }
    { Marks m; rest (m, { 0, .6f, .4f, 0, 0 }, false); CHECK (m.solid[1] == 0 && m.edge[1] == 1 && m.edge[2] == 0); rest (m, {}, false); CHECK (m.lead == -1 && m.edge[1] == 0); }
    auto p = defaults(); p[pLength] = 1; const auto set = g.b.build (five, BuildSettings::from (p.data(), 1), sr); ld.params (p.data()); ld.fit (*set);
    { Marks m; rest (m, { 1, 0, 0, 0, 0 }, true); for (int i = 1; i <= 8; ++i) m.next (heardAt (*set, ld, i / 8.0, false).layer, true); for (int i = 0; i < 6; ++i) m.next ({ 0, 0, 0, 0, 1 }, true); CHECK (m.solid[4] > 0.9f); }   // one jump over all five: solid at once
    for (double secs : { 0.5, 1.0, 2.0, 2.8, 4.0, 8.0 })
    {
        Marks m; int flips = 0, wrong = 0, lit = 0; std::array<bool, kLayers> was {}; const int frames = 900;
        for (int i = 0; i < frames + 90; ++i)
        {
            const auto h = heardAt (*set, ld, 0.5 - 0.5 * std::cos (kTwoPi * i / 30.0 / secs), false); m.next (h.layer, true);
            if (i < 90) continue;
            bool any = false;
            for (int k = 0; k < kLayers; ++k) { const bool s = m.solid[(size_t) k] > 0.5f; flips += s && ! was[(size_t) k]; was[(size_t) k] = s; any = any || s; wrong += s && h.layer[(size_t) k] < 0.05f; }
            lit += any;
        }
        std::printf ("a sweep of %.1f s: %.2f cards turn solid a second, solid %.0f %% of the time, on a silent layer %.1f %%\n", secs, flips / 30.0, 100.0 * lit / frames, 100.0 * wrong / frames);
        CHECK (flips / 30.0 < 3.01); CHECK (wrong < frames / 20); if (secs < 2.9) CHECK (lit == 0); if (secs > 3.9) CHECK (lit > frames * 0.95);
    }
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
