#pragma once

// Parameter tables for Summoner Kit plugins. Same idea as WarbandParams.h,
// but presets only list what they change; everything else uses the default.

#include <utility>
#include <vector>

namespace sk
{
    // kind: 0 = continuous, 1 = on/off, 2 = choice
    struct ParamInfo
    {
        const char* id;
        const char* name;
        float lo, hi, step, def;
        int decimals;
        const char* unit;
        int kind;
        const char* const* choices;
        int numChoices;
        float skewCentre;   // 0 = linear
        bool signedDisplay; // show "+" for positive values
        bool automatable = true;   // false: saved with the session and presets, hidden from host automation (Conjure's layer controls)
        int grownFrom = 0;         // a choice whose list grew after release: how many it had (0 = never grew). See choiceGrown().
    };

    inline ParamInfo cont (const char* id, const char* name, float lo, float hi, float step, float def,
                           int decimals, const char* unit, float skewCentre = 0.0f)
    {
        return { id, name, lo, hi, step, def, decimals, unit, 0, nullptr, 0, skewCentre, lo < 0.0f && hi > 0.0f };
    }

    inline ParamInfo toggle (const char* id, const char* name, bool def)
    {
        return { id, name, 0.0f, 1.0f, 1.0f, def ? 1.0f : 0.0f, 0, "", 1, nullptr, 0, 0.0f, false };
    }

    template <int N>
    inline ParamInfo choice (const char* id, const char* name, const char* const (&names)[N], int def)
    {
        return { id, name, 0.0f, (float) (N - 1), 1.0f, (float) def, 0, "", 2, names, N, 0.0f, false };
    }

    // A choice list that gained names at its end after release (opt-in). A host keeps an automated choice as a place from 0 to 1, so a plain longer list would
    // move every old lane to another choice. Here the first `had` choices keep the places and the rounding they had, and each new one takes a narrow window
    // (+-0.01) round a border between two of them: at most had - 1 new ones. The session, the presets and the engine see the plain index as always.
    template <int N>
    inline ParamInfo choiceGrown (const char* id, const char* name, const char* const (&names)[N], int def, int had)
    {
        auto p = choice (id, name, names, def); p.grownFrom = had; return p;
    }
    inline double grownPlace (int had, double index)
    {
        const int i = (int) (index + 0.5);
        return i < had ? (double) i / (double) (had - 1) : (2.0 * (double) (i - had) + 1.0) / (2.0 * (double) (had - 1));
    }
    inline int grownIndex (int had, int count, double place)
    {
        place = place < 0.0 ? 0.0 : (place > 1.0 ? 1.0 : place);
        for (int j = had; j < count; ++j) { const double d = place - grownPlace (had, j); if (d <= 0.0101 && d >= -0.0101) return j; }
        return (int) (place * (double) (had - 1) + 0.5);
    }

    struct Preset
    {
        const char* name;
        std::vector<std::pair<int, float>> values;   // (param index, value); others = default
    };

    // Full value vector of a preset.
    inline std::vector<float> presetValues (const Preset& p, const ParamInfo* params, int numParams)
    {
        std::vector<float> v ((size_t) numParams);
        for (int i = 0; i < numParams; ++i) v[(size_t) i] = params[i].def;
        for (auto& kv : p.values)
            if (kv.first >= 0 && kv.first < numParams) v[(size_t) kv.first] = kv.second;
        return v;
    }
}
