#pragma once

// Visage parameter table and presets: a voice spoken through a worn object.

#include "SkParams.h"

namespace vsg
{
    enum ParamIndex
    {
        pObject, pSize, pClosed, pBody, pRattle, pRust, pBreath, pTone,
        pDry, pOutput, pCeiling,
        kNumParams
    };

    inline const char* const kObjectNames[7] = { "Helmet", "Mask", "Cage", "Statue", "Pipe", "Barrel", "Skull" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("object", "Object",  kObjectNames, 0),
        sk::cont ("size",    "Size",     0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("closed",  "Closed",   0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont ("body",    "Body",     0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("rattle",  "Rattle",   0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("rust",    "Rust",     0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("breath",  "Breath",   0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("tone",    "Tone",     0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("dry",     "Dry",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("output",  "Output",   -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling", "Ceiling",  -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Visage",                  { } },
            { "Knight Behind the Visor", { { pObject, 0 }, { pSize, 45 }, { pClosed, 85 }, { pBody, 65 }, { pRattle, 60 }, { pRust, 25 } } },
            { "Porcelain Smile",         { { pObject, 1 }, { pClosed, 40 }, { pBody, 35 }, { pRattle, 20 }, { pBreath, 70 }, { pTone, 62 } } },
            { "The Cage Speaks",         { { pObject, 2 }, { pClosed, 30 }, { pBody, 55 }, { pRattle, 80 }, { pRust, 55 } } },
            { "Statue Awakens",          { { pObject, 3 }, { pSize, 85 }, { pClosed, 90 }, { pBody, 75 }, { pRattle, 10 }, { pRust, 40 }, { pTone, 35 } } },
            { "Down the Pipe",           { { pObject, 4 }, { pSize, 60 }, { pClosed, 60 }, { pBody, 85 }, { pRattle, 25 }, { pTone, 45 } } },
            { "Voice in a Barrel",       { { pObject, 5 }, { pSize, 55 }, { pClosed, 75 }, { pBody, 70 }, { pRattle, 45 } } },
            { "Skull Whisper",           { { pObject, 6 }, { pSize, 30 }, { pClosed, 55 }, { pRattle, 65 }, { pRust, 20 }, { pBreath, 80 } } },
            { "Rusted Armor",            { { pObject, 0 }, { pBody, 55 }, { pRattle, 85 }, { pRust, 90 } } },
            { "Too Big a Head",          { { pObject, 0 }, { pSize, 95 }, { pClosed, 80 }, { pBody, 80 }, { pTone, 40 } } },
            { "Tin Can",                 { { pObject, 4 }, { pSize, 10 }, { pClosed, 40 }, { pBody, 70 }, { pRust, 60 }, { pTone, 70 } } },
            { "Half Stone",              { { pObject, 3 }, { pSize, 70 }, { pClosed, 85 }, { pBody, 60 }, { pRust, 30 }, { pDry, 40 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pObject: return "What your voice is spoken through: a helmet, a porcelain mask, an iron cage, a hollow statue, a rusted pipe, a barrel or a skull.";
            case pSize: return "How big the object is. Small is high and tinny, big is low and booming.";
            case pClosed: return "How shut the object is. Closed is muffled and boxed in, open lets the voice through.";
            case pBody: return "How much the object itself rings and booms with your voice.";
            case pRattle: return "How much the loose parts of the object (rivets, bars, hoops, bone) rattle when you speak.";
            case pRust: return "How old and rusted it is: detuned, uneven, scraping and crackling.";
            case pBreath: return "How much breath and hard consonants leak through the gaps (the visor slit, the mouth hole).";
            case pTone: return "Dark to bright: the colour of the object.";
            case pDry: return "Level of your own voice, unchanged.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
