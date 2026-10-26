#pragma once

// Lich parameter table and presets.

#include "SkParams.h"

namespace lch
{
    enum ParamIndex
    {
        pCreature, pPitch, pThroat, pRibcage,
        pRasp, pWhisper, pDead,
        pRot, pDecay,
        pWidth, pMix, pOutput, pCeiling,
        kNumParams
    };

    enum Command { cmdRestore = 0 };

    inline const char* const kCreatures[] = { "Ghoul", "Wraith", "Lich", "Banshee", "Revenant", "Demon" };
    inline const char* const kDecays[]    = { "Off", "Slow", "Fast" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("creature", "Creature",    kCreatures, 2),
        sk::cont   ("pitch",    "Pitch",       -24.0f, 12.0f, 0.1f, -5.0f, 1, "st"),
        sk::cont   ("throat",   "Throat",      -12.0f, 12.0f, 0.1f, -3.0f, 1, "st"),
        sk::cont   ("ribcage",  "Ribcage",     0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("rasp",     "Rasp",        0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("whisper",  "Whisper",     0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("dead",     "The Dead",    0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("rot",      "Rot",         0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::choice ("decay",    "Rot Over Time", kDecays, 0),
        sk::cont   ("width",    "Width",       0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("mix",      "Mix",         0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",   "Output",      -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",     -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Ghoul in the Crypt",  { { pCreature, 0 }, { pPitch, -3 }, { pThroat, 2 }, { pRasp, 55 }, { pWhisper, 15 }, { pDead, 10 }, { pRot, 20 } } },
            { "Wraith",              { { pCreature, 1 }, { pPitch, 0 }, { pThroat, 3 }, { pRasp, 0 }, { pWhisper, 75 }, { pDead, 45 }, { pRibcage, 20 } } },
            { "The Lich King",       { { pCreature, 2 }, { pPitch, -7 }, { pThroat, -4 }, { pRibcage, 55 }, { pRasp, 25 }, { pDead, 55 }, { pRot, 10 } } },
            { "Banshee Wail",        { { pCreature, 3 }, { pPitch, 7 }, { pThroat, 5 }, { pRasp, 10 }, { pWhisper, 30 }, { pDead, 50 } } },
            { "Revenant Radio",      { { pCreature, 4 }, { pPitch, -2 }, { pRasp, 35 }, { pWhisper, 20 }, { pDead, 15 }, { pRot, 55 } } },
            { "Demon Lord",          { { pCreature, 5 }, { pPitch, -12 }, { pThroat, -8 }, { pRibcage, 50 }, { pRasp, 60 }, { pDead, 35 } } },
            { "Choir of the Dead",   { { pCreature, 2 }, { pPitch, 0 }, { pThroat, 0 }, { pRasp, 0 }, { pWhisper, 35 }, { pDead, 100 }, { pRibcage, 25 } } },
            { "Rotting Away",        { { pCreature, 4 }, { pPitch, -4 }, { pRot, 100 }, { pDecay, 1 }, { pDead, 20 } } },
            { "Whisper at the Door", { { pCreature, 1 }, { pPitch, 0 }, { pThroat, 0 }, { pRasp, 0 }, { pWhisper, 100 }, { pDead, 0 }, { pRibcage, 0 }, { pMix, 60 } } },
            { "Possessed",           { { pCreature, 5 }, { pPitch, -5 }, { pThroat, -2 }, { pRasp, 45 }, { pWhisper, 40 }, { pDead, 40 }, { pMix, 75 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pCreature: return "What you become. Each one has its own throat, breath, voices of the dead and decay.";
            case pPitch: return "Transposes the voice (the throat moves with it).";
            case pThroat: return "Size of the throat on its own: down for a bigger creature, up for a smaller, thinner one.";
            case pRibcage: return "A hollow chest the voice rings inside.";
            case pRasp: return "Growl and grit in the throat.";
            case pWhisper: return "A breathy whispered double that follows you a moment later.";
            case pDead: return "The voices of the dead, echoing you around the room.";
            case pRot: return "Decay: wow and flutter, dropouts, lost bits, a darker, broken voice.";
            case pDecay: return "Rot creeps in by itself while you play (Restore brings it back). Off: Rot stays where you set it.";
            case pWidth: return "How wide the dead and the whisper are spread.";
            case pMix: return "Dry voice against the creature.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
