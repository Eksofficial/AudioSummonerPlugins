#pragma once

// Prism 4.0's parameters: the controls, the 24 points of the ground, and the 16 echoes' eight lanes. The ground and the lanes are drawn on
// the glass; they are saved, undone and in presets like any other setting, but hidden from the host's automation list (152 of them).
// The engine began as Hailstone's; Prism adds feedback, reversed echoes, wobble, a freeze of the tape and the game Distance.

#include "SkParams.h"
#include "PrismStone.h"
#include <array>
#include <deque>
#include <cstdint>
#include <string>

namespace prm
{
    inline const char* const kSourceNames[2]  = { "Draw", "Drop a Stone" };
    inline const char* const kDivNames[9]     = { "1/8", "1/4", "1/4.", "1/2", "1/2.", "1 Bar", "1.5 Bars", "2 Bars", "4 Bars" };
    inline constexpr double kDivBeats[9]      = { 0.5, 1.0, 1.5, 2.0, 3.0, 4.0, 6.0, 8.0, 16.0 };
    inline const char* const kGridNames[8]    = { "Off", "4", "6", "8", "12", "16", "24", "32" };
    inline constexpr int kGridSteps[8]        = { 0, 4, 6, 8, 12, 16, 24, 32 };
    inline const char* const kSetNames[9]     = { "Any Note", "Chromatic", "Major", "Minor", "Pentatonic", "Whole Tone", "Fifths", "Minor Chord", "Major Chord" };
    inline const char* const kSurfaceNames[6] = { "Bare", "Stone", "Metal", "Wood", "Ice", "Mud" };
    inline const char* const kTriggerNames[2] = { "Every Sound", "On Hits" };
    inline const char* const kTypeNames[3]    = { "Low-pass", "Band-pass", "High-pass" };
    inline const char* const kFeedNames[2]    = { "Last Echo", "All Echoes" };

    enum Param
    {
        pSource, pCount, pLength, pSync, pDiv, pGrid, pTighten, pTone, pRepeat,                       // time
        pPitch, pPitchAmt, pSet, pFilter,                                                             // pitch and filter over all echoes
        pStartX, pStartY, pLaunch, pAngle, pGravity, pBounce, pSize, pHard, pWalls, pSkip,            // the stone
        pSurface, pSurfAmt,
        pShatter, pPieces, pScatter, pShards,                                                         // shatter
        pSpread, pRotate, pDistance,                                                                  // place
        pTrigger, pSens, pHitLen, pHuman, pFreeze,
        pDuck, pMix, pEcho, pOutput, pCeiling,
        pFeedback, pFeed, pFbTone, pReverse, pGrain, pWobble, pWobRate,                               // Prism's own: the loop, backwards, wow
        pHold, pPurge, pDuckAtk, pDuckRel, pGDist,
        pShape, pOldStone,                                                                            // 4.2: the stone's shape; a session from before keeps the old stone
        pGround0,
        pTime0  = pGround0 + kGround,
        pLevel0 = pTime0 + kEchoes, pSemi0 = pLevel0 + kEchoes, pCut0 = pSemi0 + kEchoes, pRes0 = pCut0 + kEchoes,
        pType0  = pRes0 + kEchoes, pAz0 = pType0 + kEchoes, pDist0 = pAz0 + kEchoes,
        kNumParams = pDist0 + kEchoes
    };

    // What the 16 echoes are, as drawn.
    struct Lanes
    {
        float time[kEchoes], level[kEchoes], semi[kEchoes], cut[kEchoes], res[kEchoes], type[kEchoes], az[kEchoes], dist[kEchoes];
        Lanes() { for (int i = 0; i < kEchoes; ++i) { time[i] = 100.0f * (float) (i + 1) / kEchoes; level[i] = 100.0f - 3.0f * (float) i; semi[i] = 0; cut[i] = 18000; res[i] = 20; type[i] = 0; az[i] = 0; dist[i] = 1.0f; } }
        void toParams (std::vector<std::pair<int, float>>& v) const
        {
            for (int i = 0; i < kEchoes; ++i)
            {
                v.push_back ({ pTime0 + i, time[i] }); v.push_back ({ pLevel0 + i, level[i] }); v.push_back ({ pSemi0 + i, semi[i] }); v.push_back ({ pCut0 + i, cut[i] });
                v.push_back ({ pRes0 + i, res[i] }); v.push_back ({ pType0 + i, type[i] }); v.push_back ({ pAz0 + i, az[i] }); v.push_back ({ pDist0 + i, dist[i] });
            }
        }
    };

    //==========================================================================
    // Shapes to start from: when, how loud and where (pitch and filter stay as they are drawn).
    enum Shape { sEven, sBounce, sAccel, sScatter, sSwarm, sRicochet, kShapes };
    inline const char* const kShapeNames[kShapes] = { "Even", "Bounce", "Accelerate", "Scatter", "Swarm", "Ricochet" };

    struct Roll   // a small seeded roll (the same numbers everywhere)
    {
        uint32_t s; explicit Roll (uint32_t seed) : s (seed * 2654435761u ^ 0x9E3779B9u) { if (s == 0) s = 1; for (int i = 0; i < 4; ++i) uni(); }
        double uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s >> 8) * (1.0 / 16777216.0); }
        double bip() { return uni() * 2.0 - 1.0; }
    };

    inline void shapePattern (int shape, uint32_t seed, Lanes& l)
    {
        Roll r (seed + 31u * (uint32_t) shape);
        double t[kEchoes];
        auto normalise = [&] { for (int i = 0; i < kEchoes; ++i) l.time[i] = (float) (100.0 * t[i] / t[kEchoes - 1]); };
        const double side = r.uni() < 0.5 ? -1.0 : 1.0;
        if (shape == sEven)
            for (int i = 0; i < kEchoes; ++i) { t[i] = i + 1; l.level[i] = 100.0f - 3.2f * (float) i; l.az[i] = (float) (side * (i % 2 ? 1 : -1) * (20 + 5 * i)); l.dist[i] = 1.0f + 0.3f * (float) i; }
        else if (shape == sBounce)
        {
            double at = 0, gap = 1.0, k = 0.78 + 0.05 * r.uni();
            for (int i = 0; i < kEchoes; ++i) { at += gap; gap *= k; t[i] = at; l.level[i] = (float) (100.0 - 4.4 * i); l.az[i] = (float) (side * (-75.0 + 150.0 * at * (1.0 - k))); l.dist[i] = 1.0f + 0.15f * (float) i; }
        }
        else if (shape == sAccel)
        {
            double at = 0, gap = 1.0;
            for (int i = 0; i < kEchoes; ++i) { at += gap; gap *= 0.72; t[i] = at; l.level[i] = (float) (66.0 + 34.0 * i / 15.0); l.az[i] = (float) (side * 100.0 * std::cos (i * 0.9) * (1.0 - i / 15.0)); l.dist[i] = (float) (9.0 - 8.0 * i / 15.0); }
        }
        else if (shape == sScatter)
        {
            for (auto& x : t) x = 0.03 + std::pow (r.uni(), 1.35);
            std::sort (t, t + kEchoes);
            for (int i = 0; i < kEchoes; ++i) { l.level[i] = (float) (100.0 - 34.0 * t[i] / t[15] - 22.0 * r.uni()); l.az[i] = (float) (r.bip() * 130.0); l.dist[i] = (float) (1.0 + 7.0 * r.uni() * r.uni()); }
        }
        else if (shape == sSwarm)
        {
            for (int i = 0; i < kEchoes; ++i) t[i] = 0.05 + (i % 3) * 0.34 + 0.16 * r.uni();   // three knots of five
            std::sort (t, t + kEchoes);
            for (int i = 0; i < kEchoes; ++i) { l.level[i] = (float) (78.0 + 22.0 * r.uni() - 1.2 * i); l.az[i] = (float) (side * (-150.0 + 20.0 * i) + 25.0 * r.bip()); l.dist[i] = (float) (1.0 + 2.5 * r.uni()); }
        }
        else
        {
            double at = 0, gap = 0.10;   // a few quick strikes close by, then longer and farther
            for (int i = 0; i < kEchoes; ++i) { at += gap * (0.7 + 0.6 * r.uni()); gap *= i < 4 ? 1.0 : 1.22; t[i] = at; l.level[i] = (float) (100.0 - 3.6 * i - 6.0 * r.uni()); l.az[i] = (float) (side * (i % 2 ? 1 : -1) * (95.0 - 40.0 * r.uni())); l.dist[i] = (float) (1.0 + 0.09 * i * i); }
        }
        normalise();
        for (int i = 0; i < kEchoes; ++i) { l.time[i] = std::max (0.2f, l.time[i]); l.level[i] = std::max (8.0f, std::min (100.0f, l.level[i])); }
    }

    // Shapes for one lane: 0 flat, 1 rising, 2 falling, 3 there and back, 4 random (each 0..1 for echo i)
    inline const char* const kCurveNames[5] = { "Flat", "Rise", "Fall", "Arch", "Random" };
    inline double curveAt (int curve, int i, Roll& r)
    {
        const double u = i / (double) (kEchoes - 1);
        return curve == 0 ? 0.5 : curve == 1 ? u : curve == 2 ? 1.0 - u : curve == 3 ? std::sin (u * 3.14159265) : r.uni();
    }

    // Grounds to start from
    enum Ground { gFlat, gSlope, gSteps, gPit, gHills, gCanyon, gRubble, kGrounds };
    inline const char* const kGroundNames[kGrounds] = { "Flat", "Slope", "Steps", "Pit", "Hills", "Canyon", "Rubble" };
    inline void shapeGround (int which, uint32_t seed, float* g)
    {
        Roll r (seed + 977u * (uint32_t) which);
        const double a = r.uni(), b = r.uni();
        for (int i = 0; i < kGround; ++i)
        {
            const double u = i / (double) (kGround - 1); double v = 0.08;
            if (which == gSlope) v = 0.85 - 0.8 * u;
            else if (which == gSteps) v = 0.9 - 0.17 * (i / 4);
            else if (which == gPit) v = std::min (0.75, 0.05 + std::pow (std::abs (u - 0.5) * 2.0, 2.4) * 0.95);
            else if (which == gHills) v = 0.3 + 0.24 * std::sin (u * 11.0 + a * 6.28) + 0.1 * std::sin (u * 23.0 + b * 6.28);
            else if (which == gCanyon) v = u < 0.2 || u > 0.8 ? 0.85 : (u < 0.28 || u > 0.72 ? 0.4 : 0.06);
            else if (which == gRubble) v = 0.05 + 0.4 * r.uni();
            g[i] = (float) (100.0 * std::max (0.0, std::min (1.0, v)));
        }
    }

    //==========================================================================
    inline const sk::ParamInfo* params()
    {
        static const std::array<sk::ParamInfo, kNumParams> table = []
        {
            static std::deque<std::string> names;   // (never moves what it holds)
            auto keep = [] (std::string s) { names.push_back (std::move (s)); return names.back().c_str(); };
            std::array<sk::ParamInfo, kNumParams> t {};
            t[pSource]   = sk::choice ("source", "Times From", kSourceNames, 0);
            t[pCount]    = sk::cont ("echoes", "Echoes", 1, 16, 1, 16, 0, "");
            t[pLength]   = sk::cont ("length", "Length", 30, 6000, 1, 1400, 0, "ms", 900);
            t[pSync]     = sk::toggle ("sync", "Tempo Sync", false);
            t[pDiv]      = sk::choice ("division", "Synced Length", kDivNames, 5);
            t[pGrid]     = sk::choice ("grid", "Grid", kGridNames, 0);
            t[pTighten]  = sk::cont ("tighten", "Tighten", 0, 100, 0.1f, 0, 0, "%");
            t[pTone]     = sk::cont ("tone", "Tone", 40, 1000, 0.1f, 110, 1, "Hz", 180);
            t[pRepeat]   = sk::cont ("repeat", "Repeat", 0, 75, 0.1f, 0, 0, "%");
            t[pPitch]    = sk::cont ("pitch", "Pitch", -24, 24, 0.01f, 0, 1, "st");
            t[pPitchAmt] = sk::cont ("pitchamt", "Pitch Range", -200, 200, 1, 100, 0, "%");
            t[pSet]      = sk::choice ("pitchset", "Pitch Set", kSetNames, 0);
            t[pFilter]   = sk::cont ("filter", "Filter Shift", -5, 5, 0.01f, 0, 1, "oct");
            t[pStartX]   = sk::cont ("startx", "Drop From", 0, 100, 0.1f, 12, 0, "%");
            t[pStartY]   = sk::cont ("starty", "Height", 0, 100, 0.1f, 90, 0, "%");
            t[pLaunch]   = sk::cont ("launch", "Launch", 0, 12, 0.01f, 1.6f, 1, "m/s", 3);
            t[pAngle]    = sk::cont ("angle", "Launch Angle", -180, 180, 1, 0, 0, "deg");
            t[pGravity]  = sk::cont ("gravity", "Gravity", 0.1f, 6, 0.01f, 1, 2, "g", 1);
            t[pBounce]   = sk::cont ("bounce", "Bounce", 0, 96, 0.1f, 78, 0, "%");
            t[pSize]     = sk::cont ("size", "Stone Size", 0, 100, 0.1f, 35, 0, "%");
            t[pHard]     = sk::cont ("hard", "Hardness", 0, 100, 0.1f, 100, 0, "%");
            t[pWalls]    = sk::toggle ("walls", "Walls", true);
            t[pSkip]     = sk::toggle ("skipfall", "Skip The Fall", true);
            t[pSurface]  = sk::choice ("surface", "Surface", kSurfaceNames, 0);
            t[pSurfAmt]  = sk::cont ("surfamt", "Ring", 0, 100, 0.1f, 60, 0, "%");
            t[pShatter]  = sk::cont ("shatter", "Shatter", 0, 100, 0.1f, 0, 0, "%");
            t[pPieces]   = sk::cont ("pieces", "Pieces", 1, 8, 1, 4, 0, "");
            t[pScatter]  = sk::cont ("scatter", "Scatter", 10, 600, 1, 140, 0, "ms", 120);
            t[pShards]   = sk::cont ("shards", "Shard Pitch", 0, 24, 0.1f, 10, 1, "st");
            t[pSpread]   = sk::cont ("spread", "Spread", 0, 200, 0.1f, 100, 0, "%");
            t[pRotate]   = sk::cont ("rotate", "Rotate", -180, 180, 1, 0, 0, "deg");
            t[pDistance] = sk::cont ("distance", "Radius", 0, 300, 1, 100, 0, "%", 100);
            t[pTrigger]  = sk::choice ("trigger", "Echo", kTriggerNames, 0);
            t[pSens]     = sk::cont ("sens", "Sensitivity", 0, 100, 1, 60, 0, "%");
            t[pHitLen]   = sk::cont ("hitlen", "Hit Length", 10, 2000, 1, 250, 0, "ms", 200);
            t[pHuman]    = sk::cont ("human", "Humanise", 0, 100, 0.1f, 0, 0, "%");
            t[pFreeze]   = sk::toggle ("lockvar", "Lock Variation", false);
            t[pDuck]     = sk::cont ("duck", "Duck", 0, 24, 0.1f, 0, 1, "dB");
            t[pMix]      = sk::cont ("mix", "Mix", 0, 100, 0.1f, 50, 0, "%");
            t[pEcho]     = sk::cont ("echo", "Echo Level", -24, 18, 0.1f, 0, 1, "dB");
            t[pOutput]   = sk::cont ("output", "Output", -24, 12, 0.1f, 0, 1, "dB");
            t[pCeiling]  = sk::cont ("ceiling", "Ceiling", -12, 0, 0.1f, -1, 1, "dB");
            t[pFeedback] = sk::cont ("feedback", "Feedback", 0, 95, 0.1f, 0, 0, "%");
            t[pFeed]     = sk::choice ("feed", "Feedback From", kFeedNames, 0);
            t[pFbTone]   = sk::cont ("fbtone", "Feedback Tone", 500, 18000, 1, 9000, 0, "Hz", 4000);
            t[pReverse]  = sk::cont ("reverse", "Reverse", 0, 100, 1, 0, 0, "%");
            t[pGrain]    = sk::cont ("grain", "Grain", 20, 500, 1, 150, 0, "ms", 150);
            t[pWobble]   = sk::cont ("wobble", "Wobble", 0, 100, 1, 0, 0, "%");
            t[pWobRate]  = sk::cont ("wobrate", "Wobble Rate", 0.25f, 4.0f, 0.01f, 1.0f, 2, "x", 1.0f);
            t[pHold]     = sk::toggle ("freeze", "Freeze", false);
            t[pPurge]    = sk::toggle ("purge", "Purge", false);
            t[pDuckAtk]  = sk::cont ("duckatk", "Duck Attack", 1, 500, 1, 4, 0, "ms", 30);
            t[pDuckRel]  = sk::cont ("duckrel", "Duck Release", 5, 2000, 1, 160, 0, "ms", 200);
            t[pGDist]    = sk::cont ("gdist", "Distance", 0, 100, 1, 0, 0, "%");
            t[pShape]    = sk::cont ("shape", "Stone Shape", 0, 100, 1, 30, 0, "%");
            t[pOldStone] = sk::toggle ("oldstone", "Old Stone", false); t[pOldStone].automatable = false;
            float g[kGround]; shapeGround (gHills, 1, g);
            for (int i = 0; i < kGround; ++i) { t[(size_t) (pGround0 + i)] = sk::cont (keep ("ground" + std::to_string (i + 1)), keep ("Ground " + std::to_string (i + 1)), 0, 100, 0.01f, g[i], 0, "%"); }
            Lanes l; shapePattern (sBounce, 1, l);
            for (int i = 0; i < kEchoes; ++i)
            {
                const auto n = std::to_string (i + 1); const size_t k = (size_t) i;
                t[pTime0 + k]  = sk::cont (keep ("time" + n), keep ("Time " + n), 0, 100, 0.001f, l.time[i], 1, "%");
                t[pLevel0 + k] = sk::cont (keep ("level" + n), keep ("Level " + n), 0, 100, 0.01f, l.level[i], 0, "%");
                t[pSemi0 + k]  = sk::cont (keep ("semi" + n), keep ("Pitch " + n), -24, 24, 0.01f, 0, 1, "st");
                t[pCut0 + k]   = sk::cont (keep ("cut" + n), keep ("Cutoff " + n), 60, 18000, 0.1f, 18000, 0, "Hz", 1100);
                t[pRes0 + k]   = sk::cont (keep ("res" + n), keep ("Resonance " + n), 0, 100, 0.1f, 20, 0, "%");
                t[pType0 + k]  = sk::choice (keep ("type" + n), keep ("Filter " + n), kTypeNames, 0);
                t[pAz0 + k]    = sk::cont (keep ("az" + n), keep ("Angle " + n), -180, 180, 0.1f, l.az[i], 0, "deg");
                t[pDist0 + k]  = sk::cont (keep ("dist" + n), keep ("Echo Distance " + n), 0.5f, 40, 0.01f, l.dist[i], 1, "m", 5);
            }
            for (int i = pGround0; i < kNumParams; ++i) t[(size_t) i].automatable = false;
            return t;
        }();
        return table.data();
    }



}
