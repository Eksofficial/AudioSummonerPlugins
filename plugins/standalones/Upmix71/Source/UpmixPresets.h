#pragma once
// Upmix71's presets (2.0.0): every preset sets all three modes, so any preset works in Upmix, Ambience Bed and Canopy and choosing one
// keeps the mode you are in. A preset is designed in one mode (the native values, in the old linear percentages, which is what the sound is;
// the processor turns the level dials into dial positions with UpmixLaw.h) and the other two modes get a matching setting worked out from it:
//   Upmix -> Bed:     Side / Rear become the bed's side / rear level, Width its decorrelation (50 + Width / 2, to 100 %); drift, rate and dark at their defaults.
//   Upmix -> Canopy:  Centre and Front as they are, Surround = 1.6 x the mean of Side and Rear, Depth from the rear's share of Side + Rear,
//                     Decorr from Width, Room = 0.4 x Surround, Bass = LFE / 1.4 (Canopy's own x1.4); the rest at Canopy's defaults.
//   Canopy -> Upmix:  the same maps run backwards (the rears take 20 to 80 % of Side + Rear, so no preset sends everything to one pair); Bed -> Upmix: Side / Rear from the bed's levels, Width from its decorrelation.
// Centre, Front, LFE, Ceiling, Master and Mono are shared by Upmix and Bed. The derived values are first guesses, not heard.
#include "CanopyParams.h"
#include <algorithm>
#include <cmath>

namespace upp
{
    constexpr int kNumUpmix = 15, kNumBed = 4, kNumCanopy = 12, kNum = kNumUpmix + kNumBed + kNumCanopy;
    constexpr int kFirstBed = kNumUpmix, kFirstCanopy = kNumUpmix + kNumBed;

    // up: center, side, rear, lfe, width, front, ceiling, master, mono.  bed: side level, side width, rear level, rear width, drift %, drift Hz, dark %, seed
    inline constexpr float kUpRows[kFirstCanopy][9] =
    {
        {  0.0f,  0.0f,  0.0f,  0.0f, 100.0f, 100.0f,  0.0f,  0.0f, 0.0f },
        { 50.0f, 40.0f, 25.0f, 30.0f, 100.0f, 100.0f, -1.0f,  0.0f, 0.0f },
        { 35.0f, 85.0f, 65.0f, 35.0f, 140.0f,  90.0f, -1.0f,  0.0f, 0.0f },
        { 90.0f, 30.0f, 15.0f, 20.0f,  90.0f,  85.0f, -1.0f,  0.0f, 0.0f },
        { 70.0f, 70.0f, 55.0f, 40.0f, 100.0f,  80.0f, -1.0f, -1.0f, 1.0f },
        { 40.0f, 70.0f, 55.0f, 35.0f, 120.0f,  95.0f, -1.0f,  0.0f, 0.0f },
        { 25.0f, 90.0f, 70.0f, 30.0f, 150.0f,  95.0f, -1.0f,  0.0f, 0.0f },
        { 30.0f,110.0f,100.0f, 25.0f, 170.0f,  85.0f, -1.0f, -1.0f, 0.0f },
        { 20.0f,120.0f,120.0f, 40.0f, 180.0f,  80.0f, -1.0f, -1.5f, 0.0f },
        {100.0f, 20.0f,  0.0f, 10.0f,  80.0f,  70.0f, -1.0f,  0.0f, 0.0f },
        { 55.0f, 90.0f, 80.0f, 80.0f, 140.0f, 100.0f, -1.0f, -1.0f, 0.0f },
        { 30.0f, 35.0f, 20.0f, 20.0f, 100.0f, 100.0f, -1.0f,  0.0f, 0.0f },
        { 60.0f, 25.0f, 10.0f, 35.0f,  90.0f, 110.0f, -1.0f,  0.0f, 0.0f },
        { 50.0f,120.0f,110.0f, 30.0f, 150.0f,  70.0f, -1.0f, -1.5f, 1.0f },
        { 45.0f, 50.0f, 35.0f,100.0f, 110.0f, 100.0f, -1.0f, -1.0f, 0.0f },
        // the Ambience Bed presets' shared columns (their side, rear and width come from kBedRows)
        {  5.0f,  0.0f,  0.0f,  0.0f, 100.0f,  80.0f, -1.0f, -1.5f, 0.0f },
        { 10.0f,  0.0f,  0.0f,  0.0f, 100.0f,  70.0f, -1.0f, -1.0f, 0.0f },
        { 15.0f,  0.0f,  0.0f,  0.0f, 100.0f,  85.0f, -1.0f, -1.5f, 0.0f },
        {  0.0f,  0.0f,  0.0f, 15.0f, 100.0f,  60.0f, -1.0f, -2.0f, 0.0f },
    };
    inline constexpr float kBedRows[kNumBed][8] =
    {
        {  90.0f, 100.0f,  90.0f, 100.0f, 20.0f, 0.08f, 30.0f,  3.0f },   // Rain
        {  95.0f, 100.0f,  85.0f, 100.0f, 70.0f, 0.05f, 55.0f,  7.0f },   // Forest Wind
        { 110.0f,  90.0f, 100.0f, 100.0f, 40.0f, 0.12f, 60.0f, 11.0f },   // Crowd
        { 120.0f, 100.0f, 130.0f, 100.0f, 25.0f, 0.03f, 85.0f,  5.0f },   // Cave
    };

    struct Full { float up[9]; float bed[8]; float cny[cny::kNumParams]; };

    inline float cl (float v, float lo, float hi) { return std::min (hi, std::max (lo, v)); }

    inline void bedFromUp (const float* u, float* b)
    {
        b[0] = std::round (cl (u[1], 0.0f, 200.0f));
        b[1] = std::round (cl (50.0f + 0.5f * u[4], 0.0f, 100.0f));
        b[2] = std::round (cl (u[2], 0.0f, 200.0f));
        b[3] = b[1];
        // 2.5.0: drift, rate and dark follow the preset (they were fixed at 30 %, 0.08 Hz and 50 %; the seed stays 1, other seeds peak higher on loud noise): wider, rear-heavy presets drift and darken more
        // 2.7.0: the bed's own character follows the preset more (it moved less than 0.15 of its range for several presets): drift 8 to 60 % (more for wide, loud surrounds),
        // rate 0.03 to 0.2 Hz (wider is livelier), dark 25 to 90 % (the more the rears carry, the darker the bed)
        b[4] = std::round (cl (8.0f + 0.3f * std::max (u[1], u[2]) + 0.1f * u[4], 8.0f, 60.0f));
        b[5] = std::round (cl (0.03f + 0.0007f * u[4] + 0.0004f * std::max (u[1], u[2]), 0.03f, 0.2f) * 100.0f) / 100.0f;
        b[6] = std::round (cl (25.0f + 0.35f * u[2] + 0.1f * u[1], 25.0f, 90.0f));
        b[7] = 1.0f;
    }
    inline void cnyFromUp (const float* u, float* c)
    {
        for (int i = 0; i < cny::kNumParams; ++i) c[i] = cny::kParams[i].def;
        const float avg = 0.5f * (u[1] + u[2]);
        c[cny::pCentre]   = std::round (cl (u[0], 0.0f, 100.0f));
        c[cny::pFront]    = std::round (cl (u[5], 0.0f, 200.0f));
        c[cny::pSurround] = std::round (cl (avg * 1.6f, 0.0f, 200.0f));
        c[cny::pDepth]    = std::round (cl (30.0f + 60.0f * u[2] / std::max (u[1] + u[2], 1.0f), 0.0f, 100.0f));
        c[cny::pDecorr]   = std::round (cl (30.0f + 0.35f * u[4], 0.0f, 100.0f));
        c[cny::pRoom]     = std::round (cl (0.4f * c[cny::pSurround], 0.0f, 100.0f));
        c[cny::pBass]     = std::round (cl (u[3] / 1.4f, 0.0f, 100.0f));
        // 2.5.0: the other Canopy dials follow the preset too (they sat at Canopy's defaults)
        c[cny::pCross]    = std::round (cl (70.0f + 0.2f * u[3], 40.0f, 140.0f));
        c[cny::pSurHp]    = std::round (cl (190.0f - 0.6f * c[cny::pSurround], 60.0f, 400.0f));
        c[cny::pRearDark] = std::round (cl (35.0f + 0.3f * c[cny::pDepth], 0.0f, 100.0f));
        c[cny::pRoomSize] = std::round (cl (30.0f + 0.6f * c[cny::pRoom], 0.0f, 100.0f));
        c[cny::pRoomDecay] = std::round (cl (0.7f + 0.03f * c[cny::pRoom], 0.3f, 4.0f) * 100.0f) / 100.0f;
        c[cny::pMovement] = std::round (cl (8.0f + 0.15f * c[cny::pSurround], 0.0f, 100.0f));
        // 2.7.0: Punch (the surrounds duck on hits) follows the front-heavy presets up and the ambience-heavy ones down
        c[cny::pPunch]    = std::round (cl (78.0f - 0.28f * avg + 0.12f * u[0], 20.0f, 85.0f));
    }
    inline void upFromCny (const float* c, float* u)
    {
        const float avg = c[cny::pSurround] / 1.6f, share = 0.2f + 0.6f * cl ((c[cny::pDepth] - 30.0f) / 60.0f, 0.0f, 1.0f);   // (never all in one pair)
        u[0] = c[cny::pCentre];
        u[1] = std::round (cl (2.0f * avg * (1.0f - share), 0.0f, 130.0f));   // (130: the most any preset made by hand puts in a surround pair)
        u[2] = std::round (cl (2.0f * avg * share, 0.0f, 130.0f));
        u[3] = std::round (cl (c[cny::pBass] * 1.4f, 0.0f, 100.0f));
        u[4] = std::round (cl ((c[cny::pDecorr] - 30.0f) / 0.35f, 0.0f, 200.0f));
        u[5] = c[cny::pFront];
        u[6] = -1.0f; u[7] = 0.0f; u[8] = 0.0f;
    }

    inline Full make (int index)
    {
        Full f {};
        index = std::max (0, std::min (kNum - 1, index));
        if (index < kNumUpmix)
        {
            for (int i = 0; i < 9; ++i) f.up[i] = kUpRows[index][i];
            bedFromUp (f.up, f.bed); cnyFromUp (f.up, f.cny);
        }
        else if (index < kFirstCanopy)
        {
            for (int i = 0; i < 9; ++i) f.up[i] = kUpRows[index][i];
            for (int i = 0; i < 8; ++i) f.bed[i] = kBedRows[index - kFirstBed][i];
            f.up[1] = f.bed[0]; f.up[2] = f.bed[2]; f.up[4] = std::round (cl ((f.bed[1] - 50.0f) * 2.0f, 0.0f, 200.0f));
            cnyFromUp (f.up, f.cny);
        }
        else
        {
            for (int i = 0; i < cny::kNumParams; ++i) f.cny[i] = cny::kParams[i].def;
            for (const auto& kv : cny::presets()[(size_t) (index - kFirstCanopy)].values) f.cny[kv.first] = kv.second;
            upFromCny (f.cny, f.up); bedFromUp (f.up, f.bed);
        }
        return f;
    }
}
