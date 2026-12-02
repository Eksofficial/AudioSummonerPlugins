#pragma once

// Evolve (plain C++): breed new sounds from one or two. Works on the sound parameters (layers, FX and
// master tone/space), never on macros, Era, variation or your setup. Every function is deterministic
// for a given Rng seed.
//
//   generation (a, b, out, n, seed)   n children of a (or of a x b), from subtle (first) to wild (last)
//   audition (engine, v, ...)         renders a child once, to check it makes sound and to preview it

#include "ConjureParams.h"

namespace conjure { namespace evolve
{
    inline bool isGenome (int i)
    {
        if (i >= kGlobal) return true;
        return i == pTilt || i == pPunch || i == pSpace || i == pRoomSize || i == pRoomDecay || i == pDamp || i == pWidth || i == pOcclude || i == pGain;
    }

    inline double gauss (Rng& r) { return (r.bip() + r.bip() + r.bip()) / 1.7; }

    // A sound is only worth hearing if a layer is on and not silent.
    inline bool hasVoice (const float* v)
    {
        for (int l = 0; l < kLayers; ++l)
            if ((int) std::lround (v[pl (l, lGen)]) != gOff && v[pl (l, lLevel)] > 15.0f) return true;
        return false;
    }

    inline void mutate (const float* parent, float* child, Rng& r, double amount)
    {
        for (int i = 0; i < kNumParams; ++i) child[i] = parent[i];
        const double prob = 0.08 + 0.5 * amount;
        for (int i = 0; i < kNumParams; ++i)
        {
            if (! isGenome (i) || ! r.chance (prob)) continue;
            const auto& p = params()[i];
            if (p.kind == 1)    // toggle (key follow): flip rarely
            {
                if (r.chance (0.15 * amount + 0.02)) child[i] = child[i] > 0.5f ? 0.0f : 1.0f;
                continue;
            }
            if (p.kind == 2)
            {
                const int cur = (int) std::lround (child[i]);
                const int local = (i - kGlobal) % kLayerStride;
                if (local == lGen)
                {
                    if (cur == gOff) { if (r.chance (0.1 * amount)) child[i] = (float) (1 + r.below (gSynthCount - 1)); continue; }
                    if (cur >= gSynthCount) continue;                    // your own sample stays
                    int cand[gCount], c = 0;
                    for (int g = 1; g < gSynthCount; ++g) if (roleOf (g) == roleOf (cur) && g != cur) cand[c++] = g;
                    if (c > 0 && r.chance (0.5 + 0.5 * amount)) child[i] = (float) cand[r.below (c)];
                    else if (r.chance (0.05 * amount)) child[i] = (float) gOff;
                }
                else if (local >= lFx0 && (local - lFx0) % 4 == 0)       // an FX type
                    child[i] = cur == fxOff ? (r.chance (0.35 * amount) ? (float) (1 + r.below (fxCount - 1)) : 0.0f)
                                            : (r.chance (0.3) ? (float) r.below (fxCount) : (float) cur);
                else if (local == lFType) child[i] = (float) r.below (4);
                continue;
            }
            double x = child[i];
            if (p.lo > 0.0f && p.skewCentre > 0.0f)       // times and frequencies move by ratios
                x *= std::exp2 (gauss (r) * amount * 1.2);
            else
                x += gauss (r) * (p.hi - p.lo) * amount * 0.22;
            x = std::max ((double) p.lo, std::min ((double) p.hi, x));
            if (p.step >= 1.0f) x = std::round (x);
            child[i] = (float) x;
        }
        if (! hasVoice (child)) for (int i = 0; i < kNumParams; ++i) child[i] = parent[i];
    }

    inline void crossbreed (const float* a, const float* b, float* child, Rng& r)
    {
        for (int i = 0; i < kNumParams; ++i) child[i] = a[i];
        for (int l = 0; l < kLayers; ++l)
            if (r.chance (0.5))
                for (int k = 0; k < kLayerStride; ++k) child[pl (l, k)] = b[pl (l, k)];
        for (int i = 0; i < kGlobal; ++i)
            if (isGenome (i) && r.chance (0.5)) child[i] = b[i];
        if (! hasVoice (child)) for (int i = 0; i < kNumParams; ++i) child[i] = a[i];
    }

    // n children: the first only a little different, the last quite far. With b, each is first a cross of a and b.
    inline void generation (const float* a, const float* b, std::vector<std::vector<float>>& out, int n, uint32_t seed)
    {
        Rng r; r.seed (seed);
        out.assign ((size_t) n, std::vector<float> ((size_t) kNumParams));
        std::vector<float> tmp ((size_t) kNumParams);
        for (int i = 0; i < n; ++i)
        {
            const double t = n > 1 ? (double) i / (n - 1) : 0.0;
            const double amount = 0.12 + 0.55 * t;
            if (b != nullptr) { crossbreed (a, b, tmp.data(), r); mutate (tmp.data(), out[(size_t) i].data(), r, amount * 0.6); }
            else mutate (a, out[(size_t) i].data(), r, amount);
        }
    }

    // One hit rendered for preview or checking. The caller keeps `eng` prepared (allocation lives there).
    inline std::vector<float> audition (Engine& eng, const float* v, uint32_t seed, double sr, double maxSeconds = 3.0, int note = 60)
    {
        eng.reset();
        eng.setPatch (0, effectivePatch (patchFromParams (v), macrosFromParams (v), (int) std::lround (v[pEra])));
        return renderHit (eng, 0, note, 0.8, seed, sr, maxSeconds);
    }

    inline bool viable (const std::vector<float>& audio)
    {
        double pk = 0;
        for (float x : audio) { if (! std::isfinite (x)) return false; pk = std::max (pk, (double) std::abs (x)); }
        return pk > 0.02;
    }
}}
