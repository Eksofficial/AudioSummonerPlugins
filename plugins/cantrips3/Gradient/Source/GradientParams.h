#pragma once

// Gradient parameter table and presets: two to five sounds in order of intensity become a set of loops that blend without beating or dips.

#include "SkParams.h"
#include <vector>

namespace grd
{
    constexpr int kLayers = 5;

    enum ParamIndex
    {
        pIntensity,    // where you are on the ladder (presets leave it alone)
        // ---- live: heard at once ----
        pRise,         // extra pitch from the bottom to the top
        pSwell,        // how much louder the top is than the bottom
        pEven,         // how far the layers' own levels are replaced by the swell
        pOverlap,      // how much of the way between two steps is a crossfade
        pLaw,          // the crossfade's shape
        pInertia,      // how slowly it follows the Intensity
        pSweep,        // an automatic sweep, 0 = off
        pFollow,       // play with the transport
        pBefore,       // the raw files, crossfaded, to compare
        pOutput,
        // ---- built in the background (not automatable) ----
        pMode,         // what happens to the pitch
        pMatchTo,      // which layer's pitch, in Match
        pBody,         // keep the timbre when a layer is moved to another pitch
        pSteps,        // steps made between two layers
        pLock,         // line up every harmonic's phase
        pBrighten,     // dark at the bottom, bright at the top
        pGrit,         // distortion that grows with the intensity
        pDrift,        // a slow wander of the pitch, the same in every loop
        pLength,       // loop length in seconds
        pJoin,         // the crossfade inside each loop
        pSweepFile,    // add a sweep to the export
        // ---- the layers (presets leave them alone) ----
        pLevel1, pLevel2, pLevel3, pLevel4, pLevel5,
        pRead1, pRead2, pRead3, pRead4, pRead5,
        pMute1, pMute2, pMute3, pMute4, pMute5,
        kNumParams
    };

    enum Command { cmdNone = 0, cmdPlay = 1 };
    enum Event { evArm = 1 };                    // a = the layer to record into
    enum Mode { modeGlide = 0, modeMatch, modeKeep, kNumModes };
    enum Law { lawAuto = 0, lawPower, lawLinear, kNumLaws };
    enum Read { readAuto = 0, readUp, readDown, readNoise, kNumReads };

    inline const char* const kModeNames[kNumModes] = { "Glide", "Match", "Keep" };
    inline const char* const kLawNames[kNumLaws] = { "Measured", "Equal power", "Linear" };
    inline const char* const kReadNames[kNumReads] = { "Auto", "Octave up", "Octave down", "No pitch" };
    inline const char* const kLayerNames[kLayers] = { "Layer 1", "Layer 2", "Layer 3", "Layer 4", "Layer 5" };

    inline sk::ParamInfo built (sk::ParamInfo p) { p.automatable = false; return p; }   // a rebuild takes a moment: not for automation

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("intensity", "Intensity",   0.0f, 100.0f, 0.1f, 50.0f, 1, "%"),
        sk::cont ("rise",      "Pitch Rise", -24.0f, 24.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont ("swell",     "Swell",       0.0f, 30.0f, 0.1f, 9.0f, 1, "dB"),
        sk::cont ("even",      "Even Out",    0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("overlap",   "Overlap",     5.0f, 100.0f, 1.0f, 85.0f, 0, "%"),
        sk::choice ("law",     "Fade Law", kLawNames, lawAuto),
        sk::cont ("inertia",   "Inertia",     0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont ("sweep",     "Auto Sweep",  0.0f, 60.0f, 0.5f, 0.0f, 1, "s"),
        sk::toggle ("follow",  "Play With Transport", true),
        sk::toggle ("before",  "Before", false),
        sk::cont ("output",    "Output",    -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        built (sk::choice ("mode",    "Pitch", kModeNames, modeGlide)),
        built (sk::choice ("matchto", "Match To", kLayerNames, 0)),
        built (sk::cont ("body",      "Keep Body",  0.0f, 100.0f, 1.0f, 100.0f, 0, "%")),
        built (sk::cont ("steps",     "New Steps",  0.0f, 3.0f, 1.0f, 1.0f, 0, "")),
        built (sk::toggle ("lock",    "Phase Lock", true)),
        built (sk::cont ("brighten",  "Brighten",   0.0f, 100.0f, 1.0f, 20.0f, 0, "%")),
        built (sk::cont ("grit",      "Grit",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%")),
        built (sk::cont ("drift",     "Drift",      0.0f, 100.0f, 1.0f, 10.0f, 0, "%")),
        built (sk::cont ("length",    "Loop Length", 1.0f, 8.0f, 0.5f, 4.0f, 1, "s")),
        built (sk::cont ("join",      "Loop Join",  2.0f, 50.0f, 1.0f, 20.0f, 0, "%")),
        built (sk::toggle ("sweepfile", "Export A Sweep", true)),
        sk::cont ("level1", "Layer 1 Level", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("level2", "Layer 2 Level", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("level3", "Layer 3 Level", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("level4", "Layer 4 Level", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("level5", "Layer 5 Level", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        built (sk::choice ("read1", "Layer 1 Pitch", kReadNames, readAuto)),
        built (sk::choice ("read2", "Layer 2 Pitch", kReadNames, readAuto)),
        built (sk::choice ("read3", "Layer 3 Pitch", kReadNames, readAuto)),
        built (sk::choice ("read4", "Layer 4 Pitch", kReadNames, readAuto)),
        built (sk::choice ("read5", "Layer 5 Pitch", kReadNames, readAuto)),
        built (sk::toggle ("mute1", "Layer 1 Mute", false)),
        built (sk::toggle ("mute2", "Layer 2 Mute", false)),
        built (sk::toggle ("mute3", "Layer 3 Mute", false)),
        built (sk::toggle ("mute4", "Layer 4 Mute", false)),
        built (sk::toggle ("mute5", "Layer 5 Mute", false)),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Gradient",         {} },
            { "Engine",           { { pMode, modeGlide }, { pSteps, 1 }, { pSwell, 8 }, { pOverlap, 80 }, { pInertia, 45 }, { pBrighten, 15 }, { pGrit, 15 }, { pDrift, 15 }, { pLength, 4 } } },
            { "Small to Big Fire", { { pMode, modeKeep }, { pSteps, 2 }, { pSwell, 14 }, { pOverlap, 100 }, { pInertia, 35 }, { pBrighten, 30 }, { pDrift, 0 }, { pLength, 8 }, { pJoin, 30 } } },
            { "Wind",             { { pMode, modeKeep }, { pSteps, 2 }, { pSwell, 16 }, { pRise, 5 }, { pOverlap, 100 }, { pInertia, 60 }, { pBrighten, 45 }, { pDrift, 30 }, { pLength, 8 }, { pJoin, 40 } } },
            { "Magic Charge",     { { pMode, modeMatch }, { pSteps, 3 }, { pSwell, 10 }, { pRise, 12 }, { pOverlap, 100 }, { pInertia, 15 }, { pBrighten, 60 }, { pGrit, 25 }, { pDrift, 25 }, { pLength, 2 }, { pSweep, 6 } } },
            { "Crowd",            { { pMode, modeKeep }, { pSteps, 1 }, { pSwell, 18 }, { pEven, 80 }, { pOverlap, 90 }, { pInertia, 40 }, { pBrighten, 25 }, { pDrift, 0 }, { pLength, 8 }, { pJoin, 40 } } },
            { "Machine",          { { pMode, modeMatch }, { pSteps, 1 }, { pSwell, 6 }, { pOverlap, 60 }, { pInertia, 25 }, { pBrighten, 25 }, { pGrit, 35 }, { pDrift, 5 }, { pLength, 2 } } },
            { "Spin Up",          { { pMode, modeGlide }, { pSteps, 2 }, { pSwell, 12 }, { pRise, 12 }, { pOverlap, 100 }, { pInertia, 75 }, { pBrighten, 30 }, { pDrift, 5 }, { pLength, 3 } } },
            { "Overheat",         { { pMode, modeMatch }, { pSteps, 2 }, { pSwell, 9 }, { pRise, 3 }, { pOverlap, 100 }, { pInertia, 30 }, { pBrighten, 70 }, { pGrit, 85 }, { pDrift, 45 }, { pLength, 4 } } },
            { "Rain and Water",   { { pMode, modeKeep }, { pSteps, 1 }, { pSwell, 15 }, { pOverlap, 100 }, { pInertia, 50 }, { pBrighten, 10 }, { pDrift, 0 }, { pLength, 6 }, { pJoin, 45 } } },
            { "One Sound, a Ladder", { { pMode, modeMatch }, { pSteps, 3 }, { pSwell, 15 }, { pRise, 7 }, { pOverlap, 100 }, { pInertia, 25 }, { pBrighten, 85 }, { pGrit, 55 }, { pDrift, 15 }, { pLength, 3 } } },
            { "Clean Splice",     { { pMode, modeKeep }, { pSteps, 0 }, { pSwell, 0 }, { pEven, 0 }, { pOverlap, 60 }, { pInertia, 5 }, { pBrighten, 0 }, { pDrift, 0 }, { pLength, 4 }, { pJoin, 10 } } },
            { "Low Memory",       { { pMode, modeGlide }, { pSteps, 0 }, { pSwell, 9 }, { pOverlap, 100 }, { pInertia, 30 }, { pBrighten, 20 }, { pDrift, 10 }, { pLength, 1 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pIntensity: return "Where you are on the ladder, from the lowest layer to the highest. Automate it, or drag on the screen. This is the control your game will drive.";
            case pRise:      return "Extra pitch from the bottom to the top of the ladder, for every layer together. It is written in the pitch curve of the export.";
            case pSwell:     return "How much louder the top of the ladder is than the bottom.";
            case pEven:      return "At 100 the Swell alone sets the loudness. At 0 every layer keeps the level it was recorded at.";
            case pOverlap:   return "How much of the way between two steps is a crossfade. Low values leave each step alone for longer.";
            case pLaw:       return "The shape of the crossfades. Measured picks it for each pair from how alike the two loops are, so the level does not dip or bulge.";
            case pInertia:   return "How slowly the sound follows the Intensity, like the weight of a flywheel.";
            case pSweep:     return "Moves the Intensity from the bottom to the top and back by itself, in this many seconds. At 0 it is off.";
            case pFollow:    return "On: it plays while your DAW plays. Off: only PLAY starts it.";
            case pBefore:    return "Compare: your files as they are, looped end to end and crossfaded with equal power, at a matched level.";
            case pOutput:    return "Output level. The exported loops have it too.";
            case pMode:      return "Glide: every loop is stored at one pitch, and one pitch curve carries them all from the lowest layer's pitch to the highest, like an engine's revs. Match: every layer is moved to one layer's pitch. Keep: every layer stays at its own pitch.";
            case pMatchTo:   return "In Match: the layer whose pitch the others take.";
            case pBody:      return "In Match and Keep: keeps a layer's colour when its pitch is moved, so it does not turn dull or small.";
            case pSteps:     return "Makes this many new loops between every two layers: their colour and their partials are moved part of the way, not just mixed.";
            case pLock:      return "Lines up the phase of every harmonic between the loops, so nothing cancels in a crossfade.";
            case pBrighten:  return "Darkens the low steps and opens the high ones.";
            case pGrit:      return "Distortion that grows up the ladder: none at the bottom, all of it at the top.";
            case pDrift:     return "A slow wander of the pitch, exactly the same in every loop, so they stay locked together.";
            case pLength:    return "The length of every loop. They are all exactly this long, to the sample.";
            case pJoin:      return "How much of each loop is used to join its end to its start.";
            case pSweepFile: return "Adds one file to the export that goes from the bottom to the top and back.";
            default: break;
        }
        if (i >= pLevel1 && i <= pLevel5) return "This layer's level, on top of the loudness curve.";
        if (i >= pRead1 && i <= pRead5) return "How its pitch is read. Use Octave up or down if the reading on its tile is wrong by an octave, No pitch for noise.";
        if (i >= pMute1 && i <= pMute5) return "Leaves this layer out: the ladder closes the gap with the layers around it.";
        return "";
    }
}
