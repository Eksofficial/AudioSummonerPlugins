#pragma once

// Herald parameter table, specs, characters, presets and help.
// A dialogue rider for game and film voice-over: it levels the RECORDING (mic distance, gain,
// takes) line by line, not the ACTING. See docs/HERALD.md.

#include "SkParams.h"
#include <algorithm>
#include <cmath>

namespace hrl
{
    enum ParamIndex
    {
        // the target
        pTarget, pSpec, pCharacter,
        // the performance and the ride
        pKeep, pLevel, pRide, pRideRange,
        // the limits
        pMaxBoost, pMaxCut, pPauseLift,
        // the lines
        pLineGap,
        // the output
        pCeiling, pOutput,
        // left alone by presets (kKeepFirst .. kKeepLast)
        pMode, pScan, pLatency,
        kNumParams
    };

    // Spec / anchor: a dialogue loudness the Target follows (Custom = the Target dial)
    struct Spec { const char* name; float target; float ceiling; };
    inline const char* const kSpecNames[] = { "Game dialogue -24", "Broadcast dialogue -24", "Streaming dialogue -16", "Cinema dialogue -27", "Custom" };
    constexpr int kNumSpecs = 5, kSpecCustom = 4;
    inline const Spec kSpecs[kNumSpecs] =
    {
        { "Game dialogue -24 LKFS",      -24.0f, -1.0f },
        { "Broadcast dialogue -24 LKFS", -24.0f, -2.0f },
        { "Streaming dialogue -16 LKFS", -16.0f, -1.0f },
        { "Cinema dialogue -27 LKFS",    -27.0f, -1.0f },
        { "Custom",                      -24.0f, -1.0f },
    };

    // Characters: a target offset and how the performance model reads them (engine), plus the
    // Keep / Ride / Range the editor writes when the character is picked from the list.
    struct Character
    {
        const char* name;
        float targetOffsetDb;   // added to the target (a crowd sits under the hero)
        float whisperPredDb;    // intended level of a whispered line against this character's normal voice
        float deadzoneDb;       // effort predictions inside +-this are "normal voice" (all recording)
        float keep, ride, range;   // suggested Keep Performance %, Ride %, Ride Range dB (editor)
    };
    inline const char* const kCharacterNames[] = { "Hero", "Villain", "Narrator", "Whisperer", "Crowd", "NPC", "Custom" };
    constexpr int kNumCharacters = 7, kCharCustom = 6;
    inline const Character kCharacters[kNumCharacters] =
    {
        { "Hero",       0.0f, -14.0f, 3.0f, 50.0f, 40.0f, 3.0f },
        { "Villain",   -1.0f, -12.0f, 2.5f, 70.0f, 30.0f, 3.0f },
        { "Narrator",   0.0f, -14.0f, 4.0f, 20.0f, 60.0f, 4.0f },
        { "Whisperer", -6.0f,   0.0f, 3.0f, 80.0f, 30.0f, 3.0f },
        { "Crowd",    -10.0f, -14.0f, 3.0f, 30.0f, 20.0f, 2.0f },
        { "NPC",       -2.0f, -14.0f, 3.0f, 40.0f, 40.0f, 3.0f },
        { "Custom",     0.0f, -14.0f, 3.0f, 50.0f, 40.0f, 3.0f },
    };

    // Auto (default): levels live and remembers every line it hears (by timeline position); a replay of
    // the same stretch plays the remembered lines exactly. Live: look-ahead only. Scanned: Scan arms a pass.
    inline const char* const kModeNames[] = { "Auto", "Live", "Scanned" };
    constexpr int kModeAuto = 0, kModeLive = 1, kModeScanned = 2;
    inline const char* const kLatencyNames[] = { "250 ms", "600 ms", "1.5 s" };
    constexpr double kLatencySeconds[3] = { 0.25, 0.6, 1.5 };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("target",    "Target",           -40.0f, -10.0f, 0.5f, -24.0f, 1, "LUFS"),
        sk::choice ("spec",      "Spec",             kSpecNames, kSpecCustom),
        sk::choice ("character", "Character",        kCharacterNames, kCharCustom),

        sk::cont   ("keep",      "Keep Performance",   0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("level",     "Level Lines",        0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("ride",      "Ride",               0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("rideRange", "Ride Range",         1.0f, 6.0f, 0.1f, 3.0f, 1, "dB"),

        sk::cont   ("maxBoost",  "Max Boost",          0.0f, 24.0f, 0.5f, 12.0f, 1, "dB"),
        sk::cont   ("maxCut",    "Max Cut",            0.0f, 24.0f, 0.5f, 18.0f, 1, "dB"),
        sk::cont   ("pauseLift", "Pause Lift",         0.0f, 12.0f, 0.5f, 0.0f, 1, "dB"),

        sk::cont   ("lineGap",   "Line Gap",           0.2f, 2.0f, 0.05f, 0.6f, 2, "s"),

        sk::cont   ("ceiling",   "Ceiling",          -12.0f, 0.0f, 0.1f, -1.0f, 1, "dBTP"),
        sk::cont   ("output",    "Output",           -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),

        sk::choice ("mode",      "Mode",             kModeNames, 0),
        { "scan", "Scan", 0.0f, 1.0f, 1.0f, 0.0f, 0, "", 1, nullptr, 0, 0.0f, false, false },   // a toggle hidden from automation
        sk::choice ("latency",   "Delay",            kLatencyNames, 1),
    };

    // The dialogue target the engine aims for: the spec's (or the Target dial for Custom) plus the character's offset.
    inline float effectiveTarget (const float* p)
    {
        const int s = std::clamp ((int) std::lround (p[pSpec]), 0, kNumSpecs - 1);
        const int c = std::clamp ((int) std::lround (p[pCharacter]), 0, kNumCharacters - 1);
        const float t = s == kSpecCustom ? p[pTarget] : kSpecs[s].target;
        return t + kCharacters[c].targetOffsetDb;
    }

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Herald",               {} },
            { "Even Lines",           { { pKeep, 0 }, { pRide, 50 }, { pLevel, 100 }, { pRideRange, 3 }, { pMaxCut, 12 }, { pMaxBoost, 9 }, { pLineGap, 0.5f } } },
            { "Hero VO",              { { pCharacter, 0 }, { pKeep, 50 }, { pRide, 40 }, { pRideRange, 3 }, { pMaxBoost, 12 }, { pMaxCut, 15 }, { pLineGap, 0.6f }, { pPauseLift, 0 } } },
            { "Villain Menace",       { { pCharacter, 1 }, { pKeep, 70 }, { pRide, 30 }, { pRideRange, 2 }, { pMaxBoost, 9 }, { pMaxCut, 12 }, { pLineGap, 0.8f }, { pLevel, 80 } } },
            { "Narrator Steady",      { { pCharacter, 2 }, { pKeep, 20 }, { pRide, 60 }, { pRideRange, 4 }, { pMaxBoost, 12 }, { pMaxCut, 15 }, { pLineGap, 0.8f }, { pLevel, 100 }, { pCeiling, -1.5f } } },
            { "Whispered Line Keep",  { { pCharacter, 3 }, { pKeep, 80 }, { pRide, 30 }, { pMaxBoost, 18 }, { pRideRange, 2 }, { pMaxCut, 9 }, { pLineGap, 0.7f }, { pPauseLift, 2 }, { pLevel, 60 }, { pCeiling, -2 } } },
            { "Crowd Bed",            { { pCharacter, 4 }, { pKeep, 30 }, { pRide, 20 }, { pRideRange, 2 }, { pLineGap, 0.4f }, { pMaxBoost, 6 }, { pMaxCut, 9 }, { pLevel, 40 }, { pCeiling, -2 } } },
            { "NPC Barks",            { { pCharacter, 5 }, { pKeep, 40 }, { pRide, 30 }, { pLineGap, 0.35f }, { pRideRange, 3 }, { pMaxBoost, 12 }, { pMaxCut, 15 }, { pLevel, 100 }, { pCeiling, -1 } } },
            { "Game Dialogue -24",    { { pSpec, 0 }, { pCharacter, 5 }, { pRide, 35 }, { pKeep, 40 }, { pLineGap, 0.45f }, { pMaxBoost, 12 }, { pMaxCut, 15 } } },
            { "Broadcast Dialogue -24", { { pSpec, 1 }, { pCharacter, 2 }, { pRide, 55 }, { pKeep, 25 }, { pRideRange, 3.5f }, { pLineGap, 0.8f }, { pCeiling, -2 } } },
            { "Streaming Dialogue -16", { { pSpec, 2 }, { pMaxBoost, 16 }, { pRide, 50 }, { pKeep, 40 }, { pLineGap, 0.6f }, { pMaxCut, 15 }, { pCeiling, -1.5f } } },
            { "Cinema Dialogue -27",  { { pSpec, 3 }, { pKeep, 70 }, { pCharacter, 0 }, { pRide, 35 }, { pRideRange, 2.5f }, { pLineGap, 0.9f }, { pMaxCut, 12 }, { pCeiling, -2 } } },
            { "Pickup Match",         { { pKeep, 30 }, { pRide, 20 }, { pMaxBoost, 9 }, { pMaxCut, 9 }, { pLevel, 100 }, { pRideRange, 2 }, { pLineGap, 0.5f }, { pPauseLift, 0 } } },
            { "Gentle Ride",          { { pLevel, 50 }, { pRide, 30 }, { pRideRange, 2 }, { pMaxBoost, 6 }, { pMaxCut, 6 }, { pKeep, 60 }, { pLineGap, 0.7f }, { pPauseLift, 1 } } },
            { "Full Performance",     { { pKeep, 100 }, { pRide, 20 }, { pLevel, 20 }, { pRideRange, 1.5f }, { pMaxBoost, 6 }, { pMaxCut, 9 }, { pLineGap, 0.8f } } },
            { "Hold Room Tone",       { { pPauseLift, 12 }, { pLineGap, 0.9f }, { pRide, 30 }, { pKeep, 60 }, { pMaxBoost, 9 } } },
            { "Just Ride Words",      { { pLevel, 0 }, { pRide, 70 }, { pRideRange, 4 }, { pKeep, 35 }, { pMaxBoost, 9 }, { pMaxCut, 12 }, { pLineGap, 0.5f } } },
            { "Long Pauses",          { { pLineGap, 1.2f }, { pPauseLift, 3 }, { pKeep, 55 }, { pRide, 35 }, { pLevel, 80 } } },
            { "Fast Exchange",        { { pLineGap, 0.3f }, { pRide, 30 }, { pLevel, 100 }, { pRideRange, 3 }, { pMaxBoost, 12 }, { pMaxCut, 15 }, { pKeep, 35 } } },
            { "Noisy Room Safe",      { { pMaxBoost, 6 }, { pPauseLift, 0 }, { pRide, 25 }, { pMaxCut, 12 }, { pLevel, 70 }, { pRideRange, 2 }, { pLineGap, 0.6f }, { pCeiling, -1.5f } } },
            { "Just Listen",          { { pLevel, 0 }, { pRide, 0 }, { pKeep, 100 }, { pPauseLift, 0 } } },
            // 1.6: Custom targets (the Target dial) with the Output and Ceiling
            { "Custom -20 Loud Hero",   { { pSpec, 4 }, { pTarget, -20 }, { pCharacter, 0 }, { pKeep, 45 }, { pRide, 45 }, { pCeiling, -1 }, { pOutput, 0 }, { pRideRange, 3 }, { pMaxBoost, 12 }, { pMaxCut, 15 }, { pLineGap, 0.6f }, { pLevel, 100 } } },
            { "Custom -30 Whisper Bed", { { pSpec, 4 }, { pTarget, -30 }, { pCharacter, 3 }, { pKeep, 75 }, { pRide, 25 }, { pMaxBoost, 15 }, { pCeiling, -3 }, { pOutput, -1 }, { pRideRange, 2 }, { pMaxCut, 9 }, { pLineGap, 0.8f }, { pPauseLift, 2 }, { pLevel, 70 } } },
            { "Custom -18 Streaming Trim", { { pSpec, 4 }, { pTarget, -18 }, { pCharacter, 2 }, { pKeep, 25 }, { pRide, 55 }, { pRideRange, 3 }, { pOutput, -2 }, { pCeiling, -1.5f }, { pMaxBoost, 12 }, { pMaxCut, 15 }, { pLineGap, 0.6f }, { pLevel, 100 }, { pPauseLift, 0 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pTarget: return "The dialogue loudness every line is brought to (LUFS, K-weighted, measured on speech only). Used when Spec is Custom; MATCH LINE sets it from a line.";
            case pSpec: return "A delivery spec: Game dialogue -24, Broadcast -24, Streaming -16 or Cinema -27 LKFS sets the target (the Target dial is used only with Custom).";
            case pCharacter: return "Who is speaking. A crowd sits 10 dB under the hero, an NPC 2 dB, a whisperer 6 dB; the Whisperer's whispers count as their normal voice. Picking one from the list also sets Keep, Ride and Range.";
            case pKeep: return "How much of the acting is kept. Herald reads each line's vocal effort (brightness and pitch against this voice's normal lines, whisper or not) and keeps that part of its loudness: at 100% a shout stays as much louder than a whisper as it was, at 0% every line goes to the target.";
            case pLevel: return "How much of each line's correction is applied (one gain per line, like an editor's clip gain). 0 leaves the lines as they are.";
            case pRide: return "Gentle riding inside a line, so the words of a line are even too. Only voiced sound moves it (an S or a pop never does), slowly, within the Ride range.";
            case pRideRange: return "The most the ride may move a word up or down inside a line.";
            case pMaxBoost: return "The most a line may be raised.";
            case pMaxCut: return "The most a line may be lowered.";
            case pPauseLift: return "The most the gain may stay up in pauses. 0: pauses are never lifted (the room tone between lines stays where it was). Higher holds a raised line's gain through its pauses, so the room tone does not step.";
            case pLineGap: return "A pause at least this long ends a line. Shorter for quick exchanges and barks, longer for slow reads.";
            case pCeiling: return "A look-ahead true-peak limiter at the end: the output never goes above this.";
            case pOutput: return "Output level, before the ceiling.";
            case pMode: return "Auto (use this): press play and Herald levels each line live and remembers it by its place on the timeline; the next time that stretch plays (a loop, a replay, a bounce) it plays the remembered lines exactly. Edit or move the audio and those lines are learned again. Live: levels from the delay only, remembers nothing. Scanned: turn Scan on and play a region once; then its map plays.";
            case pScan: return "Scanned mode only: while on, playing the timeline records its lines into the map saved with the session. Play the region once, then turn it off.";
            case pLatency: return "How far ahead Herald listens before it sets a line's level: 250 ms, 600 ms or 1.5 s. Your DAW compensates this delay, so the track stays in sync. Longer hears more of each line before it starts.";
            default: return "";
        }
    }
}
