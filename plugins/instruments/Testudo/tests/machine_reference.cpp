// Plays the cases reference_render.js made through TestudoMachine.h and compares them. With one hand a shield is compared sample by
// sample; several hands fall between the preview's blocks, so there the loudness in five bands is compared.
#include <cstdio>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include "TestudoMachine.h"

static void bands (const std::vector<double>& x, double* e)
{
    static const double fc[4] = { 300, 1200, 3500, 8000 }; double lp[4][2] {}; for (int i = 0; i < 5; ++i) e[i] = 0;
    for (double in : x) { for (int q = 0; q < 4; ++q) { const double k = 1 - std::exp (-tst::kTau * fc[q] / 48000); lp[q][0] += k * (in - lp[q][0]); lp[q][1] += k * (lp[q][0] - lp[q][1]); e[q] += lp[q][1] * lp[q][1]; in -= lp[q][1]; } e[4] += in * in; }
}
int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : "."; std::ifstream in (dir + "/cases.txt"); std::string line; int n = 0, bad = 0;
    while (std::getline (in, line))
    {
        std::istringstream s (line); tst::Pars p; std::string name; s >> name >> p.spot >> p.smooth >> p.drive >> p.shut >> p.yard >> p.yardT >> p.wide; bool one = true;
        for (auto& q : p.s) { s >> q.wall >> q.by >> q.hands >> q.spread >> q.tune >> q.bend >> q.ring; one = one && q.hands == 1; }
        const int N = 144000; std::ifstream f (dir + "/" + std::to_string (n) + ".f32", std::ios::binary); std::vector<float> ref ((size_t) N * 2); f.read ((char*) ref.data(), (long) (ref.size() * 4));
        auto m = std::make_unique<tst::Machine>(); m->prepare (48000); m->setPars (p); std::vector<double> a, b; double off = 0, pk = 0; int same = -1;
        for (int i = 0; i < N; ++i)
        {
            if (i % 24000 == 0 && i < 120000) m->strike (i / 24000, .9); if (i == 132000) m->drop();
            const auto o = m->process(); const double l = ref[(size_t) (2 * i)], r = ref[(size_t) (2 * i + 1)]; off = std::max (off, std::max (std::abs (o.l - l), std::abs (o.r - r))); if (same < 0 && off > 1e-4) same = i; pk = std::max (pk, std::abs (l)); a.push_back (l); b.push_back (o.l);
        }
        double ea[5], eb[5], worst = 0, tot = 0; bands (a, ea); bands (b, eb); for (double q : ea) tot += q; for (int i = 0; i < 5; ++i) if (ea[i] > tot * 1e-3) worst = std::max (worst, std::abs (10 * std::log10 ((eb[i] + 1e-12) / (ea[i] + 1e-12))));
        const bool ok = one ? off < 1e-3 : worst < 1.0; if (! ok) ++bad;
        std::printf ("%-14s %s  %s, the same for %.1f ms, furthest apart %.6f, bands within %.2f dB, peak %.2f\n", name.c_str(), ok ? "ok  " : "LOOK", one ? "one hand" : "hands   ", (same < 0 ? N : same) / 48.0, off, worst, pk); ++n;
    }
    std::printf ("%d cases, %d to look at\n", n, bad); return bad ? 1 : 0;
}
