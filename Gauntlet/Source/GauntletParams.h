#pragma once

// Gauntlet parameter table and presets.
//
// Four effects, each one a small game you play with the mouse. Nothing plays
// by itself: when nobody is playing, every game rests and lets the sound pass.

#include "SkParams.h"
#include <cmath>
#include <algorithm>

namespace gnt
{
    enum ParamIndex
    {
        pSlot1, pSlot2, pSlot3, pSlot4,
        // Ricochet (delay): bat the wisp, every bounce is an echo
        pRcSync, pRcDiv, pRcEcho, pRcQuant, pRcGrain, pRcFeedback, pRcSpeed, pRcTone, pRcMix,
        // Fishing (filter): the hook's depth is the cutoff
        pFsType, pFsDepth, pFsRes, pFsFight, pFsGroove, pFsMix,
        // Alchemy Cauldron (saturation): what's in the pot is the sound
        pCdHeat, pCdBoil, pCdCool, pCdTone, pCdMix,
        // Dice Tower (stutter): roll, keep, roll again
        pDcLands, pDcSmooth, pDcMix,
        // ??? (the Hungering Rune)
        pRnDemand, pRnBite, pRnEat, pRnMix,
        // Output
        pWidth, pMix, pOutput, pCeiling,
        pDcLoop,
        kNumParams
    };

    enum Game { gameOff = 0, gameRicochet, gameFishing, gameCauldron, gameDice, gameRune, numGames };

    // Editor -> engine events (SkProcessorBase::postEvent)
    enum Event
    {
        evRcHit = 1,     // a = x (0..1), b = surface (0 top, 1 side, 2 paddle, 3 rune), c = energy
        evFsLine,        // a = hook depth (0..1), b = line tension (0..1), c = state (FishState)
        evFsLanded,      // a = size (0..1)
        evCdAdd,         // a = ingredient, b = amount
        evCdStir,        // a = stirring speed (0..1)
        evCdEmpty,
        evDcRoll,        // a, b, c = the three faces
        evDcCancel,
        evRnBite,        // a = multiplier tier (0..6)
        evRnState,       // a = its hunger (0..1), b = tier (0..6), c = 1 awake / 0 asleep
        evRnDevour       // it fell behind: it eats the sound
    };

    enum FishState { fsIdle = 0, fsCasting, fsWaiting, fsBite, fsFight, fsLanded, fsSnapped };

    inline const char* const kGames[]    = { "Off", "Wisp Circle", "Drowned Well", "Brazier", "Bone Casting", "???" };
    inline const char* const kBites[]    = { "1/32", "1/16", "1/8", "1/4" };
    inline const char* const kDivs[]     = { "1/2", "1/4", "1/4 D", "1/8", "1/8 D", "1/8 T", "1/16" };
    inline const char* const kQuant[]    = { "Free", "1/8", "1/16", "1/32" };
    inline const char* const kFsTypes[]  = { "Low-pass", "Band-pass", "High-pass" };
    inline const char* const kGroove[]   = { "Free", "1/4", "1/8", "1/16" };
    inline const char* const kLands[]    = { "1/8", "Beat", "2 Beats", "Bar" };
    inline const char* const kIngredients[] = { "Ember", "Bone", "Frost", "Venom", "Moss" };

    // The fishing filter's cutoff for a hook depth (0 = surface, 1 = the bottom).
    inline double fishCutoff (int type, double range, double d)
    {
        d = d < 0.0 ? 0.0 : (d > 1.0 ? 1.0 : d);
        const double darkest = std::exp (std::log (2400.0) + (std::log (110.0) - std::log (2400.0)) * range);
        if (type == 2) return 20.0 * std::pow (std::exp (std::log (500.0) + (std::log (7000.0) - std::log (500.0)) * range) / 20.0, d);
        if (type == 1) return 7000.0 * std::pow (std::max (160.0, darkest) / 7000.0, d);
        return 19000.0 * std::pow (darkest / 19000.0, d);
    }

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("slot1", "Slot 1", kGames, gameFishing),
        sk::choice ("slot2", "Slot 2", kGames, gameCauldron),
        sk::choice ("slot3", "Slot 3", kGames, gameDice),
        sk::choice ("slot4", "Slot 4", kGames, gameRicochet),

        sk::toggle ("rcSync",     "Echo Sync",         true),
        sk::choice ("rcDiv",      "Echo Note",         kDivs, 4),
        sk::cont   ("rcEcho",     "Echo Time",         20.0f, 2000.0f, 1.0f, 375.0f, 0, "ms", 400.0f),
        sk::choice ("rcQuant",    "Bounce Grid",       kQuant, 2),
        sk::cont   ("rcGrain",    "Grain Length",      20.0f, 2000.0f, 1.0f, 220.0f, 0, "ms", 220.0f),
        sk::cont   ("rcFeedback", "Ricochet Feedback", 0.0f, 95.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("rcSpeed",    "Ball Speed",        0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("rcTone",     "Ricochet Tone",     -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("rcMix",      "Ricochet Mix",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),

        sk::choice ("fsType",     "Filter Type",       kFsTypes, 0),
        sk::cont   ("fsDepth",    "Depth Range",       0.0f, 100.0f, 1.0f, 75.0f, 0, "%"),
        sk::cont   ("fsRes",      "Line Resonance",    0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("fsFight",    "Fish Strength",     0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("fsGroove",   "Tug Groove",        kGroove, 2),
        sk::cont   ("fsMix",      "Fishing Mix",       0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),

        sk::cont   ("cdHeat",     "Base Heat",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("cdBoil",     "Boil Over",         0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("cdCool",     "Cooling Time",      2.0f, 60.0f, 0.1f, 12.0f, 1, "s", 12.0f),
        sk::cont   ("cdTone",     "Brew Tone",         -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("cdMix",      "Cauldron Mix",      0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),

        sk::choice ("dcLands",    "Lands On",          kLands, 1),
        sk::cont   ("dcSmooth",   "Smoothing",         0.5f, 20.0f, 0.1f, 3.0f, 1, "ms", 4.0f),
        sk::cont   ("dcMix",      "Dice Mix",          0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),

        sk::cont   ("rnDemand",   "??? Hunger",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("rnBite",     "??? Bite",          kBites, 1),
        sk::cont   ("rnEat",      "??? Devour",        0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("rnMix",      "??? Mix",           0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),

        sk::cont   ("width",      "Width",             0.0f, 150.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("mix",        "Dry/Wet",           0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",     "Output",            -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",    "Ceiling",           -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::toggle ("dcLoop",     "Keep Playing",      false),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "The Coven",     { { pRcDiv, 4 }, { pRcMix, 45 }, { pCdHeat, 10 }, { pFsRes, 45 } } },
            { "Wisp Circle",     { { pSlot1, gameRicochet }, { pSlot2, gameOff }, { pSlot3, gameOff }, { pSlot4, gameOff },
                                    { pRcDiv, 3 }, { pRcQuant, 2 }, { pRcFeedback, 55 }, { pRcGrain, 160 }, { pRcMix, 55 } } },
            { "Slow Ping",        { { pSlot1, gameRicochet }, { pSlot2, gameOff }, { pSlot3, gameOff }, { pSlot4, gameOff },
                                    { pRcDiv, 1 }, { pRcQuant, 1 }, { pRcSpeed, 15 }, { pRcGrain, 420 }, { pRcFeedback, 35 }, { pRcTone, -30 } } },
            { "Drowned Well",     { { pSlot1, gameFishing }, { pSlot2, gameOff }, { pSlot3, gameOff }, { pSlot4, gameOff },
                                    { pFsDepth, 80 }, { pFsRes, 55 }, { pFsFight, 55 } } },
            { "The Deep Line",  { { pSlot1, gameFishing }, { pSlot2, gameRicochet }, { pSlot3, gameOff }, { pSlot4, gameOff },
                                    { pFsDepth, 100 }, { pFsRes, 70 }, { pFsGroove, 3 }, { pRcDiv, 2 }, { pRcMix, 35 } } },
            { "Rising Dark",        { { pSlot1, gameFishing }, { pSlot2, gameOff }, { pSlot3, gameOff }, { pSlot4, gameOff },
                                    { pFsType, 2 }, { pFsDepth, 70 }, { pFsRes, 35 } } },
            { "Witch's Brew",     { { pSlot1, gameCauldron }, { pSlot2, gameOff }, { pSlot3, gameOff }, { pSlot4, gameOff },
                                    { pCdHeat, 15 }, { pCdBoil, 60 }, { pCdCool, 20 } } },
            { "Slow Embers",      { { pSlot1, gameCauldron }, { pSlot2, gameOff }, { pSlot3, gameOff }, { pSlot4, gameOff },
                                    { pCdHeat, 20 }, { pCdBoil, 10 }, { pCdCool, 60 }, { pCdTone, -20 } } },
            { "Bone Reading",      { { pSlot1, gameDice }, { pSlot2, gameOff }, { pSlot3, gameOff }, { pSlot4, gameOff }, { pDcLands, 1 } } },
            { "Ill Omens",       { { pSlot1, gameDice }, { pSlot2, gameCauldron }, { pSlot3, gameOff }, { pSlot4, gameOff },
                                    { pDcLands, 0 }, { pDcSmooth, 1.5f }, { pCdHeat, 25 } } },
            { "Endless Stutter",  { { pSlot1, gameDice }, { pSlot2, gameOff }, { pSlot3, gameOff }, { pSlot4, gameOff }, { pDcLands, 1 }, { pDcLoop, 1 } } },
            { "Swarm of Wisps",   { { pSlot1, gameRicochet }, { pSlot2, gameOff }, { pSlot3, gameOff }, { pSlot4, gameOff },
                                    { pRcDiv, 5 }, { pRcQuant, 3 }, { pRcSpeed, 70 }, { pRcGrain, 90 }, { pRcFeedback, 30 }, { pRcMix, 50 } } },
            { "Long Grains",      { { pSlot1, gameRicochet }, { pSlot2, gameOff }, { pSlot3, gameOff }, { pSlot4, gameOff },
                                    { pRcDiv, 1 }, { pRcQuant, 1 }, { pRcSpeed, 20 }, { pRcGrain, 1600 }, { pRcFeedback, 25 }, { pRcTone, -20 }, { pRcMix, 55 } } },
            { "Full Gauntlet",    { { pRcFeedback, 45 }, { pRcMix, 45 }, { pFsRes, 50 }, { pCdHeat, 10 }, { pCdBoil, 50 } } },
            { "The Hungering Maw", { { pSlot1, gameRune }, { pSlot2, gameCauldron }, { pSlot3, gameOff }, { pSlot4, gameOff },
                                    { pRnDemand, 60 }, { pRnBite, 1 }, { pRnMix, 70 }, { pCdHeat, 25 }, { pCdBoil, 40 } } },
            { "Void Devourer",    { { pSlot1, gameRune }, { pSlot2, gameOff }, { pSlot3, gameOff }, { pSlot4, gameOff },
                                    { pRnDemand, 85 }, { pRnBite, 0 }, { pRnEat, 1 }, { pRnMix, 85 } } },
            { "The Complete Rite", { { pSlot1, gameRicochet }, { pSlot2, gameFishing }, { pSlot3, gameCauldron }, { pSlot4, gameRune },
                                    { pRcDiv, 3 }, { pRcMix, 35 }, { pFsDepth, 60 }, { pFsRes, 40 }, { pCdHeat, 15 }, { pRnDemand, 50 }, { pRnMix, 40 } } },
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
            case pRcSync: return "Echo time as a note value of the host tempo.";
            case pRcDiv: return "The echo's note value when synced.";
            case pRcEcho: return "How far back each echo reaches when not synced.";
            case pRcQuant: return "Strikes fire on this grid, so the echoes stay in time. Free: the moment a wisp hits.";
            case pRcGrain: return "How long each echo lasts.";
            case pRcFeedback: return "How much of the echoes go back into the delay.";
            case pRcSpeed: return "How fast the wisps fly. Faster: more strikes, busier echoes.";
            case pRcTone: return "Darker or brighter echoes.";
            case pRcMix: return "How much of the Wisp Circle you hear.";
            case pFsType: return "The filter the hook drives: low-pass, band-pass or high-pass.";
            case pFsDepth: return "How dark it gets at the bottom of the well.";
            case pFsRes: return "The filter's resonance. In the fight it builds as you bind the creature, and squeals when it escapes your light.";
            case pFsFight: return "How wild what you hook is: it darts further and faster (dragging the filter with it) and your light is smaller. Deeper casts hook wilder things too.";
            case pFsGroove: return "The creature darts on this note value of the tempo, so the filter jumps in time.";
            case pFsMix: return "How much of the Well you hear.";
            case pCdHeat: return "Heat the fire keeps even when nobody stokes it: a little drive all the time.";
            case pCdBoil: return "When the fire runs too hot it hungers: feedback and crackle.";
            case pCdCool: return "How long the offerings and the heat take to fade.";
            case pCdTone: return "Darker or brighter fire.";
            case pCdMix: return "How much of the Brazier you hear.";
            case pDcLands: return "A cast takes effect at the next one of these.";
            case pDcSmooth: return "Fade length at each repeat's edges.";
            case pDcMix: return "How much Bone Casting you hear.";
            case pDcLoop: return "Off: a cast plays for its hold, then stops. On: it keeps playing, taking a fresh slice every hold, until you cast again or right-click the altar.";
            case pRnDemand: return "How fast its hunger grows.";
            case pRnBite: return "How long each bite is (every click bites the sound, on the beat).";
            case pRnEat: return "How hard it eats the sound when you fall behind.";
            case pRnMix: return "How much of it you hear.";
            case pWidth: return "Stereo width of the whole chain.";
            case pMix: return "Dry input against the whole chain.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
