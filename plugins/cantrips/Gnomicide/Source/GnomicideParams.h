#pragma once

// Gnomicide parameter table and presets.

#include "SkParams.h"

namespace gnm
{
    enum ParamIndex
    {
        pHorde, pMood, pSqueak, pChatter, pBabble, pReact, pDistance,
        pMix, pSmash, pSmashLevel,
        pOutput, pCeiling,
        pMimic, pMoodSwing,
        kNumParams
    };

    enum Command { cmdSmash = 0, cmdScatter };
    enum Event { evHappy = 0 };   // a = which gnome

    inline const char* const kMoods[] = { "Curious", "Mischief", "Panic", "Fury", "Joy" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("horde",      "Horde",        1.0f, 200.0f, 1.0f, 40.0f, 0, "", 30.0f),
        sk::choice ("mood",       "Mood",         kMoods, 1),
        sk::cont   ("squeak",     "Squeak",       0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("chatter",    "Chatter",      0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("babble",     "Babble",       0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("react",      "React",        0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("distance",   "Distance",     0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("mix",        "Mix",          0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("smash",      "Smash", false),
        sk::cont   ("smashLevel", "Smash Level",  0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),
        sk::cont   ("output",     "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",    "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("mimic",      "Mimic",        0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::toggle ("moodSwing",  "Moods Change", true),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Garden Party",     { { pSqueak, 55 }, { pReact, 50 }, { pMix, 60 } } },
            { "Curious Few",      { { pHorde, 6 }, { pMood, 0 }, { pChatter, 55 }, { pReact, 40 }, { pSqueak, 65 }, { pBabble, 25 }, { pDistance, 25 }, { pMimic, 50 }, { pMoodSwing, 0 } } },
            { "Mischief Makers",  { { pHorde, 25 }, { pMood, 1 }, { pChatter, 80 }, { pBabble, 45 }, { pSqueak, 70 }, { pReact, 65 }, { pDistance, 25 }, { pMimic, 65 } } },
            { "Gnome Stampede",   { { pHorde, 160 }, { pMood, 2 }, { pChatter, 90 }, { pReact, 90 }, { pDistance, 45 }, { pSqueak, 85 }, { pBabble, 50 }, { pMimic, 40 } } },
            { "Angry Mob",        { { pHorde, 80 }, { pMood, 3 }, { pSqueak, 40 }, { pChatter, 85 }, { pBabble, 55 }, { pReact, 80 }, { pDistance, 35 }, { pMoodSwing, 0 }, { pMimic, 45 } } },
            { "One Small Friend", { { pHorde, 1 }, { pMood, 0 }, { pChatter, 60 }, { pDistance, 5 }, { pSqueak, 75 }, { pBabble, 20 }, { pReact, 45 }, { pMimic, 70 }, { pMix, 60 } } },
            { "Distant Village",  { { pHorde, 120 }, { pMood, 0 }, { pChatter, 50 }, { pDistance, 85 }, { pSqueak, 40 }, { pBabble, 60 }, { pReact, 25 }, { pMimic, 30 }, { pMix, 70 } } },
            { "Only Babble",      { { pHorde, 30 }, { pBabble, 100 }, { pMix, 100 }, { pSqueak, 20 }, { pChatter, 30 }, { pReact, 35 }, { pDistance, 40 }, { pMimic, 20 } } },
            { "Fury Practice", { { pHorde, 40 }, { pMood, 3 }, { pSqueak, 35 }, { pChatter, 80 }, { pBabble, 50 }, { pReact, 70 }, { pDistance, 25 }, { pMimic, 50 }, { pMoodSwing, 0 } } },
            { "Happy Little Choir", { { pHorde, 12 }, { pMood, 4 }, { pChatter, 75 }, { pMimic, 85 }, { pBabble, 10 }, { pSqueak, 70 }, { pReact, 50 }, { pDistance, 25 }, { pMoodSwing, 0 } } },
            { "Parrot Gnomes",     { { pHorde, 6 }, { pMood, 0 }, { pSqueak, 80 }, { pMimic, 100 }, { pBabble, 0 }, { pReact, 30 }, { pDistance, 10 }, { pChatter, 55 }, { pMoodSwing, 0 }, { pMix, 60 } } },
            { "Moody Mob",         { { pHorde, 60 }, { pMood, 1 }, { pReact, 85 }, { pMimic, 50 }, { pSqueak, 60 }, { pChatter, 75 }, { pBabble, 40 }, { pDistance, 40 }, { pMoodSwing, 1 } } },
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
            case pMix: return "Your track against the gnomes. 50% is both at full level, 0% is only your track, 100% is only the gnomes.";
            case pSmash: return "Automate this to SMASH at a set point in your song (it smashes when it turns on).";
            case pSmashLevel: return "How loud the smash is.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            case pMimic: return "How much the gnomes say what your track says: your words played back tiny and very high, in their own little phrases.";
            case pMoodSwing: return "Their mood follows what happens: peaks make them panic, a smash makes a big mob furious, clicking them makes them happy, silence makes them curious.";
            default: return "";
        }
    }
}
