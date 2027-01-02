#pragma once

// Every preset is one line of effects: from the Input (or from a card that makes its own sound) to the Out, nothing mixed in beside it, so the
// rack can add, move and remove cards. These replace the patches that split the sound, at the same numbers (sessions keep the number); the
// older books still build their own version, which is not used. Control cards (Candle, Tide...) only move dials and stay.

#include "ConflagrationPresets.h"

namespace cfl
{
    inline const char* lineAbout (int which)
    {
        switch (which)
        {
            case 10: return "One pulse, divided: a low note rung through an echo.";
            case 18: return "A Siren through the Offering, its level swayed by a Tide, then an Echo.";
            case 19: return "A Siren through a Gathering channel that a Tide pans from side to side.";
            case 20: return "An EQ with the lows lifted and the highs killed, then a compressor, on a saw.";
            case 30: return "The Sunder keeps the lows of a Siren, then Drive heats them.";
            case 32: return "One Tide, turned over by an Invert: as it rises the filter closes.";
            case 33: return "A drone spread over a 7.1 room: put the track on 7.1. On stereo you hear the fold.";
            case 42: return "The track into a wobbling Echo, then a Filter that darkens what comes out.";
            case 43: return "A saw pad through a filter, ducked every time a Candle-played Siren sounds (a pump).";
            case 45: return "The track joined by a voice a third up and another a fourth down, then thrown into a Reverb.";
            case 47: return "The track crushed by Drive; its own loudness opens a Filter.";
            case 49: return "A huge Reverb, a faint octave above it, breathing through a slow Filter.";
            case 53: return "The track through a Canticle, a Mimic, a Labyrinth and a Crypt in a row.";
            case 55: return "A Candle drives a Bell; the Bell clocks Runes, which play a lead into a Crypt.";
            case 57: return "Noise through a Labyrinth, a Canticle a fifth up and a Crypt.";
            case 58: return "A noise hat played by Beads, glued by Scorch, Altar and Scythe.";
            case 60: return "One Siren with a Pitch voice on it, Morse spelling out the melody, a Crypt for the hall.";
            case 62: return "The track into a Mimic and a Crypt; a Hound drives Scorch, and Altar and Scythe finish.";
            case 65: return "For pads and voices: a high voice joins, an echo climbs in fifths, and the reverb swallows it all.";
            case 66: return "For impacts and metal: the top end flares up, distortion tears the hits, and delays tangle them.";
            case 68: return "For voices: the throat closes into a vowel, the words distort, and a backwards room breathes them in.";
            case 70: return "For voices: a second voice an octave down steps out from under the first, then falls lower with every echo.";
            case 72: return "For drums: the hits go through distortion and short echoes, and both blow up at the end.";
            case 74: return "For drums and percussion: the kit starts to ring like a metal pipe, until it is all chains.";
            case 75: return "For drums and metal: the weight stays while sparks fly off, an octave up at a time.";
            case 76: return "For bass: the dry bass stays solid while its upper half growls, tears and spreads.";
            case 78: return "For strings and plucks: a tuned comb melts the notes into each other, with an octave under them.";
            case 80: return "For chords and synths: slow vowels move through the chord, the pipes start to roar, and the church answers.";
            case 83: return "For pads and bells: a glassy octave over the chord starts to drip and turns backwards.";
            case 84: return "For impacts and whooshes: an octave falls in under the hit, the ground tears open, and the crater rings on.";
            default: return nullptr;
        }
    }

    inline bool loadLine (Graph& g, int which)
    {
        Pat p (g);
        using Dials = std::initializer_list<std::pair<const char*, float>>;
        int last = -1, col = 0;
        const char* lastOut = "out";
        auto X = [] (int c) { return 20.0f + 250.0f * (float) c; };
        auto set = [&] (int id, Dials d) { for (const auto& q : d) p.v (id, q.first, q.second); };
        // the next card of the line: its dials, then where the fire takes them
        auto fx = [&] (const char* type, Dials d = {}, Dials hot = {})
        {
            const int id = p.add (type, X (col++), 40); set (id, d);
            for (const auto& q : hot) { const int k = p.dial (id, q.first); if (k >= 0) g.setHotPlace (id, k, q.second); }
            if (last >= 0) { p.f (last, lastOut, id, std::strcmp (type, "offering") == 0 ? "a" : std::strcmp (type, "gathering") == 0 ? "in1" : std::strcmp (type, "shroud") == 0 ? "in1" : "in"); }
            last = id; lastOut = std::strcmp (type, "gathering") == 0 ? "main" : std::strcmp (type, "sunder") == 0 ? "a" : "out";
            return id;
        };
        auto ctl = [&] (const char* type, Dials d = {}) { const int id = p.add (type, X (col > 0 ? col - 1 : 0), 380); set (id, d); return id; };
        auto candle = [&] (float tempo) { const int c = ctl ("candle", { { "tempo", tempo } }); p.pick (c, "follow", 1); g.setFireproof (c, true); return c; };
        auto tide = [&] (int to, const char* jack, float rate, float amount) { const int t = ctl ("tide", { { "rate", rate } }); g.setFireproof (t, true); p.f (t, "out", to, jack, amount); };
        // a card that makes its own sound at the head of the line; a Siren is played by a Candle
        auto siren = [&] (int wave, float pitch, float tempo) { const int s = fx ("siren", { { "pitch", pitch }, { "level", 0.3f }, { "decay", 0.3f }, { "sustain", 0.6f } }); p.pick (s, "wave", wave); const int c = candle (tempo); p.f (c, "tick", s, "gate"); return s; };
        int head = -1;
        auto track = [&] { head = fx ("input"); };
        auto done = [&] { fx ("out"); return p.ok; };

        switch (which)
        {
            case 10: siren (0, 0.30f, 0.45f); fx ("echo", { { "time", 0.55f }, { "fb", 0.5f }, { "mix", 0.35f } }); break;
            case 18: { siren (2, 0.40f, 0.45f); const int o = fx ("offering", { { "a", 0.7f } }); tide (o, "dial:a", 0.35f, 0.3f); fx ("echo", { { "fb", 0.5f }, { "mix", 0.35f } }); break; }
            case 19: { siren (2, 0.40f, 0.45f); const int m = fx ("gathering", { { "l1", 0.8f } }); tide (m, "dial:p1", 0.40f, 0.45f); break; }
            case 20: siren (2, 0.35f, 0.5f); fx ("altar", { { "low", 0.75f }, { "high", 0.08f }, { "comp", 0.55f } }); break;
            case 30: { siren (2, 0.35f, 0.5f); fx ("sunder", { { "lo", 0.55f } }); fx ("drive", { { "amt", 0.6f } }); break; }
            case 32:
            {
                siren (2, 0.38f, 0.5f); const int f = fx ("filter", { { "cut", 0.5f }, { "res", 0.55f } });
                const int t = ctl ("tide", { { "rate", 0.35f } }), v = ctl ("invert"); g.setFireproof (t, true); p.f (t, "out", v, "in"); p.f (v, "out", f, "cv", 0.4f); break;
            }
            case 33: { siren (2, 0.30f, 0.4f); fx ("nave", { { "surround", 0.7f }, { "movement", 0.5f } }); return p.ok; }
            case 42: { track(); const int e = fx ("echo", { { "time", 0.6f }, { "fb", 0.55f }, { "wow", 0.25f }, { "mix", 0.35f } }); tide (e, "dial:wow", 0.25f, 0.2f); fx ("filter", { { "cut", 0.55f }, { "res", 0.25f } }); break; }
            case 43:
            {
                siren (2, 0.32f, 0.3f); fx ("filter", { { "cut", 0.5f }, { "res", 0.25f } }); const int v = fx ("vigil", { { "thresh", 0.35f }, { "fade", 0.35f } });
                const int k = p.add ("siren", X (col - 1), 380), c = candle (0.55f); p.v (k, "pitch", 0.2f); p.v (k, "level", 0.5f); p.f (c, "tick", k, "gate"); p.f (k, "out", v, "key"); break;
            }
            case 45: track(); fx ("pitch", { { "semi", 0.5f + 4.0f / 48.0f }, { "mix", 0.4f } }); fx ("pitch", { { "semi", 0.5f - 5.0f / 48.0f }, { "mix", 0.35f } }); fx ("reverb", { { "size", 0.65f }, { "mix", 0.35f } }); break;
            case 47: { track(); fx ("drive", { { "amt", 0.65f } }); const int f = fx ("filter", { { "cut", 0.35f }, { "res", 0.45f } }); const int h = ctl ("hound"); p.f (head, "out", h, "in"); p.f (h, "level", f, "cv", 0.5f); break; }
            case 49: { track(); fx ("reverb", { { "size", 0.9f }, { "decay", 0.75f }, { "mix", 0.5f } }); fx ("pitch", { { "semi", 0.75f }, { "mix", 0.18f } }); const int f = fx ("filter", { { "cut", 0.65f }, { "res", 0.2f } }); tide (f, "cv", 0.15f, 0.25f); break; }
            case 53: track(); fx ("canticle", { { "mix", 0.3f } }); fx ("mimic", { { "mix", 0.3f } }); fx ("labyrinth", { { "mix", 0.25f } }); fx ("crypt", { { "mix", 0.25f } }); break;
            case 55:
            {
                const int c = candle (0.5f), b = ctl ("bell"), r = ctl ("runes"); g.setFireproof (b, true);
                const int s = fx ("siren", { { "pitch", 0.55f }, { "level", 0.3f }, { "decay", 0.25f }, { "sustain", 0.4f } }); p.pick (s, "wave", 4);
                p.f (c, "tick", b, "clock"); p.f (b, "d2", r, "clock"); p.f (r, "g1", s, "gate"); p.f (r, "c1", s, "pitch", 0.5f); fx ("crypt", { { "size", 0.7f }, { "mix", 0.35f } }); break;
            }
            case 57: fx ("static", { { "level", 0.4f } }); fx ("labyrinth", { { "mix", 0.5f } }); fx ("canticle", { { "pitch", 0.5f + 7.0f / 48.0f }, { "mix", 0.35f } }); fx ("crypt", { { "size", 0.75f }, { "mix", 0.4f } }); break;
            case 58:
            {
                const int c = candle (0.6f), b = ctl ("beads"); fx ("static", { { "level", 0.6f } });
                const int v = fx ("vigil", { { "thresh", 0.5f }, { "fade", 0.08f }, { "hold", 0.03f }, { "ghost", 0.0f } }); const int k = p.add ("siren", X (col - 1), 380); p.v (k, "level", 0.4f); p.f (c, "tick", b, "clock"); p.f (b, "gate", k, "gate"); p.f (k, "out", v, "key");
                fx ("scorch", { { "drive", 0.35f }, { "mix", 0.6f } }); fx ("altar", { { "comp", 0.6f } }); fx ("scythe", { { "thresh", 0.4f } }); break;
            }
            case 60:
            {
                const int m = ctl ("morse"); const int s = fx ("siren", { { "pitch", 0.4f }, { "level", 0.3f }, { "sustain", 0.6f } }); p.pick (s, "wave", 2);
                p.f (m, "gate", s, "gate"); p.f (m, "pitch", s, "pitch", 0.4f); fx ("pitch", { { "semi", 0.5f + 7.0f / 48.0f }, { "mix", 0.45f } }); fx ("crypt", { { "size", 0.7f }, { "mix", 0.4f } }); break;
            }
            case 62: { track(); fx ("mimic", { { "mix", 0.25f } }); fx ("crypt", { { "mix", 0.2f } }); const int sc = fx ("scorch", { { "drive", 0.2f }, { "mix", 0.7f } }); const int h = ctl ("hound"); p.f (head, "out", h, "in"); p.f (h, "level", sc, "drive", 0.4f); fx ("altar", { { "comp", 0.4f } }); fx ("scythe", { { "thresh", 0.45f } }); break; }
            case 65: track(); fx ("pitch", { { "semi", 0.75f }, { "mix", 0.15f } }, { { "mix", 0.45f } }); fx ("drive", { { "amt", 0.05f } }, { { "amt", 0.55f } }); fx ("canticle", { { "pitch", 0.5f + 7.0f / 48.0f }, { "mix", 0.1f }, { "fb", 0.35f } }, { { "mix", 0.55f }, { "fb", 0.68f } }); fx ("labyrinth", { { "mix", 0.1f } }, { { "mix", 0.5f } }); fx ("crypt", { { "mix", 0.15f } }, { { "mix", 0.6f }, { "decay", 0.8f } }); break;
            case 66: track(); fx ("altar", { { "high", 0.55f } }, { { "high", 0.92f }, { "comp", 0.8f } }); fx ("scorch", { { "drive", 0.08f }, { "mix", 0.35f } }, { { "drive", 0.75f }, { "mix", 0.75f } }); fx ("labyrinth", { { "mix", 0.1f }, { "size", 0.25f } }, { { "mix", 0.45f } }); fx ("echo", { { "time", 0.3f }, { "mix", 0.08f } }, { { "fb", 0.75f }, { "mix", 0.45f } }); fx ("crypt", { { "mix", 0.1f } }, { { "mix", 0.45f } }); break;
            case 68: { track(); const int f = fx ("filter", { { "cut", 0.90f }, { "res", 0.20f } }, { { "cut", 0.40f }, { "res", 0.82f } }); p.pick (f, "type", 3); g.setFireproof (f, false); tide (f, "cv", 0.35f, 0.3f); fx ("drive", { { "amt", 0.08f } }, { { "amt", 0.88f } }); fx ("mimic", { { "rate", 0.35f }, { "repeats", 0.25f }, { "mix", 0.12f } }, { { "repeats", 0.65f }, { "mix", 0.45f } }); fx ("crypt", { { "mix", 0.08f } }, { { "rev", 0.85f }, { "mix", 0.65f } }); break; }
            case 70: track(); fx ("pitch", { { "semi", 0.25f }, { "mix", 0.2f } }, { { "mix", 0.55f } }); fx ("scorch", { { "drive", 0.05f }, { "mix", 0.2f } }, { { "drive", 0.55f }, { "mix", 0.6f } }); fx ("canticle", { { "pitch", 0.5f - 3.0f / 48.0f }, { "mix", 0.12f }, { "fb", 0.3f } }, { { "mix", 0.55f }, { "fb", 0.62f } }); fx ("filter", { { "cut", 0.95f } }, { { "cut", 0.6f } }); fx ("labyrinth", { { "mix", 0.08f } }, { { "mix", 0.45f } }); break;
            case 72: track(); fx ("altar", { { "comp", 0.35f } }, { { "comp", 0.9f }, { "low", 0.7f } }); fx ("scorch", { { "drive", 0.1f }, { "mix", 0.5f } }, { { "drive", 0.8f }, { "mix", 0.85f } }); fx ("echo", { { "time", 0.25f }, { "fb", 0.25f }, { "mix", 0.08f } }, { { "fb", 0.7f }, { "mix", 0.4f } }); fx ("reverb", { { "size", 0.3f }, { "mix", 0.08f } }, { { "mix", 0.4f }, { "size", 0.75f } }); fx ("scythe", { { "thresh", 0.5f } }, { { "thresh", 0.2f } }); break;
            case 74: { track(); const int f = fx ("filter", { { "cut", 1.0f }, { "res", 0.2f } }, { { "cut", 0.55f }, { "res", 0.85f } }); p.pick (f, "type", 2); fx ("scorch", { { "drive", 0.08f }, { "mix", 0.3f } }, { { "drive", 0.6f }, { "mix", 0.7f } }); fx ("labyrinth", { { "mix", 0.08f }, { "size", 0.2f } }, { { "mix", 0.45f }, { "couple", 0.9f } }); fx ("mimic", { { "rate", 0.3f }, { "mix", 0.08f } }, { { "repeats", 0.7f }, { "mix", 0.4f } }); fx ("altar", { { "comp", 0.25f } }, { { "comp", 0.8f } }); break; }
            case 75: track(); fx ("altar", { { "low", 0.55f } }, { { "low", 0.7f }, { "high", 0.85f } }); fx ("drive", { { "amt", 0.08f } }, { { "amt", 0.6f } }); fx ("canticle", { { "pitch", 0.75f }, { "mix", 0.08f }, { "fb", 0.3f }, { "tone", 0.85f } }, { { "mix", 0.5f }, { "fb", 0.65f } }); fx ("labyrinth", { { "mix", 0.08f } }, { { "mix", 0.35f } }); break;
            case 76: { track(); fx ("scorch", { { "drive", 0.2f }, { "mix", 0.35f } }, { { "drive", 0.85f }, { "mix", 0.65f } }); const int f = fx ("filter", { { "cut", 0.7f }, { "res", 0.15f } }, { { "cut", 0.9f }, { "res", 0.6f } }); tide (f, "cv", 0.3f, 0.15f); fx ("mimic", { { "zone", 0.37f }, { "rate", 0.3f }, { "mix", 0.06f } }, { { "mix", 0.35f }, { "halo", 0.6f } }); fx ("crypt", { { "size", 0.35f }, { "mix", 0.04f } }, { { "mix", 0.25f } }); break; }
            case 78: { track(); const int f = fx ("filter", { { "cut", 0.75f }, { "res", 0.35f } }, { { "cut", 0.55f }, { "res", 0.85f } }); p.pick (f, "type", 2); fx ("pitch", { { "semi", 0.25f }, { "mix", 0.2f } }, { { "mix", 0.45f } }); fx ("drive", { { "amt", 0.05f } }, { { "amt", 0.55f } }); fx ("mimic", { { "rate", 0.25f }, { "mix", 0.12f } }, { { "repeats", 0.75f }, { "mix", 0.45f } }); fx ("crypt", { { "mix", 0.12f } }, { { "mix", 0.55f } }); break; }
            case 80: { track(); const int f = fx ("filter", { { "cut", 0.75f }, { "res", 0.3f } }, { { "cut", 0.5f }, { "res", 0.75f } }); p.pick (f, "type", 3); const int sg = ctl ("sigil", { { "time", 0.7f } }); g.setFireproof (sg, true); p.f (sg, "curve", f, "cv", 0.25f); fx ("drive", { { "amt", 0.08f } }, { { "amt", 0.75f } }); fx ("altar", { { "comp", 0.3f } }, { { "low", 0.68f }, { "high", 0.7f } }); fx ("labyrinth", { { "mix", 0.12f } }, { { "mix", 0.45f } }); fx ("reverb", { { "size", 0.75f }, { "mix", 0.18f } }, { { "decay", 0.85f }, { "mix", 0.55f } }); break; }
            case 83: track(); fx ("pitch", { { "semi", 0.75f }, { "mix", 0.18f } }, { { "mix", 0.45f } }); fx ("altar", { { "high", 0.6f } }, { { "high", 0.8f } }); fx ("mimic", { { "rate", 0.55f }, { "mix", 0.15f } }, { { "repeats", 0.7f }, { "mix", 0.5f }, { "flip", 0.75f } }); fx ("canticle", { { "mix", 0.08f } }, { { "mix", 0.4f }, { "fb", 0.6f } }); fx ("crypt", { { "mix", 0.15f } }, { { "mix", 0.55f } }); break;
            case 84: track(); fx ("pitch", { { "semi", 0.25f }, { "mix", 0.3f } }, { { "mix", 0.6f } }); fx ("scorch", { { "drive", 0.1f }, { "mix", 0.35f } }, { { "drive", 0.8f }, { "mix", 0.75f } }); fx ("altar", { { "low", 0.6f } }, { { "low", 0.72f }, { "comp", 0.8f } }); fx ("labyrinth", { { "mix", 0.1f } }, { { "mix", 0.45f } }); fx ("crypt", { { "size", 0.7f }, { "mix", 0.12f } }, { { "mix", 0.6f }, { "decay", 0.8f } }); break;
            default: return false;
        }
        return done();
    }
}
