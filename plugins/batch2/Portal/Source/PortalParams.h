#pragma once

// Portal parameter table and presets.

#include "SkParams.h"

namespace prt
{
    enum ParamIndex
    {
        pCrossing, pMode, pRealm, pWarp,
        pDir, pDist, pHeight,
        pGateDir, pGateDist,
        pOrbit, pRate, pSync, pHold,
        pDoppler, pRoom, pWidth, pOutput, pCeiling,
        // 1.4: the crossing sweeps your sound through the gate, and comes out somewhere else
        pPull, pRise, pWorm, pExitDir, pExitDist,
        // 1.6: Crossing as a transition (one-shot automation)
        pTLen, pTUnit, pTBars, pTCurve, pTDir, pStartHost,
        pStrange,                                     // 1.11: how torn the realm is (new realms are choices 5 to 7)
        kNumParams
    };

    // cmdCross is the same command as cmdTeleport: the one CROSS button plays the transition in Transition mode
    // and the teleport in the other modes.
    enum Command { cmdTeleport = 0, cmdCross = 0 };

    // Hold: Crossing is where you set it. Loop: it swings in and out by itself.
    // Teleport: pulled in, held, thrown back (on the button, or on every input hit).
    inline const char* const kModes[]    = { "Hold", "Loop", "Teleport", "Teleport on Hits", "Transition" };
    inline const char* const kRealms[]   = { "Void", "Drowned", "Ethereal", "Burning", "Mirror", "Shattered", "Inverted", "Dreaming" };
    inline const char* const kSyncs[]    = { "Free", "1 Bar", "2 Bars", "4 Bars", "8 Bars", "16 Bars" };
    inline const char* const kLenUnits[] = { "Seconds", "Bars" };
    inline const char* const kCurves[]   = { "Linear", "Ease In", "Ease Out", "S-Curve", "Slam" };
    inline const char* const kTDirs[]    = { "To the other world", "Back to our world", "There and back" };

    inline sk::ParamInfo hidden (sk::ParamInfo p) { p.automatable = false; return p; }

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("crossing",   "Crossing",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("mode",       "Mode",          kModes, 0),
        sk::choice ("realm",      "Realm",         kRealms, 0),
        sk::cont   ("warp",       "Warp",          0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),
        sk::cont   ("dir",        "Direction",     -180.0f, 180.0f, 1.0f, -45.0f, 0, "deg"),
        sk::cont   ("dist",       "Distance",      0.4f, 28.0f, 0.01f, 5.7f, 2, "m", 6.0f),
        sk::cont   ("height",     "Height",        -30.0f, 60.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont   ("gateDir",    "Gate Direction", -180.0f, 180.0f, 1.0f, 40.0f, 0, "deg"),
        sk::cont   ("gateDist",   "Gate Distance", 0.4f, 28.0f, 0.01f, 7.8f, 2, "m", 6.0f),
        sk::cont   ("orbit",      "Orbit",         -4.0f, 4.0f, 1.0f, 0.0f, 0, "turns"),
        sk::cont   ("rate",       "Loop Time",     0.5f, 60.0f, 0.01f, 8.0f, 2, "s", 6.0f),
        sk::choice ("sync",       "Tempo Sync",    kSyncs, 0),
        sk::cont   ("hold",       "Time Inside",   0.1f, 6.0f, 0.01f, 1.2f, 2, "s", 1.0f),
        sk::toggle ("doppler",    "Doppler", true),
        sk::cont   ("room",       "Our World",     0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("width",      "Width",         0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("output",     "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",    "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("pull",       "Pull Time",     0.3f, 4.0f, 0.01f, 1.2f, 2, "s", 1.2f),
        sk::cont   ("rise",       "Generated Layer", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("worm",       "Wormhole",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("exitDir",    "Exit Direction", -180.0f, 180.0f, 1.0f, 70.0f, 0, "deg"),
        sk::cont   ("exitDist",   "Exit Distance", 0.4f, 28.0f, 0.01f, 5.0f, 2, "m", 6.0f),
        // 1.6: the transition (appended: sessions saved before still load)
        sk::cont   ("tlen",       "Transition Length", 0.5f, 30.0f, 0.01f, 4.0f, 2, "s", 6.0f),
        sk::choice ("tunit",      "Length Unit",   kLenUnits, 0),
        sk::cont   ("tbars",      "Bars",          1.0f, 16.0f, 1.0f, 4.0f, 0, "bars"),
        sk::choice ("tcurve",     "Curve",         kCurves, 3),
        sk::choice ("tdir",       "Transition Direction", kTDirs, 0),
        sk::toggle ("starthost",  "Start with Host", false),
        sk::cont   ("strange",    "Strange",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
    };

    //==========================================================================
    // The transition, shared by the engine and the map so they always agree.
    // Seconds of the whole transition (Bars use the host tempo, four beats to a bar).
    inline double transitionSeconds (double lenS, int unit, double bars, double bpm)
    {
        return unit == 1 ? bars * 240.0 / (bpm > 1.0 ? bpm : 120.0) : lenS;
    }

    // One leg's shape: 0 at the start, 1 at the end.
    inline double curveShape (int curve, double u)
    {
        u = u < 0.0 ? 0.0 : (u > 1.0 ? 1.0 : u);
        switch (curve)
        {
            case 1:  return u * u;                              // ease in
            case 2:  return 1.0 - (1.0 - u) * (1.0 - u);        // ease out
            case 3:  return u * u * (3.0 - 2.0 * u);            // s-curve
            case 4:                                             // slam: a slow build, then sudden
            {
                const double k = 0.82;
                if (u < k) { const double w = u / k; return 0.18 * w * w * w; }
                const double w = (u - k) / (1.0 - k);
                return 0.18 + 0.82 * (1.0 - (1.0 - w) * (1.0 - w));
            }
            default: return u;
        }
    }

    // Crossing (0 = our side, 1 = the far side) at u (0..1) through the transition.
    // leg: 0 going across, 1 resting on the far side, 2 coming back.
    struct TrPoint { double s; int leg; };
    inline TrPoint transitionShape (int dir, int curve, double u, double holdFrac)
    {
        u = u < 0.0 ? 0.0 : (u > 1.0 ? 1.0 : u);
        if (dir == 0) return { curveShape (curve, u), 0 };
        if (dir == 1) return { 1.0 - curveShape (curve, u), 2 };
        const double h = holdFrac < 0.0 ? 0.0 : (holdFrac > 0.9 ? 0.9 : holdFrac), m = (1.0 - h) * 0.5;
        if (u < m)     return { curveShape (curve, u / m), 0 };
        if (u < m + h) return { 1.0, 1 };
        return { 1.0 - curveShape (curve, (u - m - h) / m), 2 };
    }

    // How much of the length There and back spends on the far side (Time Inside, at most 80 %).
    inline double transitionHoldFrac (double holdS, double lenS)
    {
        const double f = holdS / (lenS > 0.05 ? lenS : 0.05);
        return f > 0.8 ? 0.8 : f;
    }

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Circle the Listener",   { { pOrbit, 1 }, { pRate, 6 }, { pDist, 5 } } },
            { "Into the Void",         { { pMode, 1 }, { pRealm, 0 }, { pDir, -30 }, { pDist, 6 }, { pGateDir, 0 }, { pGateDist, 9 }, { pRate, 10 } } },
            { "Drowned Gate",          { { pMode, 1 }, { pRealm, 1 }, { pDir, -30 }, { pDist, 6 }, { pGateDir, 0 }, { pGateDist, 8 }, { pRate, 12 } } },
            { "Ethereal Orbit",        { { pRealm, 2 }, { pCrossing, 45 }, { pOrbit, 1 }, { pRate, 14 }, { pDist, 6 }, { pGateDist, 1.5f }, { pHeight, 20 } } },
            { "Through the Fire",      { { pMode, 1 }, { pRealm, 3 }, { pDir, -30 }, { pDist, 6 }, { pGateDir, 0 }, { pGateDist, 8 }, { pRate, 4 } } },
            { "Mirror Walk",           { { pRealm, 4 }, { pCrossing, 60 }, { pOrbit, 1 }, { pRate, 20 }, { pDist, 8 } } },
            { "Teleport: Void",        { { pMode, 2 }, { pRealm, 0 }, { pHold, 1.5f } } },
            { "Teleport on Hits",      { { pMode, 3 }, { pRealm, 2 }, { pHold, 0.4f } } },
            { "Bar-Synced Orbit",      { { pOrbit, 1 }, { pSync, 2 }, { pDist, 4 } } },
            { "Far and High",          { { pDir, 22 }, { pDist, 16 }, { pHeight, 40 }, { pRoom, 50 } } },
            // our world
            { "Whisper in Your Ear",   { { pDir, -69 }, { pDist, 0.85f }, { pHeight, 5 }, { pRoom, 5 } } },
            { "Behind You",            { { pDir, 153 }, { pDist, 3.4f }, { pRoom, 20 } } },
            { "Fly-By",                { { pOrbit, 1 }, { pDist, 14 }, { pRate, 3 }, { pRoom, 15 } } },
            { "Slow Orbit Overhead",   { { pOrbit, 1 }, { pDist, 3 }, { pRate, 24 }, { pHeight, 50 } } },
            { "Lost in the Woods",     { { pOrbit, -1 }, { pDist, 8 }, { pRate, 30 }, { pRoom, 45 } } },
            // the realms
            { "Ghost Passing Through", { { pMode, 1 }, { pRealm, 2 }, { pDir, 180 }, { pDist, 6 }, { pGateDir, 0 }, { pGateDist, 3 }, { pRate, 7 }, { pWarp, 70 } } },
            { "Swallowed by the Void", { { pCrossing, 100 }, { pRealm, 0 }, { pDir, 0 }, { pDist, 8 }, { pGateDir, 0 }, { pGateDist, 8 }, { pWarp, 100 } } },
            { "Fire Gate",             { { pCrossing, 100 }, { pRealm, 3 }, { pGateDir, 22 }, { pGateDist, 5.4f }, { pWarp, 90 }, { pRoom, 15 } } },
            { "Burning Orbit",         { { pCrossing, 80 }, { pRealm, 3 }, { pOrbit, 1 }, { pRate, 9 }, { pGateDist, 5 }, { pWarp, 85 } } },
            { "Hell Beckons",          { { pMode, 2 }, { pRealm, 3 }, { pHold, 2.5f }, { pGateDir, 0 }, { pGateDist, 6 }, { pWarp, 100 } } },
            { "Under the Lake",        { { pMode, 1 }, { pRealm, 1 }, { pGateDir, 180 }, { pGateDist, 4 }, { pRate, 16 }, { pHeight, -20 } } },
            { "Heaven's Door",         { { pMode, 2 }, { pRealm, 2 }, { pHold, 3 }, { pGateDir, 0 }, { pGateDist, 7 }, { pHeight, 45 }, { pWarp, 100 } } },
            { "Mirror Stutter",        { { pMode, 3 }, { pRealm, 4 }, { pHold, 0.25f }, { pWarp, 90 } } },
            { "Synced Gate Run",       { { pMode, 1 }, { pRealm, 0 }, { pSync, 3 }, { pDir, -40 }, { pDist, 7 }, { pGateDir, 0 }, { pGateDist, 1 } } },
            // ---- 1.4: the crossing sweeps your sound through the gate (press PORTAL, or Teleport on Hits)
            { "Void Crossing",         { { pRealm, 0 }, { pPull, 1.8f }, { pHold, 1.4f }, { pRise, 0 }, { pWorm, 60 }, { pExitDir, 110 }, { pExitDist, 6 }, { pGateDir, 0 }, { pGateDist, 8 } } },
            { "Drowned Crossing",      { { pRealm, 1 }, { pPull, 1.5f }, { pHold, 1.6f }, { pRise, 0 }, { pWorm, 55 }, { pExitDir, -120 }, { pExitDist, 5 }, { pGateDir, 20 }, { pGateDist, 7 } } },
            { "Ethereal Ascension",    { { pRealm, 2 }, { pPull, 2.4f }, { pHold, 1.0f }, { pRise, 0 }, { pWorm, 40 }, { pExitDir, 0 }, { pExitDist, 8 }, { pHeight, 30 }, { pGateDist, 6 } } },
            { "Burning Gate Slam",     { { pRealm, 3 }, { pPull, 0.7f }, { pHold, 0.8f }, { pRise, 0 }, { pWorm, 45 }, { pExitDir, 160 }, { pExitDist, 4 }, { pGateDir, -15 }, { pGateDist, 6 } } },
            { "Mirror Wormhole",       { { pRealm, 4 }, { pPull, 1.2f }, { pHold, 1.2f }, { pRise, 0 }, { pWorm, 90 }, { pExitDir, -150 }, { pExitDist, 9 } } },
            { "Arrive Behind You",     { { pRealm, 0 }, { pPull, 1.0f }, { pHold, 0.6f }, { pRise, 0 }, { pWorm, 100 }, { pExitDir, 180 }, { pExitDist, 1.2f }, { pGateDist, 10 } } },
            { "Gate on Every Hit",  { { pMode, 3 }, { pRealm, 2 }, { pPull, 0.5f }, { pHold, 0.3f }, { pRise, 0 }, { pWorm, 35 }, { pExitDir, 90 }, { pExitDist, 4 } } },
            // ---- 1.6: transitions (press CROSS, or automate it)
            { "Gate Slam",             { { pMode, 4 }, { pRealm, 0 }, { pTLen, 2.5f }, { pTCurve, 4 }, { pTDir, 0 }, { pRise, 0 }, { pWorm, 20 }, { pGateDir, 0 }, { pGateDist, 6 }, { pWarp, 100 } } },
            { "Burning Ascent",         { { pMode, 4 }, { pRealm, 3 }, { pTLen, 6 }, { pTCurve, 1 }, { pTDir, 0 }, { pRise, 0 }, { pWorm, 0 }, { pGateDir, 20 }, { pGateDist, 5 }, { pWarp, 100 }, { pRoom, 15 } } },
            { "Drowned Cut",           { { pMode, 4 }, { pRealm, 1 }, { pTLen, 1.2f }, { pTCurve, 3 }, { pTDir, 0 }, { pRise, 0 }, { pWorm, 30 }, { pGateDir, -30 }, { pGateDist, 7 }, { pWarp, 100 } } },
            { "Mirror Flip",           { { pMode, 4 }, { pRealm, 4 }, { pTLen, 3 }, { pTCurve, 3 }, { pTDir, 2 }, { pHold, 0.8f }, { pRise, 0 }, { pWorm, 40 }, { pGateDir, 60 }, { pGateDist, 4 }, { pWarp, 100 } } },
            { "Void Fade Out",         { { pMode, 4 }, { pRealm, 0 }, { pTLen, 8 }, { pTCurve, 2 }, { pTDir, 0 }, { pRise, 0 }, { pWorm, 0 }, { pGateDir, 0 }, { pGateDist, 12 }, { pWarp, 100 }, { pRoom, 40 } } },
            { "There and Back",        { { pMode, 4 }, { pRealm, 2 }, { pTLen, 6 }, { pTCurve, 3 }, { pTDir, 2 }, { pHold, 1.5f }, { pRise, 0 }, { pWorm, 35 }, { pGateDir, 0 }, { pGateDist, 6 }, { pHeight, 20 } } },
            { "Return to the Light",   { { pMode, 4 }, { pRealm, 0 }, { pTLen, 3 }, { pTCurve, 4 }, { pTDir, 1 }, { pRise, 0 }, { pWorm, 25 }, { pGateDir, 0 }, { pGateDist, 8 }, { pWarp, 100 } } },
            { "Eight Bar Ascent",      { { pMode, 4 }, { pRealm, 2 }, { pTUnit, 1 }, { pTBars, 8 }, { pTCurve, 1 }, { pTDir, 0 }, { pRise, 0 }, { pWorm, 0 }, { pGateDir, 0 }, { pGateDist, 4 }, { pHeight, 40 }, { pWarp, 100 } } },
            // 1.11: the three new realms, and Strange
            { "Shattered Gate",        { { pCrossing, 100 }, { pRealm, 5 }, { pGateDir, 30 }, { pGateDist, 5 }, { pWarp, 100 }, { pRoom, 20 } } },
            { "Shattered Orbit",       { { pCrossing, 80 }, { pRealm, 5 }, { pOrbit, 2 }, { pRate, 7 }, { pGateDist, 4 }, { pWarp, 90 }, { pStrange, 35 } } },
            { "Upside Down",           { { pCrossing, 100 }, { pRealm, 6 }, { pGateDir, 150 }, { pGateDist, 6 }, { pWarp, 100 }, { pStrange, 20 } } },
            { "Inverted Teleport",     { { pMode, 2 }, { pRealm, 6 }, { pHold, 1.6f }, { pGateDir, 0 }, { pGateDist, 7 }, { pWarp, 100 } } },
            { "Lucid Dream",           { { pCrossing, 100 }, { pRealm, 7 }, { pGateDir, 0 }, { pGateDist, 8 }, { pHeight, 25 }, { pWarp, 100 }, { pRoom, 40 } } },
            { "Dream Loop",            { { pMode, 1 }, { pRealm, 7 }, { pRate, 14 }, { pGateDist, 6 }, { pWarp, 100 }, { pStrange, 30 } } },
            { "Wrong Void",            { { pCrossing, 100 }, { pRealm, 0 }, { pGateDist, 9 }, { pWarp, 100 }, { pStrange, 80 } } },
            { "Strange Fire",          { { pCrossing, 100 }, { pRealm, 3 }, { pGateDir, 22 }, { pGateDist, 5 }, { pWarp, 100 }, { pStrange, 70 } } },
            { "Bell Water",            { { pCrossing, 100 }, { pRealm, 1 }, { pGateDir, 180 }, { pGateDist, 4 }, { pWarp, 100 }, { pStrange, 100 } } },
            { "Glass Transition",      { { pMode, 4 }, { pRealm, 5 }, { pTLen, 3 }, { pTCurve, 3 }, { pTDir, 2 }, { pHold, 0.8f }, { pRise, 0 }, { pWorm, 40 }, { pGateDist, 6 }, { pWarp, 100 }, { pStrange, 40 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pCrossing: return "How far across you are: 0 is our world, 100 is deep in the other realm, with the sound pulled in to the gate. Automate it. In Transition mode it is the near side the transition starts from or comes back to.";
            case pMode: return "Hold: Crossing stays where you set it. Loop: the sound swings in and out by itself. Teleport: pulled into the gate, held, thrown back (button, or on every input hit). Transition: CROSS (or the host starting) plays one crossing of the length and curve you choose, on whatever is playing through the track.";
            case pRealm: return "What's on the other side of the gate. Crossing warps the sound.";
            case pStrange: return "Tears whatever the realm is doing: a slipping, drifting tape and a wandering ring modulator that turn the sound inharmonic and bell-like. Works in every realm. 0 is off.";
            case pWarp: return "How strongly the other realm changes the sound.";
            case pDir: return "Where the sound is: 0 ahead, negative left, positive right, 180 behind (drag it on the map).";
            case pDist: return "How far away the sound is.";
            case pHeight: return "How high the sound is (heard in binaural and surround).";
            case pGateDir: return "Which way the gate stands (drag it on the map).";
            case pGateDist: return "How far away the gate stands. Crossing pulls the sound toward it.";
            case pOrbit: return "Spin the sound around you: whole turns per Loop Time (negative = the other way).";
            case pRate: return "How long one loop takes: the Orbit turns and the Loop mode swing (when not synced).";
            case pSync: return "Lock the loop to the host's tempo.";
            case pHold: return "Teleport: how long the sound stays on the other side. Transition, There and back: how long it rests on the far side (at most 80 % of the length).";
            case pPull: return "How long the pull into the gate takes (the rise). The way back out takes half as long.";
            case pRise: return "Off (0) by default: the crossing only transforms your sound (a rising, then falling, resonant sweep of the input, the wormhole, the realm). Raise it to add an optional synthesised layer on top: a noise and tone rise, a boom as it crosses and a whoosh on arrival. Silent input stays silent only at 0.";
            case pWorm: return "The wormhole: inside the crossing your sound is pitched down, smeared and sent round a tunnel; and it comes out at the Exit instead of where it went in, then drifts home. 0 is no tunnel and the same place.";
            case pExitDir: return "Where the sound comes out of the gate (0 ahead, 180 behind). Scaled by Wormhole.";
            case pExitDist: return "How far away it comes out. Scaled by Wormhole.";
            case pTLen: return "How long the transition takes, in seconds (when Length Unit is Seconds).";
            case pTUnit: return "Measure the transition in seconds or in bars of the host tempo (120 BPM when the host does not say).";
            case pTBars: return "Bars of the host tempo the transition lasts (four beats to a bar), when Length Unit is Bars.";
            case pTCurve: return "How Crossing moves: Linear; Ease In (slow start); Ease Out (slow end); S-Curve (slow at both ends); Slam (a slow build, then sudden).";
            case pTDir: return "To the other world: 0 to 100 %. Back to our world: 100 to 0 %. There and back: across, rest on the far side for Time Inside, and back. Afterwards Crossing rests at the end value.";
            case pStartHost: return "Start the transition by itself every time the host starts playing (Transition mode).";
            case pDoppler: return "Pitch bends as the sound flies towards or away from you.";
            case pRoom: return "How much of our world's room you hear (more as the sound gets farther away).";
            case pWidth: return "Keeps a stereo input wide instead of one point.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
