#pragma once

// Patches made to burn: every one works on the sound of the track, has five to seven cards that catch one after another, and starts with a card that
// changes the sound at once. The Fire knob (or its automation) runs the flame through them.

#include "ConflagrationPresets.h"
#include "ConflagrationBurns2.h"
#include "ConflagrationTransitions.h"

namespace cfl
{
    inline const std::vector<Burn>& burnList()
    {
        static const std::vector<Burn> s = []
        {
            std::vector<Burn> v
            {
                { "Tape Pyre",      "For loops: the filter opens and screams, the drive catches, then the repeats pile up into a huge room." },
                { "Kindling Drums", "For drums: a closed filter bursts open, the compressor crushes, distortion and a short echo turn the loop into a furnace." },
                { "Choir on Fire",  "For pads and voices: a high voice joins, an echo climbs in fifths, and the reverb swallows it all." },
                { "Iron Rain",      "For impacts and metal: the top end flares up, then the hits ring in a tangle of delays while the body is torn by distortion." },
                { "Last Breath",    "For ambience and textures: a dark, slowly moving filter begins to howl, a low voice rises under it, and long tails take over." },
            };
            v.insert (v.end(), burnList2().begin(), burnList2().end());
            v.insert (v.end(), transitionList().begin(), transitionList().end());
            return v;
        }();
        return s;
    }

    inline bool loadBurn (Graph& g, int which)
    {
        const int t = which - 5 - (int) burnList2().size();
        if (t >= 0) return loadTransition (g, t);
        if (which >= 5) return loadBurn2 (g, which - 5);
        Pat p (g);
        const float X[8] = { 20, 270, 520, 770, 1020, 1270, 1520, 1770 };
        auto hot = [&] (int id, const char* dial, float to) { const int k = p.dial (id, dial); if (k >= 0) g.setHotPlace (id, k, to); };
        const int in = p.add ("input", X[0], 40);
        switch (which)
        {
            case 0:     // Tape Pyre
            {
                const int fl = p.add ("filter", X[1], 40), sc = p.add ("scorch", X[2], 40), mi = p.add ("mimic", X[3], 40), cr = p.add ("crypt", X[4], 40), al = p.add ("altar", X[5], 40), out = p.add ("out", X[6], 40), ti = p.add ("tide", X[0], 380);
                p.v (fl, "cut", 0.50f); p.v (fl, "res", 0.30f); p.v (ti, "rate", 0.30f); p.v (ti, "depth", 0.35f);
                p.v (sc, "drive", 0.12f); p.v (sc, "mix", 0.45f); p.v (mi, "rate", 0.55f); p.v (mi, "skew", 0.56f); p.v (mi, "repeats", 0.30f); p.v (mi, "mix", 0.22f);
                p.v (cr, "size", 0.42f); p.v (cr, "decay", 0.32f); p.v (cr, "mix", 0.16f); p.v (al, "comp", 0.25f);
                p.f (in, "out", fl, "in"); p.f (ti, "out", fl, "cv", 0.4f); p.f (fl, "out", sc, "in"); p.f (sc, "out", mi, "in"); p.f (mi, "out", cr, "in"); p.f (cr, "out", al, "in"); p.f (al, "out", out, "in");
                g.setFireproof (ti, true);
                hot (fl, "cut", 0.90f); hot (fl, "res", 0.80f); hot (fl, "drive", 0.70f);
                break;
            }
            case 1:     // Kindling Drums
            {
                const int fl = p.add ("filter", X[1], 40), sy = p.add ("scythe", X[2], 40), sc = p.add ("scorch", X[3], 40), ec = p.add ("echo", X[4], 40), rv = p.add ("reverb", X[5], 40), out = p.add ("out", X[6], 40);
                p.v (fl, "cut", 0.46f); p.v (fl, "res", 0.25f); p.v (sy, "thresh", 0.45f); p.v (sy, "ratio", 0.35f); p.v (sy, "attack", 0.35f); p.v (sy, "release", 0.30f); p.v (sy, "gain", 0.15f);
                p.v (sc, "drive", 0.10f); p.v (sc, "mix", 0.40f); p.v (ec, "time", 0.52f); p.v (ec, "fb", 0.20f); p.v (ec, "mix", 0.10f); p.v (rv, "size", 0.35f); p.v (rv, "decay", 0.22f); p.v (rv, "mix", 0.10f);
                p.f (in, "out", fl, "in"); p.f (fl, "out", sy, "in"); p.f (sy, "out", sc, "in"); p.f (sc, "out", ec, "in"); p.f (ec, "out", rv, "in"); p.f (rv, "out", out, "in");
                hot (fl, "cut", 0.95f); hot (fl, "res", 0.62f); hot (fl, "drive", 0.85f); hot (rv, "decay", 0.72f); hot (rv, "mix", 0.60f);
                break;
            }
            case 2:     // Choir on Fire
            {
                const int up = p.add ("pitch", X[1], 380), mx = p.add ("offering", X[2], 40), dr = p.add ("drive", X[3], 40), ca = p.add ("canticle", X[4], 40), la = p.add ("labyrinth", X[5], 40), cr = p.add ("crypt", X[6], 40), out = p.add ("out", X[7], 40);
                p.v (up, "semi", 0.5f + 12.0f / 48.0f); p.v (up, "mix", 1.0f); p.v (mx, "a", 0.80f); p.v (mx, "b", 0.10f); p.v (dr, "amt", 0.08f);
                p.v (ca, "time", 0.72f); p.v (ca, "fb", 0.30f); p.v (ca, "pitch", 0.5f + 7.0f / 48.0f); p.v (ca, "mix", 0.10f); p.v (la, "plexus", 0.50f); p.v (la, "decay", 0.45f); p.v (la, "mix", 0.15f); p.v (cr, "size", 0.55f); p.v (cr, "decay", 0.40f); p.v (cr, "mix", 0.20f);
                p.f (in, "out", mx, "a"); p.f (in, "out", up, "in"); p.f (up, "out", mx, "b"); p.f (mx, "out", dr, "in"); p.f (dr, "out", ca, "in"); p.f (ca, "out", la, "in"); p.f (la, "out", cr, "in"); p.f (cr, "out", out, "in");
                g.setFireproof (up, true);
                hot (mx, "b", 0.85f); hot (dr, "amt", 0.70f);
                break;
            }
            case 3:     // Iron Rain
            {
                const int sh = p.add ("altar", X[1], 40), su = p.add ("sunder", X[2], 40), la = p.add ("labyrinth", X[3], 40), sc = p.add ("scorch", X[3], 420), mx = p.add ("offering", X[4], 40), ec = p.add ("echo", X[5], 40), cr = p.add ("crypt", X[6], 40), out = p.add ("out", X[7], 40);
                p.v (sh, "high", 0.32f); p.v (sh, "comp", 0.15f); p.pick (su, "mode", 1); p.v (la, "size", 0.22f); p.v (la, "plexus", 0.30f); p.v (la, "decay", 0.25f); p.v (la, "mix", 0.18f);
                p.v (sc, "drive", 0.12f); p.v (sc, "mix", 0.35f); p.v (ec, "time", 0.40f); p.v (ec, "fb", 0.20f); p.v (ec, "mix", 0.10f); p.v (cr, "size", 0.40f); p.v (cr, "decay", 0.30f); p.v (cr, "tilt", 0.62f); p.v (cr, "mix", 0.14f);
                p.f (in, "out", sh, "in"); p.f (sh, "out", su, "in"); p.f (su, "a", la, "in"); p.f (su, "b", sc, "in"); p.f (la, "out", mx, "a"); p.f (sc, "out", mx, "b"); p.f (mx, "out", ec, "in"); p.f (ec, "out", cr, "in"); p.f (cr, "out", out, "in");
                hot (sh, "high", 0.80f);
                break;
            }
            default:    // Last Breath
            {
                const int fl = p.add ("filter", X[1], 40), ti = p.add ("tide", X[0], 380), ca = p.add ("canticle", X[2], 40), mi = p.add ("mimic", X[3], 40), la = p.add ("labyrinth", X[4], 40), rv = p.add ("reverb", X[5], 40), out = p.add ("out", X[6], 40);
                p.pick (fl, "type", 1); p.v (fl, "cut", 0.52f); p.v (fl, "res", 0.25f); p.v (ti, "rate", 0.18f); p.v (ti, "depth", 0.50f);
                p.v (ca, "time", 0.60f); p.v (ca, "fb", 0.30f); p.v (ca, "pitch", 0.5f - 12.0f / 48.0f); p.v (ca, "mix", 0.12f); p.v (mi, "rate", 0.70f); p.v (mi, "repeats", 0.35f); p.v (mi, "mix", 0.20f);
                p.v (la, "plexus", 0.60f); p.v (la, "decay", 0.50f); p.v (la, "mix", 0.18f); p.v (rv, "size", 0.70f); p.v (rv, "decay", 0.55f); p.v (rv, "mix", 0.25f);
                p.f (in, "out", fl, "in"); p.f (ti, "out", fl, "cv", 0.5f); p.f (fl, "out", ca, "in"); p.f (ca, "out", mi, "in"); p.f (mi, "out", la, "in"); p.f (la, "out", rv, "in"); p.f (rv, "out", out, "in");
                g.setFireproof (ti, true);
                hot (fl, "cut", 0.85f); hot (fl, "res", 0.80f); hot (fl, "drive", 0.60f);
                break;
            }
        }
        return p.ok;
    }
}
