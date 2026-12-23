#pragma once

// Reckoner parameter table and presets: a six-node EQ with a dynamic amount on every node, a compressor with a Punch/Body character, Carve (duck the bands
// another instance is using) and a Learn section (play a sound and it places the nodes and the compressor for you).

#include "SkParams.h"
#include <vector>

namespace rkn
{
    inline const char* const kModeNames[3]   = { "Stereo", "Mid", "Side" };
    inline const char* const kOrderNames[2]  = { "EQ > Comp", "Comp > EQ" };
    inline const char* const kCarveNames[3]  = { "Off", "Send", "Receive" };
    inline const char* const kSlotNames[8]   = { "A", "B", "C", "D", "E", "F", "G", "H" };
    inline const char* const kNodeNames[6]   = { "Low Shelf", "Bell 1", "Bell 2", "Bell 3", "Bell 4", "High Shelf" };
    inline const char* const kTypeNames[6]   = { "Bell", "Low Shelf", "High Shelf", "Notch", "Low Cut", "High Cut" };
    inline const char* const kLearnNames[3]  = { "Fix", "Copy", "Match" };
    inline const char* const kPairModeNames[4] = { "Main", "Stereo", "Mid", "Side" };
    inline const char* const kDetNames[2]    = { "Peak", "RMS" };
    inline const char* const kRangeNames[4]  = { "Full", "Low", "Mid", "High" };
    inline const char* const kSlot9Names[9]  = { "Off", "A", "B", "C", "D", "E", "F", "G", "H" };
    inline const char* const kSpeedNames[3]  = { "Slow", "Medium", "Fast" };
    inline const char* const kAnRangeNames[3] = { "60 dB", "90 dB", "120 dB" };
    inline const char* const kSlopeNames[3]  = { "0", "3 dB/oct", "4.5 dB/oct" };
    constexpr int kPairs = 5;                    // L R, C, LFE, Ls Rs, Lsr Rsr
    enum NodeType { tBell = 0, tLowShelf, tHighShelf, tNotch, tLowCut, tHighCut };
    constexpr int kNodes = 6;
    constexpr int kHelpers = 8;                  // the Fix layer: hidden dynamic cuts that Learn places and that follow the sound (1.9.0)
    inline const char* const kAllModeNames[2] = { "Add", "Absolute" };
    inline const char* const kFixModeNames[2] = { "Live", "Timeline" };
    inline const char* const kMbModeNames[3] = { "1 Band", "3 Bands", "4 Bands" };
    inline const char* const kTrackNames[2] = { "Stays", "Chases" };
    inline const char* const kMbSoloNames[5] = { "No Solo", "Solo 1", "Solo 2", "Solo 3", "Solo 4" };

    // node k: frequency, gain, Q, dynamic
    constexpr int pNodeBase = 0;
    constexpr int pF (int k) { return pNodeBase + k * 4; }
    constexpr int pG (int k) { return pNodeBase + k * 4 + 1; }
    constexpr int pQ (int k) { return pNodeBase + k * 4 + 2; }
    constexpr int pD (int k) { return pNodeBase + k * 4 + 3; }

    enum ParamIndex
    {
        pHP = kNodes * 4, pLP, pEqMode,
        pCompThresh, pRatio, pAttack, pRelease, pKnee, pCharacter, pScHP, pCompMix, pMakeup, pAuto, pOrder, pCompOn,
        pCarveMode, pCarveSlot, pCarveDepth,
        pLearnMode, pLearnAmt,
        pOutput, pCeiling,
        pTypeBase,                                   // node k's type, then node k's dynamic threshold
        pExtra0 = pTypeBase + kNodes * 2,            // page 2
        pChOn0 = pExtra0, pChLink0 = pChOn0 + kPairs, pChTrim0 = pChLink0 + kPairs, pChMode0 = pChTrim0 + kPairs,
        pDetMode = pChMode0 + kPairs, pTilt, pListen,
        pCvAtk, pCvRel, pCvWidth, pCvRange, pCv2Slot, pCv2Depth, pCv3Slot, pCv3Depth,
        pAnSpeed, pAnRange, pAnSlope, pDynAtk, pDynRel,
        pGale, pCalmAt, pGaleAt, pGust, pHPRes, pLPRes, pGaleG0,       // LOUD EQ (called Gale before 1.27.0; the ids and these names keep it): the EQ morphs to a second set of gains as the sound gets loud; pGaleG0 + k is node k's loud gain
        pAllMode = pGaleG0 + kNodes, pAllF, pAllG, pAllQ, pAllD, pAllDT,          // ALL NODES (1.9.0): one set of dials that moves every node as one (Add: on top of each node; Absolute: replaces their Q, Dynamic and threshold)
        pFixOn, pFixFollow, pFixMode, pFixRec,                                   // the Fix layer: on, how much it follows the sound (Dynamic), Live or Timeline, record the timeline
        pHelper0,                                                                // helper h: pHelper0 + 3h = freq, +1 = Q, +2 = the deepest cut (dB, 0 or less)
        pMbMode = pHelper0 + kHelpers * 3,                                      // the multiband compressor (1.10.0): 1, 3 or 4 bands; crossovers; which band to solo
        pMbX0, pMbX1, pMbX2, pMbSolo,
        pMbBand0,                                                                // band b: pMbBand0 + 5b = threshold, +1 ratio, +2 attack, +3 release, +4 gain
        pTrk0 = pMbBand0 + 4 * 5,                                                // 1.15.0: DYNAMIC nodes: node k is Static (stays where it is set) or Dynamic (follows the sound: frequency, gain and Q)
        pTrkRange = pTrk0 + kNodes, pTrkSpeed, pLearnFollow,                     // how far a dynamic node may move, how fast it follows, and whether LEARN sets the nodes it places to Dynamic
        kNumParams
    };

    constexpr int pTrk (int k) { return pTrk0 + k; }
    constexpr int pMbB (int b, int k) { return pMbBand0 + 5 * b + k; }       // multiband: band b's threshold (k 0), ratio, attack, release, gain
    constexpr int pType (int k) { return pTypeBase + k; }
    constexpr int pDT (int k) { return pTypeBase + kNodes + k; }          // how loud this node's band has to be before its dynamic amount moves it
    constexpr int pDynThresh = -1;                                       // only for presets and tests: the threshold of every node

    inline sk::ParamInfo hid (sk::ParamInfo i) { i.automatable = false; return i; }       // saved with the session and presets, not offered to the host

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("f0", "Low Shelf Freq", 20.0f, 20000.0f, 1.0f, 90.0f, 0, "Hz", 1000.0f),
        sk::cont   ("g0", "Low Shelf Gain", -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("q0", "Low Shelf Q", 0.3f, 8.0f, 0.01f, 0.7f, 2, "", 1.0f),
        sk::cont   ("d0", "Low Shelf Loudness", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("f1", "Bell 1 Freq", 20.0f, 20000.0f, 1.0f, 250.0f, 0, "Hz", 1000.0f),
        sk::cont   ("g1", "Bell 1 Gain", -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("q1", "Bell 1 Q", 0.3f, 8.0f, 0.01f, 1.0f, 2, "", 1.0f),
        sk::cont   ("d1", "Bell 1 Loudness", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("f2", "Bell 2 Freq", 20.0f, 20000.0f, 1.0f, 1000.0f, 0, "Hz", 1000.0f),
        sk::cont   ("g2", "Bell 2 Gain", -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("q2", "Bell 2 Q", 0.3f, 8.0f, 0.01f, 1.0f, 2, "", 1.0f),
        sk::cont   ("d2", "Bell 2 Loudness", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("f3", "Bell 3 Freq", 20.0f, 20000.0f, 1.0f, 3500.0f, 0, "Hz", 1000.0f),
        sk::cont   ("g3", "Bell 3 Gain", -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("q3", "Bell 3 Q", 0.3f, 8.0f, 0.01f, 1.0f, 2, "", 1.0f),
        sk::cont   ("d3", "Bell 3 Loudness", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("f4", "Bell 4 Freq", 20.0f, 20000.0f, 1.0f, 7500.0f, 0, "Hz", 1000.0f),
        sk::cont   ("g4", "Bell 4 Gain", -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("q4", "Bell 4 Q", 0.3f, 8.0f, 0.01f, 1.0f, 2, "", 1.0f),
        sk::cont   ("d4", "Bell 4 Loudness", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("f5", "High Shelf Freq", 20.0f, 20000.0f, 1.0f, 11000.0f, 0, "Hz", 1000.0f),
        sk::cont   ("g5", "High Shelf Gain", -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("q5", "High Shelf Q", 0.3f, 8.0f, 0.01f, 0.7f, 2, "", 1.0f),
        sk::cont   ("d5", "High Shelf Loudness", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("hp",         "High Pass",     20.0f, 500.0f, 1.0f, 20.0f, 0, "Hz", 80.0f),
        sk::cont   ("lp",         "Low Pass",      2000.0f, 20000.0f, 1.0f, 20000.0f, 0, "Hz", 8000.0f),
        sk::choice ("eqmode",     "EQ Applies To", kModeNames, 0),
        sk::cont   ("thresh",     "Threshold",     -48.0f, 0.0f, 0.1f, -18.0f, 1, "dB"),
        sk::cont   ("ratio",      "Ratio",         1.0f, 20.0f, 0.1f, 2.0f, 1, ":1", 4.0f),
        sk::cont   ("attack",     "Attack",        0.1f, 100.0f, 0.1f, 15.0f, 1, "ms", 10.0f),
        sk::cont   ("release",    "Release",       10.0f, 1000.0f, 1.0f, 150.0f, 0, "ms", 150.0f),
        sk::cont   ("knee",       "Knee",          0.0f, 24.0f, 0.1f, 6.0f, 1, "dB"),
        sk::cont   ("character",  "Character",     0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("schp",       "Sidechain HP",  20.0f, 500.0f, 1.0f, 60.0f, 0, "Hz", 100.0f),
        sk::cont   ("compmix",    "Comp Mix",      0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("makeup",     "Makeup",        -12.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::toggle ("auto",       "Auto Makeup",   true),
        sk::choice ("order",      "Order",         kOrderNames, 0),
        sk::toggle ("compon",     "Compressor",    true),
        sk::choice ("carvemode",  "Carve",         kCarveNames, 0),
        sk::choice ("carveslot",  "Carve Channel", kSlotNames, 0),
        sk::cont   ("carvedepth", "Carve Depth",   0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("learnmode",  "Learn Mode",    kLearnNames, 0),
        sk::cont   ("learnamt",   "Learn Amount",  0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),
        sk::cont   ("output",     "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",    "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::choice ("t0", "Node 1 Type", kTypeNames, 1), sk::choice ("t1", "Node 2 Type", kTypeNames, 0), sk::choice ("t2", "Node 3 Type", kTypeNames, 0),
        sk::choice ("t3", "Node 4 Type", kTypeNames, 0), sk::choice ("t4", "Node 5 Type", kTypeNames, 0), sk::choice ("t5", "Node 6 Type", kTypeNames, 2),
        sk::cont   ("dt0", "Node 1 Loud Above", -60.0f, 0.0f, 0.1f, -30.0f, 1, "dB"), sk::cont   ("dt1", "Node 2 Loud Above", -60.0f, 0.0f, 0.1f, -30.0f, 1, "dB"),
        sk::cont   ("dt2", "Node 3 Loud Above", -60.0f, 0.0f, 0.1f, -30.0f, 1, "dB"), sk::cont   ("dt3", "Node 4 Loud Above", -60.0f, 0.0f, 0.1f, -30.0f, 1, "dB"),
        sk::cont   ("dt4", "Node 5 Loud Above", -60.0f, 0.0f, 0.1f, -30.0f, 1, "dB"), sk::cont   ("dt5", "Node 6 Loud Above", -60.0f, 0.0f, 0.1f, -30.0f, 1, "dB"),
        sk::toggle ("chon1", "Pair 1 On", true),
        sk::toggle ("chon2", "Pair 2 On", true),
        sk::toggle ("chon3", "Pair 3 On", true),
        sk::toggle ("chon4", "Pair 4 On", true),
        sk::toggle ("chon5", "Pair 5 On", true),
        sk::toggle ("chlink1", "Pair 1 Link", true),
        sk::toggle ("chlink2", "Pair 2 Link", false),
        sk::toggle ("chlink3", "Pair 3 Link", false),
        sk::toggle ("chlink4", "Pair 4 Link", true),
        sk::toggle ("chlink5", "Pair 5 Link", true),
        sk::cont   ("chtrim1", "Pair 1 Trim", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("chtrim2", "Pair 2 Trim", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("chtrim3", "Pair 3 Trim", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("chtrim4", "Pair 4 Trim", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("chtrim5", "Pair 5 Trim", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::choice ("chmode1", "Pair 1 Mode", kPairModeNames, 0),
        sk::choice ("chmode2", "Pair 2 Mode", kPairModeNames, 0),
        sk::choice ("chmode3", "Pair 3 Mode", kPairModeNames, 0),
        sk::choice ("chmode4", "Pair 4 Mode", kPairModeNames, 0),
        sk::choice ("chmode5", "Pair 5 Mode", kPairModeNames, 0),
        sk::choice ("detmode", "Detector",   kDetNames, 0),
        sk::cont   ("tilt",    "Detector Tilt", -6.0f, 6.0f, 0.1f, 0.0f, 1, "dB"),
        sk::toggle ("listen",  "Listen to the Detector", false),
        sk::cont   ("cvatk",   "Carve Attack",  5.0f, 500.0f, 1.0f, 30.0f, 0, "ms", 60.0f),
        sk::cont   ("cvrel",   "Carve Release", 20.0f, 2000.0f, 1.0f, 200.0f, 0, "ms", 300.0f),
        sk::cont   ("cvwidth", "Carve Q",       0.5f, 4.0f, 0.01f, 0.8f, 2, "", 0.8f),
        sk::choice ("cvrange", "Carve Range",   kRangeNames, 0),
        sk::choice ("cv2slot", "Carve Channel 2", kSlot9Names, 0),
        sk::cont   ("cv2depth", "Carve Depth 2", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("cv3slot", "Carve Channel 3", kSlot9Names, 0),
        sk::cont   ("cv3depth", "Carve Depth 3", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("anspeed", "Analyzer Speed", kSpeedNames, 1),
        sk::choice ("anrange", "Analyzer Range", kAnRangeNames, 1),
        sk::choice ("anslope", "Analyzer Slope", kSlopeNames, 2),
        sk::cont   ("dynatk",  "Loudness Attack", 1.0f, 100.0f, 1.0f, 8.0f, 0, "ms", 20.0f),
        sk::cont   ("dynrel",  "Loudness Release", 10.0f, 1000.0f, 1.0f, 120.0f, 0, "ms", 150.0f),
        sk::cont   ("gale",    "Loud EQ",            0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("calmat",  "Quiet Level",      -70.0f, -10.0f, 0.5f, -42.0f, 1, "dB"),
        sk::cont   ("galeat",  "Loud Level",      -50.0f, 0.0f, 0.5f, -16.0f, 1, "dB"),
        sk::cont   ("gust",    "Loud EQ Glide",            0.05f, 3.0f, 0.01f, 0.4f, 2, "s", 0.4f),
        sk::cont   ("hpres",   "High Pass Resonance", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("lpres",   "Low Pass Resonance",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("gg0", "Node 1 Loud Gain", -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB"), sk::cont   ("gg1", "Node 2 Loud Gain", -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("gg2", "Node 3 Loud Gain", -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB"), sk::cont   ("gg3", "Node 4 Loud Gain", -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("gg4", "Node 5 Loud Gain", -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB"), sk::cont   ("gg5", "Node 6 Loud Gain", -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB"),
        sk::choice ("allmode", "All Nodes Mode",     kAllModeNames, 0),
        sk::cont   ("allf",    "All Nodes Freq",     -2.0f, 2.0f, 0.01f, 0.0f, 2, "oct"),
        sk::cont   ("allg",    "All Nodes Gain",     -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("allq",    "All Nodes Q",        -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("alld",    "All Nodes Loudness",  -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("alldt",   "All Nodes Loud Above", -24.0f, 24.0f, 0.5f, 0.0f, 1, "dB"),
        sk::toggle ("fixon",   "Fix Layer",          true),
        sk::cont   ("fixfollow", "Fix Layer Amount",      0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::choice ("fixmode", "Fix Layer Mode",     kFixModeNames, 0),
        hid (sk::toggle ("fixrec", "Fix Timeline Record", false)),
        hid (sk::cont ("hf0", "Fix Helper 1 Freq", 20.0f, 20000.0f, 1.0f, 1000.0f, 0, "Hz", 1000.0f)), hid (sk::cont ("hq0", "Fix Helper 1 Q", 0.3f, 12.0f, 0.01f, 2.0f, 2, "", 1.0f)), hid (sk::cont ("hc0", "Fix Helper 1 Cut", -18.0f, 0.0f, 0.1f, 0.0f, 1, "dB")),
        hid (sk::cont ("hf1", "Fix Helper 2 Freq", 20.0f, 20000.0f, 1.0f, 1000.0f, 0, "Hz", 1000.0f)), hid (sk::cont ("hq1", "Fix Helper 2 Q", 0.3f, 12.0f, 0.01f, 2.0f, 2, "", 1.0f)), hid (sk::cont ("hc1", "Fix Helper 2 Cut", -18.0f, 0.0f, 0.1f, 0.0f, 1, "dB")),
        hid (sk::cont ("hf2", "Fix Helper 3 Freq", 20.0f, 20000.0f, 1.0f, 1000.0f, 0, "Hz", 1000.0f)), hid (sk::cont ("hq2", "Fix Helper 3 Q", 0.3f, 12.0f, 0.01f, 2.0f, 2, "", 1.0f)), hid (sk::cont ("hc2", "Fix Helper 3 Cut", -18.0f, 0.0f, 0.1f, 0.0f, 1, "dB")),
        hid (sk::cont ("hf3", "Fix Helper 4 Freq", 20.0f, 20000.0f, 1.0f, 1000.0f, 0, "Hz", 1000.0f)), hid (sk::cont ("hq3", "Fix Helper 4 Q", 0.3f, 12.0f, 0.01f, 2.0f, 2, "", 1.0f)), hid (sk::cont ("hc3", "Fix Helper 4 Cut", -18.0f, 0.0f, 0.1f, 0.0f, 1, "dB")),
        hid (sk::cont ("hf4", "Fix Helper 5 Freq", 20.0f, 20000.0f, 1.0f, 1000.0f, 0, "Hz", 1000.0f)), hid (sk::cont ("hq4", "Fix Helper 5 Q", 0.3f, 12.0f, 0.01f, 2.0f, 2, "", 1.0f)), hid (sk::cont ("hc4", "Fix Helper 5 Cut", -18.0f, 0.0f, 0.1f, 0.0f, 1, "dB")),
        hid (sk::cont ("hf5", "Fix Helper 6 Freq", 20.0f, 20000.0f, 1.0f, 1000.0f, 0, "Hz", 1000.0f)), hid (sk::cont ("hq5", "Fix Helper 6 Q", 0.3f, 12.0f, 0.01f, 2.0f, 2, "", 1.0f)), hid (sk::cont ("hc5", "Fix Helper 6 Cut", -18.0f, 0.0f, 0.1f, 0.0f, 1, "dB")),
        hid (sk::cont ("hf6", "Fix Helper 7 Freq", 20.0f, 20000.0f, 1.0f, 1000.0f, 0, "Hz", 1000.0f)), hid (sk::cont ("hq6", "Fix Helper 7 Q", 0.3f, 12.0f, 0.01f, 2.0f, 2, "", 1.0f)), hid (sk::cont ("hc6", "Fix Helper 7 Cut", -18.0f, 0.0f, 0.1f, 0.0f, 1, "dB")),
        hid (sk::cont ("hf7", "Fix Helper 8 Freq", 20.0f, 20000.0f, 1.0f, 1000.0f, 0, "Hz", 1000.0f)), hid (sk::cont ("hq7", "Fix Helper 8 Q", 0.3f, 12.0f, 0.01f, 2.0f, 2, "", 1.0f)), hid (sk::cont ("hc7", "Fix Helper 8 Cut", -18.0f, 0.0f, 0.1f, 0.0f, 1, "dB")),
            sk::choice ("mbmode", "Compressor Bands", kMbModeNames, 0),
        sk::cont   ("mbx0", "Crossover 1", 40.0f, 8000.0f, 1.0f, 150.0f, 0, "Hz", 600.0f),
        sk::cont   ("mbx1", "Crossover 2", 100.0f, 12000.0f, 1.0f, 1200.0f, 0, "Hz", 1500.0f),
        sk::cont   ("mbx2", "Crossover 3", 400.0f, 18000.0f, 1.0f, 5000.0f, 0, "Hz", 5000.0f),
        sk::choice ("mbsolo", "Band Solo", kMbSoloNames, 0),
        sk::cont   ("mbt0", "Band 1 Threshold", -60.0f, 0.0f, 0.1f, -20.0f, 1, "dB"), sk::cont ("mbr0", "Band 1 Ratio", 1.0f, 20.0f, 0.1f, 2.5f, 1, ":1", 4.0f), sk::cont ("mba0", "Band 1 Attack", 0.1f, 200.0f, 0.1f, 10.0f, 1, "ms", 20.0f), sk::cont ("mbl0", "Band 1 Release", 5.0f, 1500.0f, 1.0f, 120.0f, 0, "ms", 150.0f), sk::cont ("mbg0", "Band 1 Gain", -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("mbt1", "Band 2 Threshold", -60.0f, 0.0f, 0.1f, -20.0f, 1, "dB"), sk::cont ("mbr1", "Band 2 Ratio", 1.0f, 20.0f, 0.1f, 2.5f, 1, ":1", 4.0f), sk::cont ("mba1", "Band 2 Attack", 0.1f, 200.0f, 0.1f, 10.0f, 1, "ms", 20.0f), sk::cont ("mbl1", "Band 2 Release", 5.0f, 1500.0f, 1.0f, 120.0f, 0, "ms", 150.0f), sk::cont ("mbg1", "Band 2 Gain", -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("mbt2", "Band 3 Threshold", -60.0f, 0.0f, 0.1f, -20.0f, 1, "dB"), sk::cont ("mbr2", "Band 3 Ratio", 1.0f, 20.0f, 0.1f, 2.5f, 1, ":1", 4.0f), sk::cont ("mba2", "Band 3 Attack", 0.1f, 200.0f, 0.1f, 10.0f, 1, "ms", 20.0f), sk::cont ("mbl2", "Band 3 Release", 5.0f, 1500.0f, 1.0f, 120.0f, 0, "ms", 150.0f), sk::cont ("mbg2", "Band 3 Gain", -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("mbt3", "Band 4 Threshold", -60.0f, 0.0f, 0.1f, -20.0f, 1, "dB"), sk::cont ("mbr3", "Band 4 Ratio", 1.0f, 20.0f, 0.1f, 2.5f, 1, ":1", 4.0f), sk::cont ("mba3", "Band 4 Attack", 0.1f, 200.0f, 0.1f, 10.0f, 1, "ms", 20.0f), sk::cont ("mbl3", "Band 4 Release", 5.0f, 1500.0f, 1.0f, 120.0f, 0, "ms", 150.0f), sk::cont ("mbg3", "Band 4 Gain", -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::choice ("trk0", "Node 1 Chases", kTrackNames, 0), sk::choice ("trk1", "Node 2 Chases", kTrackNames, 0), sk::choice ("trk2", "Node 3 Chases", kTrackNames, 0),
        sk::choice ("trk3", "Node 4 Chases", kTrackNames, 0), sk::choice ("trk4", "Node 5 Chases", kTrackNames, 0), sk::choice ("trk5", "Node 6 Chases", kTrackNames, 0),
        sk::cont   ("trkrange", "Chase Range", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("trkspeed", "Chase Speed", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("learnfollow", "Learn Makes Nodes Chase", false),
};

    // a preset's old single threshold reaches every node
    inline std::vector<sk::Preset> expandPresets (std::vector<sk::Preset> in)
    {
        for (auto& p : in)
        {
            std::vector<std::pair<int, float>> out;
            for (auto& kv : p.values)
                if (kv.first == pDynThresh) { for (int k = 0; k < kNodes; ++k) out.push_back ({ pDT (k), kv.second }); }
                else out.push_back (kv);
            p.values = out;
        }
        return in;
    }

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p = expandPresets (
        {
            { "Neutral",             {} },
            { "Clean Low End",       { { pHP, 35 }, { pG (0), -2.0f }, { pF (0), 120 }, { pG (1), -2.5f }, { pF (1), 280 }, { pQ (1), 1.2f }, { pQ (0), 0.8f } } },
            { "Warm Up",             { { pG (0), 2.5f }, { pF (0), 110 }, { pG (5), 1.5f }, { pF (5), 9000 }, { pCompThresh, -20 }, { pRatio, 2.5f }, { pCharacter, 20 }, { pDetMode, 1 }, { pTilt, -1 }, { pQ (0), 0.8f }, { pQ (5), 0.8f }, { pKnee, 10 }, { pScHP, 60 }, { pHP, 28 } } },
            { "Vocal Presence",      { { pHP, 90 }, { pG (1), -2.0f }, { pF (1), 300 }, { pG (3), 2.5f }, { pF (3), 3200 }, { pQ (3), 0.9f }, { pG (5), 2.0f }, { pF (5), 11000 },
                                       { pCompThresh, -22 }, { pRatio, 3 }, { pAttack, 12 }, { pRelease, 120 }, { pDetMode, 1 }, { pTilt, 1.5 }, { pQ (1), 1.2f }, { pQ (5), 0.8f }, { pKnee, 7 }, { pCharacter, 25 }, { pScHP, 110 }, { pLP, 19000 } } },
            { "De-Harsh (Loudness)",  { { pG (3), -4.0f }, { pF (3), 3500 }, { pQ (3), 1.6f }, { pD (3), -80 }, { pDynThresh, -28 }, { pDynAtk, 3 }, { pDynRel, 80 } } },
            { "De-Mud (Loudness)",    { { pG (1), -3.0f }, { pF (1), 260 }, { pQ (1), 1.2f }, { pD (1), -80 }, { pDynThresh, -26 }, { pDynAtk, 15 }, { pDynRel, 200 } } },
            { "Drum Punch",          { { pG (0), 3.0f }, { pF (0), 70 }, { pG (2), -2.0f }, { pF (2), 450 }, { pG (4), 2.0f }, { pF (4), 5500 },
                                       { pCompThresh, -16 }, { pRatio, 4 }, { pAttack, 30 }, { pRelease, 90 }, { pCharacter, 70 }, { pAuto, 1 }, { pTilt, 2 }, { pQ (0), 0.8f }, { pQ (2), 1.2f }, { pQ (4), 0.9f }, { pKnee, 3 }, { pDetMode, 0 }, { pScHP, 80 }, { pCompMix, 85 }, { pHP, 28 } } },
            { "Multiband Glue",      { { pMbMode, 2 }, { pCompThresh, -18 }, { pMbB (0, 0), -22 }, { pMbB (0, 1), 3 }, { pMbB (0, 3), 160 }, { pMbB (1, 0), -20 }, { pMbB (1, 1), 2 }, { pMbB (2, 0), -20 }, { pMbB (2, 1), 2 },
                                       { pMbB (3, 0), -22 }, { pMbB (3, 1), 2.5f }, { pMbB (3, 3), 80 }, { pKnee, 8 }, { pCompOn, 1 }, { pCharacter, 25 }, { pDetMode, 1 }, { pScHP, 60 }, { pMbB (0,2), 30 }, { pMbB (1,2), 15 }, { pMbB (1,3), 140 }, { pMbB (2,2), 8 }, { pMbB (2,3), 100 }, { pMbB (3,2), 3 } } },
            { "Tame the Lows",       { { pMbMode, 1 }, { pMbX0, 140 }, { pMbX1, 1500 }, { pMbB (0, 0), -26 }, { pMbB (0, 1), 5 }, { pMbB (0, 2), 20 }, { pMbB (0, 3), 140 }, { pMbB (1, 0), 0 }, { pMbB (2, 0), 0 }, { pCompOn, 1 }, { pMbB (3,1), 3 }, { pMbB (3,2), 3 }, { pMbB (3,3), 70 } } },
            { "De-Harsh Bands",      { { pMbMode, 2 }, { pMbX0, 200 }, { pMbX1, 2500 }, { pMbX2, 6000 }, { pMbB (0, 0), 0 }, { pMbB (1, 0), 0 }, { pMbB (2, 0), -28 }, { pMbB (2, 1), 4 }, { pMbB (2, 2), 3 }, { pMbB (2, 3), 80 }, { pMbB (3, 0), 0 }, { pCompOn, 1 } } },
            { "Glue Bus",            { { pCompThresh, -14 }, { pRatio, 2 }, { pAttack, 30 }, { pRelease, 200 }, { pKnee, 12 }, { pCharacter, 40 }, { pCompMix, 100 }, { pDetMode, 1 }, { pTilt, 1 }, { pScHP, 60 } } },
            { "Parallel Squash",     { { pCompThresh, -30 }, { pRatio, 10 }, { pAttack, 3 }, { pRelease, 80 }, { pCharacter, 60 }, { pCompMix, 35 }, { pAuto, 1 }, { pTilt, 2 }, { pKnee, 3 }, { pDetMode, 0 }, { pScHP, 60 } } },
            { "Dialogue Levelling",  { { pHP, 80 }, { pCompThresh, -26 }, { pRatio, 3.5f }, { pAttack, 8 }, { pRelease, 160 }, { pKnee, 10 }, { pScHP, 120 }, { pG (3), 1.5f }, { pF (3), 2800 }, { pDetMode, 1 }, { pQ (3), 0.9f }, { pCharacter, 55 }, { pTilt, 1 }, { pLP, 19000 } } },
            { "Impact Weight",       { { pG (0), 4.0f }, { pF (0), 55 }, { pQ (0), 0.9f }, { pG (1), -2.0f }, { pF (1), 220 }, { pCompThresh, -12 }, { pRatio, 3 }, { pAttack, 25 }, { pRelease, 100 }, { pTilt, -2 }, { pQ (1), 1.2f }, { pKnee, 7 }, { pCharacter, 25 }, { pDetMode, 0 }, { pScHP, 80 }, { pCompMix, 85 }, { pHP, 28 } } },
            { "Foley Clean",         { { pHP, 60 }, { pG (4), 1.5f }, { pF (4), 6500 }, { pLP, 17000 }, { pCompThresh, -24 }, { pRatio, 2.5f }, { pAttack, 5 }, { pRelease, 110 }, { pDetMode, 1 }, { pQ (4), 0.9f }, { pKnee, 10 }, { pCharacter, 55 }, { pScHP, 80 } } },
            { "Mid Only Brighten",   { { pEqMode, 1 }, { pG (5), 3.0f }, { pF (5), 8000 }, { pG (3), 1.5f }, { pF (3), 4000 }, { pQ (3), 0.9f }, { pQ (5), 0.8f } } },
            { "Side Only Air",       { { pEqMode, 2 }, { pG (5), 3.5f }, { pF (5), 10000 }, { pG (0), -3.0f }, { pF (0), 140 }, { pQ (0), 0.8f }, { pQ (5), 0.8f } } },
            { "Telephone",           { { pHP, 320 }, { pLP, 3400 }, { pG (2), 3.0f }, { pF (2), 1500 }, { pCompThresh, -20 }, { pRatio, 4 }, { pHPRes, 30 }, { pLPRes, 30 }, { pQ (2), 1.1f }, { pKnee, 3 }, { pCharacter, 25 }, { pDetMode, 1 }, { pScHP, 340 } } },
            // LOUD EQ: the nodes' own gains are the quiet curve; pGaleG0 + k is where node k goes when the sound is loud
            { "Loud EQ: Bright",{ { pGale, 100 }, { pG (0), 0.0f }, { pGaleG0 + 0, -2.0f }, { pG (3), 0.0f }, { pF (3), 3500 }, { pGaleG0 + 3, 3.5f }, { pG (5), 0.0f }, { pGaleG0 + 5, 4.0f }, { pCalmAt, -44 }, { pGaleAt, -14 }, { pGust, 0.5f } } },
            { "Loud EQ: Thin",  { { pGale, 100 }, { pG (0), 1.5f }, { pF (0), 120 }, { pGaleG0 + 0, -5.0f }, { pG (1), 0.0f }, { pF (1), 300 }, { pGaleG0 + 1, -3.0f }, { pCalmAt, -42 }, { pGaleAt, -16 }, { pQ (0), 0.8f }, { pHP, 28 }, { pGust, 0.5f } } },
            { "Loud EQ: Distance Dulls",  { { pGale, 100 }, { pG (5), 0.0f }, { pF (5), 6000 }, { pGaleG0 + 5, -9.0f }, { pG (4), 0.0f }, { pF (4), 3000 }, { pGaleG0 + 4, -4.0f }, { pCalmAt, -38 }, { pGaleAt, -12 }, { pGust, 0.8f } } },
            { "Loud EQ: Wind Rising",     { { pGale, 100 }, { pG (0), -3.0f }, { pF (0), 90 }, { pGaleG0 + 0, 5.0f }, { pG (2), 0.0f }, { pF (2), 800 }, { pGaleG0 + 2, -2.0f }, { pG (5), -1.0f }, { pGaleG0 + 5, 3.0f }, { pCalmAt, -46 }, { pGaleAt, -18 }, { pGust, 1.2f }, { pQ (0), 0.8f }, { pQ (5), 0.8f } } },
            { "Carve For Voice",     { { pCarveMode, 2 }, { pCarveDepth, 60 }, { pCvRange, 2 }, { pCvAtk, 20 }, { pCvRel, 300 }, { pHP, 70 }, { pLP, 19000 }, { pCvWidth, 1 } } },
            { "Send To Carve",       { { pCarveMode, 1 } } },
            { "Surround Dialogue", { { pHP, 80 }, { pG (3), 2.5f }, { pF (3), 3200 }, { pChTrim0 + 1, 2.0f }, { pChTrim0 + 3, -3.0f }, { pChOn0 + 2, 0 }, { pQ (3), 0.9f }, { pLP, 19000 } } },
            { "Widen the Sides", { { pChMode0, 3 }, { pG (5), 3.0f }, { pF (5), 8000 }, { pQ (5), 0.8f } } },
            { "Rear Tame", { { pChTrim0 + 3, -4.0f }, { pChTrim0 + 4, -5.0f }, { pCompThresh, -20 }, { pRatio, 2.0f }, { pKnee, 10 }, { pCharacter, 25 }, { pDetMode, 1 }, { pScHP, 60 } } },
            { "Tilted Detector Bass Comp", { { pDetMode, 1 }, { pTilt, 3.0f }, { pCompThresh, -22 }, { pRatio, 3.0f }, { pAttack, 25 }, { pRelease, 180 }, { pKnee, 7 }, { pCharacter, 25 }, { pScHP, 60 } } },
            { "Slow RMS Glue", { { pDetMode, 1 }, { pCompThresh, -18 }, { pRatio, 2.0f }, { pAttack, 30 }, { pRelease, 250 }, { pKnee, 10 }, { pCharacter, 25 }, { pScHP, 60 } } },
            { "Fast Fine Analyzer", { { pAnSpeed, 2 }, { pAnRange, 0 }, { pAnSlope, 1 } } },
            { "Carve Sender, Mids", { { pCarveMode, 1 }, { pCarveSlot, 0 }, { pCarveDepth, 60 }, { pCvAtk, 10 }, { pCvRel, 150 }, { pCvWidth, 2.0f }, { pCvRange, 2 }, { pCv2Slot, 2 }, { pCv2Depth, 40 } } },
            { "Carve Receiver, Lows", { { pCarveMode, 2 }, { pCarveSlot, 0 }, { pCarveDepth, 50 }, { pCvRange, 1 }, { pCvRel, 250 }, { pCvAtk, 25 }, { pCvWidth, 1 } } },
            { "Centre Presence Only", { { pChOn0, 0 }, { pChOn0 + 3, 0 }, { pChOn0 + 4, 0 }, { pG (3), 3.0f }, { pF (3), 3500 }, { pQ (3), 1.0f } } },
            { "Quick Loudness Bell", { { pG (3), -4.0f }, { pF (3), 2800 }, { pQ (3), 1.6f }, { pD (3), -60 }, { pDynAtk, 2 }, { pDynRel, 60 } } },
            // 1.15.0: presets that use the node types, the order, the dynamic shelves, the filter resonance, ALL NODES, the channel pairs, a second Carve channel and the band gains
            { "Hum Notches (50 Hz)", { { pTypeBase + 0, 3 }, { pF (0), 50 }, { pQ (0), 8 }, { pTypeBase + 1, 3 }, { pF (1), 100 }, { pQ (1), 8 }, { pTypeBase + 2, 3 }, { pF (2), 150 }, { pQ (2), 8 }, { pTypeBase + 3, 3 }, { pF (3), 200 }, { pQ (3), 8 } } },
            { "Band Limit (Cut Nodes)", { { pTypeBase + 0, 4 }, { pF (0), 90 }, { pQ (0), 0.7f }, { pTypeBase + 5, 5 }, { pF (5), 12000 }, { pQ (5), 0.7f } } },
            { "Comp Then EQ Warmth", { { pOrder, 1 }, { pCompThresh, -20 }, { pRatio, 3 }, { pAuto, 0 }, { pMakeup, 4 }, { pG (0), 2 }, { pF (0), 120 }, { pDetMode, 1 }, { pTilt, -1 }, { pQ (0), 0.8f }, { pKnee, 7 }, { pCharacter, 25 }, { pScHP, 60 }, { pHP, 28 } } },
            { "EQ Only, Loudness Air", { { pCompOn, 0 }, { pG (5), 3 }, { pF (5), 9000 }, { pQ (5), 1.0f }, { pD (5), 40 }, { pD (0), -30 }, { pG (0), 1 }, { pDynAtk, 5 }, { pDynRel, 150 }, { pQ (0), 0.8f }, { pDT (0), -26 }, { pDT (5), -26 }, { pHP, 28 } } },
            { "Resonant Radio", { { pHP, 400 }, { pLP, 3000 }, { pHPRes, 50 }, { pLPRes, 40 }, { pG (2), 4 }, { pF (2), 1500 }, { pQ (2), 2 }, { pG (4), -3 }, { pF (4), 2500 }, { pQ (4), 3 }, { pD (4), -20 }, { pDT (4), -26 } } },
            { "Darker Everything", { { pG (0), 2 }, { pF (0), 150 }, { pG (2), 2 }, { pF (2), 1000 }, { pG (5), -2 }, { pAllF, -0.6f }, { pAllQ, -30 }, { pQ (0), 0.8f }, { pQ (2), 1.1f }, { pQ (5), 0.8f }, { pHP, 28 } } },
            { "Surround Pairs Trim", { { pChTrim0, -1 }, { pChTrim0 + 2, -3 }, { pChMode0 + 1, 1 }, { pChMode0 + 3, 3 }, { pChLink0 + 1, 1 }, { pChLink0 + 2, 1 }, { pChOn0 + 1, 1 } } },
            { "Carve For Two Voices", { { pCarveMode, 2 }, { pCarveSlot, 0 }, { pCv3Slot, 2 }, { pCv3Depth, 60 }, { pCarveDepth, 60 }, { pHP, 70 }, { pLP, 19000 }, { pCvAtk, 25 }, { pCvRel, 250 }, { pCvWidth, 1 } } },
            { "Multiband Tilt", { { pMbMode, 2 }, { pMbB (0, 0), -20 }, { pMbB (0, 4), 2 }, { pMbB (1, 0), -18 }, { pMbB (1, 2), 15 }, { pMbB (1, 3), 200 }, { pMbB (1, 4), 0 }, { pMbB (2, 0), -18 }, { pMbB (2, 4), -1 },
                                  { pMbB (3, 0), -22 }, { pMbB (3, 1), 3 }, { pMbB (3, 2), 5 }, { pMbB (3, 4), 2 }, { pMbB (0,1), 3 }, { pMbB (0,2), 30 }, { pMbB (0,3), 200 }, { pMbB (1,1), 2.5f }, { pMbB (2,1), 2.5f }, { pMbB (2,2), 8 }, { pMbB (2,3), 100 }, { pMbB (3,3), 70 } } },
            // 1.19.0: more for games
            { "Game: Footsteps Clean",   { { pHP, 70 }, { pG (1), -3.0f }, { pF (1), 300 }, { pG (3), 2.0f }, { pF (3), 2500 }, { pD (3), -30 }, { pCompThresh, -20 }, { pRatio, 3 }, { pAttack, 3 }, { pRelease, 60 }, { pQ (1), 1.2f }, { pQ (3), 0.9f }, { pDT (3), -26 }, { pKnee, 7 }, { pCharacter, 55 }, { pDetMode, 0 }, { pScHP, 90 } } },
            { "Game: Weapon Punch",      { { pG (0), 3.0f }, { pF (0), 80 }, { pG (2), -3.0f }, { pF (2), 400 }, { pG (4), 2.5f }, { pF (4), 3500 }, { pCompThresh, -16 }, { pRatio, 4 }, { pAttack, 15 }, { pRelease, 80 }, { pCharacter, 70 }, { pQ (0), 0.8f }, { pQ (2), 1.2f }, { pQ (4), 0.9f }, { pKnee, 3 }, { pDetMode, 0 }, { pScHP, 80 }, { pTilt, -1.5f }, { pCompMix, 85 }, { pHP, 28 } } },
            { "Game: Creature Body",     { { pG (0), 4.0f }, { pF (0), 120 }, { pG (2), 2.0f }, { pF (2), 600 }, { pG (5), -3.0f }, { pF (5), 9000 }, { pCompThresh, -20 }, { pRatio, 3 }, { pAttack, 25 }, { pRelease, 150 }, { pQ (0), 0.8f }, { pQ (2), 1.1f }, { pQ (5), 0.8f }, { pKnee, 7 }, { pCharacter, 25 }, { pDetMode, 1 }, { pScHP, 80 }, { pTilt, -1.5f }, { pCompMix, 85 }, { pHP, 28 } } },
            { "Game: Radio Chatter",     { { pHP, 400 }, { pLP, 3500 }, { pG (3), 4.0f }, { pF (3), 1800 }, { pCompThresh, -26 }, { pRatio, 6 }, { pAttack, 2 }, { pRelease, 50 }, { pQ (3), 0.9f }, { pKnee, 3 }, { pCharacter, 55 }, { pDetMode, 0 }, { pScHP, 420 } } },
            { "Game: Underwater",        { { pLP, 2000 }, { pG (0), 3.0f }, { pF (0), 150 }, { pG (5), -12.0f }, { pF (5), 2000 }, { pCompThresh, -24 }, { pRatio, 3 }, { pQ (0), 0.8f }, { pQ (5), 0.8f }, { pKnee, 7 }, { pCharacter, 25 }, { pDetMode, 1 }, { pScHP, 60 } } },
            { "Game: Distant Explosion", { { pLP, 2500 }, { pG (0), 3.0f }, { pF (0), 60 }, { pG (2), -2.0f }, { pF (2), 800 }, { pCompThresh, -14 }, { pRatio, 2.5f }, { pAttack, 30 }, { pRelease, 300 }, { pQ (0), 0.8f }, { pQ (2), 1.6f }, { pKnee, 10 }, { pCharacter, 25 }, { pDetMode, 1 }, { pScHP, 80 }, { pTilt, -1.5f }, { pCompMix, 85 }, { pHP, 28 } } },
            { "Game: Magic Air",         { { pHP, 200 }, { pG (5), 5.0f }, { pF (5), 11000 }, { pG (4), 2.0f }, { pF (4), 5000 }, { pCompThresh, -22 }, { pRatio, 2 }, { pQ (4), 0.9f }, { pQ (5), 0.8f }, { pKnee, 10 }, { pCharacter, 25 }, { pDetMode, 1 }, { pScHP, 220 } } },
            { "Game: UI Click Tight",    { { pHP, 150 }, { pG (2), -2.0f }, { pF (2), 500 }, { pG (4), 3.0f }, { pF (4), 4000 }, { pCompThresh, -18 }, { pRatio, 4 }, { pAttack, 1 }, { pRelease, 30 }, { pQ (2), 1.2f }, { pQ (4), 0.9f }, { pKnee, 3 }, { pCharacter, 55 }, { pDetMode, 0 }, { pScHP, 170 } } },
            { "Game: Ambience Loop Tame", { { pHP, 40 }, { pG (2), -2.5f }, { pF (2), 350 }, { pD (2), -40 }, { pG (5), -2.0f }, { pF (5), 8000 }, { pCompThresh, -30 }, { pRatio, 1.6f }, { pAttack, 50 }, { pRelease, 400 }, { pQ (2), 1.2f }, { pDT (2), -26 }, { pQ (5), 0.8f }, { pKnee, 10 }, { pCharacter, 25 }, { pDetMode, 1 }, { pScHP, 60 } } },
            { "Game: Dialogue Bark",     { { pHP, 90 }, { pG (1), -2.5f }, { pF (1), 250 }, { pG (3), 3.0f }, { pF (3), 3000 }, { pCompThresh, -24 }, { pRatio, 4 }, { pAttack, 5 }, { pRelease, 90 }, { pQ (1), 1.2f }, { pQ (3), 0.9f }, { pKnee, 3 }, { pCharacter, 55 }, { pDetMode, 0 }, { pScHP, 110 }, { pTilt, 1 }, { pLP, 19000 } } },
            { "Game: Loud Gets Brighter Hit", { { pGale, 100 }, { pG (4), 0.0f }, { pF (4), 4000 }, { pGaleG0 + 4, 4.0f }, { pG (0), 0.0f }, { pGaleG0 + 0, 2.0f }, { pCalmAt, -40 }, { pGaleAt, -12 }, { pGust, 0.3f } } },
            { "Game: Multiband Impact",  { { pMbMode, 1 }, { pMbB (0, 0), -18 }, { pMbB (0, 1), 4 }, { pMbB (0, 2), 20 }, { pMbB (1, 0), -20 }, { pMbB (1, 1), 3 }, { pMbB (2, 0), -22 }, { pMbB (2, 1), 3 }, { pMbB (2, 2), 2 }, { pHP, 28 }, { pMbB (0,3), 200 }, { pMbB (1,2), 15 }, { pMbB (1,3), 140 }, { pMbB (2,3), 100 }, { pMbB (3,1), 3 }, { pMbB (3,2), 3 }, { pMbB (3,3), 70 } } },
            // 1.23: presets that use the Fix layer (helpers), dynamic nodes, the notch and cut node types, ALL NODES and the surround pairs' Link / Mode
            { "Fix: Boxy Voice",         { { pFixOn, 1 }, { pFixFollow, 85 }, { pFixMode, 0 }, { pHelper0 + 0, 280 }, { pHelper0 + 1, 3 }, { pHelper0 + 2, -5 }, { pHelper0 + 3, 520 }, { pHelper0 + 4, 4 }, { pHelper0 + 5, -4 },
                                           { pHelper0 + 6, 3200 }, { pHelper0 + 7, 5 }, { pHelper0 + 8, -4 }, { pLearnMode, 0 }, { pLearnAmt, 70 }, { pCompThresh, -20 }, { pRatio, 2.5f }, { pKnee, 10 }, { pCharacter, 25 }, { pDetMode, 1 }, { pScHP, 110 }, { pTilt, 1 }, { pHP, 70 }, { pLP, 19000 } } },
            { "Chasing Notch",  { { pTypeBase + 1, tNotch }, { pF (1), 1800 }, { pG (1), -9 }, { pQ (1), 6 }, { pTrk0 + 1, 1 }, { pTrkRange, 60 }, { pTrkSpeed, 65 }, { pLearnFollow, 1 }, { pTypeBase + 0, tLowCut }, { pF (0), 80 } } },
            { "Mid-Side Master Tilt",    { { pAllG, 1.5f }, { pAllD, 20 }, { pAllDT, 3 }, { pTypeBase + 2, tLowShelf }, { pF (2), 120 }, { pG (2), 1.5f }, { pTypeBase + 4, tHighShelf }, { pF (4), 9000 }, { pG (4), 2 },
                                           { pChMode0 + 0, 2 }, { pChMode0 + 3, 3 }, { pChLink0 + 0, 0 }, { pCeiling, -1 }, { pQ (2), 1.1f }, { pQ (4), 0.9f } } },
            { "Surround Pairs, Rears Softer", { { pChLink0 + 3, 0 }, { pChMode0 + 3, 1 }, { pChTrim0 + 3, -3 }, { pChLink0 + 4, 1 }, { pChMode0 + 4, 1 }, { pChTrim0 + 4, -4 }, { pChTrim0 + 2, -6 }, { pF (3), 5000 }, { pG (3), -2 }, { pCompThresh, -22 }, { pRatio, 2 }, { pQ (3), 1.6f }, { pKnee, 10 }, { pCharacter, 25 }, { pDetMode, 1 }, { pScHP, 60 } } },
        });
        return p;
    }

    inline const char* help (int i)
    {
        if (i >= pTypeBase && i < pTypeBase + kNodes) return "What this node is: a bell, a low or high shelf, a notch, or a low cut or high cut (the cuts and the notch have no gain). Click the node on the spectrum to choose.";
        if (i >= pTypeBase + kNodes && i < pExtra0) return "How loud this node's own band has to be (dB) before Loudness starts to move its gain.";
        if (i >= pGaleG0 && i < pGaleG0 + kNodes) return "Loud gain: this node's gain on the LOUD curve, where it goes when the whole sound is loud. The node's own Gain is where it sits when the sound is quiet. The same as its Gain = this node does not move. It is easier to draw: press LOUD over the main graph and drag the node. A notch and the cuts have no gain, so they do not move.";
        if (i < kNodes * 4)
        {
            static const char* const kind[4] = { "The frequency of this node. The first is a low shelf (it lifts or cuts everything below), the last a high shelf, the four between are bells.",
                                                  "How much this node lifts or cuts, in dB.",
                                                  "How narrow a bell is (a higher number is narrower), or how steep a shelf is.",
                                                  "Moves this node's gain with how loud its own band is: negative cuts more the louder the band gets (a de-esser or de-mud), positive lifts it. 0 is a plain EQ node." };
            return kind[i % 4];
        }
        switch (i)
        {
            case pHP:         return "A high-pass filter (12 dB per octave). All the way down is off.";
            case pLP:         return "A low-pass filter (12 dB per octave). All the way up is off.";
            case pEqMode:     return "What the EQ works on: both channels, only the middle (what is in both) or only the sides (what is different).";
            case pCompThresh: return "The level above which the compressor turns the sound down.";
            case pRatio:      return "How hard it turns down: 2 means every 2 dB over the threshold comes out as 1 dB.";
            case pAttack:     return "How fast it clamps down on a loud sound. Slow lets the start of a hit through.";
            case pRelease:    return "How fast it lets go.";
            case pKnee:       return "How gently it starts to compress around the threshold.";
            case pCharacter:  return "0 listens to the input (smooth, modern, exact). 100 listens to its own output (the feedback of an old compressor: it breathes and punches). In between blends them. The Ratio stays what the dial says, except above about 80, where the highest ratios top out (5:1 at 100).";
            case pScHP:       return "The compressor listens with this high-pass on, so low notes do not make it pump.";
            case pCompMix:    return "Dry to compressed: below 100 it is parallel compression.";
            case pMakeup:     return "Gain added after the compressor (on top of Auto Makeup when that is on).";
            case pAuto:       return "Adds back about half of what the compressor takes off on average (it follows the reduction over about a second). Nothing is added while the sound stays under the threshold.";
            case pOrder:      return "Whether the EQ comes before the compressor or after it.";
            case pCompOn:     return "Switch the compressor off.";
            case pCarveMode:  return "Carve ducks the bands another instance of Reckoner is using. Send: this track's spectrum goes out on the channel. Receive: this track gets out of the way of what is sent on the channel.";
            case pCarveSlot:  return "The channel (A to H) that Send and Receive use. Instances on the same computer and with the same letter talk to each other.";
            case pCarveDepth: return "How far a band is turned down, up to 18 dB at 100%. A band is turned down fully once the other track is as loud as this one in it, and less when it is quieter.";
            case pHPRes:      return "Resonance of the high-pass: 0 is the plain, flat filter; up, it rings at its corner like a synth filter (a peak of up to about 17 dB).";
            case pLPRes:      return "Resonance of the low-pass: 0 is the plain, flat filter; up, it rings at its corner.";
            case pLearnMode:  return "Match: ANALYSE a reference sound, then MATCH another sound: Reckoner EQs and compresses it to sound like the reference (the average spectrum and how peaky it is). Fix: Learn places the nodes to even out what is off in the sound you played (cuts the peaks, fills the holes). Copy: it places them to give other sounds that sound's character.";
            case pD (0): case pD (1): case pD (2): case pD (3): case pD (4): case pD (5):
                return "Loudness: how far this node's gain moves with how loud its own band is. Use it for harshness or mud that only comes with the loud parts. 0 is a fixed node. Negative cuts more the louder the band gets; positive lifts more. It moves up to 12 dB at 100, and only above Loud Above.";
            case pDT (0): case pDT (1): case pDT (2): case pDT (3): case pDT (4): case pDT (5):
                return "Loud Above: how loud the node's band has to be (dB) before Loudness starts to move its gain. It has no effect when Loudness is 0.";
            case pAllMode:    return "How the ALL NODES dials act. Add: on top of each node's own setting. Absolute: Q, Loudness and Loud Above are set to the same value on every node (Gain and Freq always add).";
            case pAllF:       return "Moves every node up or down in frequency, in octaves (the same step for all).";
            case pAllG:       return "Adds this many dB to the gain of every bell and shelf that is in use (cuts get deeper or shallower by the same amount). A node left at 0 dB, notches and cuts are not touched.";
            case pAllQ:       return "Makes every node narrower (up) or broader (down). In Absolute mode every node gets this Q (0 is Q 1).";
            case pAllD:       return "Loudness for every node at once: how far each node's gain moves with the loudness of its band. In Absolute mode every node gets this amount.";
            case pAllDT:      return "How loud a band has to be before its node moves, for every node at once. In Absolute mode every node gets -30 dB plus this.";
            case pFixOn:      return "The Fix layer: cuts that LEARN places on its own (Fix mode) for problems that come and go. They work only while a band sticks out. They are not nodes you edit. Off turns them off; the six nodes are untouched.";
            case pFixFollow:  return "Fix layer amount: how deep the Fix layer's own cuts go. 0 leaves only the nodes LEARN placed (the average fix). 100 adds the full cuts, which work only while a band sticks out and let go when it does not.";
            case pFixMode:    return "Live: the Fix layer listens to whatever plays now (works on any take). Timeline: it plays back what it recorded at the same place in the project (REC while the song plays); outside the recording, or with the transport stopped, it works live.";
            case pFixRec:     return "Records the Fix layer's moves against the song position while the transport plays. Turn it on, play the passage, turn it off. A new recording replaces the old one.";
            case pTrk0: case pTrk0 + 1: case pTrk0 + 2: case pTrk0 + 3: case pTrk0 + 4: case pTrk0 + 5:
                return "Stays: the node keeps the frequency, gain and Q you set. Chases: the node hunts for the peak (for a cut) or the dip (for a boost) near its place, and its gain and Q move with it, within Chase Range and at Chase Speed. Use it for a ring or a whistle that changes pitch. The gain you set is the most it does. Bell and Notch nodes only.";
            case pTrkRange:   return "Chase range: how far a chasing node may move from the place you set: how far it searches for a peak or a dip (in octaves), and how far its Q may change. Low stays close to its place; high roams. One setting for every node that chases.";
            case pTrkSpeed:   return "Chase speed: how fast a chasing node moves: low is slow and smooth (about 0.8 s), high is quick (about 40 ms). One setting for every node that chases.";
            case pLearnFollow: return "On: the nodes LEARN places are set to CHASE, so they hunt the peak or dip instead of staying put. You can change each node afterwards with the MOVES key.";
            case pLearnAmt:   return "How much of what LEARN found is applied, live: the node gains and the Fix layer's cuts are scaled by this (100 is the full result, up to 10 dB per node; 0 leaves the nodes flat). Turn it after APPLY to hear less or more of the fix. A node you then change by hand keeps its own value until you press APPLY again.";
            case pOutput:     return "Output level.";
            case pCeiling:    return "Maximum output level (look-ahead limiter).";
            case pChOn0: case pChOn0 + 1: case pChOn0 + 2: case pChOn0 + 3: case pChOn0 + 4: return "Processes this channel pair (EQ, compressor, Carve). Off passes it through untouched. The pairs are L R, C, LFE, Ls Rs and Lsr Rsr.";
            case pChLink0: case pChLink0 + 1: case pChLink0 + 2: case pChLink0 + 3: case pChLink0 + 4: return "Links this pair's compressor to the other linked pairs: they all turn down by the most any of them does, so the room does not lean to one side. A pair that is Off is left out.";
            case pChTrim0: case pChTrim0 + 1: case pChTrim0 + 2: case pChTrim0 + 3: case pChTrim0 + 4: return "This pair's own output level.";
            case pChMode0: case pChMode0 + 1: case pChMode0 + 2: case pChMode0 + 3: case pChMode0 + 4: return "What the EQ works on for this pair: Main follows the EQ On setting on the main page; or Stereo, Mid or Side.";
            case pDetMode:    return "What the compressor measures: Peak (every peak counts: tight, fast) or RMS (the average level over about 10 ms: smoother, like a person hears it).";
            case pTilt:       return "Tilts what the compressor listens to: positive hears the highs louder and the lows quieter (less pumping from bass), negative the opposite.";
            case pListen:     return "Plays what the compressor listens to (after its high-pass and tilt) instead of the sound, to set them by ear. With 3 or 4 Bands each band listens to itself, so this plays the sound that goes in.";
            case pCvAtk:      return "How fast Carve turns a band down when the other track takes it.";
            case pCvRel:      return "How fast Carve lets a band back.";
            case pCvWidth:    return "How narrow each ducked band is: a high Q is a narrow notch, a low Q a broad dip.";
            case pCvRange:    return "Which part of the spectrum Carve may duck: everything, only the lows, the mids or the highs.";
            case pCv2Slot: case pCv3Slot: return "A second (or third) channel to make room for: Carve turns this track down where either track is louder. Off ignores it.";
            case pCv2Depth: case pCv3Depth: return "How far a band is turned down for this channel.";
            case pAnSpeed:    return "How fast the analyzer (and Carve's measurement of this track) follows the sound.";
            case pAnRange:    return "How many decibels the analyzer shows (the window's spectrum only).";
            case pAnSlope:    return "Tilts the analyzer up toward the highs (pink noise looks flat at 3 dB per octave; most music at 4.5). Display only.";
            case pDynAtk:     return "How fast a node with Loudness moves when its band gets loud. One setting for every node.";
            case pDynRel:     return "How fast a node with Loudness comes back. One setting for every node.";
            case pGale:       return "Loud EQ: a second EQ curve for when the sound is loud. The quiet curve is your normal EQ; as the whole sound gets louder, the EQ slides to the loud curve. Use it on sounds that swing between quiet and loud: wind, crowds, engines, long booms. On a steady sound it is just a fixed EQ. 0 is off, 50 goes half-way, 100 goes all the way.";
            case pCalmAt:     return "Quiet level: at this loudness (dB, over about the last third of a second) or quieter, the EQ sits on the quiet curve. AUTO LEVELS sets it for you.";
            case pGaleAt:     return "Loud level: at this loudness (dB) or louder, the EQ sits on the loud curve. Between the two levels it slides from one to the other (it is always at least 3 dB above Quiet Level). AUTO LEVELS sets it for you.";
            case pGust:       return "Glide: how slowly the Loud EQ follows the level, in seconds. Short follows every hit; long ignores single hits and follows the swell of a whole scene.";
            case pMbMode:     return "How many bands the compressor works in. 1 Band is the single compressor on the main page. 3 or 4 Bands split the sound at the crossovers and give every band its own threshold, ratio, attack, release and gain (the COMP page). On the main page Ratio, Attack, Release, Side HP and the detector's Tilt are not used then; Threshold moves every band's threshold together (-18 dB leaves them as they are); Knee, Character, Mix, Makeup and Auto still work.";
            case pMbX0: case pMbX1: case pMbX2: return "A crossover between two bands. They keep their order (1 below 2 below 3).";
            case pMbSolo:     return "Plays one band alone, to set it by ear.";
            default:
                if (i >= pMbBand0 && i < pMbBand0 + 20) { static const char* t[5] = { "Where this band starts to be turned down.", "How hard it is turned down above the threshold.", "How fast it turns down.", "How fast it comes back.", "Raises or lowers the band after the compressor." }; return t[(i - pMbBand0) % 5]; }
                return "";
        }
    }
    // The preset menu's groups, one letter per preset above, in order: '-' at the top (Init), M Music, P Post and mix, G Game and design
    // (SkPresetMenu.h). Add a letter when a preset is added: a string of the wrong length leaves the menu flat.
    inline const char* presetGroups() { return "-MMMPPMMPPMMPGPMMGGGGGPPPMPMMPPPPPPPMMGMPPM" "GGGGGGGGGGGG" "MPPM"; }
}
