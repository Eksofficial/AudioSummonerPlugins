// Conflagration graph test (stage 1). g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Conflagration/Source plugins/alternative/Conflagration/tests/t_graph.cpp
#include "ConflagrationRack.h"
#include <chrono>
#include <cstdio>
using namespace cfl;
static const double SR = 48000.0;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

// a test-only source: a constant on a chosen signal type
class ConstModule : public Module
{
public:
    explicit ConstModule (Sig t, float v) : sig (t), val (v) {}
    const char* type() const override { return "const"; }
    const char* title() const override { return "Const"; }
    std::vector<PortDef> outs() const override { return { { "out", "Out", sig } }; }
    void process (const Context&, const Val*, Val* out) override { out[0] = { (double) val, 0.0 }; }
private:
    Sig sig; float val;
};

struct Rig
{
    Graph g; int in = -1, flt = -1, drv = -1, out = -1;
    Rig() { g.prepare (SR); }
    void chain (float cut = 0.55f, float drive = 0.4f)
    {
        Graph::Batch batched (g);
        in = g.add (makeModule ("input")); flt = g.add (makeModule ("filter")); drv = g.add (makeModule ("drive")); out = g.add (makeModule ("out"));
        g.get (flt)->setParam (0, cut); g.get (drv)->setParam (0, drive);
        g.connect (in, 0, flt, 0); g.connect (flt, 0, drv, 0); g.connect (drv, 0, out, 0);
    }
    std::vector<float> run (double hz, double amp, int n, double* peak = nullptr, int startAt = 0)
    {
        std::vector<float> o ((size_t) n); Context c; c.sr = SR; double l, r, pk = 0;
        for (int i = 0; i < n; ++i)
        {
            c.inL = c.inR = amp * std::sin (sk::twoPi * hz * (double) (startAt + i) / SR);
            g.process (c, l, r); o[(size_t) i] = (float) l; pk = std::max (pk, std::abs (l));
        }
        if (peak) *peak = pk;
        return o;
    }
};
static double rms (const std::vector<float>& x, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += (double) x[(size_t) i] * x[(size_t) i]; return std::sqrt (s / std::max (1, b - a)); }
static bool finiteAll (const std::vector<float>& x) { for (float v : x) if (! std::isfinite (v)) return false; return true; }

int main()
{
    // 1. a chain passes sound, and a module with no way to an Out does nothing
    {
        Rig r; r.chain (0.9f, 0.0f);
        const int stray = r.g.add (makeModule ("filter"));
        check (r.g.isLive (r.in) && r.g.isLive (r.out) && ! r.g.isLive (stray), "modules that lead to an Out are live; a stray one is not");
        const auto y = r.run (440.0, 0.4, 24000);
        check (finiteAll (y) && rms (y, 4800, 24000) > 0.1, "Input to Filter to Drive to Out passes sound");
        check (r.g.order().size() == 4 && r.g.order()[0] == r.in && r.g.order()[3] == r.out, "order is Input, Filter, Drive, Out");
    }

    // 2. the filter is a low-pass; the Cutoff dial and the control input move it
    {
        Rig r; r.chain (0.45f, 0.0f);
        const auto lo = r.run (200.0, 0.3, 24000), hi = r.run (8000.0, 0.3, 24000);
        check (rms (hi, 4800, 24000) < 0.1 * rms (lo, 4800, 24000), "the filter cuts 8 kHz hard and keeps 200 Hz");
        r.g.get (r.flt)->setParam (0, 0.9f);
        const auto hi2 = r.run (8000.0, 0.3, 24000);
        check (rms (hi2, 4800, 24000) > 4.0 * rms (hi, 4800, 24000), "raising Cutoff lets 8 kHz through");
        Rig q; q.chain (0.45f, 0.0f);
        const int k = q.g.add (std::make_unique<ConstModule> (Sig::Control, 1.0f));
        const auto before = q.run (3000.0, 0.3, 24000);
        q.g.connect (k, 0, q.flt, 1);
        const auto after = q.run (3000.0, 0.3, 24000);
        check (rms (after, 9600, 24000) > 2.0 * rms (before, 9600, 24000), "a control fuse opens the filter");
    }

    // 3. drive: adds harmonics, keeps level, the control input adds more
    {
        auto thd = [] (const std::vector<float>& y, double f)   // energy outside the fundamental / total
        {
            double sc = 0, ss = 0, tot = 0; const int a = 9600, b = (int) y.size();
            for (int i = a; i < b; ++i) { sc += y[(size_t) i] * std::cos (sk::twoPi * f * i / SR); ss += y[(size_t) i] * std::sin (sk::twoPi * f * i / SR); tot += (double) y[(size_t) i] * y[(size_t) i]; }
            const double n = (double) (b - a), amp = 2.0 * std::sqrt (sc * sc + ss * ss) / n;   // the fundamental's amplitude
            return std::max (0.0, 1.0 - (amp * amp * 0.5) / std::max (1e-12, tot / n));
        };
        Rig a; a.chain (1.0f, 0.0f); Rig b; b.chain (1.0f, 0.9f);
        const auto ya = a.run (500.0, 0.4, 48000), yb = b.run (500.0, 0.4, 48000);
        check (thd (yb, 500.0) > 5.0 * thd (ya, 500.0) + 0.01, "Drive adds harmonics");
        check (rms (yb, 9600, 48000) > 0.25 * rms (ya, 9600, 48000) && rms (yb, 9600, 48000) < 2.5 * rms (ya, 9600, 48000), "Drive keeps the level near the same");
        Rig c; c.chain (1.0f, 0.1f);
        const int k = c.g.add (std::make_unique<ConstModule> (Sig::Control, 1.0f));
        const auto y0 = c.run (500.0, 0.4, 48000);
        c.g.connect (k, 0, c.drv, 1);
        const auto y1 = c.run (500.0, 0.4, 48000);
        check (thd (y1, 500.0) > thd (y0, 500.0) + 0.02, "a control fuse adds drive");
    }

    // 4. fuse rules
    {
        Rig r; r.chain();
        const int clk = r.g.add (std::make_unique<ConstModule> (Sig::Clock, 1.0f));
        const int gate = r.g.add (std::make_unique<ConstModule> (Sig::Gate, 1.0f));
        const int cv = r.g.add (std::make_unique<ConstModule> (Sig::Control, 0.5f));
        check (r.g.connect (gate, 0, r.flt, 0).ok, "a gate can feed an audio jack (it is then a click)");
        check (r.g.connect (cv, 0, r.flt, 0).ok, "a control signal can feed an audio jack");
        check (r.g.connect (gate, 0, r.flt, 1).ok, "a gate can feed a control jack");
        check (r.g.connect (r.in, 0, r.drv, 1).ok, "audio can feed a control jack");
        check (r.g.connect (clk, 0, r.drv, 1).ok, "a clock can feed a control jack");
        check (! r.g.connect (r.in, 0, r.in, 0).ok, "a module cannot feed itself");
        check (! r.g.connect (r.in, 5, r.flt, 0).ok && ! r.g.connect (r.in, 0, r.flt, 9).ok, "ports that do not exist are refused");
        const size_t n = r.g.allFuses().size();
        r.g.connect (cv, 0, r.flt, 1);
        check (r.g.allFuses().size() == n, "an input takes one fuse: a second one replaces the first");
        check (r.g.connect (cv, 0, r.flt, kParamBase + 0).ok, "a signal can be patched into a dial");
        check (! r.g.connect (cv, 0, r.flt, kParamBase + 9).ok, "a dial that does not exist is refused");
    }

    // 5. loops: refused without a Return, fine with one
    {
        Rig r; r.chain (0.6f, 0.2f);
        const auto bad = r.g.connect (r.drv, 0, r.flt, 1);   // Drive.out (audio, followed) back into the Filter's cutoff: a loop
        check (! bad.ok && bad.why.find ("Return") != std::string::npos, "a loop with no Return is refused, and says why");
        check (r.g.allFuses().size() == 3, "a refused loop leaves the patch as it was");
        const int ret = r.g.add (makeModule ("return"));
        check (r.g.connect (r.drv, 0, ret, 0).ok, "Drive into a Return is fine");
        check (r.g.connect (ret, 0, r.flt, 1).ok, "a Return back into the Filter makes a loop that is allowed");
        const auto y = r.run (300.0, 0.4, 96000);
        check (finiteAll (y) && rms (y, 48000, 96000) > 0.01, "the looped patch renders, finite and sounding");
        double pk; r.run (300.0, 0.9, 96000, &pk);
        check (pk < 3.0, "the loop stays stable at a loud input");
    }

    // 6. the same patch gives the same order and the same sound, bit for bit
    {
        Rig a, b; a.chain(); b.chain();
        check (a.g.order() == b.g.order(), "the same patch gives the same processing order");
        const auto ya = a.run (700.0, 0.4, 24000), yb = b.run (700.0, 0.4, 24000);
        check (ya == yb, "the same patch and input give the same sound, exactly");
    }

    // 7. editing while playing does not click (the dip around a plan swap)
    {
        Rig r; r.chain (0.8f, 0.2f);
        int f2; { Graph::Batch b (r.g); f2 = r.g.add (makeModule ("filter")); r.g.get (f2)->setParam (0, 0.3f); }
        auto a = r.run (1000.0, 0.5, 24000, nullptr, 0);
        double before = 0; for (size_t i = 2000; i < a.size(); ++i) before = std::max (before, (double) std::abs (a[i] - a[i - 1]));   // the patch's own steepest step
        r.g.connect (r.in, 0, f2, 0); r.g.connect (f2, 0, r.drv, 0);   // re-route live: Input to a second Filter to Drive
        auto b = r.run (1000.0, 0.5, 24000, nullptr, 24000);
        a.insert (a.end(), b.begin(), b.end());
        double step = 0; size_t at = 0; for (size_t i = 1; i < a.size(); ++i) if (std::abs (a[i] - a[i - 1]) > step) { step = std::abs (a[i] - a[i - 1]); at = i; }
        std::printf ("     (the biggest step is at sample %zu)\n", at);
        std::printf ("     biggest step between samples: %.4f before the edit, %.4f across it\n", before, step);
        check (step < 1.1 * before, "re-patching while playing makes no click (no step larger than the patch's own)");
        check (finiteAll (a), "and nothing goes wrong in the numbers");
    }

    // 8. removing a module takes its fuses; 32 modules at most
    {
        Rig r; r.chain();
        check (r.g.remove (r.flt) && r.g.allFuses().size() == 1, "removing a module removes its fuses");
        const auto y = r.run (440.0, 0.4, 4800);
        check (finiteAll (y), "and the patch still runs");
        Graph g; g.prepare (SR); int n = 0;
        for (int i = 0; i < 40; ++i) if (g.add (makeModule ("filter")) >= 0) ++n;
        check (n == 32, "at most 32 modules");
    }

    // 9. a full patch: 32 modules, speed
    {
        Graph g; g.prepare (SR);
        int prev = g.add (makeModule ("input"));
        for (int i = 0; i < 15; ++i)
        {
            const int f = g.add (makeModule ("filter")), d = g.add (makeModule ("drive"));
            g.connect (prev, 0, f, 0); g.connect (f, 0, d, 0); prev = d;
        }
        const int o = g.add (makeModule ("out")); g.connect (prev, 0, o, 0);
        Context c; c.sr = SR; double l, rr; double acc = 0;
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < (int) SR * 2; ++i) { c.inL = c.inR = 0.3 * std::sin (0.05 * i); g.process (c, l, rr); acc += l; }
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("     32 modules, 2 s of audio in %.3f s (%.0fx real time)\n", sec, 2.0 / sec);
        check (std::isfinite (acc) && 2.0 / sec > 6.0, "a 32-module patch runs much faster than real time");
    }

    // 10. Swing: a swung cord moves its amount; swing 0 does nothing; it is saved and loaded
    {
        Rig r; r.chain();
        const auto rms = [] (const std::vector<float>& v) { double a = 0; for (float x : v) a += (double) x * x; return std::sqrt (a / (double) v.size()); };
        r.run (440.0, 0.4, 9600);
        const auto base = r.run (440.0, 0.4, 9600, nullptr, 9600);
        r.g.setBend (r.out, 0, 1.0f);
        const auto still = r.run (440.0, 0.4, 9600, nullptr, 19200);
        check (std::abs (rms (still) - rms (base)) < 0.005 * rms (base), "a bend with Swing 0 changes nothing");
        r.g.setSwing (r.out, 0, 0.5f); r.g.setBend (r.out, 0, 0.0f);
        r.run (440.0, 0.4, 4800, nullptr, 28800);
        const auto rest = r.run (440.0, 0.4, 9600, nullptr, 33600);
        check (std::abs (rms (rest) - rms (base)) < 0.02 * rms (base), "a cord at rest passes its amount");
        r.g.setBend (r.out, 0, -1.0f);
        r.run (440.0, 0.4, 4800, nullptr, 43200);
        const auto swung = r.run (440.0, 0.4, 9600, nullptr, 48000);
        check (rms (swung) < 0.6 * rms (base) && rms (swung) > 0.4 * rms (base), "swung all the way one way, Swing 0.5 halves the signal");
        r.g.setBend (r.out, 0, 1.0f);
        r.run (440.0, 0.4, 4800, nullptr, 57600);
        const auto other = r.run (440.0, 0.4, 9600, nullptr, 62400);
        check (rms (other) > 1.4 * rms (base), "and the other way raises it");
        const std::string txt = r.g.saveText();
        Graph g2; g2.prepare (SR);
        check (g2.loadText (txt, makeModule) && std::abs (g2.swing (r.out, 0) - 0.5f) < 1.0e-6f, "Swing is saved and loaded");
        r.g.disconnect (r.out, 0);
        check (r.g.swing (r.out, 0) == 0.0f, "taking the fuse out clears it");
    }

    // power and collapse: a powered-off filter passes its audio dry, and both flags are saved
    {
        Rig r; r.chain (0.1f, 0.0f);
        const auto on = r.run (4000.0, 0.4, 9600);
        const auto onR = rms (on, 4800, 9600);
        r.g.setOff (r.flt, true);
        r.run (4000.0, 0.4, 4800, nullptr, 9600);
        const auto off = r.run (4000.0, 0.4, 9600, nullptr, 14400);
        check (finiteAll (off) && rms (off, 4800, 9600) > 2.0 * onR, "a powered-off low-pass lets the dry audio through");
        r.g.setOff (r.flt, false);
        r.run (4000.0, 0.4, 4800, nullptr, 24000);
        const auto back = r.run (4000.0, 0.4, 9600, nullptr, 28800);
        check (std::abs (rms (back, 4800, 9600) - onR) < 0.05 * onR, "powering it on again restores the filter");
        r.g.setOff (r.drv, true); r.g.setCollapsed (r.flt, true);
        const std::string txt = r.g.saveText();
        Graph g2; g2.prepare (SR);
        check (g2.loadText (txt, makeModule) && g2.isOff (r.drv) && ! g2.isOff (r.flt) && g2.isCollapsed (r.flt) && ! g2.isCollapsed (r.drv), "off and collapsed are saved and loaded");
    }

    std::printf ("%d failed\n", fails);
    return fails ? 1 : 0;
}
