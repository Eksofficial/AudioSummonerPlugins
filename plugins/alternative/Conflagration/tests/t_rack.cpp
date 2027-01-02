// The rack's tools: Noise and Tone, swapping a card, the dice, and a card's saved settings.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Conflagration/Source plugins/alternative/Conflagration/tests/t_rack.cpp
#include "ConflagrationDsp.h"
#include "ConflagrationChain.h"
#include "ConflagrationDice.h"
#include <cstdio>
using namespace cfl;
static int fails = 0;
static void check (bool ok, const std::string& w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w.c_str()); if (! ok) ++fails; }

struct Take { double rms = 0.0, peak = 0.0, diff = 0.0; bool finite = true; std::vector<double> out; };
static Take play (Graph& g, float fire)
{
    g.prepare (48000.0); g.clearHistory(); g.setFire (fire);
    Take t; Context c; c.sr = 48000.0; c.bpm = 120.0; c.playing = true; int n = 0;
    for (int i = 0; i < 96000; ++i)
    {
        const double x = 0.2 * std::sin (i * 0.031) + 0.1 * std::sin (i * 0.0071);
        c.inL = c.inR = x; c.ppq = i / 24000.0; double l, r; g.process (c, l, r);
        if (! std::isfinite (l) || ! std::isfinite (r)) t.finite = false;
        t.out.push_back (l);
        t.peak = std::max ({ t.peak, std::abs (l), std::abs (r) });
        if (i >= 48000) { t.rms += l * l; t.diff = std::max (t.diff, std::abs (l - x)); ++n; }
    }
    t.rms = std::sqrt (t.rms / n); return t;
}
static void empty (Graph& g) { g.prepare (48000.0); g.removeAll(); const int i = g.add (makeModule ("input")), o = g.add (makeModule ("out")); g.connect (i, 0, o, 0); }

int main()
{
    for (const char* type : { "noise", "tone" })
    {
        Graph g; empty (g); const int id = chain::insert (g, type, 0);
        check (id >= 0 && chain::read (g).serial, std::string (type) + ": joins the line");
        const auto rest = play (g, 0.0f), hot = play (g, 1.0f);
        Graph bare; empty (bare); const auto plain = play (bare, 0.0f);
        double d = 0.0; for (size_t i = 48000; i < rest.out.size(); ++i) d = std::max (d, std::abs (rest.out[i] - plain.out[i]));
        check (d < 1.0e-9, std::string (type) + ": at rest the track is untouched (" + std::to_string (d) + ")");
        check (hot.finite && hot.diff > 0.02 && hot.peak < 1.0, std::string (type) + ": the fire brings it up (peak " + std::to_string (hot.peak) + ")");
        Graph g2; empty (g2); chain::insert (g2, type, 0); play (g2, 0.0f); const auto again = play (g2, 1.0f);
        check (std::abs (again.rms - hot.rms) < 1.0e-9, std::string (type) + ": plays the same twice");
    }
    {
        Graph g; empty (g); const int a = chain::insert (g, "drive", 0), b = chain::insert (g, "echo", 1);
        const int made = chain::replace (g, a, "crypt"); const auto c = chain::read (g);
        check (made >= 0 && c.serial && c.ids.size() == 2 && c.ids[0] == made && c.ids[1] == b && chain::isType (g, made, "crypt"), "swap: the new card stands where the old one was");
        g.setHotPlace (b, 1, 0.33f); g.get (b)->setParam (0, 0.61f); const auto kept = g.cardText (b);
        g.get (b)->setParam (0, 0.1f); g.setHotPlace (b, 1, 0.9f);
        check (g.applyCard (b, kept) && std::abs (g.get (b)->base (0) - 0.61f) < 1e-4f && std::abs (g.hotPlace (b, 1) - 0.33f) < 1e-4f, "saved settings come back, dials and fire places");
        check (! g.applyCard (made, kept), "another effect's settings are refused");
    }
    {
        int bad = 0, loud = 0; double worst = 0.0;
        const char* const kinds[16] = { "filter", "drive", "scorch", "altar", "scythe", "pitch", "echo", "canticle", "mimic", "reverb", "crypt", "labyrinth", "seize", "gutter", "noise", "tone" };
        for (const char* type : kinds)
            for (unsigned seed = 1; seed <= 6; ++seed)
            {
                Graph g; empty (g); const int id = chain::insert (g, type, 0);
                dice::card (g, id, seed);
                if (! chain::read (g).serial) ++bad;
                for (float fire : { 0.0f, 1.0f }) { const auto t = play (g, fire); if (! t.finite) ++bad; worst = std::max (worst, t.peak); if (t.peak > 4.0) { ++loud; std::printf ("     loud: %s seed %u fire %.0f peak %.1f\n", type, seed, fire, t.peak); } }
            }
        check (bad == 0, "diced cards stay finite and in the line");
        check (loud == 0, "diced cards stay under +12 dB before the limiter (worst peak " + std::to_string (worst) + ")");
    }
    std::printf ("%d failed\n", fails); return fails;
}
