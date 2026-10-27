#pragma once

// Lich parameter table and presets.

#include "SkParams.h"

namespace lch
{
    enum ParamIndex
    {
        pCreature, pPitch, pThroat, pRibcage,
        pRasp, pDead,
        pRot, pDecay,
        pWidth, pMix, pOutput, pCeiling,
        // voices
        pSub, pSubOct, pDoubles, pDoubleCount, pLoose, pHarmony, pInterval, pSpirit,
        // spells
        pChorus, pChorusRate, pTremble, pTrembleRate, pHex, pHexFreq, pEcho, pEchoTime, pEchoFb,
        kNumParams
    };

    enum Command { cmdRestore = 0 };

    inline const char* const kCreatures[] = { "Ghoul", "Wraith", "Lich", "Banshee", "Revenant", "Demon" };
    inline const char* const kDecays[]    = { "Off", "Slow", "Fast" };
    inline const char* const kSubOcts[]   = { "-1 Oct", "-2 Oct" };
    inline const char* const kIntervals[] = { "-Octave", "-Fifth", "Tritone", "Minor 3rd", "Fifth", "Octave" };
    inline constexpr double kIntervalCents[] = { -1200.0, -700.0, -600.0, 300.0, 700.0, 1200.0 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("creature", "Creature",    kCreatures, 2),
        sk::cont   ("pitch",    "Pitch",       -24.0f, 12.0f, 0.1f, -5.0f, 1, "st"),
        sk::cont   ("throat",   "Throat",      -12.0f, 12.0f, 0.1f, -3.0f, 1, "st"),
        sk::cont   ("ribcage",  "Ribcage",     0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("rasp",     "Rasp",        0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("dead",     "The Dead",    0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("rot",      "Rot",         0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::choice ("decay",    "Rot Over Time", kDecays, 0),
        sk::cont   ("width",    "Width",       0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("mix",      "Mix",         0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",   "Output",      -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",     -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),

        sk::cont   ("sub",      "Sub",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("subOct",   "Sub Octave",  kSubOcts, 0),
        sk::cont   ("doubles",  "Doubles",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("dblCount", "Double Count", 1.0f, 8.0f, 1.0f, 4.0f, 0, ""),
        sk::cont   ("loose",    "Looseness",   0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("harmony",  "Harmony",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("interval", "Interval",    kIntervals, 1),
        sk::cont   ("spirit",   "Spirit",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),

        sk::cont   ("chorus",   "Chorus",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("chorusHz", "Chorus Rate", 0.05f, 6.0f, 0.01f, 0.6f, 2, "Hz", 0.8f),
        sk::cont   ("tremble",  "Tremble",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("trembleHz","Tremble Rate", 1.0f, 12.0f, 0.01f, 5.0f, 2, "Hz", 5.0f),
        sk::cont   ("hex",      "Hex",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("hexHz",    "Hex Tone",    20.0f, 1200.0f, 1.0f, 90.0f, 0, "Hz", 150.0f),
        sk::cont   ("echo",     "Grave Echo",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("echoTime", "Echo Time",   40.0f, 1200.0f, 1.0f, 380.0f, 0, "ms", 300.0f),
        sk::cont   ("echoFb",   "Echo Repeats", 0.0f, 90.0f, 1.0f, 40.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Ghoul in the Crypt",  { { pCreature, 0 }, { pPitch, -3 }, { pThroat, 2 }, { pRasp, 55 }, { pDead, 10 }, { pRot, 20 },
                                       { pTremble, 15 }, { pTrembleRate, 7 }, { pEcho, 18 }, { pEchoTime, 140 }, { pEchoFb, 20 } } },
            { "Wraith",              { { pCreature, 1 }, { pPitch, 0 }, { pThroat, 3 }, { pRasp, 0 }, { pDead, 45 }, { pRibcage, 20 },
                                       { pSpirit, 45 }, { pChorus, 40 }, { pChorusRate, 0.3f }, { pEcho, 25 }, { pEchoTime, 520 }, { pEchoFb, 55 } } },
            { "The Lich King",       { { pCreature, 2 }, { pPitch, -7 }, { pThroat, -4 }, { pRibcage, 55 }, { pRasp, 25 }, { pDead, 55 }, { pRot, 10 },
                                       { pSub, 45 }, { pHarmony, 30 }, { pInterval, 1 }, { pDoubles, 25 }, { pDoubleCount, 3 } } },
            { "Banshee Wail",        { { pCreature, 3 }, { pPitch, 7 }, { pThroat, 5 }, { pRasp, 10 }, { pDead, 50 },
                                       { pSpirit, 60 }, { pTremble, 45 }, { pTrembleRate, 6.5f }, { pHarmony, 35 }, { pInterval, 2 } } },
            { "Revenant Radio",      { { pCreature, 4 }, { pPitch, -2 }, { pRasp, 35 }, { pDead, 15 }, { pRot, 55 },
                                       { pHex, 30 }, { pHexFreq, 420 }, { pEcho, 20 }, { pEchoTime, 90 }, { pEchoFb, 30 } } },
            { "Demon Lord",          { { pCreature, 5 }, { pPitch, -12 }, { pThroat, -8 }, { pRibcage, 50 }, { pRasp, 60 }, { pDead, 35 },
                                       { pSub, 70 }, { pSubOct, 0 }, { pHarmony, 40 }, { pInterval, 0 }, { pHex, 12 }, { pHexFreq, 55 } } },
            { "Choir of the Dead",   { { pCreature, 2 }, { pPitch, 0 }, { pThroat, 0 }, { pRasp, 0 }, { pDead, 100 }, { pRibcage, 25 },
                                       { pDoubles, 70 }, { pDoubleCount, 8 }, { pLoose, 65 }, { pChorus, 30 }, { pHarmony, 30 }, { pInterval, 4 } } },
            { "Rotting Away",        { { pCreature, 4 }, { pPitch, -4 }, { pRot, 100 }, { pDecay, 1 }, { pDead, 20 }, { pEcho, 30 }, { pEchoFb, 50 } } },
            { "Legion",              { { pCreature, 5 }, { pPitch, -5 }, { pThroat, -2 }, { pRasp, 45 }, { pDead, 40 }, { pMix, 85 },
                                       { pDoubles, 85 }, { pDoubleCount, 8 }, { pLoose, 80 }, { pSub, 35 }, { pSubOct, 0 } } },
            { "Possessed",           { { pCreature, 5 }, { pPitch, -5 }, { pThroat, -2 }, { pRasp, 45 }, { pDead, 40 }, { pMix, 75 },
                                       { pHarmony, 45 }, { pInterval, 2 }, { pHex, 20 }, { pHexFreq, 70 }, { pTremble, 20 }, { pTrembleRate, 9 } } },
            { "Abyssal Sub",         { { pCreature, 2 }, { pPitch, -9 }, { pThroat, -6 }, { pRibcage, 40 }, { pRasp, 20 }, { pDead, 15 },
                                       { pSub, 90 }, { pSubOct, 1 }, { pDoubles, 20 }, { pDoubleCount, 2 } } },
            { "Hollow Spirit",       { { pCreature, 1 }, { pPitch, 3 }, { pThroat, 4 }, { pRasp, 0 }, { pDead, 30 }, { pRibcage, 10 },
                                       { pSpirit, 80 }, { pChorus, 55 }, { pChorusRate, 0.2f }, { pEcho, 35 }, { pEchoTime, 700 }, { pEchoFb, 65 }, { pMix, 80 } } },
            { "Iron Lich",           { { pCreature, 2 }, { pPitch, -4 }, { pThroat, -2 }, { pRasp, 35 }, { pDead, 20 },
                                       { pHex, 55 }, { pHexFreq, 110 }, { pSub, 30 }, { pChorus, 20 } } },
            { "Tremor Ghoul",        { { pCreature, 0 }, { pPitch, -6 }, { pThroat, -1 }, { pRasp, 50 }, { pDead, 10 },
                                       { pTremble, 70 }, { pTrembleRate, 10 }, { pSub, 40 }, { pDoubles, 30 }, { pDoubleCount, 2 } } },
            { "Echoes in the Tomb",  { { pCreature, 4 }, { pPitch, -3 }, { pRasp, 20 }, { pDead, 50 }, { pRibcage, 45 },
                                       { pEcho, 60 }, { pEchoTime, 450 }, { pEchoFb, 70 }, { pChorus, 25 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pCreature: return "What you become. Each one has its own throat, growl, voices of the dead and decay.";
            case pPitch: return "Transposes the voice (the throat moves with it).";
            case pThroat: return "Size of the throat on its own: down for a bigger creature, up for a smaller, thinner one.";
            case pRibcage: return "A hollow chest the voice rings inside.";
            case pRasp: return "Growl and grit in the throat.";
            case pDead: return "The voices of the dead, echoing you around the room.";
            case pRot: return "Decay: wow and flutter, dropouts, lost bits, a darker, broken voice.";
            case pDecay: return "Rot creeps in by itself while you play (Restore brings it back). Off: Rot stays where you set it.";
            case pWidth: return "How wide the dead, the doubles and the chorus are spread.";
            case pMix: return "Dry voice against the creature.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            case pSub: return "A sub voice under you, one or two octaves down, following your pitch.";
            case pSubOct: return "How far down the sub voice sits.";
            case pDoubles: return "Copies of the creature's voice, each a little late, a little off pitch and in its own place: one voice becomes many.";
            case pDoubleCount: return "How many doubles (1 to 8).";
            case pLoose: return "How loosely the doubles follow you: tight like a double-tracked take, or a ragged crowd.";
            case pHarmony: return "A second creature voice singing with you at the chosen interval.";
            case pInterval: return "The interval the harmony voice sings at.";
            case pSpirit: return "A thin, airy ghost of the voice an octave above.";
            case pChorus: return "A slow, wide chorus on the creature's voice.";
            case pChorusRate: return "How fast the chorus moves.";
            case pTremble: return "A trembling pitch on the voice (vibrato), on top of the creature's own.";
            case pTrembleRate: return "How fast the voice trembles.";
            case pHex: return "Ring modulation: a metallic, inhuman edge.";
            case pHexFreq: return "The tone of the ring modulator: low is a buzzing rattle, high is cold metal.";
            case pEcho: return "Echoes of the creature, darkening as they repeat.";
            case pEchoTime: return "Time between echoes.";
            case pEchoFb: return "How many times the echo repeats.";
            default: return "";
        }
    }
}
