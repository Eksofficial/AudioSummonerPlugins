#pragma once

// Atlas geometry: rooms, portals and the routes sound takes between them (plain C++, no JUCE).
//
//   A room is a box on the plan. A portal is a door or window at a point on a wall: it joins the rooms whose boxes touch that point
//   (or a room and the outside). A route is the shortest way from one point to another through portals (at most three), with the
//   length, the gain of each opening (an open one passes sound, a closed one leaks a little), and how far the sound has to bend
//   around each frame (a bend darkens and quietens it). Through the walls themselves, sound loses what the material stops.

#include "AtlasParams.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace atl
{
namespace geo
{
    constexpr double kPi = 3.14159265358979323846;
    constexpr double kSound = 343.0;
    constexpr double kDoorHeight = 2.1;

    struct V2 { double x = 0, y = 0; };
    inline double dist (V2 a, V2 b) { return std::hypot (a.x - b.x, a.y - b.y); }

    struct Room { bool on = false; double x = 0, y = 0, w = 12, d = 9, h = 4; int wall = 0, floor = 0, ceil = 0;
                  double x1() const { return x + w; } double y1() const { return y + d; }
                  bool contains (double px, double py, double pad = 0.0) const { return on && px >= x - pad && px <= x + w + pad && py >= y - pad && py <= y + d + pad; }
                  double wallArea() const { return 2.0 * (w + d) * h; } double surface() const { return 2.0 * (w * d + w * h + d * h); } };
    struct Portal { bool on = false; double x = 0, y = 0, width = 1, open = 1; int a = -1, b = -1;   // the two nodes it joins (a room index, or kOutside); -1 = not on a wall
                    double area() const { return width * kDoorHeight; } };

    struct World
    {
        Room room[kRooms];
        Portal portal[kPortals];

        void read (const float* v)
        {
            for (int r = 0; r < kRooms; ++r)
            {
                auto& R = room[r];
                R.on = v[pRoom (r, rfOn)] > 0.5f; R.x = v[pRoom (r, rfX)]; R.y = v[pRoom (r, rfY)]; R.w = v[pRoom (r, rfW)]; R.d = v[pRoom (r, rfD)]; R.h = v[pRoom (r, rfH)];
                R.wall = (int) std::lround (v[pRoom (r, rfWall)]); R.floor = (int) std::lround (v[pRoom (r, rfFloor)]); R.ceil = (int) std::lround (v[pRoom (r, rfCeil)]);
            }
            for (int q = 0; q < kPortals; ++q)
            {
                auto& P = portal[q];
                P.on = v[pPortal (q, qfOn)] > 0.5f; P.x = v[pPortal (q, qfX)]; P.y = v[pPortal (q, qfY)]; P.width = v[pPortal (q, qfWidth)]; P.open = v[pPortal (q, qfOpen)] * 0.01;
                P.a = P.b = -1;
                if (! P.on) continue;
                int hit[kRooms], n = 0;
                for (int r = 0; r < kRooms; ++r) if (room[r].contains (P.x, P.y, 0.4)) hit[n++] = r;
                if (n >= 2) { P.a = hit[0]; P.b = hit[1]; }
                else if (n == 1) { P.a = hit[0]; P.b = kOutside; }
                else P.on = false;   // not on any wall: no effect
            }
        }
        // the room a point is in (kOutside when none; the first on room wins where boxes overlap)
        int roomAt (double px, double py) const { for (int r = 0; r < kRooms; ++r) if (room[r].contains (px, py)) return r; return kOutside; }
        int portalOtherSide (const Portal& P, int node) const { return P.a == node ? P.b : (P.b == node ? P.a : -1); }
    };

    // ---- openings -------------------------------------------------------------------------------------------------
    // what an opening lets through: an open one all of it, a closed one a leak (-18 dB) that keeps the lows
    inline double apertureGain (double open) { const double o = std::clamp (open, 0.0, 1.0); return std::pow (o, 0.8) + (1.0 - o) * 0.126; }
    // a bend of theta radians around a frame: how much is left, and the 1/fc^2 it adds (a darker sound the sharper the turn)
    inline double bendGain (double theta) { return std::max (0.1, std::pow (std::cos (std::clamp (theta, 0.0, kPi) * 0.5), 1.2)); }
    inline double bendIfc (double theta, double open)
    {
        const double fcDiff = std::max (700.0, 14000.0 * std::exp (-std::clamp (theta, 0.0, kPi) * (180.0 / kPi) / 40.0));
        const double o = std::clamp (open, 0.0, 1.0), fc = 1500.0 + (fcDiff - 1500.0) * o;   // closed: the leak is dull
        return 1.0 / (fc * fc);
    }

    struct Route
    {
        bool ok = false;
        int n = 0;                 // portals passed
        int portalIdx[3] = { -1, -1, -1 };
        V2 pt[3];                  // portal centres, from the start
        double len = 0.0;          // 2D length of the whole way
        double gain = 1.0;         // openings and bends
        double ifc = 0.0;          // sum of 1/fc^2 from bends and leaks
        V2 firstFromEnd;           // the point the end sees the sound arrive from (the last portal; the start itself when n = 0)
        double bendAtEnd = 0.0;
    };

    inline double angleAt (V2 a, V2 p, V2 b)   // the turn at p: 0 = straight on, pi = back where it came from
    {
        const double ux = p.x - a.x, uy = p.y - a.y, vx = b.x - p.x, vy = b.y - p.y;
        const double lu = std::hypot (ux, uy), lv = std::hypot (vx, vy);
        if (lu < 1.0e-6 || lv < 1.0e-6) return 0.0;
        return std::acos (std::clamp ((ux * vx + uy * vy) / (lu * lv), -1.0, 1.0));
    }

    // Best route from a point in node A to a point in node B (a room or kOutside). Same node: the straight line.
    inline Route findRoute (const World& w, V2 from, int nodeA, V2 to, int nodeB)
    {
        Route best; double bestScore = -1.0;
        auto consider = [&] (int n, const int* idx)
        {
            Route r; r.n = n; r.ok = true;
            V2 prev = from; r.len = 0.0; r.gain = 1.0; r.ifc = 0.0;
            for (int k = 0; k < n; ++k)
            {
                const Portal& P = w.portal[idx[k]]; const V2 c { P.x, P.y };
                r.portalIdx[k] = idx[k]; r.pt[k] = c; r.len += dist (prev, c);
                const V2 next = (k + 1 < n) ? V2 { w.portal[idx[k + 1]].x, w.portal[idx[k + 1]].y } : to;
                const double th = angleAt (prev, c, next);
                r.gain *= apertureGain (P.open) * bendGain (th); r.ifc += bendIfc (th, P.open);
                prev = c;
            }
            r.len += dist (prev, to);
            r.firstFromEnd = n > 0 ? r.pt[n - 1] : from;
            r.bendAtEnd = n > 0 ? angleAt (n > 1 ? r.pt[n - 2] : from, r.pt[n - 1], to) : 0.0;
            const double score = r.gain / std::max (1.0, r.len);
            if (score > bestScore) { bestScore = score; best = r; }
        };
        if (nodeA == nodeB) { consider (0, nullptr); return best; }
        // up to three portals through distinct nodes
        for (int i = 0; i < kPortals; ++i)
        {
            if (! w.portal[i].on) continue;
            const int n1 = w.portalOtherSide (w.portal[i], nodeA); if (n1 < 0) continue;
            if (n1 == nodeB) { const int idx[1] = { i }; consider (1, idx); continue; }
            for (int j = 0; j < kPortals; ++j)
            {
                if (j == i || ! w.portal[j].on) continue;
                const int n2 = w.portalOtherSide (w.portal[j], n1); if (n2 < 0 || n2 == nodeA) continue;
                if (n2 == nodeB) { const int idx[2] = { i, j }; consider (2, idx); continue; }
                for (int k = 0; k < kPortals; ++k)
                {
                    if (k == i || k == j || ! w.portal[k].on) continue;
                    const int n3 = w.portalOtherSide (w.portal[k], n2); if (n3 != nodeB) continue;
                    const int idx[3] = { i, j, k }; consider (3, idx);
                }
            }
        }
        return best;
    }

    // ---- through the walls ------------------------------------------------------------------------------------------
    // the entry and exit of a segment through a room's box (Liang-Barsky); returns false when it misses
    inline bool clipBox (const Room& R, V2 a, V2 b, double& t0, double& t1)
    {
        t0 = 0.0; t1 = 1.0; const double dx = b.x - a.x, dy = b.y - a.y;
        const double p[4] = { -dx, dx, -dy, dy }, q[4] = { a.x - R.x, R.x1() - a.x, a.y - R.y, R.y1() - a.y };
        for (int i = 0; i < 4; ++i)
        {
            if (std::abs (p[i]) < 1.0e-12) { if (q[i] < 0.0) return false; continue; }
            const double t = q[i] / p[i];
            if (p[i] < 0.0) { if (t > t1) return false; t0 = std::max (t0, t); }
            else { if (t < t0) return false; t1 = std::min (t1, t); }
        }
        return t1 > t0 + 1.0e-9;
    }
    // transmission loss (dB) of the straight line between two points: every wall it crosses, by the material of that room's walls
    inline double wallLossDb (const World& w, V2 a, V2 b, double scale)
    {
        double tl = 0.0;
        for (int r = 0; r < kRooms; ++r)
        {
            if (! w.room[r].on) continue;
            double t0, t1; if (! clipBox (w.room[r], a, b, t0, t1)) continue;
            const bool aIn = w.room[r].contains (a.x, a.y), bIn = w.room[r].contains (b.x, b.y);
            const int crossings = (aIn ? 0 : 1) + (bIn ? 0 : 1);   // a segment that starts or ends inside crosses once; one that passes through crosses twice
            tl += crossings * kTransmissionLossDb[std::clamp (w.room[r].wall, 0, sk::room::kNumMaterials - 1)];
        }
        return tl * scale;
    }
}
}
