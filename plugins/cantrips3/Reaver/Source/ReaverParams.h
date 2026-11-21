#pragma once

// Reaver parameter table and presets. An effect only: it never makes a sound of its own.

#include "SkParams.h"
#include <vector>

namespace rvr
{
    enum ParamIndex
    {
        pSwing, pTrigger, pPos, pTime, pSync, pDiv, pRest, pSens, pHold,
        pN0x, pN0y, pN1x, pN1y, pN2x, pN2y, pN3x, pN3y,       // the four path nodes, metres (you stand at 0, 0; up is ahead)
        pDoppler, pKinetic, pWeight, pEdge, pWhip, pSweep,
        pSuck, pGap, pDepth,
        pMix, pOutput,
        pMomentum, pWindow, pFatigue, pAlternate,   // 1.7.0 (last in the table): a fight builds up, and tires
        kNumParams
    };

    enum Command { cmdFire = 0 };
    enum Swing { sCleaver = 0, sRapier, sPolearm, sFlail, sRiser };
    enum Trigger { tLoop = 0, tFire = 1, tScrub = 2 };

    inline const char* const kSwingNames[5] = { "Cleaver", "Rapier", "Polearm", "Flail", "Riser" };
    inline const char* const kAltNames[3] = { "Off", "Left-Right", "Random" };
    inline const char* const kTriggerNames[3] = { "Loop", "On Hit", "Scrub" };
    inline const char* const kDivNames[6] = { "1/16", "1/8", "1/4", "1/2", "1 Bar", "2 Bars" };
    inline constexpr double kDivBeats[6] = { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("swing",   "Swing",          kSwingNames, 0),
        sk::choice ("trigger", "Trigger",        kTriggerNames, 0),
        sk::cont ("pos",       "Position",       0.0f, 100.0f, 0.1f, 50.0f, 1, "%"),
        sk::cont ("time",      "Swing Time",     80.0f, 4000.0f, 1.0f, 700.0f, 0, "ms", 600.0f),
        sk::toggle ("sync",    "Tempo Sync", false),
        sk::choice ("div",     "Note Length",    kDivNames, 2),
        sk::cont ("rest",      "Rest",           0.0f, 3000.0f, 1.0f, 300.0f, 0, "ms", 500.0f),
        sk::cont ("sens",      "Sensitivity",    0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont ("hold",      "Holdoff",        20.0f, 1500.0f, 1.0f, 250.0f, 0, "ms", 300.0f),
        sk::cont ("n0x",       "Start X",       -4.0f, 4.0f, 0.01f, -3.5f, 2, "m"),
        sk::cont ("n0y",       "Start Y",       -4.0f, 4.0f, 0.01f, -1.2f, 2, "m"),
        sk::cont ("n1x",       "Bend 1 X",      -4.0f, 4.0f, 0.01f, -1.5f, 2, "m"),
        sk::cont ("n1y",       "Bend 1 Y",      -4.0f, 4.0f, 0.01f, 1.8f, 2, "m"),
        sk::cont ("n2x",       "Bend 2 X",      -4.0f, 4.0f, 0.01f, 1.5f, 2, "m"),
        sk::cont ("n2y",       "Bend 2 Y",      -4.0f, 4.0f, 0.01f, 1.8f, 2, "m"),
        sk::cont ("n3x",       "End X",         -4.0f, 4.0f, 0.01f, 3.5f, 2, "m"),
        sk::cont ("n3y",       "End Y",         -4.0f, 4.0f, 0.01f, -1.2f, 2, "m"),
        sk::cont ("doppler",   "Doppler",        0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont ("kinetic",   "Kinetic",        0.0f, 100.0f, 1.0f, 75.0f, 0, "%"),
        sk::cont ("weight",    "Weight",         0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("edge",      "Edge",           0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("whip",      "Whip",           0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("sweep",     "Sweep",          0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("suck",      "Suction",        0.0f, 1500.0f, 1.0f, 0.0f, 0, "ms", 400.0f),
        sk::cont ("gap",       "Gap",            0.0f, 60.0f, 0.5f, 0.0f, 1, "ms"),
        sk::cont ("depth",     "Gap Depth",      0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("mix",       "Mix",            0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("output",    "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("momentum",  "Momentum",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("window",    "Combo Window",   0.5f, 6.0f, 0.1f, 2.0f, 1, "s"),
        sk::cont ("fatigue",   "Fatigue",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("alt",     "Alternate",      kAltNames, 0),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Heavy Cleaver",    {} },
            { "Slow Cleave",      { { pTime, 1600 }, { pWeight, 80 }, { pDoppler, 80 } } },
            { "Swift Rapier",     { { pSwing, sRapier }, { pTime, 380 }, { pEdge, 85 }, { pWhip, 65 }, { pWeight, 20 } } },
            { "Whip Crack",       { { pSwing, sRapier }, { pTime, 220 }, { pEdge, 100 }, { pWhip, 100 }, { pSweep, 55 }, { pWeight, 10 } } },
            { "Polearm Spin",     { { pSwing, sPolearm }, { pTime, 1100 }, { pDoppler, 85 } } },
            { "Flail Orbit",      { { pSwing, sFlail }, { pTime, 1800 }, { pDoppler, 90 }, { pWeight, 65 } } },
            { "Strike With Suction", { { pSwing, sRiser }, { pTrigger, tFire }, { pTime, 900 }, { pSuck, 600 }, { pGap, 30 }, { pDepth, 100 } } },
            { "Slash On Hit",     { { pTrigger, tFire }, { pTime, 450 }, { pEdge, 75 } } },
            { "Big Swing, Clean Gap", { { pTrigger, tFire }, { pTime, 1200 }, { pSuck, 350 }, { pGap, 40 }, { pWeight, 80 } } },
            { "Blade Loop 1/4",   { { pSync, 1 }, { pDiv, 2 }, { pRest, 250 } } },
            { "Fan Loop 1/8",     { { pSwing, sRapier }, { pSync, 1 }, { pDiv, 1 }, { pRest, 120 } } },
            { "Scrub Pad",        { { pTrigger, tScrub }, { pKinetic, 100 } } },
            { "Subtle Air",       { { pDoppler, 40 }, { pKinetic, 50 }, { pWeight, 25 }, { pEdge, 35 }, { pWhip, 15 }, { pSweep, 15 }, { pMix, 70 } } },
            { "Combo Chain",      { { pTrigger, tFire }, { pTime, 520 }, { pMomentum, 80 }, { pWindow, 2.0f }, { pAlternate, 1 } } },
            { "Desperate Flurry", { { pTrigger, tFire }, { pTime, 420 }, { pMomentum, 40 }, { pFatigue, 80 }, { pAlternate, 2 }, { pWindow, 3.0f } } },
            { "Wide Pass",        { { pN0x, -4 }, { pN0y, 0.5f }, { pN1x, -2 }, { pN1y, 2.2f }, { pN2x, 2 }, { pN2y, 2.2f }, { pN3x, 4 }, { pN3y, 0.5f }, { pTime, 1000 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pSwing:   return "How the swing moves along its path. Cleaver: slow wind-up, a violent snap at the end, a dragged tail. Rapier: a tight, razor-sharp whip. Polearm: two passes by you, forward and back. Flail: it spins round you, faster and faster. Riser: it gathers speed toward the hit.";
            case pTrigger: return "Loop: swings over and over (with a Rest between). On Hit: your sound starts a swing when it gets loud, and the swing plays once. Scrub: you hold the swing still at Position (or automate it) and the sound is placed there.";
            case pPos:     return "Scrub: where on the path the sound is, 0 to 100 %. Moving it fast is a fast swing.";
            case pTime:    return "How long one swing lasts.";
            case pSync:    return "Loop and On Hit swing lengths follow the host tempo (Note Length), and Loop locks to the song position.";
            case pDiv:     return "Tempo sync: how long one swing cycle is.";
            case pRest:    return "Loop: silence after each swing, before the next one starts.";
            case pSens:    return "On Hit: how loud (against the sound's recent level) it must get to start a swing.";
            case pHold:    return "On Hit: after a swing starts, how long to ignore more hits.";
            case pN0x: case pN0y: return "The first point of the path, in metres. You stand at 0, 0 and up is ahead of you. Drag the points on the circle.";
            case pN1x: case pN1y: case pN2x: case pN2y: return "A bend of the path (a curve, not a corner). Drag it on the circle.";
            case pN3x: case pN3y: return "The last point of the path: where the swing ends. In a swing with Suction or Gap, this is the moment of the hit.";
            case pDoppler: return "How much of the true pitch bend you hear as the sound rushes past: a swing toward you goes up, away goes down.";
            case pKinetic: return "How much loudness follows speed: at 100 % the swing is loudest when it is fastest and fades at either end.";
            case pWeight:  return "Low end that swells as the swing comes close: the push of air from something heavy.";
            case pEdge:    return "High end that opens as the swing speeds up: the cutting edge.";
            case pWhip:    return "A short chirp (the highs smeared in time) that grows with speed: the crack of a whip or a thin blade.";
            case pSweep:   return "A bright band that sweeps up the spectrum with the speed: the 'whoosh' vowel.";
            case pSuck:    return "The last stretch before the hit: the sound swells and brightens as if the air is pulled in. 0 = off.";
            case pGap:     return "A short hole in the sound right before the hit, so a hit sound on another track lands clean.";
            case pDepth:   return "How deep the gap is.";
            case pMomentum: return "A combo builds: every swing that follows another within the Combo Window is a little faster, heavier (more low end) and sharper than the last, up to the fifth. 0 = every swing is the same.";
            case pWindow:   return "How long after one swing starts the next still counts as part of the combo. A longer pause starts again from the first swing.";
            case pFatigue:  return "Swinging a lot tires the arm: swings come slower, duller and a little softer, and the Gap lasts longer. It builds with how often you swing and fades in a few seconds of rest. 0 = never tires.";
            case pAlternate: return "Left-Right: every other swing runs the path mirrored, as a back-hand does. Random: each swing picks a side by chance (the same every time you press play).";
            case pMix:     return "Original sound against the swing. At 100 % you hear only the swing, so between swings (On Hit, Loop's rest) it is silent.";
            case pOutput:  return "Output level.";
            default:       return "";
        }
    }
}
