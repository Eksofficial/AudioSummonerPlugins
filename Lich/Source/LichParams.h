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
        // 1.2: growl, clean input, the second voice, pre-whisper, possession
        pGrowl, pGrowlType, pGate, pDeEss, pAutoLevel, pSecond, pSecondPitch, pSecondLevel, pPreWhisper, pPossess,
        kNumParams
    };

    enum Command { cmdRestore = 0 };

    inline constexpr int kNumCreatures = 12;
    inline const char* const kCreatures[]  = { "Ghoul", "Wraith", "Lich", "Banshee", "Revenant", "Demon",
                                               "Dragon", "Orc", "Goblin", "Insectoid", "Eldritch", "Construct" };
    inline const char* const kSeconds[]    = { "Off", "Ghoul", "Wraith", "Lich", "Banshee", "Revenant", "Demon",
                                               "Dragon", "Orc", "Goblin", "Insectoid", "Eldritch", "Construct" };
    inline const char* const kDecays[]     = { "Off", "Slow", "Fast" };
    inline const char* const kSubOcts[]    = { "-1 Oct", "-2 Oct" };
    inline const char* const kIntervals[]  = { "-Octave", "-Fifth", "Tritone", "Minor 3rd", "Fifth", "Octave" };
    inline constexpr double kIntervalCents[] = { -1200.0, -700.0, -600.0, 300.0, 700.0, 1200.0 };
    inline const char* const kGrowlTypes[] = { "Vocal Fry", "Death Growl", "Roar", "Gargle", "Hiss" };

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

        sk::cont   ("growl",    "Growl",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("growlType","Growl Type",  kGrowlTypes, 1),
        sk::cont   ("gate",     "Gate",        -90.0f, -20.0f, 0.5f, -60.0f, 1, "dB"),
        sk::cont   ("deess",    "De-Ess",      0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::toggle ("autoLevel","Auto Level",  true),
        sk::choice ("second",   "Second Voice", kSeconds, 0),
        sk::cont   ("secPitch", "Second Pitch", -24.0f, 12.0f, 0.1f, -12.0f, 1, "st"),
        sk::cont   ("secLevel", "Second Level", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("preWhisper","Pre-Whisper", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("possess",  "Possession",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
    };

    // ~30 voices that sound right on a plain dry voice, by family.
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            // ---- Undead
            { "Undead: The Lich King",       { { pCreature, 2 }, { pPitch, -7 }, { pThroat, -4 }, { pRibcage, 55 }, { pRasp, 25 }, { pDead, 50 }, { pRot, 10 },
                                               { pSub, 40 }, { pHarmony, 25 }, { pInterval, 1 }, { pGrowl, 25 }, { pGrowlType, 0 } } },
            { "Undead: Ghoul in the Crypt",  { { pCreature, 0 }, { pPitch, -3 }, { pThroat, 2 }, { pRasp, 50 }, { pDead, 10 }, { pRot, 20 },
                                               { pGrowl, 45 }, { pGrowlType, 3 }, { pTremble, 15 }, { pTrembleRate, 7 } } },
            { "Undead: Wraith",              { { pCreature, 1 }, { pPitch, 0 }, { pThroat, 3 }, { pRasp, 0 }, { pDead, 45 }, { pRibcage, 20 },
                                               { pSpirit, 45 }, { pChorus, 40 }, { pChorusRate, 0.3f }, { pEcho, 25 }, { pEchoTime, 520 }, { pEchoFb, 55 },
                                               { pGrowl, 50 }, { pGrowlType, 4 }, { pPreWhisper, 50 } } },
            { "Undead: Banshee Wail",        { { pCreature, 3 }, { pPitch, 7 }, { pThroat, 5 }, { pRasp, 10 }, { pDead, 50 }, { pSpirit, 60 },
                                               { pTremble, 45 }, { pTrembleRate, 6.5f }, { pHarmony, 35 }, { pInterval, 2 } } },
            { "Undead: Revenant Radio",      { { pCreature, 4 }, { pPitch, -2 }, { pRasp, 35 }, { pDead, 15 }, { pRot, 55 }, { pHex, 30 }, { pHexFreq, 420 },
                                               { pEcho, 20 }, { pEchoTime, 90 }, { pEchoFb, 30 } } },
            { "Undead: Choir of the Dead",   { { pCreature, 2 }, { pPitch, 0 }, { pThroat, 0 }, { pRasp, 0 }, { pDead, 100 }, { pRibcage, 25 },
                                               { pDoubles, 70 }, { pDoubleCount, 8 }, { pLoose, 65 }, { pChorus, 30 }, { pHarmony, 30 }, { pInterval, 4 } } },
            { "Undead: Rotting Away",        { { pCreature, 4 }, { pPitch, -4 }, { pRot, 100 }, { pDecay, 1 }, { pDead, 20 }, { pEcho, 30 }, { pEchoFb, 50 },
                                               { pGrowl, 30 }, { pGrowlType, 0 } } },
            { "Undead: Whisper Behind You",  { { pCreature, 1 }, { pPitch, 0 }, { pThroat, 2 }, { pRasp, 0 }, { pDead, 30 }, { pGrowl, 80 }, { pGrowlType, 4 },
                                               { pPreWhisper, 90 }, { pMix, 85 }, { pEcho, 20 }, { pEchoTime, 600 }, { pEchoFb, 40 } } },
            // ---- Demonic
            { "Demonic: Demon Lord",         { { pCreature, 5 }, { pPitch, -12 }, { pThroat, -8 }, { pRibcage, 50 }, { pRasp, 55 }, { pDead, 30 },
                                               { pSub, 60 }, { pGrowl, 55 }, { pGrowlType, 2 }, { pHarmony, 30 }, { pInterval, 0 } } },
            { "Demonic: Possessed",          { { pCreature, 5 }, { pPitch, -5 }, { pThroat, -2 }, { pRasp, 40 }, { pDead, 35 }, { pMix, 80 },
                                               { pSecond, 2 }, { pSecondPitch, 5 }, { pSecondLevel, 45 }, { pPossess, 70 }, { pGrowl, 30 }, { pGrowlType, 1 } } },
            { "Demonic: Legion",             { { pCreature, 5 }, { pPitch, -5 }, { pThroat, -2 }, { pRasp, 45 }, { pDead, 40 }, { pMix, 85 },
                                               { pDoubles, 85 }, { pDoubleCount, 8 }, { pLoose, 80 }, { pSub, 35 }, { pGrowl, 35 }, { pGrowlType, 1 } } },
            { "Demonic: Hellmouth",          { { pCreature, 5 }, { pPitch, -14 }, { pThroat, -10 }, { pRibcage, 70 }, { pRasp, 70 }, { pSub, 80 }, { pSubOct, 1 },
                                               { pGrowl, 80 }, { pGrowlType, 2 }, { pEcho, 15 }, { pEchoTime, 220 } } },
            { "Demonic: Two Voices, One Body", { { pCreature, 3 }, { pPitch, 3 }, { pThroat, 3 }, { pRasp, 10 }, { pDead, 15 },
                                               { pSecond, 6 }, { pSecondPitch, -15 }, { pSecondLevel, 80 }, { pGrowl, 20 }, { pGrowlType, 0 } } },
            { "Demonic: Exorcism",           { { pCreature, 5 }, { pPitch, -6 }, { pThroat, -4 }, { pRasp, 50 }, { pDead, 45 }, { pPossess, 100 },
                                               { pSecond, 4 }, { pSecondPitch, 8 }, { pSecondLevel, 40 }, { pPreWhisper, 40 }, { pGrowl, 40 }, { pGrowlType, 1 } } },
            // ---- Beasts
            { "Beast: Dragon",               { { pCreature, 6 }, { pPitch, -10 }, { pThroat, -9 }, { pRibcage, 60 }, { pRasp, 45 }, { pSub, 50 },
                                               { pGrowl, 60 }, { pGrowlType, 2 }, { pEcho, 20 }, { pEchoTime, 300 }, { pEchoFb, 30 } } },
            { "Beast: Young Dragon",         { { pCreature, 6 }, { pPitch, -3 }, { pThroat, -4 }, { pRibcage, 35 }, { pRasp, 30 }, { pGrowl, 50 }, { pGrowlType, 2 } } },
            { "Beast: Orc Warlord",          { { pCreature, 7 }, { pPitch, -6 }, { pThroat, -5 }, { pRibcage, 40 }, { pRasp, 50 }, { pDead, 10 },
                                               { pGrowl, 65 }, { pGrowlType, 1 }, { pSub, 25 } } },
            { "Beast: Troll Under the Bridge", { { pCreature, 7 }, { pPitch, -9 }, { pThroat, -9 }, { pRibcage, 55 }, { pRasp, 30 }, { pGrowl, 55 }, { pGrowlType, 3 },
                                               { pSub, 45 }, { pSubOct, 0 } } },
            { "Beast: Goblin",               { { pCreature, 8 }, { pPitch, 4 }, { pThroat, 6 }, { pRibcage, 10 }, { pRasp, 45 }, { pGrowl, 35 }, { pGrowlType, 0 },
                                               { pDoubles, 25 }, { pDoubleCount, 2 } } },
            { "Beast: Goblin Horde",         { { pCreature, 8 }, { pPitch, 5 }, { pThroat, 7 }, { pRasp, 40 }, { pDead, 40 }, { pDoubles, 90 }, { pDoubleCount, 8 },
                                               { pLoose, 90 }, { pGrowl, 25 }, { pGrowlType, 0 } } },
            { "Beast: Werewolf",             { { pCreature, 6 }, { pPitch, -4 }, { pThroat, -6 }, { pRasp, 55 }, { pGrowl, 70 }, { pGrowlType, 1 }, { pTremble, 25 },
                                               { pTrembleRate, 9 }, { pSub, 20 } } },
            // ---- Eldritch
            { "Eldritch: The Old One",       { { pCreature, 10 }, { pPitch, -8 }, { pThroat, -7 }, { pRibcage, 45 }, { pDead, 40 }, { pSub, 40 }, { pSubOct, 1 },
                                               { pGrowl, 40 }, { pGrowlType, 3 }, { pPreWhisper, 60 }, { pPossess, 30 } } },
            { "Eldritch: Thing in the Walls", { { pCreature, 10 }, { pPitch, -2 }, { pThroat, 4 }, { pRasp, 20 }, { pDead, 60 }, { pGrowl, 60 }, { pGrowlType, 4 },
                                               { pPreWhisper, 80 }, { pPossess, 55 }, { pMix, 85 } } },
            { "Eldritch: Hive Mind",         { { pCreature, 9 }, { pPitch, 2 }, { pThroat, 3 }, { pRasp, 25 }, { pDoubles, 80 }, { pDoubleCount, 8 }, { pLoose, 30 },
                                               { pGrowl, 30 }, { pGrowlType, 0 } } },
            { "Eldritch: Insect Queen",      { { pCreature, 9 }, { pPitch, -3 }, { pThroat, -1 }, { pRasp, 30 }, { pSub, 30 }, { pGrowl, 35 }, { pGrowlType, 4 },
                                               { pSecond, 10 }, { pSecondPitch, 12 }, { pSecondLevel, 35 } } },
            { "Eldritch: Deep Mouth",        { { pCreature, 10 }, { pPitch, -14 }, { pThroat, -12 }, { pRibcage, 70 }, { pSub, 70 }, { pSubOct, 1 }, { pGrowl, 50 },
                                               { pGrowlType, 3 }, { pEcho, 25 }, { pEchoTime, 700 }, { pEchoFb, 50 } } },
            // ---- Machines
            { "Machine: Construct",          { { pCreature, 11 }, { pPitch, -3 }, { pThroat, -2 }, { pRasp, 15 }, { pHex, 20 }, { pHexFreq, 60 } } },
            { "Machine: Iron Lich",          { { pCreature, 11 }, { pPitch, -6 }, { pThroat, -4 }, { pRasp, 30 }, { pDead, 25 }, { pSub, 35 },
                                               { pSecond, 3 }, { pSecondPitch, -12 }, { pSecondLevel, 40 }, { pHex, 30 }, { pHexFreq, 110 } } },
            { "Machine: Broken Automaton",   { { pCreature, 11 }, { pPitch, 0 }, { pRot, 60 }, { pPossess, 60 }, { pRasp, 20 }, { pHex, 15 }, { pHexFreq, 300 } } },
            { "Machine: War Golem",          { { pCreature, 11 }, { pPitch, -12 }, { pThroat, -8 }, { pRibcage, 60 }, { pSub, 60 }, { pGrowl, 40 }, { pGrowlType, 2 },
                                               { pEcho, 20 }, { pEchoTime, 160 }, { pEchoFb, 20 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pCreature: return "What you become. Each one has its own throat, growl, voices of the dead and decay; the new ones have their own tricks (a dragon's roar, an insect's buzz, the Eldritch's many mouths, the Construct's dead monotone).";
            case pPitch: return "Transposes the voice (the throat moves with it). The pitch is tracked, so the shift stays clean.";
            case pThroat: return "Size of the throat on its own: down for a bigger creature, up for a smaller one. The voice's own shape is moved (not just filtered), so big creatures sound big without sounding slowed down.";
            case pRibcage: return "A hollow chest the voice rings inside.";
            case pRasp: return "Grit and drive in the throat.";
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
            case pGrowl: return "A growl inside your words (it follows your pitch and loudness).";
            case pGrowlType: return "Vocal Fry (a creaking rattle), Death Growl (the false-cord rattle an octave down), Roar (driven, with breath), Gargle (wet and bubbling) or Hiss (a breathy, snake-like voice).";
            case pGate: return "Below this level the input is silenced, so room noise and breaths don't become monsters.";
            case pDeEss: return "Softens harsh S and SH sounds before they're turned into a creature.";
            case pAutoLevel: return "Keeps the creature about as loud as your voice, whatever the settings.";
            case pSecond: return "A second creature underneath the first, with its own pitch: the possessed double voice.";
            case pSecondPitch: return "The second voice's pitch.";
            case pSecondLevel: return "The second voice's level.";
            case pPreWhisper: return "Your words whispered backwards just before you say them. Needs a short look-ahead: while it's on, the plugin adds about 0.4 s of latency (your DAW compensates).";
            case pPossess: return "Possession: sudden pitch jumps, octave drops and stuttering syllables, more and wilder the higher it is.";
            default: return "";
        }
    }
}
