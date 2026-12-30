#pragma once

// The next-thump graph's own arithmetic, and the picture of the layers over it (plain C++, no JUCE), shared by the drawing, the mouse and tests/t_graph.cpp.
//
// Every value has ONE place on the graph: the time axis is a fixed log scale from 0 to the longest thump Thud can make, the pitch lane a fixed log scale too.
// So a dot never moves because the axis did. A drag starts from the settings at the press and adds the pointer's travel; nothing here reads the engine's
// picture of itself, which is a block or more old (and stands still when the host is not playing): reading it made one drag feed on itself.

#include "ThudDsp.h"
#include <algorithm>
#include <cmath>

namespace thd::graph
{
    constexpr double kKnee = 0.060, kLongest = 3.2;          // s: under the knee the axis is nearly even, over it each doubling takes the same width
    constexpr double kLowHz = 12.0, kHighHz = 480.0;         // the pitch lane

    // the time axis. SOUND's graph: the thump alone. MAIN's (1.18.0): the hit with its layers, so it goes on to the longest Tail, and the last second
    // before the hit (Wind-up) has a strip of its own on the left. Neither moves with the settings.
    struct Axis { double zero = 0.0, longest = kLongest; };
    constexpr Axis kThumpAxis {}, kHitAxis { 0.15, 11.0 };
    constexpr double kBefore = 1.0;                          // s in the strip before the hit

    // 0..1 along the graph <-> seconds (before the hit: negative)
    inline double xOf (double t, Axis a = kThumpAxis)  { return t < 0.0 ? a.zero * (1.0 + std::max (-kBefore, t) / kBefore) : a.zero + (1.0 - a.zero) * std::log1p (t / kKnee) / std::log1p (a.longest / kKnee); }
    inline double tOf (double u, Axis a = kThumpAxis)  { return u < a.zero ? kBefore * (std::max (0.0, u) / a.zero - 1.0) : kKnee * std::expm1 (std::max (0.0, u - a.zero) / (1.0 - a.zero) * std::log1p (a.longest / kKnee)); }
    // 0..1 up the pitch lane <-> Hz
    inline double yOf (double hz) { return std::clamp (std::log (std::max (1.0, hz) / kLowHz) / std::log (kHighHz / kLowHz), 0.0, 1.0); }
    inline double semisPerLane()  { return 12.0 * std::log2 (kHighHz / kLowHz); }

    // the controls a thump is made of, in their own units
    struct Set { double pitch = 55.0, length = 220.0, drop = 7.0, attack = 1.0, weight = 50.0, distance = 0.0, snap = 0.0, fine = 0.0; int root = 0, scale = 0; };
    // the thump they make (the engine's effPitch, effLength, effDrop)
    struct Thump { double f0, len, drop, att; };
    inline double weightOf (const Set& s)  { return (s.weight - 50.0) / 50.0; }
    inline double lenScale (const Set& s)  { return std::pow (2.0, weightOf (s) * 1.2) * (1.0 - 0.4 * s.distance * 0.01); }
    inline Thump thump (const Set& s)
    {
        const double w = weightOf (s);
        return { Dsp::snapHz (s.pitch * std::pow (2.0, -w), s.snap * 0.01, s.root, s.scale, s.fine), s.length * 0.001 * lenScale (s), s.drop + 4.0 * w, s.attack * 0.001 };
    }

    enum Handle { hLength, hPitch, hDrop, hAttack };
    // what a held dot sets, from the settings at the press and the pointer's travel since (dx: in graph widths, dy: in pitch lanes, up is positive); not yet clamped
    inline double dragged (int h, const Set& at, double dx, double dy, Axis ax = kThumpAxis)
    {
        const auto q = thump (at);
        switch (h)
        {
            case hLength: return 1000.0 * (tOf (std::max (ax.zero, xOf (q.att + q.len, ax) + dx), ax) - q.att) / lenScale (at);
            case hPitch:  return at.pitch * std::pow (2.0, dy * semisPerLane() / 12.0);
            case hDrop:   return at.drop + dy * semisPerLane();
            default:      return 1000.0 * tOf (std::max (ax.zero, xOf (q.att, ax) + dx), ax);
        }
    }

    // ---- the layers (1.18.0), drawn from the engine's own scaleOf and twoStage: how high each one stands at a time, 0..1 of the picture's half height.
    // Loudness is drawn with a soft curve (power 0.6), or the long tails that are the point of them would lie flat on the line.
    enum Layer { lThump, lSlow, lRumble, lShocks, lWind, lPush, kLayers };
    inline double soft (double v) { return std::min (1.0, std::pow (std::max (0.0, v), 0.6)); }
    constexpr double kHitDies = 0.9;                         // s: the picture's own hit is gone after this, at its own speed
    inline double slowAt (const big::Eff& e, double t)
    {
        const double te = t - e.late; if (te <= 0.0) return 0.0;
        return soft (0.55 * e.slow * std::min (1.0, te / 0.004) * std::exp (-6.9 * te * e.speed / kHitDies) * std::clamp ((1.6 * e.tail - t) / (0.4 * e.tail), 0.0, 1.0));
    }
    inline double rumbleAt (const big::Eff& e, double t)
    {
        const double te = t - e.late; if (te <= 0.0) return 0.0;
        return soft (0.45 * e.rumble * (1.0 - std::exp (-te / 0.05)) * big::twoStage (te, e.tail));
    }
    inline double ringAt (const big::Eff& e, double t) { const double te = t - e.late; return te <= 0.0 ? 0.0 : soft (0.36 * e.ring * (1.0 - std::exp (-te / 0.012)) * big::twoStage (te, e.tail)); }
    // the aftershocks: their number and their fall are the engine's, their places one throw of its dice
    struct Shock { double t, a; };
    inline int shocksOf (const big::Eff& e, const big::Set& s, Shock* out, int most)
    {
        if (e.shocks <= 0.0) return 0;
        sk::Rng r; r.seed (9); int n = 0; double t = 0.12 + 0.2 * r.uni();
        while (t < 0.85 * e.tail && n < most)
        {
            out[n++] = { t + e.late, soft (0.42 * e.shocks * (0.35 + 0.65 * r.uni()) * std::exp (-3.4 * t / e.tail)) };
            t += (0.07 + 0.22 * r.uni()) * (1.0 + 1.8 * t / e.tail) / (0.25 + 1.5 * s.many);
        }
        return n;
    }
    inline double windupAt (const big::Eff& e, const big::Set& s, double t) { return s.windup <= 0.0 || t >= 0.0 || t < -s.windup ? 0.0 : soft (0.5 * e.wind * std::pow (std::pow (1.0 + t / s.windup, 1.9), 1.6)); }

    // the next whoosh: one swing, on an even axis of kSwing seconds. How fast it moves at a time, 0..1 (it rises, and dies as slowly as Fall says).
    constexpr double kSwing = 3.8, kPeak = 1.5;
    inline double speedAt (double t, double fall)
    {
        if (t <= kPeak) { const double q = (t - kPeak) / 0.52; return std::exp (-q * q); }
        const double q = (t - kPeak) / (0.30 + 0.9 * fall); return std::exp (-q * q * (0.35 + 0.65 * q / (q + 1.0)) * 2.0);
    }
    inline double fallX (double fall) { return (kPeak + 0.45 + 1.15 * fall) / kSwing; }          // where Fall's dot stands
    inline double fallOf (double u)   { return (u * kSwing - kPeak - 0.45) / 1.15; }
    inline double windAt (const big::Eff& e, double sp) { return soft (0.85 * e.wind * std::pow (sp, 1.6)); }
    inline double airAt (const big::Eff& e, double sp)  { return soft (0.28 * e.slow * sp); }
    inline double pushAt (const big::Eff& e, double sp) { return soft (0.16 * e.push * std::pow (sp, 1.5)); }
    // the lane under it: the wind's colour
    constexpr double kWindLow = 25.0, kWindHigh = 5000.0;
    inline double windY (double hz)      { return std::clamp (std::log (hz / kWindLow) / std::log (kWindHigh / kWindLow), 0.0, 1.0); }
    inline double windHz (double y)      { return kWindLow * std::pow (kWindHigh / kWindLow, y); }
}
