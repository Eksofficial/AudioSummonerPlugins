// The rack's view of a patch: reading the chain, adding, moving and removing cards.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Conflagration/Source plugins/alternative/Conflagration/tests/t_chain.cpp
#include "ConflagrationChain.h"
#include "ConflagrationStarters.h"
#include <cstdio>
using namespace cfl;
static int fails = 0;
static void check (bool ok, const std::string& w) { if (! ok) { std::printf ("FAIL %s\n", w.c_str()); ++fails; } }
static std::string names (const Graph& g, const chain::Chain& c) { std::string s; for (int id : c.ids) s += std::string (g.get (id)->type()) + " "; return s; }
static bool sounds (Graph& g) { Context c; c.sr = 48000.0; c.bpm = 120.0; double e = 0, l, r; for (int i = 0; i < 48000; ++i) { c.inL = c.inR = 0.3 * std::sin (0.03 * i); g.process (c, l, r); e += l * l; if (! std::isfinite (l)) return false; } return e > 1.0; }

int main()
{
    {
        Graph g; g.prepare (48000.0);
        const int a = chain::insert (g, "filter", 0); auto c = chain::read (g);
        check (a >= 0 && c.serial && names (g, c) == "filter ", "the first card makes its Input and Out");
        const int b = chain::insert (g, "reverb", 9), d = chain::insert (g, "drive", 1); c = chain::read (g);
        check (c.serial && names (g, c) == "filter drive reverb ", "added where asked: " + names (g, c));
        check (chain::move (g, b, 0) && names (g, chain::read (g)) == "reverb filter drive ", "moved to the front");
        check (chain::move (g, b, 9) && names (g, chain::read (g)) == "filter drive reverb ", "and to the end");
        g.setAmount (b, 0, 0.5f); chain::move (g, a, 1); check (names (g, chain::read (g)) == "drive filter reverb ", "swapped");
        check (chain::remove (g, d) && names (g, chain::read (g)) == "filter reverb ", "removed, the chain closes");
        check (sounds (g), "and it sounds");
        const std::string before = g.saveText(); chain::remove (g, a); g.undo (makeModule); check (g.saveText() == before, "one undo");
    }
    int straight = 0, all = 0;
    for (int s = 0; s < (int) starters().size(); ++s)
    {
        Graph g; g.prepare (48000.0); loadStarter (g, s); const std::string nm = starters()[(size_t) s].name, before = g.saveText();
        const auto c = chain::read (g); ++all; if (c.serial) ++straight;
        if (s >= (int) (starters().size() - transitionList().size())) check (c.serial, nm + ": a straight chain");
        if (c.serial) { const std::string was = names (g, c); chain::Chain same = c; Graph::Batch b (g); chain::wire (g, same); check (names (g, chain::read (g)) == was, nm + ": wiring again changes no order"); }
        const int id = chain::insert (g, "echo", 99); check (id < 0 || g.isLive (id), nm + ": an added echo is heard");
    }
    std::printf ("%d of %d presets are a straight chain\n%d failed\n", straight, all, fails); return fails;
}
