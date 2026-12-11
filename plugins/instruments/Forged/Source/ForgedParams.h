#pragma once

// Forged parameter table, presets and help. The master section (the Hall, the Texture, the finishing chain) is
// made of parameters, so hosts can automate it; the sixteen pads and their layers are engine state of their own
// (ForgedDsp.h: saved with the session, edited in the window, kept when a preset changes).

#include "SkParams.h"

namespace fgd
{
    enum ParamIndex
    {
        // the Hall
        pReverb, pSize, pPre,
        // the Texture: drive into a short, modulated, shared-feedback delay pair
        pTexMix, pTexDrive, pTexTime, pTexFb, pTexMotion, pTexTone,
        // the finishing chain
        pSmash, pGlue, pDrive, pWidth, pCut, pGrit, pVelocity, pVolume,
        kNumParams
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("reverb",  "Hall",           0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("size",    "Hall Size",      0.0f, 100.0f, 1.0f, 65.0f, 0, "%"),
        sk::cont ("pre",     "Hall Pre-delay", 0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),

        sk::cont ("tmix",    "Texture",        0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("tdrive",  "Texture Drive",  0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("ttime",   "Texture Time",   0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("tfb",     "Texture Feedback", 0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont ("tmotion", "Texture Motion", 0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("ttone",   "Texture Tone",   0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),

        sk::cont ("smash",   "Smash",          0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("glue",    "Punch",          0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("drive",   "Drive",          0.0f, 100.0f, 1.0f, 12.0f, 0, "%"),
        sk::cont ("width",   "Width",          0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("cut",     "Low Cut",        0.0f, 100.0f, 1.0f, 12.0f, 0, "%"),
        sk::cont ("grit",    "Layer Grit",     0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("vel",     "Velocity",       0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont ("volume",  "Volume",         0.0f, 150.0f, 1.0f, 85.0f, 0, "%"),
    };

    // Presets change the master section only: the pads are yours (Restore pads in the window brings back the factory ones).
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Forge",              {} },
            { "Dry and close",      { { pReverb, 8 }, { pTexMix, 10 }, { pSmash, 20 }, { pGlue, 30 }, { pDrive, 5 }, { pWidth, 40 } } },
            { "Trailer",            { { pReverb, 45 }, { pSize, 85 }, { pTexMix, 40 }, { pTexDrive, 65 }, { pSmash, 60 }, { pGlue, 60 }, { pDrive, 20 }, { pWidth, 80 } } },
            { "Lyra texture",       { { pReverb, 20 }, { pTexMix, 70 }, { pTexDrive, 75 }, { pTexTime, 25 }, { pTexFb, 75 }, { pTexMotion, 60 }, { pTexTone, 45 }, { pDrive, 5 } } },
            { "Clean",              { { pTexMix, 0 }, { pSmash, 0 }, { pGlue, 0 }, { pDrive, 0 }, { pGrit, 0 } } },
            { "Cathedral",          { { pReverb, 70 }, { pSize, 95 }, { pPre, 45 }, { pTexMix, 20 }, { pSmash, 25 }, { pWidth, 90 } } },
            { "Iron and rust",      { { pTexMix, 50 }, { pTexDrive, 90 }, { pTexTime, 55 }, { pTexFb, 60 }, { pTexTone, 30 }, { pGrit, 170 }, { pDrive, 25 } } },
            { "Shimmering metal",   { { pTexMix, 55 }, { pTexDrive, 30 }, { pTexTime, 12 }, { pTexFb, 85 }, { pTexMotion, 20 }, { pTexTone, 85 }, { pReverb, 40 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pReverb:   return "How much of the Hall, a large eight-line reverb spread over every speaker. Each layer has its own Send to it.";
            case pSize:     return "How big the Hall is and how long it rings.";
            case pPre:      return "How long before the Hall answers, up to about a tenth of a second.";
            case pTexMix:   return "How much of the Texture: the sound driven into a short, moving, metallic delay pair that shares one feedback loop. It adds weight and grain without distorting the dry hit.";
            case pTexDrive: return "How hard the sound is driven into the Texture. The dry hit stays clean.";
            case pTexTime:  return "The length of the two Texture delays, from a few milliseconds (a metallic ring) to about ninety (a dense slap).";
            case pTexFb:    return "How much the Texture feeds back on itself, up to a ringing drone that saturates rather than runs away.";
            case pTexMotion:return "How much the Texture's delay times move, with an LFO and with the sound itself.";
            case pTexTone:  return "How dark or bright the Texture's feedback loop is.";
            case pSmash:    return "A three-band compressor that brings up the tails and the room.";
            case pGlue:     return "Punch: a slow-attack compressor that lets the front of each hit through.";
            case pDrive:    return "Soft saturation on the whole mix.";
            case pWidth:    return "How wide the front pair is: 0 is mono, 100 is wide.";
            case pCut:      return "A high-pass on the output, from 12 Hz up to about 190 Hz.";
            case pGrit:     return "Scales every layer's own Grit at once. 100 is as the pads set it.";
            case pVelocity: return "How much MIDI velocity changes the hit: 0 plays every note at full force.";
            case pVolume:   return "The output level, into a look-ahead limiter that keeps the peaks under -0.5 dBFS.";
            default:        return "";
        }
    }
}
