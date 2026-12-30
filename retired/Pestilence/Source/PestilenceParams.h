#pragma once

// Pestilence parameter table, presets and help. Everything that shapes the sound is a saved, automatable parameter
// (so renders match what you heard); Run, Loop Length and Variations come last and presets leave them alone.

#include "SkParams.h"

namespace pst
{
    enum ParamIndex
    {
        pKindA, pKindB, pBlend, pCount, pAgitation, pBehaviour,
        pDistance, pSpread, pHeight, pSize, pSpeed, pSurface,
        pRoom, pSeed, pVolume,
        pRun, pLoopLen, pVariations,
        pHeft, pSmash, pPunch,   // 0.4.0 (at the end, so sessions and automation keep their places)
        kNumParams
    };

    inline const char* const kKindChoices[] = { "Rats", "Flies", "Locusts", "Beetles", "Spiders", "Bats", "Maggots", "Moths" };
    inline const char* const kBehaviourChoices[] = { "Mill", "Circle", "Approach", "Pass", "Scatter", "Gather" };
    inline const char* const kSurfaceChoices[] = { "Stone", "Wood", "Earth", "Leaves", "Metal", "Bone" };
    inline const char* const kRunChoices[] = { "Off", "With host", "Always" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("kinda",    "Kind A",      kKindChoices, 0),
        sk::choice ("kindb",    "Kind B",      kKindChoices, 6),
        sk::cont   ("blend",    "Blend",       0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("count",    "Count",       1.0f, 400.0f, 1.0f, 120.0f, 0, "", 60.0f),
        sk::cont   ("agit",     "Agitation",   0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::choice ("behav",    "Behaviour",   kBehaviourChoices, 0),
        sk::cont   ("dist",     "Distance",    0.3f, 30.0f, 0.1f, 3.0f, 1, "m", 4.0f),
        sk::cont   ("spread",   "Spread",      0.2f, 15.0f, 0.1f, 4.0f, 1, "m", 3.0f),
        sk::cont   ("height",   "Height",      -1.5f, 8.0f, 0.1f, -1.5f, 1, "m"),
        sk::cont   ("size",     "Size",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("speed",    "Speed",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("surface",  "Surface",     kSurfaceChoices, 0),
        sk::cont   ("room",     "Room",        0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("seed",     "Seed",        1.0f, 9999.0f, 1.0f, 1.0f, 0, ""),
        sk::cont   ("volume",   "Volume",      0.0f, 150.0f, 1.0f, 80.0f, 0, "%"),
        sk::choice ("run",      "Run",         kRunChoices, 1),
        sk::cont   ("looplen",  "Loop Length", 5.0f, 30.0f, 1.0f, 12.0f, 0, "s"),
        sk::cont   ("variations", "Variations", 1.0f, 16.0f, 1.0f, 4.0f, 0, ""),
        sk::cont   ("heft",     "Heft",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("smash",    "Smash",       0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("punch",    "Punch",       0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
    };

    // the defaults above are the first preset (Plague cellar), so a new instance shows it unedited
    // presets list only what they change; Run and the export settings stay as they are
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Plague cellar",          { { pKindA, 0 }, { pKindB, 6 }, { pBlend, 25 }, { pCount, 120 }, { pAgitation, 35 }, { pDistance, 3.0f }, { pSpread, 4.0f }, { pHeight, -1.5f }, { pSurface, 0 }, { pRoom, 45 } } },
            { "Fly-blown corpse",       { { pKindA, 1 }, { pKindB, 6 }, { pBlend, 30 }, { pCount, 150 }, { pAgitation, 30 }, { pDistance, 1.2f }, { pSpread, 1.0f }, { pHeight, -1.0f }, { pSurface, 2 }, { pRoom, 15 } } },
            { "Locust cloud",           { { pKindA, 2 }, { pCount, 400 }, { pAgitation, 70 }, { pBehaviour, 1 }, { pDistance, 8.0f }, { pSpread, 10.0f }, { pHeight, 3.0f }, { pSpeed, 60 }, { pRoom, 8 } } },
            { "Bat cave startled",      { { pKindA, 5 }, { pCount, 200 }, { pAgitation, 85 }, { pBehaviour, 1 }, { pDistance, 5.0f }, { pSpread, 6.0f }, { pHeight, 2.5f }, { pSurface, 0 }, { pRoom, 60 }, { pSpeed, 60 } } },
            { "Spider nest",            { { pKindA, 4 }, { pCount, 180 }, { pAgitation, 40 }, { pDistance, 1.5f }, { pSpread, 2.0f }, { pHeight, -1.5f }, { pSurface, 1 }, { pRoom, 20 } } },
            { "Rats in the walls",      { { pKindA, 0 }, { pCount, 40 }, { pAgitation, 45 }, { pDistance, 2.5f }, { pSpread, 3.0f }, { pHeight, 0.5f }, { pSurface, 1 }, { pRoom, 30 }, { pSize, 45 } } },
            { "Maggot pit",             { { pKindA, 6 }, { pCount, 400 }, { pAgitation, 55 }, { pDistance, 1.0f }, { pSpread, 1.5f }, { pHeight, -1.5f }, { pSurface, 2 }, { pRoom, 10 }, { pVolume, 60 } } },
            { "Moths at the lantern",   { { pKindA, 7 }, { pCount, 25 }, { pAgitation, 35 }, { pDistance, 0.8f }, { pSpread, 0.4f }, { pHeight, 0.3f }, { pSurface, 4 }, { pRoom, 15 } } },
            { "Swarm passes overhead",  { { pKindA, 3 }, { pKindB, 2 }, { pBlend, 40 }, { pCount, 300 }, { pAgitation, 60 }, { pBehaviour, 3 }, { pDistance, 4.0f }, { pSpread, 5.0f }, { pHeight, 6.0f }, { pSpeed, 70 }, { pRoom, 12 }, { pVolume, 140 } } },
            { "Carrion flies",          { { pKindA, 1 }, { pCount, 60 }, { pAgitation, 45 }, { pBehaviour, 1 }, { pDistance, 1.5f }, { pSpread, 1.2f }, { pHeight, -0.5f }, { pRoom, 15 } } },
            { "Ossuary beetles",        { { pKindA, 3 }, { pCount, 60 }, { pAgitation, 25 }, { pDistance, 1.5f }, { pSpread, 2.0f }, { pHeight, -1.5f }, { pSurface, 5 }, { pRoom, 40 } } },
            { "The horde comes",        { { pKindA, 0 }, { pCount, 300 }, { pAgitation, 90 }, { pBehaviour, 2 }, { pDistance, 9.0f }, { pSpread, 5.0f }, { pHeight, -1.5f }, { pSurface, 0 }, { pRoom, 35 }, { pSize, 55 }, { pVolume, 70 } } },
            { "Gathering storm of flies", { { pKindA, 1 }, { pCount, 400 }, { pAgitation, 65 }, { pBehaviour, 5 }, { pDistance, 4.0f }, { pSpread, 6.0f }, { pHeight, 1.0f }, { pRoom, 20 } } },
            { "Bat colony at dusk",     { { pKindA, 5 }, { pCount, 120 }, { pAgitation, 40 }, { pBehaviour, 3 }, { pDistance, 5.0f }, { pSpread, 4.0f }, { pHeight, 5.0f }, { pRoom, 25 }, { pVolume, 150 } } },
            { "Leaf litter crawlers",   { { pKindA, 4 }, { pKindB, 3 }, { pBlend, 35 }, { pCount, 90 }, { pAgitation, 30 }, { pDistance, 1.8f }, { pSpread, 2.5f }, { pHeight, -1.5f }, { pSurface, 3 }, { pRoom, 8 } } },
            { "Crypt of bones",         { { pKindA, 0 }, { pKindB, 4 }, { pBlend, 40 }, { pCount, 80 }, { pAgitation, 40 }, { pDistance, 2.5f }, { pSpread, 3.0f }, { pHeight, -1.5f }, { pSurface, 5 }, { pRoom, 55 }, { pSize, 40 } } },
            { "Scattering vermin",      { { pKindA, 0 }, { pCount, 160 }, { pAgitation, 80 }, { pBehaviour, 4 }, { pDistance, 2.0f }, { pSpread, 2.0f }, { pHeight, -1.5f }, { pSurface, 1 }, { pRoom, 25 } } },
            { "Giant moths",            { { pKindA, 7 }, { pCount, 12 }, { pAgitation, 30 }, { pBehaviour, 1 }, { pDistance, 2.0f }, { pSpread, 1.0f }, { pHeight, 1.0f }, { pSize, 90 }, { pSurface, 1 }, { pRoom, 30 }, { pVolume, 125 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pKindA:     return "The first kind of creature. Each is synthesized from how it makes sound: claws on a surface, a wing stroke through a body, crackling membranes, flaps and calls, bubbles.";
            case pKindB:     return "A second kind mixed into the swarm by Blend.";
            case pBlend:     return "How many of the creatures are Kind B: 0 is all Kind A, 100 is all Kind B.";
            case pCount:     return "How many creatures, from one to four hundred. The nearest 32 are full voices; the rest are a mass whose density and direction follow them.";
            case pAgitation: return "From calm to frenzy: speed, how often they rest, gait and wingbeat, calls and squeaks, how loud. The main control for a game parameter.";
            case pBehaviour: return "How the swarm moves round you: Mill (idle), Circle, Approach (closes in and surrounds you), Pass (sweeps by and away, again and again), Scatter (bursts outward from its middle), Gather (streams in to its middle).";
            case pDistance:  return "How far the swarm's middle is from you, in metres (the circle's radius when circling, the closest point of a pass).";
            case pSpread:    return "How wide the swarm is, in metres.";
            case pHeight:    return "How high the swarm's middle is, from the floor (-1.5 m) to 8 m above your ears. Crawlers keep to a flat sheet at that height: a floor, a run inside a wall, a ceiling.";
            case pSize:      return "How big the creatures are: bigger is lower, slower in its wingbeat and gait, and louder.";
            case pSpeed:     return "How fast they move and the swarm travels, around what Agitation sets.";
            case pSurface:   return "What the crawlers' claws and legs and the moths' wings strike: small modal bodies of stone, wood, earth, dry leaves, metal or bone.";
            case pRoom:      return "How much of a small room (an eight-line reverb) the creatures send; far ones send more.";
            case pSeed:      return "Which swarm: the same seed gives the same creatures in the same places every time.";
            case pVolume:    return "The output level, into a peak limiter that keeps it under about -3 dBFS.";
            case pRun:       return "When the swarm plays: Off (only while a MIDI note or Hold is held), With host (while the host plays, and with notes), Always.";
            case pLoopLen:   return "The length of the exported seamless loop and of each step of the Agitation ladder, in seconds.";
            case pVariations:return "How many variations of each one-shot action are exported.";
            case pHeft:    return "Heft: the weight under the swarm: a sub an octave below its own low end, and two low resonances that it rings, so a horde has mass. More is heavier.";
            case pSmash:     return "A three-band compressor that brings up the quiet scratching, the breath and the room, so the swarm is dense and close.";
            case pPunch:     return "A slow-attack compressor that lets the front of each scrape, wingbeat and squeal through, then holds the body up.";
            default:         return "";
        }
    }
}
