// Works out where each preset's cards go so that no cable runs over a card (and no cards overlap), and checks them.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Conflagration/Source plugins/alternative/Conflagration/tests/gen_layouts.cpp -o gen
//   ./gen write plugins/alternative/Conflagration/Source/ConflagrationLayouts.h     (then ./gen again to check)
#include "ConflagrationStarters.h"
#include "ConflagrationLayout.h"
#include <cstdio>
#include <random>
using namespace cfl;

struct Node { int id; std::string type; int nIn, nOut, nPar; float w, h; };
struct Net
{
    std::vector<Node> n; std::vector<Graph::Fuse> f;
    int index (int id) const { for (size_t i = 0; i < n.size(); ++i) if (n[i].id == id) return (int) i; return -1; }
};
static Net readNet (Graph& g)
{
    Net net;
    for (int id : g.ids())
    {
        auto* m = g.get (id);
        Node nd { id, m->type(), (int) g.insOf (id).size(), (int) g.outsOf (id).size(), (int) m->params().size(), 0, 0 };
        nd.w = lay::cardW (nd.type); nd.h = lay::cardH (nd.type, nd.nIn, nd.nOut, nd.nPar); net.n.push_back (nd);
    }
    net.f = g.allFuses();
    return net;
}
static lay::Pt outJack (const Net& net, const std::vector<lay::Pt>& pos, int fm, int fp) { const int i = net.index (fm); return lay::jack (pos[(size_t) i], net.n[(size_t) i].type, fp, true); }
static lay::Pt inJack (const Net& net, const std::vector<lay::Pt>& pos, int tm, int tp)
{
    const int i = net.index (tm); const auto& nd = net.n[(size_t) i];
    return tp >= kParamBase ? lay::dialJack (pos[(size_t) i], nd.type, nd.nIn, nd.nOut, tp - kParamBase) : lay::jack (pos[(size_t) i], nd.type, tp, false);
}
struct Score { int crossings = 0, overlaps = 0, backward = 0; double cost = 0; };
static Score score (const Net& net, const std::vector<lay::Pt>& pos)
{
    Score s; const float margin = 8.0f;
    for (size_t i = 0; i < net.n.size(); ++i)
        for (size_t j = i + 1; j < net.n.size(); ++j)
        {
            const float gap = 26.0f;
            if (pos[i].x < pos[j].x + net.n[j].w + gap && pos[j].x < pos[i].x + net.n[i].w + gap && pos[i].y < pos[j].y + net.n[j].h + gap && pos[j].y < pos[i].y + net.n[i].h + gap) ++s.overlaps;
        }
    double length = 0;
    for (const auto& f : net.f)
    {
        const auto a = outJack (net, pos, f.fm, f.fp), b = inJack (net, pos, f.tm, f.tp);
        lay::Pt c1, c2; lay::bezier (a, b, c1, c2);
        length += std::abs (b.x - a.x) + std::abs (b.y - a.y);
        if (b.x < a.x + 24.0f) ++s.backward;
        const int fi = net.index (f.fm), ti = net.index (f.tm);
        for (size_t k = 0; k < net.n.size(); ++k)
        {
            if ((int) k == fi || (int) k == ti) continue;
            const lay::Box box { pos[k].x - margin, pos[k].y - margin, net.n[k].w + 2 * margin, net.n[k].h + 2 * margin };
            for (int t = 1; t < 24; ++t) if (box.contains (lay::bezierAt (a, c1, c2, b, (float) t / 24.0f))) { ++s.crossings; break; }
        }
    }
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (size_t i = 0; i < net.n.size(); ++i) { x0 = std::min (x0, pos[i].x); x1 = std::max (x1, pos[i].x + net.n[i].w); y0 = std::min (y0, pos[i].y); y1 = std::max (y1, pos[i].y + net.n[i].h); }
    s.cost = s.crossings * 1000.0 + s.overlaps * 6000.0 + s.backward * 150.0 + length * 0.02 + (y1 - y0) * 0.05 + (x1 - x0) * 0.03;
    return s;
}
static std::vector<lay::Pt> layOut (const Net& net, unsigned seed)
{
    const size_t N = net.n.size();
    // layers: the longest road from a source (a cable into a Return does not count: it is the one that turns back)
    std::vector<int> layer (N, 0);
    for (size_t pass = 0; pass < N + 1; ++pass)
        for (const auto& f : net.f)
        {
            const int a = net.index (f.fm), b = net.index (f.tm);
            if (net.n[(size_t) b].type == "return") continue;
            layer[(size_t) b] = std::max (layer[(size_t) b], layer[(size_t) a] + 1);
        }
    int maxL = 0; for (int l : layer) maxL = std::max (maxL, l);
    std::vector<float> colW ((size_t) maxL + 1, 0.0f);
    for (size_t i = 0; i < N; ++i) colW[(size_t) layer[i]] = std::max (colW[(size_t) layer[i]], net.n[i].w);
    std::vector<float> colX ((size_t) maxL + 1, 20.0f);
    for (int l = 1; l <= maxL; ++l) colX[(size_t) l] = colX[(size_t) l - 1] + colW[(size_t) l - 1] + 64.0f;
    std::vector<lay::Pt> pos (N); std::vector<float> fill ((size_t) maxL + 1, 40.0f);
    for (size_t i = 0; i < N; ++i) { pos[i].x = colX[(size_t) layer[i]]; pos[i].y = fill[(size_t) layer[i]]; fill[(size_t) layer[i]] += net.n[i].h + 40.0f; }
    std::mt19937 rng (seed);
    auto cur = score (net, pos); auto best = pos; auto bestS = cur;
    const int iters = 9000;
    for (int it = 0; it < iters; ++it)
    {
        const double T = 600.0 * std::pow (0.004, (double) it / iters);
        const size_t k = rng() % N, j = rng() % N; const auto old = pos[k], oldJ = pos[j];
        static const float dys[] = { 15, 30, 60, 120, 240, 400 }, dxs[] = { 20, 45, 90, 180 };
        const float dy = dys[rng() % 6] * ((rng() & 1) ? 1.0f : -1.0f), dx = dxs[rng() % 4] * ((rng() & 1) ? 1.0f : -1.0f);
        const int mode = (int) (rng() % 4);
        if (mode == 0) pos[k].y += dy; else if (mode == 1) pos[k].x += dx; else if (mode == 2) { pos[k].y += dy; pos[k].x += dx * 0.5f; }
        else std::swap (pos[k].y, pos[j].y);
        const auto s = score (net, pos);
        if (s.cost <= cur.cost || std::exp ((cur.cost - s.cost) / T) > (double) (rng() % 100000) / 100000.0) { cur = s; if (s.cost < bestS.cost) { bestS = s; best = pos; } }
        else { pos[k] = old; pos[j] = oldJ; }
    }
    pos = best;
    float x0 = 1e9f, y0 = 1e9f; for (const auto& p : pos) { x0 = std::min (x0, p.x); y0 = std::min (y0, p.y); }
    for (auto& p : pos) { p.x += 20.0f - x0; p.y += 40.0f - y0; }
    return pos;
}

int main (int argc, char** argv)
{
    const bool write = argc > 2 && std::string (argv[1]) == "write";
    std::string out = "#pragma once\n// Generated by tests/gen_layouts.cpp: the places of every preset's cards (x, y), in the order of the cards' numbers.\n#include <utility>\n#include <vector>\nnamespace cfl\n{\n    inline const std::vector<std::vector<std::pair<float, float>>>& presetLayouts()\n    {\n        static const std::vector<std::vector<std::pair<float, float>>> v =\n        {\n";
    int bad = 0, total = (int) starters().size();
    for (int i = 0; i < total; ++i)
    {
        Graph g; g.prepare (48000.0);
        loadStarterRaw (g, i);
        const Net net = readNet (g);
        std::vector<lay::Pt> pos;
        if (write)
        {
            Score bestS; bestS.cost = 1e18;
            for (unsigned seed = 1; seed <= 6; ++seed) { auto p = layOut (net, seed * 7919u); const auto s = score (net, p); if (s.cost < bestS.cost) { bestS = s; pos = p; } }
        }
        else { loadStarter (g, i); for (int id : g.ids()) { float x, y; g.getPos (id, x, y); pos.push_back ({ x, y }); } }
        const auto s = score (net, pos);
        std::printf ("%-22s %2d cards %2d cables: %d over a card, %d overlapping, %d turning back\n", starters()[(size_t) i].name, (int) net.n.size(), (int) net.f.size(), s.crossings, s.overlaps, s.backward);
        if (s.crossings > 0 || s.overlaps > 0) ++bad;
        out += "            {";
        for (size_t k = 0; k < pos.size(); ++k) { char b[64]; std::snprintf (b, sizeof b, " { %.1ff, %.1ff },", pos[k].x, pos[k].y); out += b; }
        out += " },\n";
    }
    out += "        };\n        return v;\n    }\n}\n";
    if (write) { FILE* f = std::fopen (argv[2], "w"); std::fputs (out.c_str(), f); std::fclose (f); }
    std::printf ("%d of %d presets still have a cable over a card or cards overlapping\n", bad, total);
    return bad ? 1 : 0;
}
