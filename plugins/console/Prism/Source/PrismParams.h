#pragma once

// Prism parameter table and presets: a four-line delay that can also be a crystallizer (reversed grains, a pitch that steps with every repeat),
// with an effect section (high pass, low pass, saturation, distortion, bit crush) that works only on the echoes.

#include "SkParams.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace prm
{
    inline const char* const kDivNames[9]      = { "1/16", "1/8T", "1/8", "1/8.", "1/4T", "1/4", "1/4.", "1/2", "1 Bar" };
    inline constexpr double kDivBeats[9]       = { 0.25, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 2.0, 4.0 };
    inline const char* const kModeNames[4]     = { "Fade", "Doppler", "Shimmer", "De-Shimmer" };
    inline const char* const kTopologyNames[4] = { "Single", "Ping Pong", "Cascade", "Adrift" };
    inline const char* const kPathNames[4]     = { "Fixed", "Circle", "Bounce", "Random" };
    inline const char* const kTailNames[3]     = { "Ring Out", "Cut", "Fade" };
    inline const char* const kWobNames[3]      = { "Sine", "Triangle", "Random" };
    inline const char* const kTrailNames[5]    = { "Pentatonic", "Major", "Minor", "Whole Tone", "Bells" };
    inline const char* const kDuckKeyNames[4]  = { "Whole Sound", "Lows Only", "Middle Only", "Highs Only" };

    enum Mode { mFade = 0, mDoppler, mShimmer, mDeShimmer };
    enum Topology { tSingle = 0, tPingPong, tCascade, tAdrift };
    constexpr int kLines = 4;

    // every line has its own delay and its own echo effects: 12 controls a line (line 1 keeps the ids "time", "feedback"..., the others add 2, 3, 4)
    enum LineParam { lTime, lDiv, lFeedback, lPitch, lReverse, lHighPass, lLowPass, lSat, lDist, lBits, lRate, lSmear, kLineParams };

    enum ParamIndex
    {
        pMode, pTopology, pSync, pLines, pGrain, pSpread, pWobble, pDuck, pFreeze, pMix, pOutput, pCeiling,
        pLine0,
        pX0 = pLine0 + kLines * kLineParams,         // page 2
        pPath = pX0, pStep, pDistance, pRearLvl,
        pAngle0, pAngle1, pAngle2, pAngle3, pLvl0, pLvl1, pLvl2, pLvl3, pPol0, pPol1, pPol2, pPol3,
        pSwing, pHumanize, pDuckAtk, pDuckRel, pTail, pFade, pFrzBars, pWobShape, pWobRate, pGlide,
        pDuckKey, pDuckSens,
        pBetween, pBAngle0, pBAngle1, pBAngle2, pBAngle3, pBLvl0, pBLvl1, pBLvl2, pBLvl3, pBDistance, pSize,          // page 3: Place tables A / B, Size
        pTrail, pTrailLen, pTrailRoot, pTrailScale, pTrailSpin,                                                    // page 3: Magic Trail
        pLDist0, pLDist1, pLDist2, pLDist3,                                                                        // each line's own distance (a share of Distance): placed by dragging its dot
        pOcc, pOccSide, pOccWidth, pOccLeak,                                                                        // the wall, as in Vane (2.19.0)
        pGDist,                                                                     // the game Distance, shared by every console (SkDistance.h)
        kNumParams
    };
    constexpr int pSpacing = 9999;                 // only for presets and tests: line 2 to 4 sit at Time x (1 + line x Spacing); it is no longer a control
    constexpr int pL (int line, int k) { return pLine0 + line * kLineParams + k; }
    // line 1's controls (the first row), as the presets and the tests name them
    constexpr int pTime = pL (0, lTime), pDiv = pL (0, lDiv), pFeedback = pL (0, lFeedback), pPitch = pL (0, lPitch), pReverse = pL (0, lReverse),
                  pHighPass = pL (0, lHighPass), pLowPass = pL (0, lLowPass), pSat = pL (0, lSat), pDist = pL (0, lDist), pBits = pL (0, lBits),
                  pRate = pL (0, lRate), pSmear = pL (0, lSmear);

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("mode",     "Delay Mode", kModeNames, 0),
        sk::choice ("topology", "Topology",   kTopologyNames, 0),
        sk::toggle ("sync",     "Tempo Sync", false),
        sk::cont   ("lines",    "Lines",      1.0f, 4.0f, 1.0f, 1.0f, 0, ""),
        sk::cont   ("grain",    "Grain",      20.0f, 500.0f, 1.0f, 150.0f, 0, "ms", 150.0f),
        sk::cont   ("spread",   "Spread",     0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("wobble",   "Wobble",     0.0f, 100.0f, 1.0f, 10.0f, 0, "%"),
        sk::cont   ("duck",     "Duck",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("freeze",   "Freeze",     false),
        sk::cont   ("mix",      "Mix",        0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("output",   "Output",     -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",    -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        // line 1
        sk::cont   ("time", "Time", 10.0f, 2000.0f, 1.0f, 380.0f, 0, "ms", 400.0f),
        sk::choice ("div", "Note", kDivNames, 5),
        sk::cont   ("feedback", "Feedback", 0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("pitch", "Pitch", -24.0f, 24.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont   ("reverse", "Reverse", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("highpass", "High Pass", 20.0f, 4000.0f, 1.0f, 20.0f, 0, "Hz", 300.0f),
        sk::cont   ("lowpass", "Low Pass", 200.0f, 20000.0f, 1.0f, 12000.0f, 0, "Hz", 2500.0f),
        sk::cont   ("sat", "Saturation", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("dist", "Distortion", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("bits", "Bit Depth", 1.0f, 16.0f, 0.1f, 16.0f, 1, "bit"),
        sk::cont   ("rate", "Crush Rate", 1.0f, 40.0f, 0.1f, 1.0f, 1, "x", 4.0f),
        sk::cont   ("smear", "Smear", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        // line 2
        sk::cont   ("time2", "Time 2", 10.0f, 2000.0f, 1.0f, 570.0f, 0, "ms", 400.0f),
        sk::choice ("div2", "Note 2", kDivNames, 5),
        sk::cont   ("feedback2", "Feedback 2", 0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("pitch2", "Pitch 2", -24.0f, 24.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont   ("reverse2", "Reverse 2", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("highpass2", "High Pass 2", 20.0f, 4000.0f, 1.0f, 20.0f, 0, "Hz", 300.0f),
        sk::cont   ("lowpass2", "Low Pass 2", 200.0f, 20000.0f, 1.0f, 12000.0f, 0, "Hz", 2500.0f),
        sk::cont   ("sat2", "Saturation 2", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("dist2", "Distortion 2", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("bits2", "Bit Depth 2", 1.0f, 16.0f, 0.1f, 16.0f, 1, "bit"),
        sk::cont   ("rate2", "Crush Rate 2", 1.0f, 40.0f, 0.1f, 1.0f, 1, "x", 4.0f),
        sk::cont   ("smear2", "Smear 2", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        // line 3
        sk::cont   ("time3", "Time 3", 10.0f, 2000.0f, 1.0f, 760.0f, 0, "ms", 400.0f),
        sk::choice ("div3", "Note 3", kDivNames, 5),
        sk::cont   ("feedback3", "Feedback 3", 0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("pitch3", "Pitch 3", -24.0f, 24.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont   ("reverse3", "Reverse 3", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("highpass3", "High Pass 3", 20.0f, 4000.0f, 1.0f, 20.0f, 0, "Hz", 300.0f),
        sk::cont   ("lowpass3", "Low Pass 3", 200.0f, 20000.0f, 1.0f, 12000.0f, 0, "Hz", 2500.0f),
        sk::cont   ("sat3", "Saturation 3", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("dist3", "Distortion 3", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("bits3", "Bit Depth 3", 1.0f, 16.0f, 0.1f, 16.0f, 1, "bit"),
        sk::cont   ("rate3", "Crush Rate 3", 1.0f, 40.0f, 0.1f, 1.0f, 1, "x", 4.0f),
        sk::cont   ("smear3", "Smear 3", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        // line 4
        sk::cont   ("time4", "Time 4", 10.0f, 2000.0f, 1.0f, 950.0f, 0, "ms", 400.0f),
        sk::choice ("div4", "Note 4", kDivNames, 5),
        sk::cont   ("feedback4", "Feedback 4", 0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("pitch4", "Pitch 4", -24.0f, 24.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont   ("reverse4", "Reverse 4", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("highpass4", "High Pass 4", 20.0f, 4000.0f, 1.0f, 20.0f, 0, "Hz", 300.0f),
        sk::cont   ("lowpass4", "Low Pass 4", 200.0f, 20000.0f, 1.0f, 12000.0f, 0, "Hz", 2500.0f),
        sk::cont   ("sat4", "Saturation 4", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("dist4", "Distortion 4", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("bits4", "Bit Depth 4", 1.0f, 16.0f, 0.1f, 16.0f, 1, "bit"),
        sk::cont   ("rate4", "Crush Rate 4", 1.0f, 40.0f, 0.1f, 1.0f, 1, "x", 4.0f),
        sk::cont   ("smear4", "Smear 4", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("path",     "Echo Path",  kPathNames, 0),
        sk::cont   ("step",     "Step",       0.0f, 360.0f, 1.0f, 90.0f, 0, "deg"),
        sk::cont   ("distance", "Radius",     0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("rearlvl",  "Rear Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("angle1",   "Line 1 Angle", -180.0f, 180.0f, 1.0f, -60.0f, 0, "deg"), sk::cont ("angle2", "Line 2 Angle", -180.0f, 180.0f, 1.0f, -20.0f, 0, "deg"),
        sk::cont   ("angle3",   "Line 3 Angle", -180.0f, 180.0f, 1.0f, 20.0f, 0, "deg"),  sk::cont ("angle4", "Line 4 Angle", -180.0f, 180.0f, 1.0f, 60.0f, 0, "deg"),
        sk::cont   ("lvl1",     "Line 1 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"), sk::cont ("lvl2", "Line 2 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("lvl3",     "Line 3 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"), sk::cont ("lvl4", "Line 4 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::toggle ("pol1", "Line 1 Flip", false), sk::toggle ("pol2", "Line 2 Flip", false), sk::toggle ("pol3", "Line 3 Flip", false), sk::toggle ("pol4", "Line 4 Flip", false),
        sk::cont   ("swing",    "Swing",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("humanize", "Humanize",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("duckatk",  "Duck Attack", 1.0f, 500.0f, 1.0f, 2.0f, 0, "ms", 30.0f),
        sk::cont   ("duckrel",  "Duck Release", 5.0f, 2000.0f, 1.0f, 17.0f, 0, "ms", 200.0f),
        sk::choice ("tail",     "When the Song Stops", kTailNames, 0),
        sk::cont   ("fade",     "Tail Fade",  0.1f, 10.0f, 0.1f, 2.0f, 1, "s", 2.0f),
        sk::cont   ("frzbars",  "Freeze Length", 0.0f, 16.0f, 1.0f, 0.0f, 0, "bars"),
        sk::choice ("wobshape", "Wobble Shape", kWobNames, 0),
        sk::cont   ("wobrate",  "Wobble Rate", 0.25f, 4.0f, 0.01f, 1.0f, 2, "x", 1.0f),
        sk::cont   ("glide",    "Glide",      0.1f, 5.0f, 0.01f, 0.1f, 2, "s", 0.5f),
        sk::choice ("duckkey",  "Duck Listens To", kDuckKeyNames, 0),
        sk::cont   ("ducksens", "Duck Sensitivity", -18.0f, 18.0f, 0.5f, 0.0f, 1, "dB"),
        sk::cont   ("between",  "Between",    0.0f, 100.0f, 0.1f, 0.0f, 1, "%"),
        sk::cont   ("bangle1",  "B Line 1 Angle", -180.0f, 180.0f, 1.0f, -60.0f, 0, "deg"), sk::cont ("bangle2", "B Line 2 Angle", -180.0f, 180.0f, 1.0f, -20.0f, 0, "deg"),
        sk::cont   ("bangle3",  "B Line 3 Angle", -180.0f, 180.0f, 1.0f, 20.0f, 0, "deg"),  sk::cont ("bangle4", "B Line 4 Angle", -180.0f, 180.0f, 1.0f, 60.0f, 0, "deg"),
        sk::cont   ("blvl1",    "B Line 1 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"), sk::cont ("blvl2", "B Line 2 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("blvl3",    "B Line 3 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"), sk::cont ("blvl4", "B Line 4 Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("bdistance", "B Radius", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("size",     "Room Size",  0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("trail",    "Magic Trail", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("traillen", "Trail Length", 0.2f, 8.0f, 0.01f, 2.0f, 2, "s", 2.0f),
        sk::cont   ("trailroot", "Trail Pitch", -12.0f, 12.0f, 1.0f, 0.0f, 0, "st"),
        sk::choice ("trailscale", "Trail Scale", kTrailNames, 0),
        sk::cont   ("trailspin", "Trail Spin", -180.0f, 180.0f, 1.0f, 30.0f, 0, "deg/s"),
        sk::cont   ("ldist1", "Line 1 Radius", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"), sk::cont ("ldist2", "Line 2 Radius", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("ldist3", "Line 3 Radius", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"), sk::cont ("ldist4", "Line 4 Radius", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("occ", "Occlusion", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"), sk::cont ("occside", "Wall Side", -180.0f, 180.0f, 1.0f, 90.0f, 0, "deg"),
        sk::cont   ("occwidth", "Wall Width", 30.0f, 360.0f, 1.0f, 140.0f, 0, "deg"), sk::cont ("occleak", "Leak", 0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::cont   ("gdist", "Distance", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
    };

    // the line a preset's value reaches: a preset names line 1's controls and the other lines follow it (Spacing spreads the times)
    inline std::vector<sk::Preset> expandPresets (std::vector<sk::Preset> in)
    {
        for (auto& p : in)
        {
            float time = 380.0f, spacing = 0.5f, div = 5.0f, sync = 0.0f, lines = 1.0f;
            for (auto& kv : p.values) { if (kv.first == pTime) time = kv.second; if (kv.first == pSpacing) spacing = kv.second * 0.01f; if (kv.first == pDiv) div = kv.second; if (kv.first == pSync) sync = kv.second; if (kv.first == pLines) lines = kv.second; }
            std::vector<std::pair<int, float>> out;
            for (auto& kv : p.values)
            {
                if (kv.first == pSpacing || kv.first == pTime || kv.first == pDiv) continue;   // line 1's Time and Note are written below with the other lines
                out.push_back (kv.first == pReverse ? std::pair<int, float> { kv.first, 100.0f * std::max (0.0f, std::min (1.0f, kv.second * 0.01f * lines)) } : kv);
                const int k = kv.first - pLine0;
                if (kv.first >= pLine0 && k < kLineParams && k != lTime && k != lDiv)
                    for (int L = 1; L < kLines; ++L)
                        out.push_back ({ pL (L, k), k == lReverse ? 100.0f * std::max (0.0f, std::min (1.0f, kv.second * 0.01f * lines - (float) L)) : kv.second });   // Reverse used to reverse the lines in turn
            }
            for (int L = 0; L < kLines; ++L)
            {
                out.push_back ({ pL (L, lTime), std::round (time * (1.0f + (float) L * spacing)) });   // whole ms, the dial's step
                int best = (int) div;                                                  // in sync, the nearest note to Time x (1 + line x Spacing)
                const double want = kDivBeats[(int) div] * (1.0 + (double) L * spacing);
                for (int d = 0; d < 9; ++d) if (std::abs (kDivBeats[d] - want) < std::abs (kDivBeats[best] - want)) best = d;
                if (sync > 0.5f) out.push_back ({ pL (L, lDiv), (float) best });
                else if (L > 0 || div != 5.0f) out.push_back ({ pL (L, lDiv), div });
            }
            p.values = out;
        }
        return in;
    }

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p = expandPresets (
        {
            { "Clean Echo",        { { pLowPass, 20000 }, { pSpread, 0 }, { pWobble, 0 }, { pFeedback, 40 }, { pHighPass, 85 }, { pHumanize, 16 }, { pWobShape, 0 }, { pWobRate, 1.05f }, { pSize, 51 } } },
            { "Ping Pong 1/8",     { { pTopology, tPingPong }, { pSync, 1 }, { pDiv, 2 }, { pFeedback, 50 }, { pLowPass, 8000 }, { pWobble, 0 }, { pSwing, 20 }, { pHighPass, 75 }, { pHumanize, 6 }, { pWobShape, 0 }, { pWobRate, 0.95f }, { pSize, 50 } } },
            { "Tape Slap",         { { pMode, mDoppler }, { pTime, 95 }, { pFeedback, 12 }, { pWobble, 30 }, { pLowPass, 4500 }, { pHighPass, 90 }, { pSat, 30 }, { pMix, 30 }, { pWobShape, 2 }, { pGlide, 0.4 }, { pHumanize, 16 }, { pWobRate, 1.3f }, { pSize, 27 }, { pBits, 12 } } },
            { "Dotted Dream",      { { pSync, 1 }, { pDiv, 3 }, { pLines, 2 }, { pSpacing, 33 }, { pFeedback, 55 }, { pLowPass, 6000 }, { pSpread, 70 }, { pWobble, 15 }, { pMix, 38 }, { pWobShape, 1 }, { pHumanize, 15 }, { pHighPass, 110 }, { pSat, 12 }, { pWobRate, 0.95f }, { pSize, 50 }, { pLvl1, -2 }, { pSwing, 8 }, { pSmear, 25 } } },
            { "Crystallizer",      { { pTime, 420 }, { pPitch, 12 }, { pReverse, 100 }, { pGrain, 160 }, { pFeedback, 62 }, { pLowPass, 9000 }, { pSpread, 60 }, { pMix, 45 }, { pHumanize, 20 }, { pHighPass, 110 }, { pSat, 16 }, { pWobble, 14 }, { pWobShape, 0 }, { pWobRate, 1.05f }, { pSize, 55 }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 }, { pSmear, 25 }, { pTrail, 20 }, { pTrailLen, 3 }, { pTrailRoot, 0 }, { pTrailScale, 1 }, { pTrailSpin, 30 } } },
            { "Crystal Fifths",    { { pSync, 1 }, { pDiv, 5 }, { pLines, 2 }, { pPitch, 7 }, { pReverse, 100 }, { pGrain, 120 }, { pFeedback, 58 }, { pSpread, 80 }, { pLowPass, 8000 }, { pMix, 42 }, { pSwing, 15 }, { pHighPass, 110 }, { pSat, 18 }, { pWobble, 16 }, { pHumanize, 6 }, { pWobShape, 0 }, { pWobRate, 1.1f }, { pSize, 50 }, { pLvl1, -2 }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 }, { pSmear, 25 }, { pTrail, 20 }, { pTrailLen, 3 }, { pTrailRoot, 0 }, { pTrailScale, 1 }, { pTrailSpin, 30 } } },
            { "Crystal Fall",      { { pTime, 520 }, { pPitch, -5 }, { pReverse, 100 }, { pGrain, 200 }, { pFeedback, 65 }, { pLowPass, 5000 }, { pSpread, 60 }, { pMix, 42 }, { pHumanize, 25 }, { pWobShape, 2 }, { pHighPass, 110 }, { pSat, 12 }, { pWobble, 10 }, { pWobRate, 0.95f }, { pSize, 63 }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 }, { pSmear, 25 }, { pTrail, 20 }, { pTrailLen, 3 }, { pTrailRoot, 0 }, { pTrailScale, 1 }, { pTrailSpin, 30 } } },
            { "Shimmer",           { { pMode, mShimmer }, { pTime, 620 }, { pFeedback, 62 }, { pLowPass, 9000 }, { pSpread, 75 }, { pWobble, 25 }, { pMix, 40 }, { pPath, 1 }, { pStep, 45 }, { pHumanize, 10 }, { pHighPass, 110 }, { pSat, 12 }, { pWobShape, 1 }, { pWobRate, 0.7f }, { pSize, 71 }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 }, { pSmear, 25 }, { pTrail, 20 }, { pTrailLen, 3 }, { pTrailRoot, 0 }, { pTrailScale, 4 }, { pTrailSpin, 30 } } },
            { "Abyss",             { { pMode, mDeShimmer }, { pTime, 780 }, { pFeedback, 66 }, { pLowPass, 2200 }, { pWobble, 35 }, { pSpread, 60 }, { pMix, 45 }, { pWobShape, 2 }, { pWobRate, 0.5 }, { pPath, 3 }, { pSize, 85 }, { pHighPass, 110 }, { pSat, 16 }, { pHumanize, 16 }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 }, { pSmear, 25 }, { pTrail, 20 }, { pTrailLen, 3 }, { pTrailRoot, 0 }, { pTrailScale, 4 }, { pTrailSpin, 30 } } },
            { "Reverse Echo",      { { pTime, 500 }, { pReverse, 100 }, { pGrain, 250 }, { pFeedback, 35 }, { pLowPass, 10000 }, { pMix, 40 }, { pHumanize, 15 }, { pHighPass, 80 }, { pWobble, 12 }, { pWobShape, 0 }, { pWobRate, 1 }, { pSize, 61 } } },
            { "Freeze-Ready Pad",        { { pTime, 700 }, { pLines, 3 }, { pReverse, 55 }, { pGrain, 300 }, { pSpread, 100 }, { pLowPass, 7000 }, { pWobble, 40 }, { pMix, 60 }, { pWobShape, 2 }, { pPath, 1 }, { pStep, 30 }, { pHighPass, 75 }, { pHumanize, 12 }, { pWobRate, 0.95f }, { pSize, 78 }, { pDistance, 88 }, { pRearLvl, -2 }, { pLvl1, -1.5f }, { pLvl2, -3 }, { pLvl3, -4.5f }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 }, { pSmear, 25 } } },
            { "Rising Spiral",     { { pTime, 360 }, { pPitch, 3 }, { pReverse, 30 }, { pFeedback, 76 }, { pLowPass, 6000 }, { pSpread, 60 }, { pMix, 45 }, { pPath, 1 }, { pStep, 60 }, { pTrail, 30 }, { pTrailScale, 1 }, { pHighPass, 110 }, { pSat, 18 }, { pWobble, 16 }, { pHumanize, 18 }, { pWobShape, 0 }, { pWobRate, 1.1f }, { pSize, 50 }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 }, { pTail, 2 }, { pFade, 3 } } },
            { "Falling Spiral",    { { pTime, 360 }, { pPitch, -3 }, { pReverse, 30 }, { pFeedback, 76 }, { pLowPass, 4000 }, { pSpread, 60 }, { pMix, 45 }, { pPath, 1 }, { pStep, 300 }, { pTrail, 30 }, { pTrailScale, 2 }, { pTrailRoot, -5 }, { pHighPass, 110 }, { pSat, 10 }, { pWobble, 8 }, { pHumanize, 10 }, { pWobShape, 0 }, { pWobRate, 0.9f }, { pSize, 50 }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 }, { pTail, 2 }, { pFade, 3 } } },
            { "Dialogue Bloom",    { { pSync, 1 }, { pDiv, 5 }, { pFeedback, 55 }, { pDuck, 90 }, { pLowPass, 7000 }, { pHighPass, 150 }, { pSpread, 60 }, { pMix, 48 }, { pDuckAtk, 5 }, { pDuckRel, 300 }, { pDuckSens, 3 }, { pDuckKey, 2 }, { pSat, 12 }, { pWobble, 10 }, { pHumanize, 6 }, { pWobShape, 0 }, { pWobRate, 0.95f }, { pSize, 50 }, { pSwing, 8 } } },
            { "Whisper Ghost",     { { pTime, 460 }, { pPitch, -7 }, { pReverse, 100 }, { pGrain, 90 }, { pFeedback, 55 }, { pLowPass, 3000 }, { pDuck, 60 }, { pSpread, 90 }, { pMix, 50 }, { pHumanize, 40 }, { pWobShape, 2 }, { pSize, 40 }, { pHighPass, 110 }, { pSat, 16 }, { pWobble, 14 }, { pWobRate, 1.05f } } },
            { "Glass Rain",        { { pTime, 240 }, { pPitch, 19 }, { pReverse, 80 }, { pGrain, 40 }, { pFeedback, 70 }, { pSpread, 100 }, { pLowPass, 14000 }, { pMix, 40 }, { pHumanize, 30 }, { pPath, 3 }, { pTrail, 40 }, { pTrailScale, 4 }, { pHighPass, 110 }, { pSat, 12 }, { pWobble, 10 }, { pWobShape, 0 }, { pWobRate, 0.95f }, { pSize, 40 }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 }, { pTail, 2 }, { pFade, 3 }, { pSmear, 25 }, { pTrailLen, 3 }, { pTrailRoot, 0 }, { pTrailSpin, 30 } } },
            { "Long Cathedral",    { { pTime, 920 }, { pLines, 2 }, { pSpacing, 25 }, { pFeedback, 72 }, { pLowPass, 4500 }, { pWobble, 22 }, { pSpread, 80 }, { pMix, 38 }, { pWobShape, 1 }, { pHumanize, 10 }, { pHighPass, 110 }, { pSat, 16 }, { pWobRate, 1.05f }, { pSize, 90 }, { pLvl1, -2 }, { pTail, 2 }, { pFade, 3 }, { pSmear, 25 } } },
            { "Octave Cascade",    { { pTime, 300 }, { pPitch, 12 }, { pFeedback, 80 }, { pLowPass, 3500 }, { pSpread, 70 }, { pMix, 40 }, { pHumanize, 10 }, { pHighPass, 110 }, { pSat, 14 }, { pWobble, 12 }, { pWobShape, 0 }, { pWobRate, 1 }, { pSize, 45 }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 }, { pTail, 2 }, { pFade, 3 } } },
            { "Cascade Staircase", { { pTopology, tCascade }, { pSync, 1 }, { pDiv, 2 }, { pLines, 4 }, { pSpacing, 0 }, { pFeedback, 50 }, { pLowPass, 7000 }, { pSpread, 70 }, { pMix, 42 }, { pLvl1, -1 }, { pLvl2, -2 }, { pLvl3, -3 }, { pSwing, 10 }, { pHighPass, 80 }, { pWobble, 12 }, { pHumanize, 6 }, { pWobShape, 0 }, { pWobRate, 1 }, { pSize, 50 }, { pDistance, 88 }, { pRearLvl, -2 }, { pPath, 1 }, { pStep, 60 }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 } } },
            { "Adrift Stars",      { { pTopology, tAdrift }, { pTime, 340 }, { pLines, 4 }, { pSpacing, 70 }, { pFeedback, 55 }, { pLowPass, 9000 }, { pSpread, 90 }, { pWobble, 30 }, { pMix, 45 }, { pHumanize, 35 }, { pPath, 3 }, { pTrail, 25 }, { pTrailLen, 4 }, { pHighPass, 110 }, { pSat, 12 }, { pWobShape, 2 }, { pWobRate, 0.95f }, { pSize, 48 }, { pDistance, 88 }, { pRearLvl, -2 }, { pStep, 60 }, { pLvl1, -1.5f }, { pLvl2, -3 }, { pLvl3, -4.5f }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 } } },
            { "Four Lines Reverse", { { pTime, 330 }, { pLines, 4 }, { pSpacing, 45 }, { pReverse, 50 }, { pGrain, 180 }, { pFeedback, 52 }, { pSpread, 85 }, { pMix, 42 }, { pPol1, 1 }, { pPol3, 1 }, { pLvl2, -2 }, { pLvl3, -4 }, { pHighPass, 90 }, { pWobble, 16 }, { pHumanize, 18 }, { pWobShape, 0 }, { pWobRate, 1.1f }, { pSize, 47 }, { pDistance, 88 }, { pRearLvl, -2 }, { pPath, 1 }, { pStep, 60 }, { pLvl1, -1.5f }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 } } },
            { "Lo-Fi Tape",        { { pMode, mDoppler }, { pTime, 310 }, { pFeedback, 48 }, { pHighPass, 120 }, { pLowPass, 3800 }, { pSat, 45 }, { pBits, 10 }, { pRate, 3 }, { pWobble, 45 }, { pMix, 35 }, { pWobShape, 2 }, { pWobRate, 0.7 }, { pHumanize, 14 }, { pSize, 45 } } },
            { "Broken Radio",      { { pTime, 260 }, { pFeedback, 58 }, { pHighPass, 800 }, { pLowPass, 3500 }, { pDist, 55 }, { pBits, 8 }, { pRate, 6 }, { pWobble, 20 }, { pMix, 42 }, { pWobShape, 2 }, { pHumanize, 50 }, { pSize, 20 }, { pWobRate, 0.95f }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 } } },
            { "Warm Saturated Echo", { { pTime, 430 }, { pFeedback, 52 }, { pSat, 65 }, { pLowPass, 6500 }, { pHighPass, 80 }, { pMix, 35 }, { pHumanize, 8 }, { pWobble, 8 }, { pWobShape, 0 }, { pWobRate, 0.9f }, { pSize, 55 } } },
            { "Echoes Round the Room", { { pLines, 4 }, { pTopology, tCascade }, { pPath, 1 }, { pStep, 90 }, { pDistance, 100 }, { pFeedback, 45 }, { pSync, 1 }, { pDiv, 5 }, { pMix, 40 }, { pHighPass, 75 }, { pWobble, 10 }, { pHumanize, 6 }, { pWobShape, 0 }, { pWobRate, 0.95f }, { pSize, 50 }, { pRearLvl, -2 }, { pLvl1, -1.5f }, { pLvl2, -3 }, { pLvl3, -4.5f }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 }, { pSwing, 8 } } },
            { "Bouncing Walls", { { pLines, 4 }, { pTopology, tPingPong }, { pPath, 2 }, { pStep, 120 }, { pFeedback, 50 }, { pSync, 1 }, { pDiv, 2 }, { pMix, 40 }, { pHighPass, 75 }, { pWobble, 10 }, { pHumanize, 6 }, { pWobShape, 0 }, { pWobRate, 0.95f }, { pSize, 50 }, { pDistance, 88 }, { pRearLvl, -2 }, { pLvl1, -1.5f }, { pLvl2, -3 }, { pLvl3, -4.5f }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 }, { pSwing, 8 } } },
            { "Wandering Echoes", { { pLines, 4 }, { pPath, 3 }, { pStep, 120 }, { pFeedback, 55 }, { pSync, 1 }, { pDiv, 6 }, { pLowPass, 7000 }, { pMix, 40 }, { pTrail, 20 }, { pHighPass, 110 }, { pSat, 12 }, { pWobble, 10 }, { pHumanize, 6 }, { pWobShape, 2 }, { pWobRate, 0.95f }, { pSize, 50 }, { pDistance, 88 }, { pRearLvl, -2 }, { pLvl1, -1.5f }, { pLvl2, -3 }, { pLvl3, -4.5f }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 }, { pSwing, 8 } } },
            { "Rear Wash", { { pLines, 4 }, { pRearLvl, 3 }, { pDistance, 100 }, { pFeedback, 60 }, { pLowPass, 5000 }, { pSpread, 80 }, { pMix, 45 }, { pHighPass, 110 }, { pSat, 18 }, { pWobble, 16 }, { pHumanize, 18 }, { pWobShape, 0 }, { pWobRate, 1.1f }, { pSize, 51 }, { pPath, 1 }, { pStep, 60 }, { pLvl1, -1.5f }, { pLvl2, -3 }, { pLvl3, -4.5f }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 }, { pSmear, 25 } } },
            { "Swung Eighths", { { pSync, 1 }, { pDiv, 2 }, { pLines, 2 }, { pSwing, 55 }, { pFeedback, 45 }, { pLowPass, 9000 }, { pMix, 35 }, { pHighPass, 90 }, { pWobble, 16 }, { pHumanize, 6 }, { pWobShape, 0 }, { pWobRate, 1.1f }, { pSize, 50 }, { pLvl1, -2 } } },
            { "Human Slap", { { pTime, 110 }, { pFeedback, 25 }, { pHumanize, 40 }, { pLowPass, 6000 }, { pMix, 30 }, { pHighPass, 70 }, { pWobble, 8 }, { pWobShape, 0 }, { pWobRate, 0.9f }, { pSize, 29 } } },
            { "Flipped Phase Lines", { { pLines, 4 }, { pSync, 1 }, { pDiv, 2 }, { pPol1, 1 }, { pPol3, 1 }, { pFeedback, 40 }, { pSpread, 100 }, { pMix, 40 }, { pHighPass, 70 }, { pWobble, 8 }, { pHumanize, 6 }, { pWobShape, 0 }, { pWobRate, 0.9f }, { pSize, 50 }, { pDistance, 88 }, { pRearLvl, -2 }, { pPath, 1 }, { pStep, 60 }, { pLvl1, -1.5f }, { pLvl2, -3 }, { pLvl3, -4.5f }, { pSwing, 8 } } },
            { "Ducked Echo", { { pSync, 1 }, { pDiv, 5 }, { pFeedback, 55 }, { pDuck, 70 }, { pDuckAtk, 3 }, { pDuckRel, 250 }, { pMix, 45 }, { pHighPass, 110 }, { pSat, 16 }, { pWobble, 14 }, { pHumanize, 6 }, { pWobShape, 0 }, { pWobRate, 1.05f }, { pSize, 50 }, { pSwing, 8 } } },
            { "Fade Out Tail", { { pSync, 1 }, { pDiv, 5 }, { pFeedback, 75 }, { pTail, 2 }, { pFade, 3 }, { pMix, 40 }, { pHighPass, 110 }, { pSat, 16 }, { pWobble, 14 }, { pHumanize, 6 }, { pWobShape, 0 }, { pWobRate, 1.05f }, { pSize, 50 }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 }, { pSwing, 8 } } },
            { "Freeze Two Bars", { { pSync, 1 }, { pDiv, 5 }, { pFeedback, 60 }, { pFrzBars, 2 }, { pMix, 45 }, { pHighPass, 110 }, { pSat, 16 }, { pWobble, 14 }, { pHumanize, 6 }, { pWobShape, 0 }, { pWobRate, 1.05f }, { pSize, 50 }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 }, { pSwing, 8 } } },
            { "Triangle Wobble Tape", { { pMode, mDoppler }, { pTime, 140 }, { pFeedback, 40 }, { pWobble, 40 }, { pWobShape, 1 }, { pWobRate, 1.5f }, { pGlide, 0.4f }, { pLowPass, 5000 }, { pMix, 35 }, { pHighPass, 80 }, { pHumanize, 14 }, { pSize, 31 }, { pBits, 12 } } },
            { "Angled Lines", { { pLines, 4 }, { pSync, 1 }, { pDiv, 2 }, { pAngle0, -150 }, { pAngle1, -40 }, { pAngle2, 40 }, { pAngle3, 150 }, { pLvl1, -3 }, { pLvl2, -6 }, { pLvl3, -9 }, { pFeedback, 45 }, { pMix, 40 }, { pHighPass, 85 }, { pWobble, 14 }, { pHumanize, 6 }, { pWobShape, 0 }, { pWobRate, 1.05f }, { pSize, 50 }, { pDistance, 88 }, { pRearLvl, -2 }, { pPath, 1 }, { pStep, 60 }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 }, { pSwing, 8 } } },
            { "Kick Ducked Delay", { { pSync, 1 }, { pDiv, 2 }, { pFeedback, 55 }, { pDuck, 85 }, { pDuckKey, 1 }, { pDuckAtk, 2 }, { pDuckRel, 160 }, { pDuckSens, 3 }, { pMix, 45 }, { pHighPass, 110 }, { pSat, 16 }, { pWobble, 14 }, { pHumanize, 6 }, { pWobShape, 0 }, { pWobRate, 1.05f }, { pSize, 50 }, { pSwing, 8 } } },
            { "Voice Keyed Echo",  { { pSync, 1 }, { pDiv, 5 }, { pFeedback, 55 }, { pDuck, 90 }, { pDuckKey, 2 }, { pDuckRel, 300 }, { pLowPass, 7000 }, { pMix, 48 }, { pHighPass, 110 }, { pSat, 10 }, { pWobble, 8 }, { pHumanize, 6 }, { pWobShape, 0 }, { pWobRate, 0.9f }, { pSize, 50 }, { pSwing, 8 } } },
            { "Sibilance Dodge",   { { pTime, 300 }, { pFeedback, 45 }, { pDuck, 80 }, { pDuckKey, 3 }, { pDuckRel, 120 }, { pDuckSens, 6 }, { pMix, 40 }, { pHighPass, 75 }, { pWobble, 10 }, { pHumanize, 12 }, { pWobShape, 0 }, { pWobRate, 0.95f }, { pSize, 45 } } },
            // 2.17.0: presets for the GAME page (Magic Trail, Between and table B, Room Size) and for Smear and the line distances
            { "Magic Trail Sparkle", { { pTrail, 60 }, { pTrailLen, 3.0f }, { pTrailScale, 0 }, { pTrailSpin, 45 }, { pFeedback, 40 }, { pMix, 35 }, { pPath, 1 }, { pStep, 45 }, { pHighPass, 80 }, { pWobble, 12 }, { pHumanize, 14 }, { pWobShape, 0 }, { pWobRate, 1 }, { pSize, 51 }, { pTrailRoot, 0 } } },
            { "Bell Trail Spell",    { { pLines, 2 }, { pTrail, 85 }, { pTrailLen, 5.0f }, { pTrailRoot, 5 }, { pTrailScale, 4 }, { pTrailSpin, -90 }, { pFeedback, 45 }, { pMix, 35 }, { pHumanize, 10 }, { pHighPass, 70 }, { pWobble, 8 }, { pWobShape, 0 }, { pWobRate, 0.9f }, { pSize, 51 }, { pLvl1, -2 } } },
            { "Echoes Behind You",   { { pLines, 4 }, { pFeedback, 45 }, { pBAngle0, 120 }, { pBAngle1, 160 }, { pBAngle2, -160 }, { pBAngle3, -120 }, { pBLvl0, -2 }, { pBLvl3, -2 }, { pBDistance, 70 }, { pBetween, 100 }, { pMix, 35 }, { pRearLvl, -2 }, { pHighPass, 75 }, { pWobble, 10 }, { pHumanize, 12 }, { pWobShape, 0 }, { pWobRate, 0.95f }, { pSize, 51 }, { pDistance, 88 }, { pPath, 1 }, { pStep, 60 }, { pLvl1, -1.5f }, { pLvl2, -3 }, { pLvl3, -4.5f } } },
            { "Small Room Echoes",   { { pLines, 4 }, { pSize, 15 }, { pFeedback, 30 }, { pLowPass, 8000 }, { pMix, 30 }, { pHumanize, 10 }, { pHighPass, 75 }, { pWobble, 10 }, { pWobShape, 0 }, { pWobRate, 0.95f }, { pDistance, 88 }, { pRearLvl, -2 }, { pPath, 1 }, { pStep, 60 }, { pLvl1, -1.5f }, { pLvl2, -3 }, { pLvl3, -4.5f } } },
            { "Canyon",              { { pLines, 3 }, { pTime, 600 }, { pSize, 95 }, { pFeedback, 55 }, { pLowPass, 5000 }, { pMix, 30 }, { pHumanize, 20 }, { pDistance, 70 }, { pHighPass, 110 }, { pSat, 14 }, { pWobble, 12 }, { pWobShape, 0 }, { pWobRate, 1 }, { pRearLvl, -2 }, { pPath, 1 }, { pStep, 60 }, { pLvl1, -1.5f }, { pLvl2, -3 }, { pLvl3, -4.5f }, { pSmear, 25 } } },
            { "Smeared Wash",        { { pLines, 2 }, { pSmear, 70 }, { pFeedback, 65 }, { pLowPass, 7000 }, { pMix, 35 }, { pWobShape, 2 }, { pHighPass, 110 }, { pSat, 14 }, { pWobble, 12 }, { pHumanize, 14 }, { pWobRate, 1 }, { pSize, 51 }, { pLvl1, -2 } } },
            { "Pulled-In Lines",     { { pLines, 4 }, { pDistance, 80 }, { pLDist0, 100 }, { pLDist1, 70 }, { pLDist2, 40 }, { pLDist3, 15 }, { pFeedback, 40 }, { pMix, 35 }, { pHighPass, 75 }, { pWobble, 10 }, { pHumanize, 12 }, { pWobShape, 0 }, { pWobRate, 0.95f }, { pSize, 51 }, { pRearLvl, -2 }, { pPath, 1 }, { pStep, 60 }, { pLvl1, -1.5f }, { pLvl2, -3 }, { pLvl3, -4.5f } } },
            // 2.21.0: a few more (Freeze is never on in a preset)
            { "Vocal Throw 1/4",     { { pSync, 1 }, { pDiv, 5 }, { pFeedback, 35 }, { pHighPass, 250 }, { pLowPass, 6000 }, { pDuck, 60 }, { pMix, 30 }, { pSpread, 50 }, { pWobble, 14 }, { pHumanize, 6 }, { pWobShape, 0 }, { pWobRate, 1.05f }, { pSize, 50 }, { pSwing, 8 } } },
            { "Dialogue Slap Room",  { { pTime, 45 }, { pFeedback, 8 }, { pLowPass, 5000 }, { pHighPass, 150 }, { pMix, 14 }, { pSpread, 30 }, { pWobble, 16 }, { pHumanize, 18 }, { pWobShape, 0 }, { pWobRate, 1.1f }, { pSize, 23 } } },
            { "Trailer Boom Echo",   { { pTime, 380 }, { pFeedback, 45 }, { pLowPass, 3000 }, { pSat, 30 }, { pDuck, 50 }, { pMix, 35 }, { pRearLvl, 0 }, { pHighPass, 80 }, { pWobble, 12 }, { pHumanize, 14 }, { pWobShape, 0 }, { pWobRate, 1 }, { pSize, 51 }, { pBits, 14 } } },
            { "Shimmer Throw",       { { pMode, mShimmer }, { pSync, 1 }, { pDiv, 7 }, { pFeedback, 60 }, { pLowPass, 9000 }, { pDuck, 40 }, { pMix, 35 }, { pHighPass, 110 }, { pSat, 18 }, { pWobble, 16 }, { pHumanize, 6 }, { pWobShape, 1 }, { pWobRate, 0.7f }, { pSize, 50 }, { pSwing, 8 }, { pSmear, 25 }, { pTrail, 20 }, { pTrailLen, 3 }, { pTrailRoot, 0 }, { pTrailScale, 4 }, { pTrailSpin, 30 } } },
            { "Magic Bolt Trail",    { { pTime, 160 }, { pLines, 3 }, { pSpacing, 40 }, { pFeedback, 50 }, { pTrail, 70 }, { pTrailLen, 2.5f }, { pTrailScale, 2 }, { pMix, 40 }, { pPath, 1 }, { pHighPass, 90 }, { pWobble, 16 }, { pHumanize, 18 }, { pWobShape, 0 }, { pWobRate, 1.1f }, { pSize, 33 }, { pDistance, 88 }, { pRearLvl, -2 }, { pStep, 60 }, { pLvl1, -1.5f }, { pLvl2, -3 }, { pLvl3, -4.5f }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 }, { pTrailRoot, 0 }, { pTrailSpin, 30 } } },
            { "Crystal Cave Drips",  { { pTime, 520 }, { pLines, 4 }, { pSpacing, 27 }, { pFeedback, 55 }, { pPitch, 12 }, { pReverse, 40 }, { pTrail, 40 }, { pLowPass, 7000 }, { pMix, 38 }, { pHighPass, 110 }, { pSat, 14 }, { pWobble, 12 }, { pHumanize, 14 }, { pWobShape, 0 }, { pWobRate, 1 }, { pSize, 63 }, { pDistance, 88 }, { pRearLvl, -2 }, { pPath, 1 }, { pStep, 60 }, { pLvl1, -1.5f }, { pLvl2, -3 }, { pLvl3, -4.5f }, { pSmear, 25 }, { pTrailLen, 3 }, { pTrailRoot, 0 }, { pTrailScale, 1 }, { pTrailSpin, 30 } } },
            { "Radio Tower Ping",    { { pTime, 260 }, { pFeedback, 48 }, { pHighPass, 600 }, { pLowPass, 3500 }, { pBits, 8 }, { pMix, 35 }, { pOcc, 40 }, { pWobble, 8 }, { pHumanize, 10 }, { pWobShape, 0 }, { pWobRate, 0.9f }, { pSize, 41 } } },
            { "Canyon Shout",        { { pTime, 640 }, { pLines, 3 }, { pSpacing, 55 }, { pFeedback, 35 }, { pLowPass, 4500 }, { pMix, 32 }, { pDistance, 80 }, { pHighPass, 85 }, { pWobble, 14 }, { pHumanize, 16 }, { pWobShape, 0 }, { pWobRate, 1.05f }, { pSize, 73 }, { pRearLvl, -2 }, { pPath, 1 }, { pStep, 60 }, { pLvl1, -1.5f }, { pLvl2, -3 }, { pLvl3, -4.5f }, { pSmear, 25 } } },
            // 2.28: presets that use Freeze, the first line's Level and Polarity, the occlusion wall and the game Distance
            { "Frozen Hall Of Echoes", { { pFreeze, 1 }, { pFrzBars, 2 }, { pTime, 420 }, { pLines, 4 }, { pFeedback, 78 }, { pLowPass, 6500 }, { pMix, 45 }, { pLvl0, -3 }, { pPol1, 1 }, { pHighPass, 110 }, { pSat, 16 }, { pWobble, 14 }, { pHumanize, 16 }, { pWobShape, 0 }, { pWobRate, 1.05f }, { pSize, 55 }, { pDistance, 88 }, { pRearLvl, -2 }, { pPath, 1 }, { pStep, 60 }, { pLvl1, -1.5f }, { pLvl2, -3 }, { pLvl3, -4.5f }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 }, { pTail, 2 }, { pFade, 3 }, { pSmear, 25 } } },
            { "Behind A Wall, Echoing", { { pTime, 320 }, { pLines, 3 }, { pFeedback, 50 }, { pLowPass, 4200 }, { pMix, 40 }, { pOcc, 70 }, { pOccSide, -90 }, { pOccWidth, 200 }, { pOccLeak, 25 }, { pHighPass, 70 }, { pWobble, 8 }, { pHumanize, 10 }, { pWobShape, 0 }, { pWobRate, 0.9f }, { pSize, 46 }, { pDistance, 88 }, { pRearLvl, -2 }, { pPath, 1 }, { pStep, 60 }, { pLvl1, -1.5f }, { pLvl2, -3 }, { pLvl3, -4.5f }, { pDuck, 20 }, { pDuckAtk, 5 }, { pDuckRel, 250 } } },
            { "Far Valley Calls",    { { pTime, 700 }, { pLines, 3 }, { pFeedback, 42 }, { pLowPass, 3600 }, { pMix, 38 }, { pGDist, 70 }, { pLDist0, 40 }, { pLDist1, 70 }, { pLDist2, 100 }, { pHighPass, 80 }, { pWobble, 12 }, { pHumanize, 14 }, { pWobShape, 0 }, { pWobRate, 1 }, { pSize, 78 }, { pDistance, 88 }, { pRearLvl, -2 }, { pPath, 1 }, { pStep, 60 }, { pLvl1, -1.5f }, { pLvl2, -3 }, { pLvl3, -4.5f } } },
            { "Polarity Flip Doubling", { { pTime, 40 }, { pLines, 2 }, { pFeedback, 15 }, { pMix, 35 }, { pPol0, 1 }, { pPol2, 1 }, { pLvl0, -4 }, { pLvl1, -6 }, { pSpread, 60 }, { pHighPass, 70 }, { pWobble, 8 }, { pHumanize, 10 }, { pWobShape, 0 }, { pWobRate, 0.9f }, { pSize, 23 } } },
        });
        return p;
    }

    inline const char* help (int i)
    {
        if (i == pGDist) return "How far the sound is from the listener, the same on every console: 0 is untouched, 20 is 2 m, 40 is 4 m, 60 is 8 m, 80 is 16 m, 100 is 32 m. Farther is quieter (-2.5 dB a doubling), duller (air takes the top) and has a little more room and echo; a change glides over about half a second.";
        if (i >= pLine0 && i < pX0) i = pLine0 + (i - pLine0) % kLineParams;                // every line's controls say the same
        switch (i)
        {
            case pMode:     return "How the delay behaves. Fade: turning Time crossfades to the new time (no pitch bend). Doppler: turning Time glides, so the pitch bends like a tape or a moving source. Shimmer: every repeat is joined by an octave-up copy (or the Pitch you set), so the echo builds a chord of octaves. De-Shimmer: the same, going down.";
            case pTopology: return "How the lines are joined. Single: every line echoes on its own. Ping Pong: the repeats jump between left and right. Cascade: each line feeds the next, so one echo walks through all the lines (only the last line's Feedback counts: it sends the echo round again). Adrift: Single, but each line's time and place slowly wander.";
            case pTime:     return "The time of this line, in milliseconds. While Tempo Sync is on this dial sets the note length instead.";
            case pSync:     return "The time follows the song's tempo (each line's Time dial sets a note length).";
            case pDiv:      return "Only used with Tempo Sync on: the length of one repeat (T is a triplet, a dot makes it half as long again). At a very slow tempo a note longer than 4.3 seconds is halved, so it stays on the beat.";
            case pLines:    return "How many delay lines run, 1 to 4. With one line it is a plain delay; more lines make a pattern of echoes.";
            case pFeedback: return "How much of each repeat goes round again. 100 never dies away (the loop is soft-limited, so it will not run away).";
            case pPitch:    return "How far the pitch steps with every repeat, in semitones: +12 shimmers up an octave each time, -12 sinks. In Shimmer and De-Shimmer, 0 means an octave.";
            case pReverse:  return "How much of the delay is played backwards, in grains. 100 reverses every line; in between the lines are reversed one after another (with four lines, 25 reverses the first line only). Reversed grains reverse again on the way round, so the repeats alternate.";
            case pSmear:    return "Smears each echo with two all-pass filters: every repeat comes back a little more blurred than the last, so the echoes melt into a wash. 0 keeps them sharp.";
            case pGrain:    return "The length of the reversed grains. Short is glassy and rippling, long is a clear reversed phrase.";
            case pSpread:   return "How far the lines are placed to the left and right of the centre.";
            case pWobble:   return "A slow random waver in the delay time (a worn tape or a spring): it also hides the grain of the pitch shift.";
            case pDuck:     return "The repeats stay low while the sound is playing and swell up in the gaps. Good for dialogue.";
            case pFreeze:   return "Holds what is going round in the loop as a pad: nothing new goes in, nothing dies away.";
            case pHighPass: return "Effects on the echoes only (not the dry sound), applied again on every repeat: a high-pass filter. Everything below this goes thin.";
            case pLowPass:  return "A low-pass filter on the echoes, applied again on every repeat, so they get darker as they go. 20000 is open.";
            case pSat:      return "Soft saturation of the echoes: they warm up and compress, a little more on every repeat.";
            case pDist:     return "Hard distortion of the echoes: harsh and loud, clipping on every pass.";
            case pBits:     return "Bit crush on the echoes: 16 is clean, lower grits them up, 1 is a square wave.";
            case pRate:     return "Sample-rate crush on the echoes: 1 is clean, higher holds each sample longer for aliasing and a metallic fizz.";
            case pMix:      return "The dry sound is full up to 50 %; above that it fades out. The repeats are full at 50 % and above.";
            case pOutput:   return "Output level.";
            case pCeiling:  return "Maximum output level (look-ahead limiter).";
            case pPath:     return "The path of the repeats round a surround room: Fixed keeps each line where it is; Circle moves each repeat on by Step degrees, so an echo travels round you; Bounce swings the lines from side to side; Random puts each repeat somewhere new. On a stereo track it moves the pan.";
            case pStep:     return "How far each repeat moves on, in degrees (Circle) or how far the lines swing (Bounce).";
            case pDistance: return "How far from the middle of the room the echoes sit. 0 spreads them over every speaker.";
            case pRearLvl:  return "The level of the rear speakers (on 5.1 and 7.1).";
            case pAngle0: case pAngle1: case pAngle2: case pAngle3: return "Where this line sits in the room: 0 is in front, positive to the right, 180 behind. On a stereo track it sets the pan.";
            case pLvl0: case pLvl1: case pLvl2: case pLvl3: return "This line's own level.";
            case pPol0: case pPol1: case pPol2: case pPol3: return "Flips the polarity of this line (a line against another can cancel or thicken a sound).";
            case pSwing:    return "Delays every second line, for a shuffle in time. In Ping Pong it delays the left echoes and brings the right ones forward, so one line swings too.";
            case pHumanize: return "Lets each line's time wander a little at random, so the repeats are not machine-exact.";
            case pDuckAtk:  return "How fast the echoes duck when the sound plays.";
            case pDuckRel:  return "How fast the echoes come back after the sound that ducked them.";
            case pTail:     return "What happens to the echoes when the song stops: Ring Out leaves them; Cut stops them at once; Fade turns them down over the Tail Fade time. (Only hosts that tell the plugin the transport has stopped; on a live input use Ring Out.)";
            case pFade:     return "How long Fade takes to turn the echoes down when the song stops.";
            case pFrzBars:  return "With Freeze on, lets go after this many bars (0 holds until you turn Freeze off).";
            case pWobShape: return "The wave of the Wobble: sine, triangle, or a smooth random.";
            case pWobRate:  return "How fast the Wobble moves, as a multiple of its usual speed.";
            case pDuckKey:  return "What the duck listens to (an internal sidechain on the input): the whole sound, only the lows (a kick), the middle (a voice) or only the highs (s sounds, hats). The echoes stay full range; only what ducks them changes.";
            case pBetween:  return "Moves the echoes from place table A (the Line angles, levels and Radius on EXTRAS) to table B (the squares on this page). A game can drive this one value, and the echoes slide round the room.";
            case pBAngle0: case pBAngle1: case pBAngle2: case pBAngle3: return "Table B: where this line sits in the room (0 is in front, 90 right, 180 behind).";
            case pBLvl0: case pBLvl1: case pBLvl2: case pBLvl3: return "Table B: the level of this line.";
            case pBDistance: return "Table B: how far away the echoes sound.";
            case pSize:     return "The size of the room the echoes live in: down shortens every line's time (a small room, close echoes), up lengthens it. 50 leaves the Times as set (with Tempo Sync on, any other size moves the echoes off the beat).";
            case pTrail:    return "A magic trail: the highs of the sound ring a set of high, glassy notes of the chosen scale that circle round the room and go into the delay lines, so every echo carries them and they die away with the Feedback.";
            case pTrailLen: return "How long the trail rings.";
            case pTrailRoot: return "Moves every note of the trail up or down in semitones.";
            case pTrailScale: return "The notes the trail rings: a pentatonic scale, major, minor, whole tone or an inharmonic bell set.";
            case pOcc:      return "A wall between the source and the speakers on one side, as in Vane: how much it blocks. The speakers behind the wall go dull and quieter, echoes and all. A game can drive this one value as a door shuts or a wall comes between.";
            case pOccSide:  return "Which side the wall is on, as an angle from the front (0 front, 90 right, 180 behind, -90 left). The speakers round this angle are the ones it covers.";
            case pOccWidth: return "How much of the room the wall covers, in degrees round the listener (360: every speaker, a closed door).";
            case pOccLeak:  return "How much of the sound still gets through the wall unmuffled (a thin wall, a crack under the door).";
            case pLDist0: case pLDist1: case pLDist2: case pLDist3: return "How far from the middle of the room this line sits, as a share of Radius: 100 puts it at the speakers, less pulls it in and spreads it over more of them. Drag its dot on the room screen to set it with the angle.";
            case pTrailSpin: return "How fast the trail's notes circle the listener, in degrees a second (negative goes the other way).";
            case pDuckSens: return "How easily the duck is triggered: up makes quiet sound duck the echoes, down needs a louder sound. Moves the whole range of the Duck amount.";
            case pGlide:    return "In Doppler mode, how long a change of Time takes to glide.";
            default:        return "";
        }
    }
    // The preset menu's groups, one letter per preset above, in order: '-' at the top (Init), M Music, P Post and mix, G Game and design
    // (SkPresetMenu.h). Add a letter when a preset is added: a string of the wrong length leaves the menu flat.
    inline const char* presetGroups() { return "-MMMMMMMGMMGGPGGPMMGMMGMPPGPMMMMPMMPMPPGGGPGMP" "MPPMGGGG" "GMGM"; }

    // Where the lines sit while nobody has moved an angle: the four angles still hold the stored defaults (-60, -20, 20, 60). Then the layout follows the Lines
    // count and mirrors left and right: one line is in front, two sit left and right, three are the front line and a pair, four fan out. (Angles you set stay.)
    inline constexpr double kDefAngle[4] = { -60.0, -20.0, 20.0, 60.0 };
    inline bool anglesAtDefault (const double* a) { for (int q = 0; q < 4; ++q) if (a[q] != kDefAngle[q]) return false; return true; }
    inline double autoAngle (int nLines, int i)
    {
        static const double a1[1] = { 0.0 }, a2[2] = { -30.0, 30.0 }, a3[3] = { 0.0, -40.0, 40.0 };
        i = std::max (0, std::min (3, i));
        if (nLines <= 1) return a1[0];
        if (nLines == 2) return i < 2 ? a2[i] : kDefAngle[i];
        if (nLines == 3) return i < 3 ? a3[i] : kDefAngle[i];
        return kDefAngle[i];
    }
}
