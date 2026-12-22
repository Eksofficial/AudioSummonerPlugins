#pragma once

// Temper 2.0 parameter table and presets: a spectral splitter (after Bitwig's Spectral Suite: Transient, Freq, Loud and Harmonic Split).
// One of four modes splits the sound into 2, 4, 3 or 3 streams that add back to the input; each stream has a Gain, a Pan, Mute and Solo.

#include "SkParams.h"
#include <vector>

namespace tpr
{
    constexpr int kStreams = 4, kStreamFields = 4;
    enum Mode { mTransient = 0, mFreq, mLoud, mHarmonic, kNumModes };
    enum Field { fGain = 0, fPan, fMute, fSolo };
    enum Group { gEvery2 = 0, gEvery3, gFundamental };
    enum ExportMode { exCurrent = 0, exAll };

    enum ParamIndex
    {
        pMode, pQuality,
        pTrTilt, pTrDecay, pTrSmooth,                                       // Transient Split
        pFqSplits, pFqNudge, pFqSpin,                                       // Freq Split
        pLdLoud, pLdQuiet, pLdRise, pLdFall, pLdTilt, pLdRel,               // Loud Split
        pHaLow, pHaHigh, pHaGroups, pHaSens, pHaTilt, pHaThresh,            // Harmonic Split
        pStream0,                                                           // 4 streams x (Gain, Pan, Mute, Solo)
        pMix = pStream0 + kStreams * kStreamFields, pOutput, pExport,
        pDest0,                                                             // page 2: where each stream goes
        pAngle0 = pDest0 + kStreams, pDistance = pAngle0 + kStreams, pRearLvl, pMotion, pMotionRate,
        pOverlap, pShareMs, pBinSmooth, pEdge, pBleed,
        pMaterial, pMatAmount, pMatSize, pMatDamp, pMatS0, pMatS1, pMatS2, pMatS3,                  // page 3
        pIntens, pLayStart0, pLayStart1, pLayStart2, pLayStart3, pLayWidth,
        pIntensFollow,                                                                              // 2.17: Intensity follows the input level
        pGDist,                                                                     // the game Distance, shared by every console (SkDistance.h)
        kNumParams
    };
    inline constexpr int streamParam (int s, int field) { return pStream0 + s * kStreamFields + field; }

    inline const char* const kModeNames[kNumModes] = { "Transient", "Freq", "Loud", "Harmonic" };
    inline const char* const kMaterialNames[7] = { "Off", "Wood", "Metal", "Stone", "Flesh", "Glass", "Cloth" };
    inline const char* const kQualityNames[3] = { "Fast", "Normal", "Fine" };
    inline const char* const kDestNames[4] = { "Main Mix", "Out 3-4", "Out 5-6", "Out 7-8" };
    inline const char* const kMotionNames[2] = { "Fixed", "Orbit" };
    inline const char* const kOverlapNames[2] = { "75 %", "87.5 %" };
    inline const char* const kEdgeNames[3] = { "Hard", "Soft", "Wide" };
    inline const char* const kGroupNames[3] = { "Every 2nd", "Every 3rd", "Fundamental" };
    inline const char* const kExportNames[2] = { "This mode", "All four modes" };
    inline const int kStreamCount[kNumModes] = { 2, 4, 3, 3 };
    inline const char* const kStreamNames[kNumModes][kStreams] =
    {
        { "Transients", "Tones", "", "" },
        { "One", "Two", "Three", "Four" },
        { "Loud", "Mid", "Quiet", "" },
        { "Odds", "Evens", "Nons", "" },
    };

#define TPR_STREAM(N, I) \
        sk::cont   ("s" #I "Gain", N " Gain", -60.0f, 12.0f, 0.1f, 0.0f, 1, "dB", -6.0f), \
        sk::cont   ("s" #I "Pan",  N " Pan", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"), \
        sk::toggle ("s" #I "Mute", N " Mute", false), \
        sk::toggle ("s" #I "Solo", N " Solo", false)

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("mode",     "Mode",          kModeNames, 0),
        sk::choice ("quality",  "Quality",       kQualityNames, 1),
        sk::cont   ("trTilt",   "Transient Tilt",   -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("trDecay",  "Transient Decay",  5.0f, 500.0f, 1.0f, 120.0f, 0, "ms", 100.0f),
        sk::cont   ("trSmooth", "Transient Smoothing", 0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("fqSplits", "Splits",           1.0f, 40.0f, 0.01f, 11.3f, 2, "", 10.0f),
        sk::cont   ("fqNudge",  "Nudge",            -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("fqSpin",   "Spin",             -100.0f, 100.0f, 1.0f, 12.0f, 0, "%"),
        sk::cont   ("ldLoud",   "Loud Level",       -90.0f, 0.0f, 0.1f, -36.0f, 1, "dB"),
        sk::cont   ("ldQuiet",  "Quiet Level",      -110.0f, -10.0f, 0.1f, -68.0f, 1, "dB"),
        sk::cont   ("ldRise",   "Rise",             1.0f, 500.0f, 1.0f, 10.0f, 0, "ms", 50.0f),
        sk::cont   ("ldFall",   "Fall",             10.0f, 8000.0f, 1.0f, 400.0f, 0, "ms", 400.0f),
        sk::cont   ("ldTilt",   "Loud Tilt",        -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB/oct"),
        sk::toggle ("ldRel",    "Relative Loudness", false),
        sk::cont   ("haLow",    "Low",              30.0f, 400.0f, 0.1f, 45.6f, 1, "Hz", 100.0f),
        sk::cont   ("haHigh",   "High",             100.0f, 2000.0f, 1.0f, 289.0f, 0, "Hz", 400.0f),
        sk::choice ("haGroups", "Harmonics",        kGroupNames, 0),
        sk::cont   ("haSens",   "Sensitivity",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("haTilt",   "Harmonic Tilt",    -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB/oct"),
        sk::cont   ("haThresh", "Threshold",        -110.0f, -20.0f, 0.1f, -70.0f, 1, "dB"),
        TPR_STREAM ("Stream 1", 0),
        TPR_STREAM ("Stream 2", 1),
        TPR_STREAM ("Stream 3", 2),
        TPR_STREAM ("Stream 4", 3),
        sk::cont   ("mix",      "Mix",              0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",   "Output",           -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::choice ("export",   "Export",           kExportNames, 0),
        sk::choice ("dest1", "Stream 1 Goes To", kDestNames, 0), sk::choice ("dest2", "Stream 2 Goes To", kDestNames, 0), sk::choice ("dest3", "Stream 3 Goes To", kDestNames, 0), sk::choice ("dest4", "Stream 4 Goes To", kDestNames, 0),
        sk::cont   ("angle1", "Stream 1 Angle", -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"), sk::cont ("angle2", "Stream 2 Angle", -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont   ("angle3", "Stream 3 Angle", -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"), sk::cont ("angle4", "Stream 4 Angle", -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont   ("distance", "Radius",        0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("rearlvl",  "Rear Level",    -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::choice ("motion",   "Motion",        kMotionNames, 0),
        sk::cont   ("motionrate", "Motion Rate", 0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::choice ("overlap",  "Overlap",       kOverlapNames, 1),
        sk::cont   ("sharems",  "Share Smoothing", 1.0f, 300.0f, 1.0f, 10.0f, 0, "ms", 30.0f),
        sk::cont   ("binsmooth", "Frequency Smoothing", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("edge",     "Mask Edge",     kEdgeNames, 1),
        sk::cont   ("bleed",    "Bleed",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("material", "Material",      kMaterialNames, 0),
        sk::cont   ("matAmount", "Material Amount", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("matSize",  "Material Size", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("matDamp",  "Material Damping", 0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("matS0",    "Stream 1 Material", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("matS1",    "Stream 2 Material", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("matS2",    "Stream 3 Material", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("matS3",    "Stream 4 Material", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("intens",   "Intensity",     0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("layS0",    "Stream 1 Comes In At", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("layS1",    "Stream 2 Comes In At", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("layS2",    "Stream 3 Comes In At", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("layS3",    "Stream 4 Comes In At", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("layW",     "Layer Fade Width", 1.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("intensFollow", "Intensity Follow", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("gdist", "Distance", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
    };
#undef TPR_STREAM

    inline const std::vector<sk::Preset>& presets()
    {
        using V = std::vector<std::pair<int, float>>;
        static const std::vector<sk::Preset> p = []
        {
            std::vector<sk::Preset> ps;
            auto add = [&] (const char* name, V v) { ps.push_back ({ name, v }); };
            auto g = [] (int s, float db) { return std::make_pair (streamParam (s, fGain), db); };
            auto mute = [] (int s) { return std::make_pair (streamParam (s, fMute), 1.0f); };
            auto solo = [] (int s) { return std::make_pair (streamParam (s, fSolo), 1.0f); };
            add ("Temper", {});
            add ("Hits Only",        { { pMode, mTransient }, solo (0), { pShareMs, 5 }, { pTrDecay, 80 }, { pTrSmooth, 37 }, { pTrTilt, 10 }, { pEdge, 0 }, { pBleed, 9 } });
            add ("Tones Only",       { { pMode, mTransient }, solo (1), { pShareMs, 20 }, { pEdge, 2 }, { pTrDecay, 140 }, { pTrSmooth, 37 }, { pTrTilt, 0 }, { pBleed, 9 } });
            add ("Punch Up",         { { pMode, mTransient }, g (0, 6.0f), g (1, -2.0f), { pTrTilt, 20 }, { pShareMs, 5 }, { pTrDecay, 80 }, { pTrSmooth, 41 }, { pEdge, 0 }, { pBleed, 10 } });
            add ("Soften the Hits",  { { pMode, mTransient }, g (0, -9.0f), { pTrSmooth, 60 }, { pEdge, 2 }, { pShareMs, 30 }, { pTrDecay, 80 }, { pTrTilt, 10 }, { pBleed, 8 } });
            add ("Long Transients",  { { pMode, mTransient }, { pTrDecay, 320 }, { pTrTilt, 30 }, g (0, 3.0f), { pShareMs, 20 }, { pTrSmooth, 29 }, { pEdge, 1 }, { pBleed, 7 } });
            add ("Spectral Spread",  { { pMode, mFreq }, { streamParam (0, fPan), -80 }, { streamParam (1, fPan), -30 }, { streamParam (2, fPan), 30 }, { streamParam (3, fPan), 80 }, { pBinSmooth, 20 }, { pLayStart2, 30 }, { pLayStart3, 60 }, { pFqSplits, 12 }, { pFqNudge, 10 }, { pFqSpin, 20 }, { pAngle0, -90 }, { pAngle0 + 1, -30 }, { pAngle0 + 2, 30 }, { pAngle0 + 3, 90 }, { pDistance, 85 }, { pShareMs, 15 }, { pBleed, 6 } });
            add ("Comb Whirl",       { { pMode, mFreq }, { pFqSplits, 24 }, { pFqSpin, 45 }, mute (1), mute (3), { pEdge, 0 }, { pMotion, 1 }, { pMotionRate, 60 }, { pLayStart2, 50 }, { pFqNudge, 10 }, { pAngle0, -90 }, { pAngle0 + 1, -30 }, { pAngle0 + 2, 30 }, { pAngle0 + 3, 90 }, { pDistance, 85 }, { pShareMs, 15 }, { pBinSmooth, 20 }, { pBleed, 6 } });
            add ("Two Halves",       { { pMode, mFreq }, { pFqSplits, 3 }, g (0, 3.0f), g (2, -6.0f), { pEdge, 2 }, { pBleed, 10 }, { pFqNudge, 10 }, { pFqSpin, 20 }, { pAngle0, -90 }, { pAngle0 + 1, -30 }, { pAngle0 + 2, 30 }, { pAngle0 + 3, 90 }, { pDistance, 85 }, { pShareMs, 15 }, { pBinSmooth, 20 } });
            add ("Lift the Quiet",   { { pMode, mLoud }, g (2, 12.0f), { pShareMs, 60 }, { pLdLoud, -34 }, { pLdQuiet, -64 }, { pLdRise, 8 }, { pLdFall, 500 }, { pLdTilt, 0.5f }, { pBinSmooth, 10 }, { streamParam (0,1), -20 }, { streamParam (2,1), 20 }, { pBleed, 7 } });
            add ("Tame the Loud",    { { pMode, mLoud }, g (0, -9.0f), { pShareMs, 30 }, { pLdLoud, -34 }, { pLdQuiet, -64 }, { pLdRise, 8 }, { pLdFall, 500 }, { pLdTilt, 0.5f }, { pBinSmooth, 10 }, { streamParam (0,1), -20 }, { streamParam (2,1), 20 }, { pBleed, 8 } });
            add ("Gate the Quiet",   { { pMode, mLoud }, mute (2), { pLdQuiet, -60 }, { pShareMs, 20 }, { pEdge, 0 }, { pLdLoud, -34 }, { pLdRise, 8 }, { pLdFall, 500 }, { pLdTilt, 0.5f }, { pBinSmooth, 10 }, { streamParam (0,1), -20 }, { streamParam (2,1), 20 }, { pBleed, 7 } });
            add ("Only the Mids",    { { pMode, mLoud }, solo (1), { pBleed, 10 }, { pLdLoud, -34 }, { pLdQuiet, -64 }, { pLdRise, 8 }, { pLdFall, 500 }, { pLdTilt, 0.5f }, { pShareMs, 30 }, { pBinSmooth, 10 }, { streamParam (0,1), -20 }, { streamParam (2,1), 20 } });
            add ("Even Harmonics",   { { pMode, mHarmonic }, solo (1), { pBinSmooth, 20 }, { pHaLow, 60 }, { pHaHigh, 450 }, { pHaGroups, 0 }, { pHaSens, 60 }, { pHaTilt, -1 }, { pHaThresh, -66 }, { pQuality, 2 }, { pShareMs, 20 }, { pBleed, 7 } });
            add ("Odd Harmonics",    { { pMode, mHarmonic }, solo (0), { pBinSmooth, 20 }, { pHaLow, 60 }, { pHaHigh, 450 }, { pHaGroups, 0 }, { pHaSens, 60 }, { pHaTilt, -1 }, { pHaThresh, -66 }, { pQuality, 2 }, { pShareMs, 20 }, { pBleed, 6 } });
            add ("Noise Only",       { { pMode, mHarmonic }, solo (2), { pBinSmooth, 40 }, { pHaLow, 60 }, { pHaHigh, 450 }, { pHaGroups, 0 }, { pHaSens, 60 }, { pHaTilt, -1 }, { pHaThresh, -66 }, { pQuality, 2 }, { pShareMs, 20 }, { pBleed, 6 } });
            add ("Fundamental Alone", { { pMode, mHarmonic }, { pHaGroups, gFundamental }, solo (0), { pBinSmooth, 10 }, { pEdge, 2 }, { pHaLow, 60 }, { pHaHigh, 450 }, { pHaSens, 60 }, { pHaTilt, -1 }, { pHaThresh, -66 }, { pQuality, 2 }, { pShareMs, 20 }, { pBleed, 8 } });
            add ("Hollow Tone",      { { pMode, mHarmonic }, g (1, -12.0f), g (2, -3.0f), { pBleed, 15 }, { pLayStart1, 40 }, { pHaLow, 60 }, { pHaHigh, 450 }, { pHaGroups, 0 }, { pHaSens, 60 }, { pHaTilt, -1 }, { pHaThresh, -66 }, { pQuality, 2 }, { pBinSmooth, 15 }, { pShareMs, 20 } });
            add ("Stems to Outputs", { { pMode, mTransient }, { pDest0, 1 }, { pDest0 + 1, 2 }, { pDest0 + 2, 3 }, { pTrDecay, 140 }, { pTrSmooth, 41 }, { pTrTilt, 0 }, { pEdge, 1 }, { pShareMs, 8 }, { pBleed, 10 } });
            add ("Hits Out the Back", { { pMode, mTransient }, { pAngle0, 180 }, { pTrDecay, 80 }, { pTrSmooth, 29 }, { pTrTilt, 10 }, { pEdge, 0 }, { pShareMs, 8 }, { pBleed, 7 } });
            add ("Hits Front, Tails Round", { { pMode, mTransient }, { pAngle0, 0 }, { pAngle0 + 1, -110 }, { pAngle0 + 2, 110 }, { pDistance, 100 }, { pTrDecay, 80 }, { pTrSmooth, 33 }, { pTrTilt, 10 }, { pEdge, 0 }, { pShareMs, 8 }, { pBleed, 8 } });
            add ("Orbiting Tones", { { pMode, mTransient }, { pMotion, 1 }, { pMotionRate, 40 }, { pDistance, 100 }, { pTrDecay, 140 }, { pTrSmooth, 37 }, { pTrTilt, 0 }, { pEdge, 1 }, { pShareMs, 8 }, { pBleed, 9 } });
            add ("Clean Split, Fine", { { pQuality, 2 }, { pOverlap, 1 }, { pEdge, 0 }, { pBinSmooth, 0 }, { pBleed, 0 }, { pTrDecay, 140 }, { pTrSmooth, 37 }, { pTrTilt, 0 }, { pShareMs, 8 } });
            add ("Soft Mask Blend", { { pEdge, 2 }, { pBinSmooth, 50 }, { pBleed, 20 }, { pShareMs, 40 }, { pTrDecay, 140 }, { pTrSmooth, 41 }, { pTrTilt, 0 } });
            add ("Fast Transient Split", { { pMode, mTransient }, { pQuality, 0 }, { pOverlap, 0 }, { pShareMs, 3 }, { pTrDecay, 140 }, { pTrSmooth, 29 }, { pTrTilt, 0 }, { pEdge, 1 }, { pBleed, 7 } });
            add ("Loud Split Surround", { { pMode, mLoud }, { pAngle0, -90 }, { pAngle0 + 1, 90 }, { pRearLvl, 3 }, { pMotion, 0 }, { pLdLoud, -34 }, { pLdQuiet, -64 }, { pLdRise, 8 }, { pLdFall, 500 }, { pLdTilt, 0.5f }, { pShareMs, 30 }, { pBinSmooth, 10 }, { streamParam (0,1), -20 }, { streamParam (2,1), 20 }, { pBleed, 10 } });
            auto mat = [] (int m, float amt, float size) { return V { { pMaterial, (float) m }, { pMatAmount, amt }, { pMatSize, size } }; };
            auto join = [] (V a, const V& b) { a.insert (a.end(), b.begin(), b.end()); return a; };
            add ("Wood Hit",         join ({ { pMode, mTransient }, { pMatS1, 0 }, { pShareMs, 5 }, { pLayStart1, 40 }, { pTrDecay, 80 }, { pTrSmooth, 29 }, { pTrTilt, 10 }, { pEdge, 0 }, { pBleed, 7 }, { pMatDamp, 45 } }, mat (1, 80, 45)));
            add ("Metal Hit",        join ({ { pMode, mTransient }, { pMatS1, 0 }, { pShareMs, 5 }, { pLayStart1, 35 }, { pTrDecay, 80 }, { pTrSmooth, 25 }, { pTrTilt, 10 }, { pEdge, 0 }, { pBleed, 6 }, { pMatDamp, 25 } }, mat (2, 85, 35)));
            add ("Stone Impact",     join ({ { pMode, mTransient }, { pMatS1, 30 }, { pShareMs, 5 }, { pLayStart1, 45 }, { pTrDecay, 80 }, { pTrSmooth, 33 }, { pTrTilt, 10 }, { pEdge, 0 }, { pBleed, 8 }, { pMatDamp, 55 } }, mat (3, 80, 25)));
            add ("Flesh Thud",       join ({ { pMode, mTransient }, { pMatS1, 60 }, g (0, 2.0f), { pOutput, -4 }, { pTrDecay, 140 }, { pTrSmooth, 29 }, { pTrTilt, 0 }, { pEdge, 1 }, { pShareMs, 8 }, { pBleed, 7 }, { pMatDamp, 65 } }, mat (4, 90, 20)));
            add ("Glass Tick",       join ({ { pMode, mTransient }, { pMatS1, 0 }, { pShareMs, 3 }, { pLayStart1, 30 }, { pTrDecay, 80 }, { pTrSmooth, 29 }, { pTrTilt, 10 }, { pEdge, 0 }, { pBleed, 7 }, { pMatDamp, 20 } }, mat (5, 90, 70)));
            add ("Cloth Muffle",     join ({ { pMode, mTransient }, { pEdge, 2 }, { pLayStart1, 50 }, { pTrDecay, 140 }, { pTrSmooth, 25 }, { pTrTilt, 0 }, { pShareMs, 8 }, { pBleed, 6 }, { pMatDamp, 70 } }, mat (6, 100, 50)));
            add ("Small Metal Thing", join ({ { pMode, mTransient }, { pMatS1, 0 }, { pShareMs, 3 }, { pLayStart1, 40 }, { pTrDecay, 140 }, { pTrSmooth, 25 }, { pTrTilt, 0 }, { pEdge, 1 }, { pBleed, 6 }, { pMatDamp, 25 } }, mat (2, 90, 85)));
            add ("Big Metal Door",   join ({ { pMode, mTransient }, { pMatS1, 40 }, { pShareMs, 8 }, { pLayStart1, 30 }, { pTrDecay, 80 }, { pTrSmooth, 41 }, { pTrTilt, 10 }, { pEdge, 0 }, { pBleed, 10 }, { pMatDamp, 25 } }, mat (2, 75, 8)));
            add ("Wood to Metal Body", join ({ { pMode, mTransient }, { pMatS0, 0 }, { pShareMs, 5 }, { pLayStart1, 35 }, { pTrDecay, 140 }, { pTrSmooth, 29 }, { pTrTilt, 0 }, { pEdge, 1 }, { pBleed, 7 }, { pMatDamp, 25 } }, mat (2, 70, 30)));
            add ("Hollow Wood Tones", join ({ { pMode, mHarmonic }, { pBinSmooth, 15 }, { pLayStart1, 40 }, { pHaLow, 60 }, { pHaHigh, 450 }, { pHaGroups, 0 }, { pHaSens, 60 }, { pHaTilt, -1 }, { pHaThresh, -66 }, { pQuality, 2 }, { pShareMs, 20 }, { pBleed, 10 }, { pMatDamp, 45 } }, mat (1, 70, 35)));
            add ("Bell Harmonics",   join ({ { pMode, mHarmonic }, { pBinSmooth, 10 }, { pLayStart2, 50 }, { pHaLow, 60 }, { pHaHigh, 450 }, { pHaGroups, 0 }, { pHaSens, 60 }, { pHaTilt, -1 }, { pHaThresh, -66 }, { pQuality, 2 }, { pShareMs, 20 }, { pBleed, 10 }, { pMatDamp, 20 } }, mat (5, 85, 55)));
            add ("Intensity: Hit First", { { pMode, mTransient }, { pIntens, 30 }, { pLayStart1, 40 }, { pShareMs, 5 }, { pTrDecay, 80 }, { pTrSmooth, 37 }, { pTrTilt, 10 }, { pEdge, 0 }, { pBleed, 9 }, { pLayWidth, 30 }, { pIntensFollow, 50 } });
            add ("Intensity: Three Layers", { { pMode, mLoud }, { pIntens, 50 }, { pLayStart1, 30 }, { pLayStart2, 65 }, { pLayWidth, 30 }, { pLdLoud, -34 }, { pLdQuiet, -64 }, { pLdRise, 8 }, { pLdFall, 500 }, { pLdTilt, 0.5f }, { pShareMs, 30 }, { pBinSmooth, 10 }, { streamParam (0,1), -20 }, { streamParam (2,1), 20 }, { pBleed, 8 }, { pIntensFollow, 50 } });
            add ("Intensity: Four Layers", { { pMode, mFreq }, { pIntens, 55 }, { pLayStart1, 25 }, { pLayStart2, 50 }, { pLayStart3, 75 }, { pLayWidth, 20 }, { pFqSplits, 12 }, { pFqNudge, 10 }, { pFqSpin, 20 }, { pAngle0, -90 }, { pAngle0 + 1, -30 }, { pAngle0 + 2, 30 }, { pAngle0 + 3, 90 }, { pDistance, 85 }, { pShareMs, 15 }, { pBinSmooth, 20 }, { pBleed, 6 }, { pIntensFollow, 50 } });
            add ("Intensity: Tones Late", { { pMode, mTransient }, { pIntens, 100 }, { pLayStart1, 70 }, { pShareMs, 15 }, { pTrDecay, 140 }, { pTrSmooth, 33 }, { pTrTilt, 0 }, { pEdge, 1 }, { pBleed, 8 }, { pIntensFollow, 50 } });
            add ("Light Footstep",   join ({ { pMode, mTransient }, { pIntens, 25 }, { pLayStart1, 50 }, { pMatS1, 0 }, { pShareMs, 5 }, { pTrDecay, 80 }, { pTrSmooth, 41 }, { pTrTilt, 10 }, { pEdge, 0 }, { pBleed, 10 }, { pMatDamp, 55 }, { pLayWidth, 30 }, { pIntensFollow, 50 } }, mat (3, 55, 35)));
            add ("Heavy Footstep",   join ({ { pMode, mTransient }, { pIntens, 90 }, { pLayStart1, 50 }, { pMatS1, 60 }, { pShareMs, 5 }, { pTrDecay, 80 }, { pTrSmooth, 41 }, { pTrTilt, 10 }, { pEdge, 0 }, { pBleed, 10 }, { pMatDamp, 55 }, { pLayWidth, 30 }, { pIntensFollow, 50 } }, mat (3, 70, 20)));
            // 2.17.0: presets for the Loud and Harmonic dials, Nudge, stream 4, Distance, Material Damping and when stream 1 comes in
            add ("Loud Split: Swells Out", { { pMode, mLoud }, { pLdLoud, -30 }, { pLdRise, 40 }, { pLdFall, 1200 }, { pLdTilt, 3 }, g (0, -6.0f), { pShareMs, 40 }, { pLdQuiet, -64 }, { pBinSmooth, 10 }, { streamParam (0,1), -20 }, { streamParam (2,1), 20 }, { pBleed, 8 } });
            add ("Relative Loud Split", { { pMode, mLoud }, { pLdRel, 1 }, { pLdLoud, -12 }, g (2, -4.0f), { pShareMs, 30 }, { pLdQuiet, -64 }, { pLdRise, 8 }, { pLdFall, 500 }, { pLdTilt, 0.5f }, { pBinSmooth, 10 }, { streamParam (0,1), -20 }, { streamParam (2,1), 20 }, { pBleed, 9 } });
            add ("Voice Harmonics", { { pMode, mHarmonic }, { pHaLow, 80 }, { pHaHigh, 400 }, { pHaSens, 70 }, { pHaTilt, -3 }, { pHaThresh, -60 }, g (2, -6.0f), { pBinSmooth, 15 }, { pHaGroups, 0 }, { pQuality, 2 }, { pShareMs, 20 }, { pBleed, 7 } });
            add ("Nudged Comb", { { pMode, mFreq }, { pFqSplits, 8 }, { pFqNudge, 40 }, g (1, -6.0f), g (3, -6.0f), { pEdge, 0 }, { pLayStart1, 40 }, { pLayStart3, 60 }, { pFqSpin, 20 }, { pAngle0, -90 }, { pAngle0 + 1, -30 }, { pAngle0 + 2, 30 }, { pAngle0 + 3, 90 }, { pDistance, 85 }, { pShareMs, 15 }, { pBinSmooth, 20 }, { pBleed, 10 } });
            add ("Close Streams", { { pMode, mFreq }, { pDistance, 40 }, { pAngle0 + 3, 180 }, g (3, 3.0f), { pDest0 + 3, 0 }, { pOutput, -8 }, { pFqSplits, 16.5f }, { pFqNudge, 19 }, { pFqSpin, 20 }, { pAngle0, -90 }, { pAngle0 + 1, -30 }, { pAngle0 + 2, 30 }, { pShareMs, 15 }, { pBinSmooth, 20 }, { pBleed, 9 } });
            add ("Intensity: Tones First", { { pMode, mTransient }, { pIntens, 40 }, { pLayStart0, 60 }, { pLayWidth, 25 }, { pTrDecay, 140 }, { pTrSmooth, 33 }, { pTrTilt, 0 }, { pEdge, 1 }, { pShareMs, 8 }, { pBleed, 8 }, { pIntensFollow, 50 } });
            add ("Damped Stone Body", join ({ { pMode, mFreq }, { pMatDamp, 80 }, { pMatS2, 50 }, { pMatS3, 30 }, { pFqSplits, 15 }, { pFqNudge, 16 }, { pFqSpin, 20 }, { pAngle0, -90 }, { pAngle0 + 1, -30 }, { pAngle0 + 2, 30 }, { pAngle0 + 3, 90 }, { pDistance, 85 }, { pShareMs, 15 }, { pBinSmooth, 20 }, { pBleed, 8 } }, mat (3, 70, 40)));
            return ps;
        }();
        return p;
    }

    inline const char* help (int i)
    {
        if (i == pGDist) return "How far the sound is from the listener, the same on every console: 0 is untouched, 20 is 2 m, 40 is 4 m, 60 is 8 m, 80 is 16 m, 100 is 32 m. Farther is quieter (-2.5 dB a doubling), duller (air takes the top) and has a little more room and echo; a change glides over about half a second.";
        switch (i)
        {
            case pMaterial: return "What the sound seems to be made of. Each stream is shaped so it rings at the modes of a piece of wood, metal, stone, flesh, glass or cloth (a spectral shaping: it colours what is there, it does not add a ring).";
            case pMatAmount: return "How much of the material is applied. 0 is off (the sound is unchanged).";
            case pMatSize:  return "How big the object is: low is large and deep, high is small and bright.";
            case pMatDamp:  return "How damped it is: low rings with sharp peaks, high is dull and broad.";
            case pMatS0: case pMatS1: case pMatS2: case pMatS3: return "How much of the material this stream gets (100 is all of it).";
            case pIntens:   return "How heavy the event is, from 0 to 100. Streams come in as it rises, each at the point set below. 100 plays every stream (the default).";
            case pLayStart0: case pLayStart1: case pLayStart2: case pLayStart3: return "The Intensity at which this stream is all the way in: it fades in over the Layer Fade Width below that. 0 keeps it always on.";
            case pIntensFollow: return "Makes the Intensity follow the loudness of the input: at 0 it stays where the Intensity dial is; at 100 the dial is the most it reaches, and a quiet input plays only the streams that come in early while a loud one plays them all. It follows quickly up and a little slower down.";
            case pLayWidth: return "How far below its point each stream starts to fade in (in steps of Intensity).";
            case pMode:     return "How the sound is taken apart. Transient: hits against tones. Freq: the spectrum dealt out to four streams, like a bank of filters. Loud: the loud, middle and quiet parts of the spectrum. Harmonic: the odd harmonics, the even harmonics and everything that is not a harmonic. The streams always add back to the input.";
            case pQuality:  return "How finely the spectrum is cut: Fast is 21 ms of delay, Normal 43 ms, Fine 85 ms (finer sounds cleaner on low, steady notes). The delay is reported to the host.";
            case pTrTilt:   return "Transient Split: tips the balance. Up calls more of the sound a hit, down leaves more as tone.";
            case pTrDecay:  return "Transient Split: how long a hit stays a hit before its sound counts as tone.";
            case pTrSmooth: return "Transient Split: smooths the split over frequency and time, so the sound does not flicker between the two streams.";
            case pFqSplits: return "Freq Split: how many times the four streams are dealt out across the spectrum (low to high). More makes finer combs.";
            case pFqNudge:  return "Freq Split: slides the pattern up or down the spectrum.";
            case pFqSpin:   return "Freq Split: how fast the pattern turns by itself (it slides through the spectrum). 0 holds it still.";
            case pLdLoud:   return "Loud Split: above this level (per frequency) a part of the sound is Loud.";
            case pLdQuiet:  return "Loud Split: below this level a part of the sound is Quiet. In between is Mid.";
            case pLdRise:   return "Loud Split: how fast a frequency counts as louder when its sound swells.";
            case pLdFall:   return "Loud Split: how long a frequency stays loud after its sound stops.";
            case pLdTilt:   return "Loud Split: tips the judgement toward the highs (up) or the lows (down), in dB per octave around 1 kHz: highs are usually quieter than they seem.";
            case pLdRel:    return "Loud Split: judge each frequency against the loudest one now, instead of against absolute levels.";
            case pHaLow:    return "Harmonic Split: the lowest note it looks for.";
            case pHaHigh:   return "Harmonic Split: the highest note it looks for.";
            case pHaGroups: return "Harmonic Split: how the harmonics are dealt into the first two streams: Every 2nd (odds and evens), Every 3rd (the 1st, 4th, 7th ... against the rest) or the fundamental against all its overtones.";
            case pHaSens:   return "Harmonic Split: how wide a harmonic is taken to be. Higher catches a wavering or vibrato note, lower is exact.";
            case pHaTilt:   return "Harmonic Split: tips the threshold toward the highs (up) or the lows (down), in dB per octave around 1 kHz.";
            case pHaThresh: return "Harmonic Split: parts quieter than this are never taken for a harmonic (they go to the non-harmonic stream).";
            case pMix:      return "The split sound against the sound as it came in (time aligned). With every stream at 0 dB the two are the same.";
            case pOutput:   return "Output level.";
            case pExport:   return "What the drag chip gives you: the streams of the mode you are in, or the streams of all four modes, each stream as its own file.";
            case pDest0: case pDest0 + 1: case pDest0 + 2: case pDest0 + 3: return "Where this stream goes: Main Mix (placed in the room by its angle) or its own output pair (the stream keeps its stereo image). On a 7.1 track the pairs are C and LFE, Ls and Rs, Lsr and Rsr. A pair the track does not have (all of them on stereo, Out 7-8 on 5.1) is the Main Mix.";
            case pAngle0: case pAngle0 + 1: case pAngle0 + 2: case pAngle0 + 3: return "Where this stream sits in the room (when it goes to the Main Mix): 0 is in front, positive to the right, 180 behind. On a stereo track its place is the Pan (drag the dot in the room to set it); with BIN on, the angle is used.";
            case pDistance: return "How far from the middle of the room the streams sit. 0 spreads each over every speaker. It also sets the level: 100 is the plain level, nearer is louder by the inverse-distance law (up to 9 dB at the middle).";
            case pRearLvl:  return "The level of the rear speakers (on 5.1 and 7.1).";
            case pMotion:   return "Orbit turns all the streams round the room, each keeping its place relative to the others. On a stereo track it swings each stream's Pan from its own place (Pan 0 sweeps left to right and back).";
            case pMotionRate: return "How fast the Orbit turns.";
            case pOverlap:  return "How often the sound is analysed: 87.5 % is smoother (the default); 75 % uses a third less processing and is a little less smooth.";
            case pShareMs:  return "How fast a bin's share of a stream may change from frame to frame. Longer makes muting and soloing smoother and a little slower to follow the sound; shorter follows it closely.";
            case pBinSmooth: return "Smooths each stream's mask over neighbouring frequencies, for a less grainy split.";
            case pEdge:     return "The shape of the masks: Hard pushes every bin more firmly into one stream, Soft is the plain split, Wide lets the streams share more.";
            case pBleed:    return "Lets a little of every stream into every other (100 gives every stream an even share of everything).";
            default:
                if (i >= pStream0 && i < pMix)
                {
                    switch ((i - pStream0) % kStreamFields)
                    {
                        case fGain: return "The level of this stream. At the bottom it is off.";
                        case fPan:  return "Moves this stream to the left (negative) or right (positive).";
                        case fMute: return "Takes this stream out of the sound.";
                        default:    return "Plays only the streams that are soloed (several can be).";
                    }
                }
                return "";
        }
    }
    // The preset menu's groups, one letter per preset above, in order: '-' at the top (Init), M Music, P Post and mix, G Game and design
    // (SkPresetMenu.h). Add a letter when a preset is added: a string of the wrong length leaves the menu flat.
    inline const char* presetGroups() { return "-PPMMMGGMPPPPMMPMGPPPGPPPPGGGGGGGGGGGGGGGGGPPPGGGG"; }
}
