#pragma once

// Conflagration host parameters: sixteen Slots (each can move one dial of any module in the patch) and the output level.
// The patch itself (modules, dials, fuses, Slot assignments) is saved as extra state, not as host parameters.

#include "SkParams.h"
#include "ConflagrationStarters.h"
#include <vector>

namespace cfl
{
    enum ParamIndex { pSlot1 = 0, pLevel = 16, pFire = 17, pMix = 18, pStrike = 19, pLength = 20, pThen = 21, pMode = 22, pBack = 23, pRepeat = 24, pTails = 25, pRate = 26, pShape = 27, pReach = 28, pSens = 29, pAttack = 30, pRelease = 31, kNumParams = 32 };

    inline const char* const kLengthNames[] = { "1 bar", "2 bars", "4 bars", "8 bars", "16 bars", "2 seconds", "5 seconds", "10 seconds" };   // as Match reads them
    inline const char* const kThenNames[] = { "Drop back", "Burn out", "Stay lit" };

    inline const char* const kDriveNames[] = { "Sequencer", "Gate", "LFO", "Follower", "Macro" };          // as Motion reads them
    inline const char* const kCycleNames[] = { "8 bars", "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/16" };
    inline const char* const kSwingNames[] = { "Sine", "Triangle", "Rise", "Fall", "Square" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("slot1",  "Slot 1",  0.0f, 1.0f, 0.001f, 0.5f, 3, ""), sk::cont ("slot2",  "Slot 2",  0.0f, 1.0f, 0.001f, 0.5f, 3, ""),
        sk::cont ("slot3",  "Slot 3",  0.0f, 1.0f, 0.001f, 0.5f, 3, ""), sk::cont ("slot4",  "Slot 4",  0.0f, 1.0f, 0.001f, 0.5f, 3, ""),
        sk::cont ("slot5",  "Slot 5",  0.0f, 1.0f, 0.001f, 0.5f, 3, ""), sk::cont ("slot6",  "Slot 6",  0.0f, 1.0f, 0.001f, 0.5f, 3, ""),
        sk::cont ("slot7",  "Slot 7",  0.0f, 1.0f, 0.001f, 0.5f, 3, ""), sk::cont ("slot8",  "Slot 8",  0.0f, 1.0f, 0.001f, 0.5f, 3, ""),
        sk::cont ("slot9",  "Slot 9",  0.0f, 1.0f, 0.001f, 0.5f, 3, ""), sk::cont ("slot10", "Slot 10", 0.0f, 1.0f, 0.001f, 0.5f, 3, ""),
        sk::cont ("slot11", "Slot 11", 0.0f, 1.0f, 0.001f, 0.5f, 3, ""), sk::cont ("slot12", "Slot 12", 0.0f, 1.0f, 0.001f, 0.5f, 3, ""),
        sk::cont ("slot13", "Slot 13", 0.0f, 1.0f, 0.001f, 0.5f, 3, ""), sk::cont ("slot14", "Slot 14", 0.0f, 1.0f, 0.001f, 0.5f, 3, ""),
        sk::cont ("slot15", "Slot 15", 0.0f, 1.0f, 0.001f, 0.5f, 3, ""), sk::cont ("slot16", "Slot 16", 0.0f, 1.0f, 0.001f, 0.5f, 3, ""),
        sk::cont ("level",  "Output",  -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("fire",   "Fire",     0.0f, 100.0f, 0.1f,   0.0f, 1, "%"),
        sk::cont ("mix",    "Mix",      0.0f, 100.0f, 0.1f, 100.0f, 1, "%"),
        sk::toggle ("strike", "Strike", false),
        sk::choice ("burnlen", "Burn length", kLengthNames, 2),
        sk::choice ("burnend", "Then", kThenNames, 0),
        sk::choice ("motion", "Motion", kDriveNames, 0),
        sk::toggle ("burnback", "There and back", false),
        sk::toggle ("burnrepeat", "Repeat", false),
        sk::toggle ("tails", "Tails ring out", false),
        sk::choice ("lforate", "LFO cycle", kCycleNames, 3),
        sk::choice ("lfoshape", "LFO shape", kSwingNames, 0),
        sk::cont ("reach", "Reach",       0.0f,  100.0f, 0.1f, 100.0f, 1, "%"),
        sk::cont ("sens",  "Sensitivity", 0.0f,  100.0f, 0.1f,  50.0f, 1, "%"),
        sk::cont ("folatk", "Attack",     1.0f,  500.0f, 0.1f,  10.0f, 1, "ms"),
        sk::cont ("folrel", "Release",   10.0f, 2000.0f, 1.0f, 200.0f, 0, "ms"),
    };

    // the presets are the starter patches (the patch is loaded by Dsp::presetApplied); they leave the Slots, the output, the mix and the match's settings where they are, and put the fire out: ConflagrationProcessor.h
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p = []
        {
            std::vector<sk::Preset> v;
            for (const auto& st : starters()) v.push_back ({ st.name, {} });
            return v;
        }();
        return p;
    }

    inline const char* help (int i)
    {
        if (i >= 0 && i < 16) return "A Slot moves one dial in the patch. In the window, turn a dial, then choose More, Slots and a Slot number to give that dial to the Slot; then automate the Slot in your host. A Slot does nothing until it is assigned, and it moves the dial only when its own value changes.";
        if (i == pLevel) return "Output level.";
        if (i == pFire) return "How far the fire has come. At 0 your patch plays as you set it. As you turn it up, the flame runs along the fuses toward the Out, and every card it reaches goes wild. Your dials are never changed: turn it back to 0 and the patch is as it was. Drop it to 0 at once and the hot echoes stop too, so the next beat is clean. Automate it in your host to build up to a drop.";
        if (i == pMix) return "How much of the patch you hear against the sound that came in. At 0 % the track passes untouched.";
        if (i == pStrike) return "Strikes the match: from the next bar line the fire climbs by itself, and it reaches the Out exactly on a bar line. In your host, automate Strike on where the burn should start. It can go off again at any time: a burn that has started runs on, and a fire that stays lit goes out.";
        if (i == pLength) return "How long a struck fire takes to reach the Out. In bars it starts and lands on bar lines; in seconds it starts at once.";
        if (i == pThen) return "What happens when a struck fire has reached the Out. Drop back: your patch is as you set it, on the bar line. Burn out: everything fades to silence over one bar, until you put it out, strike again or stop the host. Stay lit: it burns until you put it out.";
        if (i == pMode) return "What drives the fire besides the Fire dial. Sequencer: Strike it and it burns from the next bar line. Gate: hold a length and it burns at once, for as long as you hold. LFO: it swings in time with the song. Follower: it moves with how loud the track is. Macro: the dial alone.";
        if (i == pRate) return "How long one swing of the LFO takes.";
        if (i == pShape) return "The shape of the LFO's swing.";
        if (i == pReach) return "Where the LFO or the Follower takes the fire. It rests at the Fire dial; Reach below the dial turns the motion round.";
        if (i == pSens) return "How quiet a sound already moves the fire.";
        if (i == pAttack) return "How fast the fire follows a sound getting louder.";
        if (i == pRelease) return "How fast the fire falls back when the sound gets quieter.";
        if (i == pBack) return "The fire climbs over the burn length, then falls again over the same length.";
        if (i == pRepeat) return "The burn starts over until you put it out. Switch Repeat off and the burn that is running is the last.";
        if (i == pTails) return "When the fire drops, echoes and reverbs ring out. Off, they are cut so the next beat is clean.";
        return "";
    }
}
