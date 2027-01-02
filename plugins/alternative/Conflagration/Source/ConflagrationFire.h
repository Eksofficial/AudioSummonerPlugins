#pragma once

// Where the fire takes every module: the dials that change when a card catches, and how far. A card must be heard to catch, so every place here is a clear change.
// No clock, delay time, tempo or pitch of a voice is on the list: those would put a patch out of time or out of tune. A patch can have places of its own
// (Graph::setHotPlace). Included at the end of ConflagrationGraph.h.

#include "ConflagrationGraph.h"

namespace cfl::fire
{
    inline const std::vector<Hot>& usual (const char* type)
    {
        struct Row { const char* type; std::vector<Hot> hot; };
        static const std::vector<Row> all =
        {
            { "filter",    { { "res", 0.72f, 1 }, { "drive", 0.80f, 1 }, { "cut", 0.86f, 1 } } },
            { "drive",     { { "amt", 0.95f, 1 } } },
            { "scorch",    { { "drive", 0.88f, 1 }, { "char", 0.62f, 1 }, { "mix", 1.0f, 1 } } },
            { "altar",     { { "comp", 1.0f, 1 }, { "high", 0.80f, 1 }, { "low", 0.68f, 1 } } },
            { "scythe",    { { "thresh", 0.12f, -1 }, { "ratio", 0.95f, 1 }, { "release", 0.15f, -1 } } },
            { "shroud",    { { "gain", 0.75f, 1 } } },
            { "vigil",     { { "thresh", 0.92f, 1 }, { "hold", 0.02f, -1 }, { "fade", 0.02f, -1 } } },
            { "echo",      { { "fb", 0.88f, 1 }, { "wow", 0.60f, 1 }, { "mix", 0.75f, 1 } } },
            { "reverb",    { { "size", 0.95f, 1 }, { "decay", 0.90f, 1 }, { "mix", 0.80f, 1 } } },
            { "labyrinth", { { "plexus", 0.95f, 1 }, { "decay", 0.88f, 1 }, { "mix", 0.80f, 1 } } },
            { "mimic",     { { "repeats", 0.82f, 1 }, { "halo", 0.70f, 1 }, { "mix", 0.75f, 1 } } },
            { "canticle",  { { "fb", 0.66f, 1 }, { "sat", 0.40f, 1 }, { "mix", 0.72f, 1 } } },
            { "crypt",     { { "size", 0.90f, 1 }, { "decay", 0.85f, 1 }, { "mod", 0.70f, 1 }, { "mix", 0.80f, 1 } } },
            { "pitch",     { { "formant", 0.25f, -1 } } },
            { "static",    { { "crackle", 0.80f, 1 }, { "level", 0.70f, 1 } } },
            { "stair",     { { "rate", 0.90f, 1 } } },
            { "siren",     { { "width", 0.88f, 1 }, { "sustain", 1.0f, 1 } } },
            { "tide",      { { "rate", 0.75f, 1 }, { "depth", 1.0f, 1 } } },
            { "hound",     { { "gain", 0.85f, 1 }, { "depth", 1.0f, 1 } } },
            { "bones",     { { "chaos", 0.90f, 1 } } },
            { "beads",     { { "prayers", 0.90f, 1 } } },
            { "atten",     { { "amount", 0.90f, 1 } } },
            { "gutter",    { { "pull", 1.0f, 1 } } },
            { "noise",     { { "level", 0.62f, 1 }, { "colour", 0.85f, 1 } } },
            { "tone",      { { "level", 0.55f, 1 }, { "pitch", 0.85f, 1 } } },
            { "seize",     { { "hold", 0.75f, 0 }, { "shorten", 0.9f, 1 } } },
        };
        static const std::vector<Hot> none;
        for (const auto& r : all) if (std::strcmp (r.type, type) == 0) return r.hot;
        return none;
    }
}
