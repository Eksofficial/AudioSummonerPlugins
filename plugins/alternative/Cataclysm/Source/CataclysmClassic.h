#pragma once

// The parameter table, presets and help of Cataclysm 2.x, for its engine (CataclysmClassicDsp.h). The plugin itself uses CataclysmParams.h.

// Cataclysm 2.0 parameter table and presets: an FX that adds low end and weight to what goes through it. Nothing is played on top of the
// sound: everything it adds is made from the sound's own low end (an octave divider, harmonics of the lows, a body boost, the punch of the
// hit, a tight low bus), plus an optional drop on hits.

#include "SkParams.h"
#include <vector>

namespace cat2
{
    enum ParamIndex
    {
        pAmount,                                  // everything it adds, together
        pSub, pHarm, pBody, pPunch, pTight, pSat, // the dials
        pSubOct, pSubTone, pSubGate, pSubSource,  // the sub
        pHarmColour, pHarmTop,                    // the harmonics
        pBodyFreq,                                // the body
        pDrop, pDropFreq, pDropTime, pDropSens,   // the drop on hits (optional)
        pCross, pDryLows, pMono,                  // the low band
        pListen,                                  // hear only what it adds (a preset leaves it alone)
        pOutput, pCeiling,
        pSubShape,                                // the sub's waveform (2.1.0)
        kNumParams
    };

    inline const char* const kSubOctNames[3] = { "1 Octave", "2 Octaves", "Both" };
    inline const char* const kSubShapeNames[6] = { "Classic", "Sine", "Triangle", "Saw", "Square", "Pulse" };
    inline constexpr int kBands = 12;                                       // the analyser
    inline const double kBandHz[kBands] = { 25, 32, 40, 50, 63, 80, 100, 125, 160, 200, 250, 320 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("amount",   "Amount",        0.0f, 150.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("sub",      "Sub",           0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("harm",     "Harmonics",     0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("body",     "Body",          0.0f, 12.0f, 0.1f, 3.0f, 1, "dB"),
        sk::cont   ("punch",    "Punch",         0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("tight",    "Tight",         0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont   ("sat",      "Saturation",    0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::choice ("subOct",   "Sub Octaves",   kSubOctNames, 0),
        sk::cont   ("subTone",  "Sub Tone",      30.0f, 120.0f, 1.0f, 75.0f, 0, "Hz", 70.0f),
        sk::cont   ("subGate",  "Sub Gate",      -60.0f, -20.0f, 0.5f, -46.0f, 1, "dB"),
        sk::cont   ("subSrc",   "Sub Source",    60.0f, 250.0f, 1.0f, 120.0f, 0, "Hz", 120.0f),
        sk::cont   ("harmCol",  "Colour",        -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("harmTop",  "Harmonic Top",  150.0f, 600.0f, 1.0f, 300.0f, 0, "Hz", 300.0f),
        sk::cont   ("bodyF",    "Body Freq",     40.0f, 160.0f, 1.0f, 70.0f, 0, "Hz", 80.0f),
        sk::cont   ("drop",     "Drop",          0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("dropF",    "Drop Pitch",    30.0f, 90.0f, 1.0f, 50.0f, 0, "Hz"),
        sk::cont   ("dropT",    "Drop Time",     0.1f, 1.5f, 0.01f, 0.4f, 2, "s", 0.4f),
        sk::cont   ("dropS",    "Drop Sensitivity", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("cross",    "Low Band Top",  60.0f, 250.0f, 1.0f, 120.0f, 0, "Hz", 120.0f),
        sk::cont   ("dryLows",  "Dry Lows",      -60.0f, 6.0f, 0.1f, 0.0f, 1, "dB", -6.0f),
        sk::toggle ("mono",     "Lows Mono",     true),
        sk::toggle ("listen",   "Solo Added",    false),
        sk::cont   ("output",   "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::choice ("subShape", "Sub Shape",     kSubShapeNames, 0),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Kick Weight",       { { pSub, 70 }, { pHarm, 30 }, { pBody, 4 }, { pPunch, 50 }, { pTight, 40 }, { pSubSource, 100 }, { pCross, 110 }, { pSat, 20 }, { pSubShape, 1 }, { pSubTone, 70 }, { pHarmTop, 280 }, { pBodyFreq, 65 } } },
            { "Impact Slam",       { { pSub, 85 }, { pSubOct, 2 }, { pHarm, 25 }, { pBody, 6 }, { pPunch, 65 }, { pDrop, 40 }, { pDropFreq, 45 }, { pDropTime, 0.5f }, { pSat, 35 }, { pTight, 30 }, { pSubShape, 2 }, { pSubTone, 55 }, { pSubSource, 110 }, { pHarmColour, 10 }, { pDropSens, 70 }, { pBodyFreq, 60 } } },
            { "Footstep Thud",     { { pSub, 55 }, { pHarm, 35 }, { pBody, 5 }, { pPunch, 60 }, { pTight, 50 }, { pSubSource, 140 }, { pBodyFreq, 80 }, { pCross, 140 }, { pSubShape, 1 }, { pSubTone, 85 }, { pSubGate, -42 }, { pHarmTop, 350 }, { pHarmColour, -10 } } },
            { "Door Slam",         { { pSub, 70 }, { pHarm, 40 }, { pBody, 6 }, { pPunch, 70 }, { pTight, 35 }, { pDrop, 20 }, { pDropFreq, 60 }, { pDropTime, 0.25f }, { pCross, 150 }, { pSubShape, 2 }, { pSubTone, 80 }, { pBodyFreq, 75 }, { pDropSens, 65 }, { pHarmTop, 320 } } },
            { "Explosion Tail",    { { pSub, 90 }, { pSubOct, 1 }, { pHarm, 25 }, { pBody, 6 }, { pPunch, 40 }, { pDrop, 60 }, { pDropFreq, 40 }, { pDropTime, 1.0f }, { pSat, 40 }, { pTight, 20 }, { pSubGate, -52 }, { pSubShape, 1 }, { pSubTone, 50 }, { pHarmColour, -10 }, { pBodyFreq, 55 }, { pHarmTop, 260 }, { pDropSens, 55 } } },
            { "Gun Thump",         { { pSub, 75 }, { pHarm, 30 }, { pBody, 5 }, { pPunch, 90 }, { pTight, 45 }, { pDrop, 30 }, { pDropFreq, 70 }, { pDropTime, 0.2f }, { pDropSens, 80 }, { pCross, 160 }, { pSubShape, 2 }, { pSubTone, 90 }, { pHarmColour, 15 }, { pBodyFreq, 85 }, { pHarmTop, 350 } } },
            { "Voice Body",        { { pSub, 15 }, { pHarm, 35 }, { pBody, 3 }, { pBodyFreq, 110 }, { pPunch, 10 }, { pTight, 30 }, { pSubSource, 160 }, { pCross, 200 }, { pHarmTop, 400 }, { pSat, 10 }, { pSubShape, 1 }, { pSubTone, 100 }, { pSubGate, -40 }, { pHarmColour, -15 } } },
            { "Dialogue Warmth",   { { pSub, 0 }, { pHarm, 45 }, { pHarmColour, -40 }, { pBody, 2.5f }, { pBodyFreq, 120 }, { pTight, 25 }, { pCross, 220 }, { pHarmTop, 450 }, { pSat, 15 }, { pSubShape, 1 }, { pSubTone, 95 }, { pSubSource, 180 }, { pSubGate, -42 }, { pMono, 1 } } },
            { "Mix Bottom",        { { pSub, 35 }, { pHarm, 30 }, { pBody, 2 }, { pPunch, 15 }, { pTight, 40 }, { pSat, 15 }, { pSubShape, 1 }, { pSubTone, 60 }, { pBodyFreq, 70 }, { pHarmTop, 300 }, { pSubSource, 110 } } },
            { "Small Speakers",    { { pSub, 10 }, { pHarm, 85 }, { pHarmColour, 20 }, { pBody, 2 }, { pHarmTop, 400 }, { pTight, 30 }, { pSat, 20 }, { pSubShape, 2 }, { pSubTone, 100 }, { pSubSource, 150 }, { pBodyFreq, 100 }, { pCross, 180 }, { pSubGate, -44 } } },
            { "Cinematic Hit",     { { pSub, 80 }, { pSubOct, 2 }, { pHarm, 30 }, { pBody, 5 }, { pPunch, 55 }, { pDrop, 35 }, { pDropFreq, 42 }, { pDropTime, 0.7f }, { pSat, 30 }, { pTight, 25 }, { pSubShape, 1 }, { pSubTone, 48 }, { pHarmColour, -10 }, { pBodyFreq, 60 }, { pHarmTop, 260 }, { pDropSens, 60 } } },
            { "Sub Drop Boom",     { { pSub, 50 }, { pBody, 3 }, { pDrop, 100 }, { pDropFreq, 38 }, { pDropTime, 1.0f }, { pDropSens, 70 }, { pSat, 25 }, { pPunch, 30 }, { pSubShape, 1 }, { pSubTone, 40 }, { pHarmColour, -20 }, { pBodyFreq, 55 }, { pSubSource, 100 } } },
            { "Tight Punch",       { { pSub, 60 }, { pHarm, 30 }, { pBody, 4 }, { pPunch, 85 }, { pTight, 55 }, { pSat, 25 }, { pCross, 130 }, { pSubShape, 2 }, { pSubTone, 80 }, { pBodyFreq, 75 }, { pDropSens, 75 }, { pHarmTop, 320 } } },
            { "Rumble Bed",        { { pSub, 70 }, { pSubOct, 1 }, { pHarm, 20 }, { pBody, 4 }, { pPunch, 0 }, { pTight, 15 }, { pSubGate, -52 }, { pSubTone, 60 }, { pSubShape, 1 }, { pHarmColour, -10 }, { pBodyFreq, 55 }, { pHarmTop, 220 }, { pSubSource, 90 }, { pCross, 100 } } },
            { "Whoosh Weight",     { { pSub, 40 }, { pHarm, 25 }, { pBody, 4 }, { pPunch, 20 }, { pTight, 20 }, { pSubSource, 100 }, { pSubGate, -50 }, { pSubShape, 1 }, { pSubTone, 70 }, { pBodyFreq, 65 }, { pHarmColour, -10 }, { pHarmTop, 260 } } },
            { "Metal Hit Weight",  { { pSub, 45 }, { pHarm, 50 }, { pBody, 4 }, { pPunch, 55 }, { pTight, 40 }, { pHarmTop, 350 }, { pSat, 30 }, { pSubShape, 2 }, { pSubTone, 85 }, { pSubSource, 130 }, { pBodyFreq, 85 }, { pHarmColour, 20 }, { pSubGate, -44 } } },
            { "Monster Growl",     { { pSub, 50 }, { pHarm, 65 }, { pHarmColour, 40 }, { pBody, 5 }, { pBodyFreq, 90 }, { pPunch, 20 }, { pTight, 35 }, { pSat, 45 }, { pSubSource, 140 }, { pSubShape, 3 }, { pSubTone, 55 }, { pHarmTop, 380 }, { pDropSens, 55 } } },
            { "Wood Crack Body",   { { pSub, 45 }, { pHarm, 45 }, { pBody, 5 }, { pBodyFreq, 100 }, { pPunch, 70 }, { pTight, 40 }, { pCross, 170 }, { pSubShape, 2 }, { pSubTone, 95 }, { pSubSource, 150 }, { pHarmColour, 10 }, { pHarmTop, 380 } } },
            { "Gentle Lift",       { { pSub, 0 }, { pHarm, 15 }, { pBody, 2 }, { pPunch, 0 }, { pTight, 10 }, { pSat, 5 }, { pSubShape, 1 }, { pHarmColour, -15 }, { pBodyFreq, 80 }, { pHarmTop, 250 }, { pSubSource, 140 }, { pCross, 130 } } },
            { "Warm Tape Low",     { { pSub, 20 }, { pHarm, 30 }, { pBody, 3 }, { pPunch, 10 }, { pTight, 15 }, { pSat, 60 }, { pSubShape, 1 }, { pHarmColour, -25 }, { pBodyFreq, 75 }, { pHarmTop, 280 }, { pSubTone, 80 } } },
            { "Low Only (Replace)", { { pSub, 70 }, { pHarm, 50 }, { pBody, 4 }, { pPunch, 40 }, { pTight, 40 }, { pDryLows, -12 }, { pSat, 25 }, { pSubShape, 1 }, { pSubTone, 65 }, { pBodyFreq, 70 }, { pSubSource, 120 }, { pMono, 1 } } },
            { "Huge",              { { pAmount, 130 }, { pSub, 100 }, { pSubOct, 2 }, { pHarm, 60 }, { pBody, 8 }, { pPunch, 60 }, { pTight, 45 }, { pSat, 45 }, { pDrop, 50 }, { pDropFreq, 42 }, { pDropTime, 0.8f }, { pSubShape, 1 }, { pSubTone, 45 }, { pHarmColour, -10 }, { pBodyFreq, 55 }, { pDropSens, 65 }, { pCross, 130 } } },
            // 2.3: Sub Shape and the lows-mono switch
            { "Sine Sub, Stereo Lows", { { pAmount, 95 }, { pSub, 80 }, { pSubOct, 1 }, { pSubShape, 1 }, { pMono, 0 }, { pBody, 6 }, { pTight, 35 }, { pSubTone, 60 }, { pHarmColour, -10 }, { pBodyFreq, 70 } } },
            { "Saw Sub Growl",         { { pAmount, 100 }, { pSub, 70 }, { pSubOct, 1 }, { pSubShape, 3 }, { pHarm, 55 }, { pSat, 50 }, { pTight, 40 }, { pSubTone, 50 }, { pHarmColour, 25 }, { pBodyFreq, 80 }, { pHarmTop, 400 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pAmount:   return "Everything Cataclysm adds, together. 100 is as set; lower it for less low end, raise it for more. The sound itself is never touched above the low band.";
            case pSub:      return "The sub: an octave below the low note of your sound, made from the sound itself (an octave divider that listens to the lows). It follows the sound's pitch and level exactly, so it is not a bass played on top: it is the same sound, one octave deeper. 0 is off.";
            case pHarm:     return "Harmonics of the lows: the sound's own low notes are bent a little so they gain tones above them (twice and three times their pitch), which the ear hears as more low end even on small speakers. Level follows the sound. 0 is off.";
            case pBody:     return "Boosts the weight of the sound's low band (a low shelf at Body Freq, in dB). The plainest way to add low end.";
            case pPunch:    return "Boosts the attack of the lows: the hit of a kick or an impact lands harder, without lengthening it.";
            case pTight:    return "Tightens the whole low end: it is squeezed more the louder it gets, so the weight stays even and nothing booms or goes loose. 0 is off.";
            case pSat:      return "Warms and thickens the low end with soft saturation (the highs are not touched).";
            case pSubOct:   return "How deep the sub goes: 1 Octave, 2 Octaves, or both together.";
            case pSubTone:  return "How round the sub is. Low is a pure, soft sine; high lets a little of the divider's square edge through.";
            case pSubGate:  return "The sub stays silent below this level, so hiss and room noise never turn into rumble.";
            case pSubSource: return "How high the sound's low note can be for the sub to follow it (the divider listens to everything below this). Lower for a kick or a boom, higher for voices and footsteps.";
            case pHarmColour: return "The kind of harmonics: to the left warm and round (the octave), to the right edgier (the fifth above that).";
            case pHarmTop:  return "The highest the harmonics go. Lower keeps them tight to the bass, higher lets them speak.";
            case pBodyFreq: return "Where the Body boost sits.";
            case pDrop:     return "Optional: a short, deep tone that drops in pitch on every hit (the classic sub-drop of an impact). It is made, not taken from the sound, so leave it at 0 if you want only the sound's own low end.";
            case pDropFreq: return "The pitch the drop settles on.";
            case pDropTime: return "How long the drop rings.";
            case pDropSens: return "How hard a hit must be to start a drop.";
            case pCross:    return "The top of the low band: everything below this is what Cataclysm works on. Everything above passes untouched, bit for bit.";
            case pDryLows:  return "The level of the sound's own lows. Lower it to replace them with the tightened, weighted version (nothing is lost, the added lows are made from them).";
            case pMono:     return "Puts the lows in the centre (mono), the way a mix wants them.";
            case pListen:   return "Hear only what Cataclysm adds (the output minus your sound), to hear what it is doing.";
            case pOutput:   return "Output level. It sits at 0 dB: Cataclysm adds to your sound and does not turn it down.";
            case pSubShape: return "The waveform of the sub. Classic is the original divider (a square, rounded by Sub Tone). The others are locked to the same divider: Sine is pure, Triangle adds a little odd edge, Saw is the fullest and buzziest, Square is hollow and hard, Pulse is thin and nasal. Sub Tone still limits how bright they get.";
            case pCeiling:  return "Maximum output level (a bass-safe true-peak limiter, 8 ms look-ahead).";
            default:        return "";
        }
    }
}
