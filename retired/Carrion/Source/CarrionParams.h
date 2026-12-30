#pragma once

// Carrion parameter table, presets and help. The master section is made of parameters, so hosts can automate it;
// the sixteen pads and their layers are engine state of their own (CarrionDsp.h: saved with the session, edited in
// the window, kept when a preset changes, saved and loaded as .carrion files).

#include "SkParams.h"

namespace crn
{
    enum ParamIndex { pHall, pHallSize, pDrive, pTone, pCut, pWidth, pVelocity, pVolume, pHeft, pSmash, pPunch, kNumParams };   // 0.6.0 adds the last three

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("hall",     "Hall",      0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont ("hallsize", "Hall Size", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("drive",    "Drive",     0.0f, 100.0f, 1.0f, 10.0f, 0, "%"),
        sk::cont ("tone",     "Tone",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("cut",      "Low Cut",   0.0f, 100.0f, 1.0f, 10.0f, 0, "%"),
        sk::cont ("width",    "Width",     0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("vel",      "Velocity",  0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont ("volume",   "Volume",    0.0f, 150.0f, 1.0f, 85.0f, 0, "%"),
        sk::cont ("heft",     "Heft",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("smash",    "Smash",     0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("punch",    "Punch",     0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
    };

    // Presets change the master section only: the pads are yours (Restore all pads in the window brings back the factory ones).
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Lair",            {} },
            { "Dry and close",   { { pHeft, 35 }, { pSmash, 45 }, { pPunch, 40 }, { pHall, 5 }, { pHallSize, 20 }, { pDrive, 5 }, { pWidth, 45 } } },   // Drive 0 left the Bone Snap crack 17 dB over the limiter: 10 dB quieter than at Drive 5
            { "Cavern",          { { pHeft, 60 }, { pSmash, 35 }, { pHall, 55 }, { pHallSize, 85 }, { pTone, 42 }, { pWidth, 80 } } },
            { "Open sky",        { { pHeft, 30 }, { pPunch, 25 }, { pHall, 12 }, { pHallSize, 60 }, { pTone, 56 }, { pCut, 18 }, { pWidth, 85 } } },
            { "Crypt",           { { pHeft, 55 }, { pSmash, 40 }, { pHall, 40 }, { pHallSize, 55 }, { pTone, 38 }, { pDrive, 15 } } },
            { "Heavy and dark",  { { pHeft, 85 }, { pSmash, 45 }, { pPunch, 50 }, { pDrive, 35 }, { pTone, 30 }, { pCut, 4 }, { pHall, 20 } } },
            { "Bright and near", { { pHeft, 25 }, { pSmash, 35 }, { pPunch, 45 }, { pHall, 10 }, { pTone, 68 }, { pCut, 22 }, { pWidth, 50 } } },
            { "Game ready",      { { pHeft, 55 }, { pSmash, 40 }, { pPunch, 45 }, { pHall, 0 }, { pDrive, 5 }, { pCut, 15 }, { pWidth, 40 }, { pVolume, 95 } } },
            { "Colossus",        { { pHeft, 95 }, { pSmash, 50 }, { pPunch, 60 }, { pHall, 35 }, { pHallSize, 75 }, { pTone, 40 }, { pDrive, 18 }, { pWidth, 80 } } },
            { "In your face",    { { pHeft, 70 }, { pSmash, 70 }, { pPunch, 70 }, { pHall, 8 }, { pHallSize, 25 }, { pDrive, 12 }, { pWidth, 50 } } },
            { "Light and airy",  { { pHeft, 10 }, { pSmash, 15 }, { pPunch, 20 }, { pHall, 30 }, { pTone, 60 }, { pCut, 25 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pHall:     return "How much of the Hall, a short eight-line reverb spread over every speaker. Far layers send more to it.";
            case pHallSize: return "How big the Hall is and how long it rings, from a small stone room to a cavern of about two and a half seconds.";
            case pDrive:    return "Soft saturation on the whole mix, for weight.";
            case pTone:     return "Tilts the whole sound darker (below 50) or brighter (above 50), by up to 6 dB.";
            case pCut:      return "A high-pass on the output, from 10 Hz up to about 200 Hz.";
            case pWidth:    return "How wide the front pair is: 0 is mono, 100 is wide.";
            case pVelocity: return "How much MIDI velocity changes each pad: 0 plays every note at full force.";
            case pVolume:   return "The output level, into a true-peak limiter that keeps the peaks under -1 dBTP.";
            case pHeft:   return "Heft: the creature's weight under the sound (the master's, for every pad; a layer's own Weight is its mass): a sub an octave below its own low end, and two low chest resonances that its weight rings. More is a bigger animal.";
            case pSmash:    return "A three-band compressor that brings up the tails, the breath and the room, so the sound is dense and close.";
            case pPunch:    return "A slow-attack compressor that lets the front of each hit, step or wingbeat through, then holds the body up.";
            default:        return "";
        }
    }
}
