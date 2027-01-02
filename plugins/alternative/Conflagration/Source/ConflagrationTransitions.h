#pragma once

// The transition patches: made to be struck over 1 to 16 bars into the next part of a song. At rest the track comes through nearly untouched;
// the fire does the work, and some cards have their own timing. Included by ConflagrationBurns.h.

#include "ConflagrationBurns2.h"

namespace cfl
{
    // the menu's groups: B build-ups, W washes, T stops, R rolls, K backwards, U breakdowns
    inline const std::vector<Burn>& transitionList()
    {
        static const std::vector<Burn> s =
        {
            { "Rising Pyre",      "Build-up: the lows lift away, the drive climbs, and echoes gather into a wall before the drop." },
            { "Four Bar Draft",   "Build-up: the filter draws upward like air into a chimney, then the room opens behind it." },
            { "Snare Rapture",    "Build-up for drums: the hits are crushed, then grabbed and halved into a roll." },
            { "Climbing Stair",   "Build-up: an echo that climbs in fifths while the bottom thins out." },
            { "Smoke Out",        "Wash: the track fades into a dark room and only the smoke is left." },
            { "Cathedral Flood",  "Wash: a huge hall with an octave above it floods over the music." },
            { "Ash Fall",         "Wash: the top crumbles into a cloud of slow, soft repeats." },
            { "Long Goodbye",     "Wash for the last bars: echoes that will not stop, then an endless room. Try Tails ring out." },
            { "Gutter Out",       "Stop: the whole song slows like a tape being stopped, right at the end of the burn." },
            { "Half Bar Brake",   "Stop: a short, hard brake in the last part of the burn. Made for one or two bars." },
            { "Dying Reel",       "Stop: the tape sags slowly over the whole burn while it darkens." },
            { "Snuffed",          "Stop: the sound narrows to a thread, then the tape is pinched out." },
            { "Seized",           "Roll: the last beat is caught and shortened into a roll." },
            { "Halving",          "Roll: half a bar repeats, and halves again and again." },
            { "Rosary Roll",      "Roll: sixteenth repeats count faster while the filter opens over them." },
            { "Stuck Record",     "Roll: one beat sticks, at half speed, and sinks into a room." },
            { "Indrawn",          "Backwards: a reversed room breathes in before the drop." },
            { "Rewind the Rite",  "Backwards: the last beat plays in reverse, faster and shorter." },
            { "Mirror Fill",      "Backwards: echoes come back turned round and fill the gap." },
            { "Suck Back",        "Backwards: the lows drain and a backwards tail drags everything to the next bar." },
            { "Under Water",      "Breakdown: the song sinks under a closing filter into a soft room." },
            { "Radio Confessor",  "Breakdown: the song shrinks to a small, broken radio with its echo." },
            { "Thin Air",         "Breakdown: the bottom is gone and what is left floats wide and far." },
            { "Distant Bells",    "Breakdown: a tuned pipe rings behind the song as it moves away." },
        };
        return s;
    }
    inline constexpr const char* kTransitionGroups = "BBBB" "WWWW" "TTTT" "RRRR" "KKKK" "UUUU";

    inline bool loadTransition (Graph& g, int which)
    {
        Pat p (g);
        using Dials = std::initializer_list<std::pair<const char*, float>>;
        auto X = [] (int col) { return 20.0f + 250.0f * (float) col; };
        auto card = [&] (const char* type, int col, Dials d) { const int id = p.add (type, X (col), 40); for (const auto& q : d) p.v (id, q.first, q.second); return id; };
        auto hot = [&] (int id, Dials d) { for (const auto& q : d) { const int k = p.dial (id, q.first); if (k >= 0) g.setHotPlace (id, k, q.second); } };
        auto when = [&] (int id, float from, float to) { g.setTiming (id, from, to); };
        auto clock = [&] (int perBeat) { const int id = p.add ("candle", X (1), 400); p.v (id, "tempo", 0.5f); p.v (id, "beat", perBeat == 1 ? 0.1f : perBeat == 2 ? 0.3f : 0.6f); p.pick (id, "follow", 1); g.setFireproof (id, true); return id; };
        auto ratio = [] (int i) { return ((float) i + 0.5f) / 9.0f; };
        const int in = p.add ("input", X (0), 40);
        auto end = [&] (std::initializer_list<int> ids) { const int out = p.add ("out", X ((int) ids.size() + 1), 40); int last = in; for (int id : ids) { p.f (last, "out", id, "in"); last = id; } p.f (last, "out", out, "in"); };
        auto highpass = [&] (float cut, float to, float res) { const int f = card ("filter", 1, { { "cut", cut }, { "res", 0.10f } }); p.pick (f, "mode", 1); hot (f, { { "cut", to }, { "res", res } }); return f; };
        auto lowpass = [&] (float to, float res) { const int f = card ("filter", 1, { { "cut", 1.0f }, { "res", 0.10f } }); hot (f, { { "cut", to }, { "res", res } }); return f; };
        auto seize = [&] (int col, int length, float shorten, float from, float to) { const int s = card ("seize", col, { { "hold", 0.25f } }); p.pick (s, "length", length); hot (s, { { "hold", 0.75f }, { "shorten", shorten } }); when (s, from, to); return s; };
        auto brake = [&] (int col, float time, float from, float to) { const int t = card ("gutter", col, { { "time", time } }); hot (t, { { "pull", 1.0f } }); when (t, from, to); return t; };

        switch (which)
        {
            case 0:     // Rising Pyre
            {
                const int f = highpass (0.0f, 0.62f, 0.55f), d = card ("scorch", 2, { { "drive", 0.08f }, { "mix", 0.35f } }), e = card ("echo", 3, { { "mix", 0.04f }, { "fb", 0.30f } }), c = card ("crypt", 4, { { "mix", 0.05f } });
                hot (d, { { "drive", 0.80f }, { "mix", 0.85f } }); hot (e, { { "fb", 0.82f }, { "mix", 0.60f } }); hot (c, { { "decay", 0.75f }, { "mix", 0.50f } });
                end ({ f, d, e, c }); break;
            }
            case 1:     // Four Bar Draft
            {
                const int f = highpass (0.0f, 0.70f, 0.70f), r = card ("reverb", 2, { { "mix", 0.05f }, { "decay", 0.35f } });
                hot (r, { { "size", 0.85f }, { "decay", 0.80f }, { "mix", 0.65f } }); when (r, 0.35f, 1.0f);
                end ({ f, r }); break;
            }
            case 2:     // Snare Rapture
            {
                const int y = card ("scythe", 1, { { "thresh", 0.75f }, { "ratio", 0.30f } }), d = card ("drive", 2, { { "amt", 0.02f } }), s = seize (3, 2, 1.0f, 0.45f, 1.0f), f = card ("filter", 4, { { "cut", 0.0f } });
                p.pick (f, "mode", 1); hot (y, { { "thresh", 0.20f }, { "ratio", 0.90f } }); hot (d, { { "amt", 0.70f } }); hot (f, { { "cut", 0.45f } }); when (f, 0.5f, 1.0f);
                end ({ y, d, s, f }); break;
            }
            case 3:     // Climbing Stair
            {
                const int cd = clock (2), f = highpass (0.0f, 0.50f, 0.35f), c = card ("canticle", 2, { { "time", ratio (5) }, { "fb", 0.30f }, { "mix", 0.05f }, { "pitch", 0.5f + 7.0f / 48.0f } }), r = card ("reverb", 3, { { "mix", 0.06f } });
                hot (c, { { "fb", 0.72f }, { "mix", 0.65f } }); hot (r, { { "mix", 0.45f }, { "decay", 0.70f } });
                end ({ f, c, r }); p.f (cd, "tick", c, "clock"); break;
            }
            case 4:     // Smoke Out
            {
                const int f = lowpass (0.38f, 0.20f), c = card ("crypt", 2, { { "mix", 0.06f }, { "size", 0.55f } });
                hot (c, { { "size", 0.85f }, { "decay", 0.88f }, { "mix", 1.0f }, { "absorb", 0.65f } });
                end ({ f, c }); break;
            }
            case 5:     // Cathedral Flood
            {
                const int r = card ("reverb", 1, { { "mix", 0.07f } }), c = card ("canticle", 2, { { "time", 0.30f }, { "fb", 0.35f }, { "mix", 0.04f }, { "pitch", 0.75f } }), y = card ("crypt", 3, { { "mix", 0.05f } });
                hot (r, { { "size", 0.95f }, { "decay", 0.88f }, { "mix", 0.65f } }); hot (c, { { "fb", 0.62f }, { "mix", 0.45f } }); hot (y, { { "size", 0.90f }, { "decay", 0.80f }, { "mix", 0.60f } });
                end ({ r, c, y }); break;
            }
            case 6:     // Ash Fall
            {
                const int d = card ("scorch", 1, { { "drive", 0.05f }, { "mix", 0.15f } }), m = card ("mimic", 2, { { "rate", 0.45f }, { "repeats", 0.30f }, { "mix", 0.06f }, { "halo", 0.20f } }), f = card ("filter", 3, { { "cut", 1.0f } });
                hot (d, { { "drive", 0.85f }, { "mix", 0.90f } }); hot (m, { { "repeats", 0.80f }, { "halo", 0.90f }, { "mix", 0.75f } }); hot (f, { { "cut", 0.45f } }); when (f, 0.5f, 1.0f);
                end ({ d, m, f }); break;
            }
            case 7:     // Long Goodbye
            {
                const int e = card ("echo", 1, { { "mix", 0.05f }, { "fb", 0.35f } }), c = card ("crypt", 2, { { "mix", 0.05f } }), f = card ("filter", 3, { { "cut", 0.0f } });
                p.pick (f, "mode", 1); hot (e, { { "fb", 0.92f }, { "mix", 0.70f }, { "wow", 0.35f } }); hot (c, { { "size", 0.90f }, { "decay", 1.0f }, { "mix", 0.70f } }); hot (f, { { "cut", 0.38f } }); when (f, 0.6f, 1.0f);
                end ({ e, c, f }); break;
            }
            case 8:     // Gutter Out
            {
                const int f = lowpass (0.55f, 0.15f), t = brake (2, 0.55f, 0.70f, 0.98f);
                end ({ f, t }); break;
            }
            case 9:     // Half Bar Brake
            {
                const int d = card ("drive", 1, { { "amt", 0.02f } }), t = brake (2, 0.25f, 0.60f, 0.92f);
                hot (d, { { "amt", 0.55f } });
                end ({ d, t }); break;
            }
            case 10:    // Dying Reel
            {
                const int f = lowpass (0.42f, 0.25f), t = brake (2, 0.70f, 0.10f, 1.0f), r = card ("reverb", 3, { { "mix", 0.04f } });
                hot (r, { { "mix", 0.45f }, { "decay", 0.65f } });
                end ({ f, t, r }); break;
            }
            case 11:    // Snuffed
            {
                const int f = highpass (0.0f, 0.55f, 0.75f), g2 = card ("filter", 2, { { "cut", 1.0f }, { "res", 0.10f } }), t = brake (3, 0.30f, 0.80f, 1.0f);
                hot (g2, { { "cut", 0.62f }, { "res", 0.65f } });
                end ({ f, g2, t }); break;
            }
            case 12:    // Seized
            {
                const int f = highpass (0.0f, 0.40f, 0.35f), s = seize (2, 2, 1.0f, 0.40f, 1.0f);
                end ({ f, s }); break;
            }
            case 13:    // Halving
            {
                const int d = card ("drive", 1, { { "amt", 0.02f } }), s = seize (2, 1, 1.0f, 0.20f, 1.0f);
                hot (d, { { "amt", 0.45f } });
                end ({ d, s }); break;
            }
            case 14:    // Rosary Roll
            {
                const int f = card ("filter", 1, { { "cut", 0.55f }, { "res", 0.20f } }), s = seize (2, 4, 0.7f, 0.35f, 1.0f), r = card ("reverb", 3, { { "mix", 0.05f } });
                hot (f, { { "cut", 1.0f }, { "res", 0.70f } }); hot (r, { { "mix", 0.40f } });
                end ({ f, s, r }); break;
            }
            case 15:    // Stuck Record
            {
                const int f = lowpass (0.62f, 0.20f), s = seize (2, 2, 0.35f, 0.40f, 1.0f), c = card ("crypt", 3, { { "mix", 0.06f } });
                p.pick (s, "speed", 0); hot (c, { { "decay", 0.70f }, { "mix", 0.55f } });
                end ({ f, s, c }); break;
            }
            case 16:    // Indrawn
            {
                const int c = card ("crypt", 1, { { "mix", 0.06f }, { "size", 0.65f } }), f = card ("filter", 2, { { "cut", 0.0f } });
                p.pick (f, "mode", 1); hot (c, { { "rev", 1.0f }, { "decay", 0.72f }, { "mix", 0.85f } }); hot (f, { { "cut", 0.40f } }); when (f, 0.4f, 1.0f);
                end ({ c, f }); break;
            }
            case 17:    // Rewind the Rite
            {
                const int f = highpass (0.0f, 0.35f, 0.30f), s = seize (2, 2, 0.7f, 0.40f, 1.0f), r = card ("reverb", 3, { { "mix", 0.05f } });
                p.pick (s, "flip", 1); hot (r, { { "mix", 0.35f } });
                end ({ f, s, r }); break;
            }
            case 18:    // Mirror Fill
            {
                const int cd = clock (1), m = card ("mimic", 2, { { "rate", ratio (4) }, { "repeats", 0.25f }, { "mix", 0.05f } }), f = card ("filter", 1, { { "cut", 0.0f } });
                p.pick (f, "mode", 1); p.pick (m, "flip", 1); hot (f, { { "cut", 0.35f } }); hot (m, { { "repeats", 0.75f }, { "mix", 0.85f }, { "halo", 0.45f } });
                end ({ f, m }); p.f (cd, "tick", m, "clock"); break;
            }
            case 19:    // Suck Back
            {
                const int f = highpass (0.0f, 0.55f, 0.45f), c = card ("crypt", 2, { { "mix", 0.05f }, { "size", 0.50f } }), t = brake (3, 0.35f, 0.82f, 1.0f);
                hot (c, { { "rev", 1.0f }, { "decay", 0.60f }, { "mix", 0.75f } });
                end ({ f, c, t }); break;
            }
            case 20:    // Under Water
            {
                const int f = lowpass (0.30f, 0.45f), r = card ("reverb", 2, { { "mix", 0.06f }, { "tone", 0.35f } });
                hot (r, { { "size", 0.70f }, { "decay", 0.60f }, { "mix", 0.55f } });
                end ({ f, r }); break;
            }
            case 21:    // Radio Confessor
            {
                const int f = highpass (0.0f, 0.46f, 0.40f), g2 = card ("filter", 2, { { "cut", 1.0f }, { "res", 0.10f } }), d = card ("scorch", 3, { { "drive", 0.08f }, { "mix", 0.20f } }), e = card ("echo", 4, { { "mix", 0.04f } });
                hot (g2, { { "cut", 0.66f }, { "res", 0.35f } }); hot (d, { { "drive", 0.72f }, { "mix", 0.85f } }); hot (e, { { "mix", 0.35f }, { "fb", 0.55f } });
                end ({ f, g2, d, e }); break;
            }
            case 22:    // Thin Air
            {
                const int f = highpass (0.0f, 0.58f, 0.20f), m = card ("mimic", 2, { { "rate", 0.40f }, { "repeats", 0.25f }, { "mix", 0.05f }, { "skew", 0.75f } }), r = card ("reverb", 3, { { "mix", 0.08f } });
                hot (m, { { "repeats", 0.60f }, { "mix", 0.60f } }); hot (r, { { "size", 0.90f }, { "decay", 0.70f }, { "mix", 0.60f }, { "tone", 0.85f } });
                end ({ f, m, r }); break;
            }
            default:    // Distant Bells
            {
                const int f = card ("filter", 1, { { "cut", 0.80f }, { "res", 0.35f } }), h = highpass (0.0f, 0.42f, 0.20f), r = card ("reverb", 3, { { "mix", 0.06f } });
                p.pick (f, "type", 2); hot (f, { { "cut", 0.55f }, { "res", 0.86f } }); hot (r, { { "size", 0.85f }, { "decay", 0.75f }, { "mix", 0.65f } });
                p.pick (f, "mode", 0); end ({ h, f, r }); break;
            }
        }
        return p.ok;
    }
}
