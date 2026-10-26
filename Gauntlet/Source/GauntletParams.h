#pragma once

// Gauntlet parameter table and presets.

#include "SkParams.h"

namespace gnt
{
    enum ParamIndex
    {
        pSlot1, pSlot2, pSlot3, pSlot4,
        // Ricochet (delay)
        pRcMode, pRcSync, pRcRate, pRcDiv, pRcPattern, pRcEcho, pRcGrain, pRcFeedback, pRcBounce, pRcGravity, pRcBumper, pRcTone, pRcMix,
        // Fishing (filter)
        pFsAuto, pFsType, pFsCast, pFsReel, pFsBite, pFsFight, pFsRes, pFsBob, pFsMix,
        // Alchemy Cauldron (saturation)
        pCdHeat, pCdEmber, pCdBone, pCdFrost, pCdVenom, pCdMoss, pCdStir, pCdBoil, pCdDissolve, pCdTone, pCdMix,
        // Dice Tower (stutter / repeat)
        pDcDice, pDcEvery, pDcLuck, pDcHold, pDcSmooth, pDcMix,
        // Output
        pWidth, pMix, pOutput, pCeiling,
        kNumParams
    };

    enum Game { gameOff = 0, gameRicochet, gameFishing, gameCauldron, gameDice, numGames };

    enum Command { cmdDropBall = 0, cmdNudge, cmdFishAction, cmdIngredient0, cmdIngredient1, cmdIngredient2, cmdIngredient3,
                   cmdIngredient4, cmdRoll };

    inline const char* const kGames[]    = { "Off", "Ricochet", "Fishing", "Cauldron", "Dice Tower" };
    inline const char* const kRcModes[]  = { "Pinball", "Drop" };
    inline const char* const kDivs[]     = { "1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" };
    inline const char* const kPatterns[] = { "1 : 1", "1 : 2", "2 : 1", "2 : 3", "3 : 2", "1 : 3", "3 : 4" };
    inline const char* const kFsTypes[]  = { "Low-pass", "Band-pass", "High-pass" };
    inline const char* const kEvery[]    = { "1/2 beat", "1 beat", "2 beats", "1 bar", "2 bars" };
    inline const char* const kIngredients[] = { "Ember", "Bone", "Frost", "Venom", "Moss" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("slot1", "Slot 1", kGames, gameDice),
        sk::choice ("slot2", "Slot 2", kGames, gameCauldron),
        sk::choice ("slot3", "Slot 3", kGames, gameFishing),
        sk::choice ("slot4", "Slot 4", kGames, gameRicochet),

        sk::choice ("rcMode",     "Ricochet Mode",     kRcModes, 0),
        sk::toggle ("rcSync",     "Ricochet Sync",     true),
        sk::cont   ("rcRate",     "Ricochet Rate",     0.25f, 16.0f, 0.01f, 4.0f, 2, "Hz", 3.0f),
        sk::choice ("rcDiv",      "Ricochet Division", kDivs, 1),
        sk::choice ("rcPattern",  "Bounce Pattern",    kPatterns, 3),
        sk::cont   ("rcEcho",     "Echo Time",         20.0f, 2000.0f, 1.0f, 375.0f, 0, "ms", 400.0f),
        sk::cont   ("rcGrain",    "Grain Length",      20.0f, 800.0f, 1.0f, 180.0f, 0, "ms", 180.0f),
        sk::cont   ("rcFeedback", "Ricochet Feedback", 0.0f, 95.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("rcBounce",   "Bounciness",        30.0f, 98.0f, 1.0f, 78.0f, 0, "%"),
        sk::cont   ("rcGravity",  "Gravity",           0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("rcBumper",   "Bumper",            0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("rcTone",     "Ricochet Tone",     -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("rcMix",      "Ricochet Mix",      0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),

        sk::toggle ("fsAuto",     "Auto Fish",         true),
        sk::choice ("fsType",     "Filter Type",       kFsTypes, 0),
        sk::cont   ("fsCast",     "Cast Depth",        5.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("fsReel",     "Reel Speed",        0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("fsBite",     "Bite Rate",         1.0f, 60.0f, 0.1f, 10.0f, 1, "/min", 10.0f),
        sk::cont   ("fsFight",    "Fish Fight",        0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont   ("fsRes",      "Line Resonance",    0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("fsBob",      "Bobbing",           0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("fsMix",      "Fishing Mix",       0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),

        sk::cont   ("cdHeat",     "Heat",              0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("cdEmber",    "Ember (tube)",      0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("cdBone",     "Bone (fuzz)",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("cdFrost",    "Frost (fold)",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("cdVenom",    "Venom (octave)",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("cdMoss",     "Moss (tape)",       0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("cdStir",     "Stir",              0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::cont   ("cdBoil",     "Boil Over",         0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont   ("cdDissolve", "Dissolve Time",     0.2f, 10.0f, 0.01f, 2.0f, 2, "s", 2.0f),
        sk::cont   ("cdTone",     "Brew Tone",         -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("cdMix",      "Cauldron Mix",      0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),

        sk::cont   ("dcDice",     "Dice",              1.0f, 3.0f, 1.0f, 3.0f, 0, ""),
        sk::choice ("dcEvery",    "Roll Every",        kEvery, 1),
        sk::cont   ("dcLuck",     "Luck",              0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("dcHold",     "Hold",              0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("dcSmooth",   "Smoothing",         0.5f, 20.0f, 0.1f, 3.0f, 1, "ms", 4.0f),
        sk::cont   ("dcMix",      "Dice Mix",          0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),

        sk::cont   ("width",      "Width",             0.0f, 150.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("mix",        "Dry/Wet",           0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",     "Output",            -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",    "Ceiling",           -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Arcade Night",      { { pRcPattern, 3 }, { pRcMix, 40 }, { pCdHeat, 45 }, { pCdEmber, 60 }, { pCdMoss, 30 }, { pDcLuck, 30 }, { pFsCast, 55 } } },
            { "Pinball Wizard",    { { pSlot1, gameRicochet }, { pSlot2, gameOff }, { pSlot3, gameOff }, { pSlot4, gameOff }, { pRcPattern, 4 }, { pRcDiv, 3 },
                                     { pRcFeedback, 55 }, { pRcGrain, 120 }, { pRcBumper, 45 }, { pRcMix, 55 } } },
            { "Bouncing Ball",     { { pSlot1, gameRicochet }, { pSlot2, gameOff }, { pSlot3, gameOff }, { pSlot4, gameOff }, { pRcMode, 1 }, { pRcEcho, 600 },
                                     { pRcBounce, 72 }, { pRcGrain, 90 }, { pRcFeedback, 0 }, { pRcMix, 60 } } },
            { "Gone Fishing",      { { pSlot1, gameFishing }, { pSlot2, gameOff }, { pSlot3, gameOff }, { pSlot4, gameOff }, { pFsCast, 80 }, { pFsRes, 55 },
                                     { pFsFight, 70 }, { pFsBite, 14 } } },
            { "Deep Sea Angler",   { { pSlot1, gameFishing }, { pSlot2, gameRicochet }, { pSlot3, gameOff }, { pSlot4, gameOff }, { pFsCast, 100 }, { pFsRes, 70 },
                                     { pFsReel, 25 }, { pFsBob, 70 }, { pRcEcho, 750 }, { pRcMix, 35 } } },
            { "Witch's Brew",      { { pSlot1, gameCauldron }, { pSlot2, gameOff }, { pSlot3, gameOff }, { pSlot4, gameOff }, { pCdHeat, 65 }, { pCdEmber, 40 },
                                     { pCdBone, 35 }, { pCdVenom, 30 }, { pCdStir, 55 }, { pCdBoil, 45 } } },
            { "Frostbite Fold",    { { pSlot1, gameCauldron }, { pSlot2, gameRicochet }, { pSlot3, gameOff }, { pSlot4, gameOff }, { pCdHeat, 55 }, { pCdEmber, 0 },
                                     { pCdFrost, 80 }, { pCdMoss, 0 }, { pCdTone, 30 }, { pRcMix, 30 } } },
            { "Tape Moss",         { { pSlot1, gameCauldron }, { pSlot2, gameOff }, { pSlot3, gameOff }, { pSlot4, gameOff }, { pCdHeat, 35 }, { pCdEmber, 30 },
                                     { pCdMoss, 90 }, { pCdStir, 0 }, { pCdBoil, 0 }, { pCdTone, -25 } } },
            { "Loaded Dice",       { { pSlot1, gameDice }, { pSlot2, gameOff }, { pSlot3, gameOff }, { pSlot4, gameOff }, { pDcLuck, 65 }, { pDcEvery, 1 } } },
            { "Snake Eyes Glitch", { { pSlot1, gameDice }, { pSlot2, gameCauldron }, { pSlot3, gameOff }, { pSlot4, gameOff }, { pDcLuck, 85 }, { pDcEvery, 0 },
                                     { pDcSmooth, 1.5f }, { pCdHeat, 60 }, { pCdBone, 50 }, { pCdEmber, 20 } } },
            { "Full Gauntlet",     { { pDcLuck, 45 }, { pCdHeat, 55 }, { pCdBone, 25 }, { pCdStir, 40 }, { pFsFight, 75 }, { pFsRes, 50 }, { pRcPattern, 4 },
                                     { pRcFeedback, 45 }, { pRcMix, 45 } } },
        };
        return p;
    }

    // One line of help per parameter (hover tooltips).
    inline const char* help (int p)
    {
        switch (p)
        {
            case pSlot1: return "The first game in the chain.";
            case pSlot2: return "The second game in the chain.";
            case pSlot3: return "The third game in the chain.";
            case pSlot4: return "The fourth game in the chain.";
            case pRcMode: return "Pinball: one endless ball, locked to the tempo. Drop: every input hit drops a ball that replays that moment on each bounce.";
            case pRcSync: return "Lock the ball's bounces to the host tempo.";
            case pRcRate: return "How fast the ball bounces when not synced.";
            case pRcDiv: return "The note value one bounce step lasts when synced.";
            case pRcPattern: return "How often it hits the side walls compared with the top and bottom: polyrhythms.";
            case pRcEcho: return "How far back each grain reaches. In Drop mode, the time to the first bounce.";
            case pRcGrain: return "How long each echo grain lasts.";
            case pRcFeedback: return "How much of the echoes go back into the delay.";
            case pRcBounce: return "How much height a dropped ball keeps on each bounce.";
            case pRcGravity: return "Pulls the pinball down so its path curves and the rhythm loosens.";
            case pRcBumper: return "A round bumper in the middle that knocks the ball off course.";
            case pRcTone: return "Darker or brighter echoes.";
            case pRcMix: return "How much Ricochet you hear.";
            case pFsAuto: return "The game plays itself: casts, strikes and reels. Off: click the map to cast and strike.";
            case pFsType: return "The filter the hook drives: low-pass, band-pass or high-pass.";
            case pFsCast: return "How deep the hook sinks: deeper is darker.";
            case pFsReel: return "How fast you reel in. Faster lands fish sooner but strains the line.";
            case pFsBite: return "How often a fish bites.";
            case pFsFight: return "How hard the fish pulls the cutoff around.";
            case pFsRes: return "The filter's resonance; line tension adds more.";
            case pFsBob: return "How much the bobber rides the waves while waiting.";
            case pFsMix: return "How much Fishing you hear.";
            case pCdHeat: return "Drive into the brew.";
            case pCdEmber: return "Warm, tube-like saturation.";
            case pCdBone: return "Hard, fuzzy clipping.";
            case pCdFrost: return "A glassy wavefolder.";
            case pCdVenom: return "Rectified buzz an octave up.";
            case pCdMoss: return "Soft tape saturation with a little wow.";
            case pCdStir: return "Rotates which ingredient dominates over time.";
            case pCdBoil: return "Feedback and popping bubbles when it runs hot.";
            case pCdDissolve: return "How long a dropped dose lasts.";
            case pCdTone: return "Darker or brighter brew.";
            case pCdMix: return "How much Cauldron you hear.";
            case pDcDice: return "1 die: slice length. 2: adds the effect. 3: adds how long it holds.";
            case pDcEvery: return "How often the dice roll.";
            case pDcLuck: return "The chance a roll does something.";
            case pDcHold: return "How long a repeat lasts when the third die isn't used.";
            case pDcSmooth: return "Fade length at each repeat's edges.";
            case pDcMix: return "How much Dice Tower you hear.";
            case pWidth: return "Stereo width of the whole chain.";
            case pMix: return "Dry input against the whole chain.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
