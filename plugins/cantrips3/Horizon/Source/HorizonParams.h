#pragma once

// Horizon parameter table and presets: a sound falls into a black hole.

#include "SkParams.h"
#include <vector>

namespace hzn
{
    enum ParamIndex
    {
        pLength,                       // the whole fall, from the edge to the horizon
        pPull,                         // how hard time dilates (1: not at all)
        pRedshift,                     // how much of the slowing is a falling pitch (0: the time stretches, the pitch holds)
        pLens,                         // lensing: echoes that bend, and ring on after the horizon
        pDecay,                        // erosion: the sound crumbles as it falls in
        pDark,                         // where the highs have closed to at the horizon
        pDisc,                         // the accretion disc: a cloud of grains orbiting round the stereo field
        pOrbit,                        // how fast it orbits at the horizon
        pSub,                          // the tidal rumble
        pAfter,                        // how long the last echo rings
        pEchoLvl,                      // level of the last echo
        pLoop,                         // a short sound repeats while it falls (off: it plays once)
        pOutput,
        kNumParams
    };

    enum Command { cmdNone = 0, cmdArm = 1, cmdPlay = 2 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("length",   "Fall Time",    2.0f, 30.0f, 0.01f, 8.0f, 2, "s", 8.0f),
        sk::cont   ("pull",     "Pull",         1.0f, 4.0f, 0.01f, 2.2f, 2, ""),
        sk::cont   ("redshift", "Redshift",     0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("lens",     "Lensing",      0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont   ("decay",    "Decay",        0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("dark",     "Darkness",     120.0f, 8000.0f, 1.0f, 700.0f, 0, "Hz", 900.0f),
        sk::cont   ("disc",     "Disc",         0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("orbit",    "Orbit Speed",  0.3f, 6.0f, 0.01f, 2.5f, 2, "Hz", 2.0f),
        sk::cont   ("sub",      "Tidal Sub",    0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("after",    "Last Echo",    0.5f, 12.0f, 0.01f, 4.0f, 2, "s", 3.0f),
        sk::cont   ("echolvl",  "Last Echo Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::toggle ("loop",     "Repeat While Falling", true),
        sk::cont   ("output",   "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Into The Well",       {} },
            { "Power Down",          { { pLength, 5 }, { pPull, 2.8f }, { pRedshift, 100 }, { pLens, 15 }, { pDecay, 20 }, { pDark, 1200 }, { pDisc, 0 }, { pSub, 15 }, { pAfter, 1.5f } } },
            { "Slow Fade To Black",  { { pLength, 14 }, { pPull, 1.6f }, { pRedshift, 25 }, { pLens, 70 }, { pDecay, 10 }, { pDark, 400 }, { pDisc, 25 }, { pSub, 20 }, { pAfter, 7 } } },
            { "Spaghettification",   { { pLength, 7 }, { pPull, 3.4f }, { pRedshift, 80 }, { pLens, 60 }, { pDecay, 70 }, { pDark, 500 }, { pDisc, 55 }, { pOrbit, 4 }, { pSub, 55 }, { pAfter, 3 } } },
            { "Whirlpool",           { { pLength, 9 }, { pPull, 2.0f }, { pRedshift, 45 }, { pLens, 35 }, { pDecay, 25 }, { pDark, 1500 }, { pDisc, 90 }, { pOrbit, 5.5f }, { pSub, 20 } } },
            { "Crumbling Signal",    { { pLength, 6 }, { pPull, 1.8f }, { pRedshift, 20 }, { pLens, 25 }, { pDecay, 100 }, { pDark, 3000 }, { pDisc, 10 }, { pSub, 0 }, { pAfter, 1 } } },
            { "Last Light",          { { pLength, 10 }, { pPull, 2.5f }, { pRedshift, 55 }, { pLens, 85 }, { pDecay, 30 }, { pDark, 350 }, { pDisc, 30 }, { pSub, 25 }, { pAfter, 11 }, { pEchoLvl, 2 } } },
            { "Tidal Drone",         { { pLength, 18 }, { pPull, 1.4f }, { pRedshift, 35 }, { pLens, 40 }, { pDecay, 5 }, { pDark, 250 }, { pDisc, 15 }, { pSub, 100 }, { pAfter, 6 } } },
            { "Gentle Dilation",     { { pLength, 12 }, { pPull, 1.3f }, { pRedshift, 0 }, { pLens, 30 }, { pDecay, 0 }, { pDark, 2500 }, { pDisc, 20 }, { pSub, 10 }, { pAfter, 3 } } },
            { "Stinger Fall",        { { pLength, 3 }, { pPull, 3.0f }, { pRedshift, 70 }, { pLens, 45 }, { pDecay, 35 }, { pDark, 800 }, { pDisc, 30 }, { pOrbit, 5 }, { pSub, 40 }, { pAfter, 2 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pLength:   return "The whole fall, from the edge to the horizon. After it comes the last echo.";
            case pPull:     return "How hard time dilates as the sound falls: it plays at normal speed at first, then slower and slower, and never quite stops. 1 is no dilation at all.";
            case pRedshift: return "How much of the slowing is a falling pitch. 0 stretches time and keeps the pitch (a held, smeared sound); 100 slows like a stopping tape.";
            case pLens:     return "Lensing: echoes of the sound that bend (their times stretch) and darken as it falls, and that ring on after the horizon. 0 is off.";
            case pDecay:    return "Erosion: the sound crumbles as it falls in (a lower sample rate, fewer bits, holes) and stays eaten at the end. 0 is off.";
            case pDark:     return "Where the highs have closed to by the horizon. The fall starts bright and closes to this.";
            case pDisc:     return "The accretion disc: a cloud of small grains of your sound orbiting round the stereo field. 0 is off.";
            case pOrbit:    return "How fast the disc orbits at the horizon. It starts slow and speeds up as the sound falls.";
            case pSub:      return "The tidal rumble: a low note that swells and sinks as the pull grows.";
            case pAfter:    return "How long the last echo rings after the horizon.";
            case pEchoLvl:  return "Level of the last echo.";
            case pLoop:     return "On: a short sound repeats while it falls, slowing as it goes. Off: it plays once and the echoes and the disc carry on.";
            case pOutput:   return "Output level.";
            default:        return "";
        }
    }
}
