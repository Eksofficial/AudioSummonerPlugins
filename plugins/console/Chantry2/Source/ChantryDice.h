#pragma once

// Chantry 2's dice (plain C++). Roll: new effects in every place that is not locked. Nudge: the same effects, their dials moved a little, for
// variations of one sound. The same number and the same starting settings always give the same result. Intensity, Duck, Key, Scale, Output,
// Ceiling and Distance are never touched.

#include "ChantryParams.h"
#include "SkDsp.h"
#include <algorithm>
#include <cmath>

namespace chy
{
    namespace dice
    {
        // a dial's travel, 0..1, with its skew (as the window's knobs move)
        inline double skew (const sk::ParamInfo& p) { return p.skewCentre > 0.0f ? std::log (0.5) / std::log ((p.skewCentre - p.lo) / (double) (p.hi - p.lo)) : 1.0; }
        inline double toTravel (const sk::ParamInfo& p, double v) { return std::pow (sk::clampd ((v - p.lo) / (p.hi - p.lo), 0.0, 1.0), skew (p)); }
        inline float fromTravel (const sk::ParamInfo& p, double t)
        {
            const double v = p.lo + (p.hi - p.lo) * std::pow (sk::clampd (t, 0.0, 1.0), 1.0 / skew (p));
            return (float) sk::clampd (p.lo + std::round ((v - p.lo) / p.step) * p.step, p.lo, p.hi);
        }
        inline int fxAt (const float* v, int place) { const int f = (int) std::lround (v[pPlace0 + place]) - 1; return f >= 0 && f < kNumFx ? f : -1; }
        inline sk::Rng start (unsigned int seed, unsigned int salt) { sk::Rng r; r.seed (seed * 2654435761u + salt); for (int i = 0; i < 4; ++i) r.uni(); return r; }
        inline int below (sk::Rng& r, int n) { return std::min (n - 1, (int) (r.uni() * n)); }
    }

    inline void roll (unsigned int seed, const float* cur, float* out)
    {
        using namespace dice;
        for (int i = 0; i < kNumParams; ++i) out[i] = cur[i];
        auto r = start (seed, 0xC4A2u);
        bool used[kNumFx] = {}; int open[kPlaces], n = 0;
        for (int k = 0; k < kPlaces; ++k) { if (cur[pLock0 + k] > 0.5f) { if (fxAt (cur, k) >= 0) used[fxAt (cur, k)] = true; } else open[n++] = k; }
        if (n == 0) return;
        // colour first, then time, then space; now and then out of order
        static const int rank[kNumFx] = { 9, 8, 6, 4, 5, 1, 7, 3, 2, 2 };
        int pick[kPlaces], np = 0; const int want = std::max (1, n - (r.uni() < 0.35 ? 1 : 0));
        bool space = used[fReverb] || used[fShimmer];
        for (int guard = 0; np < want && guard < 200; ++guard)
        {
            const int f = below (r, kNumFx);
            if (used[f] || ((f == fReverb || f == fShimmer) && space && r.uni() < 0.85)) continue;
            used[f] = true; if (f == fReverb || f == fShimmer) space = true;
            pick[np++] = f;
        }
        std::sort (pick, pick + np, [] (int a, int b) { return rank[a] != rank[b] ? rank[a] < rank[b] : a < b; });
        if (np > 1 && r.uni() < 0.25) { const int i = below (r, np - 1); std::swap (pick[i], pick[i + 1]); }
        const int lead = below (r, np);
        for (int j = 0; j < n; ++j)
        {
            const int k = open[j];
            if (j >= np) { out[pPlace0 + k] = 0.0f; out[pOn0 + k] = 1.0f; continue; }
            const int f = pick[j]; out[pPlace0 + k] = (float) (f + 1); out[pOn0 + k] = 1.0f;
            const auto* P = params();
            out[fxParam (f, oAmount)] = (float) std::round (j == lead ? 58.0 + 32.0 * r.uni() : 28.0 + 35.0 * r.uni());
            for (int o : { oA, oB })
            {
                const auto& p = P[fxParam (f, o)];
                double lo = 0.2, hi = 0.8;
                if (f == fStutter && o == oB) { out[fxParam (f, o)] = r.uni() < 0.6 ? 0.0f : (float) (below (r, 2) ? 1 : -1) * (float) (below (r, 2) ? 5 : 2); continue; }
                if (f == fGrains && o == oB)  { static const float st[6] = { 0, 0, 0, -12, 7, 12 }; out[fxParam (f, o)] = st[below (r, 6)]; continue; }
                if (f == fChoir && o == oB)   { out[fxParam (f, o)] = r.uni() < 0.55 ? 0.0f : (float) (30 + below (r, 60)); continue; }
                if (f == fSweep && o == oB)   { out[fxParam (f, o)] = (float) ((r.uni() < 0.3 ? -1 : 1) * (45 + below (r, 45))); continue; }
                if (f == fFilter && o == oB)  { out[fxParam (f, o)] = r.uni() < 0.6 ? 0.0f : (float) (1 + below (r, 2)); continue; }
                out[fxParam (f, o)] = p.kind == 2 ? (float) below (r, p.numChoices) : fromTravel (p, lo + (hi - lo) * r.uni());
            }
            const int mv = r.uni() < 0.55 ? mStill : 1 + below (r, 3);
            out[fxParam (f, oMove)] = (float) (mv == mAnswers && j == 0 ? mFollows : mv); out[fxParam (f, oMoveAmt)] = (float) (30 + below (r, 50));
        }
    }

    inline void nudge (unsigned int seed, const float* cur, float* out)
    {
        using namespace dice;
        for (int i = 0; i < kNumParams; ++i) out[i] = cur[i];
        auto r = start (seed, 0x9D1Eu); const auto* P = params();
        for (int k = 0; k < kPlaces; ++k)
        {
            const int f = fxAt (cur, k);
            if (f < 0 || cur[pLock0 + k] > 0.5f) continue;
            const double a = cur[fxParam (f, oAmount)];
            if (a > 0.0) out[fxParam (f, oAmount)] = (float) sk::clampd (std::round (a + 10.0 * r.bip()), 5.0, 100.0);
            for (int o : { oA, oB })
            {
                const int i = fxParam (f, o); const double x = r.bip();
                if (P[i].kind == 2) { if (o == oA && std::abs (x) > 0.75) out[i] = (float) sk::clampd (cur[i] + (x > 0 ? 1 : -1), 0.0, P[i].hi); }
                else if ((f == fStutter || f == fGrains) && o == oB) { if (cur[i] != 0.0f && std::abs (x) > 0.7) out[i] = (float) sk::clampd (cur[i] + (x > 0 ? 1 : -1), P[i].lo, P[i].hi); }
                else if (! (f == fChoir && o == oB && cur[i] == 0.0f)) out[i] = fromTravel (P[i], toTravel (P[i], cur[i]) + 0.09 * x);
            }
            const int m = fxParam (f, oMoveAmt); if (cur[fxParam (f, oMove)] > 0.5f) out[m] = (float) sk::clampd (std::round (cur[m] + 12.0 * r.bip()), 0.0, 100.0);
        }
    }
}
