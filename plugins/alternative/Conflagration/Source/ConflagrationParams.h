#pragma once

// Conflagration host parameters: sixteen Slots (each can move one dial of any module in the patch) and the output level.
// The patch itself (modules, dials, fuses, Slot assignments) is saved as extra state, not as host parameters.

#include "SkParams.h"
#include <vector>

namespace cfl
{
    enum ParamIndex { pSlot1 = 0, pLevel = 16, kNumParams = 17 };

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
    };

    // the presets are the starter patches (the patch is loaded by Dsp::presetApplied); they leave the Slots and the output where they are
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "First Light", {} }, { "Morse Code", {} }, { "Breathing Bed", {} }, { "Hound and Bones", {} }, { "Endless Stair", {} }, { "Rosary", {} },
            { "Siren Lab", {} }, { "Meridian Sweep", {} },
            { "Dub Tape", {} }, { "Gated Pad", {} }, { "Stutter Gun", {} }, { "Choir of One", {} }, { "Telegraph", {} }, { "Rot", {} }, { "Auto-Wah", {} },
            { "Cathedral Swell", {} }, { "Instrument", {} },
            { "Played by Runes", {} }, { "Tone Shop", {} }, { "Space Lab", {} }, { "Sigil Wah", {} },
        };
        return p;
    }

    inline const char* help (int i)
    {
        if (i >= 0 && i < 16) return "A Slot moves one dial in the patch. In the window, turn a dial, then choose SLOTS and a Slot number to give that dial to the Slot; then automate the Slot in your host. A Slot does nothing until it is assigned, and it moves the dial only when its own value changes.";
        if (i == pLevel) return "Output level.";
        return "";
    }
}
