#pragma once

// Sanctum 2: Movement. Eight movers, each a Wave, a Follow (the loudness of what comes in) or a Draw (a line of sixteen points), each on
// up to four knobs. The engine and the window use the same functions, so a knob is seen where it is heard.
// An amount is a share of the knob's whole travel: a Wave swings half of it either way, a Follow and a Draw go from where the knob stands.

#include "Sanctum2Params.h"

namespace snc::mv
{
    inline float toNorm (const sk::ParamInfo& i, float v)
    {
        const float n = std::clamp ((v - i.lo) / (i.hi - i.lo), 0.0f, 1.0f);
        return i.skewCentre > 0.0f ? std::pow (n, std::log (0.5f) / std::log ((i.skewCentre - i.lo) / (i.hi - i.lo))) : n;
    }
    inline float fromNorm (const sk::ParamInfo& i, float n)
    {
        n = std::clamp (n, 0.0f, 1.0f);
        if (i.skewCentre > 0.0f) n = std::pow (n, std::log ((i.skewCentre - i.lo) / (i.hi - i.lo)) / std::log (0.5f));
        return i.lo + n * (i.hi - i.lo);
    }
    inline int kindOf (const float* v, int s) { return (int) std::lround (v[moveParam (s, mvKind)]); }
    // a Wave at a place in its round (0..1): -1..1. A Draw: 0..1
    inline float wave (int shape, double ph, unsigned int round, int s)
    {
        const float p = (float) ph;
        switch (shape)
        {
            case shTriangle: return p < 0.25f ? 4.0f * p : p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f;
            case shUp:       return 2.0f * p - 1.0f;
            case shDown:     return 1.0f - 2.0f * p;
            case shSquare:   return p < 0.5f ? 1.0f : -1.0f;
            case shRandom:
            {
                unsigned int h = round * 2654435761u + (unsigned int) s * 40503u + 77u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
                return (float) (h & 0xffffu) / 32767.5f - 1.0f;
            }
            default:         return std::sin (6.2831853f * p);
        }
    }
    inline float drawn (const float* v, int s, double ph)   // in steps when its shape is Square, otherwise a line
    {
        const float* q = v + moveParam (s, mvPt0);
        const float at = (float) ph * kPoints;
        const int i = std::clamp ((int) at, 0, kPoints - 1);
        if ((int) std::lround (v[moveParam (s, mvShape)]) == shSquare) return q[i] * 0.01f;
        return 0.01f * (q[i] + (at - (float) i) * (q[(i + 1) % kPoints] - q[i]));
    }
    // the settings with every mover's push on them. m: where each mover stands now. Returns whether anything is moved.
    inline bool apply (const float* v, const float* m, float* out)
    {
        bool any = false;
        std::copy (v, v + kNumParams, out);
        for (int s = 0; s < kMovers; ++s)
        {
            const int k = kindOf (v, s);
            if (k == kNothing) continue;
            for (int r = 0; r < kRoutes; ++r)
            {
                const int to = (int) std::lround (v[moveParam (s, mvTo0 + r)]) - 1;
                const float a = v[moveParam (s, mvAmt0 + r)] * 0.01f;
                if (! movable (to) || a == 0.0f) continue;
                out[to] = fromNorm (kParams[to], toNorm (kParams[to], out[to]) + a * m[s] * (k == kWave ? 0.5f : 1.0f));
                any = true;
            }
        }
        return any;
    }
}
