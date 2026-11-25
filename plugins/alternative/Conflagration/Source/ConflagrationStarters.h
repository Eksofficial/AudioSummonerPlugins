#pragma once

// Starter patches: each one builds a patch in an empty graph. Positions are for the editor's canvas (a card is 190 wide).

#include "ConflagrationRack.h"

namespace cfl
{
    struct Starter { const char* name; const char* about; };
    inline const std::vector<Starter>& starters()
    {
        static const std::vector<Starter> s =
        {
            { "First Light",     "The track through a Filter that a Tide opens and closes, then Drive." },
            { "Morse Code",      "Static spoken in Morse: the word sets the gate, each letter sets the pitch of the filter." },
            { "Breathing Bed",   "The track through an Echo and a Reverb, slowly moved by two Tides." },
            { "Hound and Bones", "The loudness of the track opens a Filter; the Lorenz butterfly bends a Pitch." },
            { "Endless Stair",   "A Shepard tone that climbs forever through a drifting Filter and a Reverb." },
            { "Rosary",          "A guttering Candle clocks Beads; each prayer hits the Drive on brown Static." },
        };
        return s;
    }

    inline bool loadStarter (Graph& g, int which)
    {
        g.removeAll();
        auto add = [&] (const char* type, float x, float y) { const int id = g.add (makeModule (type)); g.setPos (id, x, y); return id; };
        auto fuse = [&] (int a, int ap, int b, int bp) { return g.connect (a, ap, b, bp).ok; };
        auto set = [&] (int id, int p, float v) { if (auto* m = g.get (id)) m->setParam (p, v); };
        bool ok = true;
        switch (which)
        {
            case 0:
            {
                const int in = add ("input", 20, 40), fl = add ("filter", 260, 40), dr = add ("drive", 500, 40), out = add ("out", 740, 40), ti = add ("tide", 260, 300);
                set (ti, 0, 0.45f); set (ti, 2, 0.6f); set (fl, 0, 0.5f); set (fl, 1, 0.5f);
                ok &= fuse (in, 0, fl, 0); ok &= fuse (fl, 0, dr, 0); ok &= fuse (dr, 0, out, 0); ok &= fuse (ti, 0, fl, 1);
                break;
            }
            case 1:
            {
                const int st = add ("static", 20, 40), fl = add ("filter", 260, 40), dr = add ("drive", 500, 40), rv = add ("reverb", 740, 40), out = add ("out", 980, 40),
                          cd = add ("candle", 20, 330), mo = add ("morse", 260, 330);
                if (auto* m = g.get (mo)) m->setText ("SOS THE DEAD ARE LISTENING");
                set (st, 0, 0.3f); set (st, 2, 0.6f); set (cd, 0, 0.35f); set (cd, 3, 0.67f); set (fl, 0, 0.35f); set (fl, 1, 0.6f); set (dr, 0, 0.3f); set (rv, 3, 0.35f);
                ok &= fuse (st, 0, fl, 0); ok &= fuse (fl, 0, dr, 0); ok &= fuse (dr, 0, rv, 0); ok &= fuse (rv, 0, out, 0);
                ok &= fuse (cd, 0, mo, 0); ok &= fuse (mo, 1, fl, 1); ok &= fuse (mo, 0, dr, 1);
                break;
            }
            case 2:
            {
                const int in = add ("input", 20, 40), ec = add ("echo", 260, 40), rv = add ("reverb", 500, 40), out = add ("out", 740, 40), t1 = add ("tide", 20, 330), t2 = add ("tide", 260, 330);
                set (t1, 0, 0.2f); set (t1, 3, 0.5f); set (t2, 0, 0.1f); set (ec, 3, 0.4f); set (ec, 4, 0.5f); set (rv, 1, 0.7f); set (rv, 3, 0.45f);
                ok &= fuse (in, 0, ec, 0); ok &= fuse (ec, 0, rv, 0); ok &= fuse (rv, 0, out, 0); ok &= fuse (t1, 0, ec, 1);
                break;
            }
            case 3:
            {
                const int in = add ("input", 20, 40), ho = add ("hound", 260, 330), fl = add ("filter", 260, 40), pi = add ("pitch", 500, 40), out = add ("out", 740, 40), bo = add ("bones", 500, 330);
                set (bo, 0, 0.3f); set (bo, 1, 0.7f); set (bo, 2, 0.6f); set (pi, 2, 0.6f);
                ok &= fuse (in, 0, fl, 0); ok &= fuse (in, 0, ho, 0); ok &= fuse (ho, 0, fl, 1); ok &= fuse (fl, 0, pi, 0); ok &= fuse (bo, 1, pi, 1); ok &= fuse (pi, 0, out, 0);
                break;
            }
            case 4:
            {
                const int sa = add ("stair", 20, 40), fl = add ("filter", 260, 40), rv = add ("reverb", 500, 40), out = add ("out", 740, 40), ti = add ("tide", 260, 300);
                set (ti, 0, 0.3f); set (ti, 3, 1.0f); set (fl, 0, 0.6f); set (rv, 3, 0.4f); set (rv, 1, 0.75f);
                ok &= fuse (sa, 0, fl, 0); ok &= fuse (fl, 0, rv, 0); ok &= fuse (rv, 0, out, 0); ok &= fuse (ti, 0, fl, 1);
                break;
            }
            default:
            {
                const int st = add ("static", 20, 40), dr = add ("drive", 260, 40), ec = add ("echo", 500, 40), out = add ("out", 740, 40), cd = add ("candle", 20, 330), be = add ("beads", 260, 330);
                set (st, 0, 1.0f); set (st, 2, 0.7f); set (cd, 0, 0.3f); set (cd, 1, 0.8f); set (cd, 3, 0.67f); set (be, 0, 0.6f); set (be, 1, 0.4f); set (dr, 0, 0.1f); set (ec, 0, 0.55f);
                ok &= fuse (st, 0, dr, 0); ok &= fuse (dr, 0, ec, 0); ok &= fuse (ec, 0, out, 0); ok &= fuse (cd, 0, be, 0); ok &= fuse (be, 0, dr, 1);
                break;
            }
        }
        return ok;
    }
}
