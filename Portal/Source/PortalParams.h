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
        kNumParams
    };

    enum Command { cmdTeleport = 0 };

    // Hold: Crossing is where you set it. Loop: it swings in and out by itself.
    // Teleport: pulled in, held, thrown back (on the button, or on every input hit).
    inline const char* const kModes[]    = { "Hold", "Loop", "Teleport", "Teleport on Hits" };
    inline const char* const kRealms[]   = { "Void", "Drowned", "Ethereal", "Burning", "Mirror" };
    inline const char* const kSyncs[]    = { "Free", "1 Bar", "2 Bars", "4 Bars", "8 Bars", "16 Bars" };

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
    };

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
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pCrossing: return "How far across you are: 0 is our world, 100 is deep in the other realm, with the sound pulled in to the gate. Automate it.";
            case pMode: return "Hold: Crossing stays where you set it. Loop: the sound swings in and out by itself. Teleport: pulled into the gate, held, thrown back (button, or on every input hit).";
            case pRealm: return "What's on the other side of the gate. Crossing warps the sound.";
            case pWarp: return "How strongly the other realm changes the sound.";
            case pDir: return "Where the sound is: 0 ahead, negative left, positive right, 180 behind (drag it on the map).";
            case pDist: return "How far away the sound is.";
            case pHeight: return "How high the sound is (heard in binaural and surround).";
            case pGateDir: return "Which way the gate stands (drag it on the map).";
            case pGateDist: return "How far away the gate stands. Crossing pulls the sound toward it.";
            case pOrbit: return "Spin the sound around you: whole turns per Loop Time (negative = the other way).";
            case pRate: return "How long one loop takes: the Orbit turns and the Loop mode swing (when not synced).";
            case pSync: return "Lock the loop to the host's tempo.";
            case pHold: return "Teleport: how long the sound stays on the other side.";
            case pDoppler: return "Pitch bends as the sound flies towards or away from you.";
            case pRoom: return "How much of our world's room you hear (more as the sound gets farther away).";
            case pWidth: return "Keeps a stereo input wide instead of one point.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
