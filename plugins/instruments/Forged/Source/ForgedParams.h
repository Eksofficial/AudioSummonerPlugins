#pragma once

// Forged parameter table, presets and help. The master section (the Hall, the Texture, the finishing chain) is
// made of parameters, so hosts can automate it; the sixteen pads and their layers are engine state of their own
// (ForgedDsp.h: saved with the session, edited in the window, kept when a preset changes). Each pad's Level is a
// parameter too (Pad 1 Level to Pad 16 Level), so a mix can ride each pad; presets leave those, "Notes 36 to 51 only"
// and "Fold to stereo" alone.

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
        // per pad, and two switches (presets leave these alone)
        pPad1, pPad16 = pPad1 + 15, pNotesOnly, pFold,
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
        sk::cont ("pad1",  "Pad 1 Level",  0.0f, 150.0f, 1.0f, 100.0f, 0, "%"), sk::cont ("pad2",  "Pad 2 Level",  0.0f, 150.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("pad3",  "Pad 3 Level",  0.0f, 150.0f, 1.0f, 100.0f, 0, "%"), sk::cont ("pad4",  "Pad 4 Level",  0.0f, 150.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("pad5",  "Pad 5 Level",  0.0f, 150.0f, 1.0f, 100.0f, 0, "%"), sk::cont ("pad6",  "Pad 6 Level",  0.0f, 150.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("pad7",  "Pad 7 Level",  0.0f, 150.0f, 1.0f, 100.0f, 0, "%"), sk::cont ("pad8",  "Pad 8 Level",  0.0f, 150.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("pad9",  "Pad 9 Level",  0.0f, 150.0f, 1.0f, 100.0f, 0, "%"), sk::cont ("pad10", "Pad 10 Level", 0.0f, 150.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("pad11", "Pad 11 Level", 0.0f, 150.0f, 1.0f, 100.0f, 0, "%"), sk::cont ("pad12", "Pad 12 Level", 0.0f, 150.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("pad13", "Pad 13 Level", 0.0f, 150.0f, 1.0f, 100.0f, 0, "%"), sk::cont ("pad14", "Pad 14 Level", 0.0f, 150.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("pad15", "Pad 15 Level", 0.0f, 150.0f, 1.0f, 100.0f, 0, "%"), sk::cont ("pad16", "Pad 16 Level", 0.0f, 150.0f, 1.0f, 100.0f, 0, "%"),
        sk::toggle ("notes1651", "Notes 36 to 51 only", false),
        sk::toggle ("fold", "Fold to stereo", false),
    };

    // Presets change the master section only: the pads are yours (Restore pads in the window brings back the factory ones).
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Forge",              {} },
            { "Dry and close",      { { pReverb, 8 }, { pTexMix, 10 }, { pSmash, 20 }, { pGlue, 30 }, { pDrive, 5 }, { pWidth, 40 }, { pSize, 20 }, { pPre, 0 }, { pTexDrive, 30 }, { pTexTime, 20 }, { pTexFb, 25 }, { pTexMotion, 15 }, { pTexTone, 60 }, { pCut, 18 }, { pGrit, 90 }, { pVelocity, 60 } } },
            { "Trailer",            { { pReverb, 45 }, { pSize, 85 }, { pTexMix, 40 }, { pTexDrive, 65 }, { pSmash, 60 }, { pGlue, 60 }, { pDrive, 20 }, { pWidth, 80 }, { pPre, 35 }, { pTexTime, 40 }, { pTexFb, 55 }, { pTexMotion, 45 }, { pTexTone, 50 }, { pCut, 22 }, { pGrit, 120 }, { pVelocity, 80 }, { pVolume, 80 } } },
            { "Lyra texture",       { { pReverb, 20 }, { pTexMix, 70 }, { pTexDrive, 75 }, { pTexTime, 25 }, { pTexFb, 75 }, { pTexMotion, 60 }, { pTexTone, 45 }, { pDrive, 5 }, { pSize, 55 }, { pPre, 30 }, { pSmash, 20 }, { pGlue, 30 }, { pWidth, 75 }, { pCut, 15 }, { pVelocity, 65 } } },
            { "Clean",              { { pTexMix, 0 }, { pSmash, 0 }, { pGlue, 0 }, { pDrive, 0 }, { pGrit, 0 }, { pReverb, 15 }, { pSize, 45 }, { pPre, 10 }, { pCut, 8 }, { pVelocity, 90 } } },
            { "Cathedral",          { { pReverb, 70 }, { pSize, 95 }, { pPre, 45 }, { pTexMix, 20 }, { pSmash, 25 }, { pWidth, 90 }, { pTexTime, 45 }, { pTexFb, 40 }, { pTexMotion, 40 }, { pTexTone, 40 }, { pCut, 25 }, { pGlue, 20 }, { pDrive, 8 }, { pVelocity, 60 }, { pVolume, 80 } } },
            { "Iron and rust",      { { pTexMix, 50 }, { pTexDrive, 90 }, { pTexTime, 55 }, { pTexFb, 60 }, { pTexTone, 30 }, { pGrit, 170 }, { pDrive, 25 }, { pReverb, 20 }, { pSize, 40 }, { pPre, 8 }, { pTexMotion, 45 }, { pSmash, 45 }, { pGlue, 50 }, { pWidth, 45 }, { pCut, 24 }, { pVelocity, 85 }, { pVolume, 80 } } },
            { "Shimmering metal",   { { pTexMix, 55 }, { pTexDrive, 30 }, { pTexTime, 12 }, { pTexFb, 85 }, { pTexMotion, 20 }, { pTexTone, 85 }, { pReverb, 40 }, { pSize, 80 }, { pPre, 35 }, { pSmash, 20 }, { pGlue, 25 }, { pWidth, 85 }, { pCut, 10 }, { pDrive, 5 }, { pGrit, 80 }, { pVelocity, 55 } } },
            // 0.4: use the Low Cut, Velocity and Volume (presets change the master section only)
            { "Low-end hits, cut clean", { { pCut, 35 }, { pVelocity, 85 }, { pReverb, 15 }, { pSmash, 40 }, { pGlue, 45 }, { pDrive, 10 }, { pWidth, 55 }, { pVolume, 80 } } },
            { "Soft hands",         { { pVelocity, 30 }, { pCut, 18 }, { pReverb, 30 }, { pSize, 70 }, { pTexMix, 15 }, { pSmash, 10 }, { pGlue, 20 }, { pWidth, 70 }, { pVolume, 95 } } },
            { "Hits forward",       { { pSmash, 50 }, { pGlue, 55 }, { pVelocity, 80 }, { pCut, 20 }, { pReverb, 28 }, { pSize, 60 }, { pDrive, 15 }, { pWidth, 65 } } },
            { "Trailer, low-end tight", { { pReverb, 50 }, { pSize, 90 }, { pTexMix, 35 }, { pTexDrive, 60 }, { pSmash, 65 }, { pGlue, 60 }, { pDrive, 18 }, { pWidth, 85 }, { pCut, 28 }, { pVelocity, 80 }, { pVolume, 78 } } },
            { "Quiet room, fixed velocity", { { pVelocity, 0 }, { pReverb, 12 }, { pPre, 10 }, { pTexMix, 5 }, { pSmash, 15 }, { pGlue, 25 }, { pWidth, 30 }, { pCut, 25 }, { pVolume, 90 } } },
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
            case pVolume:   return "The output level, into a look-ahead limiter that keeps the true peaks under -1 dBTP.";
            case pNotesOnly:return "On: only notes 36 to 51 (C1 to D#2) play the pads, so a keyboard split or a melody on the same track leaves them alone. Off: every note plays a pad, the sixteen repeating up and down the keyboard.";
            case pFold:     return "A monitor for surround tracks: folds 5.1 or 7.1 down to the front pair (left and right with the centre and surrounds at -3 dB, the LFE left out), so a surround pad can be checked on headphones. Leave it off to render.";
            default:        return p >= pPad1 && p <= pPad16 ? "That pad's level, on top of its layers' own levels. A parameter, so it can be automated." : "";
        }
    }
}
