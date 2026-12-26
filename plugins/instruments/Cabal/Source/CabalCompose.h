#pragma once
// Cabal: the composer. A sound asked for by what it is (action, material, size) is written as a preset in the factory's own
// language (CabalPresets.h) and read by the same reader, so what it makes is an ordinary preset: every layer can be edited.
// Plain C++, no JUCE, message thread. The same Spec gives the same text every time.
//
// How a sound is put together:
//   blocks   hand-set sources, twelve for every material (two each of crack, punch, body, ring, debris, moving texture) and some that
//            belong to no material (sub, lead-in, air, wind, voices, brass, sparkle, chord, tone).
//   action   picks the roles, when they start, how long they ring, the gesture, the filters and effects, and the eight macros.
//   size     moves the register of every role, stretches every time, and sets the big stage (Sub, Punch, Tail, Clip).
//   seed     picks the variant of every role (the next seed takes the other one), the tunings, the times and the optional layers.
// Loudness: a sound cannot be rendered here, so two tables measured offline do it. kHeard is each block alone (loudest 0.1 s with its
// level at 0), which sets the layer levels; kMain is what Main has to be for each action, material and size to land near -18 LUFS.
// Both must be measured again when a block or a recipe changes. tests/compose_test.cpp says when they are off.
#include "CabalPresets.h"

namespace cnc::compose
{
    inline const char* const kAction[]   = { "Slam", "Break", "Whoosh", "Rise", "Drop", "Magic", "Creature", "Braam" };
    inline const char* const kMaterial[] = { "Stone", "Metal", "Wood", "Bone", "Earth", "Glass", "Energy" };
    inline const char* const kSize[]     = { "Small", "Medium", "Large", "Colossal" };
    constexpr int kActions = 8, kMaterials = 7, kSizes = 4;

    struct Spec { int action = 0, material = 0, size = 2; std::uint32_t seed = 1; };

    std::string text (const Spec&);                              // the whole preset: name, about, tags, main, layers, ...
    std::unique_ptr<factory::Preset> make (const Spec&);         // read; errors is empty when the text is sound

    namespace detail
    {
        enum { aSlam, aBreak, aWhoosh, aRise, aDrop, aMagic, aCreature, aBraam };
        enum { mStone, mMetal, mWood, mBone, mEarth, mGlass, mEnergy };

        // ---- blocks
        enum Role { rCrack, rPunch, rBody, rRing, rDebris, rMove, rGeneric };
        // engine: what stands after "layer X:". dials: items. semis: its register at Medium. size: Iron's Size at Medium (99: not Iron).
        // mouth: the dial a creature's voice moves.
        struct Block { const char* engine; const char* dials; int semis; int size; Role role; const char* mouth; };
        constexpr int kPerMaterial = 12;                          // crack 0 1, punch 2 3, body 4 5, ring 6 7, debris 8 9, move 10 11
        enum Generic { gSubDrum = kMaterials * kPerMaterial, gSubSine, gLeadNoise, gLeadTuned, gAirNoise, gAirTuned, gWindWander, gWindFlute,
                       gVoiceChoir, gVoiceLips, gVoiceTalker, gVoicePulse, gVoiceBuzz, gVoiceLoop,
                       gBrassLips, gBrassLegion, gBrassSaw, gBrassCodex, gBrassChoir,
                       gSparkDrops, gSparkHarm, gChordBell, gChordLegion, gChordChoir, gToneSaw, gToneCodex, gToneChoir, kBlocks };

        inline const Block kBlock[kBlocks] = {
            // Stone: dead, gritty, heavy; gravel
            { "Iron / Plate / Stone / Stick",  "Hardness 92, Contact 0.35, Noise 55, Decay 0.22, Damping 58, voices 3, detune 25, drive 12", 7, -2, rCrack, "" },
            { "Iron / Bar / Stone / Hammer",   "Hardness 100, Contact 0.2, Noise 75, Decay 0.16, Damping 66, voices 3, detune 25, drive 12", 12, 2, rCrack, "" },
            { "Iron / Drum / Stone / Hammer",  "Hardness 48, Contact 4, Noise 35, Decay 0.6, Damping 58", -12, -5, rPunch, "" },
            { "Legion / Bass drum",            "Attack 68, Brightness 48, Decay 38, Grit 25", -24, 99, rPunch, "" },
            { "Iron / Plate / Stone / Hammer", "Hardness 66, Contact 1.4, Noise 48, Decay 0.9, Damping 50, Couple 35, drive 6", 0, -12, rBody, "" },
            { "Legion / Hand drum",            "Skin 8, Hit 72, Damping 62, Grit 30", -24, 99, rBody, "" },
            { "Iron / Bell / Stone / Hammer",  "Hardness 70, Noise 30, Decay 2.2, Damping 32, Stretch 8", 0, -9, rRing, "" },
            { "Legion / Struck body",          "Material 22, Brightness 42, Damping 48", -12, 99, rRing, "" },
            { "Legion / Shakers",              "Object 56, Shake 82, Decay 86, High cut 9000", 0, 99, rDebris, "" },
            { "Legion / Sparks",                 "Scatter 58, Density 60, Filter 34, Grit 55, High cut 6500, drive 10", 0, 99, rDebris, "" },
            { "Legion / Tuned noise",          "Filter 24, Clock 38, Resonance 30", -12, 99, rMove, "" },
            { "Legion / Falling grains",       "Scatter 65, Grains 82, Direction 45", -24, 99, rMove, "" },
            // Metal: bright strike, long inharmonic ring
            { "Legion / Scrap metal",          "Object 32, Hardness 96, Damping 68", 12, 99, rCrack, "" },
            { "Iron / Plate / Steel / Stick",  "Hardness 100, Contact 0.15, Noise 40, Decay 0.45, Damping 30", 12, 3, rCrack, "" },
            { "Legion / Bass drum",            "Attack 55, Brightness 52, Decay 36", -24, 99, rPunch, "" },
            { "Iron / Drum / Steel / Hammer",  "Hardness 58, Contact 2, Decay 0.7, Damping 45, Noise 15", -12, -8, rPunch, "" },
            { "Iron / Plate / Armour / Hammer", "Hardness 66, Noise 25, Decay 1.8, Damping 32, Couple 50", 0, -9, rBody, "" },
            { "Legion / Scrap metal",          "Object 64, Hardness 78, Damping 48", -19, 99, rBody, "" },
            { "Iron / Bell / Bronze / Hammer / Rings on", "Hardness 72, Decay 5, Damping 16, Modes 40", 0, -5, rRing, "" },
            { "Legion / Tower bell",           "Detune 55, Ring 72, Brightness 55", 0, 99, rRing, "" },
            { "Legion / Shakers",              "Object 92, Shake 72, Decay 82", 7, 99, rDebris, "" },
            { "Iron / Bar / Steel / Stick / Rings on", "Hardness 88, Decay 0.7, Damping 18, Noise 10", 0, 10, rDebris, "" },
            { "Strings / Bowed / Steel",       "Force 82, Speed 28, Rosin 85, Stiffness 45, Decay 5", -12, 99, rMove, "" },
            { "Legion / Tuned noise",          "Filter 62, Clock 72, Resonance 86", 0, 99, rMove, "" },
            // Wood: hollow knock, creak, splinters
            { "Iron / Bar / Wood / Stick",     "Hardness 96, Contact 0.3, Noise 45, Decay 0.16, Damping 68, voices 3, detune 25, drive 12", 12, 7, rCrack, "" },
            { "Iron / Plate / Wood / Stick",   "Hardness 92, Contact 0.5, Noise 62, Decay 0.18, Damping 72, voices 3, detune 25, drive 12", 7, 3, rCrack, "" },
            { "Iron / Drum / Wood / Mallet",   "Hardness 55, Contact 3, Decay 0.55, Damping 52, Noise 15, drive 8", -12, -8, rPunch, "" },
            { "Legion / Hand drum",            "Skin 42, Hit 40, Damping 58", -24, 99, rPunch, "" },
            { "Iron / Bar / Wood / Mallet",    "Hardness 72, Noise 20, Decay 0.8, Damping 40, Couple 30", 0, -7, rBody, "" },
            { "Legion / Struck body",          "Material 12, Brightness 48, Damping 56", -12, 99, rBody, "" },
            { "Iron / Bar / Wood / Hammer",    "Hardness 78, Decay 1.1, Damping 26, Noise 5", 0, 2, rRing, "" },
            { "Iron / Drum / Wood / Stick",    "Hardness 75, Decay 1, Damping 32", 0, -2, rRing, "" },
            { "Legion / Sparks",               "Scatter 55, Density 50, Filter 42, High cut 8000, Grit 55, drive 12", 0, 99, rDebris, "" },
            { "Legion / Droplets",             "Scatter 92, Density 80, Chord 75, Low cut 600, High cut 7000", 12, 99, rDebris, "" },
            { "Strings / Bowed / Gut",         "Force 92, Speed 4, Rosin 92, Decay 2, Damping 45", -19, 99, rMove, "" },
            { "Legion / Wandering wave",       "Points 28, Height walk 40, Time walk 62", -12, 99, rMove, "" },
            // Bone: dry, hollow clacks, rattle
            { "Iron / Bar / Bone / Stick",     "Hardness 96, Contact 0.3, Noise 55, Decay 0.13, Damping 66, voices 3, detune 25, drive 12", 12, 6, rCrack, "" },
            { "Iron / Plate / Bone / Stick",   "Hardness 100, Contact 0.2, Noise 62, Decay 0.11, Damping 62, voices 3, detune 25, drive 12", 19, 4, rCrack, "" },
            { "Legion / Hand drum",            "Skin 80, Hit 75, Damping 76", -17, 99, rPunch, "" },
            { "Iron / Drum / Bone / Hammer",   "Hardness 65, Decay 0.35, Damping 66, Noise 20, voices 3, detune 25, drive 12", -12, -6, rPunch, "" },
            { "Iron / Bar / Bone / Mallet",    "Hardness 82, Decay 0.45, Damping 40, Noise 15, voices 3, detune 25, drive 12", 0, -2, rBody, "" },
            { "Legion / Hand drum",            "Skin 92, Hit 52, Damping 60", -5, 99, rBody, "" },
            { "Iron / Bar / Bone / Stick / Rings on", "Hardness 85, Decay 0.9, Damping 26, voices 3, detune 18, drive 8", 0, 7, rRing, "" },
            { "Legion / Struck body",          "Material 56, Brightness 62, Damping 62", 7, 99, rRing, "" },
            { "Legion / Shakers",              "Object 30, Shake 58, Decay 78", 0, 99, rDebris, "" },
            { "Legion / Sparks",                 "Scatter 80, Density 52, Filter 68, Grit 45, Low cut 500, drive 10", 0, 99, rDebris, "" },
            { "Legion / Tuned noise",          "Filter 68, Clock 45, Resonance 70", -5, 99, rMove, "" },
            { "Legion / Falling grains",         "Scatter 60, Grains 30, Direction 50, Low cut 250, drive 6", 0, 99, rMove, "" },
            // Earth: soft, muffled, deep; soil and rumble
            { "Idol",                          "Level 1 0, Noise 100, Colour 0.55", 0, 99, rCrack, "" },
            { "Iron / Plate / Stone / Hand",   "Hardness 45, Contact 2, Noise 82, Decay 0.18, Damping 78, voices 3, detune 25, drive 12", -5, -6, rCrack, "" },
            { "Iron / Drum / Skin / Hammer",   "Hardness 32, Contact 6, Noise 25, Decay 0.7, Damping 52, drive 4", -12, -10, rPunch, "" },
            { "Legion / Bass drum",            "Attack 34, Brightness 20, Decay 46, Grit 35", -24, 99, rPunch, "" },
            { "Iron / Drum / Stone / Mallet",  "Hardness 28, Contact 8, Noise 72, Decay 0.8, Damping 70, drive 6", -5, -12, rBody, "" },
            { "Legion / Falling grains",       "Scatter 72, Grains 70, Direction 50, High cut 2500", -19, 99, rBody, "" },
            { "Iron / Plate / Skin / Hammer",  "Hardness 40, Contact 6, Noise 40, Decay 1.6, Damping 55, Couple 40, drive 5", -12, -19, rRing, "" },
            { "Legion / Tuned noise",          "Filter 20, Clock 24, Resonance 56, drive 9", -31, 99, rRing, "" },
            { "Legion / Shakers",              "Object 66, Shake 88, Decay 88, High cut 3200", -5, 99, rDebris, "" },
            { "Legion / Droplets",             "Scatter 92, Density 76, Chord 20, High cut 1800", -12, 99, rDebris, "" },
            { "Legion / Tuned noise",          "Filter 14, Clock 30, Resonance 40", -24, 99, rMove, "" },
            { "Legion / Falling grains",       "Scatter 85, Grains 65, Direction 55, High cut 1800", -31, 99, rMove, "" },
            // Glass: hard bright crack, high ring, glitter
            { "Iron / Plate / Glass / Stick",  "Hardness 100, Contact 0.2, Noise 60, Decay 0.4, Damping 24", 12, 4, rCrack, "" },
            { "Legion / Hi-hat",               "Noise 90, Brightness 82, Decay 42", 12, 99, rCrack, "" },
            { "Legion / Bass drum",            "Attack 62, Brightness 62, Decay 26", -22, 99, rPunch, "" },
            { "Iron / Drum / Glass / Hammer",  "Hardness 68, Decay 0.45, Damping 48, Noise 25", -12, -7, rPunch, "" },
            { "Iron / Plate / Glass / Hammer", "Hardness 78, Noise 38, Decay 1.1, Damping 26", 0, -4, rBody, "" },
            { "Legion / Cymbal",               "Colour 62, Tone 60, Spread 72", 0, 99, rBody, "" },
            { "Iron / Bell / Glass / Stick / Rings on", "Hardness 82, Decay 3.5, Damping 9", 12, 3, rRing, "" },
            { "Iron / Bar / Glass / Mallet / Rings on", "Hardness 75, Decay 3, Damping 7", 12, 9, rRing, "" },
            { "Legion / Droplets",             "Scatter 96, Density 74, Chord 82, Blend 100", 19, 99, rDebris, "" },
            { "Iron / Bar / Glass / Stick / Rings on", "Hardness 92, Decay 0.35, Damping 14, Noise 15", 12, 14, rDebris, "" },
            { "Legion / Harmonics",            "Bumps 72, Harmonic 88, Width 24", 12, 99, rMove, "" },
            { "Legion / Droplets",             "Scatter 88, Density 68, Chord 88, Blend 70", 12, 99, rMove, "" },
            // Energy: zaps, FM growl, sparks
            { "Legion / Zaps",                 "Circuit 28, Dive 74, Tail 22", 7, 99, rCrack, "" },
            { "Legion / Sparks",               "Scatter 82, Density 84, Filter 82, Grit 50, drive 12", 12, 99, rCrack, "" },
            { "Legion / Zaps",                 "Circuit 62, Dive 92, Tail 42", -19, 99, rPunch, "" },
            { "Flame / Algorithm 5 / Waves Sine Half Sine Sine", "Level 1 100, Level 2 55, Ratio 2 1.41, Level 3 45, Level 4 40, Ratio 3 0.5, Ratio 4 2.76, Depth 62", -24, 99, rPunch, "" },
            { "Legion / Two-tone FM",          "Ratio 42, Depth 66, Feedback 62, Blend 40", -12, 99, rBody, "" },
            { "Flame / Algorithm 0 / Waves Sine Sine Sine Sine", "Level 1 100, Level 2 72, Level 3 40, Level 4 30, Ratio 2 1.5, Ratio 3 2.99, Ratio 4 7.02, Depth 70, Feedback 62", -17, 99, rBody, "" },
            { "Legion / Harmonics",            "Bumps 28, Harmonic 62, Width 42", 0, 99, rRing, "" },
            { "Flame / Algorithm 4",           "Level 1 100, Level 2 45, Level 3 80, Level 4 35, Ratio 2 3.5, Ratio 3 2.01, Ratio 4 5.19, Depth 48", 0, 99, rRing, "" },
            { "Legion / Sparks",               "Scatter 42, Density 58, Filter 62, Grit 50, drive 9", 0, 99, rDebris, "" },
            { "Legion / Zaps",                 "Circuit 80, Dive 45, Tail 50", 12, 99, rDebris, "" },
            { "Legion / Comb saw",             "Resonance 72, Comb pitch 42, Source 60", -12, 99, rMove, "" },
            { "Legion / Two-tone FM",          "Ratio 72, Depth 58, Feedback 78", -5, 99, rMove, "" },

            // ---- of no material
            { "Legion / Bass drum",            "Attack 22, Brightness 8, Decay 72", -34, 99, rGeneric, "" },
            { "Idol",                          "Shape 1 0, Level 1 100, Noise 0, Colour 0", -26, 99, rGeneric, "" },
            { "Idol",                          "Level 1 0, Noise 100, Colour 0.7", 0, 99, rGeneric, "" },
            { "Legion / Tuned noise",          "Filter 42, Clock 70, Resonance 36", 0, 99, rGeneric, "" },
            { "Idol",                          "Level 1 0, Noise 100, Colour 1.25", 0, 99, rGeneric, "" },
            { "Legion / Tuned noise",          "Filter 55, Clock 82, Resonance 44", 12, 99, rGeneric, "" },
            { "Legion / Wandering wave",       "Points 60, Height walk 45, Time walk 35, Low cut 35", -29, 99, rGeneric, "" },
            { "Breath / Flute",                "Pressure 0.7, Hiss 80, Bell 90", -19, 99, rGeneric, "" },
            { "Choir / Bass / Hard / from U / to A", "Count 3, Scatter 24, Air 34, Tension 82, Vibrato 8, Timing 18", -17, 99, rGeneric, "Vowel" },
            { "Breath / Lips / Tongued",       "Pressure 6, Tension 92, Opening 2.2, Buzz 70, Growl 76, Hiss 30", -24, 99, rGeneric, "Tension" },
            { "Legion / Talker",               "Model 42, Size 78, Sound 30", -20, 99, rGeneric, "Sound" },
            { "Legion / Pulse voice",          "Formant 28, Pulse 62, Clusters 40", -20, 99, rGeneric, "Formant" },
            { "Legion / Buzz voice",           "Formant 2 42, Formant 1 28, Window 62", -24, 99, rGeneric, "Formant 1" },
            { "Legion / Loopback",             "Ratio 26, Depth 62, Delay 38", -31, 99, rGeneric, "Depth" },
            { "Breath / Lips / Tongued",       "Pressure 7, Tension 180, Opening 1.6, Buzz 55, Growl 18, Hiss 8, Bell 160, Cone 40", -12, 99, rGeneric, "" },
            { "Legion / Brass",                "Lip 38, Breath 92, Bell 66", -12, 99, rGeneric, "" },
            { "Idol",                          "Shape 1 2, Level 1 80, Shape 2 2, Level 2 70, Tune 2 7.04, Sub 25, Drift 6", -24, 99, rGeneric, "" },
            { "Codex / Torn Saw",              "Frame 40, Spread 14, Fold 12", -12, 99, rGeneric, "" },
            { "Choir / Bass / Hard / from O / to A", "Count 6, Scatter 16, Air 14, Tension 88, Open 90, Vibrato 6, Timing 12", -12, 99, rGeneric, "" },
            { "Legion / Droplets",             "Scatter 95, Density 66, Chord 80, Blend 100", 19, 99, rGeneric, "" },
            { "Legion / Harmonics",            "Bumps 55, Harmonic 80, Width 30", 24, 99, rGeneric, "" },
            { "Flame / Algorithm 4",           "Level 1 100, Level 2 30, Level 3 80, Level 4 22, Ratio 2 3.5, Ratio 3 2.01, Ratio 4 1, Depth 36", 12, 99, rGeneric, "" },
            { "Legion / Chords",               "Chord 60, Inversion 55, Wave 34", 0, 99, rGeneric, "" },
            { "Choir / High / Soft / from U / to A", "Count 6, Scatter 18, Air 50, Vibrato 30", 7, 99, rGeneric, "" },
            { "Idol",                          "Shape 1 2, Level 1 80, Shape 2 3, Level 2 45, Tune 2 12.06, Noise 8, Drift 5", -12, 99, rGeneric, "" },
            { "Codex / Harmonic Stair",        "Frame 70, Spread 18", -12, 99, rGeneric, "" },
            { "Choir / Tenor / Breath / from U / to A", "Count 5, Scatter 20, Air 40, Glide 600", 0, 99, rGeneric, "" },
        };

        // ---- measured: every block alone, loudest 0.1 s in LUFS with its level at 0 dB (Small, Medium, Large, Colossal)
        inline const float kHeard[kBlocks][kSizes] = {
            //@HEARD
            { -33.2f, -33.6f, -34.1f, -33.9f }, { -33.3f, -32.7f, -33.3f, -33.4f }, { -37.7f, -37.2f, -37.0f, -36.8f }, { -22.7f, -21.5f, -20.6f, -20.5f },
            { -39.3f, -36.2f, -35.1f, -34.2f }, { -27.2f, -26.0f, -26.2f, -27.0f }, { -35.4f, -32.4f, -30.1f, -29.0f }, { -30.9f, -31.2f, -30.9f, -31.0f },
            { -34.0f, -30.9f, -29.6f, -28.9f }, { -31.2f, -27.5f, -25.8f, -24.5f }, { -25.9f, -28.7f, -27.2f, -24.8f }, { -20.6f, -21.1f, -22.0f, -22.8f },
            { -33.1f, -32.8f, -32.5f, -31.8f }, { -29.0f, -27.9f, -27.7f, -27.6f }, { -26.1f, -26.5f, -25.9f, -25.8f }, { -31.1f, -29.9f, -28.8f, -28.4f },
            { -31.8f, -29.1f, -26.9f, -25.9f }, { -28.5f, -26.7f, -25.5f, -25.5f }, { -24.3f, -20.9f, -19.6f, -18.8f }, { -26.6f, -25.6f, -25.2f, -24.6f },
            { -37.0f, -34.1f, -32.9f, -32.0f }, { -27.1f, -27.2f, -27.6f, -28.2f }, { -18.1f, -18.1f, -24.2f, -18.6f }, { -15.6f, -20.7f, -19.6f, -26.1f },
            { -32.8f, -33.6f, -33.9f, -34.0f }, { -33.5f, -34.2f, -34.5f, -34.5f }, { -33.9f, -33.8f, -33.7f, -33.7f }, { -31.9f, -30.4f, -29.7f, -29.3f },
            { -36.9f, -34.4f, -33.2f, -31.9f }, { -30.1f, -30.0f, -29.5f, -29.3f }, { -37.8f, -34.6f, -32.9f, -30.3f }, { -38.2f, -34.6f, -32.2f, -31.3f },
            { -33.2f, -30.3f, -29.3f, -28.5f }, { -31.0f, -29.2f, -28.6f, -27.9f }, { -22.2f, -23.2f, -22.4f, -23.2f }, { -17.3f, -16.1f, -17.1f, -17.4f },
            { -36.6f, -37.2f, -37.4f, -37.6f }, { -35.6f, -35.5f, -35.9f, -36.1f }, { -30.4f, -28.0f, -26.3f, -25.2f }, { -36.9f, -37.1f, -37.1f, -37.1f },
            { -37.8f, -35.3f, -34.0f, -32.9f }, { -28.4f, -26.6f, -25.5f, -24.7f }, { -37.6f, -34.1f, -32.5f, -31.6f }, { -29.2f, -27.5f, -27.1f, -27.4f },
            { -35.9f, -34.2f, -33.5f, -32.6f }, { -34.1f, -35.6f, -36.4f, -37.2f }, { -24.4f, -27.4f, -23.2f, -20.6f }, { -17.9f, -18.0f, -19.2f, -19.9f },
            { -24.6f, -23.3f, -22.3f, -21.4f }, { -34.4f, -34.2f, -34.2f, -34.2f }, { -35.3f, -35.1f, -35.2f, -35.4f }, { -23.3f, -21.6f, -20.7f, -20.7f },
            { -37.5f, -35.9f, -34.7f, -33.7f }, { -26.9f, -25.1f, -24.3f, -23.9f }, { -36.8f, -35.2f, -34.9f, -33.6f }, { -32.4f, -35.6f, -34.4f, -33.2f },
            { -43.1f, -34.5f, -31.8f, -30.1f }, { -30.7f, -29.8f, -29.3f, -28.3f }, { -29.2f, -31.2f, -29.3f, -29.6f }, { -20.9f, -22.0f, -21.5f, -23.2f },
            { -30.6f, -29.9f, -29.5f, -30.0f }, { -30.2f, -30.6f, -30.9f, -31.5f }, { -25.0f, -26.6f, -26.4f, -26.1f }, { -31.6f, -30.8f, -30.5f, -30.2f },
            { -32.2f, -29.4f, -27.3f, -25.3f }, { -23.1f, -21.6f, -21.0f, -21.0f }, { -23.9f, -23.5f, -19.9f, -19.9f }, { -27.3f, -24.7f, -23.6f, -22.4f },
            { -25.1f, -23.8f, -23.0f, -22.5f }, { -32.8f, -30.5f, -30.7f, -29.8f }, { -22.8f, -19.3f, -18.6f, -17.9f }, { -23.5f, -24.0f, -24.2f, -24.6f },
            { -24.4f, -24.1f, -24.2f, -24.3f }, { -28.4f, -25.2f, -24.6f, -23.0f }, { -26.1f, -24.4f, -23.1f, -22.0f }, { -26.0f, -23.1f, -21.0f, -19.6f },
            { -22.6f, -21.5f, -20.3f, -20.1f }, { -21.2f, -19.0f, -17.7f, -17.1f }, { -18.1f, -16.2f, -15.7f, -16.3f }, { -18.7f, -17.1f, -16.7f, -16.3f },
            { -32.0f, -28.0f, -25.8f, -24.2f }, { -24.2f, -23.1f, -22.4f, -22.1f }, { -19.8f, -19.0f, -19.9f, -20.1f }, { -13.2f, -14.5f, -14.6f, -15.6f },
            { -27.6f, -28.4f, -29.1f, -31.8f }, { -19.9f, -16.5f, -15.4f, -15.7f }, { -13.8f, -13.8f, -13.8f, -13.8f }, { -19.1f, -20.1f, -21.9f, -22.4f },
            { -14.4f, -14.4f, -14.4f, -14.4f }, { -16.6f, -18.4f, -19.9f, -20.5f }, { -19.0f, -20.2f, -20.8f, -21.5f }, { -14.2f, -15.8f, -15.5f, -15.4f },
            { -19.6f, -20.9f, -22.3f, -22.0f }, { -27.6f, -22.9f, -26.7f, -27.0f }, { -24.2f, -26.2f, -26.7f, -24.7f }, { -20.4f, -20.4f, -20.1f, -20.3f },
            { -22.9f, -20.8f, -21.3f, -22.0f }, { -17.3f, -19.6f, -20.8f, -21.9f }, { -14.9f, -14.2f, -14.7f, -14.8f }, { -13.1f, -11.7f, -12.3f, -13.1f },
            { -14.6f, -15.1f, -15.5f, -15.8f }, { -16.8f, -16.6f, -16.7f, -16.3f }, { -21.2f, -20.5f, -20.7f, -22.4f }, { -23.4f, -22.5f, -22.1f, -21.9f },
            { -39.9f, -29.6f, -24.1f, -22.1f }, { -18.6f, -16.8f, -16.1f, -15.6f }, { -24.6f, -23.9f, -23.2f, -23.1f }, { -30.7f, -26.4f, -25.1f, -24.3f },
            { -16.1f, -15.0f, -15.4f, -15.8f }, { -18.2f, -18.1f, -18.5f, -18.6f }, { -20.7f, -21.6f, -21.9f, -20.8f },
        };
        // ---- measured: Main for every action, material and size
        inline const float kMain[kActions][kMaterials][kSizes] = {
            //@MAIN
            { { 2.5f, 0.3f, -1.4f, -4.0f }, { 1.5f, -0.4f, -3.0f, -4.0f }, { 2.0f, -0.0f, -2.1f, -3.8f }, { 3.3f, 1.2f, -1.6f, -3.5f }, { 2.2f, -0.3f, -1.4f, -3.7f }, { 2.1f, -0.6f, -2.9f, -4.4f }, { 1.2f, -0.7f, -3.3f, -5.1f } },
            { { 1.3f, 0.2f, -0.6f, -2.2f }, { 0.4f, -0.5f, -1.9f, -2.6f }, { -0.6f, -1.7f, -2.7f, -3.4f }, { 2.1f, 1.4f, -0.0f, -1.4f }, { 0.3f, -0.9f, -1.3f, -2.0f }, { 0.7f, -0.9f, -2.0f, -3.2f }, { -1.0f, -1.8f, -2.9f, -4.0f } },
            { { 12.0f, 7.1f, 5.8f, 3.3f }, { 11.6f, 7.9f, 4.1f, 3.0f }, { 13.1f, 7.9f, 6.0f, 3.1f }, { 13.0f, 8.2f, 6.3f, 3.7f }, { 12.1f, 7.3f, 6.0f, 3.5f }, { 12.1f, 8.0f, 6.0f, 3.8f }, { 11.4f, 6.8f, 5.0f, 2.6f } },
            { { 2.9f, 1.6f, 0.3f, -1.0f }, { 1.2f, -0.1f, -1.5f, -3.3f }, { 3.1f, 1.7f, 0.8f, -0.8f }, { 3.0f, 1.9f, 1.0f, -0.7f }, { -0.9f, -1.3f, -2.0f, -3.2f }, { 1.1f, 0.0f, -0.9f, -2.9f }, { -0.4f, -1.1f, -2.3f, -4.2f } },
            { { 1.4f, 0.5f, -2.7f, -5.2f }, { 1.4f, 0.0f, -2.7f, -5.2f }, { 1.4f, 0.1f, -2.4f, -5.0f }, { 1.7f, 0.3f, -2.4f, -5.4f }, { 1.1f, 0.3f, -2.2f, -4.4f }, { 1.6f, 0.1f, -2.5f, -5.1f }, { 1.0f, -0.6f, -3.3f, -5.8f } },
            { { 4.8f, 2.3f, 1.0f, -0.5f }, { 3.9f, 2.1f, 0.5f, -0.8f }, { 4.6f, 2.9f, 1.3f, -0.3f }, { 5.7f, 2.8f, 1.3f, -0.2f }, { 3.7f, 1.7f, 1.8f, -0.5f }, { 3.4f, 1.6f, 0.5f, -1.0f }, { 3.4f, 1.6f, 0.1f, -2.0f } },
            { { 6.2f, 5.6f, 4.4f, 2.7f }, { 4.8f, 3.5f, 4.0f, 2.0f }, { 4.9f, 5.3f, 3.9f, 2.4f }, { 6.5f, 5.7f, 4.5f, 2.0f }, { 6.0f, 5.5f, 4.7f, 3.0f }, { 5.4f, 4.6f, 4.5f, 2.0f }, { 5.8f, 4.5f, 3.8f, 2.0f } },
            { { 1.3f, 0.8f, -1.3f, -3.0f }, { 1.6f, 0.2f, -1.9f, -3.6f }, { 1.6f, 0.7f, -1.2f, -3.2f }, { 1.7f, 0.7f, -1.1f, -3.3f }, { 1.5f, 0.6f, -1.0f, -2.6f }, { 1.9f, 0.7f, -1.5f, -3.5f }, { 1.6f, 0.6f, -2.0f, -4.1f } },
        };
        constexpr float kTarget = -23.0f;                          // the loudest 0.1 s a layer with mix 0 is brought to, before Main
        constexpr float kBus = 12.0f;                              // filter 1's level: the quiet sources cannot be turned up far enough by their own

        // ---- the dice. A choice of source goes round with the seed, so the next seed takes other sources; the rest is drawn
        inline std::uint32_t scramble (std::uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
        struct Dice
        {
            std::uint32_t seed;
            std::uint32_t raw (int key) const { return scramble (scramble (seed) + (std::uint32_t) key * 0x9e3779b9u); }
            float u (int key) const { return (float) (raw (key) >> 8) / 16777216.0f; }
            float f (int key, float lo, float hi) const { return lo + (hi - lo) * u (key); }
            int i (int key, int n) const { return (int) (raw (key) % (std::uint32_t) n); }
            bool p (int key, float chance) const { return u (key) < chance; }
            int pick (int key, int n) const { return (int) ((seed + scramble (seed / (std::uint32_t) n + (std::uint32_t) key * 2654435761u)) % (std::uint32_t) n); }
        };

        // ---- words. Numbers are written by hand: a host may have set a locale with a decimal comma
        inline std::string num (float v)
        {
            long long k = std::llround ((double) v * 1000.0); std::string s = k < 0 ? "-" : ""; k = k < 0 ? -k : k; s += std::to_string (k / 1000);
            if (const int f = (int) (k % 1000); f != 0) { std::string d = std::to_string (1000 + f).substr (1); while (d.back() == '0') d.pop_back(); s += "." + d; }
            return s;
        }
        inline float clampf (float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

        struct Layer
        {
            std::string name; int block = 0; float mix = 0, delay = 0, a = 0.001f, d = 0.5f, s = 0, r = 0.3f, pan = 0, ring = 1; int semis = 0; const char* to = "f1"; std::string more;
            // worked out when it is written
            float level = 0; int octave = 0, semitone = 0; float ironSize = 0;
        };

        struct Writer
        {
            const Spec& spec; Dice dice; int size;
            std::vector<Layer> layers; std::vector<std::string> ties, lines, macros;
            explicit Writer (const Spec& s) : spec (s), dice { s.seed }, size (s.size) {}

            float bySize (float s, float m, float l, float c) const { const float t[4] = { s, m, l, c }; return t[size]; }
            float len() const { return bySize (0.5f, 1.0f, 1.65f, 2.6f); }
            float jit (int key, float spread = 0.16f) const { return dice.f (key, 1 - spread, 1 + spread); }
            // the material block of a role, this seed's one of the two
            int mat (Role role, int key, int turn = 0) const { return spec.material * kPerMaterial + (int) role * 2 + ((dice.pick (key, 2) + turn) & 1); }
            int of (std::initializer_list<int> list, int key) const { return list.begin()[dice.pick (key, (int) list.size())]; }

            int shiftOf (const Block& b, const std::string& name) const
            {
                static const int q[7][4] = { { 5, 0, -3, -6 }, { 4, 0, -2, -4 }, { 7, 0, -4, -9 }, { 10, 0, -4, -9 }, { 7, 0, -3, -6 }, { 7, 0, -4, -9 }, { 6, 0, -3, -5 } };
                if (name.rfind ("Sub", 0) == 0) { static const int sub[4] = { 7, 2, 0, -3 }; return sub[size]; }
                return q[(int) b.role][size];
            }
            Layer& add (const std::string& name, int block, float mix, float delay, float a, float d, float s = 0, float r = -1)
            {
                Layer x; x.name = name; x.block = block; x.mix = mix; x.delay = delay; x.a = a; x.d = d; x.s = s; x.r = r < 0 ? clampf (0.6f * d, 0.05f, 4) : r;
                layers.push_back (x); return layers.back();
            }
            Layer* find (const std::string& name) { for (auto& x : layers) if (x.name == name) return &x; return nullptr; }

            // where a layer stands: Iron takes its size on its own dial, the others in octaves and semitones
            struct Register { float ironSize = 0; int octave = 0, semitone = 0; };
            Register reg (const Layer& x) const
            {
                Register q; const auto& b = kBlock[x.block]; const int shift = shiftOf (b, x.name); int semis = b.semis + x.semis;
                if (b.size != 99) q.ironSize = clampf ((float) (b.size + shift), -24, 24); else semis += shift;
                semis = std::max (-48, std::min (36, semis)); q.octave = semis / 12; q.semitone = semis - 12 * q.octave; return q;
            }
            void settle()      // register and level of every layer
            {
                for (auto& x : layers)
                {
                    if (x.block < 0) continue;
                    const auto q = reg (x); x.ironSize = q.ironSize; x.octave = q.octave; x.semitone = q.semitone;
                    const float level = kTarget + x.mix - kHeard[x.block][size] - (std::string_view (x.to) == "f1" ? kBus : 0.0f); x.level = std::round (10 * clampf (level, -50, 4)) / 10;
                }
            }
            std::string layerLine (const Layer& x) const
            {
                if (x.block < 0) return "layer " + x.name + ": " + x.more;
                const auto& b = kBlock[x.block]; std::string o = "layer " + x.name + ": " + b.engine + ", " + b.dials;
                if (b.size != 99)
                {
                    o += ", Size " + num (x.ironSize) + ", Place " + num (std::round (dice.f (900 + x.block, 14, 44)));
                    if (x.ring != 1) { const std::string d (b.dials); const auto at = d.find ("Decay "); if (at != std::string::npos) { double v = 0; text::readNumber (std::string_view (d).substr (at + 6, d.find (',', at) - at - 6), v); o += ", Decay " + num (clampf ((float) v * x.ring, 0.05f, 24)); } }
                }
                if (x.octave != 0) o += ", octave " + std::to_string (x.octave);
                if (x.semitone != 0) o += ", semitone " + std::to_string (x.semitone);
                o += ", level " + num (x.level);
                if (x.delay > 0.0005f) o += ", delay " + num (x.delay);
                o += ", amp " + num (clampf (x.a, 0.001f, 20)) + " " + num (clampf (x.d, 0.005f, 30)) + " " + num (x.s) + " " + num (clampf (x.r, 0.005f, 30));
                if (x.pan != 0) o += ", pan " + num (std::round (x.pan));
                o += x.more;
                return o + ", to " + x.to;
            }

            // ---- macros: each is a list of moves; a move on a layer that is not there is left out
            static void join (std::string& o, const std::string& m) { if (! m.empty()) o += (o.empty() ? "" : ", ") + m; }
            std::string louder (const char* name, float db) { return find (name) != nullptr ? std::string (name) + ".level by " + num (db) : std::string(); }
            std::string longer (const char* name, float times)
            {
                auto* x = find (name); if (x == nullptr) return {}; std::string o = std::string (name) + (x->s > 50 ? ".release to " + num (clampf (x->r * times + 0.3f, 0.05f, 20)) : ".decay to " + num (clampf (x->d * times, 0.02f, 25)));
                const auto& b = kBlock[x->block]; const std::string d (b.dials); const auto at = d.find ("Decay ");
                if (b.size != 99 && at != std::string::npos) { double v = 0; text::readNumber (std::string_view (d).substr (at + 6, d.find (',', at) - at - 6), v); o += ", " + std::string (name) + ".Decay to " + num (clampf ((float) v * x->ring * times * 1.5f, 0.1f, 29)); }
                return o;
            }
            std::string bigger (const char* name)      // lower and larger
            {
                auto* x = find (name); if (x == nullptr) return {}; const auto q = reg (*x);
                if (kBlock[x->block].size != 99) return std::string (name) + ".Size to " + num (q.ironSize > -15 ? q.ironSize - 9 : q.ironSize > -23 ? -24 : -16);
                return std::string (name) + ".octave to " + std::to_string (q.octave > -4 ? q.octave - 1 : -3);
            }
            void macro (const char* name, std::initializer_list<std::string> moves)
            {
                std::string o; for (const auto& m : moves) join (o, m);
                if (o.empty()) o = "Reverb.mix 30";
                macros.push_back ("macro " + std::string (name) + ": " + o);
            }

            // ---- what most actions share
            void reverb (float mixScale = 1, float lengthScale = 1)
            {
                static const char* const kType[4][3] = { { "Room", "Room", "Plate" }, { "Room", "Plate", "Cave" }, { "Hall", "Cave", "Plate" }, { "Cave", "Hall", "Hall" } };
                const char* type = kType[size][dice.pick (61, 3)];
                revDecay = bySize (0.5f, 1.1f, 2.4f, 4.2f) * jit (62, 0.2f) * lengthScale; revMix = bySize (9, 12, 16, 19) * mixScale;
                lines.push_back (std::string ("fx Reverb: ") + type + ", size " + num (std::round (bySize (7, 16, 38, 62) * jit (63))) + ", decay " + num (revDecay) + ", high decay 0.4, mix " + num (std::round (clampf (revMix, 2, 80))));
            }
            float revDecay = 1, revMix = 10;
            std::string space() { return "Reverb.mix to " + num (std::round (clampf (revMix + 34, 30, 75))) + ", Reverb.decay to " + num (clampf (revDecay * 2.5f + 0.8f, 1, 14)); }
            std::string bus() const { return ", level " + num (kBus); }
            void openFilter() { lines.push_back ((dice.pick (64, 2) == 0 ? "filter 1: State low-pass, cutoff 17000, reso 6" : "filter 1: Ladder low-pass 12, cutoff 16000, reso 4") + bus()); }
            void drive (float amount, const char* type = nullptr)
            {
                driveAmount = amount; static const char* const t[3] = { "Tape", "Tube", "Transformer" }; if (type == nullptr) type = t[dice.pick (65, 3)];
                lines.push_back (std::string ("fx Drive: ") + type + ", amount " + num (std::round (amount)) + ", tone 11000, output " + num (-std::round (0.25f * amount)));
            }
            float driveAmount = 0;
            std::string grit() const { return "Drive.amount to " + num (std::round (driveAmount + 22)) + ", Drive.output to " + num (-std::round (0.25f * driveAmount + 7)); }

            // the big stage. Bass is how much boom lies under the note and scales Punch; Epic scales Tail and Clip. What is asked for here
            // is what the stage is to do (all 0..100), and the two dials and their sliders are set to do it. There is always some of both.
            void stage (float sub, float punch, float tail, float clip, float width)
            {
                const float bass = std::round (std::max (0.55f * sub, bySize (7, 9, 12, 14))), epic = std::round (std::max (tail, bySize (20, 34, 50, 64)));
                std::string o = "set Bass " + num (bass) + ", Punch " + num (std::round (clampf (100 * punch / bass, 0, 100))) + ", Epic " + num (epic) + ", Tail " + num (std::round (clampf (100 * tail / epic, 0, 100))) + ", Clip " + num (std::round (clampf (100 * clip / epic, 0, 100)));
                o += ", Scale " + num (bySize (1.2f, 2.2f, 3.8f, 6)) + ", Width " + num (std::round (width));
                static const float grit[kMaterials] = { 24, 34, 28, 30, 16, 36, 52 };
                o += ", Sub tune " + num (std::round (bySize (58, 50, 43, 36) * jit (66, 0.08f))) + ", Drop " + num (std::round (bySize (8, 13, 18, 24) * jit (67, 0.2f))) + ", Length " + num (bySize (0.3f, 0.7f, 1.5f, 2.6f) * jit (68, 0.2f)) + ", Grit " + num (std::round (grit[spec.material] * jit (69, 0.25f)));
                lines.push_back (o); stageBass = bass; stageEpic = epic;
            }
            float stageBass = 0, stageEpic = 0;
            std::string subUp() { return "Bass to " + num (std::round (clampf (stageBass + 26, 32, 60))) + (find ("Sub") != nullptr ? ", Sub.level by 5" : ""); }
            std::string tailUp() const { return "Epic to " + num (std::round (clampf (stageEpic + 40, 60, 100))); }

            // a sub layer under a hit that comes at `at`: the drum, or a sine that drops
            void subLayer (float at, float mix, float decay)
            {
                const bool sine = dice.pick (21, 2) == 1;
                auto& x = add ("Sub", sine ? gSubSine : gSubDrum, mix, at, 0.003f, decay); x.to = "effects";
                if (sine) { lines.push_back ("env 2: delay " + num (at) + ", attack 0, decay " + num (bySize (0.08f, 0.12f, 0.18f, 0.26f)) + ", sustain 0, curve 55"); lines.push_back ("route env 2 > Sub.Tune 1 to " + num (std::round (bySize (12, 17, 22, 28)))); }
            }
            // pieces that land one after another: a muted layer of drops strikes the layer `into`
            void scatter (const char* into, float at, float decay, float density)
            {
                Layer c; c.name = "Clock"; c.block = -1;
                c.more = "Legion / Droplets, Scatter 94, Density " + num (std::round (density)) + ", Chord 55, delay " + num (at) + ", amp 0.005 " + num (decay) + " 0 0.3, mute";
                layers.push_back (c);
                ties.push_back ("tie Clock > " + std::string (into) + " strike 88, own 0, threshold -40, hold 32, before 14");
            }

            std::string gesture (float seconds, const std::string& pitch, const std::string& level, const std::string& lanes = {}) const
            {
                return "gesture " + num (seconds) + ": once, key C3, pitch " + pitch + (level.empty() ? "" : ", level " + level) + lanes;
            }

            // ====================================================================== the actions
            void slam()
            {
                const float k = len(); const bool lead = size >= 2 && dice.p (1, 0.45f); const float t0 = lead ? bySize (0.06f, 0.1f, 0.14f, 0.24f) * jit (2, 0.3f) : 0;
                if (lead) { auto& x = add ("Lead", of ({ gLeadNoise, gLeadTuned }, 3), -9, 0, t0, 0.05f); x.more = ", curve -40"; }
                add ("Crack", mat (rCrack, 4), -3, t0, 0.001f, 0.16f * std::sqrt (k) * jit (5));
                add ("Punch", mat (rPunch, 6), 0, t0 + 0.003f, 0.001f, 0.34f * k * jit (7));
                { auto& x = add ("Body", mat (rBody, 8), -2, t0 + 0.006f * jit (9, 0.6f), 0.001f, 0.75f * k * jit (10)); x.ring = bySize (0.4f, 0.85f, 1.3f, 2); x.semis = dice.i (11, 7) - 3; }
                if (size >= 1) subLayer (t0 + 0.008f, -10, 0.62f * k * jit (12));
                { auto& x = add ("Ring", mat (rRing, 13), -8, t0 + 0.012f, 0.002f, 1.15f * k * jit (14)); x.ring = bySize (0.35f, 0.8f, 1.35f, 2.1f); static const int up[6] = { 0, 2, -3, 5, -5, 7 }; x.semis = up[dice.i (15, 6)]; x.pan = dice.f (16, -24, 24); }
                const float late = t0 + bySize (0.05f, 0.11f, 0.17f, 0.26f) * jit (17, 0.35f);
                { auto& x = add ("Debris", mat (rDebris, 18), -10, late, 0.02f + 0.02f * size, 0.6f * k * jit (19)); x.pan = dice.f (20, -35, 35); }
                if (size >= 2 && layers.size() < 8)
                {
                    const float after = t0 + bySize (0, 0, 0.36f, 0.56f) * jit (22, 0.3f);
                    if (dice.pick (23, 2) == 0) { auto& x = add ("After", mat (rPunch, 6, 1), -8, after, 0.002f, 0.4f * k); x.semis = -5; x.pan = dice.f (24, -20, 20); }
                    else { auto& x = add ("After", mat (rDebris, 18, 1), -12, after, 0.03f, 0.55f * k); x.pan = -find ("Debris")->pan; }
                }
                ties.push_back (find ("Sub") != nullptr ? "tie Punch > Sub duck 42, threshold -30, release 110" : "tie Crack > Body duck 25, threshold -26, release 60");
                openFilter(); drive (bySize (3, 4, 5, 6));
                lines.push_back ("fx Transient: Full range, attack " + num (std::round (3 + dice.f (25, 0, 3))) + ", sustain " + num (std::round (dice.f (26, -3, 1))) + ", drive 25, Soft clip");
                reverb();
                stage (lead ? 0 : bySize (0, 26, 38, 52), bySize (16, 24, 32, 40), bySize (0, 10, 26, 40), bySize (10, 18, 22, 26), bySize (22, 30, 42, 52));
                lines.push_back (gesture (t0 + bySize (0.7f, 1.3f, 2.3f, 3.8f), "0:" + num (std::round (dice.f (27, 3, 7))) + " 0.04:0 1:" + num (-std::round (dice.f (28, 0, 3))), ""));
                macro ("Weight", { subUp(), louder ("Punch", 3) });
                macro ("Bigger", { bigger ("Body"), bigger ("Ring"), bigger ("Punch") });
                macro ("Crack", { louder ("Crack", 9), longer ("Crack", 2.5f), "Transient.attack to 14" });
                macro ("Ring", { louder ("Ring", 9), longer ("Ring", 2.4f) });
                macro ("Debris", { louder ("Debris", 9), louder ("After", 6), longer ("Debris", 2.2f) });
                macro ("Space", { space(), tailUp() });
                macro ("Muffled", { "f1.cutoff to 420" });
                macro ("Grit", { grit() });
            }

            void breaking()      // Break: it comes apart, piece after piece
            {
                const float k = len(); const float gap = bySize (0.025f, 0.04f, 0.06f, 0.09f);
                add ("Crack", mat (rCrack, 4), 0, 0, 0.001f, 0.17f * std::sqrt (k) * jit (5));
                { auto& x = add ("Split", mat (rCrack, 4, 1), -3, gap * jit (6, 0.5f), 0.001f, 0.14f * std::sqrt (k)); x.semis = dice.i (7, 2) == 0 ? 4 : -3; x.pan = dice.f (8, -45, 45); }
                add ("Punch", mat (rPunch, 6), -3, 0.002f, 0.001f, 0.24f * k * jit (9));
                { auto& x = add ("Body", mat (rBody, 8), -5, 0.004f, 0.001f, 0.4f * k * jit (10)); x.ring = bySize (0.3f, 0.55f, 0.85f, 1.3f); x.semis = dice.i (11, 7) - 3; }
                const float fall = gap * 2.2f * jit (12, 0.4f);
                { auto& x = add ("Shards", mat (rDebris, 18), -5, fall, 0.008f, 0.55f * k * jit (19)); x.pan = dice.f (20, -40, 40); }
                { auto& x = add ("Pieces", mat (rRing, 13), -8, fall + gap, 0.001f, 0.8f * k); x.ring = bySize (0.1f, 0.16f, 0.22f, 0.3f); x.semis = 5 + dice.i (15, 3) * 2; x.pan = -find ("Shards")->pan; }
                scatter ("Pieces", fall + gap, 0.45f * k * jit (16), dice.f (17, 55, 72));
                if (size >= 2) subLayer (0.006f, -12, 0.45f * k);
                else { auto& x = add ("Late", mat (rDebris, 18, 1), -11, fall + gap * 3, 0.02f, 0.5f * k); x.pan = dice.f (21, -30, 30); }
                openFilter(); drive (bySize (2, 3, 4, 5));
                lines.push_back ("fx Transient: " + std::string (dice.pick (25, 2) == 0 ? "Highs" : "Full range") + ", attack " + num (std::round (4 + dice.f (26, 0, 4))) + ", sustain -2, drive 25, Soft clip");
                reverb (0.9f, 0.7f);
                stage (bySize (0, 0, 16, 28), bySize (14, 24, 32, 40), bySize (0, 0, 14, 24), bySize (8, 14, 18, 22), bySize (30, 40, 48, 55));
                lines.push_back (gesture (bySize (0.7f, 1.1f, 1.9f, 3), "0:" + num (std::round (dice.f (27, 2, 6))) + " 0.06:0 1:" + num (-std::round (dice.f (28, 0, 3))), ""));
                macro ("Weight", { subUp(), louder ("Punch", 5) });
                macro ("Bigger", { bigger ("Body"), bigger ("Punch"), bigger ("Crack"), bigger ("Pieces") });
                macro ("Snap", { louder ("Crack", 7), louder ("Split", 8), "Transient.attack to 14" });
                macro ("Pieces", { louder ("Pieces", 9), "Clock.Density to 90", "Clock.decay to " + num (clampf (1.4f * k, 0.3f, 8)) });
                macro ("Debris", { louder ("Shards", 8), longer ("Shards", 2.4f), louder ("Late", 8) });
                macro ("Space", { space(), tailUp() });
                macro ("Muffled", { "f1.cutoff to 420" });
                macro ("Grit", { grit() });
            }

            void whoosh()
            {
                const float T = bySize (0.42f, 0.7f, 1.15f, 1.9f) * jit (2, 0.2f); const float p = dice.f (3, 0.46f, 0.64f); const float side = dice.pick (4, 2) == 0 ? 1.0f : -1.0f;
                const float a = 0.01f, r = 0.12f;
                { auto& x = add ("Air", of ({ gAirNoise, gAirTuned }, 5), -4, 0, a, 1, 100, r); x.pan = -75 * side; }
                { auto& x = add ("Wind", of ({ gWindWander, gWindFlute }, 6), -3, 0, a, 1, 100, r); x.pan = -55 * side; }
                { auto& x = add ("Edge", mat (rMove, 7), -3, 0, T * p * 0.7f, 1, 100, r); x.pan = -80 * side; x.to = "effects"; x.semis = dice.i (8, 5) - 2; }
                { auto& x = add ("Pass", mat (rRing, 9), -9, T * p * 0.92f, T * 0.04f + 0.004f, 0.55f * len()); x.ring = bySize (0.25f, 0.45f, 0.7f, 1); x.pan = 30 * side; x.to = "effects"; x.semis = dice.i (10, 4) * 2; }
                if (size >= 1) { auto& x = add ("Sub", gSubSine, -9, 0, T * p, T * (1 - p), 0, 0.2f); x.to = "effects"; x.more = ", curve -30"; }
                { auto& x = add ("Trail", mat (rDebris, 11), -12, T * (p + 0.06f), 0.04f, 0.4f * len()); x.pan = 55 * side; x.to = "effects"; }
                if (dice.p (12, 0.6f)) { auto& x = add ("Gust", mat (rMove, 7, 1), -9, T * p * 0.35f, T * p * 0.5f, T * 0.45f, 0, 0.2f); x.pan = 40 * side; x.to = "effects"; }
                const float lo = std::round (bySize (900, 620, 420, 300) * jit (13)), hi = std::round (bySize (8500, 6000, 4600, 3400) * jit (14));
                lines.push_back (std::string (dice.pick (15, 2) == 0 ? "filter 1: State low to high, character 45, " : "filter 1: OTA low-pass 24, drive 4, ") + "cutoff " + num (lo) + ", reso " + num (std::round (dice.f (16, 18, 40))) + bus());
                lines.push_back ("route lane 2 > f1.cutoff to " + num (hi));
                for (const char* n : { "Air", "Wind", "Edge", "Pass" }) if (auto* x = find (n)) lines.push_back ("route lane 1 > " + std::string (n) + ".pan to " + num (std::round (-x->pan)));
                drive (bySize (3, 4, 4, 5));
                reverb (0.75f, 0.6f);
                stage (0, bySize (0, 6, 12, 18), bySize (0, 0, 10, 20), bySize (4, 8, 12, 14), bySize (35, 45, 55, 65));
                const std::string at = num (p);
                lines.push_back (gesture (T, "0:" + num (-std::round (dice.f (17, 3, 8))) + " " + at + ":" + num (std::round (dice.f (18, 3, 6))) + " 1:" + num (-std::round (dice.f (19, 6, 10))),
                                          "0:0 " + num (p * 0.5f) + ":0.22 " + at + ":1:0.4 " + num (p + (1 - p) * 0.3f) + ":0.66 1:0:-0.35",
                                          ", lane 1 0:0 " + num (p * 0.65f) + ":0.14 " + num (p + (1 - p) * 0.35f) + ":0.86 1:1, lane 2 0:0 " + at + ":1 1:0.08"));
                macro ("Weight", { louder ("Wind", 8), louder ("Sub", 6), "Bass to 38" });
                macro ("Air", { louder ("Air", 9), "f1.cutoff to " + num (std::round (lo * 3)) });
                macro ("Edge", { louder ("Edge", 9), louder ("Gust", 8) });
                macro ("Pass", { louder ("Pass", 10), longer ("Pass", 2.5f), louder ("Edge", -12) });
                macro ("Thin", { louder ("Wind", -30), louder ("Sub", -30), "f1.reso to 90" });
                macro ("Bigger", { bigger ("Edge"), bigger ("Pass"), bigger ("Wind"), bigger ("Air") });
                macro ("Space", { space(), tailUp() });
                macro ("Grit", { grit() });
            }

            void rise()
            {
                const float T = bySize (1.1f, 2.0f, 3.2f, 4.8f) * jit (2, 0.14f), after = bySize (0.6f, 1.1f, 1.9f, 3.0f), k = len(); const float cut = T - bySize (0.05f, 0.08f, 0.12f, 0.16f);      // a breath before the hit
                auto swell = [&] (const std::string& name, int block, float mix, float from, int curve) -> Layer&
                {
                    auto& x = add (name, block, mix, from, cut - from, 0.012f, 0, 0.02f); x.more = ", curve " + std::to_string (curve); return x;
                };
                const bool ticks = dice.pick (18, 2) == 0;      // strikes that crowd closer, or a plain swell of air: there is room for one
                if (! ticks) swell ("Swell", of ({ gLeadNoise, gLeadTuned }, 3), -4, 0, -55).to = "effects";
                { auto& x = swell ("Tone", of ({ gToneSaw, gToneCodex, gToneChoir }, 4), -5, 0, -40); x.semis = dice.pick (5, 2) == 0 ? 0 : 7; }
                swell ("Build", mat (rMove, 7), -7, T * dice.f (6, 0.05f, 0.25f), -45);
                if (ticks)
                {
                    { auto& x = swell ("Ticks", mat (rCrack, 4), -5, T * 0.1f, -30); x.pan = dice.f (8, -40, 40); }
                    Layer c; c.name = "Clock"; c.block = -1; c.more = "Idol, amp 0 " + num (bySize (0.2f, 0.3f, 0.4f, 0.52f) * jit (9)) + " 0 0.02, loop, mute"; layers.push_back (c);
                    ties.push_back ("tie Clock > Ticks strike 75, own 0, threshold -40, hold 20, before 6");
                    lines.push_back ("route lane 1 > Clock.decay to " + num (bySize (0.04f, 0.05f, 0.055f, 0.06f)));
                }
                else { auto& x = swell ("Edge", mat (rMove, 7, 1), -8, T * 0.45f, -35); x.pan = dice.f (8, -40, 40); x.to = "effects"; }
                add ("Crack", mat (rCrack, 4, 1), -1, T, 0.001f, 0.22f * std::sqrt (k));
                add ("Punch", mat (rPunch, 6), 3, T, 0.001f, 0.45f * k * jit (10));
                subLayer (T, -7, 0.7f * k);
                { auto& x = add ("Hit", dice.pick (11, 2) == 0 ? mat (rRing, 13) : mat (rBody, 8), -1, T + 0.004f, 0.001f, 1.0f * k); x.ring = bySize (0.4f, 0.8f, 1.3f, 2); x.semis = dice.i (12, 2) * 7 - 7; }
                openFilter(); drive (bySize (3, 5, 6, 7));
                reverb (0.9f);
                stage (0, bySize (20, 30, 40, 46), bySize (0, 12, 26, 38), bySize (8, 14, 20, 24), bySize (30, 40, 50, 60));
                const float x = std::round (1000 * T / (T + after)) / 1000; const float from = -std::round (dice.f (14, 9, 15)), top = std::round (dice.f (15, 4, 9));
                lines.push_back (gesture (T + after, "0:" + num (from) + ":0.35 " + num (x - 0.012f) + ":" + num (top) + " " + num (x - 0.004f) + ":0 1:-2", "",
                                          ", lane 1 0:0 " + num (x) + ":1:0.3 1:1"));
                if (dice.pick (16, 2) == 0) lines.push_back ("route lane 1 > Build.pan " + num (std::round (dice.f (17, 25, 55))) + ", both");
                macro ("Weight", { subUp(), louder ("Punch", 3) });
                macro ("Bigger", { bigger ("Punch"), bigger ("Hit"), bigger ("Build"), bigger ("Tone") });
                macro ("Build", { louder ("Build", 10), louder ("Swell", 8), louder ("Edge", 10), louder ("Tone", -14) });
                if (ticks) macro ("Ticks", { louder ("Ticks", 10) }); else macro ("Wind", { louder ("Edge", 10), louder ("Swell", 9) });
                macro ("Siren", { louder ("Tone", 9), "lfo 1.depth 50" });
                macro ("Impact", { louder ("Crack", 8), louder ("Hit", 8), longer ("Hit", 3), longer ("Crack", 4), louder ("Punch", 4) });
                macro ("Space", { space(), tailUp() });
                macro ("Muffled", { "f1.cutoff to 500" });
                lines.push_back ("lfo 1: Sine, rate " + num (bySize (11, 9, 7, 5.5f)) + ", depth 0");
                lines.push_back ("route lfo 1 > Tone.fine 45, both");
            }

            void drop()
            {
                const float T = bySize (0.85f, 1.5f, 2.6f, 4.1f) * jit (2, 0.15f), k = len();
                add ("Crack", mat (rCrack, 4), -7, 0, 0.001f, 0.14f * std::sqrt (k));
                add ("Punch", mat (rPunch, 6), -1, 0.002f, 0.001f, 0.4f * k * jit (7));
                { auto& x = add ("Fall", of ({ gToneSaw, gToneCodex, gBrassSaw }, 3), -3, 0.008f, 0.01f, T * 0.85f, 25, 0.3f); x.semis = dice.pick (4, 2) == 0 ? 0 : -5; }
                { auto& x = add ("Deep", gSubSine, -6, 0.006f, 0.008f, T * 0.9f, 20, 0.3f); x.to = "effects"; x.semis = 12; }
                { auto& x = add ("Body", mat (rBody, 8), -6, 0.004f, 0.001f, 0.7f * k); x.ring = bySize (0.5f, 1, 1.6f, 2.4f); }
                { auto& x = add ("Slide", mat (rMove, 5), -7, 0.03f, 0.08f * k, T * 0.8f, 0, 0.3f); x.pan = dice.f (8, -30, 30); }
                { auto& x = add ("Ring", mat (rRing, 13), -10, 0.012f, 0.002f, 1.0f * k); x.ring = bySize (0.4f, 0.9f, 1.4f, 2.2f); x.semis = dice.i (15, 3) * 5 - 5; x.pan = dice.f (16, -30, 30); }
                { auto& x = add ("Debris", mat (rDebris, 18), -13, T * dice.f (17, 0.12f, 0.35f), 0.05f * k, 0.6f * k); x.pan = -find ("Ring")->pan; }
                openFilter();
                lines.push_back ("route env 3 > f1.cutoff to " + num (std::round (bySize (1600, 1200, 900, 700) * jit (21))));
                lines.push_back ("env 3: attack 0.02, decay " + num (T) + ", sustain 0, curve 25");
                drive (bySize (5, 6, 8, 9));
                reverb (0.9f, 0.8f);
                stage (bySize (22, 34, 46, 58), bySize (22, 32, 42, 50), bySize (0, 12, 26, 38), bySize (10, 18, 22, 26), bySize (25, 35, 45, 55));
                lines.push_back ("set Drop " + num (std::round (dice.f (22, 24, 34))) + ", Length " + num (clampf (T * 0.9f, 0.3f, 6)));
                const float depth = std::round (bySize (16, 20, 24, 28) * jit (23, 0.2f)); const float curve = dice.f (24, -0.45f, 0.1f);
                lines.push_back (gesture (T, "0:0 0.06:0 1:" + num (-depth) + ":" + num (curve), "0:1 0.55:0.8 1:0:-0.2"));
                macro ("Weight", { subUp(), louder ("Punch", 3), louder ("Deep", 5) });
                macro ("Bigger", { bigger ("Body"), bigger ("Fall"), bigger ("Ring"), bigger ("Punch") });
                macro ("Fall", { louder ("Fall", 9), louder ("Slide", 7) });
                macro ("Impact", { louder ("Crack", 10), louder ("Body", 8), longer ("Body", 2.5f), longer ("Crack", 4) });
                macro ("Debris", { louder ("Debris", 11), longer ("Debris", 2.4f) });
                macro ("Space", { space(), tailUp() });
                macro ("Muffled", { "f1.cutoff to 260", "Drive.tone to 900" });
                macro ("Grit", { grit() });
            }

            void magic()
            {
                const float k = len(), t0 = bySize (0.12f, 0.24f, 0.4f, 0.65f) * jit (2, 0.3f);
                { auto& x = add ("Gather", of ({ gToneChoir, gLeadTuned, gChordChoir }, 3), -9, 0, t0, 0.08f, 0, 0.05f); x.more = ", curve -45"; }
                { auto& x = add ("Chime", gChordBell, -5, t0, 0.003f, 1.3f * k * jit (5)); static const int up[5] = { 0, 2, 5, 7, -3 }; x.semis = up[dice.i (6, 5)]; x.pan = -18; x.to = "f1"; }
                { auto& x = add ("Chord", of ({ gChordLegion, gChordChoir, gToneCodex }, 7), -7, t0, 0.02f * k, 1.4f * k, 0, 0.8f * k); x.semis = find ("Chime")->semis; x.pan = 18; }
                { auto& x = add ("Rune", mat (rRing, 13), -5, t0 + 0.004f, 0.002f, 1.2f * k * jit (14)); x.ring = bySize (0.5f, 1, 1.6f, 2.4f); x.semis = find ("Chime")->semis + (dice.i (15, 2) == 0 ? 0 : 7); }
                add ("Strike", mat (rCrack, 4), -7, t0, 0.001f, 0.18f * std::sqrt (k));
                add ("Bloom", mat (rPunch, 6), -4, t0 + 0.004f, 0.002f, 0.4f * k);
                if (size >= 1) subLayer (t0 + 0.008f, -10, 0.6f * k);
                else { auto& x = add ("Glint", mat (rDebris, 18), -12, t0 + 0.06f, 0.02f, 0.5f * k); x.pan = 30; }
                { auto& x = add ("Sparkle", of ({ gSparkDrops, gSparkHarm, spec.material * kPerMaterial + 6 + (dice.i (16, 2)) }, 17), -12, t0 + bySize (0.04f, 0.07f, 0.1f, 0.15f), 0.05f * k, 1.1f * k); x.pan = dice.f (18, -35, 35); x.to = "effects"; if (x.block < gSubDrum) x.semis = 12; }
                openFilter(); drive (bySize (2, 3, 3, 4));
                switch (dice.pick (19, 3))
                {
                    case 0: lines.push_back ("fx Delay: Ping-pong, 1 time " + num (bySize (0.25f, 0.375f, 0.5f, 0.75f)) + ", feedback " + num (std::round (dice.f (20, 18, 34))) + ", mix 14"); break;
                    case 1: lines.push_back ("fx Chorus: Ensemble, rate " + num (dice.f (20, 0.3f, 1.2f)) + ", depth 4, mix 30"); break;
                    default: lines.push_back ("fx Afterimage: fade " + num (bySize (0.8f, 1.6f, 3, 4.5f)) + ", smear 55, focus -42, mix 20"); break;
                }
                reverb (1.6f, 1.3f);
                stage (0, bySize (10, 18, 26, 34), bySize (8, 18, 30, 42), bySize (0, 6, 10, 14), bySize (45, 55, 65, 75));
                const std::string x = num (std::round (1000 * t0 / (t0 + bySize (0.9f, 1.6f, 2.7f, 4.3f))) / 1000);
                lines.push_back (gesture (t0 + bySize (0.9f, 1.6f, 2.7f, 4.3f), "0:" + num (-std::round (dice.f (21, 3, 8))) + " " + x + ":0 1:" + num (std::round (dice.f (22, -1, 2))), ""));
                macro ("Weight", { "Bass to " + num (bySize (24, 30, 36, 44)), louder ("Sub", 6), louder ("Bloom", 6) });
                macro ("Bigger", { bigger ("Rune"), bigger ("Chime"), bigger ("Chord") });
                macro ("Rune", { louder ("Rune", 9), longer ("Rune", 2.4f), louder ("Strike", 7) });
                macro ("Sparkle", { louder ("Sparkle", 11), louder ("Glint", 8), longer ("Sparkle", 2) });
                macro ("Choir", { louder ("Chord", 9), louder ("Gather", 7), longer ("Chord", 2) });
                macro ("Space", { space(), tailUp() });
                macro ("Veiled", { "f1.cutoff to 700" });
                macro ("Cursed", { "Chime.semitone to " + std::to_string (reg (*find ("Chime")).semitone > 0 ? -6 : 6), "Chord.fine to -70", grit() });
            }

            void creature()
            {
                const float T = bySize (0.55f, 1.05f, 1.8f, 3.0f) * jit (2, 0.18f);
                const int voiceA = of ({ gVoiceChoir, gVoiceTalker, gVoicePulse }, 3), voiceB = of ({ gVoiceLips, gVoiceBuzz, gVoiceLoop }, 4);
                const int big = size >= 2 ? -2 : size == 0 ? 5 : 0;      // the throat
                { auto& x = add ("Throat", voiceA, -1, 0, 0.02f, 1, 100, 0.15f); x.semis = dice.i (5, 7) - 3 + big; if (voiceA == gVoiceChoir) x.more = ", Throat " + num (bySize (6, -2, -7, -11)); }
                { auto& x = add ("Growl", voiceB, -3, 0.01f, 0.03f, 1, 100, 0.15f); x.semis = dice.i (6, 5) - 2 + big; }
                { auto& x = add ("Chest", gSubSine, -11, 0, 0.03f, 1, 100, 0.2f); x.to = "effects"; x.semis = 7; x.more = ", Noise 22, Colour 0.2, Shape 1 0.8"; }
                { auto& x = add ("Breath", gAirNoise, -16, 0, 0.05f, 1, 100, 0.2f); x.to = "effects"; }
                { auto& x = add ("Hide", dice.pick (7, 2) == 0 ? mat (rMove, 5) : mat (rDebris, 18), -2, 0.02f, 0.04f, 1.2f * T, 55, 0.2f); x.pan = dice.f (8, -28, 28); }
                const float bark = dice.f (9, 0.5f, 0.64f);
                add ("Jaw", mat (rCrack, 4), -3, T * bark, 0.001f, 0.2f);
                add ("Slam", mat (rBody, 8), -3, T * bark + 0.006f, 0.002f, 0.55f * len());
                if (dice.p (11, 0.7f)) { auto& x = add ("Teeth", mat (rRing, 13), -14, T * (bark + 0.14f), 0.002f, 0.3f * len()); x.ring = 0.3f; x.semis = 7; x.pan = -find ("Hide")->pan; }
                lines.push_back ("lfo 1: Saw, rate " + num (std::round (bySize (38, 29, 22, 17) * jit (12, 0.25f))) + ", smooth 25");
                lines.push_back ("route lfo 1 > Throat.level -40, via lane 2");
                lines.push_back ("route lfo 1 > Growl.level -25, via lane 2");
                const auto mouth = std::string (kBlock[voiceA].mouth);
                lines.push_back ("route lane 1 > Throat." + mouth + " to " + (voiceA == gVoiceChoir ? "100" : "88"));
                lines.push_back ("route lane 1 > f1.cutoff to " + num (std::round (bySize (3800, 2600, 1900, 1400) * jit (13))));
                if (dice.pick (14, 2) == 0) ties.push_back ("tie Hide > Throat vocode 45, bands 20, formant -2");
                else ties.push_back ("tie Growl > Hide ring 70, bias 15");
                const char* const vowel[3] = { "Vowel Ah to Oh", "Growl", "Ladder low-pass 12" };
                lines.push_back ("filter 1: " + std::string (vowel[dice.pick (15, 3)]) + ", cutoff " + num (std::round (bySize (1300, 850, 620, 450) * jit (16))) + ", reso 32, mix 75" + bus());
                drive (bySize (7, 9, 10, 11), "Tube");
                reverb (0.8f, 0.8f);
                stage (0, bySize (8, 16, 24, 30), bySize (0, 8, 18, 30), bySize (8, 14, 18, 22), bySize (20, 30, 40, 50));
                const float bend = std::round (dice.f (17, 4, 8));
                lines.push_back (gesture (T, "0:" + num (-std::round (dice.f (18, 3, 7))) + " " + num (bark * 0.55f) + ":-1 " + num (bark + 0.05f) + ":" + num (bend) + ":-0.4 " + num (bark + 0.24f) + ":0 1:" + num (-std::round (dice.f (19, 5, 10))),
                                          "0:0 0.08:" + num (dice.f (20, 0.55f, 0.8f)) + " " + num (bark - 0.1f) + ":0.55 " + num (bark + 0.02f) + ":1 " + num (bark + 0.25f) + ":0.72 1:0",
                                          ", lane 1 0:0.05 " + num (bark - 0.12f) + ":0.25 " + num (bark + 0.06f) + ":1 1:0.1, lane 2 0:0.55 " + num (bark) + ":1 " + num (bark + 0.14f) + ":0.2 1:0.55"));
                macro ("Weight", { "Bass to 40", louder ("Chest", 7), louder ("Growl", 4) });
                macro ("Bigger", { bigger ("Throat"), bigger ("Growl"), bigger ("Slam"), "f1.cutoff to 260" });
                macro ("Rage", { "lfo 1.rate to 46", "Drive.amount to " + num (std::round (driveAmount + 20)), "Drive.output to " + num (-std::round (0.25f * driveAmount + 7)) });
                macro ("Skin", { louder ("Hide", 10) });
                macro ("Jaws", { louder ("Jaw", 9), louder ("Slam", 7), louder ("Teeth", 9), longer ("Jaw", 3), longer ("Slam", 2) });
                macro ("Breath", { louder ("Breath", 14), "Throat.level by -8" });
                macro ("Young", { "Throat.semitone to " + std::to_string (reg (*find ("Throat")).semitone > 0 ? -9 : 11), "Growl.octave to " + std::to_string (reg (*find ("Growl")).octave == 0 ? 1 : 0), "f1.cutoff to 3200" });
                macro ("Lair", { space(), tailUp() });
            }

            void braam()
            {
                const float T = bySize (0.75f, 1.45f, 2.5f, 3.9f) * jit (2, 0.14f), k = len();
                const float a = bySize (0.012f, 0.025f, 0.04f, 0.06f) * jit (3, 0.3f);
                const int first = of ({ gBrassLips, gBrassLegion }, 4), second = of ({ gBrassSaw, gBrassCodex }, 5), third = of ({ gBrassChoir, gBrassCodex, gBrassLips }, 6);
                add ("Horn", first, -3, 0, a, 1, 100, 0.25f * std::sqrt (k));
                { auto& x = add ("Stack", second, -4, 0.004f, a * 1.4f, 1, 100, 0.3f * std::sqrt (k)); x.semis = 0; x.more = ", voices 3, detune " + num (std::round (dice.f (7, 14, 28))); }
                { auto& x = add ("Fifth", third, -8, 0.01f, a * 2, 1, 100, 0.3f); static const int up[3] = { 7, 12, 7 }; x.semis = up[dice.pick (8, 3)]; x.pan = dice.p (9, 0.5f) ? 22.0f : -22.0f; }
                { auto& x = add ("Sub", gSubSine, -8, 0, 0.012f, 1, 100, 0.3f); x.to = "effects"; x.semis = 0; }
                add ("Crack", mat (rCrack, 4), -3, 0, 0.001f, 0.2f * std::sqrt (k)).to = "effects";
                add ("Punch", mat (rPunch, 6), -2, 0.002f, 0.001f, 0.36f * k * jit (10));
                { auto& x = add ("Grind", mat (rMove, 7), -4, 0, a * 3, T * 1.2f, 55, 0.3f); x.pan = -find ("Fifth")->pan; x.semis = -5; x.to = "effects"; }
                { auto& x = add ("Clang", mat (rRing, 13), -5, 0.008f, 0.002f, 1.2f * k); x.ring = bySize (0.5f, 1, 1.5f, 2.2f); x.semis = dice.i (11, 2) * -5; x.to = "effects"; }
                lines.push_back (std::string (dice.pick (12, 2) == 0 ? "filter 1: Ladder low-pass 24, drive 6, " : "filter 1: OTA low-pass 24, drive 6, ") + "cutoff " + num (std::round (bySize (1500, 1050, 800, 620) * jit (13))) + ", reso " + num (std::round (dice.f (14, 8, 24))) + bus());
                lines.push_back ("env 2: attack " + num (a * dice.f (15, 2, 5)) + ", decay " + num (T * dice.f (16, 0.5f, 0.9f)) + ", sustain 35, release 0.3, curve 30");
                lines.push_back ("route env 2 > f1.cutoff to " + num (std::round (bySize (7000, 5600, 4600, 3800) * jit (17))));
                drive (bySize (8, 10, 11, 12), "Tube");
                reverb (1.1f, 0.9f);
                lines.push_back ("fx Compressor: threshold -20, ratio 3, attack 15, release 160, makeup 3");
                stage (bySize (10, 24, 36, 46), bySize (15, 26, 36, 44), bySize (6, 16, 30, 42), bySize (10, 18, 24, 28), bySize (30, 40, 52, 62));
                lines.push_back (gesture (T, "0:" + num (-std::round (dice.f (18, 1, 3))) + " 0.07:0 0.7:0 1:" + num (-std::round (dice.f (19, 1, 5))), "0:0.5 0.03:1 " + num (dice.f (20, 0.35f, 0.6f)) + ":0.78 0.82:0.7 1:0"));
                macro ("Weight", { subUp(), louder ("Punch", 4) });
                macro ("Bigger", { bigger ("Horn"), bigger ("Fifth"), bigger ("Punch"), bigger ("Clang") });
                macro ("Blare", { "env 2.sustain to 100", "f1.cutoff to 7000", "Drive.amount to " + num (std::round (driveAmount + 14)) });
                macro ("Grind", { louder ("Grind", 11), grit() });
                macro ("Choir", { louder ("Fifth", 9), "Fifth.semitone to " + std::to_string (reg (*find ("Fifth")).semitone == 0 ? 7 : reg (*find ("Fifth")).semitone == -5 ? 2 : -5) });
                macro ("Clang", { louder ("Clang", 10), louder ("Crack", 8), longer ("Clang", 2.6f), longer ("Crack", 4), louder ("Horn", -6) });
                macro ("Space", { space(), tailUp() });
                macro ("Muted", { "f1.cutoff to 160", "env 2.decay to 0.08" });
            }

            std::string write()
            {
                switch (spec.action) { case aSlam: slam(); break; case aBreak: breaking(); break; case aWhoosh: whoosh(); break; case aRise: rise(); break; case aDrop: drop(); break; case aMagic: magic(); break; case aCreature: creature(); break; default: braam(); break; }
                settle();
                static const char* const what[kActions] = { "something heavy lands", "something comes apart", "something passes you", "it builds and then it hits", "it hits and falls away", "a spell goes off", "something alive calls out", "a great horn blast" };
                std::string low (kMaterial[spec.material]), act (kAction[spec.action]), sz (kSize[size]); for (auto* s : { &low, &act, &sz }) for (auto& c : *s) c = (char) std::tolower ((unsigned char) c);
                std::string o = std::string (kSize[size]) + " " + kMaterial[spec.material] + " " + kAction[spec.action] + "\n";
                o += "Composed: " + std::string (what[spec.action]) + ", of " + low + ". Take " + std::to_string (spec.seed) + "; every layer is yours to change.\n";
                o += "composed, " + act + ", " + low + ", " + sz + "\n";
                const float gain = kMain[spec.action][spec.material][size]; const float main = clampf (gain, -40, 8), more = clampf (gain - 8, 0, 12);
                o += "main " + num (main) + (more > 0.05f ? " " + num (more) : std::string()) + "\n";
                for (const auto& x : layers) o += layerLine (x) + "\n";
                for (const auto* list : { &ties, &lines, &macros }) for (const auto& s : *list) o += s + "\n";
                return o;
            }
        };

        inline Spec sound (Spec s)
        {
            s.action = std::max (0, std::min (kActions - 1, s.action)); s.material = std::max (0, std::min (kMaterials - 1, s.material)); s.size = std::max (0, std::min (kSizes - 1, s.size)); return s;
        }
    }

    inline std::string text (const Spec& asked)
    {
        const Spec s = detail::sound (asked); detail::Writer w (s); return w.write();
    }
    inline std::unique_ptr<factory::Preset> make (const Spec& asked)
    {
        const Spec s = detail::sound (asked); const auto t = text (s); auto p = std::make_unique<factory::Preset>();
        static const int kind[kActions] = { 0, 0, 1, 8, 8, 5, 2, 0 };      // GRIMOIRE's types
        factory::Reader (*p, kind[s.action], t.c_str()); return p;
    }
}
