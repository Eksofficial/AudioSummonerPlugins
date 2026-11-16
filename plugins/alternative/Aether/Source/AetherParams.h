#pragma once

// Aether parameter table and presets.

#include "SkParams.h"
#include <vector>

namespace aet
{
    enum ParamIndex
    {
        pPitch, pFine,                   // the shift
        pFormant, pLock,                 // the voice
        pTonal, pTrans, pLink,           // artifact control
        pQuality,
        pMix, pOutput,
        kNumParams
    };

    enum Command { cmdNone = 0 };

    inline const char* const kQualityNames[3] = { "Live", "Balanced", "Ultra" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("pitch",    "Pitch",            -24.0f, 24.0f, 0.01f, 0.0f, 2, "st"),
        sk::cont ("fine",     "Fine",            -100.0f, 100.0f, 0.1f, 0.0f, 1, "ct"),
        sk::cont ("formant",  "Formant",          -12.0f, 12.0f, 0.01f, 0.0f, 2, "st"),
        sk::toggle ("lock",   "Keep Formants", false),
        sk::cont ("tonal",    "Tonality Limit",   1000.0f, 20000.0f, 10.0f, 8000.0f, 0, "Hz", 6000.0f),
        sk::cont ("trans",    "Transient Focus",  0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::toggle ("link",   "Stereo Link", true),
        sk::choice ("quality", "Quality",         kQualityNames, 1),
        sk::cont ("mix",      "Mix",              0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("output",   "Output",          -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Neutral",             {} },
            { "Octave Up",           { { pPitch, 12 } } },
            { "Octave Down",         { { pPitch, -12 } } },
            { "Fifth Up",            { { pPitch, 7 } } },
            { "Fourth Down",         { { pPitch, -5 } } },
            { "Minor Third Up",      { { pPitch, 3 } } },
            { "Voice Up (Natural)",  { { pPitch, 3 }, { pLock, 1 }, { pQuality, 0 } } },
            { "Voice Down (Natural)", { { pPitch, -4 }, { pLock, 1 }, { pQuality, 0 } } },
            { "Gender Up",           { { pPitch, 3 }, { pFormant, 3 }, { pLock, 1 }, { pQuality, 0 } } },
            { "Gender Down",         { { pPitch, -3 }, { pFormant, -3 }, { pLock, 1 }, { pQuality, 0 } } },
            { "Ogre",                { { pPitch, -9 }, { pFormant, -5 }, { pLock, 1 } } },
            { "Imp",                 { { pPitch, 9 }, { pFormant, 5 }, { pLock, 1 } } },
            { "Chipmunk",            { { pPitch, 12 } } },
            { "Giant",               { { pPitch, -12 } } },
            { "Fifth Harmony",       { { pPitch, 7 }, { pMix, 45 } } },
            { "Wide Detune",         { { pPitch, 0 }, { pFine, 14 }, { pMix, 50 } } },
            { "Whisper Safe",        { { pTonal, 4500 }, { pTrans, 85 } } },
            { "Chords (Ultra)",      { { pQuality, 2 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pPitch:   return "How far to move the pitch, in semitones (12 = an octave). The sound keeps its length: nothing is stretched. Changes glide, so you can automate it without clicks.";
            case pFine:    return "A fine pitch offset in cents (100 = a semitone), added to Pitch. Use it to detune, or with Mix at about half for a chorus.";
            case pFormant: return "Moves the body of the sound (the formants) up or down by itself, in semitones. With Keep Formants on, 0 leaves the voice's character exactly where it was; moving it makes a voice smaller or larger.";
            case pLock:    return "On: the character of the sound (a voice's vowels and size, an instrument's body) stays where it was while the pitch moves: a voice sings higher without turning into a chipmunk. Off: the character moves with the pitch, like a tape (best for music, chords and effects).";
            case pTonal:   return "Above this frequency the sound is left alone and only the part below it is shifted. Cymbals, hiss and air stay clean, and the shifted part is the part you hear as pitch.";
            case pTrans:   return "How readily a hit (a drum, a consonant, a pick) is kept sharp. Higher keeps hits crisp; lower lets them blend into the shifted sound.";
            case pLink:    return "On: both channels move together, so the stereo image and the phase between them survive the shift. Off: each channel is shifted on its own.";
            case pQuality: return "Live: 21 ms of delay, for playing through it. Balanced: 43 ms. Ultra: 85 ms and the cleanest, and the only one that keeps chords of low, close notes apart. The delay is reported to your host, which lines the tracks up.";
            case pMix:     return "Dry against shifted (the dry sound is delayed to line up, so a half mix is a true harmony, not a comb filter).";
            case pOutput:  return "Output level.";
            default:       return "";
        }
    }
}
