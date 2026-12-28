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
        // 2.3.0: the squeezed part's colour, and lines that follow how loud the sound is
        pRoast, pFollow,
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
        sk::cont ("roast",    "Roast",        -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("follow", "Follow Level",  true),     // off in a session or user preset from before 2.3.0 (CremaTraits::upgradeState, upgradePreset)
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            // 2.3.0: 16 presets with one job each, in place of 19 that sounded alike. kPresetLines below has a sentence for each, in this order.
            { "House Blend", {} },
            { "Loud and Close", { { pPull, 100 }, { pUp, 80 }, { pDown, 80 }, { pTime, 50 } } },
            { "Lift the Quiet Parts", { { pPull, 100 }, { pUp, 90 }, { pDown, 0 }, { pTime, 40 }, { pLoUpLine, -34 }, { pMidUpLine, -24 }, { pHiUpLine, -28 }, { pLoDownLine, 0 }, { pMidDownLine, 0 }, { pHiDownLine, 0 }, { pFloor, -62 }, { pLoUp, 60 }, { pOutput, -1 } } },
            { "Flatten the Hits", { { pPull, 100 }, { pUp, 0 }, { pDown, 100 }, { pTime, 3 }, { pLoDownLine, -24 }, { pMidDownLine, -26 }, { pHiDownLine, -30 }, { pOutput, 1 } } },
            { "Hits Jump Out", { { pPull, 100 }, { pUp, 0 }, { pDown, 85 }, { pTime, 72 }, { pLoDownLine, -28 }, { pMidDownLine, -32 }, { pHiDownLine, -38 }, { pHiLevel, 1.5f }, { pLoLevel, 1.5f } } },
            { "Pump and Breathe", { { pPull, 100 }, { pUp, 70 }, { pDown, 100 }, { pTime, 42 }, { pXLo, 60 }, { pXHi, 8000 }, { pLoUpLine, -40 }, { pMidUpLine, -34 }, { pHiUpLine, -40 }, { pLoDownLine, -18 }, { pMidDownLine, -28 }, { pHiDownLine, -34 }, { pLoLevel, 3 }, { pFloor, -56 }, { pOutput, 1 } } },
            { "Voice Up Close", { { pPull, 80 }, { pUp, 70 }, { pDown, 70 }, { pTime, 45 }, { pXLo, 160 }, { pXHi, 4000 }, { pLoUp, 0 }, { pLoLevel, -5 }, { pMidUpLine, -32 }, { pMidDownLine, -24 }, { pHiUpLine, -44 }, { pHiDownLine, -34 }, { pMidLevel, 1 }, { pHiLevel, 3 }, { pFloor, -54 }, { pOutput, 1.5f } } },
            { "Room Behind the Drums", { { pPull, 75 }, { pUp, 100 }, { pDown, 70 }, { pTime, 8 }, { pXHi, 5000 }, { pLoUp, 0 }, { pFloor, -66 }, { pMidUpLine, -16 }, { pHiUpLine, -34 }, { pLoDownLine, -14 }, { pMidDownLine, -16 }, { pHiDownLine, -26 }, { pLoLevel, -3 }, { pMidLevel, 3 }, { pHiLevel, -6 }, { pOutput, -1 } } },
            { "Footstep Detail", { { pPull, 85 }, { pUp, 100 }, { pDown, 75 }, { pTime, 10 }, { pLoUp, 0 }, { pLoLevel, -6 }, { pFloor, -74 }, { pMidUpLine, -34 }, { pHiUpLine, -26 }, { pMidDownLine, -22 }, { pHiDownLine, -24 }, { pHiLevel, 1 }, { pOutput, -1 } } },
            { "Tail Bloom", { { pPull, 100 }, { pUp, 100 }, { pDown, 0 }, { pTime, 88 }, { pLoUp, 130 }, { pLoUpLine, -10 }, { pMidUpLine, -20 }, { pHiUpLine, -34 }, { pLoDownLine, 0 }, { pMidDownLine, 0 }, { pHiDownLine, 0 }, { pFloor, -70 }, { pLoLevel, 4 }, { pHiLevel, -5 }, { pOutput, -1.5f } } },
            { "Hold the Boom", { { pPull, 100 }, { pUp, 0 }, { pDown, 90 }, { pTime, 60 }, { pXLo, 140 }, { pLoDownLine, -32 }, { pMidDownLine, 0 }, { pHiDownLine, 0 }, { pMatch, 0 } } },
            { "Tame the Harsh Top", { { pPull, 100 }, { pUp, 0 }, { pDown, 80 }, { pTime, 25 }, { pXHi, 3000 }, { pLoDownLine, 0 }, { pMidDownLine, 0 }, { pHiDownLine, -46 } } },
            { "Thick and Dark", { { pPull, 100 }, { pUp, 40 }, { pDown, 60 }, { pTime, 50 }, { pXLo, 120 }, { pLoUpLine, -30 }, { pLoDownLine, -20 }, { pMidDownLine, -26 }, { pLoLevel, 2 }, { pHiLevel, 1 }, { pRoast, 85 } } },
            { "Air on Top", { { pPull, 90 }, { pUp, 60 }, { pDown, 30 }, { pTime, 65 }, { pXHi, 3000 }, { pLoUp, 0 }, { pMidUp, 30 }, { pHiUp, 170 }, { pHiUpLine, -34 }, { pLoLevel, -2 }, { pHiLevel, 2 }, { pMidDownLine, -14 }, { pLoDownLine, -10 }, { pHiDownLine, -24 }, { pRoast, -90 }, { pOutput, -1 } } },
            { "Crushed to Grit", { { pPull, 100 }, { pUp, 100 }, { pDown, 100 }, { pTime, 0 }, { pXLo, 200 }, { pXHi, 1500 }, { pLoUpLine, -34 }, { pMidUpLine, -32 }, { pHiUpLine, -32 }, { pLoDownLine, -32 }, { pMidDownLine, -32 }, { pHiDownLine, -32 }, { pFloor, -72 }, { pMidLevel, 3 }, { pRoast, 60 }, { pOutput, -1 } } },
            { "Trailer Slab", { { pPull, 95 }, { pUp, 80 }, { pDown, 90 }, { pTime, 35 }, { pLoLevel, 3 }, { pLoUpLine, -30 }, { pMidUpLine, -32 }, { pHiUpLine, -36 }, { pLoDownLine, -24 }, { pMidDownLine, -26 }, { pHiDownLine, -32 }, { pRoast, 25 } } },
        };
        return p;
    }

    // what each preset does, in a sentence (the window shows it while the preset is untouched)
    inline const char* const kPresetLines[] =
    {
        "A little thicker and closer. A good place to start.",   // House Blend
        "The full squeeze in all three bands: everything loud, everything near.",   // Loud and Close
        "Only the quiet detail comes up. What is loud is left alone.",   // Lift the Quiet Parts
        "The strike is pressed into the body, so nothing sticks out.",   // Flatten the Hits
        "The strike comes through sharp, and what follows is pushed down behind it.",   // Hits Jump Out
        "The sound ducks and swells after every hit.",   // Pump and Breathe
        "Speech near the ear: less chest, more words and air.",   // Voice Up Close
        "The room comes up between the hits.",   // Room Behind the Drums
        "Scuffs, cloth and grit come forward, and the thump steps back.",   // Footstep Detail
        "The hit stays, and a dark tail swells after it.",   // Tail Bloom
        "Only the lows are held. The rest is left alone.",   // Hold the Boom
        "Only the top is pressed, when it gets sharp.",   // Tame the Harsh Top
        "Heavy lows and low mids under a soft top.",   // Thick and Dark
        "A new shine made from the mids, with less weight below.",   // Air on Top
        "Flat, noisy and broken up.",   // Crushed to Grit
        "Big, dense and all at the front.",   // Trailer Slab
    };
    inline const char* presetLine (int i) { return i >= 0 && i < (int) (sizeof (kPresetLines) / sizeof (kPresetLines[0])) ? kPresetLines[i] : ""; }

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
            case pRoast: return "The colour of the squeezed sound. 0 adds none. Toward dark (right) lows and mids thicken and the top folds down; toward light (left) a new top is made from the mids, with less weight below.";
            case pFollow: return "The lines move with how loud your sound is, so a setting does the same to a quiet sound as to a loud one. It holds in the gaps and comes down when a quieter part stays. Floor moves half as far. Off: the lines stay at the levels they show.";
            case pLoUpLine: case pMidUpLine: case pHiUpLine: return "This band's Up line: sound quieter than this is lifted toward it (never below Floor). It cannot pass the Down line.";
            case pLoDownLine: case pMidDownLine: case pHiDownLine: return "This band's Down line: sound louder than this is pressed down toward it.";
            default: return "";
        }
    }
}
