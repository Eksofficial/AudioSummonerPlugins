#pragma once

// Forsaken parameter table and presets: a sound cut off at any moment, given an ending made from its own last instant.

#include "SkParams.h"
#include <vector>

namespace fsk
{
    constexpr int kMaxPoints = 8;

    enum ParamIndex
    {
        pEnding,       // how it ends
        pLength,       // how long the ending lasts (without the space after it)
        pForce,        // how violent
        pSpace,        // the room the ending dies in
        pPitch,        // an extra bend, reached by the end
        pTone,         // darker or brighter as it ends
        pScatter,      // how far the pieces drift apart
        pLayer,        // the one synthesised part: a thump (left) or a spark (right), off in the middle
        pGrab,         // how much of the last moment is held
        pVary,         // how different the variations are
        pOutput,
        pCeiling,
        // from here on: how it is used, not how it sounds (presets leave these alone)
        pExport,       // the ending alone, or the start with its ending
        pVariations,   // files per exit point
        pRearm,        // when the sound comes back
        pMidi,         // MIDI notes cancel
        pReturn,       // the fade of the returning sound
        pCancel,       // the live cut
        pPoints,       // how many exit points
        pExit1,        // where they are, in % of the sound
        pExitLast = pExit1 + kMaxPoints - 1,
        pWay,          // live: cut exactly where asked, at the best spot just before it, or by itself
        pLook,         // how far ahead it hears the track for the last two
        pThrough,      // By itself: how much of a sound is let through first
        kNumParams
    };

    enum Ending { eFizzle = 0, eChoke, eDrop, eSnapBack, eShatter, eGutter, eSmother, eBackfire, eDispel, eJam, kNumEndings };
    enum Rearm { raReleased = 0, raNextSound, raEnding, kNumRearm };
    enum Way { wayExact = 0, wayBest, wayItself, kNumWays };
    enum Command { cmdNone = 0, cmdArm = 1, cmdStop = 2, cmdCancel = 3, cmdTap = 4, cmdOpen = 5 };   // Tap: cut, and back by itself after the ending. Open: ends a wait for quiet (By itself)
    enum Event { evAudition = 1 };   // a = where the cut is (0..1 of the sound), b = seconds of run-up before it (below 0: from the start)

    inline const char* const kEndingNames[kNumEndings] = { "Fizzle", "Choke", "Drop", "Snap Back", "Shatter", "Gutter", "Smother", "Backfire", "Dispel", "Jam" };
    inline const char* const kExportNames[2] = { "Ending only", "Start + ending" };
    inline const char* const kRearmNames[kNumRearm] = { "When released", "On the next sound", "After the ending" };

    inline const char* const kWayNames[kNumWays] = { "Exact", "Best spot", "By itself" };
    inline const char* const kLookNames[3] = { "60 ms", "120 ms", "250 ms" };
    constexpr double kLooks[3] = { 0.060, 0.120, 0.250 };   // seconds
    inline sk::ParamInfo byHand (sk::ParamInfo p) { p.automatable = false; return p; }   // (they change the latency, or how the plugin is used)

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("ending", "Ending", kEndingNames, eFizzle),
        sk::cont ("length",  "Length",  0.05f, 4.0f, 0.01f, 0.70f, 2, "s", 0.8f),
        sk::cont ("force",   "Force",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("space",   "Space",    0.0f, 100.0f, 1.0f, 18.0f, 0, "%"),
        sk::cont ("pitch",   "Pitch",  -24.0f, 24.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont ("tone",    "Tone",  -100.0f, 100.0f, 1.0f, 0.0f, 0, ""),
        sk::cont ("scatter", "Scatter",  0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont ("layer",   "Layer", -100.0f, 100.0f, 1.0f, 0.0f, 0, ""),
        sk::cont ("grab",    "Grab",    20.0f, 400.0f, 1.0f, 120.0f, 0, "ms", 110.0f),
        sk::cont ("vary",    "Vary",     0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("output",  "Output", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling", "Ceiling", -12.0f, 0.0f, 0.1f, -0.3f, 1, "dB"),
        sk::choice ("export", "Export", kExportNames, 0),
        sk::cont ("variations", "Variations", 1.0f, 8.0f, 1.0f, 4.0f, 0, ""),
        sk::choice ("rearm", "Sound Returns", kRearmNames, raReleased),
        sk::toggle ("midinotes", "MIDI Notes Cancel", true),
        sk::cont ("return",  "Return Fade", 1.0f, 500.0f, 1.0f, 8.0f, 0, "ms", 60.0f),
        sk::toggle ("cancel", "Cancel", false),
        { "points", "Exit Points", 1.0f, (float) kMaxPoints, 1.0f, 1.0f, 0, "", 0, nullptr, 0, 0.0f, false, false },
        { "exit1", "Exit 1", 0.0f, 100.0f, 0.001f, 50.0f, 2, "%", 0, nullptr, 0, 0.0f, false, false },
        { "exit2", "Exit 2", 0.0f, 100.0f, 0.001f, 65.0f, 2, "%", 0, nullptr, 0, 0.0f, false, false },
        { "exit3", "Exit 3", 0.0f, 100.0f, 0.001f, 80.0f, 2, "%", 0, nullptr, 0, 0.0f, false, false },
        { "exit4", "Exit 4", 0.0f, 100.0f, 0.001f, 35.0f, 2, "%", 0, nullptr, 0, 0.0f, false, false },
        { "exit5", "Exit 5", 0.0f, 100.0f, 0.001f, 20.0f, 2, "%", 0, nullptr, 0, 0.0f, false, false },
        { "exit6", "Exit 6", 0.0f, 100.0f, 0.001f, 90.0f, 2, "%", 0, nullptr, 0, 0.0f, false, false },
        { "exit7", "Exit 7", 0.0f, 100.0f, 0.001f, 10.0f, 2, "%", 0, nullptr, 0, 0.0f, false, false },
        { "exit8", "Exit 8", 0.0f, 100.0f, 0.001f, 73.0f, 2, "%", 0, nullptr, 0, 0.0f, false, false },
        byHand (sk::choice ("way", "Cut At", kWayNames, wayBest)),        // (a session from before 0.4.0 opens in Exact: ForsakenTraits::upgradeState)
        byHand (sk::choice ("look", "Look-ahead", kLookNames, 1)),
        byHand (sk::cont ("through", "Let Through", 0.05f, 10.0f, 0.01f, 0.60f, 2, "s", 1.0f)),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Forsaken",             {} },
            { "Spell Interrupted",    { { pEnding, eFizzle }, { pLength, 0.65f }, { pForce, 65 }, { pSpace, 28 }, { pScatter, 55 }, { pTone, 15 } } },
            { "Counterspelled",       { { pEnding, eShatter }, { pLength, 1.1f }, { pForce, 80 }, { pSpace, 35 }, { pScatter, 70 }, { pPitch, 5 } } },
            { "Dispelled",            { { pEnding, eDispel }, { pLength, 1.3f }, { pForce, 45 }, { pSpace, 50 }, { pScatter, 50 } } },
            { "Silenced",             { { pEnding, eChoke }, { pLength, 0.28f }, { pForce, 70 }, { pSpace, 6 }, { pScatter, 5 }, { pTone, -20 } } },
            { "Reload Cancelled",     { { pEnding, eJam }, { pLength, 0.42f }, { pForce, 40 }, { pSpace, 8 }, { pScatter, 10 }, { pGrab, 90 } } },
            { "Weapon Jammed",        { { pEnding, eJam }, { pLength, 0.8f }, { pForce, 90 }, { pSpace, 12 }, { pPitch, -3 }, { pScatter, 20 } } },
            { "Charge Released Early", { { pEnding, eBackfire }, { pLength, 0.7f }, { pForce, 45 }, { pSpace, 22 }, { pPitch, 2 } } },
            { "Overload",             { { pEnding, eBackfire }, { pLength, 1.6f }, { pForce, 95 }, { pSpace, 30 }, { pScatter, 40 } } },
            { "Shield Down",          { { pEnding, eShatter }, { pLength, 1.6f }, { pForce, 55 }, { pSpace, 32 }, { pPitch, -7 }, { pScatter, 45 }, { pTone, -10 } } },
            { "Engine Cut",           { { pEnding, eDrop }, { pLength, 2.2f }, { pForce, 45 }, { pSpace, 12 }, { pScatter, 15 }, { pGrab, 200 } } },
            { "Power Failure",        { { pEnding, eDrop }, { pLength, 0.9f }, { pForce, 95 }, { pSpace, 20 }, { pTone, -15 } } },
            { "Beam Severed",         { { pEnding, eSnapBack }, { pLength, 0.45f }, { pForce, 75 }, { pSpace, 18 }, { pTone, 20 } } },
            { "Teleport Refused",     { { pEnding, eSnapBack }, { pLength, 1.0f }, { pForce, 45 }, { pSpace, 38 }, { pPitch, 7 }, { pScatter, 40 } } },
            { "Torch Out",            { { pEnding, eGutter }, { pLength, 1.1f }, { pForce, 45 }, { pSpace, 10 }, { pTone, -15 } } },
            { "Dying Neon",           { { pEnding, eGutter }, { pLength, 1.8f }, { pForce, 90 }, { pSpace, 14 }, { pTone, 25 }, { pScatter, 10 }, { pGrab, 60 } } },
            { "Channel Smothered",    { { pEnding, eSmother }, { pLength, 0.9f }, { pForce, 60 }, { pSpace, 24 } } },
            { "Dragged Under",        { { pEnding, eSmother }, { pLength, 2.0f }, { pForce, 90 }, { pSpace, 45 }, { pPitch, -9 }, { pScatter, 45 } } },
            { "Summon Denied",        { { pEnding, eChoke }, { pLength, 0.9f }, { pForce, 95 }, { pSpace, 34 }, { pPitch, -5 }, { pScatter, 40 } } },
            { "Healing Broken",       { { pEnding, eDispel }, { pLength, 0.7f }, { pForce, 75 }, { pSpace, 26 }, { pPitch, -4 }, { pScatter, 25 } } },
            { "Fuse Blown",           { { pEnding, eFizzle }, { pLength, 0.35f }, { pForce, 100 }, { pSpace, 10 }, { pTone, 45 }, { pLayer, 55 }, { pScatter, 30 } } },
            { "Heavy Swing Stopped",  { { pEnding, eChoke }, { pLength, 0.35f }, { pForce, 60 }, { pSpace, 10 }, { pTone, -30 }, { pLayer, -60 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pEnding:  return "How the sound ends. Fizzle breaks into thinning crackle, Choke is gulped shut, Drop loses its power, Snap Back is sucked into a stop, Shatter flies apart, Gutter flickers out, Smother is muffled, Backfire swells and bursts, Dispel lifts away, Jam slams and locks.";
            case pLength:  return "How long the ending lasts. The Space after it comes on top.";
            case pForce:   return "How violent the ending is: how far and fast it moves, and how hard it is driven.";
            case pSpace:   return "The room the ending dies in: louder and longer to the right.";
            case pPitch:   return "Bends the ending further up or down as it goes, on top of its own motion.";
            case pTone:    return "Darkens or brightens the sound as it ends. The first moment always matches your sound.";
            case pScatter: return "How far the pieces drift apart in pitch, time and stereo.";
            case pLayer:   return "Adds the one synthesised part: a low thump to the left, a spark to the right. Off in the middle.";
            case pGrab:    return "How much of the last moment is held. Short is a buzz of the very last instant, long keeps the texture.";
            case pVary:    return "How different the variations are from each other in length, pitch and force. The first one is always exactly as set.";
            case pOutput:  return "Output level, of the passing sound and the ending alike.";
            case pCeiling: return "Nothing goes out louder than this.";
            case pExport:  return "Ending only: files that start exactly at the exit point, for the game to play as it stops the source. Start + ending: the whole cancelled sound.";
            case pVariations: return "How many different files for each exit point.";
            case pRearm:   return "Live: when the track is heard again after a cancel. When released: Cancel (or the MIDI note) is let go. On the next sound: after the track has gone quiet and something new starts. After the ending: as soon as the ending is over.";
            case pMidi:    return "Any MIDI note cancels; the note's end releases it.";
            case pReturn:  return "How fast the sound fades back in after a cancel.";
            case pCancel:  return "Cuts whatever is passing at this instant and ends it, then stays silent. Automate it, click it, or play a MIDI note.";
            case pWay:     return "Live: where the cut lands. Exact: on the very next sample. Best spot: you ask, and it lands on the best place just before that, never later. By itself: every new sound is let through for a while and then cut once.";
            case pLook:    return "How far ahead Best spot and By itself hear the track. Longer finds better places and delays the sound by that much: the host makes up for it in playback, your hands feel it.";
            case pThrough: return "By itself: how long a new sound is heard before it is cut at the first good place. A shorter sound plays whole. 0.4 s of quiet separates two sounds.";
            case pPoints:  return "How many places the sound can be cut at.";
            default:       return i >= pExit1 && i <= pExitLast ? "Where this exit point is, in percent of the sound." : "";
        }
    }
}
