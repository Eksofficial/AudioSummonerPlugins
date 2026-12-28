#pragma once

// Effigy parameter table and presets: perform a sound with your mouth, and it is remade in steel, stone, flesh, fire, or your own samples.

#include "SkParams.h"
#include <vector>

namespace efg
{
    enum ParamIndex
    {
        pMaterial,     // what the effigy is made of
        pSamples,      // how much your own samples replace the material
        pSize,         // small and bright to huge and dark
        pRing,         // how long it rings on
        pHits,         // the level of what your plosives and clicks strike
        pAir,          // the level of what your breath and hiss move
        pVoice,        // the level of what your voice grinds or growls
        pWeight,       // a low thump under every hit
        pFollow,       // how far the pitch follows your voice
        pSense,        // how quiet a sound it still hears
        pDebris,       // loose bits, grit and crackle
        pVary,         // how different each take is
        pMouth,        // your own mouth let through
        pWidth,        // stereo width
        pOutput,
        kNumParams
    };

    enum Command { cmdNone = 0, cmdArm = 1, cmdPlay = 2 };
    enum Material { matSteel = 0, matStone, matFlesh, matFire, kNumMaterials };

    inline const char* const kMaterialNames[kNumMaterials] = { "Steel", "Stone", "Flesh", "Fire" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("material", "Material", kMaterialNames, matSteel),
        sk::cont ("samples", "Samples",   0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont ("size",    "Size",   -100.0f, 100.0f, 1.0f, 0.0f, 0, ""),
        sk::cont ("ring",    "Ring",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("hits",    "Hits",      0.0f, 100.0f, 1.0f, 75.0f, 0, "%"),
        sk::cont ("air",     "Air",       0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont ("voice",   "Voice",     0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont ("weight",  "Weight",    0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("follow",  "Follow Pitch", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("sense",   "Sense",     0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont ("debris",  "Debris",    0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("vary",    "Vary",      0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("mouth",   "Mouth",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("width",   "Width",     0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("output",  "Output",  -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Effigy",           {} },
            { "Sword Work",       { { pMaterial, matSteel }, { pSize, -20 }, { pRing, 55 }, { pHits, 85 }, { pAir, 80 }, { pVoice, 35 }, { pWeight, 20 } } },
            { "Iron Giant",       { { pMaterial, matSteel }, { pSize, 75 }, { pRing, 75 }, { pVoice, 80 }, { pWeight, 75 }, { pDebris, 30 } } },
            { "Stone Golem",      { { pMaterial, matStone }, { pSize, 55 }, { pVoice, 85 }, { pWeight, 80 }, { pDebris, 70 } } },
            { "Pebble Sprite",    { { pMaterial, matStone }, { pSize, -70 }, { pRing, 30 }, { pWeight, 0 }, { pDebris, 55 } } },
            { "Wet Butchery",     { { pMaterial, matFlesh }, { pSize, 10 }, { pRing, 45 }, { pHits, 90 }, { pDebris, 65 }, { pWeight, 55 } } },
            { "Beast Gullet",     { { pMaterial, matFlesh }, { pSize, 65 }, { pVoice, 95 }, { pAir, 75 }, { pHits, 55 }, { pFollow, 80 } } },
            { "Hearth Spirit",    { { pMaterial, matFire }, { pSize, -10 }, { pAir, 85 }, { pDebris, 55 }, { pWeight, 15 } } },
            { "Dragon Breath",    { { pMaterial, matFire }, { pSize, 70 }, { pRing, 65 }, { pAir, 95 }, { pVoice, 80 }, { pWeight, 65 }, { pDebris, 65 } } },
            { "Puppet Theatre",   { { pMaterial, matStone }, { pSamples, 100 }, { pSize, 0 }, { pVary, 65 }, { pWeight, 10 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pMaterial: return "What the effigy is made of: Steel rings and sings, Stone thuds and grinds, Flesh squelches and growls, Fire bursts and roars.";
            case pSamples:  return "How much your own samples take the material's place. Drop up to four on the sockets. With none loaded this does nothing.";
            case pSize:     return "Small, high and short to huge, low and long.";
            case pRing:     return "How long a strike rings on.";
            case pHits:     return "The level of what your sharp sounds strike: T, K, B, clicks and pops.";
            case pAir:      return "The level of what your breath moves: fwoosh, shhh, tsss. A brighter hiss is a brighter material.";
            case pVoice:    return "The level of what your voice grinds, growls or roars: hum, grr, aaah.";
            case pWeight:   return "A low thump under every hit.";
            case pFollow:   return "How far the pitch of the effigy follows the pitch of your voice.";
            case pSense:    return "Raise it if quiet mouth sounds are missed, lower it if room noise triggers it.";
            case pDebris:   return "Loose bits: grit, drips, sparks and crackle.";
            case pVary:     return "How different each exported take is from the others: tuning, timing of the debris, which sample and where in it.";
            case pMouth:    return "Lets your own mouth sound through beside the effigy.";
            case pWidth:    return "Stereo width.";
            case pOutput:   return "Output level.";
            default:        return "";
        }
    }
}
