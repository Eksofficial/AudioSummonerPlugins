#pragma once

// Gnomicide parameter table and presets.

#include "SkParams.h"

namespace gnm
{
    enum ParamIndex
    {
        pHorde, pMood, pSqueak, pChatter, pBabble, pReact, pDistance,
        pHit, pSmash, pSmashLevel,
        pDry, pOutput, pCeiling,
        pMimic, pMoodSwing,
        kNumParams
    };

    enum Command { cmdSmash = 0, cmdScatter };
    enum Event { evHappy = 0 };   // a = which gnome

    inline const char* const kMoods[] = { "Curious", "Mischief", "Panic", "Fury", "Joy" };
    inline const char* const kHits[]  = { "Hammer", "Boot", "Cart", "Anvil", "Catapult" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("horde",      "Horde",        1.0f, 200.0f, 1.0f, 40.0f, 0, "", 30.0f),
        sk::choice ("mood",       "Mood",         kMoods, 1),
        sk::cont   ("squeak",     "Squeak",       0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("chatter",    "Chatter",      0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("babble",     "Babble",       0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("react",      "React",        0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("distance",   "Distance",     0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::choice ("hit",        "Hit",          kHits, 0),
        sk::toggle ("smash",      "Smash", false),
        sk::cont   ("smashLevel", "Smash Level",  0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),
        sk::cont   ("dry",        "Dry",          0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",     "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",    "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("mimic",      "Mimic",        0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::toggle ("moodSwing",  "Moods Change", true),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Garden Party",     {} },
            { "Curious Few",      { { pHorde, 6 }, { pMood, 0 }, { pChatter, 55 }, { pReact, 40 } } },
            { "Mischief Makers",  { { pHorde, 25 }, { pMood, 1 }, { pChatter, 80 }, { pBabble, 45 } } },
            { "Gnome Stampede",   { { pHorde, 160 }, { pMood, 2 }, { pChatter, 90 }, { pReact, 90 }, { pDistance, 45 } } },
            { "Angry Mob",        { { pHorde, 80 }, { pMood, 3 }, { pSqueak, 40 }, { pChatter, 85 }, { pHit, 3 } } },
            { "One Small Friend", { { pHorde, 1 }, { pMood, 0 }, { pChatter, 60 }, { pDistance, 5 } } },
            { "Distant Village",  { { pHorde, 120 }, { pMood, 0 }, { pChatter, 50 }, { pDistance, 85 } } },
            { "Only Babble",      { { pHorde, 30 }, { pBabble, 100 }, { pDry, 0 } } },
            { "Catapult Practice", { { pHorde, 40 }, { pMood, 3 }, { pHit, 4 } } },
            { "Happy Little Choir", { { pHorde, 12 }, { pMood, 4 }, { pChatter, 75 }, { pMimic, 85 }, { pBabble, 10 } } },
            { "Parrot Gnomes",     { { pHorde, 6 }, { pMood, 0 }, { pSqueak, 80 }, { pMimic, 100 }, { pBabble, 0 }, { pReact, 30 }, { pDistance, 10 } } },
            { "Moody Mob",         { { pHorde, 60 }, { pMood, 1 }, { pReact, 85 }, { pMimic, 50 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pHorde: return "How many gnomes. From one little friend to a stampede.";
            case pMood: return "Their temper: Curious (slow, asking), Mischief (giggling), Panic (fast and squeaky), Fury (shouting) or Joy (cheering). With Moods Change on, it is the mood they come back to.";
            case pSqueak: return "How small they are: higher, thinner, tinier voices.";
            case pChatter: return "How loud the gnomes are.";
            case pBabble: return "Your sound chopped into gnome talk, or gnome babble shaped by your sound (best for drums and music).";
            case pReact: return "How easily your track scares them. Only peaks frighten them (around -1 dB at 1%, -9 dB at 100%; at 0% nothing scares them): they scatter, screaming.";
            case pDistance: return "Gnomes at your feet, or far across the garden.";
            case pHit: return "What SMASH drops on a gnome.";
            case pSmash: return "Automate this to SMASH at a set point in your song (it smashes when it turns on).";
            case pSmashLevel: return "How loud the smash is.";
            case pDry: return "Level of your own track.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            case pMimic: return "How much the gnomes say what your track says: your words played back tiny and very high, in their own little phrases.";
            case pMoodSwing: return "Their mood follows what happens: peaks make them panic, a smash makes a big mob furious, clicking them makes them happy, silence makes them curious.";
            default: return "";
        }
    }
}
