#pragma once

// Incant parameter table and presets.

#include "SkParams.h"

namespace inc
{
    enum ParamIndex
    {
        pPower, pChargeTime, pRelease,
        pAbyss, pDeep, pFifth, pHigh,
        pGhost, pGhostOffset,
        pResonance, pResRing,
        pShimmer, pInterval, pTail,
        pCharacter, pWidth, pDry, pWet, pCeiling,
        pSync, pClose,
        kNumParams
    };

    inline const char* const kIntervals[] = { "Octave Up", "Fifth Up", "Twelfth Up", "Octave Down" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("power",       "Power",            0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont ("chargeTime",  "Charge Time",      0.2f,  10.0f, 0.1f,   2.5f, 1, "s", 2.0f),
        sk::cont ("release",     "Release",          0.2f,  10.0f, 0.1f,   1.5f, 1, "s", 2.0f),
        sk::cont ("abyss",       "Abyss (-2 oct)",   0.0f, 100.0f, 1.0f,   0.0f, 0, "%"),
        sk::cont ("deep",        "Deep (-1 oct)",    0.0f, 100.0f, 1.0f,  40.0f, 0, "%"),
        sk::cont ("fifth",       "Fifth",            0.0f, 100.0f, 1.0f,   0.0f, 0, "%"),
        sk::cont ("high",        "High (+1 oct)",    0.0f, 100.0f, 1.0f,  15.0f, 0, "%"),
        sk::cont ("ghost",       "Ghost",            0.0f, 100.0f, 1.0f,  35.0f, 0, "%"),
        sk::cont ("ghostOffset", "Ghost Offset",     5.0f,  80.0f, 0.5f,  28.0f, 1, "ms"),
        sk::cont ("resonance",   "Resonance",        0.0f, 100.0f, 1.0f,  25.0f, 0, "%"),
        sk::cont ("resRing",     "Resonance Ring",   0.0f, 100.0f, 1.0f,  60.0f, 0, "%"),
        sk::cont ("shimmer",     "Shimmer",          0.0f, 100.0f, 1.0f,  30.0f, 0, "%"),
        sk::choice ("interval",  "Shimmer Interval", kIntervals, 0),
        sk::cont ("tail",        "Tail",             0.5f,  15.0f, 0.1f,   4.0f, 1, "s", 4.0f),
        sk::cont ("character",   "Character",     -100.0f, 100.0f, 1.0f,   0.0f, 0, ""),
        sk::cont ("width",       "Width",            0.0f, 100.0f, 1.0f,  70.0f, 0, "%"),
        sk::cont ("dry",         "Dry",              0.0f, 100.0f, 1.0f,  85.0f, 0, "%"),
        sk::cont ("wet",         "Wet",              0.0f, 100.0f, 1.0f,  80.0f, 0, "%"),
        sk::cont ("ceiling",     "Ceiling",        -12.0f,   0.0f, 0.1f,  -1.0f, 1, "dB"),
        sk::cont ("sync",        "Sync",             0.0f, 100.0f, 1.0f,  80.0f, 0, "%"),
        sk::cont ("close",       "Closeness",        0.0f, 100.0f, 1.0f,  40.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Archmage",          { { pPower, 60 }, { pDeep, 45 }, { pHigh, 25 }, { pGhost, 40 }, { pResonance, 30 }, { pShimmer, 40 }, { pTail, 5.0f }, { pCharacter, 10 } } },
            { "Lich King",         { { pPower, 70 }, { pAbyss, 35 }, { pDeep, 60 }, { pHigh, 0 }, { pGhost, 55 }, { pGhostOffset, 45 }, { pResonance, 35 },
                                     { pShimmer, 20 }, { pInterval, 3 }, { pCharacter, -70 }, { pDry, 70 } } },
            { "Seraph",            { { pPower, 45 }, { pDeep, 10 }, { pFifth, 30 }, { pHigh, 55 }, { pGhost, 30 }, { pResonance, 20 }, { pShimmer, 65 },
                                     { pTail, 7.0f }, { pCharacter, 80 } } },
            { "Demon Tongue",      { { pPower, 85 }, { pChargeTime, 1.2f }, { pAbyss, 60 }, { pDeep, 70 }, { pHigh, 0 }, { pGhost, 25 }, { pResonance, 45 },
                                     { pResRing, 75 }, { pShimmer, 10 }, { pInterval, 3 }, { pCharacter, -100 }, { pDry, 55 } } },
            { "Oracle's Chorus",   { { pPower, 40 }, { pSync, 55 }, { pDeep, 35 }, { pFifth, 45 }, { pHigh, 35 }, { pGhost, 60 }, { pGhostOffset, 18 }, { pResonance, 15 },
                                     { pShimmer, 45 }, { pInterval, 1 }, { pTail, 6.0f }, { pCharacter, 30 }, { pWidth, 100 } } },
            { "Storm Caller",      { { pPower, 100 }, { pChargeTime, 4.0f }, { pRelease, 3.0f }, { pDeep, 50 }, { pHigh, 30 }, { pGhost, 30 },
                                     { pResonance, 40 }, { pShimmer, 50 }, { pInterval, 2 }, { pTail, 8.0f }, { pCharacter, 20 } } },
            { "Whispering Wraith", { { pPower, 30 }, { pClose, 90 }, { pSync, 55 }, { pDeep, 0 }, { pHigh, 20 }, { pGhost, 100 }, { pGhostOffset, 60 }, { pResonance, 0 }, { pShimmer, 35 },
                                     { pTail, 9.0f }, { pCharacter, 40 }, { pDry, 40 }, { pWet, 100 } } },
            { "Runic Chant",       { { pPower, 55 }, { pAbyss, 20 }, { pDeep, 55 }, { pFifth, 35 }, { pGhost, 20 }, { pResonance, 70 }, { pResRing, 85 },
                                     { pShimmer, 25 }, { pTail, 5.0f }, { pCharacter, -20 } } },
            { "Possessed",         { { pPower, 75 }, { pSync, 35 }, { pClose, 75 }, { pAbyss, 50 }, { pDeep, 20 }, { pHigh, 40 }, { pGhost, 70 }, { pGhostOffset, 12 }, { pResonance, 50 },
                                     { pResRing, 90 }, { pShimmer, 15 }, { pCharacter, -40 }, { pDry, 50 } } },
            { "Celestial Choir",   { { pPower, 35 }, { pSync, 60 }, { pClose, 15 }, { pDeep, 25 }, { pFifth, 50 }, { pHigh, 60 }, { pGhost, 45 }, { pResonance, 25 }, { pShimmer, 85 },
                                     { pTail, 12.0f }, { pCharacter, 60 }, { pWidth, 100 }, { pDry, 60 } } },
            { "Subtle Enchantment", { { pPower, 20 }, { pDeep, 20 }, { pHigh, 10 }, { pGhost, 20 }, { pResonance, 10 }, { pShimmer, 20 }, { pTail, 3.0f },
                                     { pDry, 100 }, { pWet, 50 } } },
            { "Necromancer", { { pPower, 65 }, { pAbyss, 40 }, { pDeep, 50 }, { pHigh, 0 }, { pGhost, 60 }, { pGhostOffset, 40 }, { pResonance, 30 }, { pShimmer, 15 }, { pInterval, 3 }, { pCharacter, -80 }, { pDry, 65 }, { pSync, 60 }, { pClose, 60 } } },
            { "Elven Oracle", { { pPower, 35 }, { pDeep, 10 }, { pFifth, 40 }, { pHigh, 45 }, { pGhost, 35 }, { pResonance, 20 }, { pShimmer, 70 }, { pInterval, 1 }, { pTail, 8 }, { pCharacter, 70 }, { pWidth, 95 }, { pSync, 75 }, { pClose, 20 } } },
            { "Shadow Whisper", { { pPower, 20 }, { pDeep, 15 }, { pHigh, 0 }, { pGhost, 100 }, { pGhostOffset, 25 }, { pResonance, 0 }, { pShimmer, 20 }, { pTail, 4 }, { pCharacter, -20 }, { pDry, 70 }, { pWet, 90 }, { pSync, 40 }, { pClose, 100 } } },
            { "Golem Voice", { { pPower, 70 }, { pAbyss, 55 }, { pDeep, 70 }, { pHigh, 0 }, { pGhost, 10 }, { pResonance, 60 }, { pResRing, 80 }, { pShimmer, 5 }, { pInterval, 3 }, { pCharacter, -60 }, { pDry, 40 }, { pSync, 95 }, { pClose, 10 } } },
            { "Fallen Angel", { { pPower, 55 }, { pAbyss, 25 }, { pDeep, 35 }, { pFifth, 20 }, { pHigh, 45 }, { pGhost, 45 }, { pResonance, 25 }, { pShimmer, 60 }, { pInterval, 3 }, { pTail, 9 }, { pCharacter, 0 }, { pWidth, 100 }, { pSync, 55 }, { pClose, 40 } } },
            { "Witch Coven", { { pPower, 45 }, { pDeep, 30 }, { pFifth, 35 }, { pHigh, 50 }, { pGhost, 75 }, { pGhostOffset, 35 }, { pResonance, 20 }, { pShimmer, 30 }, { pCharacter, -30 }, { pWidth, 100 }, { pSync, 20 }, { pClose, 70 } } },
            { "Dragon Speech", { { pPower, 90 }, { pChargeTime, 1.5f }, { pAbyss, 70 }, { pDeep, 60 }, { pHigh, 0 }, { pGhost, 15 }, { pResonance, 45 }, { pResRing, 70 }, { pShimmer, 10 }, { pInterval, 3 }, { pCharacter, -100 }, { pDry, 55 }, { pSync, 85 }, { pClose, 15 } } },
            { "Temple Monks", { { pPower, 40 }, { pAbyss, 20 }, { pDeep, 65 }, { pFifth, 45 }, { pHigh, 0 }, { pGhost, 30 }, { pResonance, 70 }, { pResRing, 90 }, { pShimmer, 35 }, { pInterval, 1 }, { pTail, 7 }, { pCharacter, -15 }, { pSync, 70 }, { pClose, 10 } } },
            { "Inner Voices", { { pPower, 25 }, { pDeep, 20 }, { pFifth, 10 }, { pHigh, 20 }, { pGhost, 100 }, { pGhostOffset, 55 }, { pResonance, 0 }, { pShimmer, 15 }, { pTail, 3 }, { pCharacter, 10 }, { pDry, 80 }, { pWet, 100 }, { pSync, 25 }, { pClose, 100 } } },
            { "Thunder God", { { pPower, 100 }, { pChargeTime, 3 }, { pRelease, 4 }, { pAbyss, 50 }, { pDeep, 60 }, { pFifth, 25 }, { pHigh, 30 }, { pGhost, 25 }, { pResonance, 35 }, { pShimmer, 55 }, { pInterval, 2 }, { pTail, 10 }, { pCharacter, 20 }, { pWidth, 100 }, { pSync, 80 } } },
        };
        return p;
    }

    // One line of help per parameter (hover tooltips).
    inline const char* help (int p)
    {
        switch (p)
        {
            case pPower: return "How much the charge pushes everything: layers, drive, brightness, width and shimmer.";
            case pChargeTime: return "How long you must keep speaking for the power to build up fully.";
            case pRelease: return "How long the power takes to drain in silence.";
            case pAbyss: return "A layer two octaves below your voice.";
            case pDeep: return "A layer one octave below your voice.";
            case pFifth: return "A layer a fifth above your voice.";
            case pHigh: return "A layer one octave above your voice.";
            case pGhost: return "Two detuned, half-whispered doubles around your head.";
            case pGhostOffset: return "How far behind you the ghosts speak, in milliseconds.";
            case pResonance: return "Resonators tuned to the pitch you sing or speak, ringing along with you.";
            case pResRing: return "How long the resonance rings.";
            case pShimmer: return "A reverb tail that climbs (or falls) in pitch as it rings.";
            case pInterval: return "The pitch step of the shimmer.";
            case pTail: return "Length of the shimmer tail.";
            case pCharacter: return "Dark and demonic to the left, bright and angelic to the right.";
            case pWidth: return "How wide the layers spread.";
            case pDry: return "Your original voice.";
            case pWet: return "The sorcery: layers, ghosts, resonance and shimmer.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            case pSync: return "How tightly the layers follow your voice. Lower: each lags, drifts and breathes on its own.";
            case pClose: return "How close the ghosts are to your head; very close on headphones in binaural.";
            default: return "";
        }
    }
}
