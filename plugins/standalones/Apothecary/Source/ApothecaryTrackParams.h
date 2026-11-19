#pragma once
// Apothecary - Track mode: parameter table, roles and presets (plain C++17, no JUCE).
// Track mode is the per-track half of Apothecary (the other half is the bus doctor). The user picks it, or the bus mode,
// the first time an instance opens (saved with the session). Ids are stable: never rename one.
// ParamInfo, ParamKind and kFloat/kToggle/kChoice come from ApothecaryParams.h.

#include "ApothecaryParams.h"

namespace apo
{
namespace trk
{
enum Role : int { rDialogue = 0, rNarration, rImpact, rFoley, rAmbience, rMusic, rGeneral, kNumRoles };
inline constexpr const char* kRoleChoices = "Dialogue|Narration|Impact / SFX|Foley|Ambience|Music|General";
inline constexpr const char* kRoleNames[kNumRoles] = { "Dialogue", "Narration", "Impact / SFX", "Foley", "Ambience", "Music", "General" };

constexpr int kBands = 9;   // analysis: 31, 63, 125, 250, 500, 1k, 2k, 4k, 8k
inline constexpr float kBandHz[kBands] = { 31.5f, 63.0f, 125.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f };

// What a role stands for: a first guess at a typical good balance, loudness and dynamics. Nothing here has been checked against real
// material; it is where the Doctor starts, and every dial it sets can be moved.
struct RoleInfo
{
    float hpHz;                    // rumble filter
    float targetLufs;              // short-term loudness the rider holds
    float curve[kBands];           // typical balance, dB per band, mean of 250 Hz..2 kHz = 0
    float deEssHz;                 // 0 = the role does not de-ess
    float spreadLu;                // the loudness spread (p95 - p10 of the momentary loudness) the role likes
    float level, punch;            // starting Level and Punch
};

inline constexpr RoleInfo kRoles[kNumRoles] = {
    //  hp   target  31   63   125  250  500  1k   2k   4k   8k      ess   spread level punch
    {  90, -23, { -40, -28,  -8, 3, 3,-1, -6,-10, -16 }, 6500,  6,  35, 0 },    // Dialogue (long-term speech: peak 250-500 Hz, about -5 dB/oct above)
    {  70, -20, { -38, -24,  -4, 3, 3, 0, -5, -9, -15 }, 6500,  6,  40, 0 },    // Narration (a little warmer and closer)
    {  30, -18, { -10,  -4,   0, 0,-1,-3, -5, -8, -14 },    0, 14,  15, 20 },   // Impact / SFX
    {  60, -24, { -30, -20,  -8,-1, 0, 1,  1, -2,  -8 },    0, 10,  20, 15 },   // Foley
    {  25, -28, { -12,  -6,  -3,-1, 0,-1, -3, -7, -14 },    0,  4,  10, 0 },    // Ambience
    {  25, -16, { -14,  -7,  -3, 0, 0, 0, -1, -4,  -9 },    0, 10,  15, 0 },    // Music
    {  30, -23, { -20, -12,  -5, 0, 0, 0, -1, -4, -10 },    0,  8,  20, 0 },    // General
};

enum TParam : int
{
    tRole = 0,
    tHp, tWeight, tWarmth, tBody, tPresence, tAir,          // cleaning and tone
    tDeEss, tDeEssHz,                                       // sibilance
    tLevel, tLevelThresh, tPunch,                           // dynamics
    tWidth,                                                 // stereo only
    tTargetOn, tTarget,                                     // the loudness rider
    tCeiling, tOutput,
    tBypass,
    kNumTrackParams
};

#define TRK_F(id, nm, lo, hi, def, ctr, dec, unit, help) { id, nm, lo, hi, def, ctr, dec, unit, kFloat, nullptr, help }
inline const ParamInfo kTrackParams[] =
{
    { "trk_role", "Role", 0.0f, (float) (kNumRoles - 1), 0.0f, 0.0f, 0, "", kChoice, kRoleChoices, "What this track is. The role sets where LISTEN AND SET aims the tone, the loudness and the dynamics, and which tools are on." },
    TRK_F ("trk_hp",       "Rumble Filter", 0.0f, 200.0f, 0.0f, 80.0f, 0, "Hz", "High-pass below this pitch (rumble, plosives, handling noise). 0 is off."),
    TRK_F ("trk_weight",   "Weight",   -9.0f, 9.0f, 0.0f, 0.0f, 1, "dB", "Low shelf at 100 Hz."),
    TRK_F ("trk_warmth",   "Warmth",   -9.0f, 9.0f, 0.0f, 0.0f, 1, "dB", "Bell at 250 Hz: warmth, or mud when it is too much."),
    TRK_F ("trk_body",     "Body",     -9.0f, 9.0f, 0.0f, 0.0f, 1, "dB", "Bell at 500 Hz: body, or boxiness when it is too much."),
    TRK_F ("trk_presence", "Presence", -9.0f, 9.0f, 0.0f, 0.0f, 1, "dB", "Bell at 3.5 kHz: presence and clarity, or harshness when it is too much."),
    TRK_F ("trk_air",      "Air",      -9.0f, 9.0f, 0.0f, 0.0f, 1, "dB", "High shelf at 9 kHz."),
    TRK_F ("trk_deess",    "De-ess",    0.0f, 100.0f, 0.0f, 0.0f, 0, "%", "Takes the sharp esses and spits out of a voice: a narrow dip at the Ess Frequency that appears only while that band jumps above its own average."),
    TRK_F ("trk_deessHz",  "Ess Frequency", 3000.0f, 10000.0f, 6500.0f, 6000.0f, 0, "Hz", "Where the sibilance sits (higher for a female voice or a bright mic)."),
    TRK_F ("trk_level",    "Level",     0.0f, 100.0f, 0.0f, 0.0f, 0, "%", "A leveler: softly compresses what rises above the Level Threshold, 1:1 at 0 to 4:1 at 100, with some make-up gain."),
    TRK_F ("trk_levelThr", "Level Threshold", -50.0f, -6.0f, -24.0f, 0.0f, 1, "dB", "Where the leveler starts."),
    TRK_F ("trk_punch",    "Punch",   -100.0f, 100.0f, 0.0f, 0.0f, 0, "%", "Transient shaper (broadband): above 0 sharpens attacks, below 0 softens them."),
    TRK_F ("trk_width",    "Width",     0.0f, 200.0f, 100.0f, 0.0f, 0, "%", "Stereo width (mid/side). 100 is unchanged. Mono tracks ignore it."),
    { "trk_targetOn", "Hold Loudness", 0.0f, 1.0f, 0.0f, 0.0f, 0, "", kToggle, nullptr, "A slow rider moves the level toward the Target, up or down by at most 12 dB (it waits while the track is silent)." },
    TRK_F ("trk_target",   "Target",  -40.0f, -6.0f, -23.0f, 0.0f, 1, "LUFS", "The short-term loudness (3 s) Hold Loudness aims at."),
    TRK_F ("trk_ceiling",  "Ceiling",  -9.0f, 0.0f, -1.0f, 0.0f, 1, "dB", "The most the output may reach (look-ahead limiter)."),
    TRK_F ("trk_output",   "Output",  -24.0f, 12.0f, 0.0f, 0.0f, 1, "dB", "Output level, before the limiter."),
    { "trk_bypass", "Track Bypass", 0.0f, 1.0f, 0.0f, 0.0f, 0, "", kToggle, nullptr, "Plays the input untouched with the same delay (click-free)." },
};
#undef TRK_F
static_assert (sizeof (kTrackParams) / sizeof (kTrackParams[0]) == (unsigned) kNumTrackParams, "track parameter table and TParam disagree");

// Starting values for a role (what picking a role does, before LISTEN AND SET).
inline void roleDefaults (int role, float* out)
{
    for (int p = 0; p < kNumTrackParams; ++p) out[p] = kTrackParams[p].def;
    const auto& r = kRoles[role < 0 ? 0 : (role >= kNumRoles ? kNumRoles - 1 : role)];
    out[tRole] = (float) role; out[tHp] = r.hpHz; out[tTarget] = r.targetLufs; out[tLevel] = r.level; out[tPunch] = r.punch;
    if (r.deEssHz > 0.0f) { out[tDeEss] = 30.0f; out[tDeEssHz] = r.deEssHz; }
}

inline float clampTrack (int p, float v) { const auto& i = kTrackParams[p]; return v < i.lo ? i.lo : (v > i.hi ? i.hi : v); }
} // namespace trk
} // namespace apo
