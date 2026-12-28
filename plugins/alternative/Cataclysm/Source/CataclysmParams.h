#pragma once

// Cataclysm 3.0 parameter table: one dial, Heavier. Everything after it belongs to the settings (Output, Ceiling, Hear Added Only) or to
// sessions made with 2.x, which keep their own engine, their values and their automation lanes (CataclysmClassic.h).
//
// The ids and the order of the first 25 are those of 2.x. Heavier stands on the id "amount": a lane drawn on the old Amount (0 to 150) moves
// the same way, and the old engine gets classicAmount() of it. "classic" is new in 3.0: a session without it was made with 2.x
// (CataclysmTraits::upgradeState).

#include "CataclysmClassic.h"
#include <cmath>

namespace cat
{
    enum ParamIndex
    {
        pHeavier = cat2::pAmount,
        pListen = cat2::pListen, pOutput = cat2::pOutput, pCeiling = cat2::pCeiling,
        pClassic = cat2::kNumParams,             // on: the 2.x engine
        kNumParams
    };

    // the old engine's Amount (whole percents) for a position of the dial
    inline float classicAmount (float heavier) { return std::round (heavier * 1.5f); }
    // where the dial stands for an Amount of 2.x
    inline float heavierFor (float amount) { return amount / 1.5f; }


    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("amount",   "Heavier",       0.0f, 100.0f, 0.01f, 50.0f, 0, "%"),
        // 2.x, in its order (only the names say so)
        sk::cont   ("sub",      "2.x Sub",           0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("harm",     "2.x Harmonics",     0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("body",     "2.x Body",          0.0f, 12.0f, 0.1f, 3.0f, 1, "dB"),
        sk::cont   ("punch",    "2.x Punch",         0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("tight",    "2.x Tight",         0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont   ("sat",      "2.x Saturation",    0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::choice ("subOct",   "2.x Sub Octaves",   cat2::kSubOctNames, 0),
        sk::cont   ("subTone",  "2.x Sub Tone",      30.0f, 120.0f, 1.0f, 75.0f, 0, "Hz", 70.0f),
        sk::cont   ("subGate",  "2.x Sub Gate",      -60.0f, -20.0f, 0.5f, -46.0f, 1, "dB"),
        sk::cont   ("subSrc",   "2.x Sub Source",    60.0f, 250.0f, 1.0f, 120.0f, 0, "Hz", 120.0f),
        sk::cont   ("harmCol",  "2.x Colour",        -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("harmTop",  "2.x Harmonic Top",  150.0f, 600.0f, 1.0f, 300.0f, 0, "Hz", 300.0f),
        sk::cont   ("bodyF",    "2.x Body Freq",     40.0f, 160.0f, 1.0f, 70.0f, 0, "Hz", 80.0f),
        sk::cont   ("drop",     "2.x Drop",          0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("dropF",    "2.x Drop Pitch",    30.0f, 90.0f, 1.0f, 50.0f, 0, "Hz"),
        sk::cont   ("dropT",    "2.x Drop Time",     0.1f, 1.5f, 0.01f, 0.4f, 2, "s", 0.4f),
        sk::cont   ("dropS",    "2.x Drop Sensitivity", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("cross",    "2.x Low Band Top",  60.0f, 250.0f, 1.0f, 120.0f, 0, "Hz", 120.0f),
        sk::cont   ("dryLows",  "2.x Dry Lows",      -60.0f, 6.0f, 0.1f, 0.0f, 1, "dB", -6.0f),
        sk::toggle ("mono",     "2.x Lows Mono",     true),
        sk::toggle ("listen",   "Hear Added Only",   false),
        sk::cont   ("output",   "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::choice ("subShape", "2.x Sub Shape", cat2::kSubShapeNames, 0),
        sk::toggle ("classic",  "2.x Sound",     false),
    };

    // One dial needs no preset list: this one is what a new copy opens with (the window does not show it, a host's own list does).
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p = { { "Heavier", {} } };
        return p;
    }

    // the word under the number
    inline const char* wordFor (double heavier)
    {
        return heavier < 0.5 ? "untouched" : heavier < 37.5 ? "a touch" : heavier < 62.5 ? "solid" : heavier < 87.5 ? "massive" : "crushing";
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pHeavier: return "How much heavier. Cataclysm listens to the sound and adds what it lacks: a low thump made from its hits, an octave below its note, or more of its own lows. The loudness is held close, so you hear weight and not volume. 0 leaves the sound untouched. Double-click goes back to 50.";
            case pListen:  return "Hear only what Cataclysm adds or takes away.";
            case pOutput:  return "Output level.";
            case pCeiling: return "Maximum output level (a bass-safe true-peak limiter). At 0 % the sound passes untouched and the ceiling rests, unless Output is above 0 dB.";
            case pClassic: return "On: the sound of Cataclysm 2.x, with the controls of 2.x as they were saved. Sessions and presets made with 2.x open this way.";
            default:       return cat2::help (i);
        }
    }
}
