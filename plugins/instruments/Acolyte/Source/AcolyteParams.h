#pragma once

// Acolyte's parameters and presets: one style for each of Cabal's preset types.

#include "SkParams.h"
#include <vector>

namespace aco
{
    enum Style { sImpacts, sWhooshes, sCreatures, sMachines, sWeapons, sMagic, sAmbiences, sInterface, sRisers, sTextures, sDrones, sPads, sBasses, sKeys, kNumStyles };
    inline const char* const kStyleNames[kNumStyles] = { "Impacts", "Whooshes", "Creatures", "Machines", "Weapons", "Magic", "Ambiences", "Interface",
                                                         "Risers and Falls", "Textures", "Drones", "Pads", "Basses", "Keys and Plucks" };
    // what each style plays (the line under the window's picture)
    inline const char* const kStyleAbout[kNumStyles] = {
        "single hits, soft and hard, now and then a double", "quick passes, sometimes two or three in a row", "a long call, a lower answer, short barks",
        "long runs that start and stop, and two clunks", "swing, swing, heavy; a single shot; a burst", "a quick rising figure and a held top note",
        "long held keys, some with a second voice", "menu steps, confirm, a tick, back", "one key held four seconds, sometimes an octave on top",
        "a low key and a near one above, the wheel swelling", "very long low keys with a fifth, the wheel swelling", "a slow chord progression, two bars each",
        "a one-bar riff in eighths, moving every bar", "broken chords in eighths, a struck chord to close" };

    inline constexpr int kNumScales = 6;
    inline const char* const kScaleNames[kNumScales] = { "Minor", "Major", "Dorian", "Phrygian", "Harmonic Minor", "Chromatic" };
    inline constexpr int kScaleLen[kNumScales] = { 7, 7, 7, 7, 7, 12 };
    inline constexpr int kScales[kNumScales][12] = { { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 9, 10 },
                                                    { 0, 1, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 8, 11 }, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } };
    inline const char* const kKeyNames[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };

    enum ParamIndex { pPlay, pFollow, pKey, pScale, pOctave,      // presets leave these five alone
                      pStyle, pTempo, pSpace, pLength, pStrength, pVary, pWheel, pMelody, kNumParams };

    inline const char* const kMelodyChoices[5] = { "1", "2", "3", "4", "Cycle" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::toggle ("play",     "Play",        false),
        sk::toggle ("follow",   "Follow Host", false),
        sk::choice ("key",      "Key",         kKeyNames, 0),
        sk::choice ("scale",    "Scale",       kScaleNames, 0),
        sk::cont   ("octave",   "Octave",      -2.0f, 2.0f, 1.0f, 0.0f, 0, ""),
        sk::choice ("style",    "Style",       kStyleNames, 0),
        sk::cont   ("tempo",    "Tempo",       50.0f, 180.0f, 1.0f, 100.0f, 0, "bpm"),
        sk::cont   ("space",    "Space",       40.0f, 300.0f, 1.0f, 100.0f, 0, "%", 100.0f),
        sk::cont   ("length",   "Length",      25.0f, 200.0f, 1.0f, 100.0f, 0, "%", 100.0f),
        sk::cont   ("strength", "Strength",    1.0f, 127.0f, 1.0f, 100.0f, 0, ""),
        sk::cont   ("vary",     "Variation",   0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("wheel",    "Wheel",       0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::choice ("melody",   "Melody",      kMelodyChoices, 0),
    };

    inline const char* help (int i)
    {
        static const char* const h[kNumParams] = {
            "Play phrases into the instrument after Acolyte on this track.",
            "On: the host's tempo, and phrases only while the host plays; Pads, Basses and Keys also start on its bar lines (four beats to a bar) and start over after a loop or a jump. Off: Acolyte's own tempo, also with the transport stopped.",
            "The key the phrases are written in. C3 is Cabal's middle key.",
            "The scale the notes come from.",
            "Moves everything up or down by octaves.",
            "What kind of playing: one style for each of Cabal's preset types.",
            "The tempo of Pads, Basses and Keys (when Follow Host is off).",
            "Time between phrases for the sound-effect styles. Higher leaves longer tails.",
            "How long each key is held.",
            "How hard the keys are struck (velocity).",
            "How much pitch, velocity, timing and rhythm wander.",
            "How far the mod wheel swells in the long styles and Pads.",
            "Which of the style's four melodies plays. Cycle goes through all four in turn." };
        return i >= 0 && i < kNumParams ? h[i] : "";
    }

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p = []
        {
            std::vector<sk::Preset> list;
            for (int i = 0; i < kNumStyles; ++i)
                list.push_back ({ kStyleNames[i], { { pStyle, (float) i }, { pTempo, i == sBasses ? 110.0f : i == sPads ? 80.0f : 100.0f } } });
            return list;
        }();
        return p;
    }
}
