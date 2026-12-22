#pragma once

// Atlas geometry: rooms, openings, objects and the routes sound takes between them (plain C++, no JUCE).
//
//   A room is a box on the plan. A portal is a door or window in a wall: it joins the rooms whose boxes touch it (or a room and the outside) and has
//   a width, a height and an Open amount. A route is the way from one point to another through portals (at most three). Sound passes an opening
//   where the straight line crosses it, and bends around the nearest jamb where it does not (a first-order edge path: the turn darkens and quietens
//   it); an object (a box with a material) on any leg stops sound by its material and lets the rest round its corners. The best two routes are
//   kept, so the sound can change from one to the other smoothly. Through the walls themselves, sound loses what the material stops.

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

    struct V2 { double x = 0, y = 0; };
    inline double dist (V2 a, V2 b) { return std::hypot (a.x - b.x, a.y - b.y); }

    struct Room { bool on = false; double x = 0, y = 0, w = 12, d = 9, h = 4; int wall = 0, floor = 0, ceil = 0; double thick = 1.0;
                  double x1() const { return x + w; } double y1() const { return y + d; }
                  bool contains (double px, double py, double pad = 0.0) const { return on && px >= x - pad && px <= x + w + pad && py >= y - pad && py <= y + d + pad; }
                  double wallArea() const { return 2.0 * (w + d) * h; } double surface() const { return 2.0 * (w * d + w * h + d * h); } };
    struct Portal
    {
        bool on = false; double x = 0, y = 0, width = 1, open = 1, height = 2.1; int mat = -1; int a = -1, b = -1;   // -1: a plain door (as before 1.26.0); the two nodes it joins (a room index, or kOutside); -1 = not on a wall
        bool horizontal = true;    // the wall runs east-west (a north or south wall)
        V2 e0, e1;                 // the two jambs
        bool warp = false;         // an impossible door: it joins the room it stands in (a) and a room it does not touch (b); the sound comes out at 'exit'
        V2 exitPt;                 // where it comes out, inside room b
        double area() const { return width * height; }
        V2 pointIn (int node) const { return warp && node == b ? exitPt : V2 { x, y }; }   // where the door is, as seen from a room
    };
    struct Obstacle { bool on = false; double h = 1.0e9; double x = 0, y = 0, w = 1, d = 1; int mat = 0; double density = 1.0;
                      double x1() const { return x + w; } double y1() const { return y + d; } };

    struct World
    {
        Room room[kRooms];
        Portal portal[kPortals];
        Obstacle obstacle[kObstacles];

        void read (const float* v)
        {
            for (int r = 0; r < kRooms; ++r)
            {
                auto& R = room[r];
                R.on = v[pRoom (r, rfOn)] > 0.5f; R.x = v[pRoom (r, rfX)]; R.y = v[pRoom (r, rfY)]; R.w = v[pRoom (r, rfW)]; R.d = v[pRoom (r, rfD)]; R.h = v[pRoom (r, rfH)];
                R.wall = (int) std::lround (v[pRoom (r, rfWall)]); R.floor = (int) std::lround (v[pRoom (r, rfFloor)]); R.ceil = (int) std::lround (v[pRoom (r, rfCeil)]);
                R.thick = std::clamp ((double) v[pThick (r)] * 0.01, 0.25, 4.0);
            }
            for (int o = 0; o < kObstacles; ++o)
            {
                auto& O = obstacle[o];
                O.on = v[pObstacle (o, ofOn)] > 0.5f; O.x = v[pObstacle (o, ofX)]; O.y = v[pObstacle (o, ofY)]; O.w = v[pObstacle (o, ofW)]; O.d = v[pObstacle (o, ofD)];
                O.mat = (int) std::lround (v[pObstacle (o, ofMat)]);
                O.density = std::clamp ((double) v[pDensity (o)], 0.1, 4.0);
                O.h = v[pObjHeight (o)] > kFullHeight - 0.05f ? 1.0e9 : std::max (0.3, (double) v[pObjHeight (o)]);
            }
            for (int q = 0; q < kPortals; ++q)
            {
                auto& P = portal[q];
                P.on = v[pPortal (q, qfOn)] > 0.5f; P.x = v[pPortal (q, qfX)]; P.y = v[pPortal (q, qfY)]; P.width = v[pPortal (q, qfWidth)]; P.open = v[pPortal (q, qfOpen)] * 0.01;
                P.height = v[pPortal (q, qfHeight)];
                P.mat = (int) std::lround (v[pDoorMat (q)]) - 1;
                P.a = P.b = -1;
                if (! P.on) continue;
                int hit[kRooms], n = 0;
                for (int r = 0; r < kRooms; ++r) if (room[r].contains (P.x, P.y, 0.4)) hit[n++] = r;
                if (n >= 2) { P.a = hit[0]; P.b = hit[1]; }
                else if (n == 1) { P.a = hit[0]; P.b = kOutside; }
                else { P.on = false; continue; }   // not on any wall: no effect
                // which wall of the first room it stands on: the nearest side
                const auto& R = room[P.a];
                const double dW = std::abs (P.x - R.x), dE = std::abs (P.x - R.x1()), dN = std::abs (P.y - R.y), dS = std::abs (P.y - R.y1());
                const double m = std::min (std::min (dW, dE), std::min (dN, dS));
                P.horizontal = (m == dN || m == dS);
                // an impossible door (1.5.0): it leaves the room it stands in for another room, wherever that is
                P.warp = false;
                const int lead = (int) std::lround (v[pTwist (q, twTo)]) - 1;
                if (lead >= 0 && lead < kRooms && lead != P.a && room[lead].on)
                {
                    const auto& T = room[lead];
                    P.warp = true; P.b = lead;
                    P.exitPt = { std::clamp (T.x + 0.5 * T.w + (double) v[pTwist (q, twX)], T.x + 0.3, T.x1() - 0.3), std::clamp (T.y + 0.5 * T.d + (double) v[pTwist (q, twY)], T.y + 0.3, T.y1() - 0.3) };
                }
                const double hw = 0.5 * P.width;
                P.e0 = P.horizontal ? V2 { P.x - hw, P.y } : V2 { P.x, P.y - hw };
                P.e1 = P.horizontal ? V2 { P.x + hw, P.y } : V2 { P.x, P.y + hw };
            }
        }
        // the room a point is in (kOutside when none; the first on room wins where boxes overlap)
        int roomAt (double px, double py) const { for (int r = 0; r < kRooms; ++r) if (room[r].contains (px, py)) return r; return kOutside; }
        int portalOtherSide (const Portal& P, int node) const { return P.a == node ? P.b : (P.b == node ? P.a : -1); }
    };

    // ---- openings -------------------------------------------------------------------------------------------------
    // what an opening lets through: an open one all of it, a closed one a leak (-18 dB) that keeps the lows
    inline double apertureGain (double open, double leak = 0.22) { const double o = std::clamp (open, 0.0, 1.0); return std::min (1.0, std::pow (o, 0.8) + (1.0 - o) * leak); }
    // what gets through a closed door of this kind (amplitude), and above which pitch it goes dull
    inline double doorLeak (const Portal& P) { return P.mat < 0 ? 0.22 : std::pow (10.0, -(double) kDoorLossDb[std::clamp (P.mat, 0, sk::room::kNumMaterials - 1)] / 20.0); }
    inline double doorCut (const Portal& P) { return P.mat < 0 ? 2800.0 : (double) kDoorCutHz[std::clamp (P.mat, 0, sk::room::kNumMaterials - 1)]; }   // 1.6.0: a closed door leaks -13 dB (was -18)
    // Diffraction round an edge (Maekawa): the sound that has to go round gets a path longer by delta than the straight line; the Fresnel number at 1 kHz is
    // N = 2 delta / lambda, the loss 10 log10 (3 + 20 N) dB (at most 24), eased in over the first 12 cm of delta so a line that just grazes the edge has no jump.
    // The highs lose more: the cut-off falls as the way round gets longer. delta = 0 (the line goes through the opening) is no loss.
    inline double fresnelN (double delta) { return 2.0 * std::max (delta, 0.0) / (kSound / 1000.0); }
    inline double edgeGain (double delta)
    {
        if (delta <= 1.0e-6) return 1.0;
        const double a = std::min (24.0, 10.0 * std::log10 (3.0 + 20.0 * fresnelN (delta))) * std::min (1.0, delta / 0.12);
        return std::pow (10.0, -a / 20.0);
    }
    inline double edgeIfc (double delta, double open, double closedHz = 2800.0)
    {
        const double fcDiff = std::max (700.0, 20000.0 / (1.0 + 2.5 * fresnelN (delta)));   // 1.11.1: an opening the line goes straight through (delta 0) does not darken the sound at all (it was 14 kHz, -3 dB on white noise)
        const double o = std::clamp (open, 0.0, 1.0), fc = closedHz + (fcDiff - closedHz) * o;   // closed: the leak is dull (1.6.0: 2.8 kHz, was 1.5)
        return std::max (0.0, 1.0 / (fc * fc) - 1.0 / (20000.0 * 20000.0));   // 20 kHz is where every voice already sits (airIfc): an open, straight opening adds nothing
    }

    inline double angleAt (V2 a, V2 p, V2 b)   // the turn at p: 0 = straight on, pi = back where it came from
    {
        const double ux = p.x - a.x, uy = p.y - a.y, vx = b.x - p.x, vy = b.y - p.y;
        const double lu = std::hypot (ux, uy), lv = std::hypot (vx, vy);
        if (lu < 1.0e-6 || lv < 1.0e-6) return 0.0;
        return std::acos (std::clamp ((ux * vx + uy * vy) / (lu * lv), -1.0, 1.0));
    }

    // ---- objects ---------------------------------------------------------------------------------------------------
    inline bool clipBoxXY (double bx, double by, double bx1, double by1, V2 a, V2 b, double& t0, double& t1)
    {
        t0 = 0.0; t1 = 1.0; const double dx = b.x - a.x, dy = b.y - a.y;
        const double p[4] = { -dx, dx, -dy, dy }, q[4] = { a.x - bx, bx1 - a.x, a.y - by, by1 - a.y };
        for (int i = 0; i < 4; ++i)
        {
            if (std::abs (p[i]) < 1.0e-12) { if (q[i] < 0.0) return false; continue; }
            const double t = q[i] / p[i];
            if (p[i] < 0.0) { if (t > t1) return false; t0 = std::max (t0, t); }
            else { if (t < t0) return false; t1 = std::min (t1, t); }
        }
        return t1 > t0 + 1.0e-9;
    }
    inline bool clipBox (const Room& R, V2 a, V2 b, double& t0, double& t1) { return clipBoxXY (R.x, R.y, R.x1(), R.y1(), a, b, t0, t1); }

    // What a box in the way does is not what an endless wall does: the lows pass round a pillar or a car almost untouched, the highs are shadowed, and the
    // sound goes round both sides at once. So the loss is the Maekawa number at 500 Hz (not 1 kHz), capped at 15 dB, eased in over the first 25 cm of extra
    // path, and the two sides add as power; the highs lose more through the low-pass (edgeIfc), as before. (1.4.0; before, 1 m of object cost 6 dB flat.)
    inline double objectEdgeGain (double delta, double density = 1.0)
    {
        if (delta <= 1.0e-6) return 1.0;
        const double n = 2.0 * delta / (kSound / 500.0);
        const double a = std::min (15.0, 10.0 * std::log10 (3.0 + 20.0 * n)) * std::min (1.0, delta / 0.25) * density;   // 1.7.0: a denser object shadows deeper
        return std::pow (10.0, -a / 20.0);
    }

    struct Obstruction { double extra = 0.0, gain = 1.0, ifc = 0.0; bool blocked = false; };
    // Where a box is in the way the sound either goes through it (its material's loss, dull) or round the corners (a longer way); whichever is louder wins.
    // The result is added to the route.
    inline Obstruction obstruct (const World& w, V2 a, V2 b, double lossScale, double za = 1.5, double zb = 1.5)
    {
        Obstruction r;
        for (int o = 0; o < kObstacles; ++o)
        {
            const auto& O = w.obstacle[o]; if (! O.on) continue;
            double t0, t1; if (! clipBoxXY (O.x, O.y, O.x1(), O.y1(), a, b, t0, t1)) continue;
            const double straight = dist (a, b);
            // 1.27.0: how tall it is. A line that stays above it is not stopped at all.
            const double zIn = za + (zb - za) * t0, zOut = za + (zb - za) * t1;
            if (std::min (zIn, zOut) >= O.h) continue;
            const int om = std::clamp (O.mat, 0, sk::room::kNumMaterials - 1);
            const double chord = std::clamp ((t1 - t0) * straight, 0.2, 6.0);   // 1.26.0: 6 dB more for each doubling of the way through (1.5 m: the figure as it stands)
            const double tl = kTransmissionLossDb[om] <= 0.0f ? 0.0 : std::max (0.3 * kTransmissionLossDb[om], kTransmissionLossDb[om] + 20.0 * std::log10 (chord / 1.5)) * lossScale * O.density;
            double tIfc = 0.0; const double gThrough = lossFilter (tl, kWallCutHz[om] / std::sqrt (std::max (0.25, chord / 1.5)), tIfc);
            // the corners, a little outside the box; the best one on each side of the line
            // (1.4.3: a corner only counts if there is room to go round it, in the same room as the box: a block that touches a wall, or leaves less
            // than 30 cm to it, cannot be passed on that side, and one from wall to wall cannot be passed at all, so only its material stops the sound)
            const double pad = 0.05, clear = 0.3;
            const int host = w.roomAt (O.x + 0.5 * O.w, O.y + 0.5 * O.d);
            const V2 corner[4] = { { O.x - pad, O.y - pad }, { O.x1() + pad, O.y - pad }, { O.x1() + pad, O.y1() + pad }, { O.x - pad, O.y1() + pad } };
            const V2 probe[4] = { { O.x - clear, O.y - clear }, { O.x1() + clear, O.y - clear }, { O.x1() + clear, O.y1() + clear }, { O.x - clear, O.y1() + clear } };
            double bestLen[2] = { 1e18, 1e18 };
            for (int ci = 0; ci < 4; ++ci)
            {
                if (w.roomAt (probe[ci].x, probe[ci].y) != host) continue;
                const V2 c = corner[ci];
                const double len = dist (a, c) + dist (c, b);
                const int side = ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x)) >= 0.0 ? 0 : 1;
                bestLen[side] = std::min (bestLen[side], len);
            }
            double nearLen = std::min (bestLen[0], bestLen[1]);   // 1e18 when nothing can be passed: the edge gain is then 0 and the material decides
            double p = 0.0; for (double len : bestLen) if (len < 1e17) { const double g = objectEdgeGain (len - straight, O.density); p += g * g; }
            // 1.27.0: and over the top, when it does not reach the ceiling
            const double ceiling = host >= 0 && host < kRooms ? w.room[host].h : 1.0e9;
            if (O.h < std::min (ceiling - 0.05, 1.0e8))
            {
                const double s0 = t0 * straight, s1 = t1 * straight, straight3 = std::hypot (straight, zb - za);
                const double over = std::hypot (s0, O.h - za) + (s1 - s0) + std::hypot (straight - s1, zb - O.h) - straight3;
                const double g = objectEdgeGain (over, O.density); p += g * g;
                nearLen = std::min (nearLen, straight + std::max (0.0, over));
            }
            // 1.27.0: a shadow behind things about a person's size. The two ways round a small box added up to no loss at all; in a game you expect to hear yourself step behind a pillar.
            const double shade = nearLen < 1.0e17 ? std::clamp ((nearLen - straight) / 0.06, 0.0, 1.0) * std::min (1.5, O.density) : 0.0;
            const double gEdge = std::min (1.0, std::sqrt (p)) * std::pow (10.0, -4.0 * shade / 20.0);
            r.blocked = true;
            if (gEdge >= gThrough && nearLen < 1.0e17) { r.extra += nearLen - straight; r.gain *= gEdge; r.ifc += edgeIfc (nearLen - straight, 1.0) + shade * std::max (0.0, 1.0 / (3500.0 * 3500.0) - 1.0 / (20000.0 * 20000.0)); }
            else { r.gain *= gThrough; r.ifc += tIfc; }
        }
        return r;
    }

    // ---- routes ----------------------------------------------------------------------------------------------------
    struct Route
    {
        bool ok = false;
        int n = 0;                 // portals passed
        int portalIdx[3] = { -1, -1, -1 };
        V2 pt[3];                  // where the sound goes through each opening (the straight crossing, or the nearest jamb)
        V2 out[3];                 // where it comes out of each (the same point, except through an impossible door: its exit)
        double len = 0.0;          // 2D length of the whole way, detours round objects included
        double gain = 1.0;         // openings, edges and objects
        double ifc = 0.0;          // sum of 1/fc^2 from bends, leaks and objects
        double score = 0.0;        // gain / length: which route is the louder
        V2 firstFromEnd;           // the point the end sees the sound arrive from (the last opening; the start itself when n = 0)
        double bendAtEnd = 0.0;
    };

    // where the leg prev -> next goes through the opening of portal P: the crossing of the line where it falls inside the jambs, else the nearer jamb
    inline V2 passPoint (const Portal& P, V2 prev, V2 next)
    {
        const V2 c { P.x, P.y };
        const double dx = next.x - prev.x, dy = next.y - prev.y;
        if (P.horizontal)
        {
            if (std::abs (dy) < 1.0e-9) return c;
            const double t = (P.y - prev.y) / dy; if (t < 0.0 || t > 1.0) return c;
            const double x = prev.x + t * dx; return { std::clamp (x, P.e0.x, P.e1.x), P.y };
        }
        if (std::abs (dx) < 1.0e-9) return c;
        const double t = (P.x - prev.x) / dx; if (t < 0.0 || t > 1.0) return c;
        const double y = prev.y + t * dy; return { P.x, std::clamp (y, P.e0.y, P.e1.y) };
    }

    // the best routes (distinct portal sets, at most maxOut: 2 unless asked for more, up to 3) from a point in node A to a point in node B; same node: the straight line. Returns how many.
    inline int findRoutes (const World& w, V2 from, int nodeA, V2 to, int nodeB, Route* out, double lossScale, int maxOut = 2, double za = 1.5, double zb = 1.5)
    {
        Route cand[24]; int nc = 0;
        auto consider = [&] (int n, const int* idx)
        {
            if (nc >= 24) return;
            Route r; r.n = n; r.ok = true;
            // which way each opening is taken: an impossible door is entered at its door and left at its exit, or the other way round
            bool wp[3] = { false, false, false };
            { int node = nodeA; for (int k = 0; k < n; ++k) { const Portal& P = w.portal[idx[k]]; wp[k] = P.warp; r.portalIdx[k] = idx[k];
                                 r.pt[k] = P.warp && node == P.b ? P.exitPt : V2 { P.x, P.y }; r.out[k] = P.warp ? (node == P.b ? V2 { P.x, P.y } : P.exitPt) : r.pt[k]; node = w.portalOtherSide (P, node); } }
            for (int it = 0; it < 3; ++it)   // where the sound goes through each opening depends on its neighbours: settle it
                for (int k = 0; k < n; ++k)
                {
                    if (wp[k]) continue;   // an impossible door is a point: nothing to settle
                    const V2 prev = k == 0 ? from : r.out[k - 1], next = k == n - 1 ? to : r.pt[k + 1];
                    r.pt[k] = passPoint (w.portal[idx[k]], prev, next); r.out[k] = r.pt[k];
                }
            V2 prev = from; r.len = 0.0; r.gain = 1.0; r.ifc = 0.0;
            for (int k = 0; k < n; ++k)
            {
                const Portal& P = w.portal[idx[k]];
                const V2 next = (k + 1 < n) ? r.pt[k + 1] : to;
                const double delta = wp[k] ? 0.0 : dist (prev, r.pt[k]) + dist (r.pt[k], next) - dist (prev, next);   // 0 where the line goes through the opening
                const auto ob = obstruct (w, prev, r.pt[k], lossScale, k == 0 ? za : 0.5 * (za + zb), 0.5 * (za + zb));
                r.len += dist (prev, r.pt[k]) + ob.extra; r.gain *= apertureGain (P.open, doorLeak (P)) * edgeGain (delta) * ob.gain; r.ifc += edgeIfc (delta, P.open, doorCut (P)) + ob.ifc;
                prev = r.out[k];   // through an impossible door the way goes on from its exit: nothing is counted between the two
            }
            const auto ob = obstruct (w, prev, to, lossScale, n == 0 ? za : 0.5 * (za + zb), zb);
            r.len += dist (prev, to) + ob.extra; r.gain *= ob.gain; r.ifc += ob.ifc;
            r.firstFromEnd = n > 0 ? r.out[n - 1] : from;
            r.bendAtEnd = n > 0 ? angleAt (n > 1 ? r.out[n - 2] : from, r.out[n - 1], to) : 0.0;
            r.score = r.gain / std::max (1.0, r.len);
            cand[nc++] = r;
        };
        if (nodeA == nodeB) { consider (0, nullptr); }
        else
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
        if (maxOut <= 2)
        {
            int best = -1, second = -1;
            for (int i = 0; i < nc; ++i)
            {
                if (best < 0 || cand[i].score > cand[best].score) { second = best; best = i; }
                else if (second < 0 || cand[i].score > cand[second].score) second = i;
            }
            int n = 0;
            if (best >= 0) out[n++] = cand[best];
            if (second >= 0 && maxOut >= 2) out[n++] = cand[second];
            return n;
        }
        // more than two: the best first, each next the best of the rest (the first of equals wins, as above)
        bool used[24] = {};
        int n = 0;
        for (; n < std::min (maxOut, 3); ++n)
        {
            int b = -1;
            for (int i = 0; i < nc; ++i) if (! used[i] && (b < 0 || cand[i].score > cand[b].score)) b = i;
            if (b < 0) break;
            used[b] = true; out[n] = cand[b];
        }
        return n;
    }

    // ---- through the walls ------------------------------------------------------------------------------------------
    // transmission loss (dB) of the straight line between two points: every wall it crosses, by the material of that room's walls
    inline double wallLossDb (const World& w, V2 a, V2 b, double scale, double* ifcOut = nullptr, double* gainOut = nullptr, int* crossedOut = nullptr)
    {
        // Every wall the line crosses, by the material of the room it belongs to. Two rooms side by side share one wall: where the way out of one and
        // the way into the next are within 60 cm of each other it is one wall, and the heavier of the two counts (1.4.3: both were counted, so two
        // plaster rooms lost 64 dB and two stone rooms 90).
        struct Cross { double t, loss, cut; };
        Cross xs[2 * kRooms]; int n = 0;
        for (int r = 0; r < kRooms; ++r)
        {
            if (! w.room[r].on) continue;
            double t0, t1; if (! clipBox (w.room[r], a, b, t0, t1)) continue;
            const bool aIn = w.room[r].contains (a.x, a.y), bIn = w.room[r].contains (b.x, b.y);
            const int m = std::clamp (w.room[r].wall, 0, sk::room::kNumMaterials - 1);
            const double loss = kTransmissionLossDb[m] <= 0.0f ? 0.0 : std::max (0.3 * kTransmissionLossDb[m], kTransmissionLossDb[m] + 20.0 * std::log10 (w.room[r].thick));   // 1.26.0: the mass law, 6 dB a doubling; even a thin wall stops something
            const double cut = kWallCutHz[m] / std::sqrt (w.room[r].thick);
            if (! aIn) xs[n++] = { t0, loss, cut };
            if (! bIn) xs[n++] = { t1, loss, cut };
        }
        std::sort (xs, xs + n, [] (const Cross& p, const Cross& q) { return p.t < q.t; });
        const double len = std::max (dist (a, b), 1.0e-6);
        double tl = 0.0, gain = 1.0, ifc = 0.0;
        for (int i = 0; i < n;)
        {
            double heavy = xs[i].loss, cut = xs[i].cut; int j = i + 1;
            while (j < n && (xs[j].t - xs[i].t) * len < 0.6) { if (xs[j].loss > heavy) { heavy = xs[j].loss; cut = xs[j].cut; } ++j; }
            tl += heavy; gain *= lossFilter (heavy * scale, cut, ifc); i = j;
        }
        if (ifcOut != nullptr) *ifcOut = ifc;
        if (crossedOut != nullptr) *crossedOut = n;
        if (gainOut != nullptr) *gainOut = gain;
        return tl * scale;
    }
}
}
