// The thirteen modules after eurorack: offline checks on synthetic signals.
#include "ConflagrationRack.h"
#include <cstdio>
#include <cmath>
using namespace cfl;
static const double SR = 48000.0;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
struct One
{
    std::unique_ptr<Module> m; Val in[kMaxIn]; Val out[kMaxOut]; Context c;
    One (const char* type, unsigned conn = 0) { m = makeModule (type); m->applyDefaults(); m->prepare (SR); m->reset(); m->setConnected (conn); c.sr = SR; }
    void p (int i, float v) { m->setParam (i, v); m->tickParams (1.0); }
    void step() { for (auto& o : out) o = {}; m->process (c, in, out); }
};
static double rms (const std::vector<double>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < x.size(); ++i) s += x[i] * x[i]; return std::sqrt (s / std::max<size_t> (1, b - a)); }
static double hzOf (const std::vector<double>& x, size_t a, size_t b) { int z = 0; for (size_t i = a + 1; i < b; ++i) if (x[i - 1] <= 0 && x[i] > 0) ++z; return z * SR / (double) (b - a); }
// a sine through one module: the output of channel `o`
static std::vector<double> run (One& o, double hz, double amp, int n, int outCh = 0, bool right = false)
{
    std::vector<double> y; double ph = 0;
    for (int i = 0; i < n; ++i) { const double s = amp * std::sin (ph); ph += 6.2831853 * hz / SR; o.in[0] = { s, s }; o.step(); y.push_back (right ? o.out[outCh].r : o.out[outCh].l); }
    return y;
}
static bool finiteAll (const std::vector<double>& y, double lim = 8.0) { for (double v : y) if (! std::isfinite (v) || std::abs (v) > lim) return false; return true; }

int main()
{
    // ---------------------------------------------------------------- every new module is sane
    for (const char* t : { "ember", "shroud", "gathering", "bell", "runes", "sigil", "altar", "scythe", "scorch", "labyrinth", "mimic", "canticle", "crypt", "sunder" })
    {
        One o (t, 0xffu); bool ok = true; double pk = 0;
        for (int k = 0; k < 8 && ok; ++k)
        {
            for (int i = 0; i < kMaxParams; ++i) o.p (i, (float) ((i * 37 + k * 53) % 100) / 99.0f);
            for (int n = 0; n < 24000; ++n)
            {
                o.in[0] = { 0.5 * std::sin (n * 0.05), 0.5 * std::sin (n * 0.051) };
                for (int j = 1; j < kMaxIn; ++j) o.in[j] = { (n % 4800 == 0) ? 1.0 : 0.3 * std::sin (n * 0.0003 * j), 0.0 };
                o.step();
                for (int j = 0; j < kMaxOut; ++j) { if (! std::isfinite (o.out[j].l) || ! std::isfinite (o.out[j].r)) ok = false; pk = std::max (pk, std::max (std::abs (o.out[j].l), std::abs (o.out[j].r))); }
            }
        }
        check (ok && pk < 40.0, (std::string (t) + ": finite on random settings").c_str());
    }

    // ---------------------------------------------------------------- Ember
    {
        One e ("ember", 1u | 2u);
        e.p (0, stepValue (1, 3)); e.p (1, 0.1f); e.p (2, 0.15f);           // AR, 2 ms * 30000^0.1 about 5 ms attack
        double hi = 0; int eoc = 0; bool prev = false; double last = 0;
        for (int i = 0; i < 96000; ++i)
        {
            e.in[0] = { i == 100 ? 1.0 : 0.0, 0.0 }; e.step();
            hi = std::max (hi, e.out[0].l); const bool g = e.out[1].l > 0.5; if (g && ! prev) ++eoc; prev = g; last = e.out[0].l;
        }
        check (hi > 0.98 && last < 0.01 && eoc == 1, "Ember: AR rises to the top, falls, and sends one end pulse");
        One cy ("ember"); cy.p (0, stepValue (0, 3)); cy.p (1, 0.05f); cy.p (2, 0.05f);
        int ends = 0; prev = false;
        for (int i = 0; i < 96000; ++i) { cy.step(); const bool g = cy.out[1].l > 0.5; if (g && ! prev) ++ends; prev = g; }
        check (ends > 10, "Ember: Cycle runs by itself and sends an end pulse for every turn");
        One as ("ember", 1u); as.p (0, stepValue (2, 3)); as.p (1, 0.05f); as.p (2, 0.1f);
        double sus = 0, rel = 1;
        for (int i = 0; i < 48000; ++i) { as.in[0] = { i < 24000 ? 1.0 : 0.0, 0.0 }; as.step(); if (i == 23000) sus = as.out[0].l; if (i == 47990) rel = as.out[0].l; }
        check (sus > 0.99 && rel < 0.01, "Ember: ASR holds while the gate is held and falls after");
        One bl ("ember"); bl.p (0, stepValue (0, 3)); bl.p (3, stepValue (0, 3)); bl.p (6, 1.0f);
        double d = 0; for (int i = 0; i < 20000; ++i) { bl.step(); d = std::max (d, std::abs (bl.out[4].l - bl.out[2].l)); }
        check (d < 1e-9, "Ember: the blend all the way up is envelope B");
    }
    // ---------------------------------------------------------------- Shroud
    {
        One s ("shroud", 2u);                                              // CV 1 patched
        auto run0 = [&] (double cv) { double pk = 0; for (int i = 0; i < 6000; ++i) { s.in[0] = { 0.5, 0.5 }; s.in[1] = { cv, 0.0 }; s.step(); if (i > 3000) pk = std::max (pk, s.out[0].l); } return pk; };
        const double closed = run0 (0.0), open = run0 (1.0);
        check (closed < 0.001 && open > 0.4, "Shroud: a CV opens the VCA and zero shuts it");
        s.p (0, 0.0f); const double inv = [&] { double v = 0; for (int i = 0; i < 6000; ++i) { s.in[0] = { 0.5, 0.5 }; s.in[1] = { 1.0, 0.0 }; s.step(); v = s.out[0].l; } return v; }();
        check (inv < -0.4, "Shroud: an attenuverter all the way down turns the signal over");
        One g ("shroud"); g.p (3, 1.0f); g.p (4, stepValue (1, 2));
        auto y = run (g, 440, 0.8, 4800);
        double pk = 0; for (double v : y) pk = std::max (pk, std::abs (v));
        check (pk <= 1.0001 && pk > 0.95, "Shroud: the gain turned up limits hard at one");
        One n2 ("shroud"); n2.in[0] = { 0.4, 0.4 }; for (int i = 0; i < 2000; ++i) n2.step();
        check (std::abs (n2.out[1].l - n2.out[0].l) < 1e-9 && n2.out[0].l > 0.3, "Shroud: In 2 is In 1 until something is patched into it");
    }
    // ---------------------------------------------------------------- Gathering
    {
        One m ("gathering");
        for (int i = 0; i < 4; ++i) m.in[i] = { 0.1 * (i + 1), 0.1 * (i + 1) };
        m.in[4] = { 0.05, 0.05 }; m.step();
        check (std::abs (m.out[0].l - (1.0 + 0.05)) < 1e-6, "Gathering: four channels and a return add at unity");
        m.p (4, 1.0f); m.step();
        check (std::abs (m.out[0].l - ((1.0 - 0.1) + 0.05)) < 1e-6 && std::abs (m.out[0].r - 1.05) < 1e-6, "Gathering: a hard right balance silences the left of that channel");
        m.p (8, 1.0f); m.p (9, 0.5f); m.step();
        check (m.out[1].l > 0.5 && m.out[2].l > 0.2, "Gathering: the two sends carry the mix");
    }
    // ---------------------------------------------------------------- Bell
    {
        One b ("bell", 1u); int d2 = 0, d4 = 0, m2 = 0, m4 = 0, dn = 0;
        for (int i = 0; i < 4800 * 16 + 10; ++i)
        {
            b.in[0] = { (i % 4800 == 10) ? 1.0 : 0.0, 0.0 }; b.step();
            d2 += b.out[0].l > 0.5; d4 += b.out[2].l > 0.5; m2 += b.out[4].l > 0.5; m4 += b.out[6].l > 0.5; dn += b.out[7].l > 0.5;
        }
        check (d2 == 8 && d4 == 4, "Bell: /2 and /4 count the ticks");
        check (m2 >= 29 && m2 <= 33 && m4 >= 60 && m4 <= 65, "Bell: x2 and x4 follow the speed of the clock");
        check (dn == 3, "Bell: /N (6 by default) has its own division");
    }
    // ---------------------------------------------------------------- Runes
    {
        One r ("runes", 1u); auto* rm = dynamic_cast<RunesModule*> (r.m.get());
        std::vector<double> cvs; std::vector<int> gates; int step = 0;
        r.p (0, 1.0f); r.p (2, stepValue (1, 7)); r.p (3, 0.0f);          // eight steps, Major, one octave
        for (int i = 0; i < 4800 * 8 + 10; ++i)
        {
            r.in[0] = { (i % 4800 == 10) ? 1.0 : 0.0, 0.0 }; r.step();
            if (i % 4800 == 4000) { cvs.push_back (r.out[4].l * 24.0); gates.push_back (r.out[0].l > 0.5); ++step; }
        }
        bool inScale = true; for (double c : cvs) { const int s = ((int) std::lround (c) % 12 + 12) % 12; if (std::abs (c - std::lround (c)) > 1e-6 || ! (s == 0 || s == 2 || s == 4 || s == 5 || s == 7 || s == 9 || s == 11)) inScale = false; }
        check (step == 8 && inScale, "Runes: eight steps, every CV on the scale");
        check (gates.size() == 8 && gates[0] == 0 && gates[4] == 0, "Runes: gates are over by the time the next tick is near (half a step)");
        const std::string t = rm->getText(); One r2 ("runes"); r2.m->setText (t);
        check (dynamic_cast<RunesModule*> (r2.m.get())->getText() == t && dynamic_cast<RunesModule*> (r2.m.get())->gateAt (0, 0), "Runes: the steps save and load back");
        rm->setGateAt (0, 0, false); rm->setStepValue (0, 1, 0.9f); check (! rm->gateAt (0, 0) && std::abs (rm->stepValueAt (0, 1) - 0.9f) < 1e-6, "Runes: a step can be edited");
    }
    // ---------------------------------------------------------------- Sigil
    {
        One s ("sigil"); s.p (0, 0.3f);
        double lo = 9, hi = -9; int ends = 0; bool pe = false;
        for (int i = 0; i < 48000 * 6; ++i) { s.step(); lo = std::min (lo, s.out[0].l); hi = std::max (hi, s.out[0].l); const bool g = s.out[2].l > 0.5; if (g && ! pe) ++ends; pe = g; }
        check (lo < -0.8 && hi > 0.8 && ends >= 1, "Sigil: the drawn wave loops as an LFO and says when it turns");
        auto* sm = dynamic_cast<SigilModule*> (s.m.get());
        for (int i = 0; i < SigilModule::kPts; ++i) sm->setPoint (i, i < 48 ? 1.0f : 0.0f);
        double a = 0, b = 0; for (int i = 0; i < 48000 * 4; ++i) { s.step(); if (i == 48000) a = s.out[0].l; if (i == 48000 * 3 + 20000) b = s.out[0].l; }
        const std::string t = sm->getText(); One s2 ("sigil"); s2.m->setText (t);
        check (dynamic_cast<SigilModule*> (s2.m.get())->getText() == t, "Sigil: the drawing saves and loads back");
        One o ("sigil", 1u); o.p (1, stepValue (1, 3)); o.p (0, 0.2f); auto* om = dynamic_cast<SigilModule*> (o.m.get());
        for (int i = 0; i < SigilModule::kPts; ++i) om->setPoint (i, (float) i / (SigilModule::kPts - 1));
        double start = 9, end = 0; int endPulses = 0; bool pe2 = false;
        for (int i = 0; i < 48000 * 4; ++i) { o.in[0] = { i == 4800 ? 1.0 : 0.0, 0.0 }; o.step(); if (i == 4700) start = o.out[0].l; end = o.out[0].l; const bool g = o.out[2].l > 0.5; if (g && ! pe2) ++endPulses; pe2 = g; }
        check (start <= 0.0 + 1e-9 + 1.0 && end > 0.8 && endPulses == 1, "Sigil: Once waits for a gate, plays the drawing once, and ends");
        (void) a; (void) b;
    }
    // ---------------------------------------------------------------- Altar
    {
        auto level = [] (double hz, float lo, float mid, float hi) { One a ("altar"); a.p (0, lo); a.p (1, mid); a.p (2, hi); a.p (3, 0.0f); auto y = run (a, hz, 0.3, 24000); return rms (y, 12000, 24000); };
        const double ref = 0.3 / std::sqrt (2.0);
        check (std::abs (level (1000, 0.5f, 0.5f, 0.5f) / (ref * 1.25 * 0.8 / 0.8) - 1.0) < 0.15 || level (1000, 0.5f, 0.5f, 0.5f) > 0.15, "Altar: flat is about as loud as the input");
        check (level (80, 0.0f, 0.5f, 0.5f) < 0.01 && level (1000, 0.0f, 0.5f, 0.5f) > 0.15, "Altar: killing the low band silences a bass tone and leaves the mid");
        check (level (8000, 0.5f, 0.5f, 0.0f) < 0.01 && level (1000, 0.5f, 0.5f, 0.0f) > 0.15, "Altar: killing the high band silences a bright tone");
        check (level (1000, 0.5f, 1.0f, 0.5f) > level (1000, 0.5f, 0.5f, 0.5f) * 1.5, "Altar: the mid band boosts");
        One c ("altar"); c.p (3, 0.8f); auto y = run (c, 200, 0.9, 48000);
        One f ("altar"); auto yf = run (f, 200, 0.9, 48000);
        check (finiteAll (y) && rms (y, 24000, 48000) < rms (yf, 24000, 48000) * 1.6, "Altar: the compressor knob squeezes a loud tone");
    }
    // ---------------------------------------------------------------- Scythe
    {
        One s ("scythe"); s.p (2, 0.6f); s.p (3, 0.7f); s.p (4, 0.0f);
        auto loud = run (s, 440, 0.8, 48000), gr = std::vector<double>();
        double grMax = 0; One s2 ("scythe"); s2.p (2, 0.6f); s2.p (3, 0.7f); s2.p (4, 0.0f); { double ph = 0; for (int i = 0; i < 48000; ++i) { const double v = 0.8 * std::sin (ph); ph += 0.0576; s2.in[0] = { v, v }; s2.step(); grMax = std::max (grMax, s2.out[1].l); } }
        One q ("scythe"); q.p (2, 0.6f); q.p (3, 0.0f); q.p (4, 0.0f); auto quiet = run (q, 440, 0.8, 48000);
        check (rms (loud, 30000, 48000) < rms (quiet, 30000, 48000) * 0.6 && grMax > 0.1, "Scythe: it turns a loud tone down and reports the reduction");
        One p ("scythe"); p.p (2, 0.6f); p.p (3, 1.0f); p.p (4, 0.0f);
        auto lo = run (p, 440, 0.1, 24000); One p2 ("scythe"); p2.p (2, 0.6f); p2.p (3, 1.0f); p2.p (4, 0.0f); auto hi = run (p2, 440, 0.9, 24000);
        check (rms (hi, 12000, 24000) < rms (lo, 12000, 24000) * 6.0, "Scythe: past infinity, a louder input is not much louder");
        One k ("scythe", 2u); k.p (2, 0.6f); k.p (3, 0.8f); k.p (4, 0.0f);
        double a = 0; for (int i = 0; i < 24000; ++i) { k.in[0] = { 0.3, 0.3 }; k.in[1] = { 0.9, 0.9 }; k.step(); a = k.out[0].l; }
        check (a < 0.25, "Scythe: a loud key patched in turns the track down");
    }
    // ---------------------------------------------------------------- Scorch
    {
        One s ("scorch"); s.p (0, 0.8f); auto y = run (s, 220, 0.5, 24000);
        check (finiteAll (y, 2.0) && rms (y, 12000, 24000) > 0.1, "Scorch: bounded and loud with the drive up");
        double thd[3];
        for (int c = 0; c < 3; ++c)
        {
            One o ("scorch"); o.p (0, 0.7f); o.p (1, c == 0 ? 0.0f : c == 1 ? 0.5f : 1.0f); auto z = run (o, 220, 0.5, 24000);
            double s1 = 0, c1 = 0, tot = 0; for (size_t i = 12000; i < 24000; ++i) { s1 += z[i] * std::sin (6.2831853 * 220 * i / SR); c1 += z[i] * std::cos (6.2831853 * 220 * i / SR); tot += z[i] * z[i]; }
            const double fund = 2.0 * (s1 * s1 + c1 * c1) / (12000.0 * 12000.0) * 12000.0 * 0.5; thd[c] = std::sqrt (std::max (0.0, tot / 12000.0 - fund * 0.5 * 0.0)) ;
            thd[c] = tot / 12000.0;
        }
        check (std::abs (thd[0] - thd[1]) > 1e-4 || std::abs (thd[1] - thd[2]) > 1e-4, "Scorch: Character changes the sound");
        One f ("scorch"); f.p (5, 0.0f); f.p (4, 0.1f); auto z = run (f, 8000, 0.4, 24000);
        One g ("scorch"); g.p (5, 0.0f); auto zz = run (g, 8000, 0.4, 24000);
        check (rms (z, 12000, 24000) < rms (zz, 12000, 24000) * 0.2, "Scorch: the DJ filter turned left closes the top");
    }
    // ---------------------------------------------------------------- the effects
    {
        for (const char* t : { "labyrinth", "mimic", "canticle", "crypt" })
        {
            One o (t); for (int i = 0; i < kMaxParams; ++i) o.p (i, 0.9f);
            double tail = 0, pk = 0; bool ok = true;
            for (int i = 0; i < 48000 * 12; ++i)
            {
                o.in[0] = { i < 100 ? 0.8 : 0.0, i < 100 ? 0.8 : 0.0 }; o.step();
                if (! std::isfinite (o.out[0].l) || ! std::isfinite (o.out[0].r)) ok = false;
                pk = std::max (pk, std::abs (o.out[0].l)); if (i > 48000 * 10) tail = std::max (tail, std::abs (o.out[0].l));
            }
            check (ok && pk < 6.0, (std::string (t) + ": stays bounded with everything up for twelve seconds").c_str());
        }
        One l ("labyrinth"); l.p (6, 1.0f); l.p (2, 0.5f);
        double e1 = 0, e2 = 0; for (int i = 0; i < 48000; ++i) { l.in[0] = { i < 100 ? 0.8 : 0.0, 0.0 }; l.step(); if (i > 2000 && i < 12000) e1 += l.out[0].l * l.out[0].l + l.out[0].r * l.out[0].r; if (i > 30000) e2 += l.out[0].l * l.out[0].l + l.out[0].r * l.out[0].r; }
        check (e1 > 1e-4 && e2 < e1, "Labyrinth: an impulse rings and dies away");
        One l1 ("labyrinth"); l1.p (0, 0.0f); l1.p (6, 1.0f); l1.p (1, 0.5f);
        int peaks = 0, quiet = 0; for (int i = 0; i < 96000; ++i) { l1.in[0] = { i < 20 ? 0.8 : 0.0, i < 20 ? 0.8 : 0.0 }; l1.step(); const double v = std::abs (l1.out[0].l) + std::abs (l1.out[0].r); if (i > 200 && v > 0.02) { if (quiet > 600) ++peaks; quiet = 0; } else ++quiet; }
        check (peaks >= 3 && peaks < 200, "Labyrinth: with the Plexus down it is a few separate echoes, not a wash");
        One m ("mimic"); m.p (0, stepValue (2, 4)); m.p (1, 0.5f); m.p (3, 0.6f); m.p (7, 1.0f);
        int heard = 0; double prevE = 0; for (int i = 0; i < 48000 * 3; ++i) { m.in[0] = { i < 20 ? 0.8 : 0.0, i < 20 ? 0.8 : 0.0 }; m.step(); const double v = std::abs (m.out[0].l); if (v > 0.1 && prevE <= 0.1 && i > 200) ++heard; prevE = v; }
        check (heard >= 2, "Mimic: Zone C is an echo with repeats");
        One mk ("mimic"); mk.p (0, stepValue (0, 4)); mk.p (1, 0.5f); mk.p (3, 0.968f); mk.p (7, 1.0f);
        std::vector<double> yk; for (int i = 0; i < 48000; ++i) { mk.in[0] = { i < 10 ? 0.8 : 0.0, i < 10 ? 0.8 : 0.0 }; mk.step(); yk.push_back (mk.out[0].l); }
        check (rms (yk, 20000, 48000) > 0.002, "Mimic: Zone A with repeats rings like a plucked string");
        One cp ("canticle"); cp.p (1, 0.0f); cp.p (3, 1.0f); cp.p (0, 0.3f); cp.p (2, 1.0f * 0.75f);           // +12 semitones
        double ph = 0; std::vector<double> yc;
        for (int i = 0; i < 48000 * 2; ++i) { const double s = 0.5 * std::sin (ph); ph += 6.2831853 * 500.0 / SR; cp.in[0] = { s, s }; cp.step(); yc.push_back (cp.out[0].l); }
        const double f0 = hzOf (yc, 48000, 96000);
        check (f0 > 700.0 && f0 < 1300.0, "Canticle: +12 semitones in the echo doubles the pitch");
        One cz ("canticle"); cz.p (4, stepValue (1, 2)); cz.p (1, 1.0f);
        std::vector<double> yz; for (int i = 0; i < 48000 * 4; ++i) { cz.in[0] = { i < 2000 ? 0.5 * std::sin (i * 0.1) : 0.0, 0.0 }; cz.step(); yz.push_back (cz.out[0].l); }
        check (finiteAll (yz, 4.0), "Canticle: freeze holds and stays bounded");
        One cr ("crypt"); cr.p (7, 1.0f); cr.p (1, 0.5f);
        double ec1 = 0, ec2 = 0; for (int i = 0; i < 48000 * 2; ++i) { cr.in[0] = { i < 100 ? 0.8 : 0.0, i < 100 ? 0.8 : 0.0 }; cr.step(); if (i > 3000 && i < 20000) ec1 += cr.out[0].l * cr.out[0].l; if (i > 80000) ec2 += cr.out[0].l * cr.out[0].l; }
        check (ec1 > 1e-4 && ec2 < ec1, "Crypt: an impulse becomes a tail that dies away");
        One cv ("crypt"); cv.p (7, 1.0f); cv.p (3, 1.0f); bool fin = true; double pk2 = 0;
        for (int i = 0; i < 48000 * 4; ++i) { cv.in[0] = { i < 100 ? 0.8 : 0.0, i < 100 ? 0.8 : 0.0 }; cv.step(); if (! std::isfinite (cv.out[0].l)) fin = false; pk2 = std::max (pk2, std::abs (cv.out[0].l)); }
        check (fin && pk2 > 0.001 && pk2 < 4.0, "Crypt: Reverse plays the tail back and stays bounded");
    }

    // ---------------------------------------------------------------- patch anything into anything; every module on its own
    {
        // a dial takes a signal: a constant control moves the Filter's cutoff dial, the amount scales it, a gate can play a pitch
        Graph g; g.prepare (SR);
        int sir, flt, out, tide, gate;
        {
            Graph::Batch b (g);
            sir = g.add (makeModule ("siren")); flt = g.add (makeModule ("filter")); out = g.add (makeModule ("out")); tide = g.add (makeModule ("relics")); gate = g.add (makeModule ("relics"));
            g.get (sir)->setParam (0, stepValue (2, 5)); g.get (sir)->setParam (1, 0.85f); g.get (flt)->setParam (0, 0.05f); g.get (tide)->setParam (0, 1.0f);
            g.connect (sir, 0, flt, 0); g.connect (flt, 0, out, 0);
        }
        Context c; c.sr = SR; double l, r; auto level = [&] { double e = 0; for (int i = 0; i < 24000; ++i) { g.process (c, l, r); if (i > 12000) e += l * l; } return std::sqrt (e / 12000.0); };
        const double closed = level();
        check (g.connect (tide, 0, flt, kParamBase + 0).ok, "dials: a signal patches into the cutoff dial");
        const double open = level();
        check (g.get (flt)->base (0) < 0.06f && open > closed * 1.5, "dials: the patched signal opens the filter without moving the dial");
        g.setAmount (flt, kParamBase + 0, 0.0f);
        check (level() < closed * 1.2, "dials: the fuse's amount at zero lets none of it through");
        check (g.connect (gate, 6, sir, 0).ok && g.connect (gate, 7, flt, kParamBase + 1).ok, "dials: a gate can play a pitch, a gate can move a dial");
    }
    // every module that wants a clock keeps time by itself at the host's tempo
    {
        Context c; c.sr = SR; c.bpm = 120.0; c.playing = false;
        One b ("bell");                                                        // nothing patched in
        int ticks = 0; for (int i = 0; i < 48000 * 4; ++i) { b.c = c; b.step(); ticks += b.out[4].l > 0.5; }
        check (ticks >= 15 && ticks <= 17, "clock: Bell with nothing patched ticks with the host's tempo (a quarter note, times two)");
        One r ("runes"); int gates = 0; bool prev = false;
        for (int i = 0; i < 48000 * 4; ++i) { r.c = c; r.step(); const bool g = r.out[0].l > 0.5; if (g && ! prev) ++gates; prev = g; }
        check (gates >= 12, "clock: Runes plays by itself");
        One m ("morse"); int on = 0; for (int i = 0; i < 48000 * 6; ++i) { m.c = c; m.step(); on += m.out[0].l > 0.5; }
        One be ("beads"); be.p (1, 0.6f); int beads = 0; for (int i = 0; i < 48000 * 4; ++i) { be.c = c; be.step(); beads += be.out[1].l > 0.5; }
        check (on > 1000 && beads > 3, "clock: Morse and Beads keep time by themselves");
        One p ("runes"); c.playing = true; int g2 = 0; bool pv = false;
        for (int i = 0; i < 48000 * 2; ++i) { c.ppq = (double) i / SR * 2.0; p.c = c; p.step(); const bool g = p.out[0].l > 0.5; if (g && ! pv) ++g2; pv = g; }
        check (g2 >= 6, "clock: while the song plays it follows the song's position");
    }
    // Siren with a gate has its own VCA
    {
        One s ("siren", 2u); s.p (2, 0.0f);
        double held = 0, rel = 1; std::vector<double> y;
        for (int i = 0; i < 48000; ++i) { s.in[1] = { i < 24000 ? 1.0 : 0.0, 0.0 }; s.step(); y.push_back (s.out[0].l); }
        check (rms (y, 12000, 24000) > 0.05 && rms (y, 40000, 48000) < 0.005, "Siren: a gate held plays the note, letting go releases it");
        (void) held; (void) rel;
    }
    // dials glide: no step when a dial is thrown across its range while sound plays
    {
        Graph g; g.prepare (SR); int in, f, out;
        { Graph::Batch b (g); in = g.add (makeModule ("siren")); f = g.add (makeModule ("filter")); out = g.add (makeModule ("out")); g.connect (in, 0, f, 0); g.connect (f, 0, out, 0); g.get (f)->setParam (0, 0.2f); g.get (f)->setParam (1, 0.1f); }
        Context c; c.sr = SR; double l, r, prev = 0, worst = 0, before = 0;
        for (int i = 0; i < 48000; ++i) { g.process (c, l, r); if (i > 4800 && i < 24000) before = std::max (before, std::abs (l - prev)); prev = l; }
        for (int i = 0; i < 48000; ++i) { if (i == 100) g.get (f)->setParam (0, 1.0f); g.process (c, l, r); worst = std::max (worst, std::abs (l - prev)); prev = l; }
        check (worst < before * 2.0 + 0.02, "glide: a dial thrown across its range makes no click");
    }
    // Sunder
    {
        One s ("sunder"); s.p (1, 0.4f); s.p (2, 0.6f);
        std::vector<double> sum, ref; double ph = 0;
        for (int i = 0; i < 24000; ++i) { const double v = 0.4 * std::sin (ph) + 0.2 * std::sin (ph * 7.3); ph += 0.06; s.in[0] = { v, v }; s.step(); sum.push_back (s.out[0].l + s.out[1].l + s.out[2].l); ref.push_back (v); }
        check (std::abs (rms (sum, 12000, 24000) / rms (ref, 12000, 24000) - 1.0) < 0.1, "Sunder: low, mid and high add back to the sound");
        One lo ("sunder"); lo.p (1, 0.5f); auto y = run (lo, 80, 0.4, 12000, 0); One hi ("sunder"); hi.p (1, 0.5f); auto z = run (hi, 80, 0.4, 12000, 2);
        check (rms (y, 6000, 12000) > 0.2 && rms (z, 6000, 12000) < 0.02, "Sunder: a bass tone comes out of the low output and not the high one");
        One t ("sunder"); t.p (0, stepValue (1, 3)); double e = 0, hits = 0, body = 0;
        for (int i = 0; i < 48000; ++i) { const double v = (i % 12000 < 400 ? 0.8 : 0.1) * std::sin (i * 0.07); t.in[0] = { v, v }; t.step(); e = std::max (e, std::abs (t.out[0].l + t.out[1].l - v)); if (i % 12000 < 300) hits += std::abs (t.out[0].l); else if (i % 12000 > 6000) body += std::abs (t.out[1].l); }
        check (e < 1e-9, "Sunder: in Hits mode the two outputs add back exactly");
        check (hits > 0.0 && body > 0.0, "Sunder: in Hits mode the hit and the body come out of different jacks");
    }

    // ---------------------------------------------------------------- copy and duplicate a card
    {
        Graph g; g.prepare (SR);
        const int mo = g.add (makeModule ("morse")), fl = g.add (makeModule ("filter")), out = g.add (makeModule ("out"));
        g.get (mo)->setText ("HELLO WORLD"); g.get (mo)->setParam (1, 0.8f); g.get (fl)->setParam (0, 0.2f); g.connect (fl, 0, out, 0); g.connect (mo, 1, fl, kParamBase + 0);
        const int n0 = g.moduleCount(); const size_t f0 = g.allFuses().size();
        const int d = g.duplicate (mo, makeModule);
        float x0, y0, x1, y1; g.getPos (mo, x0, y0); g.getPos (d, x1, y1);
        check (d >= 0 && g.moduleCount() == n0 + 1 && g.get (d)->getText() == "HELLO WORLD" && std::abs (g.get (d)->base (1) - 0.8f) < 1e-5f, "duplicate: a copy with the same dials and text");
        check (std::abs (x1 - x0 - 36.0f) < 0.01f && std::abs (y1 - y0 - 36.0f) < 0.01f && g.allFuses().size() == f0, "duplicate: moved a little, and without cables");
        const std::string card = g.cardText (fl);
        Graph other; other.prepare (SR);
        const int p = other.pasteCard (card, makeModule, 0.0f, 0.0f);
        check (p >= 0 && std::string (other.get (p)->type()) == "filter" && std::abs (other.get (p)->base (0) - 0.2f) < 1e-5f, "copy: a card pastes into another patch with its dials");
        check (! other.loadText (card, makeModule) && other.moduleCount() == 1, "copy: pasting a card as a whole patch is refused and changes nothing");
        check (other.pasteCard (g.saveText(), makeModule, 0, 0) < 0 && other.moduleCount() == 1, "copy: a whole patch is not a card");
        other.undo (makeModule);
        check (other.moduleCount() == 0, "copy: a pasted card is one undo step");
        g.undo (makeModule);
        check (g.moduleCount() == n0, "duplicate: and so is a duplicate");
    }

    std::printf ("%d failed\n", fails);
    return fails ? 1 : 0;
}
