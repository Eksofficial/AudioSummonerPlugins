#pragma once

// Ring-song parameter table and presets (2.0: Murmur).

#include "SkParams.h"

namespace rsg
{
    enum ParamIndex
    {
        pEchoes, pStretch, pReverse, pWhisper, pRoom, pTone, pMurmur, pPause,
        pSpread, pDry, pOutput, pCeiling,
        kNumParams
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("echoes",  "Echoes",   1.0f, 8.0f, 1.0f, 5.0f, 0, ""),
        sk::cont ("stretch", "Stretch",  1.5f, 8.0f, 0.1f, 3.0f, 1, "x", 3.0f),
        sk::cont ("reverse", "Reverse",  0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("whisper", "Whisper",  0.0f, 100.0f, 1.0f, 85.0f, 0, "%"),
        sk::cont ("room",    "Room",     0.4f, 8.0f, 0.1f, 3.0f, 1, "s", 2.0f),
        sk::cont ("tone",    "Tone",     0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont ("murmur",  "Murmur",   -30.0f, 6.0f, 0.1f, -4.0f, 1, "dB"),
        sk::cont ("pause",   "Pause",    150.0f, 1500.0f, 10.0f, 450.0f, 0, "ms", 500.0f),
        sk::cont ("spread",  "Spread",   0.0f, 100.0f, 1.0f, 75.0f, 0, "%"),
        sk::cont ("dry",     "Dry",      0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("output",  "Output",   -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling", "Ceiling",  -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Ring-song",             { } },
            { "Whispers Behind You",   { { pEchoes, 4 }, { pStretch, 2.5f }, { pReverse, 40 }, { pWhisper, 90 }, { pRoom, 2.5f }, { pMurmur, -6 } } },
            { "The Walls Repeat",      { { pEchoes, 6 }, { pStretch, 3.5f }, { pReverse, 55 }, { pWhisper, 80 }, { pRoom, 4.5f }, { pTone, 35 }, { pMurmur, -5 }, { pSpread, 100 } } },
            { "Last Words Returned",   { { pEchoes, 3 }, { pStretch, 2.0f }, { pReverse, 100 }, { pWhisper, 70 }, { pRoom, 3.5f }, { pMurmur, -4 } } },
            { "Slow Confession",       { { pEchoes, 2 }, { pStretch, 6.0f }, { pReverse, 20 }, { pWhisper, 95 }, { pRoom, 5.5f }, { pTone, 30 }, { pMurmur, -6 }, { pPause, 700 } } },
            { "Crowd in the Crypt",    { { pEchoes, 8 }, { pStretch, 4.0f }, { pReverse, 60 }, { pWhisper, 90 }, { pRoom, 7.0f }, { pTone, 40 }, { pMurmur, -4 }, { pSpread, 100 } } },
            { "One Pale Echo",         { { pEchoes, 1 }, { pStretch, 2.0f }, { pReverse, 0 }, { pWhisper, 60 }, { pRoom, 1.6f }, { pTone, 55 }, { pMurmur, -5 }, { pSpread, 30 } } },
            { "Backwards Prayer",      { { pEchoes, 5 }, { pStretch, 3.0f }, { pReverse, 100 }, { pWhisper, 85 }, { pRoom, 3.0f }, { pMurmur, -3 } } },
            { "Fast Murmur",           { { pEchoes, 6 }, { pStretch, 1.5f }, { pReverse, 50 }, { pWhisper, 100 }, { pRoom, 1.2f }, { pTone, 65 }, { pMurmur, -5 }, { pPause, 250 } } },
            { "Held Breath Hall",      { { pEchoes, 4 }, { pStretch, 8.0f }, { pReverse, 35 }, { pWhisper, 100 }, { pRoom, 8.0f }, { pTone, 25 }, { pMurmur, -5 }, { pPause, 900 } } },
            { "Murmur Only",           { { pEchoes, 6 }, { pStretch, 3.0f }, { pReverse, 60 }, { pWhisper, 85 }, { pRoom, 3.5f }, { pMurmur, 0 }, { pDry, 0 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pEchoes: return "How many whispered echoes of your phrase come back, one to eight.";
            case pStretch: return "How much slower each echo is than your phrase. 3x takes three times as long, with the same pitch. Each echo is a little different.";
            case pReverse: return "How many of the echoes are played backwards.";
            case pWhisper: return "How much of each echo is breath instead of voice. 100 % is only a whisper that keeps the shape of your words.";
            case pRoom: return "How long the echoes ring in the stone room they come back in.";
            case pTone: return "Dark to bright: the colour of the echoes and the room.";
            case pMurmur: return "Level of the murmur.";
            case pPause: return "How long you stay quiet before Ring-song counts your phrase as finished and murmurs it back. The murmur starts right then, behind you.";
            case pSpread: return "How wide the echoes stand around you. 0 is one place in the middle.";
            case pDry: return "Level of your own voice.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
