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
    void p (int i, float v) { m->setParam (i, v); m->tickParams (1.0); }
    void step() { m->tickParams (1.0); m->process (c, in, out); }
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
        for (int id : a.ids()) a.get (id)->snapParams();                 // the dials start where they are set, as in a loaded patch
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
        check (std::abs (g.get (f)->base (0) - 0.2f) < 1e-6f, "Slots: the first block does not overwrite the saved dials");
        g.assignSlot (0, f, 0); renderGraph (g, 1000);                           // the new plan takes over after its 6 ms dip
        v[0] = 0.5f; g.applySlots (v);
        check (std::abs (g.get (f)->base (0) - 0.2f) < 1e-6f, "Slots: an assigned Slot that has not moved leaves the dial alone");
        v[0] = 0.9f; g.applySlots (v);
        check (std::abs (g.get (f)->base (0) - 0.9f) < 1e-6f, "Slots: a moved Slot moves its dial");
        v[1] = 0.1f; g.applySlots (v);
        check (std::abs (g.get (f)->base (0) - 0.9f) < 1e-6f, "Slots: an unassigned Slot does nothing");
        g.remove (f);
        check (g.slotModule (0) == -1, "Slots: removing a module frees its Slots");
    }


    // ---------------------------------------------------------------- Filter (after Modbap's Meridian)
    {
        auto gain = [] (int type, int mode, double fcHz, double testHz, double reso = 0.3)
        {
            One f ("filter", 0u);
            f.p (0, (float) (std::log (fcHz / 80.0) / std::log (250.0))); f.p (1, (float) reso); f.p (2, stepValue (type, 4)); f.p (3, stepValue (mode, 4));
            double s = 0, in = 0;
            for (int i = 0; i < (int) (SR * 0.6); ++i)
            {
                const double x = 0.2 * std::sin (sk::twoPi * testHz * i / SR); f.in[0] = { x, x }; f.step();
                if (i > (int) (SR * 0.3)) { s += f.out[0].l * f.out[0].l; in += x * x; }
            }
            return std::sqrt (s / std::max (1e-12, in));
        };
        auto db = [] (double g) { return 20.0 * std::log10 (std::max (1e-9, g)); };
        const double ota4 = db (gain (0, 0, 1000, 4000, 0.1)), lad4 = db (gain (1, 0, 1000, 4000, 0.1));
        std::printf ("     two octaves above the cutoff: OTA %.1f dB, Ladder %.1f dB\n", ota4, lad4);
        check (ota4 < -18 && ota4 > -32, "Filter OTA: a low-pass falls about 12 dB an octave");
        check (lad4 < ota4 - 14, "Filter Ladder: falls much faster than the OTA (24 dB an octave)");
        check (db (gain (0, 1, 1000, 250)) < -18 && db (gain (0, 1, 1000, 4000)) > -3, "Filter: high-pass keeps highs and cuts lows");
        check (db (gain (1, 1, 1000, 250, 0.1)) < -30 && db (gain (1, 1, 1000, 4000, 0.1)) > -4, "Filter Ladder: high-pass the same");
        check (db (gain (0, 2, 1000, 1000)) > db (gain (0, 2, 1000, 120)) + 10 && db (gain (0, 2, 1000, 1000)) > db (gain (0, 2, 1000, 8000)) + 10, "Filter: band-pass peaks at the cutoff");
        check (db (gain (0, 3, 1000, 1000, 0.5)) < db (gain (0, 3, 1000, 120, 0.5)) - 10, "Filter: the notch cuts at the cutoff and passes around it");
        check (db (gain (1, 0, 1000, 1000, 0.9)) > db (gain (1, 0, 1000, 1000, 0.0)) + 6, "Filter Ladder: Reso makes a peak at the cutoff");
        // comb: a pitched response, peaks at the harmonics of the cutoff frequency
        check (db (gain (2, 0, 500, 500, 0.8)) > db (gain (2, 0, 500, 750, 0.8)) + 6, "Filter Comb: a peak at the tuned pitch, a dip between the teeth");
        check (db (gain (2, 3, 500, 500, 0.8)) < db (gain (2, 3, 500, 750, 0.8)) - 3, "Filter Comb: the notch mode cuts at the tuned pitch");
        // formant: noise through the vowel A has more energy near 650 Hz than near 150 Hz or 6 kHz
        {
            One f ("filter"); f.p (0, 0.0f); f.p (1, 0.7f); f.p (2, stepValue (3, 4)); f.p (3, stepValue (1, 4));
            sk::Rng rng; rng.seed (3); std::vector<double> y;
            for (int i = 0; i < (int) (SR * 1.0); ++i) { const double x = rng.bip() * 0.3; f.in[0] = { x, x }; f.step(); y.push_back (f.out[0].l); }
            auto band = [&] (double hz) { double sc = 0, ss = 0; for (size_t i = 24000; i < y.size(); ++i) { sc += y[i] * std::cos (sk::twoPi * hz * i / SR); ss += y[i] * std::sin (sk::twoPi * hz * i / SR); } return sc * sc + ss * ss; };
            check (band (650) > 3.0 * band (150) && band (650) > 3.0 * band (6000), "Filter Formant: noise through the vowel A rings near its first formant");
        }
        // drive, phase, ping and the low-pass gate
        {
            One f ("filter"); f.p (0, 1.0f); f.p (4, 1.0f); double hv = 0, lv = 0;
            One g ("filter"); g.p (0, 1.0f);
            for (int i = 0; i < (int) (SR * 0.3); ++i) { const double x = 0.4 * std::sin (sk::twoPi * 300.0 * i / SR); f.in[0] = { x, x }; g.in[0] = { x, x }; f.step(); g.step(); if (i > 6000) { double d = f.out[0].l; hv += d * d; d = g.out[0].l; lv += d * d; } }
            check (hv > 0.5 * lv, "Filter: Drive keeps the level near the same");
        }
        {
            One f ("filter", 4u); f.p (0, 0.5f); f.p (1, 0.95f); f.p (7, 1.0f); double rms0 = 0, rms1 = 0;
            for (int i = 0; i < (int) (SR * 0.6); ++i) { f.in[0] = { 0.0, 0.0 }; f.in[2] = { (i == 1000) ? 1.0 : 0.0, 0.0 }; f.step(); if (i < 1000) rms0 += f.out[0].l * f.out[0].l; else if (i < 4000) rms1 += f.out[0].l * f.out[0].l; }
            check (rms0 == 0.0 && rms1 > 1e-6, "Filter Ping: a gate with nothing at the input makes it ring");
        }
        {
            One f ("filter", 4u); f.p (0, 0.9f); f.p (6, 1.0f); double closed = 0, open = 0;
            for (int i = 0; i < (int) (SR * 1.0); ++i)
            {
                const double x = 0.3 * std::sin (sk::twoPi * 200.0 * i / SR); f.in[0] = { x, x }; f.in[2] = { (i >= 24000 && i < 25000) ? 1.0 : 0.0, 0.0 }; f.step();
                if (i > 12000 && i < 20000) closed += f.out[0].l * f.out[0].l; if (i > 24200 && i < 25000) open += f.out[0].l * f.out[0].l;
            }
            check (open > 20.0 * closed, "Filter LPG: shut until a gate opens it, then it closes again");
        }
        {
            bool fin = true; sk::Rng rng; rng.seed (9);
            for (int ty = 0; ty < 4; ++ty) for (int md = 0; md < 4; ++md)
            {
                One f ("filter", 7u); f.p (2, stepValue (ty, 4)); f.p (3, stepValue (md, 4));
                for (int i = 0; i < 100000; ++i)
                {
                    if (i % 500 == 0) { f.p (0, (float) rng.uni()); f.p (1, (float) rng.uni()); f.p (4, (float) rng.uni()); f.p (5, (float) rng.uni()); f.p (6, (float) rng.uni()); }
                    f.in[0] = { rng.bip(), rng.bip() }; f.in[1] = { rng.bip(), 0.0 }; f.in[2] = { (i % 3000 < 100) ? 1.0 : 0.0, 0.0 }; f.step();
                    if (! std::isfinite (f.out[0].l) || ! std::isfinite (f.out[0].r) || std::abs (f.out[0].l) > 60.0) fin = false;
                }
            }
            check (fin, "Filter: every type and mode stays finite and bounded while every dial is thrown about");
        }
    }

    // ---------------------------------------------------------------- Siren
    {
        auto hz = [] (int wave, double pitchCv)
        {
            One s ("siren"); s.p (0, stepValue (wave, 5)); s.p (1, 0.5f); s.in[0] = { pitchCv, 0.0 }; std::vector<double> y;
            for (int i = 0; i < (int) (SR * 2); ++i) { s.step(); y.push_back (s.out[0].l); }
            int z = 0; for (size_t i = (size_t) SR + 1; i < y.size(); ++i) if (y[i - 1] < 0 && y[i] >= 0) ++z;
            return std::make_pair (z, y);
        };
        const double base = SirenModule::hzOf (0.5);
        for (int w = 0; w < 5; ++w)
        {
            const auto r = hz (w, 0.0); bool fin = true; double pk = 0; for (double v : r.second) { if (! std::isfinite (v)) fin = false; pk = std::max (pk, std::abs (v)); }
            check (fin && pk > 0.3 && pk < 1.0 && std::abs (r.first - base) < 2.5, (std::string ("Siren: ") + SirenModule::kWaves[w] + " is steady at the pitch set").c_str());
        }
        check (std::abs (hz (0, 0.5).first - base * 2.0) < 4.0, "Siren: Pitch CV 0.5 is an octave up");
        check (std::abs (hz (0, -0.5).first - base * 0.5) < 2.0, "Siren: a negative Pitch CV is down");
        One g ("siren", 2u); g.p (2, 0.3f); std::vector<double> y;
        for (int i = 0; i < (int) (SR * 2); ++i) { g.in[1] = { (i == 100) ? 1.0 : 0.0, 0.0 }; g.step(); y.push_back (g.out[0].l); }
        check (rmsOf (y, 100, 4800) > 3.0 * rmsOf (y, 48000, 96000) && rmsOf (y, 48000, 96000) < 0.02, "Siren: with a gate it plays a note that dies away");
    }

    // ---------------------------------------------------------------- fuse amounts and the live signal
    {
        Graph g; g.prepare (SR);
        const int sir = g.add (makeModule ("siren")), tide = g.add (makeModule ("tide")), flt = g.add (makeModule ("filter")), out = g.add (makeModule ("out"));
        g.connect (sir, 0, flt, 0); g.connect (flt, 0, out, 0); g.connect (tide, 0, flt, 1);
        g.get (tide)->setParam (1, 0.6f); g.get (tide)->setParam (2, 1.0f); g.get (tide)->setParam (0, 0.5f);      // a square wave
        check (g.amount (flt, 1) == 1.0f, "amount: a new fuse lets all of it through");
        double lo = 1e9, hi = -1e9, l, r; Context c; c.sr = SR;
        for (int i = 0; i < (int) (SR * 4); ++i) { g.process (c, l, r); if (i > 4800 && i % 16 == 3) { const float v = g.peekOut (tide, 0); lo = std::min (lo, (double) v); hi = std::max (hi, (double) v); } }
        check (lo < -0.9 && hi > 0.9, "peek: the window can read a control swinging negative and positive");
        {
            std::vector<float> w (400), sl (128);
            g.scopeCopy (sir, true, w.data(), 400); g.scopeCopy (tide, false, sl.data(), 128);
            float wlo = 9, whi = -9, slo = 9, shi = -9;
            for (float v : w) { wlo = std::min (wlo, v); whi = std::max (whi, v); }
            for (float v : sl) { slo = std::min (slo, v); shi = std::max (shi, v); }
            check (wlo < -0.1f && whi > 0.1f, "scope: a Siren's wave shows as a wave");
            check (slo < -0.9f && shi > 0.9f, "scope: a slow control signal shows both its signs");
        }
        g.setAmount (flt, 1, -0.5f);
        for (int i = 0; i < 4800; ++i) g.process (c, l, r);
        const float arriving = g.peekIn (flt, 1), src = g.peekOut (tide, 0);
        check (std::abs (arriving + 0.5f * src) < 1e-4f && std::abs (src) > 0.9f, "amount: a negative amount turns the signal over and scales it");
        const auto y1 = renderGraph (g, 12000, 300.0, 0.0);
        g.setAmount (flt, 1, 0.0f);
        const auto y2 = renderGraph (g, 12000, 300.0, 0.0);
        check (y1 != y2, "amount: 0 switches the modulation off");
        const std::string txt = g.saveText(); g.setAmount (flt, 1, -0.5f);
        Graph h; h.prepare (SR); h.loadText (g.saveText(), makeModule);
        check (std::abs (h.amount (flt, 1) + 0.5f) < 1e-5f && h.saveText() == g.saveText(), "amount: saved with the patch and loaded back");
        g.disconnect (flt, 1);
        check (g.amount (flt, 1) == 1.0f, "amount: back to 1 when the fuse is removed");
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

    // ---------------------------------------------------------------- delay compensation and undo
    {
        Graph g; g.prepare (SR);
        const int in = g.add (makeModule ("input")), pit = g.add (makeModule ("pitch")), off = g.add (makeModule ("offering")), out = g.add (makeModule ("out"));
        g.connect (in, 0, pit, 0); g.connect (pit, 0, off, 0); g.connect (in, 0, off, 1); g.connect (off, 0, out, 0);
        const int lat = g.latency();
        check (lat >= 1000, "delay compensation: the plan reports the longer path's latency");
        Context c; c.sr = SR;
        std::vector<double> y;
        double l, r;
        for (int i = 0; i < 3000; ++i) { c.inL = c.inR = (i == 0 ? 1.0 : 0.0); g.process (c, l, r); y.push_back (l); }
        double early = 0.0; for (int i = 1; i < lat - 2; ++i) early = std::max (early, std::abs (y[(size_t) i]));
        check (std::abs (y[(size_t) lat]) > 0.3 && early < 0.05, "delay compensation: the short path arrives with the long one, not before it");
        g.setAmount (off, 0, 0.0f);

        Graph u; u.prepare (SR);
        const int a = u.add (makeModule ("siren")), o = u.add (makeModule ("out"));
        u.connect (a, 0, o, 0);
        check (u.canUndo() && ! u.canRedo(), "undo: edits are kept");
        u.undo (makeModule);                                         // the fuse is gone
        check (u.allFuses().empty() && u.moduleCount() == 2, "undo: a fuse comes back off");
        u.undo (makeModule); u.undo (makeModule);
        check (u.moduleCount() == 0, "undo: modules added come back off, one step each");
        u.redo (makeModule); u.redo (makeModule); u.redo (makeModule);
        check (u.moduleCount() == 2 && u.allFuses().size() == 1, "undo: redo puts them all back");
        const float before = u.get (a)->base (0);
        u.mark(); u.get (a)->setParam (0, 0.9f);
        u.undo (makeModule);
        check (std::abs (u.get (a)->base (0) - before) < 0.01f, "undo: a dial turn after mark() goes back");
        u.removeAll(); u.undo (makeModule);
        check (u.moduleCount() == 2 && u.allFuses().size() == 1, "undo: clearing the patch can be undone");
        u.mark ("k"); u.setAmount (o, 0, 0.5f); u.mark ("k"); u.setAmount (o, 0, 0.2f);   // one gesture
        u.undo (makeModule);
        check (std::abs (u.amount (o, 0) - 1.0f) < 0.01f, "undo: a wheel gesture is one step");
    }

    std::printf ("%d failed\n", fails);
    return fails ? 1 : 0;
}
