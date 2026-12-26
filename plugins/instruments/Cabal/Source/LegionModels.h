#pragma once

// Cabal, Legion: the menu of its 48 models. Option 0 of the engine is the index here; the order is fixed for good once released.

namespace cnc
{
    constexpr int kModels = 48, kModelGroups = 9, kFirstOrganic = 41;
    enum ModelFlag { mfOwnEnd = 1,        // it has its own envelope: every note, and every Strike, hits it again
                     mfDrone = 2,         // it sounds by itself, without a trigger
                     mfFm = 4,            // it takes tie FM inside, sample by sample
                     mfExcite = 8,        // it takes tie Excite inside
                     mfPitched = 16,      // it plays the note
                     mfOneOut = 32,       // it has no second output of its own: Blend brings in a folded copy
                     mfDeaf = 64,       // it knows no hard and soft hits, so the engine makes them
                     mfOnePath = 128 };   // it sounds slightly different while FM comes in, so it always gets FM, of nothing when there is none
    struct LegionModel { const char* name; const char* dial[3]; int flags; float gain, auxGain, slope; };   // dial: what Colour, Timbre and Morph do in this model; slope: dB an octave, about C4
    struct LegionGroup { int first; const char* name; };
    inline constexpr LegionGroup kModelGroup[kModelGroups] = { { 0, "Tonal" }, { 10, "Noise" }, { 15, "Physical" }, { 22, "Drums" }, { 28, "Voice" }, { 33, "Digital" }, { 40, "Physical" }, { 41, "Forged" }, { 45, "Gurdy" } };   // models added later follow at the end, under their group's name again
    inline constexpr int modelGroup (int m) { return m >= 45 ? 8 : m >= 41 ? 7 : m >= 40 ? 2 : m >= 33 ? 5 : m >= 28 ? 4 : m >= 22 ? 3 : m >= 15 ? 2 : m >= 10 ? 1 : 0; }   // 0 Tonal .. 5 Digital, 7 Forged, 8 Gurdy (6 is Water rods' second "Physical" head)

    inline constexpr LegionModel kModel[kModels] = {
        { "Two shapes",     { "Detune",    "Square",     "Saw"       }, mfFm | mfPitched | mfOnePath, 0.294f, 0.292f, 0 },
        { "Filtered saw",   { "Resonance", "Cutoff",     "Wave"      }, mfFm | mfPitched, 0.483f, 0.611f, 0 },
        { "Folded sine",    { "Curve",     "Fold",       "Lean"      }, mfFm | mfPitched, 0.291f, 0.265f, 0 },
        { "Two-tone FM",    { "Ratio",     "Depth",      "Feedback"  }, mfFm | mfPitched, 0.235f, 0.214f, 0 },
        { "Harmonics",      { "Bumps",     "Harmonic",   "Width"     }, mfFm | mfPitched, 0.336f, 0.29f, 1.52f },
        { "Wave map",       { "Bank",      "Row",        "Column"    }, mfFm | mfPitched, 0.157f, 0.157f, 0 },
        { "Chords",         { "Chord",     "Inversion",  "Wave"      }, mfFm | mfPitched | mfDrone | mfOnePath, 0.242f, 0.275f, 0 },
        { "String machine", { "Chord",     "Filter",     "Registers" }, mfFm | mfPitched, 0.503f, 0.514f, 0 },
        { "Saw crowd",      { "Scatter",   "Density",    "Overlap"   }, mfFm | mfPitched | mfDrone | mfOnePath, 0.465f, 0.436f, 0 },
        { "Comb saw",       { "Resonance", "Comb pitch", "Source"    }, mfFm | mfPitched | mfOnePath, 0.2f, 0.309f, 0 },

        { "Tuned noise",    { "Filter",    "Clock",      "Resonance" }, mfDrone, 0.117f, 0.0805f, 5.48f },
        { "Sparks",         { "Scatter",   "Density",    "Filter"    }, mfDrone, 0.0941f, 0.0419f, -3.29f },
        { "Droplets",       { "Scatter",   "Density",    "Chord"     }, 0, 0.508f, 0.253f, 1.08f },
        { "Falling grains", { "Scatter",   "Grains",     "Direction" }, mfFm | mfOneOut, 0.501f, 0.501f, 0 },
        { "Wandering wave", { "Points",    "Height walk","Time walk" }, mfFm | mfPitched, 0.281f, 0.321f, 0 },

        { "Plucked string", { "Stiffness", "Brightness", "Damping"   }, mfOwnEnd | mfExcite | mfPitched, 1.28f, 1.13f, -2.74f },
        { "Struck body",    { "Material",  "Brightness", "Damping"   }, mfOwnEnd | mfExcite | mfPitched, 0.136f, 0.564f, 0.855f },
        { "Brass",          { "Lip",       "Breath",     "Bell"      }, mfPitched, 0.694f, 0.669f, 0 },
        { "Scrap metal",    { "Object",    "Hardness",   "Damping"   }, mfOwnEnd | mfFm, 1.04f, 0.914f, 0 },
        { "Shakers",        { "Object",    "Shake",      "Decay"     }, mfOwnEnd | mfDeaf, 0.388f, 0.311f, 0 },
        { "Spring web",     { "Structure", "Path",       "Fold"      }, mfFm | mfPitched | mfDrone, 0.138f, 0.118f, 0 },
        { "Tower bell",     { "Detune",    "Ring",       "Brightness"}, mfOwnEnd | mfFm | mfPitched | mfDeaf, 0.402f, 0.739f, 0 },

        { "Bass drum",      { "Attack",    "Brightness", "Decay"     }, mfOwnEnd | mfPitched, 0.632f, 0.327f, 1.85f },
        { "Snare drum",     { "Noise",     "Shell",      "Decay"     }, mfOwnEnd, 0.237f, 0.333f, -1.83f },
        { "Hi-hat",         { "Noise",     "Brightness", "Decay"     }, mfOwnEnd | mfFm, 0.458f, 0.365f, 0 },
        { "Cymbal",         { "Colour",    "Tone",       "Spread"    }, mfFm | mfOneOut, 0.431f, 0.431f, 1.41f },
        { "Hand drum",      { "Skin",      "Hit",        "Damping"   }, mfOwnEnd | mfFm, 0.537f, 0.61f, 0 },
        { "Zaps",           { "Circuit",   "Dive",       "Tail"      }, mfOwnEnd | mfFm, 0.42f, 0.425f, 0 },

        { "Talker",         { "Model",     "Size",       "Sound"     }, mfFm | mfPitched, 0.479f, 0.332f, 1.47f },
        { "Grain vowel",    { "Ratio",     "Formant",    "Width"     }, mfFm | mfPitched, 0.335f, 0.226f, 1.63f },
        { "Buzz voice",     { "Formant 2", "Formant 1",  "Window"    }, mfFm | mfPitched | mfOneOut, 0.322f, 0.322f, 1.56f },
        { "Sung vowel",     { "Brightness","Vowel",      "Chorus"    }, mfFm | mfPitched, 0.648f, 1.3f, 0 },
        { "Pulse voice",    { "Formant",   "Pulse",      "Clusters"  }, mfFm | mfPitched, 0.41f, 0.527f, 0 },

        { "Six-tone FM",    { "Sound",     "Brightness", "Envelope"  }, mfOwnEnd | mfFm | mfPitched | mfOneOut, 0.438f, 0.438f, 0 },
        { "Bent phase",     { "Ratio",     "Bend",       "Lean"      }, mfFm | mfPitched, 0.217f, 0.246f, 0 },
        { "Landscape",      { "Land",      "Radius",     "Offset"    }, mfFm | mfPitched, 0.207f, 0.238f, 0 },
        { "Chip",           { "Chord",     "Inversion",  "Width"     }, mfFm | mfPitched | mfDrone, 0.234f, 0.246f, 0 },
        { "Byte music",     { "Term 1",    "Term 2",     "Formula"   }, mfFm, 0.231f, 0.38f, -4.76f },
        { "Toy keys",       { "Mangle",    "Crush",      "Clock"     }, mfFm | mfPitched, 0.247f, 0.246f, 0.907f },
        { "Loopback",       { "Ratio",     "Depth",      "Delay"     }, mfFm | mfPitched, 0.282f, 0.857f, 0 },

        { "Water rods",     { "Water",      "Bow",       "Rods"      }, mfOwnEnd | mfExcite | mfFm | mfPitched, 0.26f, 0.26f, 0 },     // our own: SpiritWaterRods.h

        // our own instruments' models (SpiritOrganic.h)
        { "Forged blow",    { "Material",   "Size",       "Ring"      }, mfOwnEnd | mfOneOut, 0.095f, 0.095f, 0 },
        { "Forged swing",   { "Weapon",     "Speed",      "Length"    }, mfOwnEnd | mfOneOut, 0.17f, 0.17f, 0 },
        { "War horns",      { "Section",    "Blow",       "Growl"     }, mfOwnEnd, 0.55f, 0.55f, 0 },
        { "Forged iron",    { "Kind",       "Tone",       "Tension"   }, mfOwnEnd, 0.68f, 0.68f, 0 },
        { "Hurdy-gurdy",    { "Brightness", "Body",       "Buzz"      }, mfPitched | mfOneOut, 0.6f, 0.6f, 0 },
        { "Shawm",          { "Brightness", "Nasal",      "Breath"    }, mfPitched | mfOneOut, 0.46f, 0.46f, 0 },
        { "Old lute",       { "Tone",       "Body",       "Sustain"   }, mfOwnEnd | mfPitched | mfOneOut, 0.36f, 0.36f, 0 },
    };
    // Our own models (40 on) have up to two controls more than the three above, stored as -50..50 in options 5 and 6, 0 = as it was
    inline const char* legionExtra (int m, int k)
    {
        static const char* const e[kModels - 40][2] = { { "Bowl", "Ring" }, { "Rattle", "Thump" }, { "Whistle", "Ring" }, { "Bell", "Players" }, { "Range", "Air" },
                                                        { "Rasp", nullptr }, { "Growl", nullptr }, { "Course", nullptr } };
        return m >= 40 && m < kModels && k >= 0 && k < 2 ? e[m - 40][k] : nullptr;
    }
    inline int modelIndex (float v) { return v > 0 ? v < kModels - 1 ? (int) (v + 0.5f) : kModels - 1 : 0; }
}
