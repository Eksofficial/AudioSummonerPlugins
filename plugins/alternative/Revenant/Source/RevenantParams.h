#pragma once

// Revenant parameter table and presets.

#include "SkParams.h"
#include <vector>

namespace rev
{
    enum ParamIndex
    {
        pLook,                       // look-ahead = the latency the host compensates
        pSwell, pSource,             // how long the reverse tail is (the reverb time); the longest phrase handled whole (Live)
        pSize, pPitch, pShimmer, pDark, pCurve, pWidth,
        pGap,
        pSens, pPause,
        pVoice, pLevel, pSolo,
        pOutput,
        pMode,                       // Render (arm, play, drag out the render), Live (the look-ahead on the track) or Tension (Gallows, folded in)
        // Tension mode (2.0.0)
        pTLength, pTShape, pTHush, pTAfter, pTOpen, pTClosed, pTSag, pTPulse, pTPulseDepth, pTTone, pTBuildLvl, pTBlowLvl,
        kNumParams
    };

    constexpr int pTail = pSwell;   // (the old name stays as the parameter id)

    enum Command { cmdNone = 0, cmdArm = 1, cmdPlay = 2 };
    enum Mode { mRender = 0, mLive = 1, mTension = 2 };

    inline const char* const kModeNames[3] = { "Render", "Live", "Tension" };
    inline const char* const kLookNames[4] = { "2.5 s", "4 s", "6 s", "8 s" };
    inline constexpr double kLookSecs[4] = { 2.5, 4.0, 6.0, 8.0 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("look",    "Look-ahead",     kLookNames, 2),
        sk::cont ("swell",     "Tail Length",    0.3f, 6.0f, 0.01f, 3.5f, 2, "s", 2.5f),
        sk::cont ("source",    "Longest Phrase", 0.5f, 6.0f, 0.01f, 3.0f, 2, "s", 2.5f),
        sk::cont ("size",      "Size",           0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont ("pitch",     "Swell Pitch",   -24.0f, 12.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont ("shimmer",   "Shimmer",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("dark",      "Tone",           1000.0f, 18000.0f, 10.0f, 6000.0f, 0, "Hz", 5000.0f),
        sk::cont ("curve",     "Curve",          0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("width",     "Width",          0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),
        sk::cont ("gap",       "Gap",            0.0f, 200.0f, 1.0f, 0.0f, 0, "ms"),
        sk::cont ("sens",      "Sensitivity",    0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont ("pause",     "Pause",          100.0f, 3000.0f, 1.0f, 500.0f, 0, "ms", 600.0f),
        sk::cont ("voice",     "Voice",         -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("level",     "Swell Level",   -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::toggle ("solo",    "Swell Only", false),
        sk::cont ("output",    "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::choice ("mode",    "Mode",           kModeNames, 0),
        sk::cont ("tlength",   "Tension Length", 1.0f, 20.0f, 0.01f, 6.0f, 2, "s", 5.0f),
        sk::cont ("tshape",    "Tension Shape",  0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("thush",     "Hush",           0.0f, 2000.0f, 1.0f, 400.0f, 0, "ms", 400.0f),
        sk::cont ("tafter",    "Aftermath",      0.3f, 10.0f, 0.01f, 3.0f, 2, "s", 2.5f),
        sk::cont ("topen",     "Filter Open",    2000.0f, 18000.0f, 10.0f, 14000.0f, 0, "Hz", 8000.0f),
        sk::cont ("tclosed",   "Filter Closed",  100.0f, 4000.0f, 1.0f, 350.0f, 0, "Hz", 600.0f),
        sk::cont ("tsag",      "Pitch Sag",     -12.0f, 0.0f, 0.1f, -5.0f, 1, "st"),
        sk::cont ("tpulse",    "Pulse Rate",     1.0f, 24.0f, 0.1f, 10.0f, 1, "Hz", 8.0f),
        sk::cont ("tpdepth",   "Pulse Depth",    0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont ("ttone",     "Aftermath Tone", 800.0f, 16000.0f, 10.0f, 5000.0f, 0, "Hz", 4000.0f),
        sk::cont ("tbuildlvl", "Build Level",   -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("tblowlvl",  "Blow Level",    -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Classic Reverse Reverb", {} },
            { "Lich King Pre-Echo", { { pTail, 3.5f }, { pSize, 90 }, { pLevel, -12 }, { pDark, 7000 }, { pWidth, 100 }, { pLook, 2 }, { pCurve, 20 }, { pVoice, -2 }, { pGap, 40 }, { pShimmer, 10 } } },
            { "The Lich King",      { { pPitch, -12 }, { pTail, 2.4f }, { pSize, 80 }, { pDark, 5000 }, { pWidth, 90 }, { pCurve, 25 }, { pLevel, -4 }, { pVoice, -1 } } },
            { "Frozen Throne",      { { pTail, 3.4f }, { pSize, 95 }, { pPitch, -12 }, { pShimmer, 25 }, { pDark, 4500 }, { pLook, 2 }, { pWidth, 100 }, { pCurve, 30 }, { pLevel, -3 }, { pGap, 30 } } },
            { "Whispered Dread",    { { pTail, 1.6f }, { pPitch, -5 }, { pDark, 3500 }, { pLevel, -3 }, { pWidth, 100 }, { pSize, 60 }, { pCurve, 30 }, { pSens, 70 }, { pPause, 400 }, { pVoice, -2 } } },
            { "Crypt Announcement", { { pTail, 2.8f }, { pSize, 100 }, { pPitch, -7 }, { pDark, 2800 }, { pCurve, 40 }, { pWidth, 90 }, { pLevel, -2 }, { pGap, 60 }, { pVoice, -1 } } },
            { "Spell Gathering",    { { pTail, 1.8f }, { pPitch, 0 }, { pShimmer, 55 }, { pDark, 12000 }, { pCurve, 50 }, { pWidth, 95 }, { pLevel, -3 }, { pSize, 55 }, { pGap, 20 } } },
            { "Angelic Rise",       { { pTail, 3.0f }, { pPitch, 12 }, { pShimmer, 40 }, { pDark, 14000 }, { pSize, 85 }, { pWidth, 100 }, { pCurve, 20 }, { pLevel, -5 }, { pVoice, -2 } } },
            { "Short Suck-in",      { { pTail, 0.6f }, { pSize, 25 }, { pCurve, 60 }, { pLook, 0 }, { pWidth, 60 }, { pLevel, -2 }, { pDark, 9000 }, { pGap, 0 } } },
            { "Long Suck-in",       { { pTail, 5.0f }, { pSize, 100 }, { pPitch, -3 }, { pLook, 3 }, { pWidth, 90 }, { pCurve, 45 }, { pDark, 4500 }, { pLevel, -4 }, { pGap, 40 }, { pVoice, -3 } } },
            { "Dark Choir Behind",  { { pPitch, -12 }, { pShimmer, 100 }, { pWidth, 100 }, { pLevel, -4 }, { pDark, 5000 }, { pTail, 3.0f }, { pCurve, 35 }, { pGap, 50 }, { pVoice, -3 } } },
            { "Gap For The Hit",    { { pGap, 120 }, { pCurve, 50 }, { pTail, 1.6f }, { pSize, 60 }, { pDark, 6000 }, { pWidth, 85 }, { pLevel, -2 }, { pVoice, -1 } } },
            { "Swell Only (Layer)", { { pSolo, 1 }, { pTail, 2.4f }, { pSize, 70 }, { pDark, 5500 }, { pWidth, 100 }, { pCurve, 20 } } },
            // Tension (from Gallows): the build, the hush, and your own sound as the blow
            { "Tension: Trailer Hit",   { { pMode, 2 }, { pTShape, 60 }, { pTOpen, 12000 }, { pTTone, 5000 } } },
            { "Tension: Boss Reveal",   { { pMode, 2 }, { pTLength, 12 }, { pTShape, 70 }, { pTHush, 900 }, { pTAfter, 6 }, { pTClosed, 200 }, { pTSag, -7 }, { pTOpen, 10000 }, { pTPulse, 5 }, { pTPulseDepth, 40 }, { pTTone, 3500 } } },
            { "Tension: Spell Cast",    { { pMode, 2 }, { pTLength, 3 }, { pTHush, 150 }, { pTAfter, 2 }, { pTOpen, 18000 }, { pTClosed, 900 }, { pTSag, -3 }, { pTPulse, 16 }, { pTPulseDepth, 60 }, { pTShape, 45 }, { pTTone, 9000 }, { pTBuildLvl, -1 } } },
            { "Tension: Horror Sting",  { { pMode, 2 }, { pTLength, 5 }, { pTShape, 80 }, { pTHush, 1200 }, { pTSag, -10 }, { pTClosed, 150 }, { pTPulse, 3 }, { pTPulseDepth, 70 }, { pTAfter, 5 }, { pTTone, 2800 }, { pTOpen, 8000 }, { pTBuildLvl, -2 }, { pTBlowLvl, 0 } } },
            { "Tension: Level Transition", { { pMode, 2 }, { pTLength, 4 }, { pTHush, 300 }, { pTAfter, 2.5f }, { pTPulse, 6 }, { pTPulseDepth, 25 }, { pTSag, -2 }, { pTShape, 40 }, { pTOpen, 14000 }, { pTClosed, 700 }, { pTTone, 6000 } } },
            { "Tension: Held Breath",   { { pMode, 2 }, { pTLength, 8 }, { pTShape, 85 }, { pTHush, 1800 }, { pTAfter, 4 }, { pTPulseDepth, 15 }, { pTSag, -1 }, { pTOpen, 9000 }, { pTClosed, 300 }, { pTPulse, 2.5f }, { pTTone, 4000 } } },
            { "Tension: Heartbeat Rising", { { pMode, 2 }, { pTLength, 7 }, { pTPulse, 3.5f }, { pTPulseDepth, 85 }, { pTSag, -2 }, { pTClosed, 500 }, { pTHush, 700 }, { pTShape, 65 }, { pTOpen, 10000 }, { pTAfter, 4 }, { pTTone, 3500 } } },
            { "Tension: Sinking Dread", { { pMode, 2 }, { pTLength, 9 }, { pTSag, -12 }, { pTClosed, 120 }, { pTShape, 35 }, { pTPulseDepth, 10 }, { pTAfter, 6 }, { pTTone, 2200 }, { pTOpen, 7000 }, { pTPulse, 2 }, { pTHush, 1500 } } },
            { "Gentle Reverse Verb", { { pLevel, -6 }, { pDark, 8000 }, { pTail, 1.4f }, { pSize, 45 }, { pWidth, 70 }, { pCurve, 10 }, { pVoice, -1 }, { pGap, 20 } } },
            // 2.1: presets that use Phrase Source, Sensitivity, Pause, Voice and the Tension build / blow levels
            { "Sensitive Whisper Swell", { { pTail, 3 }, { pSize, 85 }, { pSens, 80 }, { pPause, 350 }, { pVoice, -3 }, { pLevel, -10 }, { pDark, 6000 }, { pWidth, 100 }, { pCurve, 25 }, { pSource, 3.5f } } },
            { "Tension Build Loud Blow", { { pTail, 2.5f }, { pSize, 75 }, { pTBuildLvl, -3 }, { pTBlowLvl, 3 }, { pTLength, 6 }, { pTHush, 40 }, { pTPulseDepth, 60 }, { pTSag, -6 }, { pTShape, 60 }, { pTClosed, 300 }, { pTPulse, 8 }, { pTAfter, 2.5f }, { pTTone, 4500 } } },
            { "Long Phrases, Live",     { { pTail, 4.5f }, { pSize, 90 }, { pSource, 5 }, { pSens, 40 }, { pPause, 1200 }, { pVoice, -6 }, { pLevel, -14 }, { pDark, 5000 }, { pWidth, 90 }, { pCurve, 20 }, { pGap, 30 }, { pPitch, -2 }, { pShimmer, 10 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pLook:    return "In Live mode: how far ahead the plugin hears, and the delay your host makes up for. It must hold the longest phrase, its tail and the Pause; the tail and phrase are shortened for you if not.";
            case pSwell:   return "How long the backwards swell builds before the sound: the reverb time of the reverse-reverb. Longer is a slower, bigger rise.";
            case pSource:  return "Live: the longest phrase it will take whole (a longer one is cut here). Longer needs a longer look-ahead.";
            case pSize:    return "The size of the space the reverb is made in.";
            case pPitch:   return "Moves the swell's pitch, in semitones (0 is the classic sound). Down an octave is a huge dark voice; up is a rising choir.";
            case pShimmer: return "Mixes a second swell an octave above the first: a ghostly choir that builds behind the voice.";
            case pDark:    return "Where the swell's highs stop. Low is dull and distant, high is airy.";
            case pCurve:   return "0 is the natural build of a reversed reverb. Higher keeps the start quieter and rushes in near the sound.";
            case pWidth:   return "How wide the swell is. 0 is in the middle, 100 is as wide as the space.";
            case pGap:     return "Moves the swell earlier, leaving a short silence before the sound so its first moment lands clean. 0 is the classic, seamless join.";
            case pSens:    return "How easily a phrase is noticed. Higher finds quiet speech; lower ignores breath and room noise.";
            case pPause:   return "The quiet that ends a phrase and has to come before the next one (Live).";
            case pVoice:   return "Level of the original sound in the output (delayed by the look-ahead).";
            case pLevel:   return "Level of the swell. 0 dB matches the loudest part of the swell to the loudest part of your sound.";
            case pSolo:    return "Plays only the swells: a bed to layer under your own recording of the line.";
            case pTLength:  return "Tension: the whole build, from the first note of your sound to the blow. A short sound is looped without a seam.";
            case pTShape:   return "Tension: how the arc curves. 50 is steady; lower changes early and settles; higher waits, then rushes at the end.";
            case pTHush:    return "Tension: the silence before the blow. The sound fades away and the quiet holds until the blow lands. 0 goes straight into the blow.";
            case pTAfter:   return "Tension: how long the aftermath rings: a dark room response to the blow (which is your own sound, whole).";
            case pTOpen:    return "Tension: where the filter starts, with the build still open.";
            case pTClosed:  return "Tension: where the filter closes to by the end of the build. Lower is darker and tighter.";
            case pTSag:     return "Tension: how far the pitch sinks over the build, like a tape slowing down. 0 keeps the pitch.";
            case pTPulse:   return "Tension: the fastest rate of the pulse. It starts slow and accelerates toward this.";
            case pTPulseDepth: return "Tension: how deeply the pulse cuts the sound at the end of the build. 0 is off.";
            case pTTone:    return "Tension: where the aftermath's highs stop. Low is dull and distant, high is airy.";
            case pTBuildLvl: return "Tension: level of the build.";
            case pTBlowLvl: return "Tension: level of the blow and its aftermath.";
            case pOutput:  return "Output level.";
            case pMode:    return "Render: arm the plugin, play your sound once, and it is recorded, made into a version with its swells, and ready to drag out (and to audition on the track). The track passes straight through, no delay. Live: the look-ahead works on the track itself (it delays the track and tells the host), for playback and bounce. Tension (Gallows, folded in): the sound builds (filter closing, pitch sagging, a pulse quickening), goes quiet, and your own sound lands as the blow; arm, play once, audition and drag out the full, build-only and blow-only takes.";
            default:       return "";
        }
    }
}
