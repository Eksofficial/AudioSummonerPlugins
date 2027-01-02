// Conflagration's Kindle: a patch's own hot places, curves, stays put, swap, Mix and Output, and saving them.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Conflagration/Source plugins/alternative/Conflagration/tests/t_kindle.cpp
#include "ConflagrationDsp.h"
#include <cstdio>
using namespace cfl;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

// the dial's value after the fire has stood at f for a while
static float at (Graph& g, int id, int k, float f)
{
    g.setFire (f); Context c; c.sr = 48000.0; c.bpm = 120.0; double l, r;
    for (int i = 0; i < 48000; ++i) g.process (c, l, r);
    return g.get (id)->param (k);
}
static bool near (float a, float b) { return std::abs (a - b) < 0.005f; }

int main()
{
    Graph g; g.prepare (48000.0);
    const int in = g.add (makeModule ("input")), fl = g.add (makeModule ("filter")), out = g.add (makeModule ("out"));
    g.connect (in, 0, fl, 0); g.connect (fl, 0, out, 0);
    auto dialOf = [&] (int id, const char* name) { const auto pd = g.get (id)->params(); for (size_t i = 0; i < pd.size(); ++i) if (std::strcmp (pd[i].id, name) == 0) return (int) i; return -1; };
    const int cut = dialOf (fl, "cut"), type = [&] { const auto pd = g.get (fl)->params(); for (size_t i = 0; i < pd.size(); ++i) if (pd[i].names != nullptr) return (int) i; return -1; } ();
    g.get (fl)->setParam (cut, 0.2f);
    const std::string plain = g.saveText();
    check (plain.find ("\nh") == std::string::npos && plain.find ("\nx ") == std::string::npos, "an untouched patch saves no new lines");

    g.setHotPlace (fl, cut, 0.6f);
    check (near (at (g, fl, cut, 0.0f), 0.2f) && near (at (g, fl, cut, 1.0f), 0.6f), "rest and hot");
    const float even = at (g, fl, cut, 0.75f);
    g.setHotCurve (fl, cut, 1); const float late = at (g, fl, cut, 0.75f);
    g.setHotCurve (fl, cut, 2); const float early = at (g, fl, cut, 0.75f);
    std::printf ("     at 75 %%: even %.3f late %.3f early %.3f\n", even, late, early);
    check (late < even - 0.02f && early > even + 0.02f, "late lags, early leads");
    check (near (at (g, fl, cut, 1.0f), 0.6f), "every curve ends at the hot place");
    g.setHotCurve (fl, cut, 0);

    g.swapHot (fl, cut);
    check (near (at (g, fl, cut, 0.0f), 0.6f) && near (at (g, fl, cut, 1.0f), 0.2f), "swap turns start and end around");
    g.undo (makeModule);
    check (near (at (g, fl, cut, 0.0f), 0.2f) && near (at (g, fl, cut, 1.0f), 0.6f), "one undo takes the swap back");

    g.setStaysPut (fl, cut, true);
    check (near (at (g, fl, cut, 1.0f), 0.2f), "stays put, though filters usually open");
    g.usualHot (fl, cut);
    check (at (g, fl, cut, 1.0f) > 0.8f, "back to the usual hot place");

    check (type >= 0, "the filter has a row of steps");
    if (type >= 0)
    {
        const float was = at (g, fl, type, 1.0f);
        g.setHotPlace (fl, type, was > 0.5f ? 0.0f : 1.0f);
        check (near (at (g, fl, type, 0.0f), g.get (fl)->base (type)) && ! near (at (g, fl, type, 1.0f), was), "a row of steps jumps when the patch says so");
    }

    g.usualHot (fl, cut); g.setHotPlace (fl, cut, 0.6f); if (type >= 0) g.usualHot (fl, type);
    g.setTiming (fl, 0.5f, 0.75f);
    check (near (at (g, fl, cut, 0.5f), 0.2f) && near (at (g, fl, cut, 0.625f), 0.4f) && near (at (g, fl, cut, 0.75f), 0.6f) && near (at (g, fl, cut, 1.0f), 0.6f), "own timing: from there to there");
    { Graph t; t.prepare (48000.0); t.loadText (g.saveText(), makeModule); float a = 0, b = 0; check (t.timing (fl, a, b) && a == 0.5f && b == 0.75f, "timing is saved");
      const int c2 = t.pasteCard (t.cardText (fl), makeModule, 5, 5); check (c2 >= 0 && t.timing (c2, a, b) && a == 0.5f, "and copied"); }
    g.setTiming (fl, -1.0f, -1.0f);
    float a = 0, b = 0; check (! g.timing (fl, a, b) && near (at (g, fl, cut, 1.0f), 0.6f), "back to the cables");

    g.setHotPlace (fl, cut, 0.5f); g.setHotCurve (fl, cut, 1); g.setStaysPut (fl, dialOf (fl, "res"), true); g.setMixHot (0.25f); g.setOutHot (-9.0f);
    const std::string saved = g.saveText();
    Graph h; h.prepare (48000.0); h.loadText (saved, makeModule);
    check (h.saveText() == saved, "saved and loaded the same");
    check (h.hotPlace (fl, cut) == 0.5f && h.hotCurve (fl, cut) == 1 && h.staysPut (fl, dialOf (fl, "res")) && h.mixHot() == 0.25f && h.outHot() == -9.0f, "every setting comes back");
    const int copy = h.pasteCard (h.cardText (fl), makeModule, 10, 10);
    check (copy >= 0 && h.hotPlace (copy, cut) == 0.5f && h.hotCurve (copy, cut) == 1 && h.staysPut (copy, dialOf (fl, "res")), "a copied card keeps them");
    h.loadText (plain, makeModule);
    check (h.mixHot() == Graph::kNoHot && h.outHot() == Graph::kNoHot, "another patch starts clean");

    // Mix and Output through the engine: a steady tone, the fire held by hand
    auto peak = [] (float fire, float mixTo, float outTo)
    {
        Dsp d; d.prepare (48000.0); Graph& gg = d.graph(); gg.removeAll();
        const int i = gg.add (makeModule ("input")), o = gg.add (makeModule ("out")); gg.connect (i, 0, o, 0);
        if (mixTo >= 0.0f) gg.setMixHot (mixTo);
        if (outTo > Graph::kNoHot) gg.setOutHot (outTo);
        float v[kNumParams]; for (int k = 0; k < kNumParams; ++k) v[k] = kParams[k].def;
        v[pFire] = fire * 100.0f; double out[8], pk = 0.0;
        for (int n = 0; n < 48000; ++n) { if (n % 256 == 0) { d.setParams (v); d.setTransport (120.0, 0.0, false); } const double x = 0.25 * std::sin (n * 0.0576); d.process (x, x, out); if (n > 24000) pk = std::max (pk, std::abs (out[0])); }
        return pk;
    };
    const double base = peak (0.0f, -1.0f, Graph::kNoHot);
    check (std::abs (peak (0.0f, 0.0f, -12.0f) - base) < 1.0e-6, "at no fire, Mix and Output are as set");
    const double quiet = peak (1.0f, -1.0f, -12.0f);
    std::printf ("     %.4f -> %.4f with Output taken to -12 dB\n", base, quiet);
    check (std::abs (20.0 * std::log10 (quiet / base) + 12.0) < 0.3, "the fire takes Output to -12 dB");
    std::printf (fails == 0 ? "ALL OK\n" : "%d FAILED\n", fails);
    return fails != 0;
}
