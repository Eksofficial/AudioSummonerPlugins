#pragma once

// Augur parameter table and presets: one recording of an ambience becomes an ambience that never loops.

#include "SkParams.h"

namespace aug
{
    enum ParamIndex
    {
        pRate, pRegular, pRarity, pSpread, pDistance, pSense, pEvents, pBed,
        pWidth, pShuffle, pDry, pOutput, pCeiling,
        kNumParams
    };

    enum Command { cmdArm = 0, cmdOmen = 1 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("rate",     "Rate",        0.0f, 30.0f, 0.1f, 6.0f, 1, "/min", 6.0f),
        sk::cont ("regular",  "Regularity",  0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("rarity",   "Rarity",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("spread",   "Spread",      0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("distance", "Distance",    0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("sense",    "Sensitivity", 3.0f, 20.0f, 0.5f, 8.0f, 1, "dB"),
        sk::cont ("events",   "Events",      -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("bed",      "Bed",         -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("width",    "Width",       0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("shuffle",  "Shuffle",     2.0f, 20.0f, 0.5f, 8.0f, 1, "s", 8.0f),
        sk::cont ("dry",      "Dry",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("output",   "Output",      -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling",  "Ceiling",     -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Augur",           { } },
            { "Sparse Omens",    { { pRate, 2.0f }, { pRegular, 10 }, { pRarity, 90 }, { pDistance, 45 } } },
            { "Restless Night",  { { pRate, 14.0f }, { pRegular, 10 }, { pRarity, 30 }, { pSpread, 55 } } },
            { "Clockwork",       { { pRate, 8.0f }, { pRegular, 100 }, { pRarity, 0 }, { pSpread, 10 }, { pDistance, 20 } } },
            { "Far Off",         { { pRate, 5.0f }, { pDistance, 90 }, { pEvents, -4.0f } } },
            { "Close and Strange", { { pRate, 6.0f }, { pRarity, 80 }, { pSpread, 80 }, { pDistance, 0 } } },
            { "Slow Tide",       { { pRate, 3.0f }, { pWidth, 90 }, { pShuffle, 18.0f }, { pDistance, 50 } } },
            { "Dense Weather",   { { pRate, 24.0f }, { pRegular, 0 }, { pSpread, 60 }, { pSense, 5.0f } } },
            { "Only the Omens",  { { pBed, -24.0f }, { pRate, 8.0f } } },
            { "Only the Bed",    { { pRate, 0.0f } } },
            { "Picky Eye",       { { pSense, 14.0f }, { pRarity, 70 } } },
            { "Wide Open",       { { pWidth, 100 }, { pSpread, 70 }, { pDistance, 40 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pRate: return "How many of the sound's one-off events (a bird call, a knock, a drip) are placed each minute. 0 is only the bed.";
            case pRegular: return "How steady the timing is. 0 is random, like real life. 100 is like a clock.";
            case pRarity: return "0 plays the events as often as they were in your recording. 100 favours the unusual ones, so the rare event comes back more often than it did.";
            case pSpread: return "How much each placed event is varied: pitch up to about two semitones, level, and where it stands.";
            case pDistance: return "How far away the events can sound: duller and quieter. Each one gets its own distance up to this much.";
            case pSense: return "How far above the quiet bed a sound has to rise to count as an event. Lower finds more events (and small ones), higher only the clear ones.";
            case pEvents: return "Level of the placed events.";
            case pBed: return "Level of the bed: your recording with the events taken out, played without end.";
            case pWidth: return "How wide the bed is. 0 is the same on both sides.";
            case pShuffle: return "How long the bed plays one stretch of your recording before it crossfades to another place in it.";
            case pDry: return "Level of the sound on the track, as it comes in.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
