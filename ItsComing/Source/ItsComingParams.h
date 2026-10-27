#pragma once

// It's Coming parameter table and presets.

#include "SkParams.h"

namespace itc
{
    enum ParamIndex
    {
        pDread, pDark, pMaze, pCycle,
        pScare, pScareNow, pHide,
        pEntity, pHeart, pMix, pOutput, pCeiling,
        kNumParams
    };

    inline const char* const kMazes[]  = { "Cellar", "Catacomb", "Abyss" };
    inline const char* const kCycles[] = { "Free", "4 Bars", "8 Bars", "16 Bars", "32 Bars" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("dread",    "Dread",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("dark",     "Dark",         0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::choice ("maze",     "Maze",         kMazes, 1),
        sk::choice ("cycle",    "Stalking",     kCycles, 0),
        sk::cont   ("scare",    "Scare",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("scareNow", "Scare Now",    false),
        sk::toggle ("hide",     "Hide",         false),
        sk::cont   ("entity",   "It",           0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("heart",    "Heartbeat",    0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("mix",      "Labyrinth",    0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),
        sk::cont   ("output",   "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "The Long Hall",      {} },
            { "Something Below",    { { pDread, 30 }, { pDark, 75 }, { pMaze, 0 }, { pScare, 0 } } },
            { "Catacomb Hunt",      { { pDread, 65 }, { pDark, 60 }, { pMaze, 1 }, { pScare, 60 } } },
            { "The Abyss Breathes", { { pDread, 40 }, { pDark, 85 }, { pMaze, 2 }, { pScare, 30 }, { pEntity, 85 } } },
            { "No Escape",          { { pDread, 90 }, { pDark, 70 }, { pMaze, 1 }, { pScare, 90 }, { pHeart, 80 } } },
            { "Dread Only",         { { pDread, 50 }, { pScare, 0 }, { pHeart, 40 } } },
            { "Every 16 Bars",      { { pCycle, 3 }, { pDread, 60 }, { pScare, 70 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pDread: return "How hungry it is: how fast it closes in, and how often it comes.";
            case pDark: return "How deep in the labyrinth your track is: darker, further, more stone.";
            case pMaze: return "Cellar (close and damp), Catacomb (long stone halls) or Abyss (endless dark).";
            case pCycle: return "Free: it hunts in its own time. Or one hunt every few bars, locked to your song.";
            case pScare: return "How likely it is to catch you, and how loud that is. 0: dread only, it never catches you.";
            case pScareNow: return "Automate this to make it catch you at a set point in your song.";
            case pHide: return "Hold your breath: everything goes quiet, and it may pass you by.";
            case pEntity: return "Level of it: its breath, its steps, its whispers (all made of your track).";
            case pHeart: return "Level of your heartbeat.";
            case pMix: return "How much of your track is in the labyrinth (the rest stays dry).";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
