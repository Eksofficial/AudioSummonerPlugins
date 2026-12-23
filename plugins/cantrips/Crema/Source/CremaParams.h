#pragma once

// Crema parameter table, presets and help.

#include "SkParams.h"

namespace crm
{
    enum ParamIndex
    {
        pPull, pUp, pDown, pTime, pShot,
        // the drawer, I Bands
        pLoLevel, pMidLevel, pHiLevel,
        pLoUp, pMidUp, pHiUp,
        pLoDown, pMidDown, pHiDown,
        pXLo, pXHi, pSolo,
        // II Feel
        pInput, pFloor, pLink, pMatch, pDelta, pOutput, pCeiling,
        // 2.0.0: each band's two lines (at the end, so the order of the others stays)
        pLoUpLine, pMidUpLine, pHiUpLine,
        pLoDownLine, pMidDownLine, pHiDownLine,
        kNumParams
    };

    enum Solo { soloOff = 0, soloLo, soloMid, soloHi };

    inline const char* const kSoloNames[4] = { "Off", "Low", "Mid", "High" };
    inline const char* const kLinkNames[2] = { "Linked", "Dual" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("pull",     "Pull",            0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("up",       "Up",              0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("down",     "Down",            0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("time",     "Time",            0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("shot",   "Pull a Shot",     false),

        sk::cont ("loLevel",  "Low Level",     -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("midLevel", "Mid Level",     -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("hiLevel",  "High Level",    -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("loUp",     "Low Up",          0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("midUp",    "Mid Up",          0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("hiUp",     "High Up",         0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("loDown",   "Low Down",        0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("midDown",  "Mid Down",        0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("hiDown",   "High Down",       0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("xLo",      "Low Split",      40.0f, 400.0f, 1.0f, 88.0f, 0, "Hz", 100.0f),
        sk::cont ("xHi",      "High Split",   1000.0f, 8000.0f, 10.0f, 2500.0f, 0, "Hz", 2500.0f),
        sk::choice ("solo",   "Solo Band",       kSoloNames, 0),

        sk::cont ("input",    "Input",         -24.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("floor",    "Floor",         -90.0f, -30.0f, 0.5f, -60.0f, 1, "dB"),
        sk::choice ("link",   "Stereo Link",     kLinkNames, 0),
        sk::toggle ("match",  "Level Match",     true),
        sk::toggle ("delta",  "Delta Listen",    false),
        sk::cont ("output",   "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling",  "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont ("loUpLine",   "Low Up Line",    -70.0f, -10.0f, 0.5f, -40.0f, 1, "dB"),
        sk::cont ("midUpLine",  "Mid Up Line",    -70.0f, -10.0f, 0.5f, -40.0f, 1, "dB"),
        sk::cont ("hiUpLine",   "High Up Line",   -70.0f, -10.0f, 0.5f, -40.0f, 1, "dB"),
        sk::cont ("loDownLine", "Low Down Line",  -60.0f, 0.0f, 0.5f, -24.0f, 1, "dB"),
        sk::cont ("midDownLine","Mid Down Line",  -60.0f, 0.0f, 0.5f, -24.0f, 1, "dB"),
        sk::cont ("hiDownLine", "High Down Line", -60.0f, 0.0f, 0.5f, -24.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "House Blend",     {} },
            { "Gentle Crema",    { { pPull, 20 }, { pUp, 35 }, { pDown, 30 }, { pTime, 65 } } },
            { "Morning Cup",     { { pPull, 30 }, { pUp, 45 }, { pDown, 40 }, { pTime, 55 }, { pHiLevel, 1.5f } } },
            { "Voice Forward",   { { pPull, 35 }, { pUp, 55 }, { pDown, 45 }, { pTime, 45 }, { pLoUp, 40 }, { pLoLevel, -2 }, { pMidUp, 120 }, { pHiDown, 130 }, { pFloor, -55 } } },
            { "Drum Bus Glue",   { { pPull, 35 }, { pUp, 30 }, { pDown, 65 }, { pTime, 40 }, { pLoDown, 120 }, { pHiUp, 80 } } },
            { "Pad Shimmer",     { { pPull, 55 }, { pUp, 75 }, { pDown, 40 }, { pTime, 80 }, { pHiUp, 150 }, { pHiLevel, 2 }, { pLoLevel, -1.5f } } },
            { "Ristretto",       { { pPull, 70 }, { pUp, 40 }, { pDown, 85 }, { pTime, 25 }, { pMidDown, 130 } } },
            { "Double Shot",     { { pPull, 100 }, { pUp, 70 }, { pDown, 70 }, { pTime, 50 } } },
            { "Lungo",           { { pPull, 45 }, { pUp, 60 }, { pDown, 35 }, { pTime, 90 }, { pFloor, -66 } } },
            { "Sci-fi Grit",     { { pPull, 85 }, { pUp, 90 }, { pDown, 80 }, { pTime, 10 }, { pHiUp, 170 }, { pMidLevel, 1.5f }, { pFloor, -70 } } },
            { "Riser Lift",      { { pPull, 60 }, { pUp, 85 }, { pDown, 45 }, { pTime, 60 }, { pHiUp, 140 }, { pLoUp, 60 } } },
            { "Impact Bloom",    { { pPull, 65 }, { pUp, 80 }, { pDown, 55 }, { pTime, 70 }, { pLoUp, 130 }, { pLoLevel, 1.5f }, { pFloor, -64 } } },
            { "UI Crisp",        { { pPull, 50 }, { pUp, 50 }, { pDown, 60 }, { pTime, 20 }, { pLoUp, 30 }, { pLoLevel, -3 }, { pHiUp, 130 }, { pHiLevel, 1 } } },
            // 2.1.0: presets that move the bands' own lines
            { "Whisper Lift",    { { pPull, 60 }, { pUp, 75 }, { pDown, 30 }, { pTime, 55 }, { pLoUp, 0 }, { pFloor, -66 }, { pLoUpLine, -60 }, { pMidUpLine, -28 }, { pHiUpLine, -34 }, { pMidDownLine, -14 }, { pHiDownLine, -20 } } },
            { "Room Behind the Drums", { { pPull, 55 }, { pUp, 85 }, { pDown, 20 }, { pTime, 20 }, { pLoUp, 40 }, { pFloor, -62 }, { pMidUpLine, -24 }, { pHiUpLine, -28 }, { pLoDownLine, -8 }, { pMidDownLine, -8 }, { pHiDownLine, -10 } } },
            { "Hold the Boom",   { { pPull, 100 }, { pUp, 0 }, { pDown, 80 }, { pTime, 60 }, { pXLo, 140 }, { pLoDownLine, -34 }, { pMidDownLine, 0 }, { pHiDownLine, 0 } } },
            { "Tame the Harsh Top", { { pPull, 100 }, { pUp, 0 }, { pDown, 70 }, { pTime, 25 }, { pXHi, 3500 }, { pLoDownLine, 0 }, { pMidDownLine, 0 }, { pHiDownLine, -42 } } },
            { "Footstep Detail", { { pPull, 65 }, { pUp, 90 }, { pDown, 45 }, { pTime, 30 }, { pLoUp, 0 }, { pFloor, -72 }, { pMidUpLine, -30 }, { pHiUpLine, -26 }, { pMidDownLine, -18 }, { pHiDownLine, -18 } } },
            { "Trailer Slab",    { { pPull, 90 }, { pUp, 80 }, { pDown, 90 }, { pTime, 35 }, { pLoLevel, 1.5f }, { pLoUpLine, -30 }, { pMidUpLine, -32 }, { pHiUpLine, -36 }, { pLoDownLine, -28 }, { pMidDownLine, -30 }, { pHiDownLine, -34 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pPull: return "How much of the squeezed sound is in the output. 0 is your sound as it was (the bands add back flat); 100 is all crema.";
            case pUp: return "Upward compression in all three bands: quiet detail under each band's line is lifted toward it (up to 4:1, at most +24 dB, never below Floor).";
            case pDown: return "Downward compression in all three bands: what goes over each band's line is pressed down (up to 20:1).";
            case pTime: return "How quickly it grabs and lets go. Low is fast and gritty (0.5 ms attack, 20 ms release); high is slow and smooth (50 ms, 800 ms). The low band is a little slower, the high band a little quicker.";
            case pShot: return "Pulls a shot: Pull goes to 100% in about 150 ms, and back to its own setting in about 400 ms when you let go. Automate it for a moment of full crema.";
            case pLoLevel: return "The low band's level after the squeeze (below Low Split).";
            case pMidLevel: return "The mid band's level after the squeeze.";
            case pHiLevel: return "The high band's level after the squeeze (above High Split).";
            case pLoUp: return "How much of Up the low band gets (100% = the same as the others, 200% = twice).";
            case pMidUp: return "How much of Up the mid band gets.";
            case pHiUp: return "How much of Up the high band gets.";
            case pLoDown: return "How much of Down the low band gets.";
            case pMidDown: return "How much of Down the mid band gets.";
            case pHiDown: return "How much of Down the high band gets.";
            case pXLo: return "Where the low band ends and the mid starts (24 dB per octave crossovers that add back flat).";
            case pXHi: return "Where the mid band ends and the high starts.";
            case pSolo: return "Hear one band alone (with Pull and its level as set).";
            case pInput: return "How hard your sound is pushed into the squeeze (the clean part is left alone). More pushes more of it over the Down line and less under the Up line.";
            case pFloor: return "Nothing quieter than this is lifted, so room noise and tails do not swell up in the gaps.";
            case pLink: return "Linked: both channels move together (the image stays put). Dual: each channel is squeezed on its own (wider, less steady).";
            case pMatch: return "Keeps the squeezed sound about as loud as your sound (slowly, up to 12 dB either way), so Pull changes the texture, not the level.";
            case pDelta: return "Plays only what Crema adds or takes away (the output minus your sound).";
            case pOutput: return "Output level.";
            case pCeiling: return "The most the output may reach (a 1.5 ms look-ahead limiter).";
            case pLoUpLine: case pMidUpLine: case pHiUpLine: return "This band's Up line: sound quieter than this is lifted toward it (never below Floor). It cannot pass the Down line.";
            case pLoDownLine: case pMidDownLine: case pHiDownLine: return "This band's Down line: sound louder than this is pressed down toward it.";
            default: return "";
        }
    }
}
