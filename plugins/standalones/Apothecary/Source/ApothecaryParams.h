#pragma once
// Apothecary - Mix: parameter table, specs, factory presets and help (plain C++17, no JUCE).
// The processor builds its APVTS from kParams (float / toggle / choice); the engine reads the
// same values as a float array indexed by ParamIndex (choices and toggles as 0, 1, 2, ...).
// Ids are stable: never rename one (sessions store them).

namespace apo
{
// ---- speaker groups (engine channel order L R C LFE Ls Rs Lsr Rsr) -------------------------
enum Group : int { gFront = 0, gCentre, gLfe, gSides, gRears, kNumGroups };
inline constexpr const char* kGroupNames[kNumGroups] = { "Front", "Centre", "LFE", "Sides", "Rears" };

// per-group fields, in this order for every group (index = gp (group, field))
enum GroupField : int { gfTrim = 0, gfLowDb, gfLowHz, gfB1Db, gfB1Hz, gfB1Q, gfB2Db, gfB2Hz, gfB2Q,
                        gfHighDb, gfHighHz, gfSens, gfDepth, kGF };

enum ParamIndex : int
{
    // macros
    pWeight = 0, pAir, pDepth, pPunch,
    // whole-bed tone
    pRumbleHp, pTilt,
    // glue compressor
    pGlueThresh, pGlueRatio, pGlueAttack, pGlueRelease, pGlueMakeup, pGlueLink, pGlueMix,
    // space
    pFrontWidth, pSurWidth, pSurBalance, pMonoBass, pSurFlip,
    // dialogue lift
    pDlgLift, pDlgDepth,
    // LFE management
    pLfeLowpass, pBassRedirect, pLfeLimit, pLfeCeiling,
    // spec master
    pSpecOn, pSpec, pTarget, pCeiling, pMaxLra, pSpecLfeCeil, pRiderSpeed, pRiderRange, pHold,
    // bus out
    pBusLimit, pBusCeiling, pOutput,
    // doctor / host
    pAuto, pBypass,
    // what the doctor judges against (Context)
    pContext,
    kFirstGroupParam,
    kNumParams = kFirstGroupParam + kNumGroups * kGF
};

inline constexpr int gp (int group, int field) { return kFirstGroupParam + group * kGF + field; }

enum ParamKind : int { kFloat = 0, kToggle, kChoice };

struct ParamInfo
{
    const char* id;
    const char* name;
    float lo, hi, def;
    float centre;          // skew centre for the knob (0 = linear)
    int decimals;
    const char* unit;
    int kind;              // ParamKind
    const char* choices;   // '|'-separated for kChoice
    const char* help;
};

// ---- doctor contexts: the curve the doctor judges against and how strict it is --------------
// Curves are dB relative to pink noise, 10 bands (Rumble .. Air), only their shape counts (the
// doctor normalises on the mid bands). Index 5 (Reference) is the measured curve, 6 is the menu
// entry "Measure reference now" (never a stored value).
enum Context : int { kCtxMix = 0, kCtxMusic, kCtxFilm, kCtxGame, kCtxDialogue, kCtxReference, kCtxMeasure, kNumContexts };
inline constexpr const char* kContextChoices = "Mix (default)|Music|Film|Game|Dialogue|Reference|Measure reference now";
inline constexpr float kContextCurve[kCtxReference + 1][10] = {
    { -4.0f, 0.0f, 0.5f, 0.5f, 0.0f, -0.5f, -2.5f, -4.0f, -5.5f, -6.5f },    // Mix (the original curve)
    { -4.0f, 0.5f, 1.0f, 0.5f, 0.0f, -0.5f, -2.0f, -3.0f, -4.5f, -5.0f },    // Music: fuller low end, more air
    { -5.0f, 0.5f, 1.0f, 0.5f, 0.0f, -0.5f, -2.5f, -4.5f, -6.5f, -8.0f },    // Film: warm, less top
    { -4.0f, 0.0f, 0.5f, 0.5f, 0.0f, -0.5f, -2.0f, -3.5f, -5.0f, -6.0f },    // Game: between Mix and Music
    { -10.0f, -7.0f, -3.0f, 0.0f, 1.0f, 1.0f, 0.0f, -3.0f, -7.0f, -12.0f },  // Dialogue: voice-centred, no weight below 100 Hz
    { -4.0f, 0.0f, 0.5f, 0.5f, 0.0f, -0.5f, -2.5f, -4.0f, -5.5f, -6.5f } };  // Reference (replaced by the measured curve)
// how strict: tonal rules (Rumble .. Dull) and the Loudness-jumps rule scale their look / problem
// thresholds by this; Squashed flags a crest factor under the context's number (dB).
inline constexpr float kContextTonalScale[kCtxReference + 1] = { 1.0f, 0.9f, 1.2f, 1.1f, 1.0f, 0.9f };
inline constexpr float kContextJumpScale [kCtxReference + 1] = { 1.0f, 1.0f, 1.5f, 1.3f, 1.2f, 1.0f };
inline constexpr float kContextCrestRef  [kCtxReference + 1] = { 6.0f, 6.0f, 7.0f, 6.0f, 7.0f, 6.0f };

// ---- specs (Spec Master targets) -------------------------------------------------------------
struct Spec { const char* name; float target, ceiling, maxLra, lfeCeiling, tolerance; };
enum SpecIndex : int { kSpecStreaming = 0, kSpecStreaming16, kSpecMobile, kSpecEbu, kSpecAtsc,
                       kSpecGame24, kSpecGame23, kSpecCinema, kSpecCustom, kNumSpecs };
// maxLra 0 = no LRA limit. Cinema is an approximation: theatrical mixes are calibrated by level, not LUFS.
inline constexpr Spec kSpecs[kNumSpecs] = {
    { "Streaming -14",             -14.0f, -1.0f,  0.0f, -1.0f, 1.0f },
    { "Streaming loud -16 (Apple)", -16.0f, -1.0f,  0.0f, -1.0f, 1.0f },
    { "Mobile -16",                -16.0f, -1.0f, 10.0f, -1.0f, 1.0f },
    { "Broadcast EBU R128 -23",    -23.0f, -1.0f, 20.0f, -1.0f, 0.5f },
    { "Broadcast ATSC A/85 -24",   -24.0f, -2.0f,  0.0f, -2.0f, 2.0f },
    { "Console / game -24",        -24.0f, -1.0f,  0.0f, -1.0f, 2.0f },
    { "Console / game -23",        -23.0f, -1.0f,  0.0f, -1.0f, 2.0f },
    { "Cinema -27 / -2 dBTP",      -27.0f, -2.0f,  0.0f, -2.0f, 2.0f },
    { "Custom",                    -23.0f, -1.0f,  0.0f, -1.0f, 1.0f }, // values come from the params
};
inline constexpr const char* kSpecChoices = "Streaming -14|Streaming loud -16 (Apple)|Mobile -16|Broadcast EBU R128 -23|Broadcast ATSC A/85 -24|Console / game -24|Console / game -23|Cinema -27 / -2 dBTP|Custom";

// ---- the table -----------------------------------------------------------------------------
#define APO_F(id, nm, lo, hi, def, ctr, dec, unit, help) { id, nm, lo, hi, def, ctr, dec, unit, kFloat, nullptr, help }
#define APO_T(id, nm, def, help) { id, nm, 0.0f, 1.0f, def, 0.0f, 0, "", kToggle, nullptr, help }
#define APO_C(id, nm, n, def, choices, help) { id, nm, 0.0f, (float) (n - 1), def, 0.0f, 0, "", kChoice, choices, help }

#define APO_GROUP(P, N, SENS) \
    APO_F (P "Trim",   N " Trim",        -24.0f, 12.0f, 0.0f, 0.0f, 1, "dB", "Level of this speaker group."), \
    APO_F (P "LowDb",  N " Low Shelf",   -12.0f, 12.0f, 0.0f, 0.0f, 1, "dB", "Low shelf gain for this group. 0 is off."), \
    APO_F (P "LowHz",  N " Low Freq",     30.0f, 500.0f, 100.0f, 120.0f, 0, "Hz", "Corner of the low shelf."), \
    APO_F (P "B1Db",   N " Low-Mid Bell", -12.0f, 12.0f, 0.0f, 0.0f, 1, "dB", "Low-mid bell (mud, box, body). The doctor's mud and boxiness fixes set it. 0 is off."), \
    APO_F (P "B1Hz",   N " Low-Mid Freq", 60.0f, 2000.0f, 300.0f, 300.0f, 0, "Hz", "Centre of the low-mid bell."), \
    APO_F (P "B1Q",    N " Low-Mid Q",     0.3f, 6.0f, 1.0f, 1.2f, 2, "", "Width of the low-mid bell: low values are broad."), \
    APO_F (P "B2Db",   N " High-Mid Bell", -12.0f, 12.0f, 0.0f, 0.0f, 1, "dB", "High-mid bell (presence, harshness, sibilance). The doctor's harsh and sibilance fixes set it. 0 is off."), \
    APO_F (P "B2Hz",   N " High-Mid Freq", 1000.0f, 16000.0f, 3500.0f, 4000.0f, 0, "Hz", "Centre of the high-mid bell."), \
    APO_F (P "B2Q",    N " High-Mid Q",    0.3f, 6.0f, 1.4f, 1.2f, 2, "", "Width of the high-mid bell."), \
    APO_F (P "HighDb", N " High Shelf",  -12.0f, 12.0f, 0.0f, 0.0f, 1, "dB", "High shelf gain for this group. 0 is off."), \
    APO_F (P "HighHz", N " High Freq",   1500.0f, 16000.0f, 8000.0f, 6000.0f, 0, "Hz", "Corner of the high shelf."), \
    APO_F (P "Sens",   N " Glue Sens",   -24.0f, 12.0f, SENS, 0.0f, 1, "dB", "How strongly this group pushes the glue compressor (added to its level before the threshold). -24 almost ignores it."), \
    APO_F (P "Depth",  N " Glue Depth",    0.0f, 100.0f, 100.0f, 0.0f, 0, "%", "How much of the glue gain reduction this group receives. 0 leaves it untouched.")

inline const ParamInfo kParams[] =
{
    APO_F ("weight", "Weight", 0.0f, 100.0f, 0.0f, 0.0f, 0, "%", "Low-end weight: a low shelf, gentle low-band saturation and more sub (LFE up a little on 5.1/7.1), at the same loudness."),
    APO_F ("air",    "Air",    0.0f, 100.0f, 0.0f, 0.0f, 0, "%", "Openness on top: a high shelf and a gentle harmonic exciter above 4 kHz, at the same loudness."),
    APO_F ("depth",  "Depth",  0.0f, 100.0f, 0.0f, 0.0f, 0, "%", "Space without reverb: wider fronts, surrounds a little up and a decorrelated (phase-only, echo-free) bloom from the fronts into the sides and surrounds. Does nothing on mono."),
    APO_F ("punch",  "Punch",  0.0f, 100.0f, 0.0f, 0.0f, 0, "%", "Attack: a transient shaper plus parallel compression, linked across the bed, at the same loudness."),

    APO_F ("rumbleHp", "Rumble Filter", 0.0f, 80.0f, 0.0f, 30.0f, 0, "Hz", "High-pass below this pitch on every channel except the LFE (removes rumble and DC). 0 is off."),
    APO_F ("tilt",     "Tilt",         -6.0f, 6.0f, 0.0f, 0.0f, 1, "dB", "Tilts the whole bed (not the LFE) around 1 kHz: positive is brighter, negative is darker."),

    APO_F ("glueThresh",  "Glue Threshold", -40.0f, 0.0f, -18.0f, 0.0f, 1, "dB", "Level where the glue compressor starts."),
    APO_F ("glueRatio",   "Glue Ratio",       1.0f, 10.0f, 1.0f, 3.0f, 2, ":1", "Glue compressor ratio. 1:1 is off."),
    APO_F ("glueAttack",  "Glue Attack",      0.1f, 100.0f, 10.0f, 10.0f, 1, "ms", "How fast the glue compressor clamps down."),
    APO_F ("glueRelease", "Glue Release",    20.0f, 2000.0f, 200.0f, 250.0f, 0, "ms", "How fast it lets go."),
    APO_F ("glueMakeup",  "Glue Makeup",      0.0f, 12.0f, 0.0f, 0.0f, 1, "dB", "Gain after the glue compressor."),
    APO_F ("glueLink",    "Glue Link",        0.0f, 100.0f, 100.0f, 0.0f, 0, "%", "100: one detector for the whole bed (the image stays put). 0: each speaker group compresses on its own."),
    APO_F ("glueMix",     "Glue Mix",         0.0f, 100.0f, 100.0f, 0.0f, 0, "%", "Blend of compressed and uncompressed (parallel compression below 100)."),

    APO_F ("frontWidth", "Front Width",     0.0f, 200.0f, 100.0f, 0.0f, 0, "%", "Width of the front L/R (mid/side; the centre of the image is never touched). 100 is unchanged."),
    APO_F ("surWidth",   "Surround Width",  0.0f, 200.0f, 100.0f, 0.0f, 0, "%", "Width of the side and rear pairs."),
    APO_F ("surBalance", "Surround Balance", -6.0f, 6.0f, 0.0f, 0.0f, 1, "dB", "Positive brings the surrounds forward and the fronts back by half each; negative the other way. The centre is not touched."),
    APO_F ("monoBass",   "Mono Bass",       0.0f, 250.0f, 0.0f, 120.0f, 0, "Hz", "Below this pitch each pair (front, sides, rears) is made mono: tighter low end and no bass cancelling in a fold-down. 0 is off."),
    APO_C ("surFlip",    "Surround Polarity", 4, 0.0f, "Normal|Flip sides|Flip rears|Flip both", "Flips the polarity of the side and/or rear surrounds (fixes surrounds that cancel against the fronts in a fold-down)."),

    APO_F ("dlgLift",  "Dialogue Lift",  0.0f, 100.0f, 0.0f, 0.0f, 0, "%", "When the centre carries speech, gently ducks 1-4 kHz in the other channels so the words come through. 5.1 and 7.1 only."),
    APO_F ("dlgDepth", "Dialogue Depth", 1.0f, 9.0f, 4.0f, 0.0f, 1, "dB", "The most Dialogue Lift ever ducks."),

    APO_F ("lfeLowpass",   "LFE Low-Pass",   0.0f, 200.0f, 0.0f, 120.0f, 0, "Hz", "Steep low-pass on the LFE (24 dB/oct). 0 is off."),
    APO_F ("bassRedirect", "Bass Redirect",  0.0f, 160.0f, 0.0f, 90.0f, 0, "Hz", "Bass management: below this pitch the main channels' bass moves into the LFE (at -10 dB, since the LFE plays back 10 dB hotter). 0 is off."),
    APO_T ("lfeLimit",     "LFE Limit",      0.0f, "Limits the LFE channel on its own to the LFE ceiling (true peak, look-ahead)."),
    APO_F ("lfeCeiling",   "LFE Ceiling",  -24.0f, 0.0f, -6.0f, 0.0f, 1, "dBTP", "The most the LFE may reach when LFE Limit is on."),

    APO_T ("specOn",      "Spec Master",   0.0f, "Turns on the slow level ride and the true-peak limiter that land the mix on the target."),
    APO_C ("spec",        "Spec",          kNumSpecs, 0.0f, kSpecChoices, "What you deliver to. Picking one sets the target, ceiling, LRA and LFE ceiling; editing any of them switches to Custom."),
    APO_F ("target",      "Target",       -36.0f, -6.0f, -14.0f, 0.0f, 1, "LUFS", "Integrated loudness to land on."),
    APO_F ("ceiling",     "TP Ceiling",    -9.0f, 0.0f, -1.0f, 0.0f, 1, "dBTP", "True-peak ceiling the output never passes while the loudness target is on."),
    APO_F ("maxLra",      "Max LRA",        0.0f, 30.0f, 0.0f, 0.0f, 1, "LU", "Largest loudness range allowed. Above it the ride follows the loudness more closely, which narrows the range. 0 is no limit."),
    APO_F ("specLfeCeil", "Spec LFE Ceiling", -24.0f, 0.0f, -1.0f, 0.0f, 1, "dBTP", "LFE true-peak ceiling while the loudness target is on."),
    APO_C ("riderSpeed",  "Rider Speed",   3, 1.0f, "Slow|Medium|Fast", "How quickly the ride follows the loudness. Slow keeps the dynamics, Fast holds the loudness tighter."),
    APO_F ("riderRange",  "Rider Range",    3.0f, 18.0f, 12.0f, 0.0f, 1, "dB", "The most the ride moves the level up or down."),
    APO_T ("hold",        "Hold",           0.0f, "Freezes the ride at its current gain (the limiter keeps working)."),

    APO_T ("busLimit",   "Bus Limiter",   0.0f, "True-peak look-ahead limiter at the end of the chain (also on while the loudness target is on)."),
    APO_F ("busCeiling", "Bus Ceiling",  -12.0f, 0.0f, -1.0f, 0.0f, 1, "dBTP", "Ceiling of the bus limiter. With the loudness target on, the lower of this and its peak ceiling is used."),
    APO_F ("output",     "Output",       -24.0f, 12.0f, 0.0f, 0.0f, 1, "dB", "Output level (before the limiter)."),

    APO_T ("auto",   "Auto Doctor", 0.0f, "Lets the doctor apply its own safe fixes slowly (one small step every few seconds, within the fix limits). Off by default: nothing changes unless you press a fix."),
    APO_T ("bypass", "Bypass",      0.0f, "Plays the input untouched with the same delay (click-free)."),
    APO_C ("context", "Doctor Context", 7, 0.0f, kContextChoices, "What the doctor judges the mix against: a tone curve and how strict each rule is. Mix is the original all-round curve; Music, Film, Game and Dialogue move the curve and the strictness. Reference uses the curve measured from a track you like: pick 'Measure reference now' while that track plays through the plugin (a few seconds of audio first)."),

    APO_GROUP ("fr",  "Front",  0.0f),
    APO_GROUP ("ce",  "Centre", 0.0f),
    APO_GROUP ("lfe", "LFE",   -6.0f),
    APO_GROUP ("sd",  "Sides",  0.0f),
    APO_GROUP ("rr",  "Rears",  0.0f),
};
#undef APO_GROUP
#undef APO_F
#undef APO_T
#undef APO_C

static_assert (sizeof (kParams) / sizeof (kParams[0]) == (unsigned) kNumParams, "parameter table and ParamIndex disagree");

// Parameters a preset never touches (host bypass, the auto switch).
inline bool presetSkips (int p) { return p == pBypass || p == pAuto || p == pContext; }

// ---- factory presets: each sets only what it needs, everything else goes to its default ------
struct PV { int p; float v; };
struct Preset { const char* name; int n; PV v[28]; };

#define APO_ALLMAIN(F, V) { gp (gFront, F), V }, { gp (gCentre, F), V }, { gp (gSides, F), V }, { gp (gRears, F), V }

inline const Preset kPresets[] =
{
    { "Clean Slate", 0, {} },
    { "Game Mix Glue", 13, { { pGlueThresh, -20 }, { pGlueRatio, 2.0f }, { pGlueAttack, 20 }, { pGlueRelease, 250 }, { pGlueMakeup, 1.5f }, { pPunch, 15 }, { pBusLimit, 1 }, { pRumbleHp, 25 }, { pMonoBass, 90 }, { pLfeLowpass, 120 }, { pGlueMix, 85 }, { pDepth, 15 }, { pAir, 10 } } },
    { "Dialogue First", 15, { { pDlgLift, 70 }, { pDlgDepth, 5 }, { gp (gCentre, gfTrim), 1.5f }, { gp (gCentre, gfB2Db), 1.5f }, { gp (gCentre, gfB2Hz), 3000 }, { gp (gCentre, gfB2Q), 1.0f }, { gp (gCentre, gfB1Db), -1.5f }, { gp (gCentre, gfB1Hz), 250 }, { pRumbleHp, 40 }, { pGlueRatio, 2 }, { pGlueThresh, -24 }, { pGlueAttack, 15 }, { pSurBalance, -1 }, { gp (gCentre, gfHighDb), 1 }, { gp (gCentre, gfHighHz), 9000 } } },
    { "Streaming Master", 15, { { pSpecOn, 1 }, { pSpec, kSpecStreaming }, { pTarget, -14 }, { pCeiling, -1 }, { pGlueRatio, 1.5f }, { pGlueThresh, -18 }, { pWeight, 10 }, { pAir, 10 }, { pRumbleHp, 25 }, { pMonoBass, 100 }, { pRiderRange, 8 }, { pBusLimit, 1 }, { pBusCeiling, -1 }, { pGlueAttack, 25 }, { pFrontWidth, 105 } } },
    { "Broadcast Safe", 18, { { pSpecOn, 1 }, { pSpec, kSpecEbu }, { pTarget, -23 }, { pCeiling, -1 }, { pMaxLra, 20 }, { pSpecLfeCeil, -1 }, { pGlueRatio, 2.0f }, { pGlueThresh, -26 }, { pRiderSpeed, 0 }, { pRumbleHp, 30 }, { pDlgLift, 30 }, { pRiderRange, 9 }, { pBusLimit, 1 }, { pBusCeiling, -1 }, { pLfeLowpass, 120 }, { pLfeLimit, 1 }, { pLfeCeiling, -3 }, { pMonoBass, 100 } } },
    { "ATSC Delivery", 13, { { pSpecOn, 1 }, { pSpec, kSpecAtsc }, { pTarget, -24 }, { pCeiling, -2 }, { pSpecLfeCeil, -2 }, { pRiderSpeed, 0 }, { pRumbleHp, 30 }, { pGlueRatio, 1.8f }, { pGlueThresh, -26 }, { pDlgLift, 30 }, { pRiderRange, 9 }, { pLfeLowpass, 120 }, { pBusLimit, 1 } } },
    { "Console Game -24", 15, { { pSpecOn, 1 }, { pSpec, kSpecGame24 }, { pTarget, -24 }, { pCeiling, -1 }, { pGlueRatio, 1.6f }, { pGlueThresh, -28 }, { pLfeLowpass, 120 }, { pRumbleHp, 25 }, { pMonoBass, 90 }, { pRiderRange, 10 }, { pBusLimit, 1 }, { pDlgLift, 25 }, { pLfeLimit, 1 }, { pLfeCeiling, -4 }, { pSurWidth, 110 } } },
    { "Mobile Loud", 16, { { pSpecOn, 1 }, { pSpec, kSpecMobile }, { pTarget, -16 }, { pMaxLra, 10 }, { pGlueRatio, 2.5f }, { pGlueThresh, -22 }, { pPunch, 20 }, { pMonoBass, 120 }, { pRiderSpeed, 2 }, { pRumbleHp, 40 }, { pTilt, 0.5f }, { pRiderRange, 12 }, { pBusLimit, 1 }, { pFrontWidth, 105 }, { pGlueAttack, 15 }, { pLfeLowpass, 100 } } },
    { "Weight and Air", 7, { { pWeight, 40 }, { pAir, 35 }, { pRumbleHp, 22 }, { pMonoBass, 80 }, { pGlueRatio, 1.5f }, { pGlueThresh, -22 }, { pLfeLowpass, 110 } } },
    { "Surround Tamer", 14, { { pSurBalance, -2 }, { pSurWidth, 80 }, { gp (gSides, gfSens), 3 }, { gp (gRears, gfSens), 3 }, { pRumbleHp, 25 }, { gp (gSides, gfHighDb), -1.5f }, { gp (gRears, gfHighDb), -1.5f }, { pGlueRatio, 1.5f }, { pGlueThresh, -24 }, { pMonoBass, 100 }, { pDlgLift, 30 }, { pLfeLowpass, 120 }, { gp (gRears, gfTrim), -1 }, { pGlueAttack, 25 } } },
    { "Wide and Deep", 9, { { pDepth, 50 }, { pFrontWidth, 115 }, { pSurWidth, 120 }, { pSurBalance, 1 }, { pMonoBass, 90 }, { pRumbleHp, 25 }, { pAir, 10 }, { pGlueRatio, 1.3f }, { pGlueThresh, -24 } } },
    { "Punchy Bus", 10, { { pPunch, 45 }, { pGlueRatio, 1.5f }, { pGlueThresh, -20 }, { pGlueAttack, 30 }, { pRumbleHp, 30 }, { pGlueRelease, 150 }, { pGlueMix, 80 }, { pTilt, 0.3f }, { pMonoBass, 80 }, { pWeight, 15 } } },
    { "Mud Remover", 17, { APO_ALLMAIN (gfB1Db, -3.0f), APO_ALLMAIN (gfB1Hz, 280.0f), APO_ALLMAIN (gfB1Q, 1.0f), { pRumbleHp, 30 }, { pTilt, 0.5f }, { pGlueRatio, 1.3f }, { pGlueThresh, -24 }, { pDlgLift, 20 } } },
    { "De-Harsh", 16, { APO_ALLMAIN (gfB2Db, -2.5f), APO_ALLMAIN (gfB2Hz, 3500.0f), APO_ALLMAIN (gfB2Q, 1.2f), { pTilt, -0.5f }, { pGlueRatio, 1.3f }, { pGlueThresh, -22 }, { pRumbleHp, 25 } } },
    { "Bass Managed 5.1", 9, { { pBassRedirect, 80 }, { pLfeLowpass, 120 }, { pLfeLimit, 1 }, { pLfeCeiling, -3 }, { pRumbleHp, 25 }, { pMonoBass, 80 }, { pWeight, 10 }, { pBusLimit, 1 }, { pBusCeiling, -1 } } },
    { "LFE Safe", 9, { { pLfeLowpass, 120 }, { pLfeLimit, 1 }, { pLfeCeiling, -6 }, { gp (gLfe, gfSens), -12 }, { gp (gLfe, gfTrim), -1.5f }, { pRumbleHp, 28 }, { pBassRedirect, 70 }, { pMonoBass, 90 }, { gp (gLfe, gfDepth), 60 } } },
    { "Cinema Stem", 16, { { pSpecOn, 1 }, { pSpec, kSpecCinema }, { pTarget, -27 }, { pCeiling, -2 }, { pSpecLfeCeil, -2 }, { pDlgLift, 40 }, { pRumbleHp, 25 }, { pRiderSpeed, 0 }, { pRiderRange, 8 }, { pBusLimit, 1 }, { pLfeLimit, 1 }, { pLfeCeiling, -3 }, { pLfeLowpass, 120 }, { pGlueRatio, 1.3f }, { pGlueThresh, -26 }, { pSurWidth, 105 } } },
    { "Mono-Safe Low End", 8, { { pMonoBass, 120 }, { pFrontWidth, 95 }, { pRumbleHp, 25 }, { pLfeLowpass, 120 }, { pBassRedirect, 70 }, { pGlueRatio, 1.4f }, { pGlueThresh, -22 }, { pSurWidth, 95 } } },
    { "Warm Glue", 13, { { pGlueMakeup, 2.0f }, { pWeight, 25 }, { pGlueRatio, 2.0f }, { pGlueThresh, -22 }, { pGlueAttack, 30 }, { pGlueRelease, 400 }, { gp (gFront, gfHighDb), -1.0f }, { gp (gFront, gfHighHz), 9000 }, { pGlueMix, 90 }, { pRumbleHp, 25 }, { pTilt, -0.5f }, { pMonoBass, 80 }, { pDepth, 15 } } },
    { "Air Lift", 7, { { pAir, 50 }, { pRumbleHp, 25 }, { pTilt, 0.5f }, { pMonoBass, 90 }, { pLfeLowpass, 120 }, { pSurWidth, 105 }, { pDepth, 10 } } },
};
#undef APO_ALLMAIN

inline constexpr int kNumPresets = (int) (sizeof (kPresets) / sizeof (kPresets[0]));

// Writes the full value array of preset i (defaults + its values); bypass/auto keep `current`.
inline void presetValues (int i, const float* current, float* out)
{
    for (int p = 0; p < kNumParams; ++p) out[p] = presetSkips (p) && current ? current[p] : kParams[p].def;
    if (i < 0 || i >= kNumPresets) return;
    for (int k = 0; k < kPresets[i].n; ++k) out[kPresets[i].v[k].p] = kPresets[i].v[k].v;
}

inline void defaultValues (float* out) { for (int p = 0; p < kNumParams; ++p) out[p] = kParams[p].def; }

inline float clampParam (int p, float v)
{
    const auto& i = kParams[p];
    return v < i.lo ? i.lo : (v > i.hi ? i.hi : v);
}
} // namespace apo
