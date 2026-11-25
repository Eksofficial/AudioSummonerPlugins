// Conflagration: engine modules, patch text, automation Slots, latency and a threaded stress test.
// g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/alternative/Conflagration/Source plugins/alternative/Conflagration/tests/t_patch.cpp
#include "ConflagrationRack.h"
#include <chrono>
#include <cstdio>
#include <set>
#include <thread>
using namespace cfl;
static const double SR = 48000.0;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

struct One
{
    std::unique_ptr<Module> m; Context c; Val in[kMaxIn], out[kMaxOut];
    explicit One (const char* type, unsigned mask = 0) { m = makeModule (type); m->applyDefaults(); m->prepare (SR); m->reset(); m->setConnected (mask); c.sr = SR; }
    void p (int i, float v) { m->setParam (i, v); }
    void step() { m->process (c, in, out); }
};
static double rmsOf (const std::vector<double>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < x.size(); ++i) s += x[i] * x[i]; return std::sqrt (s / std::max<size_t> (1, b - a)); }
static std::vector<float> renderGraph (Graph& g, int n, double hz = 300.0, double amp = 0.4)
{
    std::vector<float> y; Context c; c.sr = SR; double l, r;
    for (int i = 0; i < n; ++i) { c.inL = c.inR = amp * std::sin (sk::twoPi * hz * i / SR); g.process (c, l, r); y.push_back ((float) l); }
    return y;
}

int main()
{
    // ---------------------------------------------------------------- Stair
    {
        One s ("stair"); s.p (0, 0.75f); std::vector<double> y; bool fin = true;
        for (int i = 0; i < (int) (SR * 10); ++i) { s.step(); y.push_back (s.out[0].l); if (! std::isfinite (s.out[0].l) || std::abs (s.out[0].l) > 1.0) fin = false; }
        const double a = rmsOf (y, 0, 48000), b = rmsOf (y, (size_t) (SR * 9), (size_t) (SR * 10));
        check (fin && a > 0.05 && std::abs (a - b) / a < 0.25, "Stair: it climbs for 10 s, finite, and the level stays the same");
        One up ("stair"), dn ("stair"); up.p (0, 1.0f); dn.p (0, 0.0f); double d = 0;
        for (int i = 0; i < 48000; ++i) { up.step(); dn.step(); d += std::abs (up.out[0].l - dn.out[0].l); }
        check (d > 100.0, "Stair: up and down are different");
        One cv ("stair"); cv.p (0, 0.5f); cv.in[0] = { 1.0, 0.0 }; One flat ("stair"); flat.p (0, 0.5f); double dd = 0;
        for (int i = 0; i < 24000; ++i) { cv.step(); flat.step(); dd += std::abs (cv.out[0].l - flat.out[0].l); }
        check (dd > 50.0, "Stair: the Rate CV moves it");
    }

    // ---------------------------------------------------------------- Echo
    {
        One e ("echo"); e.p (0, 0.5f); e.p (1, 0.5f); e.p (2, 1.0f); e.p (3, 0.0f); e.p (4, 1.0f);
        const int d = (int) std::lround (0.01 * std::pow (150.0, 0.5) * SR);
        std::vector<double> y; for (int i = 0; i < (int) (SR * 1.5); ++i) { e.in[0] = { i == 100 ? 1.0 : 0.0, i == 100 ? 1.0 : 0.0 }; e.step(); y.push_back (e.out[0].l); }
        size_t at1 = 0; double best = 0; for (size_t i = 200; i < y.size(); ++i) if (std::abs (y[i]) > best) { best = std::abs (y[i]); at1 = i; }
        check (std::abs ((int) at1 - (100 + d)) <= 2, "Echo: the first repeat comes at the Time set");
        double second = 0; for (int i = 100 + 2 * d - 6; i < 100 + 2 * d + 6; ++i) second = std::max (second, std::abs (y[(size_t) i]));
        check (second > 0.2 * best && second < 0.8 * best, "Echo: Feedback gives a quieter second repeat");
        One w ("echo"); w.p (0, 0.5f); w.p (3, 1.0f); w.p (4, 1.0f); std::vector<int> pos;
        for (int k = 0; k < 4; ++k)
        {
            for (int i = 0; i < 20000; ++i) { w.in[0] = { i == 10 ? 1.0 : 0.0, 0.0 }; w.step(); }
            double bst = 0; int p = 0; for (int i = 0; i < 20000; ++i) { w.in[0] = { 0.0, 0.0 }; w.step(); if (std::abs (w.out[0].l) > bst && i > 3000) { bst = std::abs (w.out[0].l); p = i; } }
            pos.push_back (p);
        }
        check (std::set<int> (pos.begin(), pos.end()).size() > 1, "Echo: Wow makes the repeats wander");
        One mix0 ("echo"); mix0.p (4, 0.0f); mix0.in[0] = { 0.3, 0.3 }; mix0.step();
        check (std::abs (mix0.out[0].l - 0.3) < 1e-6, "Echo: Mix 0 is the dry sound");
    }

    // ---------------------------------------------------------------- Reverb
    {
        auto tail = [] (float decay)
        {
            One r ("reverb"); r.p (3, 1.0f); r.p (1, decay); std::vector<double> y;
            for (int i = 0; i < (int) (SR * 3); ++i) { r.in[0] = { i == 0 ? 1.0 : 0.0, i == 0 ? 1.0 : 0.0 }; r.step(); y.push_back (r.out[0].l); }
            return rmsOf (y, (size_t) (SR * 1.5), (size_t) (SR * 2.5)) / std::max (1e-9, rmsOf (y, (size_t) (SR * 0.1), (size_t) (SR * 0.6)));
        };
        const double sh = tail (0.1f), lg = tail (0.9f);
        check (lg > 3.0 * sh, "Reverb: a longer Decay keeps its tail");
        One m0 ("reverb"); m0.p (3, 0.0f); m0.in[0] = { 0.3, 0.3 }; m0.step();
        check (std::abs (m0.out[0].l - 0.3) < 1e-6, "Reverb: Mix 0 is the dry sound");
        One bad ("reverb"); bool fin = true; sk::Rng rng; rng.seed (5);
        for (int i = 0; i < 200000; ++i) { bad.p (0, (float) rng.uni()); bad.p (1, (float) rng.uni()); bad.in[0] = { rng.bip(), rng.bip() }; bad.step(); if (! std::isfinite (bad.out[0].l)) fin = false; }
        check (fin, "Reverb: stays finite while its dials are thrown about");
    }

    // ---------------------------------------------------------------- Pitch
    {
        One p ("pitch"); p.p (0, 0.75f);                                         // +12 semitones
        std::vector<double> y; for (int i = 0; i < (int) (SR * 2); ++i) { const double v = 0.4 * std::sin (sk::twoPi * 440.0 * i / SR); p.in[0] = { v, v }; p.step(); y.push_back (p.out[0].l); }
        int z = 0; for (size_t i = (size_t) SR + 1; i < y.size(); ++i) if (y[i - 1] < 0 && y[i] >= 0) ++z;
        std::printf ("     440 Hz up an octave measures %d Hz, latency %d samples\n", z, p.m->latency());
        check (z > 850 && z < 910, "Pitch: +12 semitones turns 440 Hz into about 880 Hz");
        check (p.m->latency() > 0 && p.m->latency() < 4096, "Pitch: it reports a latency");
        Graph g; g.prepare (SR);
        const int in = g.add (makeModule ("input")), pit = g.add (makeModule ("pitch")), out = g.add (makeModule ("out"));
        g.connect (in, 0, pit, 0); g.connect (pit, 0, out, 0);
        check (g.latency() == g.get (pit)->latency(), "Pitch: the patch reports that latency");
        g.remove (pit); g.connect (in, 0, out, 0);
        check (g.latency() == 0, "Pitch: and none once it is gone");
    }

    // ---------------------------------------------------------------- the patch as text
    {
        Graph a; a.prepare (SR);
        const int in = a.add (makeModule ("input")), f = a.add (makeModule ("filter")), d = a.add (makeModule ("drive")), t = a.add (makeModule ("tide")),
                  mo = a.add (makeModule ("morse")), cd = a.add (makeModule ("candle")), out = a.add (makeModule ("out"));
        a.connect (in, 0, f, 0); a.connect (f, 0, d, 0); a.connect (d, 0, out, 0); a.connect (t, 0, f, 1); a.connect (cd, 0, mo, 0); a.connect (mo, 1, d, 1);
        a.get (f)->setParam (0, 0.31f); a.get (d)->setParam (0, 0.77f); a.get (mo)->setText ("HELLO WORLD\\ x");
        a.setPos (f, 240.0f, 60.0f); a.assignSlot (3, f, 1);
        const std::string txt = a.saveText();
        Graph b; b.prepare (SR);
        check (b.loadText (txt, makeModule), "patch text: it loads");
        check (b.saveText() == txt, "patch text: save, load and save again gives the same text");
        const auto ya = renderGraph (a, 24000), yb = renderGraph (b, 24000);
        check (ya == yb, "patch text: the loaded patch sounds exactly like the saved one");
        check (b.get (mo)->getText() == "HELLO WORLD\\ x" && b.slotModule (3) == f && b.slotParam (3) == 1, "patch text: the Morse text and the Slot assignment come back");
        float x, y; b.getPos (f, x, y);
        check (std::abs (x - 240.0f) < 0.01f && std::abs (y - 60.0f) < 0.01f, "patch text: positions come back");
        Graph c; c.prepare (SR); c.add (makeModule ("out"));
        check (! c.loadText ("this is not a patch", makeModule) && c.moduleCount() == 1, "patch text: rubbish is refused and the patch is left alone");
        Graph e; e.prepare (SR); e.loadText ("CFL1\nm 0 nonsense 0 0\nm 1 out 0 0 0.5\nf 0 0 1 0\nf 7 7 8 8\n", makeModule);
        check (e.moduleCount() == 1 && e.allFuses().empty(), "patch text: unknown modules and fuses to nowhere are skipped");
    }

    // ---------------------------------------------------------------- automation Slots
    {
        Graph g; g.prepare (SR);
        const int in = g.add (makeModule ("input")), f = g.add (makeModule ("filter")), out = g.add (makeModule ("out"));
        g.connect (in, 0, f, 0); g.connect (f, 0, out, 0);
        float v[kSlots]; for (float& s : v) s = 0.5f;
        g.get (f)->setParam (0, 0.2f);
        renderGraph (g, 1000);
        g.applySlots (v);                                                        // the first call only learns the values
        check (std::abs (g.get (f)->param (0) - 0.2f) < 1e-6f, "Slots: the first block does not overwrite the saved dials");
        g.assignSlot (0, f, 0); renderGraph (g, 1000);                           // the new plan takes over after its 6 ms dip
        v[0] = 0.5f; g.applySlots (v);
        check (std::abs (g.get (f)->param (0) - 0.2f) < 1e-6f, "Slots: an assigned Slot that has not moved leaves the dial alone");
        v[0] = 0.9f; g.applySlots (v);
        check (std::abs (g.get (f)->param (0) - 0.9f) < 1e-6f, "Slots: a moved Slot moves its dial");
        v[1] = 0.1f; g.applySlots (v);
        check (std::abs (g.get (f)->param (0) - 0.9f) < 1e-6f, "Slots: an unassigned Slot does nothing");
        g.remove (f);
        check (g.slotModule (0) == -1, "Slots: removing a module frees its Slots");
    }

    // ---------------------------------------------------------------- threads: the audio thread runs while the patch is edited
    {
        Graph g; g.prepare (SR);
        const int in = g.add (makeModule ("input")), f = g.add (makeModule ("filter")), out = g.add (makeModule ("out"));
        g.connect (in, 0, f, 0); g.connect (f, 0, out, 0);
        std::atomic<bool> stop { false }; std::atomic<long long> samples { 0 }; std::atomic<bool> bad { false };
        std::thread audio ([&]
        {
            Context c; c.sr = SR; double l, r; float v[kSlots]; for (float& s : v) s = 0.5f; long long n = 0;
            while (! stop.load())
            {
                for (int i = 0; i < 256; ++i)
                {
                    c.inL = c.inR = 0.3 * std::sin (0.07 * (double) n++); c.playing = true; c.ppq = n / SR * 2.0;
                    g.process (c, l, r);
                    if (! std::isfinite (l) || ! std::isfinite (r) || std::abs (l) > 100.0) bad = true;
                }
                v[(size_t) (n / 256 % kSlots)] = (float) ((n / 256 % 7) / 7.0);
                g.applySlots (v);
                samples += 256;
            }
        });
        sk::Rng rng; rng.seed (99); const auto types = moduleTypes(); long long edits = 0;
        const auto t0 = std::chrono::steady_clock::now();
        while (std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() < 3.0)
        {
            const auto ids = g.ids(); const int pick = rng.below (8);
            if (pick == 0 && g.moduleCount() < kMaxModules) g.add (makeModule (types[(size_t) rng.below ((int) types.size())]));
            else if (pick == 1 && ids.size() > 3) g.remove (ids[(size_t) rng.below ((int) ids.size())]);
            else if (pick == 2 || pick == 3)
            {
                const int a = ids[(size_t) rng.below ((int) ids.size())], b = ids[(size_t) rng.below ((int) ids.size())];
                const auto& oa = g.outsOf (a); const auto& ib = g.insOf (b);
                if (! oa.empty() && ! ib.empty()) g.connect (a, rng.below ((int) oa.size()), b, rng.below ((int) ib.size()));
            }
            else if (pick == 4) { const int b = ids[(size_t) rng.below ((int) ids.size())]; if (! g.insOf (b).empty()) g.disconnect (b, rng.below ((int) g.insOf (b).size())); }
            else if (pick == 5) { const int a = ids[(size_t) rng.below ((int) ids.size())]; g.get (a)->setParam (0, (float) rng.uni()); }
            else if (pick == 6) g.assignSlot (rng.below (kSlots), ids[(size_t) rng.below ((int) ids.size())], rng.below (3));
            else { const std::string t = g.saveText(); Graph other; other.prepare (SR); other.loadText (t, makeModule); }
            g.collect(); ++edits;
        }
        stop = true; audio.join();
        std::printf ("     %lld edits while %.1f s of audio ran, %d modules left\n", edits, (double) samples.load() / SR, g.moduleCount());
        check (! bad.load(), "threads: the audio stayed finite and in range through every edit");
        check (edits > 1000 && samples.load() > (long long) SR, "threads: and a lot of both happened");
    }

    std::printf ("%d failed\n", fails);
    return fails ? 1 : 0;
}
