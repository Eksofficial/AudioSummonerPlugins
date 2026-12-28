#pragma once

// The second book of patches made to burn: voices, drums, bass, guitars and synths, pads, impacts and whole mixes. The rules are those of ConflagrationBurns.h:
// each works on the sound of the track, is usable at rest, and its first card changes the sound at once. Repeats that keep time follow the host's
// tempo through a Candle, which the fire never touches. Included by ConflagrationBurns.h.

#include "ConflagrationPresets.h"

namespace cfl
{
    struct Burn { const char* name; const char* about; };
    // the menu's group of every patch made to burn, in the order of burnList(): V voices, D drums and hits, I bass and instruments, P pads and textures, X loops and mixes
    inline constexpr const char* kBurnGroups = "XDPDP" "VVVV" "DDDD" "IIIII" "PPP" "D" "XXX";
    inline const std::vector<Burn>& burnList2()
    {
        static const std::vector<Burn> s =
        {
            // voices
            { "Burning Litany",     "For voices: the throat closes into a vowel, the words distort, and a backwards room breathes them in." },
            { "Radio Martyr",       "For voices: a clean voice shrinks to a small radio, breaks up, and its last words repeat in time with your song." },
            { "Possession",         "For voices: a second voice an octave down steps out from under the first, then falls lower with every echo." },
            { "Ash Whisper",        "For breaths and whispers: the body burns away, and only air is left, turning in a cloud of repeats." },
            // drums
            { "Powder Keg",         "For drums: the hits go through distortion and the body through short echoes, and both blow up at the end." },
            { "Hammer and Embers",  "For drums: the loop breaks up and is crushed flat, then sixteenth notes pile up in time with your song like a drum roll." },
            { "Chain Gang",         "For drums and percussion: a tuned metal pipe rings along with every hit, until the whole kit is chains." },
            { "Sparks off the Anvil", "For drums and metal: the lows stay heavy while the highs fly off, an octave up at a time." },
            // bass
            { "Coal Seam",          "For bass: the lows stay clean and in the middle, and everything over them growls, tears and spreads." },
            // guitars and synths
            { "Amp on Fire",        "For guitars and keys: a warm amp is pushed until it screams, then the stage and the hall catch too." },
            { "Molten Strings",     "For strings and plucks: a tuned comb melts the notes into each other, with an octave under them." },
            { "Wick and Wire",      "For arps and sequences: echoes in dotted time climb in octaves, then blur into a bright tangle." },
            { "Organ of Hell",      "For chords and synths: slow vowels move through the chord, the pipes start to roar, and the church answers." },
            // pads
            { "Slow Cremation",     "For pads: a warm, dark filter opens slowly, and one room after another lights up behind it." },
            { "Pilgrim's Torch",    "For held chords: a rhythm in time with your song flickers in the filter, brighter and wilder as it burns." },
            { "Melting Windows",    "For pads and bells: a glassy octave over the chord starts to drip and turns backwards." },
            // impacts and effects
            { "Meteor",             "For impacts and whooshes: an octave falls in under the hit, the ground tears open, and the crater rings on." },
            // whole mixes
            { "Scorched Earth",     "For a whole mix: the bass drains away and the rest washes into a hall. When the fire drops, everything slams back." },
            { "Burn the Bridge",    "For a whole mix: the song sinks behind a door, its last beats caught in an echo in time. Made for the end of a section." },
            { "Final Judgement",    "For a whole mix: it swells at both ends, pumps harder and harder, starts to distort, and ends in a cathedral." },
        };
        return s;
    }

    inline bool loadBurn2 (Graph& g, int which)
    {
        Pat p (g);
        auto X = [] (int col) { return 20.0f + 250.0f * (float) col; };
        auto hot = [&] (int id, const char* dial, float to) { const int k = p.dial (id, dial); if (k >= 0) g.setHotPlace (id, k, to); };
        using Dials = std::initializer_list<std::pair<const char*, float>>;
        auto card = [&] (const char* type, int col, float y, Dials d) { const int id = p.add (type, X (col), y); for (const auto& q : d) p.v (id, q.first, q.second); return id; };
        auto chain = [&] (std::initializer_list<int> ids) { int last = -1; for (int id : ids) { if (last >= 0) p.f (last, "out", id, "in"); last = id; } };
        auto candle = [&] (int col, int perBeat) { const int id = card ("candle", col, 400, { { "tempo", 0.5f }, { "beat", (perBeat == 1 ? 0.1f : perBeat == 2 ? 0.3f : 0.6f) } }); p.pick (id, "follow", 1); g.setFireproof (id, true); return id; };
        auto ratio = [] (int i) { return ((float) i + 0.5f) / 9.0f; };        // Mimic's and Canticle's time on a clock: 1/4, 1/3, 1/2, 2/3, 1, 1.5, 2, 3, 4 ticks
        auto semis = [] (float s) { return 0.5f + s / 48.0f; };
        const int in = p.add ("input", X (0), 40);
        switch (which)
        {
            case 0:     // Burning Litany
            {
                const int mx = card ("offering", 2, 40, { { "a", 0.75f }, { "b", 0.15f } }), fo = card ("filter", 1, 380, { { "cut", 0.35f }, { "res", 0.80f } }), ti = card ("tide", 0, 380, { { "rate", 0.35f }, { "depth", 0.40f }, { "wander", 0.5f } });
                const int dr = card ("drive", 3, 40, { { "amt", 0.08f } }), mi = card ("mimic", 4, 40, { { "rate", 0.35f }, { "repeats", 0.25f }, { "mix", 0.12f }, { "halo", 0.2f } }), cr = card ("crypt", 5, 40, { { "size", 0.45f }, { "decay", 0.35f }, { "rev", 0.0f }, { "mix", 0.14f } }), out = p.add ("out", X (6), 40);
                p.pick (fo, "type", 3); g.setFireproof (fo, true); g.setFireproof (ti, true);
                p.f (in, "out", mx, "a"); p.f (in, "out", fo, "in"); p.f (ti, "out", fo, "cv", 0.5f); p.f (fo, "out", mx, "b"); chain ({ mx, dr, mi, cr, out });
                hot (mx, "a", 0.0f); hot (mx, "b", 1.0f); hot (dr, "amt", 0.92f); hot (cr, "rev", 0.85f); hot (cr, "mix", 0.70f);
                break;
            }
            case 1:     // Radio Martyr
            {
                const int cd = candle (3, 2), hp = card ("filter", 1, 40, { { "cut", 0.05f }, { "res", 0.12f } }), sc = card ("scorch", 2, 40, { { "drive", 0.10f }, { "mix", 0.30f } }), al = card ("altar", 3, 40, { { "comp", 0.30f }, { "mid", 0.55f } });
                const int ca = card ("canticle", 4, 40, { { "time", ratio (5) }, { "fb", 0.30f }, { "mix", 0.10f }, { "tone", 0.55f } }), rv = card ("reverb", 5, 40, { { "size", 0.35f }, { "decay", 0.30f }, { "mix", 0.10f } }), out = p.add ("out", X (6), 40);
                p.pick (hp, "mode", 1); chain ({ in, hp, sc, al, ca, rv, out }); p.f (cd, "tick", ca, "clock");
                hot (hp, "cut", 0.46f); hot (hp, "res", 0.42f); hot (hp, "drive", 0.35f); hot (sc, "drive", 0.72f); hot (al, "high", 0.25f); hot (al, "low", 0.35f); hot (al, "mid", 0.85f); hot (rv, "mix", 0.55f);
                break;
            }
            case 2:     // Possession
            {
                const int lo = card ("pitch", 1, 380, { { "semi", semis (-12) }, { "formant", 0.40f }, { "mix", 1.0f } }), mx = card ("offering", 2, 40, { { "a", 0.80f }, { "b", 0.12f } }), sc = card ("scorch", 3, 40, { { "drive", 0.12f }, { "mix", 0.30f } });
                const int ca = card ("canticle", 4, 40, { { "time", 0.70f }, { "fb", 0.30f }, { "pitch", semis (-5) }, { "mix", 0.08f }, { "tone", 0.50f } }), hp = card ("filter", 5, 40, { { "cut", 0.05f }, { "res", 0.05f } }), la = card ("labyrinth", 6, 40, { { "plexus", 0.45f }, { "decay", 0.40f }, { "color", 0.42f }, { "mix", 0.14f } }), out = p.add ("out", X (7), 40);
                p.pick (hp, "mode", 1); g.setFireproof (hp, true); p.f (in, "out", mx, "a"); p.f (in, "out", lo, "in"); p.f (lo, "out", mx, "b"); chain ({ mx, sc, ca, hp, la, out }); g.setFireproof (lo, true);
                hot (mx, "a", 0.35f); hot (mx, "b", 1.0f); hot (sc, "drive", 0.88f); hot (sc, "mix", 1.0f); hot (ca, "fb", 0.50f); hot (ca, "mix", 0.55f); hot (la, "decay", 0.75f);
                break;
            }
            case 3:     // Ash Whisper
            {
                const int hp = card ("filter", 1, 40, { { "cut", 0.08f }, { "res", 0.15f } }), al = card ("altar", 2, 40, { { "high", 0.55f }, { "comp", 0.35f } }), mi = card ("mimic", 3, 40, { { "zone", 0.40f }, { "rate", 0.75f }, { "skew", 0.60f }, { "repeats", 0.35f }, { "halo", 0.40f }, { "mix", 0.16f } });
                const int la = card ("labyrinth", 4, 40, { { "plexus", 0.60f }, { "decay", 0.45f }, { "color", 0.65f }, { "mix", 0.16f } }), cr = card ("crypt", 5, 40, { { "size", 0.60f }, { "decay", 0.45f }, { "tilt", 0.65f }, { "mix", 0.16f } }), out = p.add ("out", X (6), 40);
                p.pick (hp, "mode", 1); chain ({ in, hp, al, mi, la, cr, out });
                hot (hp, "cut", 0.62f); hot (hp, "res", 0.35f); hot (hp, "drive", 0.45f); hot (al, "high", 0.70f); hot (al, "low", 0.35f); hot (cr, "rev", 0.60f);
                break;
            }
            case 4:     // Powder Keg
            {
                const int al = card ("altar", 1, 40, { { "comp", 0.20f } }), su = p.add ("sunder", X (2), 40), sc = card ("scorch", 3, 40, { { "drive", 0.20f }, { "mix", 0.45f } }), ec = card ("echo", 3, 420, { { "time", 0.30f }, { "fb", 0.25f }, { "mix", 0.12f } });
                const int mx = p.add ("offering", X (4), 40), rv = card ("reverb", 5, 40, { { "size", 0.30f }, { "decay", 0.25f }, { "mix", 0.10f } }), sy = card ("scythe", 6, 40, { { "thresh", 0.55f }, { "ratio", 0.30f }, { "attack", 0.40f }, { "release", 0.30f } }), out = p.add ("out", X (7), 40);
                p.pick (su, "mode", 1); chain ({ in, al, su }); p.f (su, "a", sc, "in"); p.f (su, "b", ec, "in"); p.f (sc, "out", mx, "a"); p.f (ec, "out", mx, "b"); chain ({ mx, rv, sy, out });
                hot (al, "high", 0.88f); hot (al, "low", 0.75f); hot (al, "mid", 0.25f); hot (sy, "warm", 0.75f); hot (rv, "decay", 0.70f); hot (rv, "mix", 0.55f);
                break;
            }
            case 5:     // Hammer and Embers
            {
                const int cd = candle (3, 4), sy = card ("scythe", 2, 40, { { "thresh", 0.50f }, { "ratio", 0.30f }, { "attack", 0.30f }, { "release", 0.25f } }), dr = card ("drive", 1, 40, { { "amt", 0.02f } }), mi = card ("mimic", 4, 40, { { "rate", ratio (4) }, { "repeats", 0.20f }, { "mix", 0.10f }, { "color", 0.55f } });
                const int fl = card ("filter", 5, 40, { { "cut", 0.03f }, { "res", 0.12f } }), cr = card ("crypt", 6, 40, { { "size", 0.35f }, { "decay", 0.25f }, { "mix", 0.10f } }), out = p.add ("out", X (7), 40);
                p.pick (fl, "mode", 1); chain ({ in, dr, sy, mi, fl, cr, out }); p.f (cd, "tick", mi, "clock");
                hot (sy, "thresh", 0.05f); hot (sy, "warm", 0.75f); hot (dr, "amt", 1.0f); hot (mi, "repeats", 0.88f); hot (mi, "mix", 0.85f); hot (fl, "cut", 0.42f); hot (fl, "res", 0.45f); hot (fl, "drive", 0.30f); hot (cr, "decay", 0.65f); hot (cr, "mix", 0.55f);
                break;
            }
            case 6:     // Chain Gang
            {
                const int co = card ("filter", 1, 380, { { "cut", 0.22f }, { "res", 0.65f } }), mx = card ("offering", 2, 40, { { "a", 0.80f }, { "b", 0.10f } }), sc = card ("scorch", 3, 40, { { "drive", 0.12f }, { "mix", 0.35f } }), la = card ("labyrinth", 4, 40, { { "plexus", 0.40f }, { "size", 0.18f }, { "decay", 0.35f }, { "mix", 0.14f } });
                const int mi = card ("mimic", 5, 40, { { "zone", 0.40f }, { "rate", 0.60f }, { "repeats", 0.35f }, { "mix", 0.12f } }), al = card ("altar", 6, 40, { { "comp", 0.20f } }), out = p.add ("out", X (7), 40);
                p.pick (co, "type", 2); g.setFireproof (co, true); p.f (in, "out", mx, "a"); p.f (in, "out", co, "in"); p.f (co, "out", mx, "b"); chain ({ mx, sc, la, mi, al, out });
                hot (mx, "a", 0.30f); hot (mx, "b", 1.0f); hot (sc, "drive", 0.75f); hot (al, "low", 0.42f);
                break;
            }
            case 7:     // Sparks off the Anvil
            {
                const int al = card ("altar", 1, 40, { { "comp", 0.20f } }), su = card ("sunder", 2, 40, { { "lo", 0.65f }, { "hi", 1.0f } }), dr = card ("drive", 3, 40, { { "amt", 0.10f } }), ca = card ("canticle", 3, 420, { { "time", 0.50f }, { "fb", 0.30f }, { "pitch", semis (12) }, { "mix", 0.14f }, { "tone", 0.95f } });
                const int mx = card ("offering", 4, 40, { { "a", 0.75f }, { "b", 0.75f }, { "c", 0.75f } }), la = card ("labyrinth", 5, 40, { { "plexus", 0.50f }, { "size", 0.30f }, { "decay", 0.35f }, { "color", 0.65f }, { "mix", 0.12f } }), out = p.add ("out", X (6), 40);
                chain ({ in, al, su }); p.f (su, "a", dr, "in"); p.f (su, "b", ca, "in"); p.f (su, "c", mx, "c"); p.f (dr, "out", mx, "a"); p.f (ca, "out", mx, "b"); chain ({ mx, la, out });
                hot (al, "high", 0.92f); hot (al, "mid", 0.30f); hot (dr, "amt", 0.60f); hot (ca, "fb", 0.78f); hot (ca, "mix", 0.90f); hot (mx, "a", 0.45f); hot (mx, "b", 1.0f); hot (la, "mix", 0.65f);
                break;
            }
            case 8:     // Coal Seam
            {
                const int su = card ("sunder", 1, 40, { { "lo", 0.42f }, { "hi", 1.0f } }), fl = card ("filter", 2, 40, { { "cut", 0.42f }, { "res", 0.30f } }), ti = card ("tide", 1, 420, { { "rate", 0.45f }, { "depth", 0.40f } }), sc = card ("scorch", 3, 40, { { "drive", 0.20f }, { "mix", 0.50f } });
                const int mi = card ("mimic", 4, 40, { { "zone", 0.40f }, { "rate", 0.45f }, { "skew", 0.62f }, { "repeats", 0.20f }, { "mix", 0.14f } }), mx = card ("offering", 5, 40, { { "b", 0.55f }, { "c", 0.40f } }), cr = card ("crypt", 4, 420, { { "size", 0.35f }, { "decay", 0.30f }, { "mix", 0.10f } }), out = p.add ("out", X (6), 40);
                p.f (in, "out", su, "in"); p.f (su, "a", mx, "a"); p.f (su, "b", fl, "in"); p.f (su, "c", mx, "c"); p.f (ti, "out", fl, "cv", 0.35f); chain ({ fl, sc, mi, cr }); p.f (cr, "out", mx, "b"); chain ({ mx, out });
                g.setFireproof (ti, true); g.setFireproof (mx, true);
                hot (fl, "cut", 0.72f); hot (fl, "res", 0.75f); hot (fl, "drive", 0.90f); hot (cr, "decay", 0.65f); hot (cr, "mix", 0.60f);
                break;
            }
            case 9:     // Amp on Fire
            {
                const int dr = card ("drive", 1, 40, { { "amt", 0.18f } }), al = card ("altar", 2, 40, { { "comp", 0.30f }, { "mid", 0.58f }, { "low", 0.55f } }), sc = card ("scorch", 3, 40, { { "drive", 0.15f }, { "mix", 0.30f }, { "filter", 0.40f } });
                const int ec = card ("echo", 4, 40, { { "time", 0.60f }, { "fb", 0.28f }, { "mix", 0.12f }, { "wow", 0.15f } }), rv = card ("reverb", 5, 40, { { "size", 0.55f }, { "decay", 0.40f }, { "mix", 0.14f } }), out = p.add ("out", X (6), 40);
                chain ({ in, dr, al, sc, ec, rv, out }); hot (al, "mid", 0.75f);
                break;
            }
            case 10:    // Molten Strings
            {
                const int co = card ("filter", 1, 40, { { "cut", 0.20f }, { "res", 0.08f } }), lo = card ("pitch", 1, 420, { { "semi", semis (-12) }, { "mix", 1.0f } }), mx = card ("offering", 2, 40, { { "a", 0.80f }, { "b", 0.12f } }), dr = card ("drive", 3, 40, { { "amt", 0.10f } });
                const int mi = card ("mimic", 4, 40, { { "zone", 0.40f }, { "rate", 0.85f }, { "skew", 0.56f }, { "repeats", 0.30f }, { "halo", 0.30f }, { "mix", 0.14f } }), cr = card ("crypt", 5, 40, { { "size", 0.60f }, { "decay", 0.45f }, { "mod", 0.35f }, { "mix", 0.18f } }), out = p.add ("out", X (6), 40);
                p.pick (co, "type", 2); g.setFireproof (lo, true); p.f (in, "out", co, "in"); p.f (in, "out", lo, "in"); p.f (co, "out", mx, "a"); p.f (lo, "out", mx, "b"); chain ({ mx, dr, mi, cr, out });
                hot (co, "cut", 0.20f); hot (co, "res", 0.94f); hot (co, "drive", 0.55f); hot (mx, "b", 0.85f); hot (dr, "amt", 0.65f);
                break;
            }
            case 11:    // Wick and Wire
            {
                const int cd = candle (2, 2), fl = card ("filter", 1, 40, { { "cut", 0.55f }, { "res", 0.35f } }), sc = card ("scorch", 2, 40, { { "drive", 0.10f }, { "mix", 0.30f } }), ca = card ("canticle", 3, 40, { { "time", ratio (5) }, { "fb", 0.35f }, { "pitch", semis (12) }, { "mix", 0.12f } });
                const int mi = card ("mimic", 4, 40, { { "rate", ratio (4) }, { "repeats", 0.30f }, { "mix", 0.12f } }), la = card ("labyrinth", 5, 40, { { "plexus", 0.60f }, { "decay", 0.45f }, { "color", 0.60f }, { "mix", 0.14f } }), out = p.add ("out", X (6), 40);
                chain ({ in, fl, sc, ca, mi, la, out }); p.f (cd, "tick", ca, "clock"); p.f (cd, "tick", mi, "clock");
                hot (fl, "cut", 0.88f); hot (fl, "res", 0.85f); hot (fl, "drive", 0.55f); hot (sc, "drive", 0.65f);
                break;
            }
            case 12:    // Organ of Hell
            {
                const int fo = card ("filter", 1, 380, { { "cut", 0.40f }, { "res", 0.85f } }), si = card ("sigil", 0, 400, { { "time", 0.72f }, { "smooth", 0.60f }, { "scale", 0.70f } }), mx = card ("offering", 2, 40, { { "a", 0.70f }, { "b", 0.25f } }), dr = card ("drive", 3, 40, { { "amt", 0.15f } });
                const int al = card ("altar", 4, 40, { { "comp", 0.25f }, { "low", 0.55f } }), la = card ("labyrinth", 5, 40, { { "plexus", 0.55f }, { "size", 0.60f }, { "decay", 0.45f }, { "mix", 0.16f } }), rv = card ("reverb", 6, 40, { { "size", 0.80f }, { "decay", 0.60f }, { "mix", 0.18f } }), out = p.add ("out", X (7), 40);
                p.pick (fo, "type", 3); g.setFireproof (fo, true); g.setFireproof (si, true); p.f (in, "out", mx, "a"); p.f (in, "out", fo, "in"); p.f (si, "curve", fo, "cv", 0.5f); p.f (fo, "out", mx, "b"); chain ({ mx, dr, al, la, rv, out });
                hot (mx, "a", 0.05f); hot (mx, "b", 1.0f); hot (dr, "amt", 0.85f);
                break;
            }
            case 13:    // Slow Cremation
            {
                const int fl = card ("filter", 1, 40, { { "cut", 0.45f }, { "res", 0.20f } }), ti = card ("tide", 0, 380, { { "rate", 0.12f }, { "depth", 0.50f }, { "wander", 0.30f } }), dr = card ("drive", 2, 40, { { "amt", 0.10f } }), ec = card ("echo", 3, 40, { { "time", 0.75f }, { "fb", 0.35f }, { "wow", 0.30f }, { "mix", 0.16f } });
                const int la = card ("labyrinth", 4, 40, { { "plexus", 0.65f }, { "size", 0.65f }, { "decay", 0.50f }, { "mix", 0.18f } }), cr = card ("crypt", 5, 40, { { "size", 0.75f }, { "decay", 0.55f }, { "mod", 0.40f }, { "mix", 0.22f } }), out = p.add ("out", X (6), 40);
                p.pick (fl, "type", 1); g.setFireproof (ti, true); chain ({ in, fl, dr, ec, la, cr, out }); p.f (ti, "out", fl, "cv", 0.4f);
                hot (fl, "cut", 0.88f); hot (fl, "res", 0.55f); hot (fl, "drive", 0.55f); hot (dr, "amt", 0.60f);
                break;
            }
            case 14:    // Pilgrim's Torch
            {
                const int be = card ("beads", 0, 380, { { "beads", 0.43f }, { "prayers", 0.40f } }), fl = card ("filter", 1, 40, { { "cut", 0.40f }, { "res", 0.30f } }), sh = card ("shroud", 2, 40, { { "level", 0.8f } }), sc = card ("scorch", 3, 40, { { "drive", 0.12f }, { "mix", 0.35f } });
                const int cd = candle (3, 2), ca = card ("canticle", 4, 40, { { "time", ratio (5) }, { "fb", 0.35f }, { "mix", 0.14f } }), rv = card ("reverb", 5, 40, { { "size", 0.60f }, { "decay", 0.45f }, { "mix", 0.16f } }), out = p.add ("out", X (6), 40);
                p.pick (be, "rate", 2); g.setFireproof (be, true); chain ({ in, fl }); p.f (be, "gate", fl, "cv", 0.55f); p.f (fl, "out", sh, "in1"); p.f (sh, "out1", sc, "in"); chain ({ sc, ca, rv, out }); p.f (cd, "tick", ca, "clock");
                hot (fl, "cut", 0.70f); hot (fl, "res", 0.88f); hot (fl, "drive", 0.60f); hot (sh, "gain", 0.55f);
                break;
            }
            case 15:    // Melting Windows
            {
                const int up = card ("pitch", 1, 380, { { "semi", semis (12) }, { "mix", 1.0f } }), mx = card ("offering", 2, 40, { { "a", 0.75f }, { "b", 0.15f } }), al = card ("altar", 3, 40, { { "high", 0.55f }, { "comp", 0.20f } }), mi = card ("mimic", 4, 40, { { "rate", 0.60f }, { "skew", 0.55f }, { "repeats", 0.35f }, { "mix", 0.16f } });
                const int ca = card ("canticle", 5, 40, { { "time", 0.80f }, { "fb", 0.30f }, { "pitch", semis (-12) }, { "mix", 0.10f } }), cr = card ("crypt", 6, 40, { { "size", 0.70f }, { "decay", 0.50f }, { "mod", 0.45f }, { "mix", 0.18f } }), out = p.add ("out", X (7), 40);
                p.pick (mi, "flip", 1); g.setFireproof (up, true); p.f (in, "out", mx, "a"); p.f (in, "out", up, "in"); p.f (up, "out", mx, "b"); chain ({ mx, al, mi, ca, cr, out });
                hot (mx, "a", 0.40f); hot (mx, "b", 1.0f); hot (al, "high", 0.72f); hot (cr, "mod", 0.90f);
                break;
            }
            case 16:    // Meteor
            {
                const int lo = card ("pitch", 1, 380, { { "semi", semis (-12) }, { "mix", 1.0f } }), mx = card ("offering", 2, 40, { { "a", 0.80f }, { "b", 0.15f } }), sc = card ("scorch", 3, 40, { { "drive", 0.18f }, { "mix", 0.40f }, { "filter", 0.40f } }), al = card ("altar", 4, 40, { { "low", 0.58f }, { "comp", 0.25f } });
                const int la = card ("labyrinth", 5, 40, { { "plexus", 0.45f }, { "size", 0.35f }, { "decay", 0.35f }, { "color", 0.35f }, { "mix", 0.14f } }), cr = card ("crypt", 6, 40, { { "size", 0.80f }, { "decay", 0.50f }, { "tilt", 0.40f }, { "mix", 0.16f } }), out = p.add ("out", X (7), 40);
                g.setFireproof (lo, true); p.f (in, "out", mx, "a"); p.f (in, "out", lo, "in"); p.f (lo, "out", mx, "b"); chain ({ mx, sc, al, la, cr, out });
                hot (mx, "b", 1.0f); hot (sc, "boost", 0.75f); hot (al, "low", 0.72f); hot (al, "high", 0.45f);
                break;
            }
            case 17:    // Scorched Earth
            {
                const int hp = card ("filter", 1, 40, { { "cut", 0.0f }, { "res", 0.10f } }), al = card ("altar", 2, 40, { { "comp", 0.12f } }), ec = card ("echo", 3, 40, { { "time", 0.45f }, { "fb", 0.20f }, { "mix", 0.04f } }), la = card ("labyrinth", 4, 40, { { "plexus", 0.55f }, { "decay", 0.40f }, { "color", 0.60f }, { "mix", 0.05f } }), rv = card ("reverb", 5, 40, { { "size", 0.70f }, { "decay", 0.55f }, { "mix", 0.05f } }), out = p.add ("out", X (6), 40);
                p.pick (hp, "mode", 1); chain ({ in, hp, al, ec, la, rv, out });
                hot (hp, "cut", 0.52f); hot (hp, "res", 0.35f); hot (hp, "drive", 0.0f); hot (al, "low", 0.35f); hot (al, "high", 0.62f); hot (al, "comp", 0.70f); hot (ec, "fb", 0.60f); hot (ec, "wow", 0.20f); hot (ec, "mix", 0.45f); hot (la, "mix", 0.50f); hot (rv, "mix", 0.75f);
                break;
            }
            case 18:    // Burn the Bridge
            {
                const int cd = candle (2, 2), fl = card ("filter", 1, 40, { { "cut", 1.0f }, { "res", 0.10f } }), sc = card ("scorch", 2, 40, { { "drive", 0.06f }, { "mix", 0.15f } }), ca = card ("canticle", 3, 40, { { "time", ratio (6) }, { "fb", 0.25f }, { "mix", 0.04f }, { "tone", 0.60f } }), mi = card ("mimic", 4, 40, { { "zone", 0.40f }, { "rate", 0.55f }, { "repeats", 0.25f }, { "halo", 0.30f }, { "mix", 0.05f } });
                const int cr = card ("crypt", 5, 40, { { "size", 0.70f }, { "decay", 0.45f }, { "mix", 0.05f } }), out = p.add ("out", X (6), 40);
                chain ({ in, fl, sc, ca, mi, cr, out }); p.f (cd, "tick", ca, "clock");
                hot (fl, "cut", 0.22f); hot (fl, "res", 0.45f); hot (fl, "drive", 0.25f); hot (sc, "drive", 0.50f); hot (sc, "mix", 0.60f); hot (ca, "fb", 0.72f); hot (ca, "mix", 0.80f); hot (mi, "repeats", 0.65f); hot (mi, "mix", 0.50f);
                break;
            }
            default:    // Final Judgement
            {
                const int sy = card ("scythe", 2, 40, { { "thresh", 0.62f }, { "ratio", 0.25f }, { "attack", 0.35f }, { "release", 0.40f }, { "gain", 0.10f } }), al = card ("altar", 1, 40, { { "comp", 0.10f } }), sc = card ("scorch", 3, 40, { { "drive", 0.08f }, { "mix", 0.15f } }), la = card ("labyrinth", 4, 40, { { "plexus", 0.50f }, { "size", 0.55f }, { "decay", 0.45f }, { "mix", 0.05f } });
                const int cr = card ("crypt", 5, 40, { { "size", 0.80f }, { "decay", 0.55f }, { "mix", 0.05f } }), out = p.add ("out", X (6), 40);
                chain ({ in, al, sy, sc, la, cr, out });
                hot (sy, "warm", 0.75f); hot (sy, "release", 0.40f); hot (al, "comp", 1.0f); hot (al, "high", 0.85f); hot (al, "low", 0.78f); hot (al, "mid", 0.25f); hot (sc, "drive", 0.62f); hot (sc, "mix", 0.65f); hot (la, "mix", 0.50f); hot (cr, "mix", 0.70f);
                break;
            }
        }
        return p.ok;
    }
}
