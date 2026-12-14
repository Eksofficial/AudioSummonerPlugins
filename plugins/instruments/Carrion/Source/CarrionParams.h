#pragma once

// Carrion parameter table, presets and help. The master section is made of parameters, so hosts can automate it;
// the sixteen pads and their layers are engine state of their own (CarrionDsp.h: saved with the session, edited in
// the window, kept when a preset changes, saved and loaded as .carrion files).

#include "SkParams.h"

namespace crn
{
    enum ParamIndex { pHall, pHallSize, pDrive, pTone, pCut, pWidth, pVelocity, pVolume, kNumParams };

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
    };

    // Presets change the master section only: the pads are yours (Restore all pads in the window brings back the factory ones).
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Lair",            {} },
            { "Dry and close",   { { pHall, 5 }, { pHallSize, 20 }, { pDrive, 0 }, { pWidth, 45 }, { pTone, 52 }, { pCut, 14 }, { pVelocity, 75 } } },
            { "Cavern",          { { pHall, 55 }, { pHallSize, 85 }, { pTone, 42 }, { pWidth, 80 }, { pDrive, 12 }, { pCut, 8 }, { pVelocity, 60 }, { pVolume, 80 } } },
            { "Open sky",        { { pHall, 12 }, { pHallSize, 60 }, { pTone, 56 }, { pCut, 18 }, { pWidth, 85 }, { pDrive, 4 }, { pVelocity, 55 } } },
            { "Crypt",           { { pHall, 40 }, { pHallSize, 55 }, { pTone, 38 }, { pDrive, 15 }, { pCut, 6 }, { pWidth, 50 }, { pVelocity, 65 }, { pVolume, 80 } } },
            { "Heavy and dark",  { { pDrive, 35 }, { pTone, 30 }, { pCut, 4 }, { pHall, 20 }, { pHallSize, 50 }, { pWidth, 70 }, { pVelocity, 90 }, { pVolume, 80 } } },
            { "Bright and near", { { pHall, 10 }, { pTone, 68 }, { pCut, 22 }, { pWidth, 50 }, { pHallSize, 30 }, { pDrive, 5 }, { pVelocity, 60 } } },
            { "Game ready",      { { pHall, 0 }, { pDrive, 5 }, { pCut, 15 }, { pWidth, 40 }, { pVolume, 95 }, { pHallSize, 20 }, { pTone, 55 }, { pVelocity, 40 } } },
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
            default:        return "";
        }
    }
}
