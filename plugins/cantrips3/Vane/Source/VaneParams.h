#pragma once

// Vane parameter table and presets: a surround filter. One of Conflagration's Filters (OTA, Ladder, Comb, Formant; LP, HP, BP, Notch) on every channel
// of the track, each with its own cutoff: set by hand for each speaker, by Front/Back and Left/Right, or by Orbit (a bright spot that travels round the room).

#include "SkParams.h"
#include <vector>

namespace vne
{
    inline const char* const kKindNames[4] = { "OTA", "Ladder", "Comb", "Formant" };
    inline const char* const kModeNames[4] = { "LP", "HP", "BP", "Notch" };
    inline const char* const kDivNames[4]  = { "1 Bar", "2 Bars", "4 Bars", "8 Bars" };
    inline constexpr double kDivBeats[4]   = { 4.0, 8.0, 16.0, 32.0 };
    inline const char* const kSpeaker[8]   = { "Left", "Right", "Centre", "LFE", "Surr L", "Surr R", "Rear L", "Rear R" };

    enum ParamIndex
    {
        pKind, pMode, pCut, pReso, pDrive, pPhase,
        pFrontBack, pLeftRight, pOrbit, pRate, pSync, pDiv, pLfe,
        pS0, pS1, pS2, pS3, pS4, pS5, pS6, pS7,
        pMix, pOutput, pCeiling,
        kNumParams
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("kind",      "Filter",        kKindNames, 0),
        sk::choice ("mode",      "Mode",          kModeNames, 0),
        sk::cont   ("cut",       "Cutoff",        80.0f, 20000.0f, 1.0f, 1200.0f, 0, "Hz", 1000.0f),
        sk::cont   ("reso",      "Reso",          0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("drive",     "Drive",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("phase",     "Phase",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("frontback", "Front / Back",  -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("leftright", "Left / Right",  -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("orbit",     "Orbit",         0.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("rate",      "Orbit Rate",    1.0f, 240.0f, 0.5f, 12.0f, 1, "rpm", 30.0f),
        sk::toggle ("sync",      "Orbit Sync",    false),
        sk::choice ("div",       "One Turn",      kDivNames, 2),
        sk::toggle ("lfe",       "Filter the LFE", false),
        sk::cont   ("s0",        "Left",          -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("s1",        "Right",         -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("s2",        "Centre",        -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("s3",        "LFE",           -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("s4",        "Surround L",    -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("s5",        "Surround R",    -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("s6",        "Rear L",        -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("s7",        "Rear R",        -4.0f, 4.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont   ("mix",       "Mix",           0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",    "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",   "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Vane",              { { pCut, 1800 }, { pReso, 25 } } },
            { "Dark Behind You",   { { pCut, 5000 }, { pReso, 15 }, { pFrontBack, -2.5f } } },
            { "Air Absorption",    { { pCut, 9000 }, { pReso, 10 }, { pFrontBack, -3.2f }, { pLeftRight, 0 } } },
            { "Muffled Next Door", { { pMode, 0 }, { pCut, 700 }, { pReso, 10 }, { pFrontBack, -1.0f }, { pDrive, 0 } } },
            { "Tilted Left",       { { pCut, 2400 }, { pReso, 30 }, { pLeftRight, -2.0f } } },
            { "Orbit Sweep",       { { pCut, 1500 }, { pReso, 45 }, { pOrbit, 2.5f }, { pRate, 14 } } },
            { "Slow Orbit Pad",    { { pCut, 2200 }, { pReso, 30 }, { pOrbit, 2.0f }, { pSync, 1 }, { pDiv, 3 } } },
            { "Whirlwind",         { { pKind, 1 }, { pMode, 2 }, { pCut, 1100 }, { pReso, 60 }, { pOrbit, 3.5f }, { pRate, 60 }, { pDrive, 20 } } },
            { "Ladder Squeeze",    { { pKind, 1 }, { pCut, 900 }, { pReso, 55 }, { pDrive, 25 }, { pFrontBack, -1.5f } } },
            { "High Pass Rear",    { { pMode, 1 }, { pCut, 250 }, { pReso, 20 }, { pFrontBack, 2.0f } } },
            { "Telephone Behind",  { { pMode, 2 }, { pCut, 1400 }, { pReso, 35 }, { pFrontBack, 1.0f }, { pS4, 0.5f }, { pS5, 0.5f }, { pS6, 1.0f }, { pS7, 1.0f } } },
            { "Comb Room",         { { pKind, 2 }, { pMode, 0 }, { pCut, 220 }, { pReso, 55 }, { pFrontBack, 1.0f }, { pLeftRight, 0.5f }, { pMix, 60 } } },
            { "Metal Pipes",       { { pKind, 2 }, { pMode, 2 }, { pCut, 440 }, { pReso, 70 }, { pOrbit, 1.2f }, { pRate, 8 }, { pMix, 55 } } },
            { "Odd Harmonic Hall", { { pKind, 2 }, { pMode, 1 }, { pCut, 160 }, { pReso, 60 }, { pFrontBack, 2.0f }, { pMix, 50 } } },
            { "Notch Circle",      { { pKind, 2 }, { pMode, 3 }, { pCut, 600 }, { pReso, 80 }, { pOrbit, 1.8f }, { pRate, 20 } } },
            { "Choir Around You",  { { pKind, 3 }, { pCut, 1000 }, { pReso, 55 }, { pFrontBack, 1.2f }, { pLeftRight, 1.0f }, { pMix, 85 } } },
            { "Vowel Orbit",       { { pKind, 3 }, { pMode, 1 }, { pCut, 1000 }, { pReso, 50 }, { pOrbit, 1.6f }, { pRate, 10 }, { pMix, 90 } } },
            { "Singing Corners",   { { pKind, 3 }, { pMode, 2 }, { pCut, 900 }, { pReso, 65 }, { pS0, -1 }, { pS1, 1 }, { pS4, 1.5f }, { pS5, -1.5f }, { pS6, 0 }, { pS7, 2 } } },
            { "Phased Sweep",      { { pKind, 0 }, { pCut, 1300 }, { pReso, 55 }, { pPhase, 80 }, { pOrbit, 2.2f }, { pRate, 18 } } },
            { "Underwater Room",   { { pCut, 600 }, { pReso, 40 }, { pFrontBack, -1.0f }, { pOrbit, 0.8f }, { pRate, 5 }, { pDrive, 10 } } },
            { "Opening Door",      { { pCut, 3500 }, { pReso, 20 }, { pS0, -2.5f }, { pS4, -2.5f }, { pS6, -2.5f } } },
            { "Heard Through Wall", { { pCut, 450 }, { pReso, 12 }, { pFrontBack, 0.5f }, { pLeftRight, 1.5f } } },
            { "Bright Front, Dull Back", { { pCut, 7000 }, { pReso, 20 }, { pFrontBack, -3.0f }, { pS2, 0.5f } } },
            { "Filtered LFE",      { { pCut, 140 }, { pReso, 25 }, { pLfe, 1 }, { pS3, 0 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pKind:      return "The kind of filter, as in Conflagration's Filter. OTA: a 12 dB state-variable. Ladder: a 24 dB ladder with a warm bite. Comb: a delay tuned to the cutoff (rings or notches at its harmonics). Formant: three vowel resonances, so the cutoff sweeps A, E, I, O, U.";
            case pMode:      return "LP lets the lows through, HP the highs, BP a band, Notch cuts a band. In Comb it chooses the feedback (LP: every harmonic, HP: odd harmonics, BP: a damped ring, Notch: notches). In Formant it chooses the voice (Bass, Tenor, Alto, Soprano).";
            case pCut:       return "The cutoff of the whole room, in Hz. Each speaker moves it by its own offset (the dots on the room screen, Front / Back, Left / Right and Orbit).";
            case pReso:      return "How much the filter rings at its cutoff.";
            case pDrive:     return "Saturation before the filter.";
            case pPhase:     return "Four all-pass stages at the cutoff mixed back in: notches that sweep with it.";
            case pFrontBack: return "How much brighter the rear speakers are than the front, in octaves. Negative darkens what is behind you, as air does: -2 puts the rears two octaves lower.";
            case pLeftRight: return "How much brighter the right side is than the left, in octaves. Negative is darker on the right.";
            case pOrbit:     return "A bright spot that travels round the room: speakers it passes open up by this many octaves, the ones opposite close by as much. 0 is off.";
            case pRate:      return "How fast the Orbit turns, in turns per minute. Not used while Orbit Sync is on.";
            case pSync:      return "The Orbit turns with the song's tempo (One Turn sets the length).";
            case pDiv:       return "Only used with Orbit Sync on: the length of one turn of the room.";
            case pLfe:       return "Also filter the LFE channel. Off leaves the low-frequency channel untouched.";
            case pS0: case pS1: case pS2: case pS3: case pS4: case pS5: case pS6: case pS7:
                             return "This speaker's own cutoff offset, in octaves, on top of everything else. Drag its dot on the room screen, or turn this dial.";
            case pMix:       return "Dry to filtered, on every channel.";
            case pOutput:    return "Output level.";
            case pCeiling:   return "Maximum output level (look-ahead limiter, on every pair of channels).";
            default:         return "";
        }
    }
}
