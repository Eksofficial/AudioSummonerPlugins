#pragma once

// Liturgy parameter table and presets.

#include "SkParams.h"
#include <vector>

namespace ltg
{
    enum ParamIndex
    {
        pAwakening,                                   // 0 = barely processed human, 100 = full machine
        pRoot, pOctave, pScale, pIntone,              // the note the voice is locked to
        pVocoder, pCant, pChoir,                      // the three voices
        pCarrier, pDetune, pUnison,                   // the vocoder's chant stack
        pCadence, pGate,                              // how the cant follows your rhythm
        pDepth, pMetal, pCrush,                       // sub-octave, tuned metal, digital crush
        pGlitch, pGlitchRate, pGlitchChance, pGlitchSync,
        pChamber, pRoom,
        pMix, pOutput, pCeiling,
        pDelta,                                       // hear only what the plugin changes
        pVoice, pMight,                               // 1.6: voice type, and a Slam-style push for a stronger sound
        pSource, pLead, pRobot, pShift, pFormant,     // 1.7: generated vs your voice, and what is done to your voice
        pSpread, pPreDelay, pTone,                    // 1.9 (page 2): choir width, the room's pre-delay, a tilt on the machine voice
        pGtStutter, pGtFreeze, pGtSkip, pGtBit, pGtDrop,   // 1.9: which glitch types are allowed (all on = the old behaviour)
        pHelmet,                             // 1.15: ARMOUR (0 = the old sound): a helmet's cavity
        pSinger, pSingerSize,                // 1.20: who sings the generated voice, and how big that throat is (0, 0 = the old sound)
        kNumParams
    };

    enum Command { cmdNone = 0 };

    inline const char* const kRoots[]    = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    inline const char* const kScales[]   = { "Drone", "Fifth", "Octaves", "Minor Chord", "Cluster" };
    inline const char* const kCarriers[] = { "Stacked Saws", "Choir Pulses", "Square Drone", "Comb Noise" };
    inline const char* const kSyncs[]    = { "Free", "1/4", "1/8", "1/16", "1/32" };
    inline const char* const kRooms[]    = { "Chamber", "Cathedral" };
    inline const char* const kVoices[]   = { "Any", "Low Voice", "High Voice", "Child / Falsetto", "Whisper" };

    inline const char* const kSingers[]  = { "Cantor", "Colossus", "Hollow", "Cherub", "Husk", "Locust", "Iron", "Overtone" };

    // note lengths in beats for the sync choices (0 = free)
    inline constexpr double kSyncBeats[] = { 0.0, 1.0, 0.5, 0.25, 0.125 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("awakening","Awakening",   0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::choice ("root",     "Root",        kRoots, 2),
        sk::cont   ("octave",   "Octave",      1.0f, 4.0f, 1.0f, 2.0f, 0, ""),
        sk::choice ("scale",    "Scale",       kScales, 1),
        sk::cont   ("intone",   "Intone",      0.0f, 100.0f, 1.0f, 85.0f, 0, "%"),
        sk::cont   ("vocoder",  "Vocoder",     0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),
        sk::cont   ("cant",     "Cant",        0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("choir",    "Rite Choir",  0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::choice ("carrier",  "Carrier",     kCarriers, 0),
        sk::cont   ("detune",   "Detune",      0.0f, 100.0f, 1.0f, 25.0f, 0, "ct", 25.0f),
        sk::cont   ("unison",   "Unison",      1.0f, 7.0f, 1.0f, 3.0f, 0, ""),
        sk::cont   ("cadence",  "Cadence",     0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("gate",     "Gate",        -70.0f, -20.0f, 0.5f, -48.0f, 1, "dB"),
        sk::cont   ("depth",    "Depth",       0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("metal",    "Metal",       0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("crush",    "Crush",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("glitch",   "Glitch",      0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::cont   ("glitchHz", "Glitch Rate", 0.25f, 16.0f, 0.05f, 2.0f, 2, "Hz", 2.0f),
        sk::cont   ("glitchCh", "Glitch Chance", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("glitchSync","Rate Sync",  kSyncs, 0),
        sk::cont   ("chamber",  "Chamber",     0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::choice ("room",     "Room",        kRooms, 0),
        sk::cont   ("mix",      "Mix",         0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",   "Output",      -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",     -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::toggle ("delta",    "Delta Solo",  false),
        sk::choice ("voice",    "Voice Type",  kVoices, 0),
        sk::cont   ("might",    "Might",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("source",   "Generated",   0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("lead",     "Tuned Voice", 0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("robot",    "Robot",       0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont   ("shift",    "Shift",       -400.0f, 400.0f, 1.0f, 0.0f, 0, "Hz"),
        sk::cont   ("formant",  "Formant",     -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        // 1.9: appended, so every older id and session stays as it was; the defaults are the old sound
        sk::cont   ("spread",   "Choir Spread", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("preDelay", "Vault Pre-delay", 0.0f, 80.0f, 1.0f, 0.0f, 0, "ms"),
        sk::cont   ("tone",     "Machine Tone", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("gtStutter","Stutter",     true),
        sk::toggle ("gtFreeze", "Freeze",      true),
        sk::toggle ("gtSkip",   "Skip",        true),
        sk::toggle ("gtBit",    "Bit Burst",   true),
        sk::toggle ("gtDrop",   "Dropout",     true),
        sk::cont   ("helmet",   "Helmet",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        // 1.20: appended; the defaults are the old sound
        sk::choice ("singer",   "Singer",      kSingers, 0),
        sk::cont   ("singerSize", "Singer Size", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            // 1.7: most presets work on your own voice (Generated 0 to 35 %); Slow Awakening, Static Psalm,
            // Small Voice Furnace and Juggernaut Rite keep the generated machine stack (Generated 70 to 90 %).
            { "Ancient Core",       {} },
            // 1.20: every preset with a generated voice names its own Singer and Singer Size (it used to be the same singer in all of them).
            // Ancient Core is the default and keeps the original; Choir of One has no generated voice.
            // 1.15: war-machine voices (your own voice through armour)
            { "Space Marine",       { { pVoice, 1 }, { pAwakening, 35 }, { pSource, 10 }, { pRoot, 0 }, { pOctave, 1 }, { pScale, 0 }, { pIntone, 25 }, { pLead, 40 }, { pRobot, 0 }, { pShift, -110 }, { pFormant, -50 }, { pDepth, 85 }, { pMetal, 0 }, { pCrush, 20 }, { pHelmet, 100 }, { pChamber, 8 }, { pMight, 55 }, { pOutput, -5 }, { pSinger, 1 } } },
            { "Necron Lord",        { { pVoice, 1 }, { pAwakening, 100 }, { pSource, 60 }, { pRoot, 7 }, { pOctave, 1 }, { pScale, 1 }, { pIntone, 100 }, { pLead, 100 }, { pRobot, 100 }, { pCarrier, 2 }, { pVocoder, 85 }, { pCant, 20 }, { pChoir, 0 }, { pDepth, 40 }, { pMetal, 70 }, { pCrush, 25 }, { pGlitch, 10 }, { pChamber, 55 }, { pRoom, 1 }, { pTone, -35 }, { pSinger, 6 }, { pSingerSize, 40 } } },
            { "Dreadnought",        { { pVoice, 1 }, { pAwakening, 70 }, { pSource, 25 }, { pRoot, 9 }, { pOctave, 1 }, { pScale, 1 }, { pIntone, 60 }, { pLead, 80 }, { pRobot, 45 }, { pShift, -120 }, { pFormant, -70 }, { pDepth, 100 }, { pMetal, 30 }, { pCrush, 20 }, { pHelmet, 45 }, { pChamber, 40 }, { pRoom, 1 }, { pMight, 70 }, { pSinger, 1 }, { pSingerSize, 40 } } },
            { "Servitor Drone",     { { pAwakening, 85 }, { pSource, 35 }, { pRoot, 4 }, { pOctave, 2 }, { pScale, 0 }, { pIntone, 100 }, { pLead, 90 }, { pRobot, 85 }, { pFormant, 25 }, { pDepth, 10 }, { pCrush, 40 }, { pVocoder, 30 }, { pGlitch, 20 }, { pChamber, 5 }, { pSinger, 2 }, { pSingerSize, -30 } } },
            { "Mechanicus Cant",    { { pAwakening, 90 }, { pSource, 30 }, { pRoot, 2 }, { pOctave, 2 }, { pScale, 3 }, { pIntone, 100 }, { pLead, 70 }, { pRobot, 20 }, { pVocoder, 60 }, { pCant, 80 }, { pChoir, 90 }, { pUnison, 6 }, { pDepth, 35 }, { pMetal, 45 }, { pGlitch, 25 }, { pGlitchRate, 4.0f }, { pChamber, 60 }, { pRoom, 1 }, { pSinger, 5 } } },
            { "Chaos Daemon",       { { pVoice, 1 }, { pAwakening, 55 }, { pSource, 15 }, { pRoot, 6 }, { pOctave, 1 }, { pScale, 4 }, { pIntone, 40 }, { pLead, 55 }, { pRobot, 0 }, { pChoir, 100 }, { pUnison, 7 }, { pDetune, 80 }, { pDepth, 100 }, { pMetal, 25 }, { pCrush, 70 }, { pTone, -45 }, { pGlitch, 60 }, { pGlitchRate, 7.0f }, { pFormant, -90 }, { pChamber, 85 }, { pRoom, 1 }, { pMight, 85 }, { pShift, -220 }, { pSinger, 7 }, { pSingerSize, 70 } } },
            { "Iron Cantor",        { { pSource, 15 }, { pRoot, 0 }, { pOctave, 2 }, { pScale, 2 }, { pIntone, 100 }, { pLead, 60 }, { pRobot, 10 }, { pVocoder, 30 }, { pCant, 30 }, { pChoir, 80 },
                                      { pUnison, 4 }, { pDepth, 45 }, { pMetal, 45 }, { pGlitch, 8 }, { pChamber, 22 }, { pSinger, 6 } } },
            { "Data Priest",        { { pSource, 20 }, { pRoot, 9 }, { pOctave, 2 }, { pScale, 3 }, { pIntone, 100 }, { pLead, 85 }, { pRobot, 0 }, { pVocoder, 40 }, { pCant, 25 }, { pChoir, 20 },
                                      { pGlitch, 55 }, { pGlitchRate, 3.5f }, { pGlitchSync, 3 }, { pCrush, 20 }, { pChamber, 30 }, { pSinger, 6 }, { pSingerSize, -40 } } },
            { "Cold Oracle",        { { pSource, 10 }, { pRoot, 4 }, { pOctave, 2 }, { pScale, 1 }, { pIntone, 90 }, { pLead, 45 }, { pRobot, 0 }, { pVocoder, 20 }, { pCant, 0 }, { pChoir, 100 },
                                      { pUnison, 6 }, { pDetune, 20 }, { pFormant, -25 }, { pDepth, 20 }, { pMetal, 5 }, { pGlitch, 0 }, { pChamber, 60 }, { pRoom, 1 }, { pSinger, 3 }, { pSingerSize, 40 } } },
            { "Foundry Choir",      { { pSource, 30 }, { pRoot, 7 }, { pOctave, 2 }, { pScale, 3 }, { pIntone, 80 }, { pCarrier, 1 }, { pVocoder, 50 }, { pCant, 20 }, { pChoir, 90 },
                                      { pUnison, 6 }, { pDetune, 40 }, { pFormant, -40 }, { pDepth, 60 }, { pMetal, 45 }, { pGlitch, 5 }, { pChamber, 55 }, { pRoom, 1 }, { pSinger, 6 }, { pSingerSize, 60 } } },
            { "Dead Satellite",     { { pSource, 15 }, { pRoot, 11 }, { pOctave, 3 }, { pScale, 0 }, { pIntone, 95 }, { pLead, 90 }, { pRobot, 70 }, { pShift, -60 }, { pCarrier, 3 }, { pVocoder, 30 },
                                      { pCant, 10 }, { pChoir, 0 }, { pDepth, 10 }, { pMetal, 50 }, { pCrush, 55 }, { pGlitch, 50 }, { pGlitchRate, 5.0f }, { pGlitchChance, 65 }, { pChamber, 20 }, { pSinger, 4 }, { pSingerSize, -30 } } },
            { "Gearwork Hymn",      { { pSource, 20 }, { pRoot, 5 }, { pOctave, 2 }, { pScale, 1 }, { pIntone, 88 }, { pLead, 20 }, { pRobot, 0 }, { pCarrier, 2 }, { pVocoder, 100 }, { pCant, 30 }, { pChoir, 30 },
                                      { pCadence, 72 }, { pMetal, 75 }, { pDepth, 40 }, { pGlitch, 20 }, { pGlitchRate, 6.0f }, { pGlitchSync, 2 }, { pChamber, 28 }, { pSinger, 5 }, { pSingerSize, 40 } } },
            { "Fault Reading",      { { pSource, 15 }, { pRoot, 2 }, { pOctave, 2 }, { pScale, 4 }, { pIntone, 70 }, { pLead, 100 }, { pRobot, 0 }, { pVocoder, 0 }, { pCant, 60 }, { pChoir, 0 },
                                      { pCadence, 80 }, { pGate, -42 }, { pDepth, 0 }, { pMetal, 0 }, { pGlitch, 95 }, { pGlitchRate, 7.0f }, { pGlitchChance, 85 }, { pGlitchSync, 4 }, { pCrush, 35 }, { pChamber, 0 }, { pSinger, 5 }, { pSingerSize, -20 } } },
            { "Slow Awakening",     { { pSource, 80 }, { pRoot, 0 }, { pOctave, 2 }, { pScale, 1 }, { pIntone, 90 }, { pAwakening, 28 }, { pVocoder, 90 }, { pCant, 60 }, { pChoir, 60 },
                                      { pDepth, 50 }, { pGlitch, 25 }, { pChamber, 45 }, { pRoom, 1 }, { pSinger, 7 }, { pSingerSize, 20 } } },
            { "Corrupted Archive",  { { pSource, 25 }, { pRoot, 6 }, { pOctave, 2 }, { pScale, 3 }, { pIntone, 60 }, { pAwakening, 90 }, { pLead, 70 }, { pRobot, 40 }, { pFormant, 30 }, { pVocoder, 50 }, { pCant, 40 }, { pChoir, 25 },
                                      { pDetune, 55 }, { pCrush, 70 }, { pGlitch, 85 }, { pGlitchRate, 9.0f }, { pGlitchChance, 80 }, { pChamber, 30 }, { pSinger, 5 }, { pSingerSize, 60 } } },
            { "Vault Intercom",     { { pSource, 5 }, { pRoot, 9 }, { pOctave, 3 }, { pScale, 0 }, { pIntone, 100 }, { pAwakening, 85 }, { pLead, 100 }, { pRobot, 55 }, { pFormant, 15 }, { pVocoder, 0 }, { pCant, 0 }, { pChoir, 0 },
                                      { pDepth, 0 }, { pMetal, 35 }, { pCrush, 25 }, { pGlitch, 5 }, { pChamber, 10 }, { pSinger, 2 }, { pSingerSize, -60 } } },
            { "Static Psalm",       { { pSource, 75 }, { pRoot, 3 }, { pOctave, 2 }, { pScale, 2 }, { pIntone, 85 }, { pCarrier, 3 }, { pVocoder, 85 }, { pCant, 35 }, { pChoir, 45 },
                                      { pDepth, 30 }, { pMetal, 30 }, { pCrush, 20 }, { pGlitch, 30 }, { pChamber, 50 }, { pRoom, 1 }, { pSinger, 4 }, { pSingerSize, 20 } } },
            { "Bell Tower Mainframe", { { pSource, 20 }, { pRoot, 7 }, { pOctave, 3 }, { pScale, 1 }, { pIntone, 100 }, { pLead, 60 }, { pRobot, 0 }, { pShift, 35 }, { pVocoder, 40 }, { pCant, 20 }, { pChoir, 50 },
                                      { pMetal, 95 }, { pDepth, 25 }, { pGlitch, 6 }, { pChamber, 65 }, { pRoom, 1 }, { pSinger, 6 }, { pSingerSize, 30 } } },
            { "Furnace Litany",     { { pSource, 35 }, { pRoot, 10 }, { pOctave, 2 }, { pScale, 3 }, { pIntone, 95 }, { pAwakening, 100 }, { pFormant, -20 }, { pVocoder, 60 }, { pCant, 60 }, { pChoir, 70 },
                                      { pUnison, 5 }, { pDetune, 30 }, { pDepth, 40 }, { pMetal, 70 }, { pCrush, 30 }, { pMight, 50 }, { pGlitch, 20 }, { pChamber, 40 }, { pRoom, 1 }, { pSinger, 1 }, { pSingerSize, -40 } } },
            { "Choir of One",       { { pSource, 0 }, { pRoot, 2 }, { pOctave, 2 }, { pScale, 3 }, { pIntone, 100 }, { pAwakening, 75 }, { pLead, 50 }, { pRobot, 0 }, { pVocoder, 0 }, { pCant, 0 }, { pChoir, 100 },
                                      { pUnison, 6 }, { pDetune, 25 }, { pDepth, 25 }, { pMetal, 0 }, { pGlitch, 0 }, { pChamber, 60 }, { pRoom, 1 } } },
            { "Last Transmission",  { { pSource, 20 }, { pRoot, 4 }, { pOctave, 3 }, { pScale, 1 }, { pIntone, 78 }, { pAwakening, 60 }, { pLead, 75 }, { pRobot, 0 }, { pShift, 210 }, { pCarrier, 3 }, { pVocoder, 30 }, { pCant, 20 }, { pChoir, 0 },
                                      { pDepth, 0 }, { pMetal, 15 }, { pCrush, 65 }, { pGlitch, 60 }, { pGlitchRate, 4.0f }, { pGlitchChance, 55 }, { pChamber, 25 }, { pMix, 90 }, { pSinger, 4 }, { pSingerSize, -60 } } },
            { "Deep Cantor",        { { pSource, 30 }, { pRoot, 0 }, { pOctave, 1 }, { pScale, 2 }, { pIntone, 100 }, { pVoice, 1 }, { pLead, 80 }, { pRobot, 35 }, { pFormant, -45 }, { pVocoder, 20 }, { pCant, 0 }, { pChoir, 0 },
                                      { pDepth, 85 }, { pMetal, 10 }, { pMight, 55 }, { pChamber, 15 }, { pSingerSize, 80 } } },
            { "Bright Acolyte",     { { pSource, 25 }, { pRoot, 7 }, { pOctave, 3 }, { pScale, 1 }, { pIntone, 95 }, { pVoice, 2 }, { pLead, 70 }, { pRobot, 0 }, { pFormant, 45 }, { pVocoder, 40 }, { pCant, 30 }, { pChoir, 60 },
                                      { pUnison, 4 }, { pDepth, 15 }, { pMetal, 20 }, { pMight, 25 }, { pChamber, 45 }, { pRoom, 1 }, { pSinger, 3 } } },
            { "Small Voice Furnace",{ { pSource, 70 }, { pRoot, 4 }, { pOctave, 3 }, { pScale, 1 }, { pIntone, 100 }, { pVoice, 3 }, { pAwakening, 85 }, { pCarrier, 1 }, { pVocoder, 80 }, { pCant, 30 }, { pChoir, 60 },
                                      { pDepth, 20 }, { pMetal, 50 }, { pMight, 70 }, { pChamber, 15 }, { pSinger, 3 }, { pSingerSize, -50 } } },
            { "Breath Machine",     { { pSource, 20 }, { pRoot, 9 }, { pOctave, 2 }, { pScale, 0 }, { pIntone, 90 }, { pVoice, 4 }, { pAwakening, 80 }, { pLead, 30 }, { pRobot, 0 }, { pCarrier, 3 }, { pVocoder, 90 }, { pCant, 20 }, { pChoir, 25 },
                                      { pMetal, 30 }, { pMight, 40 }, { pChamber, 50 }, { pRoom, 1 }, { pSinger, 4 } } },
            { "Juggernaut Rite",    { { pSource, 90 }, { pRoot, 2 }, { pOctave, 1 }, { pScale, 3 }, { pIntone, 100 }, { pAwakening, 100 }, { pVocoder, 85 }, { pCant, 70 }, { pChoir, 70 }, { pUnison, 7 }, { pDetune, 35 }, { pDepth, 80 }, { pMetal, 60 }, { pMight, 100 }, { pGlitch, 25 }, { pChamber, 45 }, { pRoom, 1 }, { pSinger, 1 }, { pSingerSize, 60 } } },
            // 1.10: twenty-one more (the second half of the list), all using the 1.9 controls where they help (Spread, Pre-delay, Tone, glitch types).
            // Unauditioned: set from the numbers and a synthetic test, not by ear. Each has its own character; none changes the older 21.
            { "Monastery Server",   { { pSource, 25 }, { pRoot, 9 }, { pOctave, 2 }, { pScale, 0 }, { pIntone, 95 }, { pAwakening, 55 }, { pLead, 80 }, { pRobot, 5 }, { pVocoder, 30 }, { pCant, 10 }, { pChoir, 70 },
                                      { pUnison, 5 }, { pDetune, 18 }, { pDepth, 30 }, { pMetal, 10 }, { pGlitch, 3 }, { pChamber, 55 }, { pRoom, 1 }, { pPreDelay, 25 }, { pSpread, 80 }, { pTone, -20 }, { pSinger, 7 } } },
            { "Penitent Android", { { pSource, 10 }, { pRoot, 8 }, { pOctave, 2 }, { pScale, 3 }, { pIntone, 70 }, { pAwakening, 65 }, { pLead, 100 }, { pRobot, 60 }, { pShift, -150 }, { pFormant, 40 }, { pVocoder, 0 }, { pCant, 0 }, { pChoir, 0 }, { pDepth, 0 }, { pMetal, 0 }, { pCrush, 45 }, { pGlitch, 10 }, { pGlitchRate, 1.5f }, { pGlitchChance, 40 }, { pGtFreeze, 0 }, { pGtBit, 0 }, { pGtDrop, 0 }, { pChamber, 5 }, { pTone, 50 }, { pSinger, 2 }, { pSingerSize, -40 } } },
            { "Cathedral Engine",   { { pSource, 40 }, { pRoot, 2 }, { pOctave, 1 }, { pScale, 2 }, { pIntone, 100 }, { pAwakening, 90 }, { pVocoder, 70 }, { pCant, 30 }, { pChoir, 85 }, { pUnison, 6 }, { pDetune, 35 },
                                      { pDepth, 70 }, { pMetal, 40 }, { pMight, 45 }, { pGlitch, 8 }, { pChamber, 70 }, { pRoom, 1 }, { pPreDelay, 40 }, { pSpread, 100 }, { pTone, -35 }, { pSinger, 2 }, { pSingerSize, 40 } } },
            { "Static Confessional",{ { pSource, 15 }, { pRoot, 11 }, { pOctave, 3 }, { pScale, 0 }, { pIntone, 60 }, { pAwakening, 75 }, { pLead, 60 }, { pRobot, 35 }, { pVocoder, 50 }, { pCant, 20 }, { pChoir, 10 },
                                      { pMetal, 55 }, { pCrush, 40 }, { pGlitch, 65 }, { pGlitchRate, 5.0f }, { pGlitchChance, 70 }, { pGtFreeze, 0 }, { pGtSkip, 0 }, { pChamber, 15 }, { pSpread, 20 }, { pTone, 30 }, { pSinger, 4 }, { pSingerSize, 50 } } },
            { "Tin Oracle", { { pSource, 10 }, { pRoot, 1 }, { pOctave, 3 }, { pScale, 4 }, { pIntone, 100 }, { pAwakening, 80 }, { pLead, 70 }, { pRobot, 40 }, { pShift, 90 }, { pVocoder, 65 }, { pCant, 10 }, { pChoir, 10 }, { pMetal, 90 }, { pCrush, 25 }, { pGlitch, 6 }, { pChamber, 8 }, { pTone, 60 }, { pSinger, 6 }, { pSingerSize, -80 } } },
            { "Drowned Choir",      { { pSource, 35 }, { pRoot, 5 }, { pOctave, 2 }, { pScale, 3 }, { pIntone, 90 }, { pAwakening, 85 }, { pLead, 50 }, { pVocoder, 20 }, { pCant, 0 }, { pChoir, 100 }, { pUnison, 6 }, { pDetune, 55 },
                                      { pFormant, -30 }, { pDepth, 55 }, { pMetal, 5 }, { pGlitch, 0 }, { pChamber, 80 }, { pRoom, 1 }, { pPreDelay, 60 }, { pSpread, 100 }, { pTone, -50 }, { pSinger, 2 }, { pSingerSize, 60 } } },
            { "Shutdown Sequence",  { { pSource, 50 }, { pRoot, 0 }, { pOctave, 2 }, { pScale, 1 }, { pIntone, 100 }, { pAwakening, 95 }, { pLead, 40 }, { pVocoder, 85 }, { pCant, 55 }, { pChoir, 40 }, { pCadence, 35 }, { pGate, -40 },
                                      { pDepth, 60 }, { pMetal, 50 }, { pCrush, 20 }, { pMight, 60 }, { pGlitch, 45 }, { pGlitchRate, 3.0f }, { pGlitchSync, 2 }, { pGlitchChance, 60 }, { pGtStutter, 0 }, { pGtBit, 0 }, { pChamber, 30 }, { pSinger, 5 }, { pSingerSize, 80 } } },
            { "Whispering Relay",   { { pSource, 20 }, { pRoot, 9 }, { pOctave, 3 }, { pScale, 1 }, { pIntone, 80 }, { pVoice, 4 }, { pAwakening, 70 }, { pLead, 55 }, { pCarrier, 3 }, { pVocoder, 85 }, { pCant, 25 }, { pChoir, 25 },
                                      { pGate, -58 }, { pDepth, 10 }, { pMetal, 25 }, { pGlitch, 10 }, { pChamber, 40 }, { pPreDelay, 15 }, { pTone, 25 }, { pSinger, 4 }, { pSingerSize, -20 } } },
            { "Ancient Intercom",   { { pSource, 10 }, { pRoot, 2 }, { pOctave, 3 }, { pScale, 0 }, { pIntone, 100 }, { pAwakening, 60 }, { pLead, 100 }, { pRobot, 60 }, { pShift, -25 }, { pFormant, 20 }, { pVocoder, 0 }, { pCant, 0 }, { pChoir, 0 },
                                      { pMetal, 30 }, { pCrush, 45 }, { pGlitch, 12 }, { pChamber, 8 }, { pMix, 95 }, { pTone, 35 }, { pSinger, 2 }, { pSingerSize, -80 } } },
            { "Titan Waking", { { pSource, 45 }, { pRoot, 9 }, { pOctave, 1 }, { pScale, 1 }, { pIntone, 100 }, { pVoice, 1 }, { pAwakening, 100 }, { pFormant, -60 }, { pCarrier, 2 }, { pVocoder, 95 }, { pCant, 15 }, { pChoir, 40 }, { pUnison, 4 }, { pDepth, 100 }, { pMetal, 25 }, { pMight, 70 }, { pGlitch, 5 }, { pChamber, 20 }, { pRoom, 0 }, { pSpread, 50 }, { pTone, -55 }, { pSinger, 1 }, { pSingerSize, 90 } } },
            { "Glass Prayer",       { { pSource, 20 }, { pRoot, 9 }, { pOctave, 4 }, { pScale, 2 }, { pIntone, 95 }, { pVoice, 2 }, { pAwakening, 65 }, { pLead, 60 }, { pFormant, 40 }, { pVocoder, 35 }, { pCant, 20 }, { pChoir, 80 }, { pUnison, 5 }, { pDetune, 20 },
                                      { pDepth, 5 }, { pMetal, 45 }, { pGlitch, 5 }, { pChamber, 60 }, { pRoom, 1 }, { pPreDelay, 35 }, { pSpread, 95 }, { pTone, 45 }, { pSinger, 3 }, { pSingerSize, -70 } } },
            { "Broken Metronome", { { pSource, 20 }, { pRoot, 4 }, { pOctave, 2 }, { pScale, 1 }, { pIntone, 85 }, { pAwakening, 70 }, { pVocoder, 0 }, { pCant, 90 }, { pCadence, 100 }, { pGate, -30 }, { pChoir, 0 }, { pMetal, 20 }, { pCrush, 50 }, { pGlitch, 85 }, { pGlitchRate, 4.0f }, { pGlitchSync, 3 }, { pGlitchChance, 75 }, { pGtFreeze, 0 }, { pGtDrop, 0 }, { pChamber, 10 }, { pTone, 25 }, { pSinger, 6 }, { pSingerSize, 15 } } },
            { "Hollow Saint", { { pSource, 15 }, { pRoot, 2 }, { pOctave, 2 }, { pScale, 3 }, { pIntone, 75 }, { pAwakening, 60 }, { pLead, 95 }, { pRobot, 0 }, { pFormant, 35 }, { pVocoder, 5 }, { pCant, 0 }, { pChoir, 100 }, { pUnison, 3 }, { pDetune, 30 }, { pDepth, 20 }, { pMetal, 0 }, { pGlitch, 0 }, { pChamber, 90 }, { pRoom, 1 }, { pPreDelay, 65 }, { pSpread, 55 }, { pTone, -35 }, { pSinger, 2 } } },
            { "Cold Boot", { { pSource, 50 }, { pRoot, 7 }, { pOctave, 2 }, { pScale, 1 }, { pIntone, 90 }, { pAwakening, 20 }, { pVocoder, 90 }, { pCant, 25 }, { pChoir, 0 }, { pMetal, 15 }, { pCrush, 35 }, { pGlitch, 70 }, { pGlitchRate, 7.0f }, { pGlitchChance, 80 }, { pGtSkip, 0 }, { pGtDrop, 0 }, { pChamber, 12 }, { pTone, 35 }, { pSinger, 6 }, { pSingerSize, -30 } } },
            { "Warden Protocol", { { pSource, 20 }, { pRoot, 8 }, { pOctave, 2 }, { pScale, 0 }, { pIntone, 100 }, { pAwakening, 85 }, { pLead, 90 }, { pRobot, 55 }, { pVocoder, 70 }, { pCant, 60 }, { pCadence, 60 }, { pGate, -45 }, { pChoir, 0 }, { pDepth, 45 }, { pMetal, 40 }, { pMight, 80 }, { pGlitch, 0 }, { pChamber, 5 }, { pSpread, 10 }, { pTone, 35 }, { pSinger, 7 }, { pSingerSize, 50 } } },
            { "Echo of Servitors", { { pSource, 15 }, { pRoot, 5 }, { pOctave, 2 }, { pScale, 3 }, { pIntone, 95 }, { pAwakening, 80 }, { pLead, 35 }, { pVocoder, 10 }, { pCant, 0 }, { pChoir, 100 }, { pUnison, 7 }, { pDetune, 80 }, { pDepth, 20 }, { pMetal, 0 }, { pGlitch, 0 }, { pChamber, 85 }, { pRoom, 1 }, { pPreDelay, 80 }, { pSpread, 100 }, { pTone, 10 }, { pSinger, 2 }, { pSingerSize, -15 } } },
            { "Rusted Hymn", { { pSource, 10 }, { pRoot, 3 }, { pOctave, 2 }, { pScale, 4 }, { pIntone, 85 }, { pAwakening, 75 }, { pLead, 70 }, { pRobot, 40 }, { pVocoder, 30 }, { pCant, 55 }, { pCadence, 40 }, { pChoir, 20 }, { pDetune, 70 }, { pDepth, 40 }, { pMetal, 75 }, { pCrush, 60 }, { pGlitch, 40 }, { pGlitchRate, 2.5f }, { pGlitchChance, 55 }, { pGtFreeze, 0 }, { pGtBit, 0 }, { pChamber, 10 }, { pTone, -25 }, { pSinger, 6 }, { pSingerSize, 50 } } },
            { "Distant Signal",     { { pSource, 15 }, { pRoot, 11 }, { pOctave, 3 }, { pScale, 1 }, { pIntone, 70 }, { pAwakening, 70 }, { pLead, 80 }, { pRobot, 20 }, { pShift, 120 }, { pVocoder, 25 }, { pCant, 10 }, { pChoir, 20 },
                                      { pMetal, 20 }, { pCrush, 25 }, { pGlitch, 30 }, { pGlitchRate, 1.0f }, { pGlitchChance, 40 }, { pGtStutter, 0 }, { pGtSkip, 0 }, { pGtBit, 0 }, { pChamber, 70 }, { pRoom, 1 }, { pPreDelay, 70 }, { pSpread, 85 }, { pMix, 85 }, { pTone, -15 }, { pSinger, 4 }, { pSingerSize, 10 } } },
            { "Iron Lullaby", { { pSource, 10 }, { pRoot, 5 }, { pOctave, 2 }, { pScale, 0 }, { pIntone, 100 }, { pAwakening, 45 }, { pLead, 95 }, { pRobot, 10 }, { pVocoder, 15 }, { pCant, 0 }, { pChoir, 25 }, { pDepth, 65 }, { pMetal, 10 }, { pGlitch, 0 }, { pChamber, 45 }, { pPreDelay, 20 }, { pSpread, 30 }, { pTone, -40 }, { pSinger, 7 }, { pSingerSize, -50 } } },
            { "Choir Compiler",     { { pSource, 30 }, { pRoot, 7 }, { pOctave, 3 }, { pScale, 2 }, { pIntone, 100 }, { pAwakening, 90 }, { pVocoder, 75 }, { pCant, 40 }, { pCadence, 70 }, { pChoir, 70 }, { pUnison, 6 }, { pDetune, 30 },
                                      { pMetal, 55 }, { pCrush, 35 }, { pGlitch, 50 }, { pGlitchRate, 8.0f }, { pGlitchSync, 4 }, { pGlitchChance, 60 }, { pGtFreeze, 0 }, { pGtSkip, 0 }, { pGtDrop, 0 }, { pChamber, 25 }, { pPreDelay, 5 }, { pTone, 20 }, { pSinger, 5 }, { pSingerSize, -30 } } },
            { "Final Verdict", { { pSource, 55 }, { pRoot, 7 }, { pOctave, 1 }, { pScale, 2 }, { pIntone, 100 }, { pVoice, 1 }, { pAwakening, 100 }, { pFormant, -30 }, { pVocoder, 40 }, { pCant, 80 }, { pCadence, 25 }, { pGate, -50 }, { pChoir, 100 }, { pUnison, 7 }, { pDetune, 60 }, { pDepth, 100 }, { pMetal, 20 }, { pMight, 70 }, { pGlitch, 0 }, { pChamber, 85 }, { pRoom, 1 }, { pPreDelay, 55 }, { pSpread, 100 }, { pTone, -60 }, { pSinger, 1 }, { pSingerSize, 20 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pHelmet:      return "ARMOUR: the sound inside a helmet: a short, boxy cavity (a ringing 3 ms comb) and a low-mid thickening. 0 is off.";
            case pSinger:      return "Who sings the generated voice: the Cant, the synth choir and the synth part of the Vocoder. Cantor is the original singer. Colossus is huge and slow, Hollow dark and closed, Cherub small and high, Husk hoarse and trembling, Locust a nasal rattle, Iron struck metal, Overtone a throat singer. You hear more of it with Generated up.";
            case pSingerSize:  return "How big the singer's throat is: up is larger and deeper, down is smaller and brighter. The note stays the same. 0 is the singer's own size.";
            case pAwakening:   return "0 is your own voice, untouched. 100 is the full machine. The tuned voice and the vocoder come first, then the cant, the depth, the metal, the glitches and the chamber, then the choir; at 0 the plugin passes your sound through unchanged (only delayed).";
            case pRoot:        return "The note the voice is intoned on. Your tuned voice snaps to the notes of Root + Scale; the chant stack, the cant, the choir, the robot ring and the tuned metal follow it too.";
            case pOctave:      return "Which octave the root sits in (1 is the deepest, 4 is high).";
            case pScale:       return "The notes your voice is tuned to, in any octave, and what the choir sings: Drone (the root alone), Fifth, Octaves, Minor Chord, or a tight Cluster.";
            case pIntone:      return "How hard your voice is tuned to the scale. 100 snaps every syllable dead onto a note, flat as a machine (hard tune); lower it glides there slowly and keeps some of your own melody. It also steadies the generated chant.";
            case pVocoder:     return "The vocoder: your speech shapes 20 bands of a carrier made from your own tuned voice, flattened to a buzz (with Generated up, the synth chant stack takes over), so it speaks your words with a hard metal edge.";
            case pCant:        return "The invented machine speech: made-up vowels sung with your own tuned voice as the source, fired only by your syllables and on your pitch. Above Generated 50 % it drifts back to its own pace and contour.";
            case pChoir:       return "The Rite Choir: copies of your own voice on the notes of the scale (Unison sets how many, Detune spreads them), each with its own formant and timing. With Generated up, a sustained synth choir joins in.";
            case pCarrier:     return "What the vocoder sings with: Stacked Saws (hard), Choir Pulses (nasal, vocal), Square Drone (hollow) or Comb Noise (pitched hiss).";
            case pDetune:      return "How far the choir copies (and the stacked synth voices) spread around their notes, in cents.";
            case pUnison:      return "How many copies of your voice sing in the choir (up to 6), and how many synth voices stack on each note of the generated chant.";
            case pCadence:     return "How fast the cant speaks: slow and deliberate to rapid chatter.";
            case pGate:        return "How loud your voice must be before the cant speaks.";
            case pDepth:       return "Your voice an octave down under the tuned voice, for weight (with Generated up, a sub tone on the root joins it).";
            case pMetal:       return "A ring modulator and comb resonator tuned to the root, on everything: metal in a tin. Adds a hard, hollow colour.";
            case pCrush:       return "Bit depth and sample rate reduction of your processed voice, for a clinical digital edge.";
            case pGlitch:      return "Data glitches on your processed voice: stutter, freeze, skip, a burst of bit-noise or a dropout. Seeded, so a seed repeats. 0 is off.";
            case pGlitchRate:  return "How many chances per second a glitch gets to happen (when Rate Sync is Free).";
            case pGlitchChance:return "The chance that each glitch opportunity actually fires.";
            case pGlitchSync:  return "Lock the glitch opportunities to the host tempo: a quarter, eighth, sixteenth or thirty-second note.";
            case pChamber:     return "A small, bright, metallic room around the machine voice (or the Cathedral, a long cold one).";
            case pRoom:        return "Chamber is short and metallic. Cathedral is long and vast.";
            case pMix:         return "Balance of your own voice and the machine. At 100, Awakening alone decides how much of you remains.";
            case pOutput:      return "Output level.";
            case pCeiling:     return "Maximum output level (look-ahead limiter).";
            case pDelta:       return "Plays only what the plugin is changing: the machine voice minus your original, lined up in time. Whatever it leaves alone is silent.";
            case pVoice:       return "Who is speaking. Any is the original layout. Low Voice reaches deeper, High Voice and Child / Falsetto move the 20 vocoder bands up so a small voice still comes out clear, and Whisper adds breath to the carrier and lowers the gate so an unvoiced voice still speaks.";
            case pMight:       return "A stronger machine: the three-band squash, punch and crunch of the Slam stage, plus more sub weight under the voice. It only changes the machine voice, and the level stays matched to your input. 0 is off.";
            case pSource:      return "Generated against your voice. 0 is only your own voice, processed (tuned, robot, choir of copies, vocoder on your own buzz). 100 is the 1.6 synth machine stack. 25 is the default: mainly an effect. Nothing sounds without input at any setting.";
            case pLead:        return "How loud your own voice is, hard-tuned to Root + Scale with its formants kept (the lead of the machine).";
            case pRobot:       return "A robot voice: your tuned voice ring-modulated by the root note (the Octave sets how low). 0 is off, 100 is the full ring.";
            case pShift:       return "A frequency shifter on your tuned voice: every partial moves by the same Hz, so it turns inharmonic, metallic and cold. 0 is off.";
            case pFormant:     return "Moves the formants of your tuned voice, its octave and its choir without changing the pitch: down is a bigger, deeper throat, up a smaller one. 0 keeps your own.";
            case pSpread:      return "How wide the choir stands: 0 puts every copy in the middle, 50 is the original width, 100 pushes them out to the sides. Applies to the copies of your voice and to the synth choir.";
            case pPreDelay:    return "A gap before the Chamber or Cathedral starts, in milliseconds, so the room does not smear the words. 0 is the original.";
            case pTone:        return "Tilts the machine voice: up makes it brighter and thinner, down darker and heavier. It only touches the machine; your own dry voice is left alone. 0 is off.";
            case pGtStutter:   return "Allow the stutter glitch (a slice that repeats and speeds up). Turn it off and Glitch never stutters.";
            case pGtFreeze:    return "Allow the freeze glitch (a held slice of sound).";
            case pGtSkip:      return "Allow the skip glitch (an earlier moment plays again).";
            case pGtBit:       return "Allow the bit burst (a short pattern of digital noise at the level of the sound).";
            case pGtDrop:      return "Allow the dropout (the sound cuts out for a moment). With every type off, Glitch does nothing.";
            default:           return "";
        }
    }
}
