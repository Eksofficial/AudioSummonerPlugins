#pragma once

// Starter patches: each one builds a patch in an empty graph. Positions are for the editor's canvas (a card is 190 wide).

#include "ConflagrationRack.h"
#include "ConflagrationPresets.h"
#include "ConflagrationLayouts.h"
#include "ConflagrationBurns.h"
#include "ConflagrationTrims.h"
#include "ConflagrationLines.h"

namespace cfl
{
    struct Starter { const char* name; const char* about; };
    inline const std::vector<Starter>& classicList()
    {
        static const std::vector<Starter> s =
        {
            { "First Light",     "The track through a Filter that a Tide opens and closes, then Drive." },
            { "Morse Code",      "Static spoken in Morse: the word sets the gate, each letter sets the pitch of the filter." },
            { "Breathing Bed",   "The track through an Echo and a Reverb, slowly moved by two Tides." },
            { "Hound and Bones", "The loudness of the track opens a Filter; the Lorenz butterfly bends a Pitch." },
            { "Endless Stair",   "A Shepard tone that climbs forever through a drifting Filter and a Reverb." },
            { "Rosary",          "A guttering Candle clocks Beads; each prayer hits the Drive on brown Static." },
            { "Siren Lab",       "A Siren played by a Candle and Morse, through the Filter: a bench for trying the sequencers." },
            { "Meridian Sweep",  "A saw Siren through the Filter, a Tide sweeping the cutoff, a Bones gate pinging it, then Echo." },
            { "Dub Tape",        "The track into an Echo and a Filter, fed back through a Return so each repeat is darker; a Tide wobbles the tape." },
            { "Gated Pad",       "A pad of two Sirens that ducks every time a Candle-played Siren sounds (a pump)." },
            { "Stutter Gun",     "A Candle and Beads open the Filter's gate for a moment: the track chopped into a rhythm." },
            { "Choir of One",    "The track beside a Pitch a third up and a Pitch a fourth down, mixed in an Offering and thrown into a Reverb." },
            { "Telegraph",       "Morse keys a pulse Siren through an Echo and a Reverb: a machine calling out." },
            { "Rot",             "The track and a bed of Static, crushed by Drive; the track's own loudness opens a Filter." },
            { "Auto-Wah",        "A Hound follows the track's loudness and moves a Formant Filter, so the vowel opens as you play." },
            { "Cathedral Swell", "A huge Reverb with a ghost an octave above, breathing through a slow Filter." },
            { "Instrument",      "A Siren played by a Candle with the Relics for pitch and brightness: a voice that needs nothing on the track." },
            { "Played by Runes", "A Candle clocks Runes: one voice plays a Siren through an Ember envelope and a Shroud, another rings the Filter." },
            { "Tone Shop",       "The track through Scorch, Altar and Scythe: three kinds of fire, an EQ and a compressor." },
            { "Space Lab",       "The track into a Canticle, a Mimic, a Labyrinth and a Crypt, all mixed in a Gathering." },
            { "Sigil Wah",       "A drawn wave (Sigil) sweeps the Filter, a Bell divides the clock for a second Ember." },
        };
        return s;
    }

    inline bool loadClassic (Graph& g, int which)
    {
        Graph::Batch batched (g);
        g.removeAll();
        auto add = [&] (const char* type, float x, float y) { const int id = g.add (makeModule (type)); g.setPos (id, x, y); return id; };
        auto fuse = [&] (int a, int ap, int b, int bp) { return g.connect (a, ap, b, bp).ok; };
        auto set = [&] (int id, int p, float v) { if (auto* m = g.get (id)) m->setParam (p, v); };
        bool ok = true;
        switch (which)
        {
            case 0:
            {
                const int in = add ("input", 20, 40), fl = add ("filter", 260, 40), dr = add ("drive", 500, 40), out = add ("out", 740, 40), ti = add ("tide", 260, 350);
                set (ti, 0, 0.45f); set (ti, 2, 0.6f); set (fl, 0, 0.5f); set (fl, 1, 0.5f);
                ok &= fuse (in, 0, fl, 0); ok &= fuse (fl, 0, dr, 0); ok &= fuse (dr, 0, out, 0); ok &= fuse (ti, 0, fl, 1);
                break;
            }
            case 1:
            {
                const int st = add ("static", 20, 40), fl = add ("filter", 260, 40), dr = add ("drive", 500, 40), rv = add ("reverb", 740, 40), out = add ("out", 980, 40),
                          cd = add ("candle", 20, 350), mo = add ("morse", 260, 350);
                if (auto* m = g.get (mo)) m->setText ("SOS THE DEAD ARE LISTENING");
                set (st, 0, 0.3f); set (st, 2, 0.6f); set (cd, 0, 0.35f); set (cd, 3, 0.67f); set (fl, 0, 0.35f); set (fl, 1, 0.6f); set (dr, 0, 0.3f); set (rv, 3, 0.35f);
                ok &= fuse (st, 0, fl, 0); ok &= fuse (fl, 0, dr, 0); ok &= fuse (dr, 0, rv, 0); ok &= fuse (rv, 0, out, 0);
                ok &= fuse (cd, 0, mo, 0); ok &= fuse (mo, 1, fl, 1); ok &= fuse (mo, 0, dr, 1);
                break;
            }
            case 2:
            {
                const int in = add ("input", 20, 40), ec = add ("echo", 260, 40), rv = add ("reverb", 500, 40), out = add ("out", 740, 40), t1 = add ("tide", 20, 350), t2 = add ("tide", 260, 350);
                set (t1, 0, 0.2f); set (t1, 3, 0.5f); set (t2, 0, 0.1f); set (ec, 3, 0.4f); set (ec, 4, 0.5f); set (rv, 1, 0.7f); set (rv, 3, 0.45f);
                ok &= fuse (in, 0, ec, 0); ok &= fuse (ec, 0, rv, 0); ok &= fuse (rv, 0, out, 0); ok &= fuse (t1, 0, ec, 1);
                break;
            }
            case 3:
            {
                const int in = add ("input", 20, 40), ho = add ("hound", 260, 350), fl = add ("filter", 260, 40), pi = add ("pitch", 500, 40), out = add ("out", 740, 40), bo = add ("bones", 500, 350);
                set (bo, 0, 0.3f); set (bo, 1, 0.7f); set (bo, 2, 0.6f); set (pi, 2, 0.6f);
                ok &= fuse (in, 0, fl, 0); ok &= fuse (in, 0, ho, 0); ok &= fuse (ho, 0, fl, 1); ok &= fuse (fl, 0, pi, 0); ok &= fuse (bo, 1, pi, 1); ok &= fuse (pi, 0, out, 0);
                break;
            }
            case 4:
            {
                const int sa = add ("stair", 20, 40), fl = add ("filter", 260, 40), rv = add ("reverb", 500, 40), out = add ("out", 740, 40), ti = add ("tide", 260, 350);
                set (ti, 0, 0.3f); set (ti, 3, 1.0f); set (fl, 0, 0.6f); set (rv, 3, 0.4f); set (rv, 1, 0.75f);
                ok &= fuse (sa, 0, fl, 0); ok &= fuse (fl, 0, rv, 0); ok &= fuse (rv, 0, out, 0); ok &= fuse (ti, 0, fl, 1);
                break;
            }
            case 6:
            {
                const int si = add ("siren", 20, 40), fl = add ("filter", 260, 40), rv = add ("reverb", 500, 40), out = add ("out", 740, 40), cd = add ("candle", 20, 350), mo = add ("morse", 260, 350);
                if (auto* m = g.get (mo)) m->setText ("TEST");
                set (si, 0, stepValue (2, 5)); set (si, 1, 0.4f); set (si, 2, 0.3f); set (si, 3, 0.3f); set (cd, 0, 0.45f); set (cd, 3, 0.67f); set (fl, 0, 0.7f); set (fl, 1, 0.4f); set (rv, 3, 0.25f);
                ok &= fuse (si, 0, fl, 0); ok &= fuse (fl, 0, rv, 0); ok &= fuse (rv, 0, out, 0); ok &= fuse (cd, 0, mo, 0); ok &= fuse (mo, 1, si, 0); ok &= fuse (mo, 0, si, 1);
                g.setAmount (si, 0, 0.5f);
                break;
            }
            case 7:
            {
                const int si = add ("siren", 20, 40), fl = add ("filter", 260, 40), ec = add ("echo", 500, 40), out = add ("out", 740, 40), ti = add ("tide", 260, 350), bo = add ("bones", 500, 350), cd = add ("candle", 20, 350);
                set (si, 0, stepValue (2, 5)); set (si, 1, 0.3f); set (fl, 0, 0.45f); set (fl, 1, 0.8f); set (fl, 2, stepValue (1, 4)); set (fl, 3, stepValue (0, 4)); set (fl, 4, 0.25f); set (fl, 7, 0.7f);
                set (ti, 0, 0.25f); set (ti, 2, 0.8f); set (cd, 0, 0.3f); set (cd, 3, 0.34f); set (bo, 0, 0.3f); set (ec, 4, 0.35f);
                ok &= fuse (si, 0, fl, 0); ok &= fuse (fl, 0, ec, 0); ok &= fuse (ec, 0, out, 0); ok &= fuse (ti, 0, fl, 1); ok &= fuse (cd, 0, bo, 0);
                g.setAmount (fl, 1, -0.7f);                                  // the Tide sweeps the cutoff the other way
                break;
            }
            case 8:
            {
                const int in = add ("input", 20, 40), mx = add ("offering", 260, 40), ec = add ("echo", 500, 40), fl = add ("filter", 740, 40), out = add ("out", 980, 40),
                          rt = add ("return", 740, 350), ti = add ("tide", 500, 350);
                set (mx, 0, 0.6f); set (mx, 1, 0.45f); set (ec, 0, 0.45f); set (ec, 1, 0.2f); set (ec, 3, 0.3f); set (ec, 4, 0.5f); set (out, 0, 0.5f); set (fl, 0, 0.42f); set (fl, 1, 0.25f);
                set (ti, 0, 0.1f); set (ti, 2, 0.5f);
                ok &= fuse (in, 0, mx, 0); ok &= fuse (mx, 0, ec, 0); ok &= fuse (ec, 0, fl, 0); ok &= fuse (fl, 0, out, 0); ok &= fuse (fl, 0, rt, 0); ok &= fuse (rt, 0, mx, 1); ok &= fuse (ti, 0, ec, 1);
                break;
            }
            case 9:
            {
                const int p1 = add ("siren", 20, 40), p2 = add ("siren", 20, 350), mx = add ("offering", 260, 40), fl = add ("filter", 500, 40), vg = add ("vigil", 740, 40), out = add ("out", 980, 40),
                          cd = add ("candle", 260, 350), ks = add ("siren", 500, 350);
                set (p1, 0, stepValue (2, 5)); set (p1, 1, 0.22f); set (p1, 3, 0.15f); set (p2, 0, stepValue (2, 5)); set (p2, 1, 0.225f); set (p2, 3, 0.15f);
                set (fl, 0, 0.5f); set (cd, 0, 0.4f); set (cd, 3, 0.5f); set (ks, 0, stepValue (0, 5)); set (ks, 1, 0.3f); set (ks, 2, 0.15f); set (ks, 3, 0.6f);
                set (vg, 0, 0.62f); set (vg, 1, 0.1f); set (vg, 2, 0.05f); set (vg, 3, 0.5f);
                ok &= fuse (p1, 0, mx, 0); ok &= fuse (p2, 0, mx, 1); ok &= fuse (mx, 0, fl, 0); ok &= fuse (fl, 0, vg, 0); ok &= fuse (vg, 0, out, 0);
                ok &= fuse (cd, 0, ks, 1); ok &= fuse (ks, 0, vg, 1);
                break;
            }
            case 10:
            {
                const int in = add ("input", 20, 40), fl = add ("filter", 260, 40), out = add ("out", 500, 40), cd = add ("candle", 20, 350), be = add ("beads", 260, 350);
                set (fl, 0, 0.8f); set (fl, 1, 0.2f); set (fl, 6, 1.0f); set (fl, 7, 0.0f); set (cd, 0, 0.5f); set (cd, 3, 0.34f); set (be, 0, 0.6f); set (be, 1, 0.5f); set (be, 3, 0.3f);
                ok &= fuse (in, 0, fl, 0); ok &= fuse (fl, 0, out, 0); ok &= fuse (cd, 0, be, 0); ok &= fuse (be, 0, fl, 2);
                break;
            }
            case 11:
            {
                const int in = add ("input", 20, 190), up = add ("pitch", 260, 40), dn = add ("pitch", 260, 350), mx = add ("offering", 500, 190), rv = add ("reverb", 740, 190), out = add ("out", 980, 190);
                set (up, 0, 0.5f + 4.0f / 48.0f); set (dn, 0, 0.5f - 5.0f / 48.0f); set (up, 2, 1.0f); set (dn, 2, 1.0f);
                set (mx, 0, 0.7f); set (mx, 1, 0.55f); set (mx, 2, 0.55f); set (rv, 0, 0.7f); set (rv, 1, 0.7f); set (rv, 3, 0.4f);
                ok &= fuse (in, 0, up, 0); ok &= fuse (in, 0, dn, 0); ok &= fuse (in, 0, mx, 0); ok &= fuse (up, 0, mx, 1); ok &= fuse (dn, 0, mx, 2); ok &= fuse (mx, 0, rv, 0); ok &= fuse (rv, 0, out, 0);
                break;
            }
            case 12:
            {
                const int si = add ("siren", 20, 40), ec = add ("echo", 260, 40), rv = add ("reverb", 500, 40), out = add ("out", 740, 40), cd = add ("candle", 20, 350), mo = add ("morse", 260, 350);
                if (auto* m = g.get (mo)) m->setText ("COME HOME COME HOME");
                set (si, 0, stepValue (4, 5)); set (si, 3, 0.3f); set (si, 2, 0.2f); set (si, 4, 0.3f); set (cd, 0, 0.5f); set (cd, 3, 0.5f); set (ec, 0, 0.4f); set (ec, 1, 0.5f); set (ec, 4, 0.4f); set (rv, 3, 0.3f);
                ok &= fuse (si, 0, ec, 0); ok &= fuse (ec, 0, rv, 0); ok &= fuse (rv, 0, out, 0); ok &= fuse (cd, 0, mo, 0); ok &= fuse (mo, 1, si, 0); ok &= fuse (mo, 0, si, 1);
                g.setAmount (si, 0, 0.5f);
                break;
            }
            case 13:
            {
                const int in = add ("input", 20, 40), st = add ("static", 20, 350), mx = add ("offering", 260, 40), dr = add ("drive", 500, 40), fl = add ("filter", 740, 40), out = add ("out", 980, 40),
                          ho = add ("hound", 500, 350);
                set (st, 0, 1.0f); set (st, 1, 0.5f); set (st, 2, 0.3f); set (mx, 0, 0.5f); set (mx, 1, 0.3f); set (out, 0, 0.5f); set (dr, 0, 0.5f); set (fl, 0, 0.3f); set (fl, 1, 0.35f); set (fl, 4, 0.3f); set (ho, 2, 0.7f);
                ok &= fuse (in, 0, mx, 0); ok &= fuse (st, 0, mx, 1); ok &= fuse (mx, 0, dr, 0); ok &= fuse (dr, 0, fl, 0); ok &= fuse (fl, 0, out, 0); ok &= fuse (in, 0, ho, 0); ok &= fuse (ho, 0, fl, 1);
                break;
            }
            case 14:
            {
                const int in = add ("input", 20, 40), fl = add ("filter", 260, 40), out = add ("out", 500, 40), ho = add ("hound", 260, 350);
                set (fl, 0, 0.4f); set (fl, 1, 0.6f); set (fl, 2, stepValue (3, 4)); set (fl, 3, stepValue (0, 4)); set (ho, 0, 0.1f); set (ho, 1, 0.35f); set (ho, 2, 0.7f);
                ok &= fuse (in, 0, fl, 0); ok &= fuse (fl, 0, out, 0); ok &= fuse (in, 0, ho, 0); ok &= fuse (ho, 0, fl, 1);
                break;
            }
            case 15:
            {
                const int in = add ("input", 20, 40), rv = add ("reverb", 260, 40), pi = add ("pitch", 500, 40), mx = add ("offering", 740, 40), fl = add ("filter", 980, 40), out = add ("out", 1220, 40),
                          ti = add ("tide", 980, 350);
                set (rv, 0, 0.95f); set (rv, 1, 0.9f); set (rv, 2, 0.5f); set (rv, 3, 0.8f); set (pi, 0, 0.75f); set (pi, 2, 1.0f); set (mx, 0, 0.8f); set (mx, 1, 0.45f);
                set (fl, 0, 0.5f); set (fl, 1, 0.2f); set (ti, 0, 0.08f); set (ti, 2, 0.5f);
                ok &= fuse (in, 0, rv, 0); ok &= fuse (rv, 0, pi, 0); ok &= fuse (rv, 0, mx, 0); ok &= fuse (pi, 0, mx, 1); ok &= fuse (mx, 0, fl, 0); ok &= fuse (fl, 0, out, 0); ok &= fuse (ti, 0, fl, 1);
                break;
            }
            case 16:
            {
                const int si = add ("siren", 20, 40), fl = add ("filter", 260, 40), rv = add ("reverb", 500, 40), out = add ("out", 740, 40), cd = add ("candle", 20, 350), re = add ("relics", 260, 350);
                set (si, 0, stepValue (2, 5)); set (si, 2, 0.45f); set (si, 3, 0.35f); set (cd, 0, 0.4f); set (cd, 3, 0.5f); set (fl, 0, 0.35f); set (fl, 1, 0.45f); set (rv, 3, 0.2f);
                set (re, 0, 0.5f); set (re, 1, 0.7f);
                ok &= fuse (si, 0, fl, 0); ok &= fuse (fl, 0, rv, 0); ok &= fuse (rv, 0, out, 0); ok &= fuse (cd, 0, si, 1); ok &= fuse (re, 0, si, 0); ok &= fuse (re, 1, fl, 1);
                g.setAmount (si, 0, 0.5f);
                break;
            }
            case 17:
            {
                const int cd = add ("candle", 20, 40), ru = add ("runes", 260, 40), si = add ("siren", 500, 40), em = add ("ember", 740, 40), sh = add ("shroud", 980, 40), fl = add ("filter", 1220, 40), out = add ("out", 1460, 40);
                set (cd, 0, 0.5f); set (cd, 3, 0.5f); set (si, 0, stepValue (2, 5)); set (si, 1, 0.3f); set (si, 3, 0.3f); set (em, 1, 0.1f); set (em, 2, 0.3f); set (fl, 0, 0.5f); set (fl, 1, 0.4f);
                ok &= fuse (cd, 0, ru, 0); ok &= fuse (ru, 4, si, 0); ok &= fuse (ru, 0, em, 0); ok &= fuse (em, 0, sh, 1); ok &= fuse (si, 0, sh, 0); ok &= fuse (sh, 0, fl, 0); ok &= fuse (fl, 0, out, 0); ok &= fuse (ru, 5, fl, 1);
                g.setAmount (si, 0, 0.5f); g.setAmount (fl, 1, 0.6f);
                break;
            }
            case 18:
            {
                const int in = add ("input", 20, 40), sc = add ("scorch", 260, 40), al = add ("altar", 500, 40), sy = add ("scythe", 740, 40), out = add ("out", 980, 40);
                set (sc, 0, 0.5f); set (sc, 1, 0.5f); set (sc, 5, 0.6f); set (al, 0, 0.6f); set (al, 2, 0.55f); set (al, 3, 0.5f); set (sy, 2, 0.5f); set (sy, 3, 0.5f); set (sy, 4, 0.2f);
                ok &= fuse (in, 0, sc, 0); ok &= fuse (sc, 0, al, 0); ok &= fuse (al, 0, sy, 0); ok &= fuse (sy, 0, out, 0);
                break;
            }
            case 19:
            {
                const int in = add ("input", 20, 190), ca = add ("canticle", 260, 40), mi = add ("mimic", 500, 40), la = add ("labyrinth", 260, 560), cr = add ("crypt", 500, 560), ga = add ("gathering", 740, 190), out = add ("out", 980, 190);
                set (ca, 0, 0.55f); set (ca, 1, 0.4f); set (ca, 2, 0.5f + 7.0f / 48.0f); set (ca, 3, 0.5f); set (mi, 3, 0.4f); set (mi, 7, 0.4f); set (la, 6, 0.6f); set (cr, 7, 0.6f);
                set (ga, 0, 0.6f); set (ga, 1, 0.5f); set (ga, 2, 0.5f); set (ga, 3, 0.5f);
                ok &= fuse (in, 0, ca, 0); ok &= fuse (ca, 0, mi, 0); ok &= fuse (mi, 0, ga, 0); ok &= fuse (in, 0, la, 0); ok &= fuse (la, 0, ga, 1); ok &= fuse (in, 0, cr, 0); ok &= fuse (cr, 0, ga, 2); ok &= fuse (ga, 0, out, 0);
                break;
            }
            case 20:
            {
                const int in = add ("input", 20, 40), fl = add ("filter", 260, 40), out = add ("out", 500, 40), sg = add ("sigil", 260, 350), cd = add ("candle", 20, 350), bl = add ("bell", 500, 350);
                set (fl, 0, 0.35f); set (fl, 1, 0.5f); set (sg, 0, 0.35f); set (cd, 0, 0.4f); set (cd, 3, 0.5f);
                ok &= fuse (in, 0, fl, 0); ok &= fuse (fl, 0, out, 0); ok &= fuse (sg, 0, fl, 1); ok &= fuse (cd, 0, bl, 0); ok &= fuse (bl, 0, sg, 0);
                break;
            }
            default:
            {
                const int st = add ("static", 20, 40), dr = add ("drive", 260, 40), ec = add ("echo", 500, 40), out = add ("out", 740, 40), cd = add ("candle", 20, 350), be = add ("beads", 260, 350);
                set (st, 0, 1.0f); set (st, 2, 0.7f); set (cd, 0, 0.3f); set (cd, 1, 0.8f); set (cd, 3, 0.67f); set (be, 0, 0.6f); set (be, 1, 0.4f); set (dr, 0, 0.1f); set (ec, 0, 0.55f);
                ok &= fuse (st, 0, dr, 0); ok &= fuse (dr, 0, ec, 0); ok &= fuse (ec, 0, out, 0); ok &= fuse (cd, 0, be, 0); ok &= fuse (be, 0, dr, 1);
                break;
            }
        }
        return ok;
    }

    // the order in the preset menu: a showcase for every module, then the longer ones
    inline const std::vector<Starter>& starters()
    {
        static const std::vector<Starter> all = []
        {
            std::vector<Starter> v;
            for (const auto& so : soloList()) v.push_back ({ so.name, so.about });
            for (const auto& c : classicList()) v.push_back (c);
            for (const auto& c : creativeList()) v.push_back ({ c.name, c.about });
            for (const auto& c : burnList()) v.push_back ({ c.name, c.about });
            for (size_t i = 0; i < v.size(); ++i) if (const char* a = lineAbout ((int) i)) v[i].about = a;
            return v;
        }();
        return all;
    }
    inline int defaultStarter() { return (int) (starters().size() - burnList().size()); }     // the first one made to burn

    inline bool loadStarterRaw (Graph& g, int which)
    {
        const int ns = (int) soloList().size(), nc = (int) classicList().size();
        if (which < 0) which = 0;
        if (lineAbout (which) != nullptr) { Graph::Batch batched (g); g.removeAll(); return loadLine (g, which); }
        if (which < ns) { Graph::Batch batched (g); g.removeAll(); return loadSolo (g, which); }
        if (which < ns + nc) return loadClassic (g, which - ns);
        const int nl = (int) creativeList().size();
        Graph::Batch batched (g); g.removeAll();
        if (which < ns + nc + nl) return loadCreative2 (g, which - ns - nc);
        return loadBurn (g, std::min (which - ns - nc - nl, (int) burnList().size() - 1));
    }

    inline char burnGroup (size_t i) { const std::string all = std::string (kBurnGroups) + kTransitionGroups; return i < all.size() ? all[i] : 'X'; }

    // Where a preset sits in the menu: made to burn: V a voice, D drums and hits, I bass and instruments, P pads and textures, X loops and mixes; Y on your sound, S plays by itself, L learn the cards. (The numbers never change: sessions keep them.)
    inline const char* starterGroups()
    {
        static const std::string all = []
        {
            std::string v;
            auto of = [] (int i) { Graph g; g.prepare (48000.0); loadStarterRaw (g, i); for (int id : g.ids()) if (g.isLive (id) && std::strcmp (g.get (id)->type(), "input") == 0) return 'Y'; return 'S'; };
            for (size_t i = 0; i < starters().size(); ++i)
                v += i < soloList().size() ? 'L' : i >= starters().size() - burnList().size() ? burnGroup (i - (starters().size() - burnList().size())) : of ((int) i);
            return v;
        }();
        return all.c_str();
    }

    // the places of a preset's cards, worked out so no cable runs over a card (tests/gen_layouts.cpp writes ConflagrationLayouts.h)
    inline void applyLayout (Graph& g, int which)
    {
        const auto& all = presetLayouts();
        if (which < 0 || which >= (int) all.size()) return;
        const auto ids = g.ids();
        if (all[(size_t) which].size() != ids.size()) return;
        for (size_t i = 0; i < ids.size(); ++i) g.setPos (ids[i], all[(size_t) which][i].first, all[(size_t) which][i].second);
    }
    inline bool loadStarter (Graph& g, int which)
    {
        Graph::OneStep step (g); Graph::Batch batched (g);
        const bool ok = loadStarterRaw (g, which);
        applyLayout (g, which);
        const auto& trims = presetTrims();                                       // the same loudness for every preset, at every point of the fire (tests/gen_trims.cpp)
        if (which >= 0 && which < (int) trims.size()) g.setTrim (trims[(size_t) which]);
        return ok;
    }
}
