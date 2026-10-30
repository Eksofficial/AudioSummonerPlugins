#pragma once

// Polymorph parameter table and presets.

#include "SkParams.h"

namespace poly
{
    enum ParamIndex
    {
        pMenagerie, pVocalize, pMutate, pBackfire,
        pDry, pOutput, pCeiling,
        pSqueakMode,
        kNumParams
    };

    enum Command { cmdBackfire = 0 };
    enum Event { evZap = 0 };   // a = index, b = new species

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("menagerie",  "Menagerie",    2.0f, 30.0f, 1.0f, 12.0f, 0, "", 12.0f),
        sk::cont   ("vocalize",   "Vocalize",     0.0f, 100.0f, 1.0f, 65.0f, 0, "%"),
        sk::cont   ("mutate",     "Mutate",       0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::toggle ("backfire",   "Backfire", false),
        sk::cont   ("dry",        "Dry",          0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("output",     "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",    "Ceiling",      -24.0f, 0.0f, 0.1f, 0.0f, 1, "dB"),
        sk::toggle ("squeak",     "Rubber Squeak Mode", false),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Apprentice Pasture", {} },
            { "Swamp of Bullfrogs", { { pMenagerie, 20 }, { pVocalize, 90 }, { pMutate, 20 } } },
            { "Frantic Henhouse",   { { pMenagerie, 25 }, { pVocalize, 85 }, { pMutate, 70 } } },
            { "Sluggish Snail Trail", { { pMenagerie, 6 }, { pVocalize, 50 }, { pMutate, 10 } } },
            { "Dragon Aviary",      { { pMenagerie, 8 }, { pVocalize, 95 }, { pMutate, 80 } } },
            { "Rubber Paddock",     { { pSqueakMode, 1 }, { pVocalize, 100 } } }
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pMenagerie: return "Menagerie: how many creatures graze in the paddock (2 to 30). Each creature adds its own formant voice to your track.";
            case pVocalize:  return "Vocalize: how intensely the animals' vocal formants, bleats, and squawks sculpt your audio.";
            case pMutate:    return "Mutate: how wild the pitch shifts and formant detuning are when creatures are zapped.";
            case pSqueakMode: return "Rubber Squeak Mode: turns every creature into a high-pitched rubber version of itself.";
            default: return "Polymorph: zap animals in the apprentice glade to transform their formants and rhythm.";
        }
    }
}
