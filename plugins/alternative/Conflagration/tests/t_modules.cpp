// Conflagration module test (stages 2 and 3). g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Conflagration/Source plugins/alternative/Conflagration/tests/t_modules.cpp
#include "ConflagrationRack.h"
#include <chrono>
#include <set>
#include <cstdio>
using namespace cfl;
static const double SR = 48000.0;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

// one module, run by hand
struct One
{
    std::unique_ptr<Module> m; Context c; Val in[kMaxIn], out[kMaxOut];
    explicit One (const char* type, unsigned connectedMask = 0)
    {
        m = makeModule (type); m->applyDefaults(); m->prepare (SR); m->reset(); m->setConnected (connectedMask); c.sr = SR;
    }
    void p (int i, float v) { m->setParam (i, v); }
    void step() { m->process (c, in, out); }
};
static int upCrossings (const std::vector<double>& x) { int n = 0; for (size_t i = 1; i < x.size(); ++i) if (x[i - 1] < 0 && x[i] >= 0) ++n; return n; }
static double rmsOf (const std::vector<double>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < x.size(); ++i) s += x[i] * x[i]; return std::sqrt (s / std::max<size_t> (1, b - a)); }
static double peakOf (const std::vector<double>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < x.size(); ++i) s = std::max (s, std::abs (x[i])); return s; }

int main()
{
    // ---------------------------------------------------------------- Tide
    {
        One t ("tide"); t.p (0, 0.6667f); t.p (1, 0.0f); t.p (2, 1.0f);            // 2 Hz sine
        std::vector<double> y, ph; for (int i = 0; i < (int) (SR * 10); ++i) { t.step(); y.push_back (t.out[0].l); ph.push_back (t.out[1].l); }
        const int n = upCrossings (y);
        check (n >= 19 && n <= 21, "Tide: 2 Hz gives 20 cycles in 10 s");
        check (std::abs (peakOf (y, 0, y.size()) - 1.0) < 0.02 && std::abs (rmsOf (y, 0, y.size()) - 0.707) < 0.02, "Tide: a sine at full Depth peaks at 1 (RMS 0.707)");
        check (peakOf (ph, 0, ph.size()) <= 1.0 && *std::min_element (ph.begin(), ph.end()) >= -1.0, "Tide: the Phase output stays in -1..1");
        One sq ("tide"); sq.p (0, 0.6667f); sq.p (1, 0.6f); sq.p (2, 1.0f);
        std::vector<double> ys; for (int i = 0; i < (int) (SR * 4); ++i) { sq.step(); ys.push_back (sq.out[0].l); }
        check (rmsOf (ys, 0, ys.size()) > 0.95, "Tide: Shape 0.6 is a square wave (RMS near 1)");
        One half ("tide"); half.p (0, 0.6667f); half.p (2, 0.5f);
        std::vector<double> yh; for (int i = 0; i < (int) (SR * 4); ++i) { half.step(); yh.push_back (half.out[0].l); }
        check (std::abs (peakOf (yh, 0, yh.size()) - 0.5) < 0.02, "Tide: Depth 0.5 halves the swing");
        auto periods = [] (float wander)
        {
            One w ("tide"); w.p (0, 0.7f); w.p (2, 1.0f); w.p (3, wander);
            std::vector<double> lens; int last = -1, i = 0; double prev = -1;
            for (; i < (int) (SR * 90); ++i) { w.step(); if (prev < 0 && w.out[0].l >= 0) { if (last >= 0) lens.push_back (i - last); last = i; } prev = w.out[0].l; }
            double mean = 0, var = 0; for (double l : lens) mean += l; mean /= (double) lens.size(); for (double l : lens) var += (l - mean) * (l - mean);
            return std::sqrt (var / (double) lens.size()) / mean;
        };
        const double steady = periods (0.0f), wob = periods (1.0f);
        check (steady < 0.001 && wob > 0.05, "Tide: Wander makes the cycle length drift (steady is steady)");
        One wn ("tide"); wn.p (0, 0.6667f); wn.p (2, 1.0f); wn.p (4, 0.9f);
        std::vector<double> yw; for (int i = 0; i < (int) (SR * 30); ++i) { wn.step(); yw.push_back (wn.out[0].l); }
        check (peakOf (yw, 0, (size_t) SR) > 0.9 && peakOf (yw, (size_t) (SR * 20), yw.size()) < 0.05, "Tide: Wane lets the swing die away");
        One mo ("tide"); mo.p (0, 0.55f); mo.p (1, 0.0f); mo.p (2, 1.0f); mo.p (5, 1.0f); mo.c.playing = true; mo.c.bpm = 120.0;   // 1 bar a cycle
        std::vector<double> ym; for (int i = 0; i < (int) (SR * 10); ++i) { mo.c.ppq = i / SR * 2.0; mo.step(); ym.push_back (mo.out[0].l); }
        const int nm = upCrossings (ym);
        check (nm >= 4 && nm <= 6, "Tide: Moon locks the cycle to the host bar (5 bars in 10 s at 120 bpm)");
        One a ("tide"), b ("tide"); a.p (1, 0.9f); b.p (1, 0.9f); bool same = true;
        for (int i = 0; i < 48000; ++i) { a.step(); b.step(); if (a.out[0].l != b.out[0].l) same = false; }
        check (same, "Tide: the random shapes repeat exactly");
    }

    // ---------------------------------------------------------------- Hound
    {
        auto levelOf = [] (double amp)
        {
            One h ("hound"); double l = 0;
            for (int i = 0; i < (int) (SR * 1.5); ++i) { h.in[0] = { amp * std::sin (sk::twoPi * 220.0 * i / SR), amp * std::sin (sk::twoPi * 220.0 * i / SR) }; h.step(); if (i > SR) l = std::max (l, h.out[0].l); }
            return l;
        };
        const double l1 = levelOf (0.4), l2 = levelOf (0.1);
        check (l1 > 3.0 * l2 && l1 < 5.0 * l2 && l1 <= 1.0, "Hound: Level follows the loudness (4x the amplitude gives about 4x)");
        One h ("hound"); int bites = 0; bool was = false;
        for (int i = 0; i < (int) (SR * 4.0); ++i)
        {
            const double t = i / SR, ph = std::fmod (t, 0.5);
            const double amp = (t < 2.0 && ph < 0.05) ? 0.6 : (t >= 2.0 ? 0.0 : 0.0);
            double v = amp * std::sin (sk::twoPi * 330.0 * t); h.in[0] = { v, v }; h.step();
            const bool b = h.out[1].l > 0.5; if (b && ! was) ++bites; was = b;
        }
        check (bites == 4, "Hound: Bite fires once for each of four hits");
        One st ("hound"); int bites2 = 0; was = false;
        for (int i = 0; i < (int) (SR * 4.0); ++i) { const double v = 0.3 * std::sin (sk::twoPi * 330.0 * i / SR) * std::min (1.0, i / (0.5 * SR)); st.in[0] = { v, v }; st.step(); const bool b = st.out[1].l > 0.5; if (b && ! was && i > (int) SR) ++bites2; was = b; }
        check (bites2 == 0, "Hound: a steady tone does not bite");
        auto howlAt = [] (double f)
        {
            One s ("hound"); double h = 0;
            for (int i = 0; i < (int) (SR * 3.0); ++i) { const double v = 0.4 * std::sin (sk::twoPi * f * i / SR); s.in[0] = { v, v }; s.step(); h = s.out[2].l; }
            return h;
        };
        const double h220 = howlAt (220.0), h440 = howlAt (440.0);
        std::printf ("     Howl at 220 Hz %.3f, at 440 Hz %.3f (an octave should be 0.5)\n", h220, h440);
        check (std::abs ((h440 - h220) - 0.5) < 0.15, "Hound: Howl follows pitch (an octave moves it by a quarter of the range)");
    }

    // ---------------------------------------------------------------- Bones
    {
        One b ("bones", 1u); b.p (1, 0.0f); b.p (2, 0.0f); std::set<double> seen; int tickAt = 0; int changesOffTick = 0; double prev = b.out[0].l;
        for (int i = 0; i < 12000; ++i)
        {
            b.in[0] = { (i % 1000 == 0) ? 1.0 : 0.0, 0.0 }; b.step();
            if (b.out[0].l != prev && i % 1000 != 0 && i % 1000 != 1) ++changesOffTick;
            prev = b.out[0].l; if (i % 1000 == 5) seen.insert (b.out[0].l); ++tickAt;
        }
        check (seen.size() >= 10 && changesOffTick == 0, "Bones: with a clock it throws only on ticks, and the throws differ");
        One f ("bones"); f.p (0, 0.5f); f.p (1, 0.0f); int jumps = 0; double pv = f.out[0].l;
        for (int i = 0; i < (int) (SR * 10); ++i) { f.step(); if (std::abs (f.out[0].l - pv) > 1e-9) { ++jumps; } pv = f.out[0].l; }
        check (jumps >= 34 && jumps <= 42, "Bones: free-running, Rate 0.5 throws about 3.9 times a second");
        auto meanStep = [] (float luck)
        {
            One d ("bones", 1u); d.p (1, 0.0f); d.p (2, luck); double s = 0, pv2 = d.out[0].l; int n = 0;
            for (int i = 0; i < 100000; ++i) { d.in[0] = { (i % 500 == 0) ? 1.0 : 0.0, 0.0 }; d.step(); if (i % 500 == 10) { s += std::abs (d.out[0].l - pv2); pv2 = d.out[0].l; ++n; } }
            return s / n;
        };
        const double unlucky = meanStep (0.0f), lucky = meanStep (1.0f);
        std::printf ("     mean step: Luck 0 %.3f, Luck 1 %.3f\n", unlucky, lucky);
        check (lucky < 0.3 && unlucky > 0.5, "Bones: Luck keeps the dice near their last throw");
        One l ("bones"); std::vector<double> x, y, z; bool bounded = true, fin = true;
        for (int i = 0; i < (int) (SR * 20); ++i) { l.step(); x.push_back (l.out[1].l); y.push_back (l.out[2].l); z.push_back (l.out[3].l); for (int k = 0; k < 4; ++k) { if (! std::isfinite (l.out[k].l)) fin = false; if (std::abs (l.out[k].l) > 1.0) bounded = false; } }
        double mx = 0, sx = 0; for (double v : x) mx += v; mx /= (double) x.size(); for (double v : x) sx += (v - mx) * (v - mx); sx = std::sqrt (sx / (double) x.size());
        check (fin && bounded && sx > 0.2, "Bones: the Lorenz outputs move, stay finite and inside -1..1");
        One s1 ("bones"), s2 ("bones"), s3 ("bones"); s3.p (4, 0.5f); bool same = true, diff = false;
        for (int i = 0; i < 48000; ++i) { s1.step(); s2.step(); s3.step(); if (s1.out[0].l != s2.out[0].l || s1.out[1].l != s2.out[1].l) same = false; if (s1.out[1].l != s3.out[1].l) diff = true; }
        check (same && diff, "Bones: a seed repeats exactly, another seed is another run");
    }

    // ---------------------------------------------------------------- Relics
    {
        One r ("relics"); r.p (0, 1.0f); r.p (1, 0.0f); r.p (6, 1.0f);
        for (int i = 0; i < 4800; ++i) r.step();
        check (r.out[0].l > 0.99 && r.out[1].l < -0.99 && std::abs (r.out[2].l) < 0.01, "Relics: macros give -1 to 1 around the middle");
        check (r.out[6].l == 1.0 && r.out[7].l == 0.0, "Relics: Light and Snuff give gates while held");
        One z ("relics"); z.p (0, 0.0f); for (int i = 0; i < 100; ++i) z.step(); const double a0 = z.out[0].l; z.p (0, 1.0f); z.step();
        check (std::abs (z.out[0].l - a0) < 0.05, "Relics: a turned macro glides (no zipper step)");
    }

    // ---------------------------------------------------------------- Candle
    {
        auto ticks = [] (One& c, double from, double to, bool playing = false)
        {
            int n = 0; for (int i = (int) (SR * from); i < (int) (SR * to); ++i) { c.c.playing = playing; c.step(); if (c.out[0].l > 0.5) ++n; } return n;
        };
        One c ("candle"); c.p (0, 0.5f);                                         // 120 bpm, 4 to a beat: 8 ticks a second
        const int n = ticks (c, 0, 10);
        check (n >= 79 && n <= 81, "Candle: 120 bpm at four to a beat gives 8 ticks a second");
        One burn ("candle"); burn.p (0, 0.5f); burn.p (1, 1.0f);
        const int early = ticks (burn, 0, 10), mid = ticks (burn, 10, 100), late = ticks (burn, 100, 110);
        (void) mid;
        std::printf ("     Burn 1: first 10 s %d ticks, 100 to 110 s %d ticks, Flame %.2f\n", early, late, burn.out[1].l);
        check (late < 0.55 * early && burn.out[1].l < 0.45, "Candle: Burn slows the pulse as the flame guttering");
        One lit ("candle"); lit.p (0, 0.5f); lit.p (1, 1.0f); ticks (lit, 0, 80);
        lit.in[0] = { 1.0, 0.0 }; lit.step(); lit.in[0] = { 0.0, 0.0 };
        for (int i = 0; i < 100; ++i) lit.step();
        check (lit.out[1].l > 0.95, "Candle: a Light fuse relights it");
        One wind ("candle"); wind.p (0, 0.5f); wind.p (2, 1.0f);
        std::vector<int> at; for (int i = 0; i < (int) (SR * 4); ++i) { wind.step(); if (wind.out[0].l > 0.5) at.push_back (i); }
        double r1 = (double) (at[2] - at[1]), r2 = (double) (at[3] - at[2]);
        check (std::max (r1, r2) / std::min (r1, r2) > 1.8, "Candle: Wind makes every other step late");
        One fol ("candle"); fol.p (0, 0.1f); fol.p (4, 1.0f); fol.c.bpm = 60.0;
        const int nf = ticks (fol, 0, 10, true);
        check (nf >= 39 && nf <= 41, "Candle: Follow takes the host's tempo (60 bpm gives 4 ticks a second)");
    }

    // ---------------------------------------------------------------- Morse
    {
        auto send = [] (One& m, int units, std::string* pitchOut = nullptr)
        {
            std::string g; int words = 0; std::vector<double> pitches;
            for (int u = 0; u < units; ++u)
            {
                m.in[0] = { 1.0, 0.0 }; m.step(); m.in[0] = { 0.0, 0.0 };
                const bool w = m.out[2].l > 0.5; const double pv = m.out[1].l; for (int k = 0; k < 20; ++k) m.step(); g += m.out[0].l > 0.5 ? '1' : '0'; if (w) ++words; pitches.push_back (pv);
            }
            if (pitchOut) { for (double p : pitches) *pitchOut += std::to_string (p).substr (0, 5) + " "; }
            return std::make_pair (g, words);
        };
        One m ("morse", 1u);
        const std::string sos = "10101" "000" "11101110111" "000" "10101" "0000000";           // S, O, S and the gap that ends a word
        auto r = send (m, (int) sos.size());
        check (r.first == sos, "Morse: SOS is sent as the right dots, dashes and gaps");
        check (r.second == 1, "Morse: Word rings once at the end of the text");
        auto r2 = send (m, (int) sos.size());
        check (r2.first == sos, "Morse: and it loops");
        One e ("morse", 1u); e.m->setText ("E");
        auto re = send (e, 8);
        check (re.first == "10000000", "Morse: E is a single dot and the word gap, and loops");
        One t ("morse", 1u); t.m->setText ("a z"); static_cast<void> (send (t, 1));
        std::set<double> pit; for (int k = 0; k < 60; ++k) { auto q = send (t, 1); (void) q; pit.insert (t.out[1].l); }
        check (pit.size() >= 2, "Morse: different letters give different pitches");
        bool inRange = true; for (double p : pit) if (p < -1.0 || p > 1.0) inRange = false;
        check (inRange, "Morse: Pitch stays in -1..1");
        One quiet ("morse", 0u); quiet.step();
        check (quiet.out[0].l == 0.0, "Morse: with no clock it stays quiet");
        One nope ("morse", 1u); nope.m->setText ("");
        auto rn = send (nope, 20);
        check (rn.first == std::string (20, '0'), "Morse: empty text sends nothing");
    }

    // ---------------------------------------------------------------- Beads
    {
        auto pattern = [] (float beads, float prayers, float rotate, float doubt, int steps, int* misses = nullptr)
        {
            One b ("beads", 1u); b.p (0, beads); b.p (1, prayers); b.p (2, rotate); b.p (3, doubt);
            std::string s; int ms = 0;
            for (int k = 0; k < steps; ++k)
            {
                b.in[0] = { 1.0, 0.0 }; b.step(); const bool bead = b.out[1].l > 0.5; if (b.out[2].l > 0.5) ++ms;
                b.in[0] = { 0.0, 0.0 }; for (int i = 0; i < 99; ++i) b.step();
                s += bead ? 'x' : '.';
            }
            if (misses) *misses = ms;
            return s;
        };
        const std::string p38 = pattern (0.4286f, 0.375f, 0.0f, 0.0f, 16);
        int hits = 0; for (int i = 0; i < 8; ++i) if (p38[(size_t) i] == 'x') ++hits;
        check (hits == 3 && p38.substr (0, 8) == p38.substr (8, 8), "Beads: 3 prayers on 8 beads, repeating");
        std::printf ("     3 of 8: %s\n", p38.substr (0, 8).c_str());
        check (p38.substr (0, 8) == "x..x..x.", "Beads: they are spread as evenly as they go (x..x..x.)");
        const std::string rot = pattern (0.4286f, 0.375f, 1.0f / 7.0f, 0.0f, 8);
        std::string shifted = p38.substr (1, 7) + p38.substr (0, 1);
        check (rot == shifted, "Beads: Rotate moves the pattern along the beads");
        int miss = 0; const std::string all = pattern (0.4286f, 0.375f, 0.0f, 1.0f, 16, &miss);
        check (all.find ('x') == std::string::npos && miss == 6, "Beads: full Doubt skips every prayer and rings Miss");
        const std::string d1 = pattern (0.4286f, 0.75f, 0.0f, 0.5f, 64), d2 = pattern (0.4286f, 0.75f, 0.0f, 0.5f, 64);
        check (d1 == d2 && d1.find ('x') != std::string::npos, "Beads: Doubt repeats with its seed, and some prayers still come");
        One g ("beads", 1u); g.p (1, 1.0f); int high = 0;
        for (int k = 0; k < 4; ++k) { g.in[0] = { 1.0, 0.0 }; g.step(); g.in[0] = { 0.0, 0.0 }; for (int i = 0; i < 199; ++i) { g.step(); if (g.out[0].l > 0.5) ++high; } }
        check (high > 150 && high < 650, "Beads: the Gate is about half a step long");
    }

    // ---------------------------------------------------------------- Vigil
    {
        One v ("vigil", 3u); v.p (2, 0.0f); v.p (1, 0.2f);
        sk::Rng rng; rng.seed (3);
        double loudOut = 0, quietOut = 0; std::vector<double> o;
        for (int i = 0; i < (int) (SR * 4); ++i)
        {
            const double t = i / SR; const double s = 0.3 * std::sin (sk::twoPi * 200.0 * t);
            v.in[0] = { s, s }; const double k = (t > 1.0 && t < 2.0) ? 0.6 * rng.bip() : 0.0; v.in[1] = { k, k }; v.step(); o.push_back (v.out[0].l);
        }
        loudOut = rmsOf (o, (size_t) (SR * 1.3), (size_t) (SR * 1.9)); quietOut = rmsOf (o, (size_t) (SR * 3.5), (size_t) (SR * 4.0));
        check (loudOut < 0.1 * quietOut, "Vigil: a loud key ducks the input");
        check (quietOut > 0.18, "Vigil: and it reopens after the key goes quiet");
        One gh ("vigil", 3u); gh.p (2, 1.0f); gh.p (1, 0.2f); std::vector<double> o2;
        for (int i = 0; i < (int) (SR * 2); ++i) { const double s = 0.3 * std::sin (sk::twoPi * 200.0 * i / SR); const double k = (i / SR > 0.5) ? 0.6 * rng.bip() : 0.0; gh.in[0] = { s, s }; gh.in[1] = { k, k }; gh.step(); o2.push_back (gh.out[0].l); }
        const double bleed = rmsOf (o2, (size_t) (SR * 1.0), (size_t) (SR * 1.9)) / 0.212;
        check (bleed > 0.3 && bleed < 0.7, "Vigil: Ghost leaves about half through while it is closed");
        One self ("vigil", 1u); std::vector<double> o3;
        for (int i = 0; i < (int) (SR * 2); ++i) { const double a = (i / SR < 1.0) ? 0.5 : 0.0; const double s = a * std::sin (sk::twoPi * 200.0 * i / SR); self.in[0] = { s, s }; self.step(); o3.push_back (self.out[1].l); }
        check (o3[(size_t) (SR * 0.5)] == 0.0 && o3[(size_t) (SR * 1.9)] == 1.0, "Vigil: with no key it watches its own input; its Gate says whether it is open");
    }

    // ---------------------------------------------------------------- Offering
    {
        One o ("offering"); o.in[0] = { 0.4, 0.4 }; o.in[1] = { 0.2, 0.2 }; o.step();
        check (std::abs (o.out[0].l - 0.6) < 1e-6 && o.out[1].l == 0.0, "Offering: the inputs add at their levels, nothing is tithed at 0");
        o.p (4, 0.5f); o.step();
        check (std::abs (o.out[0].l - 0.3) < 1e-6 && std::abs (o.out[1].l - 0.3) < 1e-6, "Offering: Tithe 0.5 splits the mix between the two outputs");
        o.p (4, 1.0f); o.step();
        check (std::abs (o.out[0].l) < 1e-6 && std::abs (o.out[1].l - 0.6) < 1e-6, "Offering: Tithe 1 sends it all");
    }

    // ---------------------------------------------------------------- Static
    {
        auto tilt = [] (float colour, float crackle, double* pk = nullptr)
        {
            One s ("static"); s.p (0, colour); s.p (1, crackle); double d = 0, e = 1e-12, prev = 0, p = 0;
            for (int i = 0; i < (int) (SR * 2); ++i) { s.step(); const double v = s.out[0].l; d += (v - prev) * (v - prev); e += v * v; prev = v; p = std::max (p, std::abs (v)); }
            if (pk) *pk = p;
            return d / e;
        };
        const double w = tilt (0.0f, 0.0f), pn = tilt (0.5f, 0.0f), br = tilt (1.0f, 0.0f);
        std::printf ("     brightness: white %.2f, pink %.2f, brown %.2f\n", w, pn, br);
        check (w > pn && pn > br, "Static: Colour goes from bright (white) through pink to dark (brown)");
        double p0, p1; tilt (0.5f, 0.0f, &p0); tilt (0.5f, 1.0f, &p1);
        check (p1 > 1.5 * p0, "Static: Crackle adds pops above the noise");
        One a ("static"), b ("static"); bool same = true; double rm = 0;
        for (int i = 0; i < 48000; ++i) { a.step(); b.step(); if (a.out[0].l != b.out[0].l) same = false; rm += a.out[0].l * a.out[0].l; }
        rm = std::sqrt (rm / 48000.0);
        check (same && rm > 0.02 && rm < 0.5, "Static: repeats exactly, at a sensible default level");
    }

    // ---------------------------------------------------------------- the rack, in a patch
    {
        auto build = [] (Graph& g)
        {
            const int stat = g.add (makeModule ("static")), tide = g.add (makeModule ("tide")), candle = g.add (makeModule ("candle")), morse = g.add (makeModule ("morse")),
                      flt = g.add (makeModule ("filter")), drv = g.add (makeModule ("drive")), vig = g.add (makeModule ("vigil")), hound = g.add (makeModule ("hound")),
                      bones = g.add (makeModule ("bones")), beads = g.add (makeModule ("beads")), off = g.add (makeModule ("offering")), out = g.add (makeModule ("out"));
            check (g.connect (stat, 0, flt, 0).ok, "patch: Static into Filter");
            check (g.connect (tide, 0, flt, 1).ok, "patch: Tide into Cutoff CV");
            check (g.connect (flt, 0, drv, 0).ok && g.connect (morse, 1, drv, 1).ok, "patch: Filter into Drive, Morse's Pitch into Drive's Amount");
            check (g.connect (candle, 0, morse, 0).ok && g.connect (candle, 0, beads, 0).ok && g.connect (candle, 0, bones, 0).ok, "patch: one Candle clocks Morse, Beads and Bones");
            check (g.connect (morse, 0, vig, 1).ok == false, "patch: a gate cannot feed the Vigil's audio key");
            check (g.connect (drv, 0, vig, 0).ok && g.connect (drv, 0, hound, 0).ok, "patch: Drive into Vigil and Hound");
            check (g.connect (beads, 0, off, 1).ok == false, "patch: a gate cannot feed Offering");
            check (g.connect (vig, 0, off, 0).ok && g.connect (off, 0, out, 0).ok, "patch: Vigil into Offering into Out");
            check (g.connect (bones, 1, flt, 1).ok, "patch: Bones' X into the Cutoff CV (replaces Tide's)");
            return std::vector<int> { stat, tide, candle, morse, flt, drv, vig, hound, bones, beads, off, out };
        };
        Graph g1, g2; g1.prepare (SR); g2.prepare (SR); const auto ids = build (g1); build (g2);
        check (g1.isLive (ids[3]) && g1.isLive (ids[8]) && ! g1.isLive (ids[7]) && ! g1.isLive (ids[9]) && ! g1.isLive (ids[1]), "patch: only modules that lead to an Out are live (Hound, Beads and the replaced Tide are not)");
        Context c; c.sr = SR; double l1, r1, l2, r2, acc = 0, mx = 0; bool same = true, fin = true; std::vector<double> y;
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < (int) (SR * 10); ++i)
        {
            c.playing = true; c.ppq = i / SR * 2.0;
            g1.process (c, l1, r1); g2.process (c, l2, r2);
            if (l1 != l2 || r1 != r2) same = false;
            if (! std::isfinite (l1)) fin = false;
            y.push_back (l1); acc += l1 * l1; mx = std::max (mx, std::abs (l1));
        }
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 2.0;
        std::printf ("     patch: RMS %.3f, peak %.3f, 10 s in %.3f s each (%.0fx real time)\n", std::sqrt (acc / (SR * 10)), mx, sec, 10.0 / sec);
        check (fin && mx < 2.0 && std::sqrt (acc / (SR * 10)) > 0.01, "patch: the whole patch renders finite and audible");
        check (same, "patch: two copies of the patch sound exactly alike");
        check (10.0 / sec > 10.0, "patch: faster than real time");
        // the Candle ticks, so Morse's gate must have moved: Drive's amount is modulated by the Pitch output
        double lo = 1e9, hi = -1e9; for (size_t i = (size_t) SR; i < y.size(); i += 4800) { double s = 0; for (size_t k = 0; k < 4800 && i + k < y.size(); ++k) s += y[i + k] * y[i + k]; s = std::sqrt (s / 4800); lo = std::min (lo, s); hi = std::max (hi, s); }
        check (hi > 1.3 * lo, "patch: the sound changes over time (the modulation is doing something)");
    }

    std::printf ("%d failed\n", fails);
    return fails ? 1 : 0;
}
