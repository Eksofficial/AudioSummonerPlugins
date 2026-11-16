#pragma once

// Ring-song parameter table and presets.

#include "SkParams.h"

namespace rsg
{
    enum ParamIndex
    {
        pChorus, pChant, pPitch, pTongue, pSwell, pStagger, pChoir, pDuck,
        pSpread, pDry, pOutput, pCeiling,
        kNumParams
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("chorus",  "Chorus",   1.0f, 8.0f, 1.0f, 5.0f, 0, ""),
        sk::cont ("chant",   "Chant",    0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("pitch",   "Pitch",    70.0f, 260.0f, 1.0f, 110.0f, 0, "Hz", 125.0f),
        sk::cont ("tongue",  "Tongue",   0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont ("swell",   "Swell",    0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("stagger", "Stagger",  0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("choir",   "Choir",    -30.0f, 6.0f, 0.1f, -6.0f, 1, "dB"),
        sk::cont ("duck",    "Duck",     0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("spread",  "Spread",   0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont ("dry",     "Dry",      0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("output",  "Output",   -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling", "Ceiling",  -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Ring-song",            { } },
            { "Whispers Behind You",  { { pChorus, 4 }, { pChant, 0 }, { pTongue, 45 }, { pSwell, 30 }, { pStagger, 60 }, { pChoir, -8 }, { pDuck, 50 } } },
            { "Hooded Procession",    { { pChorus, 6 }, { pChant, 60 }, { pPitch, 98 }, { pTongue, 40 }, { pSwell, 55 }, { pStagger, 45 }, { pChoir, -5 } } },
            { "Low Monastery",        { { pChorus, 8 }, { pChant, 85 }, { pPitch, 82 }, { pTongue, 25 }, { pSwell, 70 }, { pStagger, 30 }, { pChoir, -4 }, { pDuck, 25 } } },
            { "Foreign Tongue",       { { pChorus, 5 }, { pChant, 20 }, { pTongue, 100 }, { pSwell, 35 }, { pStagger, 70 }, { pChoir, -6 } } },
            { "Cult in the Walls",    { { pChorus, 8 }, { pChant, 45 }, { pTongue, 70 }, { pSwell, 80 }, { pStagger, 85 }, { pSpread, 100 }, { pChoir, -3 }, { pDuck, 55 } } },
            { "One Quiet Voice",      { { pChorus, 1 }, { pChant, 0 }, { pTongue, 30 }, { pSwell, 20 }, { pStagger, 20 }, { pChoir, -3 }, { pSpread, 30 } } },
            { "It Remembers You",     { { pChorus, 3 }, { pChant, 10 }, { pTongue, 20 }, { pSwell, 90 }, { pStagger, 100 }, { pChoir, -7 }, { pDuck, 20 } } },
            { "Held Breath Choir",    { { pChorus, 7 }, { pChant, 0 }, { pTongue, 60 }, { pSwell, 95 }, { pStagger, 55 }, { pChoir, -6 }, { pDuck, 70 } } },
            { "Choir Only",           { { pChorus, 6 }, { pChant, 50 }, { pTongue, 55 }, { pSwell, 50 }, { pStagger, 60 }, { pChoir, 0 }, { pDry, 0 }, { pDuck, 0 } } },
            { "Ring of Hoods",        { { pChorus, 8 }, { pChant, 70 }, { pPitch, 130 }, { pTongue, 80 }, { pSwell, 65 }, { pStagger, 75 }, { pSpread, 100 }, { pChoir, -4 }, { pDuck, 40 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pChorus: return "How many voices are in the choir, one to eight.";
            case pChant: return "Whispered breath against chanted tone. 0 is only breath. Higher, each voice also hums a low, steady note of its own (the notes are fifths and octaves of Pitch; they never follow your voice).";
            case pPitch: return "The root note of the chant. Only matters when Chant is up.";
            case pTongue: return "How foreign it sounds. Up, each voice bends your vowels its own way and smears them together, so it stops being your words and becomes a language nobody speaks.";
            case pSwell: return "How long each voice lingers after you stop. Up, the choir swells under you and hangs on in the silence, like a held breath.";
            case pStagger: return "How far behind you the voices come in. Each repeats you a little late (up to half a second), so the choir murmurs in a ripple after your phrase.";
            case pChoir: return "Level of the choir.";
            case pDuck: return "How far the choir steps back while you are speaking, and comes forward in the gaps.";
            case pSpread: return "How wide the choir stands around you. 0 is one place in the middle.";
            case pDry: return "Level of your own voice.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
