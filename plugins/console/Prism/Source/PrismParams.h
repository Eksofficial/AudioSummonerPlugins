#pragma once

// Prism 3.0 parameter table: one network of up to eight echoes. The global controls make the pattern (Time, Echoes, Pattern, Feedback, Routing,
// Reverse, Colour, Delay Mode); five lanes of eight (time, level, pitch, filter, place) adjust each echo of it.

#include "SkParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <string>
#include <vector>

namespace prm
{
    inline const char* const kDivNames[9]     = { "1/16", "1/8T", "1/8", "1/8.", "1/4T", "1/4", "1/4.", "1/2", "1 Bar" };
    inline constexpr double kDivBeats[9]      = { 0.25, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 2.0, 4.0 };
    inline const char* const kModeNames[4]    = { "Fade", "Doppler", "Shimmer", "De-Shimmer" };
    inline const char* const kRouteNames[4]   = { "Parallel", "Ping Pong", "Cascade", "Adrift" };
    inline const char* const kColourNames[10] = { "Dark", "Thin", "Crush", "Warm", "Fold", "Distort", "Stone", "Metal", "Wood", "Ice" };
    inline const char* const kPathNames[4]    = { "Fixed", "Circle", "Bounce", "Random" };
    inline const char* const kTailNames[3]    = { "Ring Out", "Cut", "Fade" };
    inline const char* const kDuckKeyNames[4] = { "Whole Sound", "Lows Only", "Middle Only", "Highs Only" };

    enum Mode { mFade = 0, mDoppler, mShimmer, mDeShimmer };
    enum Routing { rParallel = 0, rPingPong, rCascade, rAdrift };
    enum Colour { cDark = 0, cThin, cCrush, cWarm, cFold, cDistort, cStone, cMetal, cWood, cIce, kColours };
    constexpr int kEchoes = 8;

    enum ParamIndex
    {
        pMode, pRouting, pSync, pTime, pDiv, pEchoes, pPattern, pFeedback, pReverse, pInterval, pColour, pDepth, pGrain,
        pWidth, pWobble, pWobRate, pGlide, pHumanize,
        pDuck, pDuckAtk, pDuckRel, pDuckKey, pDuckSens,
        pFreeze, pFrzBars, pPurge, pTail, pFade,
        pMix, pOutput, pCeiling,
        pPath, pStep, pDistance, pRearLvl, pGDist,
        pTime0,                                   // lanes: kEchoes each
        pLevel0 = pTime0 + kEchoes,
        pPitch0 = pLevel0 + kEchoes,
        pFilter0 = pPitch0 + kEchoes,
        pPlace0 = pFilter0 + kEchoes,
        kNumParams = pPlace0 + kEchoes
    };
    inline constexpr float kPlaceDef[kEchoes] = { 0.0f, -60.0f, 60.0f, -30.0f, 30.0f, -120.0f, 120.0f, 180.0f };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("mode",     "Delay Mode", kModeNames, 0),
        sk::choice ("topology", "Routing",    kRouteNames, 0),
        sk::toggle ("sync",     "Tempo Sync", false),
        sk::cont   ("time",     "Time", 10.0f, 2000.0f, 1.0f, 500.0f, 0, "ms", 400.0f),
        sk::choice ("div",      "Note", kDivNames, 5),
        sk::cont   ("echoes",   "Echoes",   1.0f, 8.0f, 1.0f, 4.0f, 0, ""),
        sk::cont   ("pattern",  "Pattern",  0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("feedback", "Feedback", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("reverse",  "Reverse",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("interval", "Interval", 1.0f, 12.0f, 1.0f, 12.0f, 0, "st"),
        sk::choice ("colour",   "Colour",   kColourNames, 0),
        sk::cont   ("depth",    "Depth",    0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("grain",    "Grain",    20.0f, 500.0f, 1.0f, 150.0f, 0, "ms", 150.0f),
        sk::cont   ("spread",   "Width",    0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("wobble",   "Wobble",   0.0f, 100.0f, 1.0f, 8.0f, 0, "%"),
        sk::cont   ("wobrate",  "Wobble Rate", 0.25f, 4.0f, 0.01f, 1.0f, 2, "x", 1.0f),
        sk::cont   ("glide",    "Glide",    0.1f, 5.0f, 0.01f, 0.4f, 2, "s", 0.5f),
        sk::cont   ("humanize", "Humanize", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("duck",     "Duck",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("duckatk",  "Duck Attack",  1.0f, 500.0f, 1.0f, 5.0f, 0, "ms", 30.0f),
        sk::cont   ("duckrel",  "Duck Release", 5.0f, 2000.0f, 1.0f, 250.0f, 0, "ms", 200.0f),
        sk::choice ("duckkey",  "Duck Listens To", kDuckKeyNames, 0),
        sk::cont   ("ducksens", "Duck Sensitivity", -18.0f, 18.0f, 0.5f, 0.0f, 1, "dB"),
        sk::toggle ("freeze",   "Freeze",   false),
        sk::cont   ("frzbars",  "Freeze Length", 0.0f, 16.0f, 1.0f, 0.0f, 0, "bars"),
        sk::toggle ("purge",    "Purge",    false),
        sk::choice ("tail",     "When the Song Stops", kTailNames, 0),
        sk::cont   ("fade",     "Tail Fade", 0.1f, 10.0f, 0.1f, 2.0f, 1, "s", 2.0f),
        sk::cont   ("mix",      "Mix",      0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("output",   "Output",   -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",  -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::choice ("path",     "Echo Path", kPathNames, 0),
        sk::cont   ("step",     "Step",     0.0f, 360.0f, 1.0f, 90.0f, 0, "deg"),
        sk::cont   ("distance", "Radius",   0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("rearlvl",  "Rear Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("gdist",    "Distance", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
#define PRM_LANE(pre, nm, lo, hi, step, def, dec, unit) \
        sk::cont (pre "1", nm " 1", lo, hi, step, def, dec, unit), sk::cont (pre "2", nm " 2", lo, hi, step, def, dec, unit), \
        sk::cont (pre "3", nm " 3", lo, hi, step, def, dec, unit), sk::cont (pre "4", nm " 4", lo, hi, step, def, dec, unit), \
        sk::cont (pre "5", nm " 5", lo, hi, step, def, dec, unit), sk::cont (pre "6", nm " 6", lo, hi, step, def, dec, unit), \
        sk::cont (pre "7", nm " 7", lo, hi, step, def, dec, unit), sk::cont (pre "8", nm " 8", lo, hi, step, def, dec, unit)
        PRM_LANE ("etime",   "Echo Time",   -50.0f, 50.0f, 1.0f, 0.0f, 0, "%"),
        PRM_LANE ("elevel",  "Echo Level",  0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        PRM_LANE ("epitch",  "Echo Pitch",  -24.0f, 24.0f, 0.1f, 0.0f, 1, "st"),
        PRM_LANE ("efilter", "Echo Filter", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
#undef PRM_LANE
#define PRM_PLACE(n, d) sk::cont ("eplace" #n, "Echo Place " #n, -180.0f, 180.0f, 1.0f, d, 0, "deg")
        PRM_PLACE (1, 0.0f), PRM_PLACE (2, -60.0f), PRM_PLACE (3, 60.0f), PRM_PLACE (4, -30.0f), PRM_PLACE (5, 30.0f), PRM_PLACE (6, -120.0f), PRM_PLACE (7, 120.0f), PRM_PLACE (8, 180.0f),
#undef PRM_PLACE
    };

    // Where echo i (of n) falls, as a share of Time (the pattern repeats every Time): Pattern 0 is a tight strum just before Time, 0.5 an even
    // rhythm, 1 an uneven one; the Time lane then moves it by up to half a step either way. The window draws with the same function.
    inline double echoPos (int i, int n, double pattern, double laneTime)
    {
        static constexpr double uneven[kEchoes][kEchoes] =
        {
            { 1.0 }, { 0.62, 1.0 }, { 0.36, 0.61, 1.0 }, { 0.24, 0.55, 0.69, 1.0 }, { 0.19, 0.31, 0.63, 0.75, 1.0 },
            { 0.14, 0.33, 0.42, 0.67, 0.81, 1.0 }, { 0.11, 0.25, 0.44, 0.5, 0.72, 0.86, 1.0 }, { 0.09, 0.19, 0.34, 0.44, 0.59, 0.75, 0.84, 1.0 }
        };
        n = std::max (1, std::min (kEchoes, n)); i = std::max (0, std::min (n - 1, i));
        const double even = (double) (i + 1) / n, strum = 1.0 - (double) (n - 1 - i) * 0.03, odd = uneven[n - 1][i];
        const double p = pattern < 0.5 ? strum + (even - strum) * pattern * 2.0 : even + (odd - even) * (pattern - 0.5) * 2.0;
        return std::max (0.01, std::min (1.0, p + laneTime * 0.01 / n));
    }

    //==============================================================================
    // Presets. make (name, group, settings).time(...).level(...)...: a lane names the echoes from the first one on.
    struct Make
    {
        sk::Preset p; char group;
        Make (const char* n, char g, std::initializer_list<std::pair<int, float>> v) : group (g) { p.name = n; for (auto& x : v) p.values.push_back (x); }
        Make& lane (int first, std::initializer_list<float> v) { int i = 0; for (float x : v) p.values.push_back ({ first + i++, x }); return *this; }
        Make& time (std::initializer_list<float> v)   { return lane (pTime0, v); }
        Make& level (std::initializer_list<float> v)  { return lane (pLevel0, v); }
        Make& pitch (std::initializer_list<float> v)  { return lane (pPitch0, v); }
        Make& filter (std::initializer_list<float> v) { return lane (pFilter0, v); }
        Make& place (std::initializer_list<float> v)  { return lane (pPlace0, v); }
    };

    struct Bank { std::vector<sk::Preset> presets; std::string groups; };
    inline const Bank& bank();

    inline const std::vector<sk::Preset>& presets() { return bank().presets; }
    inline const char* presetGroups() { return bank().groups.c_str(); }
}

#include "PrismPresets.h"
#include "PrismHelp.h"
