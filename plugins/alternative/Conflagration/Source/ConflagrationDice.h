#pragma once

// The dice: new settings for a card, and new places for the fire to take them. The cards, their order and their cables stay. Levels, thresholds
// of gates and the switches that start something are left alone, and feedback and mix stay in a range that cannot run away. No JUCE here.

#include "ConflagrationRack.h"
#include <random>
#include <string>

namespace cfl::dice
{
    inline void card (Graph& g, int id, unsigned seed)
    {
        auto* m = g.get (id); if (m == nullptr) return;
        const std::string type = m->type(); if (type == "input" || type == "out" || type == "nave") return;
        Graph::OneStep step (g); g.mark();
        std::mt19937 rng (seed * 2654435761u + (unsigned) id * 97u + 1u);
        auto between = [&rng] (float a, float b) { return a + (b - a) * (float) (rng() % 10000u) / 9999.0f; };
        const auto defs = m->params();
        for (int k = 0; k < (int) defs.size(); ++k)
        {
            const std::string d = defs[(size_t) k].id;
            if (d == "level" || d == "gain" || d == "pull" || d == "hold" || d == "freeze" || d == "output" || d == "sc" || d == "key")
                continue;
            if (defs[(size_t) k].names != nullptr) { const int n = defs[(size_t) k].nNames; m->setParam (k, stepValue ((int) (rng() % (unsigned) n), n)); continue; }
            const bool semis = (type == "pitch" && d == "semi") || (type == "canticle" && d == "pitch");
            float lo = 0.1f, hi = 0.9f, hotLo = 0.15f, hotHi = 1.0f;
            if (d == "mix") { lo = 0.15f; hi = 0.45f; hotLo = 0.4f; hotHi = 0.8f; }
            else if (d == "fb" || d == "decay" || d == "repeats" || d == "res" || d == "couple") { lo = 0.1f; hi = 0.55f; hotLo = 0.4f; hotHi = 0.8f; }
            else if (d == "cut") { lo = 0.45f; hi = 1.0f; hotLo = 0.2f; hotHi = 0.95f; }
            else if (d == "thresh") { lo = 0.3f; hi = 0.7f; hotLo = 0.15f; hotHi = 0.6f; }
            else if (d == "drive" || d == "amt" || d == "boost") { lo = 0.0f; hi = 0.5f; hotLo = 0.35f; hotHi = 0.9f; }
            static const int kSemis[7] = { -12, -7, -5, 0, 5, 7, 12 };
            auto pick = [&] (float a, float b) { return semis ? 0.5f + (float) kSemis[rng() % 7u] / 48.0f : between (a, b); };
            const float rest = pick (lo, hi); const bool burns = m->hotShown (k) >= 0.0f && ! g.staysPut (id, k);
            m->setParam (k, rest);
            if (burns && ! semis) g.setHotPlace (id, k, between (hotLo, hotHi));
        }
    }
}
