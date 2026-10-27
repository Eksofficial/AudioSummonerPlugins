#pragma once

// Reliquary parameter table and presets.

#include "SkParams.h"

namespace rlq
{
    enum ParamIndex
    {
        pRelic, pNote, pOctave, pPlay, pChord, pArpRate,
        pRing, pBright, pStrike,
        pAge, pPlace, pSpace,
        pTrigger, pDry, pOutput, pCeiling,
        pThrough,
        kNumParams
    };

    enum Command { cmdRing = 0, cmdStop, cmdArm };

    inline const char* const kRelics[]   = { "Bell", "Bone Flute", "War Horn", "Music Box", "Temple Gong", "Tendon Harp", "Iron Chime" };
    inline const char* const kNotes[]    = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    inline const char* const kPlays[]    = { "Note", "Chord", "Arpeggio" };
    inline const char* const kChords[]   = { "Minor", "Major", "Sus", "Diminished", "Fifths", "Dread" };
    inline const char* const kPlaces[]   = { "Shrine", "Crypt", "Field" };
    inline const char* const kTriggers[] = { "Ring Button", "Input Hits", "Input Through Relic" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("relic",   "Relic",        kRelics, 0),
        sk::choice ("note",    "Note",         kNotes, 9),
        sk::cont   ("octave",  "Octave",       1.0f, 6.0f, 1.0f, 3.0f, 0, ""),
        sk::choice ("play",    "Play",         kPlays, 0),
        sk::choice ("chord",   "Chord",        kChords, 0),
        sk::cont   ("arpRate", "Arp Step",     0.03f, 0.8f, 0.01f, 0.16f, 2, "s", 0.2f),
        sk::cont   ("ring",    "Ring",         10.0f, 400.0f, 1.0f, 100.0f, 0, "%", 100.0f),
        sk::cont   ("bright",  "Brightness",   0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("strike",  "Your Sound",   0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("age",     "Age",          0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::choice ("place",   "Place",        kPlaces, 0),
        sk::cont   ("space",   "Space",        0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::choice ("trigger", "Trigger",      kTriggers, 0),
        sk::cont   ("dry",     "Dry Input",    0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",  "Relic Level",  -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling", "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("through", "Through",      0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Chapel Bell",        { { pRelic, 0 }, { pNote, 7 }, { pOctave, 3 }, { pRing, 160 }, { pPlace, 0 }, { pSpace, 55 } } },
            { "Funeral Toll",       { { pRelic, 0 }, { pNote, 2 }, { pOctave, 2 }, { pRing, 300 }, { pAge, 45 }, { pPlace, 1 }, { pSpace, 70 }, { pBright, 35 } } },
            { "Bone Flute",         { { pRelic, 1 }, { pNote, 4 }, { pOctave, 4 }, { pPlay, 2 }, { pChord, 0 }, { pArpRate, 0.22f }, { pAge, 25 } } },
            { "War Horn",           { { pRelic, 2 }, { pNote, 9 }, { pOctave, 2 }, { pRing, 140 }, { pPlace, 2 }, { pSpace, 50 } } },
            { "Cursed Music Box",   { { pRelic, 3 }, { pNote, 0 }, { pOctave, 5 }, { pPlay, 2 }, { pChord, 3 }, { pArpRate, 0.18f }, { pAge, 55 } } },
            { "Temple Gong",        { { pRelic, 4 }, { pNote, 5 }, { pOctave, 2 }, { pRing, 250 }, { pPlace, 0 }, { pSpace, 60 } } },
            { "Harp of Tendons",    { { pRelic, 5 }, { pNote, 2 }, { pOctave, 3 }, { pPlay, 2 }, { pChord, 0 }, { pArpRate, 0.09f }, { pAge, 20 } } },
            { "Iron Chimes",        { { pRelic, 6 }, { pNote, 11 }, { pOctave, 4 }, { pPlay, 1 }, { pChord, 4 }, { pRing, 180 } } },
            { "Relic Found",        { { pRelic, 3 }, { pNote, 0 }, { pOctave, 5 }, { pPlay, 2 }, { pChord, 1 }, { pArpRate, 0.07f }, { pAge, 0 }, { pSpace, 50 } } },
            { "Dread Chord",        { { pRelic, 0 }, { pNote, 1 }, { pOctave, 3 }, { pPlay, 1 }, { pChord, 5 }, { pRing, 220 }, { pAge, 35 }, { pPlace, 1 }, { pSpace, 65 } } },
            { "Drums Ring the Bell", { { pRelic, 0 }, { pNote, 9 }, { pOctave, 3 }, { pTrigger, 1 }, { pRing, 120 } } },
            { "Sympathetic Gong",   { { pRelic, 4 }, { pNote, 7 }, { pOctave, 2 }, { pTrigger, 2 }, { pPlay, 1 }, { pChord, 4 }, { pStrike, 0 }, { pRing, 200 }, { pThrough, 70 } } },
            { "Voice in the Bell",  { { pRelic, 0 }, { pNote, 9 }, { pOctave, 3 }, { pTrigger, 2 }, { pPlay, 1 }, { pChord, 0 }, { pStrike, 0 }, { pRing, 90 }, { pBright, 70 }, { pSpace, 45 } } },
            { "Harp Strings Hum",   { { pRelic, 5 }, { pNote, 2 }, { pOctave, 3 }, { pTrigger, 2 }, { pPlay, 1 }, { pChord, 4 }, { pStrike, 0 }, { pRing, 140 }, { pThrough, 85 } } },
            { "Iron Throat",        { { pRelic, 6 }, { pNote, 4 }, { pOctave, 3 }, { pTrigger, 2 }, { pPlay, 0 }, { pStrike, 0 }, { pRing, 60 }, { pAge, 40 }, { pPlace, 1 }, { pSpace, 55 } } },
            { "Horn of the Dead",   { { pRelic, 2 }, { pNote, 0 }, { pOctave, 2 }, { pTrigger, 2 }, { pPlay, 1 }, { pChord, 5 }, { pStrike, 0 }, { pRing, 120 }, { pAge, 30 }, { pPlace, 1 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pRelic: return "What your sound strikes: each relic is a set of tuned resonances with its own way of being played.";
            case pNote: return "The note the relic is tuned to.";
            case pOctave: return "The octave of the note.";
            case pPlay: return "One note, a chord, or the chord played as an arpeggio.";
            case pChord: return "The chord (for Chord and Arpeggio).";
            case pArpRate: return "Time between the notes of the arpeggio.";
            case pRing: return "How long the relic rings.";
            case pBright: return "How hard it is struck: soft and dark, or hard and bright.";
            case pStrike: return "How much of your own sound is heard with the relic.";
            case pAge: return "Cracks (it beats and goes out of tune), rust (dull and noisy) and missing tines.";
            case pPlace: return "Where it rings: a shrine, a crypt or an open field.";
            case pSpace: return "How much of the place you hear.";
            case pTrigger: return "Ring Button: rings when you press Ring. Input Hits: every hit of the track rings it. Input Through Relic: the track itself goes through the relic and comes out as it.";
            case pDry: return "Level of the track's own sound.";
            case pThrough: return "Input Through Relic: how much of the track goes through the relic instead of past it (100%: you only hear it through the relic).";
            case pOutput: return "Level of the relic.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
