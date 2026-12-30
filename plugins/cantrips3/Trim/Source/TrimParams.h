#pragma once

// Trim parameter table and presets: a small free utility with no latency. Gain and trim, polarity per channel (up to 7.1) with a nudge,
// mid/side tools, metering, a one-click Mono / Lt/Rt / Lo/Ro check, and three sound-design extras (DC Remove, Swap L/R, Swap M/S).

#include "SkParams.h"
#include <vector>

namespace trm
{
    inline const char* const kMsModeNames[3] = { "Stereo", "Encode", "Decode" };
    inline const char* const kCheckNames[4]  = { "Off", "Mono", "Lt/Rt", "Lo/Ro" };
    inline const char* const kSlotNames[8]   = { "Left", "Right", "Centre", "LFE", "Surround L", "Surround R", "Rear L", "Rear R" };
    inline const char* const kSlotShort[8]   = { "L", "R", "C", "LFE", "LS", "RS", "LSR", "RSR" };

    // the bottom of Input Gain and of the Fader is silence (shown as -INF)
    inline constexpr float kGainFloor = -60.0f;

    enum ParamIndex
    {
        pGain, pTrim, pFader, pGlide, pAuto,
        pFlip0, pFlip1, pFlip2, pFlip3, pFlip4, pFlip5, pFlip6, pFlip7,
        pNudge,
        pMsMode, pMidGain, pSideGain, pWidth, pMidMute, pSideMute, pMidSolo, pSideSolo, pMonoBelow,
        pCheck,
        pDc, pSwapLR, pSwapMS,
        pAutoBal, pBalRange,                 // 0.3.0 (added at the end: old sessions load)
        pBalHold, pLimit, pCeil, pSurrMs,    // 0.4.0
        pLvl0, pLvl1, pLvl2, pLvl3, pLvl4, pLvl5, pLvl6, pLvl7,     // a level for every channel
        pDly2, pDly3, pDly4, pDly5, pDly6, pDly7,                   // a delay for every channel after the front pair (the front pair has Nudge)
        kNumParams
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("gain",     "Input Gain",  kGainFloor, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("trim",     "Fine Trim",   -1.0f, 1.0f, 0.01f, 0.0f, 2, "dB"),
        sk::cont   ("fader",    "Fader",       kGainFloor, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("glide",    "Fader Glide", 0.0f, 500.0f, 1.0f, 20.0f, 0, "ms", 60.0f),
        sk::toggle ("auto",     "Auto Gain",   false),
        sk::toggle ("flip0", "Flip Left", false),       sk::toggle ("flip1", "Flip Right", false),
        sk::toggle ("flip2", "Flip Centre", false),     sk::toggle ("flip3", "Flip LFE", false),
        sk::toggle ("flip4", "Flip Surround L", false), sk::toggle ("flip5", "Flip Surround R", false),
        sk::toggle ("flip6", "Flip Rear L", false),     sk::toggle ("flip7", "Flip Rear R", false),
        sk::cont   ("nudge",    "Nudge",       -10.0f, 10.0f, 0.01f, 0.0f, 2, "ms"),
        sk::choice ("msmode",   "M/S Mode",    kMsModeNames, 0),
        sk::cont   ("midgain",  "Mid Gain",    -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("sidegain", "Side Gain",   -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("width",    "Width",       0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::toggle ("midmute",  "Mute Mid",    false),
        sk::toggle ("sidemute", "Mute Side",   false),
        sk::toggle ("midsolo",  "Solo Mid",    false),
        sk::toggle ("sidesolo", "Solo Side",   false),
        sk::cont   ("monobelow", "Mono Below", 0.0f, 500.0f, 1.0f, 0.0f, 0, "Hz", 120.0f),
        sk::choice ("check",    "Check",       kCheckNames, 0),
        sk::toggle ("dc",       "DC Remove",   false),
        sk::toggle ("swaplr",   "Swap L/R",    false),
        sk::toggle ("swapms",   "Swap M/S",    false),
        sk::toggle ("autobal",  "Auto Balance", false),
        sk::cont   ("balrange", "Balance Range", 1.0f, 12.0f, 0.1f, 12.0f, 1, "dB"),
        sk::toggle ("balhold",  "Hold Balance", false),
        sk::toggle ("limit",    "Limiter",      false),
        sk::cont   ("ceil",     "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::toggle ("surrms",   "M/S on Surrounds", false),
        sk::cont   ("lvl0", "Level Left",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"), sk::cont ("lvl1", "Level Right",      -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("lvl2", "Level Centre",     -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"), sk::cont ("lvl3", "Level LFE",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("lvl4", "Level Surround L", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"), sk::cont ("lvl5", "Level Surround R", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("lvl6", "Level Rear L",     -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"), sk::cont ("lvl7", "Level Rear R",     -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("dly2", "Delay Centre",     0.0f, 10.0f, 0.01f, 0.0f, 2, "ms"), sk::cont ("dly3", "Delay LFE",        0.0f, 10.0f, 0.01f, 0.0f, 2, "ms"),
        sk::cont   ("dly4", "Delay Surround L", 0.0f, 10.0f, 0.01f, 0.0f, 2, "ms"), sk::cont ("dly5", "Delay Surround R", 0.0f, 10.0f, 0.01f, 0.0f, 2, "ms"),
        sk::cont   ("dly6", "Delay Rear L",     0.0f, 10.0f, 0.01f, 0.0f, 2, "ms"), sk::cont ("dly7", "Delay Rear R",     0.0f, 10.0f, 0.01f, 0.0f, 2, "ms"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Trim",                 {} },
            { "Flip Left",            { { pFlip0, 1 } } },
            { "Flip Right",           { { pFlip1, 1 } } },
            { "Flip Both",            { { pFlip0, 1 }, { pFlip1, 1 } } },
            { "Mono Bass 120",        { { pMonoBelow, 120 } } },
            { "Mono Bass 200",        { { pMonoBelow, 200 } } },
            { "Wider 140",            { { pWidth, 140 }, { pMonoBelow, 100 }, { pAuto, 1 } } },
            { "Very Wide 200",        { { pWidth, 200 }, { pMonoBelow, 150 }, { pAuto, 1 } } },
            { "Narrow 50",            { { pWidth, 50 }, { pAuto, 1 } } },
            { "Mono",                 { { pWidth, 0 } } },
            { "Mid Only",             { { pMidSolo, 1 } } },
            { "Side Only",            { { pSideSolo, 1 } } },
            { "Side Lift +3",         { { pSideGain, 3 }, { pMonoBelow, 120 }, { pAuto, 1 } } },
            { "Centre Forward",       { { pMidGain, 2 }, { pSideGain, -2 }, { pAuto, 1 } } },
            { "M/S Encode",           { { pMsMode, 1 } } },
            { "M/S Decode",           { { pMsMode, 2 } } },
            { "Swap Sides",           { { pSwapLR, 1 } } },
            { "Inside Out (M/S Swap)", { { pSwapMS, 1 } } },
            { "Ghost Stereo",         { { pSwapMS, 1 }, { pWidth, 70 }, { pMonoBelow, 180 }, { pAuto, 1 } } },
            { "Hollow Middle",        { { pMidGain, -12 }, { pSideGain, 3 }, { pAuto, 1 } } },
            { "DC Cleanup",           { { pDc, 1 } } },
            { "Nudge Right 1 ms",     { { pNudge, 1.0f } } },
            { "Nudge Left 1 ms",      { { pNudge, -1.0f } } },
            { "Gain +6",              { { pGain, 6 } } },
            { "Gain -6",              { { pGain, -6 } } },
            { "Slow Fade Fader",      { { pGlide, 500 } } },
            { "Even Out a Lopsided Pair", { { pAutoBal, 1 } } },
            { "Safe Out -1 dB",       { { pLimit, 1 }, { pCeil, -1 } } },
            { "Safe Out -3 dB",       { { pLimit, 1 }, { pCeil, -3 } } },
            { "Wider 140 Safe",       { { pWidth, 140 }, { pMonoBelow, 100 }, { pAuto, 1 }, { pLimit, 1 }, { pCeil, -1 } } },
            { "Surrounds Wider",      { { pSurrMs, 1 }, { pWidth, 140 }, { pAuto, 1 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pGain:      return "Gain before anything else, from silence (the bottom, shown as -INF) to +24 dB.";
            case pTrim:      return "A fine trim on top of Input Gain, +/- 1 dB in hundredths, for matching two takes.";
            case pFader:     return "The output fader, last in the chain (after Auto Gain). The bottom is silence. It glides at the Fader Glide time, so a jump or an automation step never clicks.";
            case pGlide:     return "How long the Fader takes to reach a new setting, in ms. 0 is a jump (still click-free, about 1 ms).";
            case pAuto:      return "Holds the loudness after the mid/side tools at the loudness before them (a K-weighted 400 ms measure of each, as Matterize's MATCH does), so Width, Mid Gain, Side Gain and Mono Below change the image and not the level. Up or down by up to 24 dB, over about half a second; it holds still on silence. Input Gain, Fine Trim and the Fader still set the level.";
            case pFlip0: case pFlip1: case pFlip2: case pFlip3: case pFlip4: case pFlip5: case pFlip6: case pFlip7:
                             return "Turns this channel upside down (polarity). A short fade hides the switch. The surround channels are used on 5.1 and 7.1 tracks.";
            case pNudge:     return "Moves the right side later (positive) or the left side later (negative), in ms, up to 10 ms: line two microphones up before you decide on a flip. The other side is never moved earlier, so there is no latency. On a surround track it moves the front pair.";
            case pMsMode:    return "Stereo: left and right in, left and right out (the mid/side tools work inside). Encode: left and right in, Mid on the left channel and Side on the right out. Decode: Mid on the left and Side on the right in, left and right out. Encode then Decode gives your sound back.";
            case pMidGain:   return "The level of the Mid (what left and right share).";
            case pSideGain:  return "The level of the Side (what is different between left and right).";
            case pWidth:     return "Pan-free width: only the Side is scaled, the Mid is left alone, so the centre neither moves nor changes level. 0 is mono, 100 untouched, 200 twice as wide.";
            case pMidMute:   return "Silences the Mid.";
            case pSideMute:  return "Silences the Side.";
            case pMidSolo:   return "Listen to the Mid alone.";
            case pSideSolo:  return "Listen to the Side alone.";
            case pMonoBelow: return "A low cut on the Side only (24 dB an octave): everything below this frequency becomes mono. 0 is off.";
            case pCheck:     return "Monitoring only (presets leave it alone): hear the output as Mono (a phone or a TV), Lt/Rt (the Dolby Surround matrix fold, surrounds shifted 90 degrees) or Lo/Ro (the standard stereo fold-down), the same folds as Downmix Check. The meters keep showing the real output. An offline bounce leaves it out; set it to Off before a real-time one.";
            case pDc:        return "Removes DC offset (a 5 Hz high-pass on every channel).";
            case pSwapLR:    return "Swaps left and right (on a surround track every left and right pair: the fronts, the surrounds and the rears).";
            case pSwapMS:    return "Swaps the Mid and the Side: what was in the middle goes to the sides, what was wide goes to the middle. A cheap way to make weird stereo; mono sounds come out on the sides only.";
            case pAutoBal:   return "Evens out a lopsided recording: listens to the plain level of left and right (not K-weighted: a bright side is not a loud side) and turns the louder side down and the quieter side up by the same amount until they match, up to Balance Range. After a second or two of sound, longer on a wide piece, it is sure and locks: it stays at that amount, through stop and play and in the saved session, and the sign on the screen says so. Listen again in the Auto menu, or switching it off and on, starts afresh (another recording on the same track needs that). A pause, a hit on one side or a side that is silent does not fool it; a sound whose sides keep moving never locks, and Hold Balance then stops it where it is. The front pair only. Leave it off on a mix that is meant to lean to one side.";
            case pBalHold:   return "Locks Auto Balance now, at what it has heard so far, without waiting for it to be sure (a short one-shot, a sound that keeps moving). With nothing heard yet it listens first and locks by itself. Switching it off listens again.";
            case pLimit:     return "A safety limiter at the very end of the chain (after the Fader): it never lets a sample past the Ceiling, so Width, Gain and Mid/Side boosts cannot clip an export. It reacts instantly (no look-ahead, no latency), so use it as a guard, not as a loudness tool.";
            case pCeil:      return "The most the limiter lets through, in dB below full scale.";
            case pSurrMs:    return "Also run the mid/side tools (Mid Gain, Side Gain, Width, Mono Below, mutes, solos, Swap M/S) on the surround pair and the rear pair of a 5.1 or 7.1 track. Off: only the front pair.";
            case pLvl0: case pLvl1: case pLvl2: case pLvl3: case pLvl4: case pLvl5: case pLvl6: case pLvl7:
                             return "A level for this channel alone, after the polarity flip (a quiet centre, a LFE trim, a rear pair brought down). Factory presets other than Trim leave it as set.";
            case pDly2: case pDly3: case pDly4: case pDly5: case pDly6: case pDly7:
                             return "Delays this channel, in ms, up to 10: line the surrounds up with the front. The front pair has Nudge. Factory presets other than Trim leave it as set.";
            case pBalRange:  return "The most Auto Balance may move left against right, in dB (half of it on each side). A side that is further off than this is brought this much closer.";
            default:         return "";
        }
    }
}
