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
