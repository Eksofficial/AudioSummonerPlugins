#pragma once

// Divination: a seed builds a Ritual.
//   divine (seed, current, out): both arrays hold kNumParams plain parameter values. 'out' gets 'current' with the
//   Ritual's parameters replaced (slots, lanes, Invocation controls inside musical ranges, Bindings, Sigil targets /
//   depths / shapes, macros, pad); the master row, Mix / Output / Ceiling, tempo and Sync To Host are left as they are.
//   The same seed always gives the same 'out'. Never returns an empty ring.
//
//   4..9 Invocations over the 12 places (at least two of the four disciplines, balanced), 0..3 in the lane,
//   continuous controls inside 15..85 % of their range (Mix 25..80 %, Void Hold < 70 %, Echo Lifespan < 80 %,
//   Decay Drive < 70 %), Bindings on at about 75 %, 3..6 Sigils with one or two targets on present Invocations.

#include "ConfluxParams.h"
#include "SkDsp.h"
#include <cmath>
#include <cstdint>
#include <cstring>

namespace cfx
{
    namespace divdetail
    {
        inline int disciplineOf (int inv)
        {
            for (int d = 0; d < 4; ++d) if (std::strcmp (kInvDisc[inv], kDisciplines[d]) == 0) return d;
            return 0;
        }
        inline float snap (int p, double v)
        {
            const auto& I = kParams[p];
            double x = sk::clampd (v, I.lo, I.hi);
            if (I.step > 0.0f) x = I.lo + std::round ((x - I.lo) / I.step) * I.step;
            return (float) sk::clampd (x, I.lo, I.hi);
        }
        inline int below (sk::Rng& r, int n) { return n <= 1 ? 0 : std::min (n - 1, (int) (r.uni() * n)); }
        inline bool isSync (int p) { return p == pEcSync || p == pDsSync || p == pPhSync || p == pRdSync || p == pSlSync || p == pOrSync || p == pTrSync; }
        inline int syncChoice (sk::Rng& r)
        {
            static const int s[3] = { 3, 4, 11 };                     // 1/4, 1/8, 1/8.
            return r.uni() < 0.5 ? 0 : s[below (r, 3)];
        }
        inline uint32_t mask16 (sk::Rng& r, double density)
        {
            uint32_t m = 0;
            for (int i = 0; i < 16; ++i) if (r.uni() < density) m |= 1u << i;
            return m;
        }
        // a continuous control's musical range, as 0..1 of the parameter's range
        inline void rangeOf (int inv, int p, double& a, double& b)
        {
            a = 0.15; b = 0.85;
            if (p == mixParam (inv)) { a = 0.25; b = 0.80; }
            switch (p)
            {
                case pVdHold:     b = 0.65; break;
                case pEcLife:     b = 0.75; break;
                case pCoDrive:    b = 0.65; break;
                case pHtSpeed:    a = 0.75; b = 1.0; break;           // 50..100 %: forward, mostly near speed
                case pClTune:     a = 0.28; b = 0.66; break;          // about C2..C5
                case pGtThresh:   a = 0.10; b = 0.45; break;          // -54..-33 dB: it opens on the sound
                case pGtRange:    a = 0.30; b = 0.80; break;
                case pSlStretch:  a = 0.05; b = 0.40; break;          // about 0.6 .. 3.4 x
                case pAeRise:     b = 0.70; break;
                case pRsRing:     b = 0.75; break;
                case pDsFeedback: a = 0.30; b = 0.75; break;
                default: break;
            }
        }
        // targets the Sigils / macros / pad may get: continuous controls of present Invocations, never the dangerous ones
        inline bool goodTarget (int idx, const bool* present)
        {
            const int p = kTargetParam[idx];
            if (kParams[p].kind != 0) return false;
            if (p == pVdHold || p == pEcLife || p == pCoDrive || p == pGtLook || p == pAeRise || p == pRsRing) return false;
            const int inv = targetInv (idx);
            return inv >= 0 && present[inv];
        }
        inline int pickTarget (sk::Rng& r, const bool* present)
        {
            int cand[kNumTargets], n = 0;
            for (int i = 0; i < kNumTargets; ++i) if (goodTarget (i, present)) cand[n++] = i;
            return n > 0 ? cand[below (r, n)] + 1 : 0;
        }
        inline double signedDepth (sk::Rng& r, double lo, double hi) { const double d = r.range (lo, hi); return r.uni() < 0.5 ? -d : d; }
    }

    inline void divine (uint32_t seed, const float* current, float* out)
    {
        using namespace divdetail;
        for (int i = 0; i < kNumParams; ++i) out[i] = current[i];
        sk::Rng r; r.seed (seed * 2654435761u + 0xD17u);

        // which Invocations: balanced over the disciplines, at least two of them
        int byDisc[4][kNumInv], nDisc[4] = {};
        for (int i = 0; i < kNumInv; ++i) { const int d = disciplineOf (i); byDisc[d][nDisc[d]++] = i; }
        bool used[kNumInv] = {};
        int count[4] = {};
        auto take = [&] (int d) -> int
        {
            int cand[kNumInv], n = 0;
            for (int k = 0; k < nDisc[d]; ++k) if (! used[byDisc[d][k]]) cand[n++] = byDisc[d][k];
            if (n == 0) return -1;
            const int inv = cand[below (r, n)];
            used[inv] = true; ++count[d];
            return inv;
        };
        const int nRing = 4 + below (r, 6), nLane = r.uni() < 0.4 ? 0 : 1 + below (r, 3);
        int picks[kNumInv], nPick = 0;
        const int d0 = below (r, 4), d1 = (d0 + 1 + below (r, 3)) & 3;
        picks[nPick++] = take (d0);
        picks[nPick++] = take (d1);
        auto fill = [&] (int upTo)
        {
            while (nPick < upTo)
            {
                int best[4], nb = 0, lowest = 1 << 20;
                for (int d = 0; d < 4; ++d)
                {
                    bool any = false;
                    for (int k = 0; k < nDisc[d]; ++k) if (! used[byDisc[d][k]]) any = true;
                    if (! any) continue;
                    if (count[d] < lowest) { lowest = count[d]; nb = 0; }
                    if (count[d] == lowest) best[nb++] = d;
                }
                if (nb == 0) return;
                const int inv = take (best[below (r, nb)]);
                if (inv < 0) return;
                picks[nPick++] = inv;
            }
        };
        fill (nRing);
        // shuffle the ring, then spread it over the 12 places (in order); the lane is filled after it
        for (int i = nPick - 1; i > 0; --i) { const int j = below (r, i + 1); std::swap (picks[i], picks[j]); }
        const int ringN = nPick;
        fill (nRing + nLane);
        for (int s = 0; s < kSlots; ++s) out[pSlot0 + s] = 0.0f;
        for (int s = 0; s < kLanes; ++s) out[pLane0 + s] = 0.0f;
        bool place[kSlots] = {};
        for (int k = 0; k < ringN; ++k)
        {
            int free[kSlots], nf = 0;
            for (int s = 0; s < kSlots; ++s) if (! place[s]) free[nf++] = s;
            place[free[below (r, nf)]] = true;
        }
        for (int s = 0, k = 0; s < kSlots && k < ringN; ++s) if (place[s]) out[pSlot0 + s] = (float) (picks[k++] + 1);
        for (int k = ringN, s = 0; k < nPick && s < kLanes; ++k, ++s) out[pLane0 + s] = (float) (picks[k] + 1);
        bool present[kNumInv] = {}, inRing[kNumInv] = {};
        for (int k = 0; k < nPick; ++k) { present[picks[k]] = true; if (k < ringN) inRing[picks[k]] = true; }

        // each present Invocation's controls
        for (int k = 0; k < nPick; ++k)
        {
            const int inv = picks[k];
            const auto& C = kControls[inv];
            int ps[10], np = 0;
            for (int i = 0; i < C.n; ++i) ps[np++] = C.p[i];
            for (int i = 0; i < C.nx; ++i) ps[np++] = C.x[i];
            for (int i = 0; i < np; ++i)
            {
                const int p = ps[i];
                const auto& I = kParams[p];
                if (p == pSpTarget) continue;
                if (I.kind == 2)
                {
                    out[p] = (float) (isSync (p) ? syncChoice (r) : below (r, (int) I.hi + 1));
                }
                else if (I.kind == 1)
                {
                    double pr = 0.5;
                    switch (p)
                    {
                        case pHtSwitch: pr = 0.25; break;
                        case pSlFreeze: pr = 0.25; break;
                        case pFgFreeze: pr = 0.2; break;
                        case pGtFlip:   pr = 0.2; break;
                        case pStSwitch: pr = 0.4; break;
                        case pHtUseSeq: case pStUseSeq: case pTrUseSeq: pr = 0.35; break;
                        default: break;
                    }
                    out[p] = r.uni() < pr ? 1.0f : 0.0f;
                }
                else if (p == pFgPitch || p == pStPitch || p == pSlPitch)
                {
                    static const float st[9] = { -12, -7, -5, 0, 0, 0, 5, 7, 12 };
                    out[p] = st[below (r, 9)];
                }
                else
                {
                    double a, b; rangeOf (inv, p, a, b);
                    out[p] = snap (p, I.lo + (I.hi - I.lo) * r.range (a, b));
                }
            }
            // sequences for the sequencers that were switched on
            if (inv == iHalt && out[pHtUseSeq] > 0.5f)    out[pHtSeq] = (float) mask16 (r, 0.25);
            if (inv == iTremor && out[pTrUseSeq] > 0.5f)  out[pTrSeq] = (float) mask16 (r, 0.6);
            if (inv == iStammer && out[pStUseSeq] > 0.5f)
            {
                out[pStLen] = (float) below (r, 4);
                for (int q = 0; q < 4; ++q) out[pStSeq0 + q] = r.uni() < 0.15 ? 0.0f : (float) mask16 (r, 0.6);
            }
            if (inv == iSupp)
            {
                int cand[iSupp], n = 0;
                for (int t = 0; t < iSupp; ++t) if (present[t]) cand[n++] = t;
                out[pSpTarget] = (inRing[iSupp] && n > 0 && r.uni() < 0.4) ? (float) (cand[below (r, n)] + 1) : 0.0f;
            }
        }

        // Bindings
        for (int b = 0; b < kBinds; ++b) out[pBind0 + b] = r.uni() < 0.75 ? 1.0f : 0.0f;

        // Sigils: all cleared, then 3..6 get one or two targets
        for (int s = 0; s < kSigils; ++s)
            for (int k = 0; k < 3; ++k) { out[sigTargetParam (s, k)] = 0.0f; out[sigDepthParam (s, k)] = 0.0f; }
        int order[kSigils];
        for (int s = 0; s < kSigils; ++s) order[s] = s;
        for (int i = kSigils - 1; i > 0; --i) { const int j = below (r, i + 1); std::swap (order[i], order[j]); }
        const int nSig = 3 + below (r, 4);
        bool curveUsed = false;
        for (int i = 0; i < nSig; ++i)
        {
            const int s = order[i];
            const int nt = 1 + below (r, 2);
            for (int k = 0; k < nt; ++k)
            {
                out[sigTargetParam (s, k)] = (float) pickTarget (r, present);
                out[sigDepthParam (s, k)] = snap (sigDepthParam (s, k), signedDepth (r, 25.0, 70.0));
            }
            const double u = r.uni();
            const int shape = s == 7 ? 3 : (u < 0.45 ? 0 : (u < 0.7 ? 1 : (u < 0.85 ? 2 : 3)));
            out[sigShapeParam (s)] = (float) shape;
            out[sigSyncParam (s)] = (float) (r.uni() < 0.5 ? 0 : (2 + below (r, 4)));     // Free, or 1/2 .. 1/16
            out[sigRateParam (s)] = snap (sigRateParam (s), r.range (20.0, 70.0));
            if (shape == 3 || s == 7) curveUsed = true;
            if (s == 6)
            {
                int cand[kNumInv], n = 0;
                for (int q = 0; q < kNumInv; ++q) if (present[q]) cand[n++] = q;
                out[pSgOmenSrc] = (n == 0 || r.uni() < 0.3) ? 0.0f : (float) (1 + 2 * cand[below (r, n)] + below (r, 2));
            }
        }
        if (curveUsed)
            for (int i = 0; i < 8; ++i) out[pSgCurve0 + i] = snap (pSgCurve0 + i, r.range (5.0, 95.0));

        // macros and the pad: destinations on present Invocations (their values are left alone)
        for (int m = 0; m < kMacros; ++m)
            for (int k = 0; k < 2; ++k)
            {
                out[macroTargetParam (m, k)] = (float) pickTarget (r, present);
                out[macroDepthParam (m, k)] = snap (macroDepthParam (m, k), signedDepth (r, 20.0, 50.0));
            }
        for (int j = 0; j < kPadDest; ++j)
        {
            out[padTargetParam (j)] = (float) pickTarget (r, present);
            out[padDepthParam (j)] = snap (padDepthParam (j), signedDepth (r, 20.0, 50.0));
            out[padAxisParam (j)] = (float) below (r, 3);
        }

        // the Ritual-wide settings
        out[pBleed] = snap (pBleed, r.range (15.0, 40.0));
        out[pLaneLevel] = snap (pLaneLevel, r.range (40.0, 85.0));
        out[pEclGate] = r.uni() < 0.7 ? 0.0f : 60.0f;
    }
}
