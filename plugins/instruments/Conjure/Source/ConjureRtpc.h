#pragma once

// RTPC lanes (plain C++): eight automatable 0..100% lanes ("Speed", "Health", "Distance"...) that each steer
// up to a few sound parameters, the way game audio middleware does. A route says: lane L moves parameter T from
// `lo` to `hi` (fractions of T's own range) along a curve. Routes are applied when a hit starts (a snapshot),
// to the sound the hit plays; a held sound (Gate, Loop) follows its lanes while it plays (Live Control).
// They are saved with the session (Dsp::saveExtra).

#include "ConjureParams.h"

namespace conjure
{
    constexpr int kLanes = 8, kRoutes = 16;
    enum Curve { cLinear = 0, cExp, cLog, cSmooth, cSteps, cCurveCount };
    inline const char* const kCurveNames[] = { "Linear", "Slow start", "Fast start", "Smooth", "Steps" };

    struct Route { int lane = 0; int target = -1; float lo = 0.0f, hi = 1.0f; int curve = cLinear; };
    struct RtpcDef { int n = 0; Route r[kRoutes]; };

    inline int laneParam (int lane) { return pLane1 + lane; }

    // What a route may steer: continuous sound parameters (not the setup, takes, trigger or the lanes themselves).
    inline bool isRouteTarget (int i)
    {
        if (i < 0 || i >= kNumParams) return false;
        if (params()[i].kind != 0) return false;
        if (i == pKitLow || i == pRoot || i == pTrigVel || i == pTakes || i == pTake || i == pCeiling) return false;
        if (i == pRepRate || i == pRepJitter || i == pTrigThresh || i == pLfo1Rate || i == pLfo2Rate) return false;   // read as they are, not per hit
        if (i >= pLane1 && i <= pLane8) return false;
        return true;
    }

    inline double shape (double x, int curve)
    {
        x = x < 0.0 ? 0.0 : (x > 1.0 ? 1.0 : x);
        switch (curve)
        {
            case cExp:    return x * x;
            case cLog:    return std::sqrt (x);
            case cSmooth: return x * x * (3.0 - 2.0 * x);
            case cSteps:  return std::floor (std::min (x, 0.9999) * 4.0) / 3.0;
            default:      return x;
        }
    }

    // The value a route gives its target when its lane sits at `lane01` (0..1).
    inline float routeValue (const Route& r, double lane01)
    {
        const auto& p = params()[r.target];
        const double t = r.lo + (r.hi - r.lo) * shape (lane01, r.curve);
        return (float) std::max ((double) p.lo, std::min ((double) p.hi, p.lo + (p.hi - p.lo) * t));
    }

    // v with every route applied (lanes are read from v itself). Later routes win on the same target.
    inline void applyRtpc (const RtpcDef& d, const float* v, float* out)
    {
        for (int i = 0; i < kNumParams; ++i) out[i] = v[i];
        for (int k = 0; k < d.n && k < kRoutes; ++k)
        {
            const Route& r = d.r[k];
            if (r.lane < 0 || r.lane >= kLanes || ! isRouteTarget (r.target)) continue;
            out[r.target] = routeValue (r, v[laneParam (r.lane)] * 0.01);
        }
    }
}
