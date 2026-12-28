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
        double onWall = 0.0;       // where that wall is (y or x): the door may stand up to 40 cm off it
        V2 atWall (V2 p) const { return horizontal ? V2 { p.x, onWall } : V2 { onWall, p.y }; }
        double area() const { return width * height; }
        V2 pointIn (int node) const { return warp && node == b ? exitPt : V2 { x, y }; }   // where the door is, as seen from a room
    };
    struct Obstacle { bool on = false; double h = 1.0e9; double x = 0, y = 0, w = 1, d = 1; int mat = 0; double density = 1.0;
                      double x1() const { return x + w; } double y1() const { return y + d; } };

    // 1.29.0: what stands in the way in one node (outdoors: the rooms; in a room: the rooms drawn wholly inside it), and which of its corners see each other
    struct Nav
    {
        struct Box { double x0, y0, x1, y1; };
        int nb = 0, np = 0, rooms[kRooms] = {}, nr = 0;
        Box box[kRooms + kRooms * (kRooms - 1) / 2];   // the rooms, then the seams between rooms that touch
        V2 pt[4 * kRooms]; bool sees[4 * kRooms][4 * kRooms] = {};
        bool hits (V2 a, V2 b) const;
        bool inside (V2 p) const { for (int i = 0; i < nb; ++i) if (p.x > box[i].x0 && p.x < box[i].x1 && p.y > box[i].y0 && p.y < box[i].y1) return true; return false; }
    };
    // A way round (and over) the rooms between two points
    struct Around { bool blocked = false; double gain = 1.0, ifc = 0.0, extra = 0.0; V2 from; int room = -1; unsigned met = 0; };   // met: every room the line meets, a bit each

    struct World
    {
        Room room[kRooms];
        Portal portal[kPortals];
        Obstacle obstacle[kObstacles];
        Nav nav[kRooms + 1];
        struct Memo { bool ok = false; int node = 0; double k[6] = {}; Around r; };
        mutable Memo memo[256];  // the ways round worked out for these rooms: most legs do not move from one control step to the next (one thread uses a World)
        double navKey[kRooms * 7] = {}; bool navOk = false;
        void buildNav();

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
                P.onWall = P.horizontal ? (dN <= dS ? R.y : R.y1()) : (dW <= dE ? R.x : R.x1());
            }
            buildNav();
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

    // ---- rooms in the way (1.29.0) ---------------------------------------------------------------------------------------
    // A whole room between two points that are both outside it. Before, the line between them was never tested against rooms: outdoors, a house between you and
    // a sound changed nothing. Now the sound goes round it on both sides (the shortest way past the corners of every room it meets) and over the roof. Each way
    // loses what an edge takes (Maekawa) at 250 Hz and at 2 kHz, eased in over the first 12 cm of detour; the ways add as power, and the level and the low-pass
    // are set to give both figures. What comes through the walls is the wall voice's business, as before. Rooms that touch (30 cm) are one building.
    // Not in the way: a room with open-air walls, a room that overlaps the one the leg is in without lying wholly inside it, and any room that holds an end of the leg.
    inline bool Nav::hits (V2 a, V2 b) const
    {
        const double L = dist (a, b); double t0, t1;
        for (int i = 0; i < nb; ++i) if (clipBoxXY (box[i].x0, box[i].y0, box[i].x1, box[i].y1, a, b, t0, t1) && (t1 - t0) * L > 0.005) return true;
        return false;
    }
    inline void World::buildNav()
    {
        double key[kRooms * 7];
        for (int r = 0; r < kRooms; ++r) { const auto& R = room[r]; const double k[7] = { R.on ? 1.0 : 0.0, R.x, R.y, R.w, R.d, R.h, (double) R.wall }; std::copy (k, k + 7, key + 7 * r); }
        if (navOk && std::equal (key, key + kRooms * 7, navKey)) return;   // (you, a source or a door moved: the rooms stand where they stood)
        std::copy (key, key + kRooms * 7, navKey); navOk = true;
        for (auto& m : memo) m.ok = false;
        for (int node = 0; node <= kRooms; ++node)
        {
            Nav& N = nav[node]; N.nb = N.np = N.nr = 0;
            if (node < kRooms && ! room[node].on) continue;
            for (int r = 0; r < kRooms; ++r)
            {
                const auto& R = room[r];
                if (r == node || ! R.on || kTransmissionLossDb[std::clamp (R.wall, 0, sk::room::kNumMaterials - 1)] <= 0.0f) continue;
                if (node < kRooms) { const auto& H = room[node]; if (R.x < H.x - 1.0e-6 || R.y < H.y - 1.0e-6 || R.x1() > H.x1() + 1.0e-6 || R.y1() > H.y1() + 1.0e-6 || R.w * R.d >= H.w * H.d) continue; }
                const double e = 0.01;
                N.rooms[N.nr++] = r; N.box[N.nb++] = { R.x + e, R.y + e, R.x1() - e, R.y1() - e };
            }
            for (int i = 0; i < N.nr; ++i) for (int k = i + 1; k < N.nr; ++k)
            {
                const auto& A = room[N.rooms[i]]; const auto& B = room[N.rooms[k]];
                const double x0 = std::max (A.x, B.x), x1 = std::min (A.x1(), B.x1()), y0 = std::max (A.y, B.y), y1 = std::min (A.y1(), B.y1());   // (x0 > x1: the gap between them)
                if (x0 - x1 > 0.3 || y0 - y1 > 0.3) continue;
                if (x1 - x0 < 0.1 && y1 - y0 < 0.1) continue;   // corner to corner: no wall is shared
                const double p = 0.04; Nav::Box b { std::min (x0, x1), std::min (y0, y1), std::max (x0, x1), std::max (y0, y1) };
                if (x1 - x0 < 0.1) { b.x0 -= p; b.x1 += p; b.y0 += 0.01; b.y1 -= 0.01; } else if (y1 - y0 < 0.1) { b.y0 -= p; b.y1 += p; b.x0 += 0.01; b.x1 -= 0.01; } else continue;   // (they overlap: the two boxes meet already)
                N.box[N.nb++] = b;
            }
            for (int i = 0; i < N.nr; ++i)
            {
                const auto& R = room[N.rooms[i]]; const double c = 0.3;   // (the corners themselves; in a room, only where 30 cm are left to pass)
                const V2 corner[4] = { { R.x, R.y }, { R.x1(), R.y }, { R.x1(), R.y1() }, { R.x, R.y1() } }, probe[4] = { { R.x - c, R.y - c }, { R.x1() + c, R.y - c }, { R.x1() + c, R.y1() + c }, { R.x - c, R.y1() + c } };
                for (int k = 0; k < 4; ++k) if (! N.inside (corner[k]) && (node == kRooms || room[node].contains (probe[k].x, probe[k].y))) N.pt[N.np++] = corner[k];
            }
            for (int i = 0; i < N.np; ++i) for (int k = i; k < N.np; ++k) N.sees[i][k] = N.sees[k][i] = i != k && ! N.hits (N.pt[i], N.pt[k]);
        }
    }

    inline double edgeLossDb (double delta, double hz)
    { return std::min (hz < 500.0 ? 20.0 : 25.0, 10.0 * std::log10 (3.0 + 40.0 * std::max (delta, 0.0) * hz / kSound)) * std::clamp (delta / 0.12, 0.0, 1.0); }

    inline Around findAround (const World& w, int node, V2 a, V2 b, double za, double zb)
    {
        Around r; r.from = a;
        const Nav& N = w.nav[node];
        const double L = dist (a, b);
        if (N.nb == 0 || L < 1.0e-6 || N.inside (a) || N.inside (b)) return r;
        // the rooms the line meets, by the height it has there; and the way over their roofs (the taut string in the upright plane through both points)
        struct U { double s, z; }; constexpr int kUp = 2 * (int) (sizeof (N.box) / sizeof (N.box[0])) + 2; U up[kUp]; int nu = 0; up[nu++] = { 0.0, za };
        double uc = 0.0, chord = 0.0, roofTop = 0.0;
        for (int i = 0; i < N.nb; ++i)
        {
            double t0, t1; const auto& B = N.box[i];
            if (! clipBoxXY (B.x0, B.y0, B.x1, B.y1, a, b, t0, t1) || (t1 - t0) * L <= 0.005) continue;
            double h = 1.0e9; int rm = -1;
            if (i < N.nr) { rm = N.rooms[i]; h = w.room[rm].h; }
            else for (int k = 0; k < N.nr; ++k) { const auto& R = w.room[N.rooms[k]]; if (R.x < B.x1 && R.x1() > B.x0 && R.y < B.y1 && R.y1() > B.y0) { h = std::min (h, R.h); rm = N.rooms[k]; } }   // a seam is as low as the lower of its rooms
            if (std::min (za + (zb - za) * t0, za + (zb - za) * t1) >= h) continue;
            if (rm >= 0) r.met |= 1u << rm;
            r.blocked = true; roofTop = std::max (roofTop, h);
            if (t1 - t0 > chord) { chord = t1 - t0; uc = 0.5 * (t0 + t1) * L; r.room = rm; }
            up[nu++] = { t0 * L, h }; up[nu++] = { t1 * L, h };
        }
        if (! r.blocked) return r;
        // round it: the shortest way that passes the thickest room on the one side, and on the other
        constexpr int kMax = 4 * kRooms + 2;
        const int A = N.np, Bn = N.np + 1, n = N.np + 2;
        double u[kMax], v[kMax]; bool sa[kMax] = {}, sb[kMax] = {};
        const double ux = (b.x - a.x) / L, uy = (b.y - a.y) / L;
        auto at = [&] (int i) { return i == A ? a : i == Bn ? b : N.pt[i]; };
        for (int i = 0; i < n; ++i) { const V2 p = at (i); u[i] = (p.x - a.x) * ux + (p.y - a.y) * uy; v[i] = (p.y - a.y) * ux - (p.x - a.x) * uy; }
        for (int i = 0; i < N.np; ++i) { sa[i] = ! N.hits (a, N.pt[i]); sb[i] = ! N.hits (N.pt[i], b); }
        double p250 = 0.0, p2k = 0.0, best = 1.0e18, vx = 0.0, vy = 0.0;
        auto add = [&] (double delta, V2 last)
        {
            const double g1 = std::pow (10.0, -edgeLossDb (delta, 250.0) / 10.0), g2 = std::pow (10.0, -edgeLossDb (delta, 2000.0) / 10.0), dl = std::max (dist (last, b), 1.0e-6);
            p250 += g1; p2k += g2; vx += g1 * g1 * (last.x - b.x) / dl; vy += g1 * g1 * (last.y - b.y) / dl; best = std::min (best, delta);   // it comes from where most of it comes from
        };
        for (int side = 0; side < 2; ++side)
        {
            auto open = [&] (int i, int k)   // a step may not pass the room on the other side
            {
                if ((u[i] < uc) == (u[k] < uc)) return true;
                const double cross = v[i] + (v[k] - v[i]) * (uc - u[i]) / (u[k] - u[i]);
                return side == 0 ? cross > 0.0 : cross < 0.0;
            };
            double d[kMax]; int from[kMax]; bool done[kMax] = {};
            for (int i = 0; i < n; ++i) { d[i] = 1.0e18; from[i] = -1; }
            d[A] = 0.0;
            for (;;)
            {
                int c = -1; for (int i = 0; i < n; ++i) if (! done[i] && d[i] < 1.0e17 && (c < 0 || d[i] < d[c])) c = i;
                if (c < 0 || c == Bn) break;
                done[c] = true;
                for (int k = 0; k < n; ++k)
                {
                    if (done[k] || k == A || (c == A && k == Bn)) continue;
                    if (! (c == A ? sa[k] : k == Bn ? sb[c] : N.sees[c][k]) || ! open (c, k)) continue;
                    const double nd = d[c] + dist (at (c), at (k)); if (nd < d[k]) { d[k] = nd; from[k] = c; }
                }
            }
            if (d[Bn] < 1.0e17) add (std::max (0.0, d[Bn] - L), at (from[Bn]));
        }
        const double ceiling = node < kRooms ? w.room[node].h : 1.0e9;
        if (roofTop < ceiling - 0.05)
        {
            up[nu++] = { L, zb };
            std::sort (up + 1, up + nu - 1, [] (const U& p, const U& q) { return p.s < q.s; });
            U hull[kUp]; int nh = 0;
            for (int i = 0; i < nu; ++i)
            {
                while (nh >= 2 && (hull[nh - 1].z - hull[nh - 2].z) * (up[i].s - hull[nh - 2].s) <= (up[i].z - hull[nh - 2].z) * (hull[nh - 1].s - hull[nh - 2].s)) --nh;
                hull[nh++] = up[i];
            }
            double len = 0.0; for (int i = 1; i < nh; ++i) len += std::hypot (hull[i].s - hull[i - 1].s, hull[i].z - hull[i - 1].z);
            add (std::max (0.0, len - std::hypot (L, zb - za)), a);
        }
        if (best > 1.0e17) { r.gain = 0.0; return r; }   // from wall to wall and up to the ceiling: only what comes through it
        const double g250 = std::min (1.0, std::sqrt (p250)), g2k = std::min (g250, std::sqrt (p2k)), q = std::max (g2k / g250, 0.05);
        const double k = (1.0 - q) / std::max (4.0 * q - 0.0625, 0.01);   // 1 / fc^2 (kHz) of the two one-poles that give q between 250 Hz and 2 kHz
        r.gain = std::min (1.0, g250 * (1.0 + 0.0625 * k)); r.ifc = k * 1.0e-6; r.extra = best;
        const double vl = std::hypot (vx, vy);
        if (vl > 1.0e-9) r.from = { b.x + vx / vl * std::max (1.0, L), b.y + vy / vl * std::max (1.0, L) };
        return r;
    }
    inline Around aroundRooms (const World& w, int node, V2 a, V2 b, double za, double zb)
    {
        if (node < 0 || node > kRooms || w.nav[node].nb == 0) { Around r; r.from = a; return r; }
        const double k[6] = { a.x, a.y, b.x, b.y, za, zb };
        double h = (double) node; for (double x : k) h = h * 1.37 + x * 7.13;
        auto& m = w.memo[(size_t) ((long long) std::floor (std::abs (std::isfinite (h) ? std::min (std::abs (h), 1.0e12) : 0.0) * 16.0) & 255)];
        if (m.ok && m.node == node && std::equal (k, k + 6, m.k)) return m.r;
        m.ok = true; m.node = node; std::copy (k, k + 6, m.k);
        return m.r = findAround (w, node, a, b, za, zb);
    }

    // Where + ROOM puts a room of w x d metres near (x, y): the nearest place (half metres) with nobody within 40 cm of a wall line. A wall exactly on you counts as inside.
    inline V2 clearSpot (V2 at, double w, double d, const V2* who, int n)
    {
        V2 best = at; double bd = 1.0e18;
        for (int i = -6; i <= 6; ++i) for (int k = -6; k <= 6; ++k)
        {
            const V2 p { at.x + 0.5 * i, at.y + 0.5 * k }; const double away = std::hypot (0.5 * i, 0.5 * k); if (away >= bd - 1.0e-9) continue;
            bool ok = true;
            for (int j = 0; j < n && ok; ++j)
            {
                const double in = std::min (std::min (who[j].x - p.x, p.x + w - who[j].x), std::min (who[j].y - p.y, p.y + d - who[j].y));   // how far inside (under 0: outside)
                ok = std::abs (in) >= 0.4;
            }
            if (ok) { best = p; bd = away; }
        }
        return best;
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
        int round = -1;            // the room it goes round on its last leg (-1: none)
        unsigned met = 0;          // every room in the way on that leg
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
            bool wp[3] = { false, false, false }; int legNode[3] = { nodeA, nodeA, nodeA };
            { int node = nodeA; for (int k = 0; k < n; ++k) { legNode[k] = node; const Portal& P = w.portal[idx[k]]; wp[k] = P.warp; r.portalIdx[k] = idx[k];
                                 r.pt[k] = P.warp && node == P.b ? P.exitPt : V2 { P.x, P.y }; r.out[k] = P.warp ? (node == P.b ? V2 { P.x, P.y } : P.exitPt) : r.pt[k]; node = w.portalOtherSide (P, node); } }
            for (int it = 0; it < 3; ++it)   // where the sound goes through each opening depends on its neighbours: settle it
                for (int k = 0; k < n; ++k)
                {
                    if (wp[k]) continue;   // an impossible door is a point: nothing to settle
                    const V2 prev = k == 0 ? from : r.out[k - 1], next = k == n - 1 ? to : r.pt[k + 1];
                    r.pt[k] = passPoint (w.portal[idx[k]], prev, next); r.out[k] = r.pt[k];
                }
            V2 prev = from, prevW = from; r.len = 0.0; r.gain = 1.0; r.ifc = 0.0;   // (prevW: the same place on the wall itself, for the rooms in the way)
            auto rooms = [&] (int node, V2 a, V2 b, double z0, double z1) { const auto rb = aroundRooms (w, node, a, b, z0, z1); if (rb.blocked) { r.len += rb.extra; r.gain *= rb.gain; r.ifc += rb.ifc; } return rb; };
            for (int k = 0; k < n; ++k)
            {
                const Portal& P = w.portal[idx[k]];
                const V2 next = (k + 1 < n) ? r.pt[k + 1] : to;
                const double delta = wp[k] ? 0.0 : dist (prev, r.pt[k]) + dist (r.pt[k], next) - dist (prev, next);   // 0 where the line goes through the opening
                const auto ob = obstruct (w, prev, r.pt[k], lossScale, k == 0 ? za : 0.5 * (za + zb), 0.5 * (za + zb));
                r.len += dist (prev, r.pt[k]) + ob.extra; r.gain *= apertureGain (P.open, doorLeak (P)) * edgeGain (delta) * ob.gain; r.ifc += edgeIfc (delta, P.open, doorCut (P)) + ob.ifc;
                rooms (legNode[k], prevW, wp[k] && legNode[k] == P.b ? r.pt[k] : P.atWall (r.pt[k]), k == 0 ? za : 0.5 * (za + zb), 0.5 * (za + zb));
                prevW = wp[k] && legNode[k] != P.b ? r.out[k] : P.atWall (r.out[k]);
                prev = r.out[k];   // through an impossible door the way goes on from its exit: nothing is counted between the two
            }
            const auto ob = obstruct (w, prev, to, lossScale, n == 0 ? za : 0.5 * (za + zb), zb);
            r.len += dist (prev, to) + ob.extra; r.gain *= ob.gain; r.ifc += ob.ifc;
            r.firstFromEnd = n > 0 ? r.out[n - 1] : from;
            { const auto rb = rooms (nodeB, prevW, to, n == 0 ? za : 0.5 * (za + zb), zb); if (rb.blocked) { r.round = rb.room; r.met = rb.met; if (rb.gain > 0.0) r.firstFromEnd = rb.from; } }
            r.bendAtEnd = n > 0 ? angleAt (n > 1 ? r.out[n - 2] : from, r.out[n - 1], to) : 0.0;
            r.score = r.gain / std::max (1.0, r.len);
            cand[nc++] = r;
        };
        if (nodeA == nodeB)
        {
            consider (0, nullptr);
            if (cand[0].round >= 0)   // a room is in the way: in by one of its doors and out by another is a way too
                for (int i = 0; i < kPortals; ++i) for (int j = 0; j < kPortals; ++j)
                {
                    if (i == j || ! w.portal[i].on || ! w.portal[j].on) continue;
                    const int mid = w.portalOtherSide (w.portal[i], nodeA);
                    if (mid < 0 || mid >= kRooms || mid == nodeA || (cand[0].met >> mid & 1u) == 0 || w.portalOtherSide (w.portal[j], mid) != nodeB) continue;
                    const int idx[2] = { i, j }; consider (2, idx);
                }
        }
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
