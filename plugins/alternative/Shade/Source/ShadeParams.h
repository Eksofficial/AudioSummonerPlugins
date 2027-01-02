#pragma once

#include "SkParams.h"
#include <vector>

namespace shd
{
    enum Param { pRead = 0, pLast, pKeys, pQuant, pSense, pBend, pVol, pTune, pTone, pAttack, pRelease, pThru, pMidiOut, pLevel, kNumParams };
    enum Keys { kSlices = 0, kPitched, kGhost };
    constexpr float kLastSeconds[5] = { 2.0f, 4.0f, 8.0f, 16.0f, 30.0f };

    static const char* const kReadNames[] = { "Notes", "Chords", "Drums", "Effect", "MIDI in" };
    static const char* const kLastNames[] = { "2 s", "4 s", "8 s", "16 s", "30 s" };
    static const char* const kKeyNames[] = { "Slices", "Pitched", "Ghost" };
    static const char* const kQuantNames[] = { "Off", "1/4", "1/8", "1/16", "1/32" };

    static const sk::ParamInfo kParams[kNumParams] = {
        sk::choice ("read", "Read as", kReadNames, 0),
        sk::choice ("last", "Grab the last", kLastNames, 2),
        sk::choice ("keys", "Keys play", kKeyNames, 0),
        sk::choice ("quant", "Quantize", kQuantNames, 0),
        sk::cont ("sense", "Sensitivity", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("bendlane", "Bend lane", true),
        sk::toggle ("vollane", "Volume lane", true),
        sk::cont ("tune", "Tune", -24.0f, 24.0f, 1.0f, 0.0f, 0, "st"),
        sk::cont ("tone", "Ghost tone", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("attack", "Attack", 0.0f, 500.0f, 1.0f, 2.0f, 0, "ms", 0.4f),
        sk::cont ("release", "Release", 5.0f, 3000.0f, 1.0f, 60.0f, 0, "ms", 0.35f),
        sk::toggle ("thru", "Let input through", true),
        sk::toggle ("midiout", "MIDI out", true),
        sk::cont ("level", "Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
    };

    inline const char* help (int i)
    {
        static const char* const text[kNumParams] = {
            "How Shade listens to what it grabs: one line of notes, chords, drum hits, a sound effect's movement, or the MIDI keys you played into it.",
            "How far back GRAB reaches. Silence at both ends is cut off.",
            "What MIDI keys play: the grab cut into pieces from note 36 up, the whole grab repitched (middle C = as it was), or Shade's own replay of what it heard.",
            "Puts note starts on a grid at the project's tempo, counted from the first note. Applies to the ghost and the MIDI you drag out.",
            "Higher finds more notes, hits and slices; lower only the clear ones.",
            "Keeps the pitch bends Shade heard, in the ghost and the MIDI.",
            "Keeps the volume shape Shade heard, in the ghost and the MIDI.",
            "Moves the keys, the ghost and the MIDI up or down.",
            "The ghost's tone, from a pure sine to a saw.",
            "How fast a key's sound comes in.",
            "How long a key's sound rings after you let go.",
            "Lets what comes in pass through to the output.",
            "Sends the ghost's notes out as MIDI while it plays, with pitch bends (range 12).",
            "The level of everything Shade plays.",
        };
        return i >= 0 && i < kNumParams ? text[i] : "";
    }

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p = {
            { "Catch a line", {} },
            { "Chop the last bars", { { pLast, 2 }, { pKeys, kSlices }, { pRelease, 20 } } },
            { "Pitched ghost", { { pKeys, kPitched }, { pAttack, 20 }, { pRelease, 400 } } },
            { "Riff to MIDI", { { pKeys, kGhost }, { pQuant, 3 }, { pBend, 0 }, { pVol, 0 } } },
            { "Catch the chords", { { pRead, 1 }, { pLast, 3 }, { pKeys, kGhost }, { pTone, 25 } } },
            { "Beat to MIDI", { { pRead, 2 }, { pKeys, kGhost }, { pQuant, 3 } } },
            { "Borrow the movement", { { pRead, 3 }, { pLast, 1 }, { pKeys, kGhost } } },
            { "Keys I played", { { pRead, 4 }, { pLast, 3 }, { pKeys, kGhost } } },
        };
        return p;
    }
}
