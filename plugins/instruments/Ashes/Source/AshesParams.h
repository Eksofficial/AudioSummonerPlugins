#pragma once

// Ashes parameter table, presets and help. Everything that shapes the sound is a saved, automatable parameter
// (so renders match what you heard); the painting is saved with the session beside them.

#include "SkParams.h"

namespace ash
{
    enum ParamIndex
    {
        pMethod, pBlend,
        pStart, pSpeed, pFreeze, pEnd, pLoopFrom, pLoopTo,
        pRootAuto, pRoot, pPitch, pFine, pFormant, pKeepFormant,
        pPartials, pNoise, pPrism, pTwins, pComb, pCombSpace, pPluck, pBlur, pChoir, pThread, pCarrier,
        pCutoff, pReso, pBright,
        pAttack, pDecay, pSustain, pRelease, pVelocity, pMono, pGlide,
        pDriftTarget, pDriftRate, pDriftDepth,
        pPaint, pOutput, pCeiling,
        pStretch, pScatter, pLikeness,
        kNumParams
    };

    enum Method { mGilded, mTapestry, mVoice, mPages, kMethods };
    enum EndMode { endHold, endFade, endLoop, endBounce };
    enum Carrier { carBuzz, carPulse, carSaws, carNoise };
    enum DriftTarget { dtPosition, dtPitch, dtFormant, dtBlend, dtCutoff };

    inline const char* const kMethodChoices[]  = { "Gilded", "Tapestry", "Voice", "Pages" };
    inline const char* const kEndChoices[]     = { "Hold", "Fade", "Loop", "Bounce" };
    inline const char* const kCarrierChoices[] = { "Buzz", "Pulse", "Saws", "Noise" };
    inline const char* const kDriftChoices[]   = { "Position", "Pitch", "Formant", "Blend", "Cutoff" };

    // A new Ashes opens at this Likeness (the first preset); a session or user preset saved before 0.5.0 has no
    // Likeness and loads at 100, the old sound (AshesProcessor::setStateInformation).
    constexpr float kLikenessDefault = 40.0f;

    // the ranges of the spreading controls (0.5.0): Scatter up to an octave, Choir up to a semitone, gently at first
    inline double scatterSemis (double s) { return s + 11.0 * s * s * s; }
    inline double choirSemis (double c) { return 0.3 * c + 0.7 * c * c * c; }

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("method",   "Method",        kMethodChoices, 0),
        sk::cont   ("blend",    "Blend",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),

        sk::cont   ("start",    "Start",         0.0f, 100.0f, 0.1f, 0.0f, 1, "%"),
        sk::cont   ("speed",    "Speed",         -400.0f, 400.0f, 1.0f, 100.0f, 0, "%"),
        sk::toggle ("freeze",   "Freeze",        false),
        sk::choice ("end",      "End",           kEndChoices, 0),
        sk::cont   ("loopfrom", "Loop From",     0.0f, 100.0f, 0.1f, 0.0f, 1, "%"),
        sk::cont   ("loopto",   "Loop To",       0.0f, 100.0f, 0.1f, 100.0f, 1, "%"),

        sk::toggle ("rootauto", "Auto Root",     true),
        sk::cont   ("root",     "Root",          12.0f, 108.0f, 1.0f, 60.0f, 0, ""),
        sk::cont   ("pitch",    "Pitch",         -24.0f, 24.0f, 1.0f, 0.0f, 0, "st"),
        sk::cont   ("fine",     "Fine",          -100.0f, 100.0f, 1.0f, 0.0f, 0, "ct"),
        sk::cont   ("formant",  "Formant",       -24.0f, 24.0f, 0.1f, 0.0f, 1, "st"),
        sk::toggle ("keepform", "Keep Formants", true),

        sk::cont   ("partials", "Partials",      4.0f, 96.0f, 1.0f, 96.0f, 0, ""),
        sk::cont   ("noise",    "Noise",         0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("prism",    "Prism",         -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("twins",    "Twins",         -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("comb",     "Comb",          0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("combspc",  "Comb Spacing",  1.0f, 8.0f, 0.01f, 2.0f, 2, ""),
        sk::cont   ("pluck",    "Pluck",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("blur",     "Blur",          0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("choir",    "Choir",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("thread",   "Thread",        0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::choice ("carrier",  "Carrier",       kCarrierChoices, 2),

        sk::cont   ("cutoff",   "Cutoff",        40.0f, 20000.0f, 1.0f, 20000.0f, 0, "Hz", 1500.0f),
        sk::cont   ("reso",     "Resonance",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("bright",   "Brightness",    -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB/oct"),

        sk::cont   ("attack",   "Attack",        0.0f, 5000.0f, 1.0f, 4.0f, 0, "ms", 300.0f),
        sk::cont   ("decay",    "Decay",         1.0f, 10000.0f, 1.0f, 600.0f, 0, "ms", 800.0f),
        sk::cont   ("sustain",  "Sustain",       0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("release",  "Release",       1.0f, 10000.0f, 1.0f, 250.0f, 0, "ms", 800.0f),
        sk::cont   ("velocity", "Velocity",      0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::toggle ("mono",     "Mono",          false),
        sk::cont   ("glide",    "Glide",         0.0f, 2000.0f, 1.0f, 60.0f, 0, "ms", 300.0f),

        sk::choice ("drifttgt", "Drift Target",  kDriftChoices, 0),
        sk::cont   ("driftrate","Drift Rate",    0.01f, 20.0f, 0.01f, 0.3f, 2, "Hz", 1.0f),
        sk::cont   ("driftdep", "Drift Depth",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),

        sk::cont   ("paint",    "Painting",      0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",   "Output",        -30.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",       -12.0f, 0.0f, 0.1f, -0.3f, 1, "dB"),
        sk::cont   ("stretch",  "Stretch",       -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("scatter",  "Scatter",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("likeness", "Likeness",      0.0f, 100.0f, 1.0f, kLikenessDefault, 0, "%"),
    };

    // the defaults above are the first preset, so a new instance shows it unedited; presets list only what they change.
    // 0.5.0: the first preset is Remade in ash (Likeness 40); the presets of 0.4.0 keep their places and their sound
    // (Likeness 100) unless retuned below; Gilded likeness, the old first preset, and three new ones come at the end.
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Remade in ash",         { } },
            { "Spoken in gold",        { { pLikeness, 100 }, { pMethod, mGilded }, { pEnd, endHold }, { pKeepFormant, 1 }, { pAttack, 2 }, { pRelease, 120 }, { pOutput, -4 } } },
            { "Frozen breath",         { { pLikeness, 100 }, { pMethod, mGilded }, { pFreeze, 1 }, { pStart, 35 }, { pBlur, 60 }, { pChoir, 55 }, { pAttack, 900 }, { pRelease, 2500 }, { pEnd, endLoop }, { pOutput, 6 } } },
            { "Bell of the likeness",  { { pLikeness, 30 }, { pMethod, mGilded }, { pPrism, 70 }, { pPluck, 55 }, { pDecay, 3500 }, { pSustain, 0 }, { pRelease, 3000 }, { pNoise, 20 }, { pOutput, 12 } } },
            { "Hollow organ",          { { pLikeness, 25 }, { pMethod, mGilded }, { pPrism, -100 }, { pTwins, -100 }, { pFreeze, 1 }, { pStart, 25 }, { pNoise, 0 }, { pAttack, 60 }, { pRelease, 600 }, { pOutput, 2.5 } } },
            { "Combed relic",          { { pLikeness, 100 }, { pMethod, mGilded }, { pComb, 85 }, { pCombSpace, 3 }, { pSpeed, 40 }, { pEnd, endBounce }, { pChoir, 30 }, { pOutput, 8 } } },
            { "Woven choir",           { { pLikeness, 55 }, { pMethod, mTapestry }, { pThread, 75 }, { pChoir, 60 }, { pSpeed, 50 }, { pEnd, endBounce }, { pAttack, 400 }, { pRelease, 1500 }, { pOutput, 4 } } },
            { "Whispered tapestry",    { { pLikeness, 100 }, { pMethod, mTapestry }, { pThread, 10 }, { pEnd, endHold }, { pRelease, 300 }, { pOutput, -10.5 } } },
            { "Stone mouth",           { { pLikeness, 100 }, { pMethod, mVoice }, { pCarrier, carBuzz }, { pEnd, endHold }, { pNoise, 100 }, { pOutput, -19.5 } } },
            { "Choir of saws",         { { pLikeness, 50 }, { pMethod, mVoice }, { pCarrier, carSaws }, { pSpeed, 60 }, { pEnd, endLoop }, { pAttack, 150 }, { pRelease, 900 }, { pChoir, 40 }, { pOutput, -7.5 } } },
            { "Lower the mask",        { { pLikeness, 100 }, { pMethod, mVoice }, { pCarrier, carPulse }, { pFormant, -5 }, { pPitch, -12 }, { pEnd, endHold }, { pOutput, -18.5 } } },
            { "Turning pages",         { { pLikeness, 100 }, { pMethod, mPages }, { pSpeed, 25 }, { pEnd, endBounce }, { pAttack, 30 }, { pRelease, 700 }, { pChoir, 35 }, { pOutput, 4.5 } } },
            { "Pressed page",          { { pLikeness, 100 }, { pMethod, mPages }, { pFreeze, 1 }, { pStart, 40 }, { pDriftTarget, dtPosition }, { pDriftRate, 0.15f }, { pDriftDepth, 30 }, { pCutoff, 6000 }, { pOutput, -14.5 } } },
            { "Ashes to ashes",        { { pLikeness, 60 }, { pMethod, mGilded }, { pBlend, 50 }, { pSpeed, 30 }, { pEnd, endBounce }, { pBlur, 40 }, { pChoir, 45 }, { pAttack, 700 }, { pRelease, 3000 }, { pOutput, 4 } } },
            { "Slow scorch",           { { pLikeness, 100 }, { pMethod, mGilded }, { pSpeed, 8 }, { pEnd, endHold }, { pBlur, 25 }, { pAttack, 1200 }, { pRelease, 4000 }, { pOutput, 11.5 } } },
            { "Voice into bell",       { { pLikeness, 35 }, { pMethod, mGilded }, { pStretch, 55 }, { pSpeed, 60 }, { pEnd, endBounce }, { pChoir, 25 }, { pAttack, 30 }, { pRelease, 2200 }, { pOutput, 5.5 } } },
            { "Struck bar choir",      { { pLikeness, 30 }, { pMethod, mTapestry }, { pStretch, 80 }, { pThread, 85 }, { pChoir, 45 }, { pPluck, 40 }, { pAttack, 8 }, { pRelease, 1800 }, { pOutput, 12 } } },
            { "Swarm of ghosts",       { { pLikeness, 70 }, { pMethod, mGilded }, { pScatter, 60 }, { pBlur, 35 }, { pChoir, 60 }, { pSpeed, 20 }, { pEnd, endLoop }, { pAttack, 500 }, { pRelease, 2500 }, { pOutput, 7.5 } } },
            { "Squeezed throat",       { { pLikeness, 100 }, { pMethod, mGilded }, { pStretch, -70 }, { pTwins, 40 }, { pNoise, 60 }, { pSpeed, 70 }, { pEnd, endBounce }, { pOutput, 0 } } },
            { "Backwards rite",        { { pLikeness, 100 }, { pMethod, mGilded }, { pSpeed, -100 }, { pStart, 100 }, { pEnd, endFade }, { pOutput, -4.5 } } },
            { "Gilded likeness",       { { pLikeness, 100 }, { pOutput, -4 } } },
            { "Ember choir",           { { pLikeness, 20 }, { pMethod, mTapestry }, { pThread, 70 }, { pChoir, 70 }, { pSpeed, 40 }, { pEnd, endLoop }, { pAttack, 300 }, { pRelease, 2000 }, { pOutput, 4 } } },
            { "Glass of the likeness", { { pLikeness, 15 }, { pMethod, mGilded }, { pStretch, 35 }, { pScatter, 25 }, { pChoir, 40 }, { pPluck, 25 }, { pAttack, 5 }, { pRelease, 2500 }, { pOutput, 8.5 } } },
            { "Burnt to the saw",      { { pLikeness, 10 }, { pMethod, mVoice }, { pCarrier, carSaws }, { pChoir, 50 }, { pSpeed, 60 }, { pEnd, endLoop }, { pAttack, 80 }, { pRelease, 900 }, { pOutput, -7.5 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pMethod:      return "How the sound is rebuilt. Gilded: up to 96 sine partials that follow the ones it heard, plus its noise in 32 bands (the most faithful, words stay clear). Tapestry: breathy resonators at the note's harmonics, shaped by the sound's spectrum. Voice: a carrier (Carrier) spoken through the sound's 32-band spectrum, like a vocoder. Pages: single-cycle tables cut from the sound, scanned by position.";
            case pBlend:       return "From the sound in page A to the one in page B. In Gilded both are rebuilt, each in a colour between its own and the other's; in Tapestry and Voice their spectra morph; in Pages their tables cross.";
            case pStart:       return "Where in the sound a note starts, as a share of its length.";
            case pSpeed:       return "How fast a note moves through the sound, independent of its pitch: 100 % is as recorded, 0 stands still, negative plays it backwards.";
            case pFreeze:      return "Hold every note where it is in the sound; the spectrum stays, alive, until you let go.";
            case pEnd:         return "What a note does at the end of the sound: Hold the last moment, Fade out, Loop between Loop From and Loop To, or Bounce back and forth between them.";
            case pLoopFrom:    return "Where Loop and Bounce turn back to, as a share of the sound's length.";
            case pLoopTo:      return "Where Loop and Bounce turn, as a share of the sound's length.";
            case pRootAuto:    return "On: the sound's own pitch is found (the median of its voiced parts), so a note plays at its real pitch. Off: Root says which note plays the sound as recorded.";
            case pRoot:        return "With Auto Root off: the note that plays the sound at its recorded pitch (60 is middle C).";
            case pPitch:       return "Transpose, in semitones.";
            case pFine:        return "Fine tuning, in cents.";
            case pFormant:     return "Gilded, Tapestry and Voice: move the sound's vowels and resonances up or down, in semitones, without changing the pitch.";
            case pKeepFormant: return "Gilded: keep the vowels where they were when you play higher or lower (on), or let them move with the pitch like a sampler (off). Tapestry and Voice always keep them; Pages always moves them, like a sampler.";
            case pPartials:    return "Gilded: how many partials are rebuilt (the loudest first).";
            case pNoise:       return "Gilded and Voice: how much of the sound's noise (breath, consonants, scrape) is rebuilt beside the partials.";
            case pPrism:       return "Gilded: pull every partial onto the note's harmonic series (to -100 %, pure and in tune) or push them off it, the low harmonics too (to +100 %, bells and metal).";
            case pTwins:       return "Gilded, Tapestry and Voice: thin the even harmonics (to -100 %, hollow like a clarinet) or the odd ones (to +100 %). The breath and consonants are thinned too.";
            case pComb:        return "Gilded, Tapestry and Voice: cut harmonics in a repeating pattern, like a flanger frozen in place. The breath and consonants are cut too.";
            case pCombSpace:   return "How many harmonics apart the Comb's gaps are.";
            case pPluck:       return "Gilded, Tapestry and Voice: the higher partials die away faster after each note, like a plucked string.";
            case pBlur:        return "Gilded: smear the sound's motion in time, from as recorded to a slow wash.";
            case pChoir:       return "Spread the sound across the stereo field, detuned (up to a semitone at 100 %): one voice becomes many (Gilded and Tapestry spread each partial, Voice detunes its carrier, Pages plays three tables).";
            case pThread:      return "Tapestry: how narrow its resonators are, from breath (low) to pure ringing tones (high).";
            case pCarrier:     return "Voice: what speaks through the sound: Buzz (a narrow pulse, the most like a voice), Pulse, Saws (three detuned) or Noise (a whisper).";
            case pCutoff:      return "A low-pass filter on each note.";
            case pReso:        return "The low-pass filter's resonance.";
            case pBright:      return "Gilded, Tapestry and Voice: tilt the spectrum darker or brighter, in dB per octave around 1 kHz.";
            case pAttack:      return "How long a note takes to rise.";
            case pDecay:       return "How long a note takes to fall to Sustain.";
            case pSustain:     return "The level a held note stays at.";
            case pRelease:     return "How long a note takes to fade after you let go.";
            case pVelocity:    return "How much harder notes are louder.";
            case pMono:        return "One note at a time, gliding from one to the next.";
            case pGlide:       return "Mono: how long the glide between notes takes.";
            case pDriftTarget: return "What the slow modulator moves: the Position in the sound, Pitch, Formant, Blend or Cutoff. The mod wheel adds to its depth.";
            case pDriftRate:   return "How fast the modulator moves.";
            case pDriftDepth:  return "How far the modulator moves.";
            case pPaint:       return "Gilded, Tapestry and Voice: how strongly your painting on the pages applies (gold raises a part of the sound, the knife cuts it).";
            case pOutput:      return "The output level, into a peak limiter.";
            case pCeiling:     return "The limiter's ceiling.";
            case pStretch:     return "Gilded and Tapestry: push the harmonics apart (to +100 %: a struck bar, a bell, a gong) or squeeze them together (to -100 %: a dense, buzzing cluster). The sound's vowels follow the new places, so a voice can become a bell and still half-speak (lower Likeness for a pure bell). In Gilded the breath is stretched too.";
            case pScatter:     return "Gilded and Tapestry: every partial takes its own fixed place off the harmonic series, a few cents at first, up to an octave at 100 %: a voice turns to a swarm, a chord of ghosts, broken glass.";
            case pLikeness:    return "Gilded, Tapestry and Voice: how much of the sound's own colour and motion the rebuilt note keeps. 100 % is a faithful likeness (its vowels, its attacks); lower, its spectrum gives way to the method's own plain one at the same loudness and its motion softens, so only its pitch, timing and loudness are left at 0 %.";
            default:           return "";
        }
    }
}
