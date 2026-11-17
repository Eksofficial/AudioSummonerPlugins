#pragma once

// Behemoth parameter table, presets and help.

#include "SkParams.h"

namespace bhm
{
    enum ParamIndex
    {
        pWeight, pSub, pDeep, pUp, pBite, pGrit,
        pRange, pFloor, pFold, pGate, pPhase, pLock, pSubOnly,
        pOutput, pCeiling,
        pDelta,
        pShape, pSustain, pWobble, pDrive,
        pSquash, pPunch, pCrunch, pSlam,   // 1.9: the Matterize-style slam stage (all 0 = the old Behemoth)
        pOutLp, pBand,                     // 1.11: the output low-pass and the three ranges (800 Hz and Mid = the old Behemoth)
        kNumParams
    };

    inline const char* const kBandNames[3] = { "Low", "Mid", "High" };
    inline constexpr double kBandMul[3] = { 0.5, 1.0, 2.0 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("weight",  "Weight",     0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("sub",     "Sub",        0.0f, 150.0f, 1.0f, 80.0f, 0, "%"),
        sk::cont   ("deep",    "Deep",       0.0f, 150.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("up",      "Octave Up",  0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("bite",    "Bite",       0.0f, 100.0f, 1.0f, 0.0f,  0, "%"),
        sk::cont   ("grit",    "Grit",       0.0f, 100.0f, 1.0f, 10.0f, 0, "%"),
        sk::cont   ("range",   "Range",      50.0f, 500.0f, 1.0f, 160.0f, 0, "Hz", 160.0f),
        sk::cont   ("floor",   "Floor",      20.0f, 60.0f, 1.0f, 24.0f, 0, "Hz"),
        sk::cont   ("fold",    "Low Fold",   0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("gate",    "Gate",       -80.0f, -30.0f, 1.0f, -60.0f, 0, "dB"),
        sk::cont   ("phase",   "Phase",      0.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont   ("levelLock", "Level Lock", 0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::toggle ("subOnly", "Weight Only", false),
        sk::cont   ("output",  "Output",     -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling", "Ceiling",    -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::toggle ("delta",   "Delta Solo", false),
        sk::cont   ("shape",   "Shape",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("sustain", "Sustain",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("wobble",  "Wobble",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("drive",   "Drive",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("squash",  "Squash",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("punch",   "Punch",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("crunch",  "Crunch",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("slam",    "Slam",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("outLp",   "Low-pass",   40.0f, 800.0f, 1.0f, 800.0f, 0, "Hz", 200.0f),
        sk::choice ("band",    "Band",       kBandNames, 1),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Behemoth",        {} },
            { "Subtle Weight",   { { pWeight, 35 }, { pSub, 70 }, { pDeep, 20 }, { pUp, 15 }, { pGrit, 10 } } },
            { "Boom Maker",      { { pWeight, 85 }, { pSub, 110 }, { pDeep, 60 }, { pRange, 100 }, { pLock, 55 }, { pFloor, 24 } } },
            { "Monster Voice",   { { pWeight, 75 }, { pSub, 100 }, { pDeep, 25 }, { pUp, 20 }, { pBite, 25 }, { pGrit, 45 }, { pRange, 300 }, { pFloor, 32 } } },
            { "Thick Bass",      { { pWeight, 60 }, { pSub, 70 }, { pDeep, 0 }, { pUp, 45 }, { pBite, 20 }, { pRange, 200 } } },
            { "808 Hammer",      { { pWeight, 80 }, { pSub, 90 }, { pDeep, 50 }, { pUp, 10 }, { pGrit, 35 }, { pRange, 120 } } },
            { "Earthquake",      { { pWeight, 100 }, { pSub, 100 }, { pDeep, 110 }, { pUp, 0 }, { pGrit, 15 }, { pRange, 90 }, { pFloor, 21 }, { pLock, 40 } } },
            { "Cinematic Hit",   { { pWeight, 70 }, { pSub, 100 }, { pDeep, 70 }, { pUp, 15 }, { pBite, 10 }, { pRange, 130 }, { pGate, -55 } } },
            { "Dragon Growl",    { { pWeight, 80 }, { pSub, 90 }, { pDeep, 40 }, { pUp, 35 }, { pBite, 40 }, { pGrit, 70 }, { pRange, 280 }, { pFloor, 34 } } },
            { "Small Speaker Fix", { { pWeight, 55 }, { pSub, 20 }, { pDeep, 0 }, { pUp, 70 }, { pBite, 55 }, { pGrit, 30 }, { pRange, 220 }, { pFloor, 50 } } },
            { "Only The Floor",  { { pWeight, 100 }, { pSubOnly, 1 } } },
            // 1.9: the slam stage
            { "Slam",            { { pWeight, 85 }, { pSub, 110 }, { pDeep, 60 }, { pUp, 25 }, { pGrit, 35 }, { pSlam, 55 } } },
            { "Meteor Impact",   { { pWeight, 100 }, { pSub, 120 }, { pDeep, 90 }, { pUp, 20 }, { pBite, 20 }, { pGrit, 45 }, { pRange, 110 }, { pSlam, 80 } } },
            { "Concrete Boom",   { { pWeight, 90 }, { pSub, 100 }, { pDeep, 70 }, { pRange, 120 }, { pSquash, 85 }, { pPunch, 60 }, { pCrunch, 25 }, { pSlam, 35 } } },
            { "Gore Hit",        { { pWeight, 70 }, { pSub, 80 }, { pDeep, 30 }, { pUp, 40 }, { pGrit, 60 }, { pBite, 30 }, { pRange, 200 }, { pPunch, 80 }, { pCrunch, 70 }, { pSlam, 65 } } },
            // 1.11: after Lowender: two subharmonics, a gate, a drive and a low-pass, in three bands
            { "Smooth Bass Reinforcement", { { pSub, 90 }, { pDeep, 20 }, { pUp, 0 }, { pGrit, 0 }, { pGate, -55 }, { pDrive, 15 }, { pOutLp, 220 }, { pBand, 1 }, { pLock, 70 } } },
            { "Kick Support",    { { pSub, 100 }, { pDeep, 50 }, { pUp, 0 }, { pGate, -50 }, { pDrive, 10 }, { pOutLp, 120 }, { pBand, 0 } } },
            { "Growling Bass",   { { pSub, 70 }, { pDeep, 20 }, { pUp, 20 }, { pGate, -55 }, { pDrive, 60 }, { pOutLp, 400 }, { pBand, 1 } } },
            { "Voice of the Deep", { { pSub, 80 }, { pDeep, 30 }, { pUp, 10 }, { pGate, -55 }, { pDrive, 30 }, { pOutLp, 300 }, { pBand, 2 } } },
            { "Clean Sub Only",  { { pSub, 100 }, { pDeep, 0 }, { pUp, 0 }, { pGrit, 0 }, { pGate, -60 }, { pDrive, 0 }, { pOutLp, 90 }, { pBand, 0 }, { pSubOnly, 1 } } },
            { "Cinematic Hammer", { { pWeight, 95 }, { pSub, 110 }, { pDeep, 100 }, { pUp, 15 }, { pRange, 100 }, { pSquash, 70 }, { pPunch, 45 }, { pSlam, 90 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pWeight: return "How much weight is added. Everything below is made from your own sound's pitch, so it always stays in tune with it.";
            case pSub: return "One octave down: a low note locked to your sound's pitch that follows its volume and shape. Works on bass, voices, booms and hits alike.";
            case pDeep: return "Two octaves down. Huge, felt more than heard. Needs a system that reaches below 40 Hz; the Floor keeps it from wasting energy under that.";
            case pUp: return "One octave up: the same note an octave higher, so the weight is audible on small speakers and phones too.";
            case pBite: return "An extra overtone (an octave and a fifth up) for edge and growl.";
            case pGrit: return "Saturates the low notes so they carry harmonics. More grit is more aggression and presence.";
            case pRange: return "The highest pitch it listens to. Booms and kicks: 80-120 Hz. Bass: 150. Male voices: 250. Female voices and screams: 400+. Too high and it can lock onto overtones.";
            case pFloor: return "Nothing is made below this pitch. Raise it for small systems; lower it for a club or cinema.";
            case pFold: return "When the sub would land under the Floor (a kick around 48 Hz, a low bass note), it is faded out and its weight goes to the octave above and the fifth, which can be heard. 0% switches this off.";
            case pGate: return "Below this level nothing is generated, so hiss and room noise don't grow a rumble.";
            case pPhase: return "Slides the new notes against your own bass (a time shift inside one cycle; the sound repeats after 180). Pick the setting that sounds fullest and punchiest; it changes the peak level a little.";
            case pLock: return "Keeps the sound from getting louder: the added weight is held back whenever it would push the peaks above the peaks of your original sound (100% = no higher; 1% = up to 6 dB higher). 0% is off.";
            case pDelta: return "Plays only what the plugin is changing: the processed sound minus the original, lined up in time. Whatever it leaves alone is silent. A way to hear exactly what it does.";
            case pShape: return "The shape of the Sub and Deep notes. 0% is a pure sine (huge on a big system, quiet on a small one). Higher blends in the odd overtones of a square wave, the buzzy synth-like sub of an analog octave pedal, so it is heard on laptops and in a dense mix.";
            case pSustain: return "Holds the Sub and Deep at the level of the note's peak instead of letting them fade with it, for a thick, steady sub (the sub still stops when the sound goes under the Gate). Level Lock can still hold it back.";
            case pWobble: return "Makes the tracking imperfect, like an analog pedal: the sub flutters a little and sometimes stumbles at the start of a note. Always the same for the same sound, so renders repeat.";
            case pSquash: return "Squashes the low, middle and high of the whole sound separately (a three-band compressor), so a hit gets dense and heavy instead of just louder. 0 is off. Slam raises it too.";
            case pPunch: return "Pushes the front of every hit forward so the squash does not flatten the attack. 0 is off. Slam raises it too.";
            case pCrunch: return "Adds a crunchy, aggressive edge to the middle, like Matterize's Crunch. 0 is off. Slam raises it too.";
            case pSlam: return "One control for intensity: it raises Squash, Punch and Crunch together and pushes the sound into the ceiling, so a boom hits like a wall. 0 is the old Behemoth. The ceiling still holds the top.";
            case pOutLp: return "A low-pass on the new notes only (your own sound is not touched): it shaves off the highs of the drive and leaves a smooth low end. All the way up, it is off.";
            case pBand: return "Which frequencies it follows: Low (half the Range: booms and kicks), Mid (the Range as set) or High (twice the Range: voices and bass guitars). Behemoth finds the pitch inside that band and makes the notes below it.";
            case pDrive: return "Saturates the dry sound and the new notes together, so they intermodulate like a pedal's circuit. Scaled to the sound's own level: it changes the colour, not the loudness.";
            case pSubOnly: return "Hear only the added weight, to tune Range and Phase.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
