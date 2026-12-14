#pragma once

// Forged parameter table, presets and help. The master section (the Hall, the Texture, the finishing chain) is
// made of parameters, so hosts can automate it; the sixteen pads and their layers are engine state of their own
// (ForgedDsp.h: saved with the session, edited in the window, replaced by a preset's kit (ForgedKits.h), undoable). Each pad's Level is a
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
        sk::cont ("tdrive",  "Texture Drive",  0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("ttime",   "Texture Time",   0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("tfb",     "Texture Feedback", 0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont ("tmotion", "Texture Motion", 0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("ttone",   "Texture Tone",   0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),

        sk::cont ("smash",   "Smash",          0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("glue",    "Punch",          0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("drive",   "Drive",          0.0f, 100.0f, 1.0f, 4.0f, 0, "%"),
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

    // Each preset loads a kit of sixteen pads (ForgedKits.h, the same order) with its master section; Forge brings back
    // the factory pads. Undo in the window takes a kit back. A session keeps its own pads: they are saved with it.
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Forge",              {} },
            { "Battlefield",       { { pReverb, 30 }, { pSize, 70 }, { pTexMix, 25 }, { pSmash, 40 }, { pGlue, 45 } } },
            { "Trailer",           { { pReverb, 45 }, { pSize, 85 }, { pTexMix, 40 }, { pTexDrive, 50 }, { pSmash, 55 }, { pGlue, 55 }, { pDrive, 8 }, { pWidth, 80 } } },
            { "Brass and braams",  { { pReverb, 45 }, { pSize, 85 }, { pTexMix, 30 }, { pSmash, 40 }, { pWidth, 75 } } },
            { "Whooshes",          { { pReverb, 25 }, { pTexMix, 15 }, { pSmash, 30 }, { pWidth, 75 } } },
            { "Fist fight",        { { pReverb, 8 }, { pTexMix, 10 }, { pSmash, 25 }, { pGlue, 40 }, { pDrive, 3 }, { pWidth, 40 } } },
            { "Stone and earth",   { { pReverb, 35 }, { pSize, 75 }, { pTexMix, 30 }, { pTexTone, 40 }, { pSmash, 40 } } },
            { "Glass and ice",     { { pReverb, 40 }, { pTexMix, 55 }, { pTexDrive, 30 }, { pTexTime, 12 }, { pTexFb, 80 }, { pTexMotion, 20 }, { pTexTone, 85 } } },
            { "Iron and rust",     { { pTexMix, 50 }, { pTexDrive, 70 }, { pTexTime, 55 }, { pTexFb, 60 }, { pTexTone, 30 }, { pGrit, 130 }, { pDrive, 10 }, { pReverb, 30 } } },
            { "Horror",            { { pReverb, 60 }, { pSize, 90 }, { pPre, 30 }, { pTexMix, 45 }, { pTexFb, 70 }, { pTexTone, 35 }, { pWidth, 85 } } },
            { "Sci-fi armory",     { { pReverb, 20 }, { pTexMix, 55 }, { pTexDrive, 55 }, { pTexTime, 15 }, { pTexFb, 70 }, { pTexMotion, 60 }, { pTexTone, 70 } } },
            { "War drums",         { { pReverb, 40 }, { pSize, 80 }, { pTexMix, 15 }, { pSmash, 45 }, { pGlue, 55 } } },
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
