#pragma once

// Presets written with names (a dial or a jack by its name, not its number): one for every module that plays on its own and shows what it does,
// then longer ones that use many modules. A preset is built in an empty graph; each makes sound without anything on the track.

#include "ConflagrationRack.h"
#include <cstring>

namespace cfl
{
    struct Pat
    {
        Graph& g; bool ok = true;
        explicit Pat (Graph& graph) : g (graph) {}
        int add (const char* type, float x, float y) { const int id = g.add (makeModule (type)); if (id < 0) { ok = false; return -1; } g.setPos (id, x, y); return id; }
        int dial (int id, const char* name)
        {
            if (g.get (id) == nullptr) { ok = false; return -1; }
            const auto pd = g.get (id)->params();
            for (size_t k = 0; k < pd.size(); ++k) if (std::strcmp (pd[k].id, name) == 0) return (int) k;
            ok = false; return -1;
        }
        void v (int id, const char* name, float value) { const int k = dial (id, name); if (k >= 0) g.get (id)->setParam (k, value); }
        void pick (int id, const char* name, int index)             // a row of choices: the number of the choice
        {
            const int k = dial (id, name); if (k < 0) return;
            g.get (id)->setParam (k, stepValue (index, std::max (1, g.get (id)->params()[(size_t) k].nNames)));
        }
        void text (int id, const char* t) { if (g.get (id) != nullptr) g.get (id)->setText (t); else ok = false; }
        // a cable from output `ap` of a to input `bp` of b; "dial:name" patches into a dial
        void f (int a, const char* ap, int b, const char* bp, float amount = 1.0f)
        {
            if (! g.valid (a) || ! g.valid (b)) { ok = false; return; }
            int fp = -1, tp = -1; const auto outs = g.outsOf (a);
            for (size_t i = 0; i < outs.size(); ++i) if (std::strcmp (outs[i].id, ap) == 0) fp = (int) i;
            if (std::strncmp (bp, "dial:", 5) == 0) { const int k = dial (b, bp + 5); if (k >= 0) tp = kParamBase + k; }
            else { const auto ins = g.insOf (b); for (size_t i = 0; i < ins.size(); ++i) if (std::strcmp (ins[i].id, bp) == 0) tp = (int) i; }
            if (fp < 0 || tp < 0 || ! g.connect (a, fp, b, tp).ok) { ok = false; return; }
            if (amount != 1.0f) g.setAmount (b, tp, amount);
        }
    };

    //==========================================================================
    struct Solo { const char* type; const char* name; const char* about; };
    inline const std::vector<Solo>& soloList()
    {
        static const std::vector<Solo> s =
        {
            { "siren",     "Solo Siren",     "A tone with its own VCA: a Candle plays notes, a slow Tide bends the pitch." },
            { "static",    "Solo Static",    "Noise from white to brown with crackle, swept by a Filter." },
            { "stair",     "Solo Stair",     "A tone that climbs forever." },
            { "relics",    "Solo Relics",    "Six macros and two buttons: they play a Siren and open a Filter by hand." },
            { "tide",      "Solo Tide",      "A slow wave that bends a Siren's pitch." },
            { "hound",     "Solo Hound",     "A Hound follows how loud a Siren is, and opens a Filter on a bed of noise." },
            { "bones",     "Solo Bones",     "Dice throw the pitches of a melody." },
            { "candle",    "Solo Candle",    "A clock that burns down: it plays a Siren and slowly dims a Filter." },
            { "morse",     "Solo Morse",     "A word sent as a gate and a pitch for each letter." },
            { "beads",     "Solo Beads",     "A rosary rhythm plays a Siren." },
            { "bell",      "Solo Bell",      "One pulse divided and multiplied: a slow low note, a fast high one." },
            { "runes",     "Solo Runes",     "Eight steps, four voices: a gate and a pitch for a Siren. Click the steps to write." },
            { "sigil",     "Solo Sigil",     "A drawn wave sweeps a Filter. Draw your own on the card." },
            { "ember",     "Solo Ember",     "An envelope shapes a Siren drone through a Shroud." },
            { "filter",    "Solo Filter",    "A saw through the Filter that a Tide opens and closes." },
            { "drive",     "Solo Drive",     "A voice pushed harder and softer by a Tide." },
            { "shroud",    "Solo Shroud",    "A VCA: a slow square wave opens and closes a drone." },
            { "vigil",     "Solo Vigil",     "A pad that ducks whenever a low pulse sounds." },
            { "offering",  "Solo Offering",  "Three Sirens mixed, a tithe sent to an Echo." },
            { "gathering", "Solo Gathering", "Four channels with balance, mixed in the Gathering." },
            { "altar",     "Solo Altar",     "An EQ with the lows lifted and the highs killed, then a compressor." },
            { "scythe",    "Solo Scythe",    "A compressor keyed by a low pulse: the pad pumps." },
            { "scorch",    "Solo Scorch",    "Three distortions: a Tide turns Character from soft clip to fold to RAT." },
            { "echo",      "Solo Echo",      "A voice through a tape echo." },
            { "reverb",    "Solo Reverb",    "A voice in a dark room." },
            { "pitch",     "Solo Pitch",     "A voice and its fifth above." },
            { "labyrinth", "Solo Labyrinth", "A voice through eight tangled lines: a Tide moves from echoes to a reverb." },
            { "mimic",     "Solo Mimic",     "A voice repeated in Zone C, with halo." },
            { "canticle",  "Solo Canticle",  "An echo that rises a fifth with every repeat." },
            { "crypt",     "Solo Crypt",     "A voice in a very large reverb, with a reversed tail." },
            { "sunder",    "Solo Sunder",    "The sound split in three: the lows are heated, the highs are echoed, the mids stay." },
            { "atten",     "Solo Atten",     "A tiny attenuator turns a Tide down to a gentle vibrato and a gentle resonance sweep." },
            { "invert",    "Solo Invert",    "One Tide sweeps a low-pass up while an Invert sweeps a high-pass the other way; one sound, panned apart." },
            { "nave",      "Solo Nave",      "Two drones and noise spread over a 7.1 room: put the track on 7.1. On stereo you hear the fold." },
        };
        return s;
    }

    inline bool loadSolo (Graph& g, int which)
    {
        Pat p (g);
        const std::string type = soloList()[(size_t) which].type;
        struct Voice { int si, cd; };
        // a voice that plays by itself: a Candle gates a Siren (its own VCA). wave: 0 sine, 1 triangle, 2 saw, 3 square, 4 pulse
        auto voice = [&] (float x, float y, int wave = 2, float pitch = 0.4f, float tempo = 0.45f, float level = 0.3f)
        {
            Voice v; v.si = p.add ("siren", x, y); v.cd = p.add ("candle", x, y + 330);
            p.pick (v.si, "wave", wave); p.v (v.si, "pitch", pitch); p.v (v.si, "level", level); p.v (v.si, "decay", 0.3f); p.v (v.si, "sustain", 0.6f);
            p.v (v.cd, "tempo", tempo); p.pick (v.cd, "follow", 1);
            p.f (v.cd, "tick", v.si, "gate");
            return v;
        };
        auto drone = [&] (float x, float y, int wave = 2, float pitch = 0.4f, float level = 0.25f) { const int si = p.add ("siren", x, y); p.pick (si, "wave", wave); p.v (si, "pitch", pitch); p.v (si, "level", level); return si; };
        const float X0 = 20, X1 = 270, X2 = 520, X3 = 770, X4 = 1020, X5 = 1270;
        // a slow wave for patching into dials (rate 0..1), and a tiny Atten to turn it down on the way
        auto lfo = [&] (float x, float y, float rate, int shape = 0) { const int t = p.add ("tide", x, y); p.v (t, "rate", rate); p.pick (t, "shape", shape); p.v (t, "depth", 1.0f); return t; };
        auto atten = [&] (float x, float y, float amount) { const int a = p.add ("atten", x, y); p.v (a, "amount", amount); return a; };

        if (type == "siren")
        {
            const auto v = voice (X0, 40, 3, 0.4f, 0.5f); const int ti = p.add ("tide", X1, 40), out = p.add ("out", X2, 40);
            p.v (ti, "rate", 0.3f); p.f (ti, "out", v.si, "pitch", 0.12f); p.f (v.si, "out", out, "in");
        }
        else if (type == "static")
        {
            const int st = p.add ("static", X0, 40), fl = p.add ("filter", X1, 40), ti = p.add ("tide", X1, 380), out = p.add ("out", X2, 40);
            p.v (st, "colour", 0.2f); p.v (st, "crackle", 0.4f); p.v (st, "level", 0.4f); p.v (fl, "cut", 0.4f); p.v (fl, "res", 0.5f); p.v (ti, "rate", 0.2f);
            p.f (st, "out", fl, "in"); p.f (ti, "out", fl, "cv"); p.f (fl, "out", out, "in");
            const int l2 = lfo (X0, 380, 0.12f, 4); p.f (l2, "out", st, "dial:crackle", 0.8f);
        }
        else if (type == "stair")
        {
            const int sa = p.add ("stair", X0, 40), out = p.add ("out", X1, 40); p.v (sa, "rate", 0.7f); p.f (sa, "out", out, "in");
        }
        else if (type == "relics")
        {
            const int re = p.add ("relics", X0, 40), si = drone (X1, 40, 2, 0.4f, 0.3f), fl = p.add ("filter", X2, 40), out = p.add ("out", X3, 40);
            p.v (re, "m1", 0.6f); p.v (re, "m2", 0.7f); p.pick (re, "light", 1);
            p.f (re, "m1", si, "pitch", 0.4f); p.f (re, "m2", fl, "cv"); p.f (re, "light", si, "gate"); p.f (si, "out", fl, "in"); p.f (fl, "out", out, "in");
            p.v (si, "level", 0.35f);
        }
        else if (type == "tide")
        {
            const int si = drone (X1, 40, 0, 0.45f, 0.35f), ti = p.add ("tide", X0, 40), out = p.add ("out", X2, 40);
            p.v (ti, "rate", 0.45f); p.pick (ti, "shape", 0); p.f (ti, "out", si, "pitch", 0.1f); p.f (si, "out", out, "in");
        }
        else if (type == "hound")
        {
            const auto v = voice (X0, 40, 3, 0.35f, 0.45f); const int ho = p.add ("hound", X1, 40), st = p.add ("static", X1, 380), fl = p.add ("filter", X2, 40), out = p.add ("out", X3, 40);
            p.v (st, "colour", 0.3f); p.v (st, "level", 0.4f); p.v (fl, "cut", 0.15f); p.v (fl, "res", 0.4f);
            p.f (v.si, "out", ho, "in"); p.f (ho, "level", fl, "cv"); p.f (st, "out", fl, "in"); p.f (fl, "out", out, "in");
        }
        else if (type == "bones")
        {
            const int bo = p.add ("bones", X0, 40), cd = p.add ("candle", X0, 380), si = p.add ("siren", X1, 40), out = p.add ("out", X2, 40);
            p.v (bo, "chaos", 0.5f); p.v (bo, "smooth", 0.1f); p.v (si, "level", 0.3f); p.v (si, "pitch", 0.35f); p.pick (si, "wave", 1); p.v (cd, "tempo", 0.5f); p.pick (cd, "follow", 1);
            p.f (cd, "tick", bo, "clock"); p.f (cd, "tick", si, "gate"); p.f (bo, "x", si, "pitch", 0.5f); p.f (si, "out", out, "in");
        }
        else if (type == "candle")
        {
            const auto v = voice (X0, 40, 2, 0.4f, 0.55f); const int fl = p.add ("filter", X1, 40), out = p.add ("out", X2, 40);
            p.v (v.cd, "burn", 0.9f); p.v (fl, "cut", 0.7f); p.v (fl, "res", 0.3f);
            p.f (v.si, "out", fl, "in"); p.f (v.cd, "flame", fl, "cv", 0.6f); p.f (fl, "out", out, "in");
        }
        else if (type == "morse")
        {
            const int mo = p.add ("morse", X0, 40), si = p.add ("siren", X1, 40), out = p.add ("out", X2, 40);
            p.text (mo, "CALLING ALL SOULS"); p.v (si, "level", 0.3f); p.pick (si, "wave", 3);
            p.f (mo, "gate", si, "gate"); p.f (mo, "pitch", si, "pitch", 0.4f); p.f (si, "out", out, "in");
        }
        else if (type == "beads")
        {
            const int be = p.add ("beads", X0, 40), si = p.add ("siren", X1, 40), out = p.add ("out", X2, 40);
            p.v (be, "beads", 0.6f); p.v (be, "prayers", 0.5f); p.v (si, "level", 0.3f); p.pick (si, "wave", 4); p.v (si, "pitch", 0.3f); p.v (si, "decay", 0.15f);
            p.f (be, "gate", si, "gate"); p.f (si, "out", out, "in");
        }
        else if (type == "bell")
        {
            const int cd = p.add ("candle", X0, 40), bl = p.add ("bell", X1, 40), lo = p.add ("siren", X2, 40), hi = p.add ("siren", X2, 380), mx = p.add ("offering", X3, 40), out = p.add ("out", X4, 40);
            p.v (cd, "tempo", 0.35f); p.pick (cd, "follow", 1); p.v (lo, "pitch", 0.2f); p.v (lo, "level", 0.35f); p.pick (lo, "wave", 1); p.v (hi, "pitch", 0.55f); p.v (hi, "level", 0.25f); p.pick (hi, "wave", 4); p.v (hi, "decay", 0.15f);
            p.f (cd, "tick", bl, "clock"); p.f (bl, "d4", lo, "gate"); p.f (bl, "m2", hi, "gate"); p.f (lo, "out", mx, "a"); p.f (hi, "out", mx, "b"); p.f (mx, "out", out, "in");
        }
        else if (type == "runes")
        {
            const int ru = p.add ("runes", X0, 40), si = p.add ("siren", X1, 40), out = p.add ("out", X2, 40);
            p.v (si, "level", 0.3f); p.pick (si, "wave", 2); p.v (si, "pitch", 0.25f); p.v (si, "decay", 0.25f);
            p.f (ru, "g1", si, "gate"); p.f (ru, "c1", si, "pitch", 0.5f); p.f (si, "out", out, "in");
        }
        else if (type == "sigil")
        {
            const int sg = p.add ("sigil", X0, 40), si = drone (X1, 40, 2, 0.35f, 0.3f), fl = p.add ("filter", X2, 40), out = p.add ("out", X3, 40);
            p.v (sg, "time", 0.4f); p.v (fl, "cut", 0.3f); p.v (fl, "res", 0.55f);
            p.f (sg, "curve", fl, "cv"); p.f (si, "out", fl, "in"); p.f (fl, "out", out, "in");
        }
        else if (type == "ember")
        {
            const int cd = p.add ("candle", X0, 40), em = p.add ("ember", X1, 40), si = drone (X2, 40, 2, 0.35f, 0.3f), sh = p.add ("shroud", X3, 40), out = p.add ("out", X4, 40);
            p.v (cd, "tempo", 0.4f); p.pick (cd, "follow", 1); p.v (em, "atkA", 0.15f); p.v (em, "decA", 0.45f);
            p.f (cd, "tick", em, "trigA"); p.f (em, "a", sh, "cv1"); p.f (si, "out", sh, "in1"); p.f (sh, "out1", out, "in");
        }
        else if (type == "filter")
        {
            const auto v = voice (X0, 40, 2, 0.3f, 0.45f, 0.35f); const int fl = p.add ("filter", X1, 40), ti = p.add ("tide", X1, 380), out = p.add ("out", X2, 40);
            p.v (fl, "cut", 0.4f); p.v (fl, "res", 0.6f); p.pick (fl, "type", 1); p.v (ti, "rate", 0.25f);
            p.f (v.si, "out", fl, "in"); p.f (ti, "out", fl, "cv"); p.f (fl, "out", out, "in");
            const int l2 = lfo (X2, 380, 0.17f), at = atten (X2, 560, 0.3f); p.f (l2, "out", at, "in"); p.f (at, "out", fl, "dial:res");
        }
        else if (type == "drive")
        {
            const auto v = voice (X0, 40, 1, 0.3f, 0.45f); const int dr = p.add ("drive", X1, 40), ti = p.add ("tide", X1, 380), out = p.add ("out", X2, 40);
            p.v (dr, "amt", 0.4f); p.v (ti, "rate", 0.3f); p.f (v.si, "out", dr, "in"); p.f (ti, "out", dr, "dial:amt", 0.4f); p.f (dr, "out", out, "in");
        }
        else if (type == "shroud")
        {
            const int si = drone (X0, 40, 2, 0.4f, 0.4f), ti = p.add ("tide", X1, 380), sh = p.add ("shroud", X1, 40), out = p.add ("out", X2, 40);
            p.v (ti, "rate", 0.55f); p.pick (ti, "shape", 3); p.v (ti, "depth", 1.0f);
            p.f (si, "out", sh, "in1"); p.f (ti, "out", sh, "cv1", 0.5f); p.f (sh, "out1", out, "in");
        }
        else if (type == "vigil")
        {
            const int pad = drone (X0, 40, 2, 0.4f, 0.3f), cd = p.add ("candle", X0, 380), key = p.add ("siren", X1, 380), vg = p.add ("vigil", X2, 40), out = p.add ("out", X3, 40);
            p.v (cd, "tempo", 0.4f); p.pick (cd, "follow", 1); p.pick (key, "wave", 0); p.v (key, "pitch", 0.1f); p.v (key, "level", 0.6f); p.v (key, "decay", 0.2f);
            p.v (vg, "thresh", 0.62f); p.v (vg, "hold", 0.06f); p.v (vg, "ghost", 0.05f);
            p.f (cd, "tick", key, "gate"); p.f (pad, "out", vg, "in"); p.f (key, "out", vg, "key"); p.f (vg, "out", out, "in");
            const int l = lfo (X1, 40, 0.1f), at = atten (X1, 200, 0.25f); p.f (l, "out", at, "in"); p.f (at, "out", vg, "dial:fade");
        }
        else if (type == "offering")
        {
            const auto v = voice (X0, 40, 2, 0.3f, 0.4f, 0.25f); const int s2 = drone (X0, 380, 1, 0.45f, 0.2f), s3 = drone (X0, 700, 0, 0.55f, 0.15f);
            const int mx = p.add ("offering", X1, 190), ec = p.add ("echo", X2, 380), fin = p.add ("offering", X3, 190), out = p.add ("out", X4, 190);
            p.v (mx, "tithe", 0.5f); p.v (ec, "mix", 1.0f); p.v (ec, "fb", 0.5f);
            p.f (v.si, "out", mx, "a"); p.f (s2, "out", mx, "b"); p.f (s3, "out", mx, "c"); p.f (mx, "out", fin, "a"); p.f (mx, "tithe", ec, "in"); p.f (ec, "out", fin, "b"); p.f (fin, "out", out, "in");
        }
        else if (type == "gathering")
        {
            const int a = drone (X0, 40, 2, 0.3f, 0.25f), b = drone (X0, 380, 3, 0.4f, 0.15f), c = drone (X0, 720, 1, 0.5f, 0.2f), ga = p.add ("gathering", X1, 190), out = p.add ("out", X2, 190);
            p.v (ga, "p1", 0.15f); p.v (ga, "p2", 0.85f); p.v (ga, "p3", 0.5f);
            p.f (a, "out", ga, "in1"); p.f (b, "out", ga, "in2"); p.f (c, "out", ga, "in3"); p.f (ga, "main", out, "in");
            const int l = lfo (X1, 560, 0.2f), iv = p.add ("invert", X2, 560); p.f (l, "out", ga, "dial:p1", 0.8f); p.f (l, "out", iv, "in"); p.f (iv, "out", ga, "dial:p2", 0.8f);
        }
        else if (type == "altar")
        {
            const auto v = voice (X0, 40, 2, 0.25f, 0.45f, 0.3f); const int st = p.add ("static", X0, 700), mx = p.add ("offering", X1, 190), al = p.add ("altar", X2, 40), out = p.add ("out", X3, 40);
            p.v (st, "level", 0.2f); p.v (al, "low", 0.7f); p.v (al, "high", 0.0f); p.v (al, "comp", 0.45f);
            p.f (v.si, "out", mx, "a"); p.f (st, "out", mx, "b"); p.f (mx, "out", al, "in"); p.f (al, "out", out, "in");
            const int l = lfo (X2, 380, 0.12f), at = atten (X2, 540, 0.4f); p.f (l, "out", at, "in"); p.f (at, "out", al, "dial:low");
        }
        else if (type == "scythe")
        {
            const int pad = drone (X0, 40, 2, 0.35f, 0.4f), cd = p.add ("candle", X0, 380), key = p.add ("siren", X1, 380), sy = p.add ("scythe", X2, 40), out = p.add ("out", X3, 40);
            p.v (cd, "tempo", 0.4f); p.pick (cd, "follow", 1); p.pick (key, "wave", 0); p.v (key, "pitch", 0.1f); p.v (key, "level", 0.6f); p.v (key, "decay", 0.2f);
            p.v (sy, "thresh", 0.5f); p.v (sy, "ratio", 0.7f); p.v (sy, "release", 0.45f);
            p.f (cd, "tick", key, "gate"); p.f (pad, "out", sy, "in"); p.f (key, "out", sy, "key"); p.f (sy, "out", out, "in");
            const int l = lfo (X1, 40, 0.1f), at = atten (X1, 200, 0.3f); p.f (l, "out", at, "in"); p.f (at, "out", sy, "dial:ratio");
        }
        else if (type == "scorch")
        {
            const auto v = voice (X0, 40, 0, 0.25f, 0.45f, 0.4f); const int sc = p.add ("scorch", X1, 40), ti = p.add ("tide", X1, 380), out = p.add ("out", X2, 40);
            p.v (sc, "drive", 0.55f); p.v (ti, "rate", 0.15f); p.pick (ti, "shape", 1);
            p.f (v.si, "out", sc, "in"); p.f (ti, "out", sc, "dial:char", 0.5f); p.f (sc, "out", out, "in");
        }
        else if (type == "echo")
        {
            const auto v = voice (X0, 40, 4, 0.4f, 0.4f); const int ec = p.add ("echo", X1, 40), out = p.add ("out", X2, 40);
            p.v (ec, "fb", 0.55f); p.v (ec, "wow", 0.4f); p.v (ec, "mix", 0.6f); p.f (v.si, "out", ec, "in"); p.f (ec, "out", out, "in");
            const int l = lfo (X1, 380, 0.15f), at = atten (X1, 540, 0.2f); p.f (l, "out", at, "in"); p.f (at, "out", ec, "dial:fb");
        }
        else if (type == "reverb")
        {
            const auto v = voice (X0, 40, 1, 0.4f, 0.35f); const int rv = p.add ("reverb", X1, 40), out = p.add ("out", X2, 40);
            p.v (rv, "size", 0.8f); p.v (rv, "decay", 0.7f); p.v (rv, "mix", 0.6f); p.f (v.si, "out", rv, "in"); p.f (rv, "out", out, "in");
            const int l = lfo (X1, 380, 0.1f), at = atten (X1, 540, 0.3f); p.f (l, "out", at, "in"); p.f (at, "out", rv, "dial:size");
        }
        else if (type == "pitch")
        {
            const auto v = voice (X0, 40, 2, 0.3f, 0.4f); const int pi = p.add ("pitch", X1, 40), out = p.add ("out", X2, 40);
            p.v (pi, "semi", 0.5f + 7.0f / 48.0f); p.v (pi, "mix", 0.5f); p.f (v.si, "out", pi, "in"); p.f (pi, "out", out, "in");
            const int l = lfo (X1, 380, 0.45f), at = atten (X1, 540, 0.05f); p.f (l, "out", at, "in"); p.f (at, "out", pi, "dial:semi");
        }
        else if (type == "labyrinth")
        {
            const auto v = voice (X0, 40, 3, 0.35f, 0.4f); const int la = p.add ("labyrinth", X1, 40), ti = p.add ("tide", X1, 420), out = p.add ("out", X2, 40);
            p.v (la, "mix", 0.6f); p.v (la, "size", 0.55f); p.v (ti, "rate", 0.1f); p.v (ti, "depth", 1.0f);
            p.f (v.si, "out", la, "in"); p.f (ti, "out", la, "dial:plexus", 0.5f); p.f (la, "out", out, "in");
        }
        else if (type == "mimic")
        {
            const auto v = voice (X0, 40, 4, 0.4f, 0.4f); const int mi = p.add ("mimic", X1, 40), out = p.add ("out", X2, 40);
            p.v (mi, "repeats", 0.6f); p.v (mi, "halo", 0.5f); p.v (mi, "mix", 0.7f); p.v (mi, "rate", 0.55f); p.f (v.si, "out", mi, "in"); p.f (mi, "out", out, "in");
            const int l = lfo (X1, 380, 0.12f), at = atten (X1, 540, 0.4f); p.f (l, "out", at, "in"); p.f (at, "out", mi, "dial:halo");
        }
        else if (type == "canticle")
        {
            const auto v = voice (X0, 40, 1, 0.4f, 0.4f); const int ca = p.add ("canticle", X1, 40), out = p.add ("out", X2, 40);
            p.v (ca, "pitch", 0.5f + 7.0f / 48.0f); p.v (ca, "fb", 0.6f); p.v (ca, "mix", 0.6f); p.v (ca, "time", 0.5f); p.f (v.si, "out", ca, "in"); p.f (ca, "out", out, "in");
            const int l = lfo (X1, 380, 0.1f), at = atten (X1, 540, 0.3f); p.f (l, "out", at, "in"); p.f (at, "out", ca, "dial:time");
        }
        else if (type == "crypt")
        {
            const auto v = voice (X0, 40, 1, 0.35f, 0.3f); const int cr = p.add ("crypt", X1, 40), out = p.add ("out", X2, 40);
            p.v (cr, "size", 0.8f); p.v (cr, "decay", 0.75f); p.v (cr, "rev", 0.5f); p.v (cr, "mix", 0.7f); p.f (v.si, "out", cr, "in"); p.f (cr, "out", out, "in");
            const int l = lfo (X1, 380, 0.08f), at = atten (X1, 540, 0.5f); p.f (l, "out", at, "in"); p.f (at, "out", cr, "dial:rev");
        }
        else if (type == "sunder")
        {
            const auto v = voice (X0, 40, 2, 0.25f, 0.45f, 0.3f); const int st = p.add ("static", X0, 700), mx0 = p.add ("offering", X1, 190), su = p.add ("sunder", X2, 190);
            const int dr = p.add ("drive", X3, 40), ec = p.add ("echo", X3, 380), mx = p.add ("offering", X4, 190), out = p.add ("out", X5, 190);
            p.v (st, "level", 0.15f); p.v (st, "colour", 0.1f); p.v (su, "lo", 0.4f); p.v (su, "hi", 0.5f); p.v (dr, "amt", 0.6f); p.v (ec, "mix", 0.7f); p.v (ec, "fb", 0.5f);
            p.f (v.si, "out", mx0, "a"); p.f (st, "out", mx0, "b"); p.f (mx0, "out", su, "in");
            p.f (su, "a", dr, "in"); p.f (su, "c", ec, "in"); p.f (dr, "out", mx, "a"); p.f (ec, "out", mx, "b"); p.f (su, "b", mx, "c"); p.f (mx, "out", out, "in");
            const int l = lfo (X2, 560, 0.1f), at = atten (X2, 720, 0.3f); p.f (l, "out", at, "in"); p.f (at, "out", su, "dial:lo");
        }
        else if (type == "nave")
        {
            const int d1 = drone (X0, 40, 2, 0.32f, 0.22f), d2 = drone (X0, 400, 0, 0.4f, 0.18f), st = p.add ("static", X0, 760), mx = p.add ("offering", X1, 190), nv = p.add ("nave", X2, 190);
            p.v (st, "level", 0.12f); p.v (st, "colour", 0.3f); p.v (nv, "spread", 0.8f); p.v (nv, "room", 0.6f); p.v (nv, "surround", 0.8f);
            p.f (d1, "out", mx, "a"); p.f (d2, "out", mx, "b"); p.f (st, "out", mx, "c"); p.f (mx, "out", nv, "in");
            const int l = lfo (X1, 560, 0.1f), at = atten (X1, 720, 0.4f); p.f (l, "out", at, "in"); p.f (at, "out", nv, "dial:depth");
        }
        else if (type == "atten")
        {
            const auto v = voice (X0, 40, 0, 0.4f, 0.4f, 0.35f); const int fl = p.add ("filter", X1, 40), out = p.add ("out", X2, 40), l = lfo (X0, 640, 0.3f);
            const int a1 = atten (X1, 400, 0.12f), a2 = atten (X1, 520, 0.25f);
            p.v (fl, "cut", 0.35f); p.v (fl, "res", 0.4f);
            p.f (v.si, "out", fl, "in"); p.f (fl, "out", out, "in"); p.f (l, "out", a1, "in"); p.f (a1, "out", v.si, "pitch"); p.f (l, "out", a2, "in"); p.f (a2, "out", fl, "dial:res");
        }
        else if (type == "invert")
        {
            const auto v = voice (X0, 40, 2, 0.3f, 0.4f, 0.3f); const int fa = p.add ("filter", X1, 40), fb = p.add ("filter", X1, 420), l = lfo (X0, 640, 0.15f), iv = p.add ("invert", X1, 640);
            const int ga = p.add ("gathering", X2, 190), out = p.add ("out", X3, 190);
            p.v (fa, "cut", 0.5f); p.v (fa, "res", 0.4f); p.v (fb, "cut", 0.5f); p.v (fb, "res", 0.4f); p.pick (fb, "mode", 1); p.v (ga, "p1", 0.1f); p.v (ga, "p2", 0.9f);
            p.f (v.si, "out", fa, "in"); p.f (v.si, "out", fb, "in"); p.f (l, "out", fa, "cv"); p.f (l, "out", iv, "in"); p.f (iv, "out", fb, "cv"); p.f (fa, "out", ga, "in1"); p.f (fb, "out", ga, "in2"); p.f (ga, "main", out, "in");
        }
        else p.ok = false;
        return p.ok;
    }

    //==========================================================================
    // longer ones, using many modules
    struct Creative { const char* name; const char* about; };
    inline const std::vector<Creative>& creativeList()
    {
        static const std::vector<Creative> s =
        {
            { "Clockwork Orchestra", "A Candle drives a Bell; the Bell clocks Runes. A lead, a bass and a pulse voice, mixed in a Gathering and thrown into a Crypt." },
            { "Drowned Bell",        "A Sigil bends a Siren's pitch, an Ember opens it, then Mimic and Crypt hold the tail for a very long time." },
            { "Glass Cathedral",     "Noise split by Sunder: the lows into a Labyrinth, the highs into a Canticle a fifth up, the mids dry, all in a Crypt." },
            { "Hex Drums",           "Beads and a Candle play a kick, a noise snare and a tick; Scorch, Altar and Scythe glue them." },
            { "Wasp Nest",           "Runes plays a fast square Siren through Scorch's wavefolder and a Labyrinth: a swarm." },
            { "Machine Choir",       "Three Sirens in a Gathering, Pitch voices on each, Morse spelling out the melody, a Crypt for the hall." },
            { "Tape Ghost",          "The track through a Canticle and a Mimic, with a Labyrinth behind and a Tide on the Plexus." },
            { "Breathing Machine",   "The track split into hits and body: the hits go to a Mimic, the body to a Crypt, a Hound drives Scorch, and Altar and Scythe finish." },
        };
        return s;
    }

    inline bool loadCreative2 (Graph& g, int which)
    {
        Pat p (g);
        const float X0 = 20, X1 = 270, X2 = 520, X3 = 770, X4 = 1020, X5 = 1270, X6 = 1520;
        switch (which)
        {
            case 0:     // Clockwork Orchestra
            {
                const int cd = p.add ("candle", X0, 40), bl = p.add ("bell", X1, 40), ru = p.add ("runes", X2, 40), lead = p.add ("siren", X3, 40), bass = p.add ("siren", X3, 380), pul = p.add ("siren", X3, 720);
                const int ga = p.add ("gathering", X4, 190), cr = p.add ("crypt", X5, 190), out = p.add ("out", X6, 190);
                p.v (cd, "tempo", 0.35f); p.pick (cd, "follow", 1); p.v (lead, "level", 0.25f); p.pick (lead, "wave", 2); p.v (lead, "pitch", 0.4f); p.v (lead, "decay", 0.25f);
                p.v (bass, "level", 0.35f); p.pick (bass, "wave", 1); p.v (bass, "pitch", 0.15f); p.v (pul, "level", 0.2f); p.pick (pul, "wave", 4); p.v (pul, "pitch", 0.55f); p.v (pul, "decay", 0.1f);
                p.v (ga, "p1", 0.3f); p.v (ga, "p2", 0.5f); p.v (ga, "p3", 0.75f); p.v (cr, "mix", 0.3f); p.v (cr, "decay", 0.6f);
                p.f (cd, "tick", bl, "clock"); p.f (bl, "m2", ru, "clock"); p.f (ru, "g1", lead, "gate"); p.f (ru, "c1", lead, "pitch", 0.5f); p.f (ru, "g2", bass, "gate"); p.f (ru, "c2", bass, "pitch", 0.5f);
                p.f (bl, "d2", pul, "gate"); p.f (lead, "out", ga, "in1"); p.f (bass, "out", ga, "in2"); p.f (pul, "out", ga, "in3"); p.f (ga, "main", cr, "in"); p.f (cr, "out", out, "in");
                const int t = p.add ("tide", X5, 560), at = p.add ("atten", X5, 760); p.v (t, "rate", 0.08f); p.f (t, "out", at, "in"); p.f (at, "out", cr, "dial:size", 0.6f);
                break;
            }
            case 1:     // Drowned Bell
            {
                const int sg = p.add ("sigil", X0, 40), cd = p.add ("candle", X0, 420), em = p.add ("ember", X1, 40), si = p.add ("siren", X2, 40), sh = p.add ("shroud", X3, 40), mi = p.add ("mimic", X4, 40), cr = p.add ("crypt", X5, 40), out = p.add ("out", X6, 40);
                p.v (sg, "time", 0.7f); p.v (cd, "tempo", 0.2f); p.pick (cd, "follow", 1); p.pick (si, "wave", 0); p.v (si, "pitch", 0.35f); p.v (si, "level", 0.45f);
                p.v (em, "atkA", 0.05f); p.v (em, "decA", 0.7f); p.v (mi, "zone", stepValue (3, 4)); p.v (mi, "repeats", 0.7f); p.v (mi, "halo", 0.6f); p.v (mi, "mix", 0.6f); p.v (cr, "size", 0.9f); p.v (cr, "decay", 0.85f); p.v (cr, "mix", 0.6f);
                p.f (cd, "tick", em, "trigA"); p.f (sg, "curve", si, "pitch", 0.15f); p.f (em, "a", sh, "cv1"); p.f (si, "out", sh, "in1"); p.f (sh, "out1", mi, "in"); p.f (mi, "out", cr, "in"); p.f (cr, "out", out, "in");
                const int at = p.add ("atten", X3, 380); p.v (at, "amount", 0.3f); p.f (sg, "curve", at, "in"); p.f (at, "out", mi, "dial:halo");
                break;
            }
            case 2:     // Glass Cathedral
            {
                const int st = p.add ("static", X0, 40), ti = p.add ("tide", X0, 380), su = p.add ("sunder", X1, 40), la = p.add ("labyrinth", X2, 40), ca = p.add ("canticle", X2, 380), mx = p.add ("offering", X3, 190), cr = p.add ("crypt", X4, 190), out = p.add ("out", X5, 190);
                p.v (st, "colour", 0.3f); p.v (st, "crackle", 0.3f); p.v (st, "level", 0.4f); p.v (ti, "rate", 0.08f); p.v (su, "lo", 0.35f); p.v (su, "hi", 0.6f);
                p.v (la, "mix", 1.0f); p.v (ca, "pitch", 0.5f + 7.0f / 48.0f); p.v (ca, "mix", 1.0f); p.v (ca, "fb", 0.6f); p.v (cr, "size", 0.85f); p.v (cr, "decay", 0.8f); p.v (cr, "mix", 0.55f);
                p.f (st, "out", su, "in"); p.f (ti, "out", su, "dial:lo", 0.4f); p.f (su, "a", la, "in"); p.f (su, "c", ca, "in"); p.f (la, "out", mx, "a"); p.f (ca, "out", mx, "b"); p.f (su, "b", mx, "c"); p.f (mx, "out", cr, "in"); p.f (cr, "out", out, "in");
                const int l = p.add ("tide", X0, 760), at = p.add ("atten", X1, 760), iv = p.add ("invert", X2, 760); p.v (l, "rate", 0.06f);
                p.f (l, "out", at, "in"); p.f (at, "out", la, "dial:size", 0.5f); p.f (l, "out", iv, "in"); p.f (iv, "out", cr, "dial:decay", 0.3f);
                break;
            }
            case 3:     // Hex Drums
            {
                const int cd = p.add ("candle", X0, 40), be = p.add ("beads", X1, 40), kick = p.add ("siren", X2, 40), em = p.add ("ember", X1, 400), st = p.add ("static", X2, 400), fl = p.add ("filter", X4, 400);
                const int ga = p.add ("gathering", X3, 40), sc = p.add ("scorch", X4, 40), al = p.add ("altar", X5, 40), sy = p.add ("scythe", X6, 40), out = p.add ("out", X6, 400);
                p.v (cd, "tempo", 0.5f); p.pick (cd, "follow", 1); p.v (be, "beads", 0.5f); p.v (be, "prayers", 0.45f); p.pick (kick, "wave", 0); p.v (kick, "pitch", 0.12f); p.v (kick, "level", 0.7f); p.v (kick, "decay", 0.2f);
                p.v (em, "atkA", 0.0f); p.v (em, "decA", 0.25f); p.v (st, "level", 0.5f); p.v (st, "colour", 0.2f); p.v (fl, "cut", 0.85f); p.pick (fl, "mode", 1); p.v (fl, "lpg", 0.8f); p.v (fl, "res", 0.2f);
                p.v (sc, "drive", 0.4f); p.v (sc, "char", 0.4f); p.v (sc, "mix", 0.5f); p.v (al, "low", 0.65f); p.v (al, "comp", 0.4f); p.v (sy, "thresh", 0.4f); p.v (sy, "ratio", 0.5f);
                p.f (cd, "tick", be, "clock"); p.f (be, "gate", kick, "gate"); p.f (be, "gate", em, "trigA"); p.f (em, "a", kick, "pitch", 0.6f); p.f (be, "miss", fl, "ping"); p.f (st, "out", fl, "in");
                p.f (kick, "out", ga, "in1"); p.f (fl, "out", ga, "in2"); p.f (ga, "main", sc, "in"); p.f (sc, "out", al, "in"); p.f (al, "out", sy, "in"); p.f (sy, "out", out, "in");
                const int tl = p.add ("tide", X1, 760), at = p.add ("atten", X2, 760); p.v (tl, "rate", 0.1f); p.f (tl, "out", at, "in"); p.f (at, "out", sc, "dial:char", 0.7f);
                break;
            }
            case 4:     // Wasp Nest
            {
                const int ru = p.add ("runes", X0, 40), si = p.add ("siren", X1, 40), sc = p.add ("scorch", X2, 40), la = p.add ("labyrinth", X3, 40), out = p.add ("out", X4, 40), ti = p.add ("tide", X2, 420);
                p.v (ru, "len", 0.45f); p.pick (ru, "rate", 3); p.pick (ru, "dir", 2); p.pick (si, "wave", 3); p.v (si, "pitch", 0.4f); p.v (si, "level", 0.25f); p.v (si, "decay", 0.1f);
                p.v (sc, "drive", 0.5f); p.v (sc, "char", 0.5f); p.v (la, "mix", 0.4f); p.v (la, "plexus", 0.85f); p.v (ti, "rate", 0.6f);
                p.f (ru, "g1", si, "gate"); p.f (ru, "c1", si, "pitch", 0.7f); p.f (si, "out", sc, "in"); p.f (ti, "out", sc, "dial:char", 0.5f); p.f (sc, "out", la, "in"); p.f (la, "out", out, "in");
                const int iv = p.add ("invert", X3, 420); p.f (ti, "out", iv, "in"); p.f (iv, "out", la, "dial:plexus", 0.5f);
                break;
            }
            case 5:     // Machine Choir
            {
                const int mo = p.add ("morse", X0, 40), a = p.add ("siren", X1, 40), b = p.add ("siren", X1, 380), c = p.add ("siren", X1, 720), pa = p.add ("pitch", X2, 380), pb = p.add ("pitch", X2, 720);
                const int ga = p.add ("gathering", X3, 380), cr = p.add ("crypt", X4, 380), out = p.add ("out", X5, 380);
                p.text (mo, "WE ARE MANY WE ARE ONE"); p.pick (mo, "rate", 1); p.pick (a, "wave", 1); p.pick (b, "wave", 1); p.pick (c, "wave", 1); p.v (a, "level", 0.3f); p.v (b, "level", 0.3f); p.v (c, "level", 0.3f); p.v (a, "pitch", 0.35f); p.v (b, "pitch", 0.35f); p.v (c, "pitch", 0.35f);
                p.v (pa, "semi", 0.5f + 4.0f / 48.0f); p.v (pb, "semi", 0.5f + 7.0f / 48.0f); p.v (ga, "p1", 0.35f); p.v (ga, "p2", 0.5f); p.v (ga, "p3", 0.65f); p.v (cr, "mix", 0.4f);
                p.f (mo, "gate", a, "gate"); p.f (mo, "pitch", a, "pitch", 0.3f); p.f (mo, "gate", b, "gate"); p.f (mo, "pitch", b, "pitch", 0.3f); p.f (mo, "gate", c, "gate"); p.f (mo, "pitch", c, "pitch", 0.3f);
                p.f (b, "out", pa, "in"); p.f (c, "out", pb, "in"); p.f (a, "out", ga, "in1"); p.f (pa, "out", ga, "in2"); p.f (pb, "out", ga, "in3"); p.f (ga, "main", cr, "in"); p.f (cr, "out", out, "in");
                const int t = p.add ("tide", X3, 760), at = p.add ("atten", X4, 760); p.v (t, "rate", 0.07f); p.f (t, "out", at, "in"); p.f (at, "out", cr, "dial:mix", 0.4f);
                break;
            }
            case 6:     // Tape Ghost
            {
                const int in = p.add ("input", X0, 40), ca = p.add ("canticle", X1, 40), mi = p.add ("mimic", X2, 40), la = p.add ("labyrinth", X3, 40), out = p.add ("out", X4, 40), ti = p.add ("tide", X3, 420);
                p.v (ca, "time", 0.55f); p.v (ca, "fb", 0.5f); p.v (ca, "pitch", 0.5f + 5.0f / 48.0f); p.v (ca, "mix", 0.4f); p.v (mi, "zone", stepValue (2, 4)); p.v (mi, "repeats", 0.5f); p.v (mi, "halo", 0.5f); p.v (mi, "mix", 0.4f);
                p.v (la, "mix", 0.4f); p.v (ti, "rate", 0.07f);
                p.f (in, "out", ca, "in"); p.f (ca, "out", mi, "in"); p.f (mi, "out", la, "in"); p.f (ti, "out", la, "dial:plexus", 0.5f); p.f (la, "out", out, "in");
                const int t2 = p.add ("tide", X1, 420), iv = p.add ("invert", X2, 420); p.v (t2, "rate", 0.05f); p.f (t2, "out", ca, "dial:time", 0.15f); p.f (t2, "out", iv, "in"); p.f (iv, "out", mi, "dial:color", 0.3f);
                break;
            }
            default:    // Breathing Machine
            {
                const int in = p.add ("input", X0, 190), su = p.add ("sunder", X1, 190), mi = p.add ("mimic", X2, 40), cr = p.add ("crypt", X2, 380), mx = p.add ("offering", X3, 190), ho = p.add ("hound", X1, 560);
                const int sc = p.add ("scorch", X4, 190), al = p.add ("altar", X5, 190), sy = p.add ("scythe", X6, 190), out = p.add ("out", X6, 560);
                p.pick (su, "mode", 1); p.v (mi, "repeats", 0.5f); p.v (mi, "mix", 0.6f); p.v (cr, "mix", 0.5f); p.v (cr, "decay", 0.6f); p.v (sc, "drive", 0.3f); p.v (al, "comp", 0.3f); p.v (sy, "thresh", 0.4f); p.v (sy, "ratio", 0.4f);
                p.f (in, "out", su, "in"); p.f (su, "a", mi, "in"); p.f (su, "b", cr, "in"); p.f (mi, "out", mx, "a"); p.f (cr, "out", mx, "b"); p.f (in, "out", ho, "in"); p.f (ho, "level", sc, "dial:drive", 0.5f);
                p.f (ho, "level", mi, "dial:mix", 0.4f);
                p.f (mx, "out", sc, "in"); p.f (sc, "out", al, "in"); p.f (al, "out", sy, "in"); p.f (sy, "out", out, "in");
                break;
            }
        }
        return p.ok;
    }
}
