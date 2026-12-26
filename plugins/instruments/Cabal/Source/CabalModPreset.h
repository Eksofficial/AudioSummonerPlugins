#pragma once
// Cabal: one modulation preset, as text. The loader is CabalModPresets.h, the factory data CabalModPresetData.h.
namespace cnc::modpresets
{
    struct Preset
    {
        const char* group; const char* name; const char* about;
        const char* values;     // "id=number;": the modulators' own controls, anything left out is its default
        const char* rows;       // "source>target=amount flag flag;": {n} = every sounding layer, {n}_tone, {n}_move = that engine's dial
        const char* steps;      // "1:v,v,v;2:v,v;": the two step rows
        const char* curves;     // "lfo1:x y bend,...;env2:...": drawn shapes (the factory ones have none)
    };
}
