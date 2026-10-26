#pragma once

// Portal parameter table and presets.

#include "SkParams.h"

namespace prt
{
    enum ParamIndex
    {
        pMode, pX, pY, pHeight,
        pRealm, pPortalX, pPortalY, pPortalSize, pWarp,
        pPath, pRate, pSync, pRadius,
        pHold, pTrigger,
        pDoppler, pRoom, pWidth, pOutput, pCeiling,
        kNumParams
    };

    enum Command { cmdTeleport = 0 };

    inline const char* const kModes[]    = { "Drag", "Path", "Teleport" };
    inline const char* const kRealms[]   = { "Void", "Drowned", "Ethereal", "Burning", "Mirror" };
    inline const char* const kPaths[]    = { "Circle", "Figure Eight", "Through the Portal", "Wander" };
    inline const char* const kSyncs[]    = { "Free", "1 Bar", "2 Bars", "4 Bars", "8 Bars", "16 Bars" };
    inline const char* const kTriggers[] = { "Button", "Input Hits" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("mode",       "Mode",          kModes, 0),
        sk::cont   ("x",          "Left / Right",  -20.0f, 20.0f, 0.01f, -4.0f, 2, "m"),
        sk::cont   ("y",          "Back / Front",  -20.0f, 20.0f, 0.01f, 4.0f, 2, "m"),
        sk::cont   ("height",     "Height",        -30.0f, 60.0f, 1.0f, 0.0f, 0, "deg"),
        sk::choice ("realm",      "Realm",         kRealms, 0),
        sk::cont   ("portalX",    "Portal X",      -15.0f, 15.0f, 0.01f, 5.0f, 2, "m"),
        sk::cont   ("portalY",    "Portal Y",      -15.0f, 15.0f, 0.01f, 6.0f, 2, "m"),
        sk::cont   ("portalSize", "Portal Size",   0.5f, 8.0f, 0.01f, 2.5f, 2, "m"),
        sk::cont   ("warp",       "Warp",          0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),
        sk::choice ("path",       "Path",          kPaths, 0),
        sk::cont   ("rate",       "Loop Time",     0.5f, 60.0f, 0.01f, 8.0f, 2, "s", 6.0f),
        sk::choice ("sync",       "Tempo Sync",    kSyncs, 0),
        sk::cont   ("radius",     "Path Size",     1.0f, 20.0f, 0.01f, 6.0f, 2, "m"),
        sk::cont   ("hold",       "Time Inside",   0.1f, 6.0f, 0.01f, 1.2f, 2, "s", 1.0f),
        sk::choice ("trigger",    "Teleport On",   kTriggers, 0),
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
            { "Circle the Listener",   { { pMode, 1 }, { pPath, 0 }, { pRadius, 5 }, { pRate, 6 }, { pPortalX, 12 }, { pPortalY, 12 }, { pPortalSize, 1 } } },
            { "Into the Void",         { { pMode, 1 }, { pPath, 2 }, { pRealm, 0 }, { pRadius, 9 }, { pRate, 10 } } },
            { "Drowned Gate",          { { pMode, 1 }, { pPath, 2 }, { pRealm, 1 }, { pRadius, 8 }, { pRate, 12 } } },
            { "Ethereal Orbit",        { { pMode, 1 }, { pPath, 1 }, { pRealm, 2 }, { pRadius, 7 }, { pPortalX, 0 }, { pPortalY, 0 }, { pPortalSize, 3 }, { pHeight, 20 } } },
            { "Through the Fire",      { { pMode, 1 }, { pPath, 2 }, { pRealm, 3 }, { pRadius, 8 }, { pRate, 4 } } },
            { "Mirror Walk",           { { pMode, 1 }, { pPath, 3 }, { pRealm, 4 }, { pRadius, 10 }, { pRate, 20 }, { pPortalSize, 4 } } },
            { "Teleport: Void",        { { pMode, 2 }, { pRealm, 0 }, { pHold, 1.5f } } },
            { "Teleport on Hits",      { { pMode, 2 }, { pRealm, 2 }, { pHold, 0.4f }, { pTrigger, 1 } } },
            { "Bar-Synced Orbit",      { { pMode, 1 }, { pPath, 0 }, { pSync, 2 }, { pRadius, 4 }, { pPortalX, 0 }, { pPortalY, 4 }, { pPortalSize, 1.5f } } },
            { "Far and High",          { { pMode, 0 }, { pX, 6 }, { pY, 15 }, { pHeight, 40 }, { pRoom, 50 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pMode: return "Drag: you place the sound (automatable). Path: it moves on its own. Teleport: it's pulled into the portal and thrown back out.";
            case pX: return "Where the sound is, left (-) to right (+).";
            case pY: return "Where the sound is, behind (-) to in front (+).";
            case pHeight: return "How high the sound is (heard in binaural and surround).";
            case pRealm: return "What's on the other side of the portal. Crossing it warps the sound.";
            case pPortalX: return "Where the portal stands, left to right.";
            case pPortalY: return "Where the portal stands, behind to in front.";
            case pPortalSize: return "How big the portal is: the closer the sound gets to its middle, the deeper it goes.";
            case pWarp: return "How strongly the other realm changes the sound.";
            case pPath: return "The path the sound follows in Path mode.";
            case pRate: return "How long one loop of the path takes (when not synced).";
            case pSync: return "Lock the loop to the host's tempo.";
            case pRadius: return "How big the path is.";
            case pHold: return "Teleport: how long the sound stays on the other side.";
            case pTrigger: return "Teleport with the button, or on every hit of the input.";
            case pDoppler: return "Pitch bends as the sound flies towards or away from you.";
            case pRoom: return "How much of our world's room you hear (more as the sound gets farther away).";
            case pWidth: return "Keeps a stereo input wide instead of one point.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
