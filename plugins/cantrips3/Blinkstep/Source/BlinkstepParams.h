#pragma once

// Blinkstep parameter table and presets (0.7.0, the redesign): a failing playback buffer. One Damage dial takes it from a
// rare glitch to total collapse; four kinds of failure (Skip, Drag, Drop, Corrupt) are weighed against each other; every
// jump can throw the sound to another place round the listener. An effect only: silence in is silence out.
// The ids are new on purpose: a session from before 0.7.0 opens on the new defaults (its old values are ignored).

#include "SkParams.h"
#include <vector>

namespace bks
{
    enum ParamIndex
    {
        pDamage, pThrow, pMix,
        // the four failures, weighed against each other
        pSkip, pDrag, pDrop, pCorrupt,
        // when
        pStart, pClock, pClockMs, pSense,
        // how
        pTicks, pCuts, pTones, pVary,
        // performing
        pKeep, pKept, pFreeze, pFreezeLen, pGlitch,
        // the takes you drag out
        pTakeSet, pLoop, pLoud, pMono,
        // the output
        pOutput, pCeiling,
        kNumParams
    };

    enum Command { cmdArm = 0 };
    enum Start { sClock = 0, sHits, sMidi };
    enum Family { fSkip = 0, fDrag, fDrop, fCorrupt, kNumFamilies };
    enum TakeSetKind { tFour = 0, tEight, tLadder };

    inline const char* const kFamilyNames[4]  = { "Skip", "Drag", "Drop", "Corrupt" };
    inline const char* const kStartNames[3]   = { "Clock", "Hits", "MIDI" };
    inline const char* const kClockNames[7]   = { "1/2", "1/4", "1/8", "1/8T", "1/16", "1/32", "Free" };
    inline constexpr double  kClockBeats[6]   = { 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 0.125 };
    inline const char* const kToneNames[4]    = { "Octaves", "Fifths", "Minor", "Any" };
    inline const char* const kFreezeNames[4]  = { "1 Sector", "2 Sectors", "4 Sectors", "8 Sectors" };
    inline const char* const kTakeSetNames[3] = { "4 Takes", "8 Takes", "Damage Ladder" };
    inline const char* const kLoopNames[5]    = { "Off", "1 Bar", "2 Bars", "4 Bars", "8 Bars" };
    inline constexpr int     kLoopBars[5]     = { 0, 1, 2, 4, 8 };
    inline const char* const kLoudNames[4]    = { "As It Is", "-23 LUFS", "-18 LUFS", "-14 LUFS" };
    inline constexpr double  kLoudTarget[4]   = { 0.0, -23.0, -18.0, -14.0 };

    inline constexpr int kSteps = 16;         // the disc: 16 sectors
    inline constexpr int kMaxKept = 64;       // the variations of a pattern (Keep holds one of them)

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("damage",     "Damage",          0.0f, 100.0f, 0.1f, 35.0f, 0, "%"),
        sk::cont   ("throwAmt",   "Throw",           0.0f, 100.0f, 0.1f, 45.0f, 0, "%"),
        sk::cont   ("mix",        "Mix",             0.0f, 100.0f, 0.1f, 100.0f, 0, "%"),
        sk::cont   ("wSkip",      "Skip",            0.0f, 100.0f, 0.1f, 80.0f, 0, "%"),
        sk::cont   ("wDrag",      "Drag",            0.0f, 100.0f, 0.1f, 50.0f, 0, "%"),
        sk::cont   ("wDrop",      "Drop",            0.0f, 100.0f, 0.1f, 45.0f, 0, "%"),
        sk::cont   ("wCorrupt",   "Corrupt",         0.0f, 100.0f, 0.1f, 45.0f, 0, "%"),
        sk::choice ("startOn",    "Start On",        kStartNames, sClock),
        sk::choice ("clock",      "Clock",           kClockNames, 2),
        sk::cont   ("clockMs",    "Clock (Free)",    30.0f, 1000.0f, 1.0f, 180.0f, 0, "ms", 180.0f),
        sk::cont   ("sense",      "Hit Sense",       0.0f, 100.0f, 0.1f, 55.0f, 0, "%"),
        sk::cont   ("ticks",      "Ticks",           0.0f, 100.0f, 0.1f, 40.0f, 0, "%"),
        sk::cont   ("cuts",       "Cuts",            0.0f, 100.0f, 0.1f, 50.0f, 0, "%"),
        sk::choice ("tones",      "Pitch Jumps",     kToneNames, 1),
        sk::cont   ("vary",       "Vary",            0.0f, 100.0f, 0.1f, 40.0f, 0, "%"),
        sk::toggle ("keepPat",    "Keep",            false),
        [] { auto p = sk::cont ("keptPat", "Kept Pattern", 0.0f, (float) kMaxKept, 1.0f, 0.0f, 0, ""); p.automatable = false; return p; }(),
        sk::toggle ("freeze",     "Freeze",          false),
        sk::choice ("freezeLen",  "Freeze Length",   kFreezeNames, 2),
        sk::toggle ("glitchNow",  "Glitch Now",      false),
        sk::choice ("takeSet",    "Takes",           kTakeSetNames, tFour),
        sk::choice ("takeLoop",   "Seamless Loop",   kLoopNames, 0),
        sk::choice ("takeLoud",   "Take Loudness",   kLoudNames, 0),
        sk::toggle ("takeMono",   "Mono Takes",      false),
        sk::cont   ("output",     "Output",          -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",    "Ceiling",         -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    // Clock choices by name, for the presets
    enum { c2 = 0, c4, c8, c8T, c16, c32, cFree };
    enum { toOct = 0, toFifth, toMinor, toAny };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Default",             {} },
            // ---- hacking and interfaces
            { "Hacked Terminal",     { { pDamage, 62 }, { pClock, c16 }, { pSkip, 60 }, { pDrag, 15 }, { pDrop, 60 }, { pCorrupt, 90 }, { pCuts, 70 }, { pTicks, 75 }, { pThrow, 60 }, { pTones, toOct } } },
            { "Access Denied",       { { pDamage, 70 }, { pStart, sHits }, { pClock, c16 }, { pSkip, 90 }, { pDrag, 0 }, { pDrop, 40 }, { pCorrupt, 60 }, { pCuts, 40 }, { pTicks, 85 }, { pThrow, 25 }, { pVary, 10 } } },
            { "Corrupted Save",      { { pDamage, 80 }, { pClock, c8 }, { pSkip, 40 }, { pDrag, 40 }, { pDrop, 50 }, { pCorrupt, 100 }, { pCuts, 45 }, { pTicks, 60 }, { pThrow, 40 }, { pVary, 70 } } },
            { "UI Fault",            { { pDamage, 48 }, { pClock, cFree }, { pClockMs, 70 }, { pSkip, 80 }, { pDrag, 30 }, { pDrop, 60 }, { pCorrupt, 35 }, { pCuts, 60 }, { pTicks, 70 }, { pThrow, 50 }, { pTones, toAny } } },
            { "Scrambled Channel",   { { pDamage, 88 }, { pClock, c8 }, { pSkip, 0 }, { pDrag, 0 }, { pDrop, 25 }, { pCorrupt, 100 }, { pCuts, 30 }, { pTicks, 30 }, { pThrow, 0 } } },
            // ---- robots and voices
            { "Broken Android",      { { pDamage, 58 }, { pClock, c16 }, { pSkip, 100 }, { pDrag, 45 }, { pDrop, 25 }, { pCorrupt, 40 }, { pCuts, 55 }, { pTicks, 45 }, { pThrow, 15 }, { pTones, toMinor } } },
            { "Robot Losing Power",  { { pDamage, 72 }, { pClock, c4 }, { pSkip, 25 }, { pDrag, 100 }, { pDrop, 20 }, { pCorrupt, 35 }, { pCuts, 25 }, { pTicks, 20 }, { pThrow, 20 }, { pTones, toOct } } },
            { "Bad Reception",       { { pDamage, 66 }, { pClock, c16 }, { pSkip, 10 }, { pDrag, 0 }, { pDrop, 100 }, { pCorrupt, 45 }, { pCuts, 65 }, { pTicks, 50 }, { pThrow, 0 }, { pVary, 80 } } },
            { "Packet Loss",         { { pDamage, 74 }, { pClock, c8 }, { pSkip, 15 }, { pDrag, 10 }, { pDrop, 100 }, { pCorrupt, 10 }, { pCuts, 75 }, { pTicks, 30 }, { pThrow, 0 }, { pVary, 60 } } },
            { "Possessed Radio",     { { pDamage, 64 }, { pClock, c4 }, { pSkip, 30 }, { pDrag, 90 }, { pDrop, 40 }, { pCorrupt, 60 }, { pCuts, 50 }, { pTicks, 25 }, { pThrow, 80 }, { pTones, toMinor }, { pVary, 80 } } },
            // ---- discs and tapes
            { "Scratched Disc",      { { pDamage, 45 }, { pClock, c8 }, { pSkip, 100 }, { pDrag, 0 }, { pDrop, 10 }, { pCorrupt, 0 }, { pCuts, 45 }, { pTicks, 100 }, { pThrow, 30 }, { pVary, 25 } } },
            { "Stuck Groove",        { { pDamage, 85 }, { pClock, c4 }, { pSkip, 100 }, { pDrag, 0 }, { pDrop, 0 }, { pCorrupt, 0 }, { pCuts, 35 }, { pTicks, 90 }, { pThrow, 70 }, { pVary, 0 } } },
            { "Dying Tape Deck",     { { pDamage, 60 }, { pClock, c4 }, { pSkip, 0 }, { pDrag, 100 }, { pDrop, 15 }, { pCorrupt, 0 }, { pCuts, 30 }, { pTicks, 0 }, { pThrow, 25 }, { pTones, toFifth } } },
            { "Rewind Reflex",       { { pDamage, 55 }, { pStart, sHits }, { pClock, c8 }, { pSkip, 25 }, { pDrag, 100 }, { pDrop, 0 }, { pCorrupt, 0 }, { pCuts, 60 }, { pTicks, 15 }, { pThrow, 65 }, { pTones, toOct } } },
            { "Warped Reel",         { { pDamage, 90 }, { pClock, c2 }, { pSkip, 0 }, { pDrag, 100 }, { pDrop, 0 }, { pCorrupt, 15 }, { pCuts, 40 }, { pTicks, 0 }, { pThrow, 35 }, { pTones, toMinor }, { pVary, 60 } } },
            // ---- hits, weapons, creatures
            { "Impact Shatter",      { { pDamage, 82 }, { pStart, sHits }, { pClock, c8 }, { pSkip, 100 }, { pDrag, 30 }, { pDrop, 25 }, { pCorrupt, 25 }, { pCuts, 80 }, { pTicks, 55 }, { pThrow, 100 }, { pTones, toOct } } },
            { "Glitch Step",         { { pDamage, 68 }, { pStart, sHits }, { pClock, c16 }, { pSkip, 60 }, { pDrag, 60 }, { pDrop, 60 }, { pCorrupt, 60 }, { pTicks, 50 }, { pThrow, 90 }, { pTones, toFifth } } },
            { "Time Weapon",         { { pDamage, 78 }, { pStart, sHits }, { pClock, c4 }, { pSkip, 45 }, { pDrag, 100 }, { pDrop, 10 }, { pCorrupt, 20 }, { pCuts, 70 }, { pTicks, 20 }, { pThrow, 75 }, { pTones, toAny } } },
            { "Swarm of Errors",     { { pDamage, 92 }, { pClock, cFree }, { pClockMs, 95 }, { pSkip, 90 }, { pDrag, 60 }, { pDrop, 50 }, { pCorrupt, 50 }, { pCuts, 80 }, { pTicks, 65 }, { pThrow, 100 }, { pTones, toAny }, { pVary, 100 } } },
            // ---- in time with music
            { "Beat Repeat",         { { pDamage, 42 }, { pClock, c8 }, { pSkip, 100 }, { pDrag, 10 }, { pDrop, 15 }, { pCorrupt, 0 }, { pCuts, 50 }, { pTicks, 10 }, { pThrow, 30 }, { pVary, 30 } } },
            { "Half-time Melt",      { { pDamage, 52 }, { pClock, c4 }, { pSkip, 30 }, { pDrag, 100 }, { pDrop, 0 }, { pCorrupt, 10 }, { pCuts, 45 }, { pTicks, 5 }, { pThrow, 30 }, { pTones, toOct }, { pVary, 20 } } },
            { "Gate Crasher",        { { pDamage, 76 }, { pClock, c8 }, { pSkip, 20 }, { pDrag, 0 }, { pDrop, 100 }, { pCorrupt, 0 }, { pCuts, 60 }, { pTicks, 15 }, { pThrow, 85 }, { pVary, 15 } } },
            { "Triplet Trip",        { { pDamage, 57 }, { pClock, c8T }, { pSkip, 80 }, { pDrag, 60 }, { pDrop, 35 }, { pCorrupt, 25 }, { pCuts, 50 }, { pTicks, 30 }, { pThrow, 60 }, { pTones, toFifth } } },
            // ---- the ends of the dial
            { "One Bad Sector",      { { pDamage, 9 }, { pClock, c8 }, { pSkip, 100 }, { pDrag, 60 }, { pDrop, 40 }, { pCorrupt, 60 }, { pTicks, 60 }, { pThrow, 40 }, { pVary, 70 } } },
            { "Haunted Playback",    { { pDamage, 24 }, { pClock, c4 }, { pSkip, 25 }, { pDrag, 100 }, { pDrop, 25 }, { pCorrupt, 30 }, { pCuts, 30 }, { pTicks, 0 }, { pThrow, 100 }, { pTones, toMinor }, { pVary, 80 } } },
            { "Total Collapse",      { { pDamage, 100 }, { pClock, c8 }, { pSkip, 80 }, { pDrag, 80 }, { pDrop, 60 }, { pCorrupt, 80 }, { pCuts, 60 }, { pTicks, 60 }, { pThrow, 90 }, { pTones, toAny }, { pVary, 60 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pDamage:    return "The one dial. 0 leaves your sound untouched. A little makes a rare glitch, half breaks every other beat, 100 is total collapse. Turning it up keeps the glitches you already hear and adds more, longer and harder ones.";
            case pThrow:     return "How far each jump throws the sound round you: left and right in stereo, all the way round in surround and headphones. 0 keeps it where it is.";
            case pMix:       return "How much of the broken sound replaces yours. At 50 % your own sound carries on under it.";
            case pSkip:      return "A scratched disc: stuck loops, repeats that speed up into a buzz, jumps back to what you just heard, a slice that crawls forward. The four failures are weighed against each other; 0 means it never happens.";
            case pDrag:      return "A failing tape: it stops, drags and catches up, jumps in pitch by musical intervals, runs backwards or is scrubbed by hand. 0 means it never happens.";
            case pDrop:      return "Missing data: dead sectors, chopped gaps, lost packets, a frame that hangs. 0 means it never happens.";
            case pCorrupt:   return "Wrong data: the sample rate and bits collapse in steps, the wrong decoder, a scrambled channel, frames in the wrong order. Its loudness is held. 0 means it never happens.";
            case pStart:     return "What starts a glitch. Clock: the disc turns with your song and breaks on the grid. Hits: only when your sound hits. MIDI: only while you hold a note (C to D skip, D# to F drag, F# to G# drop, A to B corrupt). Notes and GLITCH work in every setting.";
            case pClock:     return "How long one of the disc's 16 sectors is. Glitches start on sectors and cut them into even parts, so they stay in time. Free: Clock (Free) in ms.";
            case pClockMs:   return "The length of a sector when Clock is on Free.";
            case pSense:     return "Start On Hits: how small a hit is enough.";
            case pTicks:     return "What a jump sounds like. 0: every jump is faded, no clicks. Middle: tight cuts. 100: hard cuts with the tick of a laser losing its track.";
            case pCuts:      return "How finely glitches slice the sound. Low: long chunks you can follow. High: machine-gun repeats and buzzes.";
            case pTones:     return "The intervals Drag jumps by when it changes pitch.";
            case pVary:      return "How much the pattern changes from one turn of the disc to the next. 0: the same glitches every turn, a groove. High: every turn is new. It always repeats with the seed.";
            case pKeep:      return "Keeps this turn's glitches: the disc repeats this very pattern until you switch it off. NEW SEED still makes another one.";
            case pKept:      return "The turn that Keep holds.";
            case pFreeze:    return "Stops recording and plays the last few sectors round and round. Damage goes on breaking what is caught.";
            case pFreezeLen: return "How much FREEZE catches.";
            case pGlitch:    return "Hold it for glitches right now, whatever Damage says. A short click gives one.";
            case pTakeSet:   return "What you drag out: 4 or 8 takes that each break differently, or five steps of one glitch at Damage 0, 25, 50, 75 and 100.";
            case pLoop:      return "Off: each take is as long as your sound. Otherwise each take is a loop of this length at the song's tempo, with no seam.";
            case pLoud:      return "Brings every take to this loudness, under -1 dB. As It Is: untouched (the ladder is still matched to its middle step).";
            case pMono:      return "Mono takes with no throws, for sounds the game places itself.";
            case pOutput:    return "Output level.";
            case pCeiling:   return "The limiter's ceiling (1.5 ms look-ahead, the only latency).";
            default:         return "";
        }
    }
}
