#pragma once

// Plate parameter table and presets.

#include "SkParams.h"

namespace plt
{
    enum ParamIndex
    {
        pGear, pMove, pPace, pEffort, pLoose, pWeight, pWear, pRustle,
        pStagger, pWidth,
        pTrigger, pSensitivity, pMoveOn, pStep,
        pSeed, pDry, pOutput, pCeiling,
        pVariations, pLength,
        pSamples,                       // 1.2: how much of the contacts, rustle and creaks are your own sounds
        kNumParams
    };

    enum Command { cmdStep = 0 };
    // your own sounds (3 banks of 4 slots): the contacts (clinks, thuds), the rustle (cloth, mail, leather) and the creaks
    constexpr int kSampleSlots = 12, kBanks = 3;
    constexpr int kBankFirst[kBanks] = { 0, 4, 8 };
    constexpr int kBankCount = 4;
    enum Gear { gPlate = 0, gMail, gLeather, gCloth, gCoins, gChains, gKeys, gSatchel, kNumGears };
    enum Move { mWalk = 0, mSneak, mRun, mFight, mIdle, mRide, kNumMoves };
    enum Trigger { tMove = 0, tHits, kNumTriggers };

    inline const char* const kGears[]    = { "Plate Armour", "Chainmail", "Leather Armour", "Cloth & Robes", "Coin Purse", "Chains & Shackles", "Keys & Buckles", "Satchel & Bottles" };
    inline const char* const kMoves[]    = { "Walk", "Sneak", "Run", "Fight", "Idle Shifting", "Ride" };
    inline const char* const kTriggers[] = { "Moving", "Input Hits" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("gear",        "Gear",        kGears, 0),
        sk::choice ("move",        "Movement",    kMoves, 0),
        sk::cont   ("pace",        "Pace",        30.0f, 200.0f, 1.0f, 100.0f, 0, "spm"),
        sk::cont   ("effort",      "Effort",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("loose",       "Looseness",   0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("weight",      "Weight",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("wear",        "Wear",        0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("rustle",      "Rustle",      0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("stagger",     "Stagger",     0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("width",       "Width",       0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::choice ("trigger",     "Trigger",     kTriggers, 0),
        sk::cont   ("sensitivity", "Sensitivity", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("move_on",     "Move", false),
        sk::toggle ("step",        "Step", false),
        sk::cont   ("seed",        "Seed",        1.0f, 9999.0f, 1.0f, 1.0f, 0, ""),
        sk::cont   ("dry",         "Dry",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("output",      "Output",      -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",     "Ceiling",     -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("variations", "Variations", 1.0f, 10.0f, 1.0f, 5.0f, 0, ""),
        sk::cont   ("length",     "Length",     2.0f, 30.0f, 1.0f, 8.0f, 0, "s"),
        sk::cont   ("samples",     "Your Sounds", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Knight on Patrol",     { { pGear, gPlate }, { pMove, mWalk }, { pPace, 78 }, { pEffort, 55 }, { pLoose, 45 }, { pWeight, 80 }, { pWear, 20 } } },
            { "Knight Charging",      { { pGear, gPlate }, { pMove, mRun }, { pPace, 100 }, { pEffort, 85 }, { pLoose, 70 }, { pWeight, 85 }, { pWear, 20 } } },
            { "Rusted Armour",        { { pGear, gPlate }, { pMove, mWalk }, { pPace, 70 }, { pEffort, 50 }, { pLoose, 70 }, { pWeight, 70 }, { pWear, 90 }, { pRustle, 75 } } },
            { "Chainmail Hauberk",    { { pGear, gMail }, { pMove, mWalk }, { pPace, 95 }, { pEffort, 55 }, { pLoose, 55 } } },
            { "Mail Skirmish",        { { pGear, gMail }, { pMove, mFight }, { pPace, 110 }, { pEffort, 80 }, { pLoose, 70 } } },
            { "Leather Scout",        { { pGear, gLeather }, { pMove, mSneak }, { pPace, 90 }, { pEffort, 35 }, { pLoose, 35 }, { pWear, 55 } } },
            { "Worn Leather Jerkin",  { { pGear, gLeather }, { pMove, mWalk }, { pPace, 96 }, { pEffort, 50 }, { pWear, 80 }, { pRustle, 70 } } },
            { "Robes in Corridor",    { { pGear, gCloth }, { pMove, mWalk }, { pPace, 88 }, { pEffort, 45 }, { pRustle, 85 }, { pLoose, 30 } } },
            { "Cloak in the Wind",    { { pGear, gCloth }, { pMove, mIdle }, { pPace, 70 }, { pEffort, 80 }, { pRustle, 90 }, { pLoose, 20 } } },
            { "Coin Purse Run",       { { pGear, gCoins }, { pMove, mRun }, { pPace, 105 }, { pEffort, 60 }, { pLoose, 65 } } },
            { "Treasure Hoard Shift", { { pGear, gCoins }, { pMove, mFight }, { pPace, 60 }, { pEffort, 85 }, { pLoose, 90 }, { pWeight, 70 } } },
            { "Prisoner's Chains",    { { pGear, gChains }, { pMove, mWalk }, { pPace, 62 }, { pEffort, 40 }, { pLoose, 75 }, { pWeight, 65 }, { pWear, 70 } } },
            { "Jailer's Keys",        { { pGear, gKeys }, { pMove, mWalk }, { pPace, 90 }, { pEffort, 45 }, { pLoose, 55 } } },
            { "Merchant's Satchel",   { { pGear, gSatchel }, { pMove, mWalk }, { pPace, 95 }, { pEffort, 55 }, { pLoose, 65 } } },
            { "Rider's Tack",         { { pGear, gKeys }, { pMove, mRide }, { pPace, 70 }, { pEffort, 65 }, { pLoose, 70 }, { pWeight, 60 } } },
            { "Fidgeting Guard",      { { pGear, gPlate }, { pMove, mIdle }, { pPace, 60 }, { pEffort, 40 }, { pLoose, 60 }, { pWeight, 60 }, { pWear, 40 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pSamples: return "How much of the gear's sound is your own recordings (load them in the settings). 100% uses only your sounds in a bank that has some; less mixes in the built-in synthesised sound. A bank with nothing loaded always uses the built-in sound.";
            case pGear: return "What is being worn or carried: plate armour (clank and slide), chainmail (a shimmer of tiny rings), leather (creak and thud), cloth (swish), a coin purse, chains, keys and buckles, or a satchel of bottles and tools.";
            case pMove: return "How the wearer moves: a walk, a sneak, a run, a fight (uneven bursts), idle shifting (an occasional adjustment), or riding (a quick two-beat bounce).";
            case pPace: return "Movements per minute. Each movement sets its own speed from this.";
            case pEffort: return "How hard the body moves: soft and slow to violent. More effort is louder and shakes more of the gear loose.";
            case pLoose: return "How loosely it all fits: a tight fit gives one clean contact, a loose one rattles on for a moment after every move.";
            case pWeight: return "Light to heavy: heavier gear is lower, rings longer and hits harder.";
            case pWear: return "New and well kept to old and rusted: old gear is duller, damped, and creaks and squeaks.";
            case pRustle: return "The continuous layer under the contacts: cloth swish, leather rub, mail shimmer, chain slide. It swells with every movement.";
            case pStagger: return "Human looseness: timing, force and pitch drift from move to move.";
            case pWidth: return "How far the left and right of the body sound.";
            case pTrigger: return "Moving: it moves by itself while the transport plays or Move is on. Input Hits: every hit on the track is one movement.";
            case pSensitivity: return "Input Hits: how quiet a hit on the track can be and still trigger a movement.";
            case pMoveOn: return "Start and stop moving by hand (it also moves whenever the host plays). Automate it to start at a set point.";
            case pStep: return "Automate this to make a single movement at a set point in your song (it goes when it turns on).";
            case pSeed: return "The random seed. The same seed and settings always give the same movement.";
            case pDry: return "Level of your own track (Input Hits: the track passes through when this is up).";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            case pVariations: return "How many variations the export renders, each with its own seed (the chip under the circle drags them all out at once).";
            case pLength: return "The length of each exported file, in seconds. Quiet at the end is trimmed.";
            default: return "";
        }
    }
}
