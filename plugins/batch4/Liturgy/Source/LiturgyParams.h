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
        kNumParams
    };

    enum Command { cmdNone = 0 };

    inline const char* const kRoots[]    = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    inline const char* const kScales[]   = { "Drone", "Fifth", "Octaves", "Minor Chord", "Cluster" };
    inline const char* const kCarriers[] = { "Stacked Saws", "Choir Pulses", "Square Drone", "Comb Noise" };
    inline const char* const kSyncs[]    = { "Free", "1/4", "1/8", "1/16", "1/32" };
    inline const char* const kRooms[]    = { "Chamber", "Cathedral" };
    inline const char* const kVoices[]   = { "Any", "Low Voice", "High Voice", "Child / Falsetto", "Whisper" };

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
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Ancient Core",       {} },
            { "Iron Cantor",        { { pRoot, 0 }, { pOctave, 2 }, { pScale, 2 }, { pIntone, 100 }, { pVocoder, 55 }, { pCant, 85 }, { pChoir, 20 },
                                      { pCadence, 62 }, { pDepth, 45 }, { pMetal, 45 }, { pGlitch, 8 }, { pChamber, 22 } } },
            { "Data Priest",        { { pRoot, 9 }, { pOctave, 2 }, { pScale, 3 }, { pIntone, 92 }, { pCarrier, 1 }, { pVocoder, 75 }, { pCant, 55 }, { pChoir, 30 },
                                      { pUnison, 4 }, { pDetune, 18 }, { pGlitch, 35 }, { pGlitchRate, 3.5f }, { pGlitchSync, 3 }, { pCrush, 12 }, { pChamber, 35 } } },
            { "Cold Oracle",        { { pRoot, 4 }, { pOctave, 2 }, { pScale, 1 }, { pIntone, 100 }, { pAwakening, 55 }, { pVocoder, 60 }, { pCant, 25 }, { pChoir, 70 },
                                      { pDepth, 20 }, { pMetal, 10 }, { pGlitch, 0 }, { pChamber, 55 }, { pRoom, 1 } } },
            { "Foundry Choir",      { { pRoot, 7 }, { pOctave, 2 }, { pScale, 3 }, { pIntone, 80 }, { pCarrier, 1 }, { pVocoder, 70 }, { pCant, 20 }, { pChoir, 85 },
                                      { pUnison, 6 }, { pDetune, 40 }, { pDepth, 55 }, { pMetal, 40 }, { pGlitch, 5 }, { pChamber, 60 }, { pRoom, 1 } } },
            { "Dead Satellite",     { { pRoot, 11 }, { pOctave, 3 }, { pScale, 0 }, { pIntone, 95 }, { pAwakening, 85 }, { pCarrier, 3 }, { pVocoder, 85 }, { pCant, 30 }, { pChoir, 0 },
                                      { pDepth, 10 }, { pMetal, 60 }, { pCrush, 45 }, { pGlitch, 55 }, { pGlitchRate, 5.0f }, { pGlitchChance, 65 }, { pChamber, 40 } } },
            { "Gearwork Hymn",      { { pRoot, 5 }, { pOctave, 2 }, { pScale, 1 }, { pIntone, 88 }, { pCarrier, 2 }, { pVocoder, 65 }, { pCant, 60 }, { pChoir, 45 },
                                      { pCadence, 72 }, { pMetal, 70 }, { pDepth, 40 }, { pGlitch, 20 }, { pGlitchRate, 6.0f }, { pGlitchSync, 2 }, { pChamber, 28 } } },
            { "Fault Reading",      { { pRoot, 2 }, { pOctave, 2 }, { pScale, 4 }, { pIntone, 70 }, { pVocoder, 50 }, { pCant, 90 }, { pChoir, 10 },
                                      { pCadence, 80 }, { pGate, -42 }, { pGlitch, 70 }, { pGlitchRate, 7.0f }, { pGlitchChance, 70 }, { pCrush, 25 }, { pChamber, 20 } } },
            { "Slow Awakening",     { { pRoot, 0 }, { pOctave, 2 }, { pScale, 1 }, { pIntone, 90 }, { pAwakening, 28 }, { pVocoder, 90 }, { pCant, 60 }, { pChoir, 60 },
                                      { pDepth, 50 }, { pGlitch, 25 }, { pChamber, 45 }, { pRoom, 1 } } },
            { "Corrupted Archive",  { { pRoot, 6 }, { pOctave, 2 }, { pScale, 3 }, { pIntone, 60 }, { pAwakening, 90 }, { pCarrier, 0 }, { pVocoder, 70 }, { pCant, 65 }, { pChoir, 25 },
                                      { pDetune, 55 }, { pCrush, 60 }, { pGlitch, 85 }, { pGlitchRate, 9.0f }, { pGlitchChance, 80 }, { pChamber, 30 } } },
            { "Vault Intercom",     { { pRoot, 9 }, { pOctave, 3 }, { pScale, 0 }, { pIntone, 100 }, { pAwakening, 60 }, { pCarrier, 2 }, { pVocoder, 80 }, { pCant, 40 }, { pChoir, 0 },
                                      { pUnison, 1 }, { pDetune, 0 }, { pDepth, 0 }, { pMetal, 35 }, { pCrush, 18 }, { pGlitch, 12 }, { pChamber, 12 } } },
            { "Static Psalm",       { { pRoot, 3 }, { pOctave, 2 }, { pScale, 2 }, { pIntone, 85 }, { pCarrier, 3 }, { pVocoder, 85 }, { pCant, 35 }, { pChoir, 45 },
                                      { pDepth, 30 }, { pMetal, 30 }, { pCrush, 20 }, { pGlitch, 30 }, { pChamber, 50 }, { pRoom, 1 } } },
            { "Bell Tower Mainframe", { { pRoot, 7 }, { pOctave, 3 }, { pScale, 1 }, { pIntone, 100 }, { pCarrier, 1 }, { pVocoder, 55 }, { pCant, 30 }, { pChoir, 60 },
                                      { pMetal, 85 }, { pDepth, 25 }, { pGlitch, 6 }, { pChamber, 65 }, { pRoom, 1 } } },
            { "Furnace Litany",     { { pRoot, 10 }, { pOctave, 1 }, { pScale, 3 }, { pIntone, 95 }, { pAwakening, 100 }, { pVocoder, 60 }, { pCant, 75 }, { pChoir, 55 },
                                      { pUnison, 5 }, { pDetune, 30 }, { pDepth, 80 }, { pMetal, 55 }, { pCrush, 15 }, { pGlitch, 20 }, { pChamber, 40 }, { pRoom, 1 } } },
            { "Choir of One",       { { pRoot, 2 }, { pOctave, 2 }, { pScale, 3 }, { pIntone, 100 }, { pAwakening, 75 }, { pCarrier, 1 }, { pVocoder, 45 }, { pCant, 0 }, { pChoir, 100 },
                                      { pUnison, 7 }, { pDetune, 22 }, { pDepth, 30 }, { pMetal, 5 }, { pGlitch, 0 }, { pChamber, 60 }, { pRoom, 1 } } },
            { "Last Transmission",  { { pRoot, 4 }, { pOctave, 3 }, { pScale, 1 }, { pIntone, 78 }, { pAwakening, 50 }, { pCarrier, 3 }, { pVocoder, 90 }, { pCant, 50 }, { pChoir, 15 },
                                      { pDepth, 5 }, { pCrush, 55 }, { pGlitch, 60 }, { pGlitchRate, 4.0f }, { pGlitchChance, 55 }, { pChamber, 25 }, { pMix, 90 } } },
            { "Deep Cantor",        { { pRoot, 0 }, { pOctave, 1 }, { pScale, 2 }, { pIntone, 100 }, { pVoice, 1 }, { pVocoder, 70 }, { pCant, 60 }, { pChoir, 40 }, { pDepth, 60 }, { pMetal, 35 }, { pMight, 55 }, { pChamber, 30 } } },
            { "Bright Acolyte",     { { pRoot, 7 }, { pOctave, 3 }, { pScale, 1 }, { pIntone, 95 }, { pVoice, 2 }, { pVocoder, 75 }, { pCant, 35 }, { pChoir, 55 }, { pDepth, 20 }, { pMetal, 25 }, { pMight, 25 }, { pChamber, 45 }, { pRoom, 1 } } },
            { "Small Voice Furnace",{ { pRoot, 4 }, { pOctave, 2 }, { pScale, 3 }, { pIntone, 100 }, { pVoice, 3 }, { pAwakening, 85 }, { pCarrier, 1 }, { pVocoder, 80 }, { pCant, 30 }, { pChoir, 60 }, { pDepth, 50 }, { pMight, 70 }, { pChamber, 40 } } },
            { "Breath Machine",     { { pRoot, 9 }, { pOctave, 2 }, { pScale, 0 }, { pIntone, 90 }, { pVoice, 4 }, { pAwakening, 80 }, { pCarrier, 3 }, { pVocoder, 85 }, { pCant, 20 }, { pChoir, 25 }, { pMetal, 30 }, { pMight, 40 }, { pChamber, 50 }, { pRoom, 1 } } },
            { "Juggernaut Rite",    { { pRoot, 2 }, { pOctave, 1 }, { pScale, 3 }, { pIntone, 100 }, { pAwakening, 100 }, { pVocoder, 85 }, { pCant, 70 }, { pChoir, 70 }, { pUnison, 7 }, { pDetune, 35 }, { pDepth, 80 }, { pMetal, 60 }, { pMight, 100 }, { pGlitch, 25 }, { pChamber, 45 }, { pRoom, 1 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pAwakening:   return "0 is your own voice, barely touched. 100 is the full machine. The voices, the depth, the glitches and the chamber arrive in that order as you turn it up; at 0 the plugin passes your sound through unchanged.";
            case pRoot:        return "The note the voice is intoned on. The chant stack, the cant, the choir, the sub and the tuned metal all follow it.";
            case pOctave:      return "Which octave the root sits in (1 is the deepest, 4 is high).";
            case pScale:       return "What is sung on the root: Drone (the root alone), Fifth, Octaves, Minor Chord, or a tight Cluster.";
            case pIntone:      return "How hard the pitch is locked. 100 is dead on the note, flat as a machine. Lower, the chant leans and wanders a few semitones with your rhythm.";
            case pVocoder:     return "The vocoder voice: your speech shapes 20 bands of a chant stack tuned to the root, so it speaks in your words, on one note.";
            case pCant:        return "The invented machine speech: made-up syllables (vowel pairs and a nasal hum) fired by your rhythm and intoned on the root. It speaks in your cadence without words.";
            case pChoir:       return "A quiet sustained choir on the root chord. It swells with your voice and fades behind it.";
            case pCarrier:     return "What the vocoder sings with: Stacked Saws (hard), Choir Pulses (nasal, vocal), Square Drone (hollow) or Comb Noise (pitched hiss).";
            case pDetune:      return "How far the stacked voices spread around the root, in cents.";
            case pUnison:      return "How many voices are stacked on each note of the chant.";
            case pCadence:     return "How fast the cant speaks: slow and deliberate to rapid chatter.";
            case pGate:        return "How loud your voice must be before the cant speaks.";
            case pDepth:       return "A sub-octave tone under the root that follows your voice, for weight.";
            case pMetal:       return "A ring modulator and comb resonator tuned to the root: metal in a tin. Adds a hard, hollow colour.";
            case pCrush:       return "Bit depth and sample rate reduction, for a clinical digital edge.";
            case pGlitch:      return "Data glitches: stutter, freeze, skip, a burst of bit-noise or a dropout. Seeded, so a seed repeats. 0 is off.";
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
            default:           return "";
        }
    }
}
