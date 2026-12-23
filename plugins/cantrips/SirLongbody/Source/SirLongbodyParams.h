#pragma once

// Sir Longbody parameter table and presets.

#include "SkParams.h"

namespace slb
{
    enum ParamIndex
    {
        pStretch, pSmear, pWag,
        pAttacks, pVoice, pSilence, pLevel, pDry, pCeiling,
        kNumParams
    };

    enum Command { cmdArm = 0, cmdPlay, cmdStop };

    inline const char* const kVoice[] = { "Auto", "Off", "Always" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("stretch", "Stretch",           0.25f, 8.0f, 0.01f, 2.0f, 2, "x", 1.0f),
        sk::cont   ("smear",   "Smear",             0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("wag",     "Wag",               0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("attacks", "Keep Attacks",      0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::choice ("voice",   "Single Voice",      kVoice, 0),
        sk::cont   ("silence", "Stop After Silence", 0.3f, 5.0f, 0.01f, 1.5f, 2, "s", 1.5f),
        sk::cont   ("level",   "Level",             -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("dry",     "Track",             0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("ceiling", "Ceiling",           -12.0f, 0.0f, 0.1f, -0.3f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init",                  {} },
            { "Squeeze (0.5x)",        { { pStretch, 0.5f }, { pAttacks, 80 } } },
            { "Tight Squeeze (0.25x)", { { pStretch, 0.25f }, { pAttacks, 70 }, { pLevel, 1 } } },
            { "Double Length (2x)",    { { pStretch, 2.0f }, { pSmear, 20 }, { pAttacks, 85 } } },
            { "Triple Length (3x)",    { { pStretch, 3.0f }, { pSmear, 30 }, { pWag, 10 } } },
            { "Four Dachshunds (4x)",  { { pStretch, 4.0f }, { pWag, 20 }, { pSmear, 40 }, { pSilence, 2.5f } } },
            { "Longest Boy (8x)",      { { pStretch, 8.0f }, { pSmear, 60 }, { pAttacks, 70 }, { pSilence, 3.5f } } },
            { "Slow Voice (3x)",       { { pStretch, 3.0f }, { pVoice, 2 }, { pSmear, 15 }, { pAttacks, 90 } } },
            { "Held Note (6x)",        { { pStretch, 6.0f }, { pAttacks, 100 }, { pSmear, 35 }, { pSilence, 3 } } },
            { "Drum Stretch (2x)",     { { pStretch, 2.0f }, { pAttacks, 100 }, { pSmear, 8 }, { pVoice, 1 } } },
            { "Ghost Hound (4x)",      { { pStretch, 4.0f }, { pSmear, 55 }, { pWag, 15 }, { pAttacks, 70 }, { pSilence, 2.5f } } },
            { "Washed Out (8x)",       { { pStretch, 8.0f }, { pSmear, 85 }, { pAttacks, 60 }, { pWag, 20 }, { pSilence, 3.5f }, { pCeiling, -1 } } },
            { "Frozen Cathedral",      { { pStretch, 8.0f }, { pSmear, 100 }, { pAttacks, 0 }, { pWag, 12 }, { pVoice, 1 }, { pSilence, 4 }, { pCeiling, -1 } } },
            { "Tail Wag (2x)",         { { pStretch, 2.0f }, { pWag, 35 }, { pSmear, 15 }, { pAttacks, 90 } } },
            { "Excited Hound (3x)",    { { pStretch, 3.0f }, { pWag, 80 }, { pSmear, 12 }, { pAttacks, 80 } } },
            { "Sleepy Hound (5x)",     { { pStretch, 5.0f }, { pWag, 25 }, { pSmear, 25 }, { pAttacks, 50 }, { pVoice, 0 }, { pSilence, 3 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pStretch: return "How long he is: 0.25x (a quarter of the length) to 8x. The pitch never changes. Drag his back end, or scroll over the scene (Shift: fine).";
            case pSmear: return "From clean to ghostly. As you turn it up the phases are scattered more and more, which at long stretches gives a washed-out, floating sound. 0 = clean.";
            case pWag: return "The tail wag: the speed wobbles (no change of pitch) and the sound sways left and right and swells a little with it, so you hear it even on a held note. 0 = steady, 100 = a happy hound.";
            case pAttacks: return "Drum hits, plucks and consonants are copied in at their own speed, so only what is held between them is stretched. 0 = stretch everything, 100 = full protection.";
            case pVoice: return "Auto: when the sound is a single clear voice or instrument, the stretch switches to pitch-synchronous grains, which are cleanest for it. Off: never. Always: use them on any sound.";
            case pSilence: return "When recording from the track (ARM INPUT), it stops after this much silence (or at 30 seconds, or when you press it again). The silence before and after the sound is cut off by itself.";
            case pLevel: return "Level of the sound (also in the dragged file).";
            case pDry: return "Your track passing through, under the sound when you listen.";
            case pCeiling: return "Maximum output level (look-ahead limiter, also in the dragged file).";
            default: return "";
        }
    }
}
