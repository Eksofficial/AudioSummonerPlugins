#pragma once

// Alembic parameter table and presets.

#include "SkParams.h"

namespace alb
{
    enum ParamIndex
    {
        pSource, pElement,
        pIntensity, pDensity, pSize, pBrightness,
        pFlicker, pWetness,
        pTrigger, pSensitivity, pGo,
        pRecording, pWidth, pDistance,
        pSeed, pVariations, pLoopLength,
        pDry, pOutput, pCeiling,
        kNumParams
    };

    enum Command { cmdGo = 0 };
    enum Source { srcDrip = 0, srcBrook, srcPour, srcSplash, srcBoil,
                  srcCrackle, srcCampfire, srcTorch, srcBlaze, srcEmbers,
                  srcQuench, kNumSources };
    enum Trigger { trigContinuous = 0, trigInput };

    inline const char* const kSources[]  = { "Drip", "Brook", "Pour", "Splash", "Boil", "Crackle", "Campfire", "Torch", "Blaze", "Embers", "Quench" };
    inline const char* const kTriggers[] = { "Continuous", "Input Hits" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("source",      "Source",        kSources, 6),
        sk::cont   ("element",     "Element",       -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("intensity",   "Intensity",     0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("density",     "Density",       -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("size",        "Size",          -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("brightness",  "Brightness",    -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("flicker",     "Flicker",       0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("wetness",     "Wetness",       0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::choice ("trigger",     "Trigger",       kTriggers, 0),
        sk::cont   ("sensitivity", "Sensitivity",   0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("go",          "Strike", false),
        sk::cont   ("recording",   "Recording",     0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("width",       "Width",         0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("distance",    "Distance",      0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::cont   ("seed",        "Seed",          1.0f, 9999.0f, 1.0f, 1.0f, 0, ""),
        sk::cont   ("variations",  "Variations",    1.0f, 10.0f, 1.0f, 5.0f, 0, ""),
        sk::cont   ("loopLength",  "Loop Length",   2.0f, 30.0f, 1.0f, 8.0f, 0, "s"),
        sk::cont   ("dry",         "Dry",           0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",      "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",     "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Campfire",            {} },
            { "Cave Drip",           { { pSource, srcDrip }, { pIntensity, 28 }, { pSize, 10 }, { pWetness, 45 }, { pWidth, 85 }, { pDistance, 55 }, { pFlicker, 0 } } },
            { "Brook",               { { pSource, srcBrook }, { pIntensity, 55 }, { pWetness, 40 }, { pFlicker, 0 } } },
            { "Waterfall Edge",      { { pSource, srcBrook }, { pIntensity, 95 }, { pDensity, 60 }, { pSize, -30 }, { pBrightness, 25 }, { pWetness, 80 }, { pDistance, 30 }, { pFlicker, 0 } } },
            { "Pouring Flagon",      { { pSource, srcPour }, { pIntensity, 60 }, { pSize, -40 }, { pWetness, 25 }, { pFlicker, 0 } } },
            { "Simmering Cauldron",  { { pSource, srcBoil }, { pIntensity, 30 }, { pSize, 20 }, { pWetness, 35 }, { pFlicker, 0 } } },
            { "Rolling Boil",        { { pSource, srcBoil }, { pIntensity, 90 }, { pDensity, 25 }, { pSize, 10 }, { pBrightness, 15 }, { pWetness, 55 }, { pFlicker, 0 } } },
            { "Rain Barrel",         { { pSource, srcDrip }, { pIntensity, 70 }, { pDensity, 45 }, { pSize, 55 }, { pBrightness, -35 }, { pWetness, 60 }, { pDistance, 25 }, { pFlicker, 0 } } },
            { "Hearth Embers",       { { pSource, srcEmbers }, { pIntensity, 45 }, { pFlicker, 50 }, { pBrightness, -10 }, { pDistance, 20 } } },
            { "Torch",               { { pSource, srcTorch }, { pIntensity, 65 }, { pFlicker, 60 }, { pWidth, 55 } } },
            { "Roaring Blaze",       { { pSource, srcBlaze }, { pIntensity, 85 }, { pFlicker, 65 }, { pSize, 25 }, { pDistance, 30 } } },
            { "Forge Quench",        { { pSource, srcQuench }, { pIntensity, 70 }, { pSize, 15 }, { pDistance, 20 } } },
            { "Spell Cauldron",      { { pSource, srcBoil }, { pElement, 45 }, { pIntensity, 55 }, { pFlicker, 60 }, { pWetness, 40 }, { pDistance, 25 } } },
            { "Splash Pool",         { { pSource, srcSplash }, { pIntensity, 60 }, { pSize, 5 }, { pWetness, 50 }, { pDistance, 35 }, { pFlicker, 0 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pSource: return "What is making the sound: water (Drip, Brook, Pour, Splash, Boil), fire (Crackle, Campfire, Torch, Blaze, Embers) or hot metal in water (Quench). Everything is built from many small events.";
            case pElement: return "Water to Fire. At 0 the source is itself. Pushed toward the other element, it turns into its counterpart (Drip to Embers, Brook to Crackle, Pour to Torch, Splash to Blaze, Boil to Campfire, Crackle to Brook...). Toward its own element it just gets busier.";
            case pIntensity: return "Gentle to violent: how often things happen and how hard.";
            case pDensity: return "Sparse to dense: how many events there are, compared with this source's own.";
            case pSize: return "Small to big: bubble and drop size, vessel size, the size of the pops and of the flames. Bigger is lower and slower.";
            case pBrightness: return "Dull to bright: the pitch and sparkle of the events and the hiss.";
            case pFlicker: return "Fire: how much the roar moves, flutters and gusts. Zero is a steady roar.";
            case pWetness: return "Water: a thin running film, trickles and ripples between the drops. Fire: damp wood, spits, hiss and steam.";
            case pTrigger: return "Continuous: runs by itself and exports seamless loops. Input Hits: every hit on the track sets off one event (a drip, a splash, a burst of pops).";
            case pSensitivity: return "Input Hits: how quiet a hit on the track can be and still trigger.";
            case pGo: return "Automate this to set off an event at a set point in your song (it goes when it turns on).";
            case pRecording: return "With a recording loaded: how many of the small contacts (drips, pops, ticks) come from your recording instead of the synthesised ones.";
            case pWidth: return "How wide the sound is. Water scatters all around; fire stays in front of you.";
            case pDistance: return "Right next to you, or far across the room.";
            case pSeed: return "The random seed. The same seed and settings always give the same sound; export variation N uses seed + N - 1.";
            case pVariations: return "How many variations the export renders, each with its own seed.";
            case pLoopLength: return "Continuous: the length of each exported loop. Loops wrap seamlessly.";
            case pDry: return "Level of your own track.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
