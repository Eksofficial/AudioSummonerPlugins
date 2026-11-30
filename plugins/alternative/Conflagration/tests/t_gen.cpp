// Patch generator test. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Conflagration/Source plugins/alternative/Conflagration/tests/t_gen.cpp
#include "ConflagrationGenerator.h"
#include "ConflagrationStarters.h"
#include <chrono>
#include <cstdio>
using namespace cfl;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

int main()
{
    using namespace gen;
    const int perStyle = 30;
    int totalOk = 0, total = 0, worstTries = 0; double secs = 0;
    for (int s = 0; s < kStyles; ++s)
    {
        int ok = 0, tries = 0, cards = 0, over = 0, minC = 99, maxC = 0, outs = 0; std::string lastWhy;
        const auto t0 = std::chrono::steady_clock::now();
        for (int k = 0; k < perStyle; ++k)
        {
            Options o; o.seed = (unsigned) (1000 + k * 37); o.style = (Style) s; o.size = 4 + (k % 11);
            const auto r = roll (std::string(), o);
            ++total; tries += std::max (1, r.tries); worstTries = std::max (worstTries, r.tries);
            if (! r.ok) { lastWhy = r.note; continue; }
            ++ok; ++totalOk;
            auto gp = std::make_unique<Graph>(); gp->prepare (48000.0); gp->loadText (r.text, makeModule);
            const int n = gp->moduleCount(); cards += n; minC = std::min (minC, n); maxC = std::max (maxC, n);
            outs += outsCount (*gp);
            const auto net = autolay::readNet (*gp); std::vector<lay::Pt> pos; for (int id : gp->ids()) { float x, y; gp->getPos (id, x, y); pos.push_back ({ x, y }); }
            const auto sc = autolay::score (net, pos); if (sc.crossings > 0 || sc.overlaps > 0) ++over;
        }
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); secs += sec;
        std::printf("     %-9s %2d of %d made sound, %.1f tries each, %d to %d cards (avg %.1f), %d with a cable over a card, %.2f s each %s\n", styleName ((Style) s), ok, perStyle, (double) tries / perStyle, ok ? minC : 0, maxC, ok ? (double) cards / ok : 0.0, over, sec / perStyle, ok < perStyle ? lastWhy.c_str() : "");
        check (ok >= perStyle - 2, (std::string (styleName ((Style) s)) + " mostly makes sound").c_str());
        check (outs == ok, (std::string (styleName ((Style) s)) + " always has one Out").c_str());
    }
    check (totalOk * 100 >= total * 94, "94% of rolls make sound");

    // same seed, same patch
    { Options o; o.seed = 4242; o.style = Style::Rhythm; o.size = 9; check (roll ("", o).text == roll ("", o).text, "the same seed gives the same patch"); }
    { Options a, b; a.seed = 1; b.seed = 2; a.style = b.style = Style::Pad; check (roll ("", a).text != roll ("", b).text, "another seed gives another patch"); }

    // locks: the locked cards (and cables between them) stay, with their dials
    {
        auto gp = std::make_unique<Graph>(); Graph& g = *gp; g.prepare (48000.0);
        loadStarterRaw (g, 0);
        const auto ids = g.ids();
        std::set<int> lock { ids[0], ids[1] };
        std::vector<std::string> types; std::vector<float> first;
        for (int id : lock) { types.push_back (g.get (id)->type()); first.push_back (g.get (id)->base (0)); }
        Options o; o.seed = 77; o.style = Style::Drone; o.size = 8; o.locked = lock;
        const auto r = roll (g.saveText(), o);
        check (r.ok, "a roll with two locked cards works");
        auto g2p = std::make_unique<Graph>(); g2p->prepare (48000.0); g2p->loadText (r.text, makeModule);
        bool same = true, there = true; size_t i = 0;
        for (int id : lock) { if (! g2p->valid (id)) { there = false; break; } same = same && std::string (g2p->get (id)->type()) == types[i] && std::abs (g2p->get (id)->base (0) - first[i]) < 1.0e-4f; ++i; }
        check (there && same, "the locked cards are still there, with their dials");
    }
    // breed: every pair of a few presets
    {
        int ok = 0, n = 0; const int count = (int) starters().size();
        for (int a = 0; a < count; a += 7)
            for (int b = 3; b < count; b += 11)
            {
                auto ga = std::make_unique<Graph>(), gb = std::make_unique<Graph>(); ga->prepare (48000.0); gb->prepare (48000.0);
                loadStarterRaw (*ga, a); loadStarterRaw (*gb, b);
                const auto r = breed (ga->saveText(), gb->saveText(), (unsigned) (a * 31 + b));
                ++n; if (r.ok) ++ok;
            }
        std::printf ("     breeding: %d of %d pairs made sound\n", ok, n);
        check (ok * 100 >= n * 80, "80% of bred pairs make sound");
    }
    std::printf ("%.1f s of work, worst %d tries\n%d failed\n", secs, worstTries, fails);
    return fails ? 1 : 0;
}
