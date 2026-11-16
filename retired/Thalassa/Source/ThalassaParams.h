#pragma once

// Thalassa parameter table and presets.

#include "SkParams.h"

namespace tha
{
    enum ParamIndex
    {
        // the place
        pRange, pSrcDepth, pListenDepth, pSeabed, pPerspective,
        // the water
        pChannel, pMurk, pSurface, pWaver, pBubbles, pEnclosure,
        // the bed
        pBed, pShip, pIce, pVent, pCrackle, pSonar, pLoops,
        // the deep
        pRecordings, pFantastical, pCreatureRange, pGap, pSize, pTrigger, pTravel,
        // output
        pInput, pDry, pWidth, pOutput, pCeiling,
        kNumParams
    };

    enum Command { cmdCall = 0, cmdPing, cmdForget };

    inline const char* const kPerspectives[] = { "Open Water", "Swimmer", "Hull", "Diver" };
    inline const char* const kTriggers[]     = { "Wandering", "Input Hits", "Button Only" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("range",     "Range",         10.0f, 50000.0f, 1.0f, 800.0f, 0, "m", 800.0f),
        sk::cont   ("srcdepth",  "Source Depth",  1.0f, 4000.0f, 1.0f, 200.0f, 0, "m", 200.0f),
        sk::cont   ("lisdepth",  "Listener Depth", 1.0f, 4000.0f, 1.0f, 120.0f, 0, "m", 200.0f),
        sk::cont   ("seabed",    "Seabed",        30.0f, 6000.0f, 1.0f, 1500.0f, 0, "m", 800.0f),
        sk::choice ("persp",     "Perspective",   kPerspectives, 0),

        sk::cont   ("channel",   "Channel",       0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("murk",      "Murk",          0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("surface",   "Surface",       0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("waver",     "Waver",         0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("bubbles",   "Bubbles",       0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("enclose",   "Enclosure",     0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),

        sk::cont   ("bed",       "Ocean",         0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont   ("ship",      "Ships",         0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("ice",       "Ice",           0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("vent",      "Vents",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("crackle",   "Crackle",       0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont   ("sonar",     "Sonar",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("loops",     "Loops",         0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),

        sk::cont   ("recs",      "Recordings",    0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("fant",      "Fantastical",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("crange",    "Creature Range", 100.0f, 40000.0f, 10.0f, 5000.0f, 0, "m", 3000.0f),
        sk::cont   ("gap",       "Gap",           4.0f, 180.0f, 1.0f, 30.0f, 0, "s", 40.0f),
        sk::cont   ("size",      "Size",          -12.0f, 12.0f, 0.1f, -3.0f, 1, "st"),
        sk::choice ("trigger",   "Calls",         kTriggers, 0),
        sk::cont   ("travel",    "Travel Time",   0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),

        sk::cont   ("input",     "Input",         0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("dry",       "Dry",           0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("width",     "Width",         0.0f, 150.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",    "Level",         -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",   "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Open Water",        { { pRange, 300 }, { pBed, 60 }, { pShip, 10 }, { pCrackle, 10 }, { pBubbles, 20 } } },
            { "Shallows",          { { pRange, 60 }, { pSrcDepth, 8 }, { pListenDepth, 5 }, { pSeabed, 40 }, { pSurface, 55 }, { pMurk, 55 }, { pCrackle, 55 }, { pBubbles, 45 }, { pBed, 50 } } },
            { "Sunken Ship",       { { pRange, 90 }, { pSrcDepth, 60 }, { pListenDepth, 55 }, { pSeabed, 80 }, { pMurk, 65 }, { pChannel, 20 }, { pBed, 55 }, { pShip, 0 }, { pCrackle, 25 }, { pBubbles, 35 }, { pFantastical, 25 }, { pCreatureRange, 800 }, { pGap, 45 } } },
            { "Deep Trench",       { { pRange, 1800 }, { pSrcDepth, 3200 }, { pListenDepth, 3600 }, { pSeabed, 5200 }, { pMurk, 30 }, { pChannel, 70 }, { pWaver, 45 }, { pBed, 70 }, { pShip, 0 }, { pCrackle, 0 }, { pBubbles, 6 }, { pFantastical, 55 }, { pRecordings, 70 }, { pCreatureRange, 12000 }, { pGap, 40 } } },
            { "Abyssal Plain",     { { pRange, 4000 }, { pSrcDepth, 3800 }, { pListenDepth, 3900 }, { pSeabed, 4200 }, { pChannel, 55 }, { pMurk, 20 }, { pBed, 80 }, { pVent, 25 }, { pFantastical, 40 }, { pCreatureRange, 20000 }, { pGap, 60 }, { pBubbles, 0 }, { pCrackle, 0 } } },
            { "Under the Ice",     { { pRange, 1200 }, { pSrcDepth, 30 }, { pListenDepth, 25 }, { pSeabed, 900 }, { pSurface, 0 }, { pIce, 80 }, { pBed, 55 }, { pShip, 0 }, { pCrackle, 0 }, { pChannel, 60 }, { pCreatureRange, 6000 }, { pFantastical, 15 }, { pGap, 50 } } },
            { "Shipping Lane",     { { pRange, 4000 }, { pShip, 85 }, { pBed, 55 }, { pSurface, 45 }, { pCrackle, 10 }, { pSonar, 10 }, { pChannel, 35 } } },
            { "Passing Submarine", { { pRange, 700 }, { pSrcDepth, 150 }, { pListenDepth, 180 }, { pShip, 70 }, { pSonar, 55 }, { pBed, 50 }, { pChannel, 55 }, { pMurk, 30 } } },
            { "Sonar Contact",     { { pRange, 2500 }, { pSonar, 90 }, { pChannel, 70 }, { pBed, 45 }, { pShip, 20 }, { pWaver, 55 }, { pMurk, 25 } } },
            { "Hull Pressure",     { { pPerspective, 2 }, { pRange, 400 }, { pEnclosure, 90 }, { pBed, 55 }, { pShip, 10 }, { pSonar, 30 }, { pMurk, 45 }, { pFantastical, 35 }, { pCreatureRange, 2500 }, { pGap, 35 } } },
            { "Diver's Breath",    { { pPerspective, 3 }, { pRange, 120 }, { pEnclosure, 75 }, { pBubbles, 70 }, { pBed, 45 }, { pCrackle, 25 }, { pMurk, 50 }, { pShip, 0 } } },
            { "Swimming Out",      { { pPerspective, 1 }, { pRange, 80 }, { pSrcDepth, 3 }, { pListenDepth, 2 }, { pSeabed, 30 }, { pSurface, 60 }, { pMurk, 45 }, { pBubbles, 40 }, { pCrackle, 30 }, { pEnclosure, 80 } } },
            { "Snapping Reef",     { { pRange, 40 }, { pSeabed, 25 }, { pSrcDepth, 6 }, { pListenDepth, 5 }, { pCrackle, 90 }, { pBubbles, 35 }, { pBed, 40 }, { pMurk, 35 }, { pSurface, 35 } } },
            { "Hydrothermal Vent", { { pRange, 120 }, { pSrcDepth, 2400 }, { pListenDepth, 2380 }, { pSeabed, 2500 }, { pVent, 85 }, { pBubbles, 40 }, { pBed, 55 }, { pMurk, 65 }, { pCrackle, 15 }, { pShip, 0 } } },
            { "Something Below",   { { pRange, 600 }, { pListenDepth, 90 }, { pSeabed, 2800 }, { pBed, 55 }, { pShip, 0 }, { pCrackle, 5 }, { pFantastical, 70 }, { pRecordings, 80 }, { pCreatureRange, 1800 }, { pGap, 22 }, { pSize, -6 }, { pTravel, 55 }, { pChannel, 60 } } },
            { "It Heard Us",       { { pRange, 350 }, { pBed, 50 }, { pBubbles, 15 }, { pFantastical, 80 }, { pRecordings, 80 }, { pCreatureRange, 700 }, { pGap, 14 }, { pSize, -8 }, { pTrigger, 1 }, { pTravel, 30 }, { pWaver, 55 } } },
            { "Whale Fall",        { { pRange, 2000 }, { pListenDepth, 2500 }, { pSrcDepth, 2400 }, { pSeabed, 3000 }, { pBed, 65 }, { pFantastical, 20 }, { pRecordings, 100 }, { pCreatureRange, 9000 }, { pGap, 30 }, { pChannel, 75 }, { pTravel, 70 }, { pCrackle, 0 } } },
            { "Storm Above",       { { pRange, 150 }, { pSrcDepth, 15 }, { pListenDepth, 20 }, { pSeabed, 200 }, { pSurface, 100 }, { pMurk, 55 }, { pBed, 75 }, { pBubbles, 55 }, { pWaver, 60 }, { pCrackle, 20 } } },
            { "Listening Post",    { { pRange, 8000 }, { pSrcDepth, 700 }, { pListenDepth, 800 }, { pSeabed, 4000 }, { pChannel, 85 }, { pWaver, 65 }, { pBed, 65 }, { pShip, 45 }, { pSonar, 25 }, { pFantastical, 25 }, { pRecordings, 85 }, { pCreatureRange, 25000 }, { pGap, 45 }, { pTravel, 90 } } },
            { "Far Call",          { { pRange, 10000 }, { pBed, 60 }, { pChannel, 80 }, { pRecordings, 100 }, { pFantastical, 0 }, { pCreatureRange, 30000 }, { pGap, 25 }, { pTravel, 100 }, { pCrackle, 0 }, { pShip, 0 } } },
        };
        return p;
    }

    // One line of help per parameter (hover tooltips).
    inline const char* help (int p)
    {
        switch (p)
        {
            case pRange: return "How far your sound is from you. Far away it loses its highs, arrives smeared and hollow, and echoes off the surface and seabed.";
            case pSrcDepth: return "How deep the source is. With the listener's depth it sets the surface and seabed echoes.";
            case pListenDepth: return "How deep you are. Deeper is darker and quieter; the surface noise fades.";
            case pSeabed: return "Depth of the water. Shallow water rings and echoes; deep water is vast and slow.";
            case pPerspective: return "Where you are: open water, swimming at the waterline, inside a hull, or in a diver's helmet.";
            case pChannel: return "A deep sound channel: far sounds become hollow, long and drawn out.";
            case pMurk: return "Particles and plankton: more scatter, less clarity, a duller far distance.";
            case pSurface: return "The sea above, calm to storm: roar from the surface, and a surface echo that shifts.";
            case pWaver: return "Slow ripples in the water that bend the pitch and level of far sounds.";
            case pBubbles: return "Bubbles: your hits throw bubble clouds, and the water bubbles by itself.";
            case pEnclosure: return "Hull: how much steel you hear through. Diver: how close the helmet is. Swimmer: how often your head breaks the surface.";
            case pBed: return "The sea itself: the low rumble, distant shipping hum and surface hiss.";
            case pShip: return "Distant ships passing by: engine, shaft and propeller.";
            case pIce: return "Ice groaning, creaking and cracking overhead.";
            case pVent: return "Deep vents: throbbing rumble and a hiss.";
            case pCrackle: return "Snapping shrimp: a fine, constant crackle.";
            case pSonar: return "Pings from far-off sonar, and their echoes.";
            case pLoops: return "Level of your own ambience recordings (the four loop slots), looped seamlessly and put through the same water. Real recordings are the most believable bed.";
            case pRecordings: return "Level of your own creature recordings, called from far away.";
            case pFantastical: return "Built-in voices that are not quite real: groans, knocks, pressure swells and a wail. Best far away.";
            case pCreatureRange: return "How far away the creatures are, at most. Each call picks its own distance up to this.";
            case pGap: return "Average time between calls.";
            case pSize: return "Slows and lowers (or raises) every call: a bigger or smaller animal.";
            case pTrigger: return "Calls wander by themselves, answer your input hits, or come only from the Call button.";
            case pTravel: return "How much of the real travel time a call takes to arrive: far calls come late.";
            case pInput: return "Level of your input, placed in the water.";
            case pDry: return "Level of your input as it is, with no water.";
            case pWidth: return "How wide the stereo image is.";
            case pOutput: return "Level of everything wet.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
