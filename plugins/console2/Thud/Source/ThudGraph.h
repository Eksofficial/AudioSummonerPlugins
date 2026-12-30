#pragma once

// The next-thump graph's own arithmetic (plain C++, no JUCE), shared by the drawing, the mouse and tests/t_graph.cpp.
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

    // 0..1 along the graph <-> seconds
    inline double xOf (double t)  { return std::log1p (std::max (0.0, t) / kKnee) / std::log1p (kLongest / kKnee); }
    inline double tOf (double u)  { return kKnee * std::expm1 (std::max (0.0, u) * std::log1p (kLongest / kKnee)); }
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
    inline double dragged (int h, const Set& at, double dx, double dy)
    {
        const auto q = thump (at);
        switch (h)
        {
            case hLength: return 1000.0 * (tOf (xOf (q.att + q.len) + dx) - q.att) / lenScale (at);
            case hPitch:  return at.pitch * std::pow (2.0, dy * semisPerLane() / 12.0);
            case hDrop:   return at.drop + dy * semisPerLane();
            default:      return 1000.0 * tOf (xOf (q.att) + dx);
        }
    }
}
