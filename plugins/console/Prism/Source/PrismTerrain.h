#pragma once

// The terrain's world, and the stone of 4.0 and 4.1 ("Old Stone": sessions saved before 4.2 keep it; the new one is in PrismStone.h).
// Hailstone's ground: a stone thrown over a line the user drew. Plain C++, no allocation, bounded work (a few thousand
// operations), exact: every flight is a parabola and every landing is solved, not stepped, so the same settings give the same times
// on every machine and at every sample rate, and it may run on the audio thread.
//
// The world is 4 m wide. The ground is kGround points joined by straight lines. The stone flies, bounces (Bounce = the share of the
// speed into the ground that comes back), slides or rolls when a bounce is too small to hear, leaves an edge, strikes the next slope.
// Every strike is an impact. The flights are kept too (Leg), so the window can draw the stone where the sound says it is.

#include <algorithm>
#include <cmath>

namespace prm
{
    constexpr int kEchoes = 16;
    constexpr int kGround = 24;
    constexpr double kWorldW = 4.0, kGroundH = 1.0, kSkyH = 1.5;   // metres: the width, a ground point at 100 %, the top of the plate
    constexpr double kMaxSeconds = 6.0;                              // no echo is later than this

    struct Impact { double t = 0, x = 0, y = 0, v = 0; bool wall = false; };       // v: the speed into the ground, m/s
    struct Leg { double t0 = 0, t1 = 0, x = 0, y = 0, vx = 0, vy = 0, ax = 0, ay = 0; };   // position at t: p + v (t - t0) + a (t - t0)^2 / 2

    struct Throw
    {
        double ground[kGround] = {};   // 0..1
        double x = 0.1, y = 0.8;       // 0..1 of the world, of the sky
        double speed = 3.0, angle = 0.0;   // m/s; degrees, 0 = to the right, 90 = up
        double gravity = 1.0;          // g
        double bounce = 0.7;           // 0..1
        bool walls = true;
    };

    struct Flight
    {
        static constexpr int kLegs = 96;
        Impact hit[kEchoes]; int hits = 0;
        Leg leg[kLegs]; int legs = 0;
        double end = 0.0;              // when the stone comes to rest or leaves

        // where the stone is at t (false: before the throw or after the end)
        bool at (double t, double& x, double& y) const
        {
            if (legs == 0 || t < 0.0) return false;
            int i = 0; while (i < legs - 1 && t > leg[i].t1) ++i;
            const auto& l = leg[i];
            const double u = std::min (t, l.t1) - l.t0;
            x = l.x + l.vx * u + 0.5 * l.ax * u * u; y = l.y + l.vy * u + 0.5 * l.ay * u * u;
            return t <= end;
        }
    };

    inline double groundX (int i) { return kWorldW * i / (kGround - 1); }
    inline double groundAt (const Throw& th, double x)
    {
        const double p = std::max (0.0, std::min (1.0, x / kWorldW)) * (kGround - 1);
        const int i = std::min (kGround - 2, (int) p);
        return kGroundH * (th.ground[i] + (th.ground[i + 1] - th.ground[i]) * (p - i));
    }

    inline void fly (const Throw& th, Flight& f)
    {
        f.hits = f.legs = 0; f.end = 0.0;
        const double g = 9.81 * std::max (0.02, th.gravity), e = std::max (0.0, std::min (0.97, th.bounce));
        const double still = g * 0.0025;          // a bounce shorter than 5 ms is no longer a bounce
        const double mu = 0.12, grip = 0.94;      // sliding friction; the speed along the ground kept by a strike
        double gy[kGround]; for (int i = 0; i < kGround; ++i) gy[i] = kGroundH * std::max (0.0, std::min (1.0, th.ground[i]));
        const double dx = kWorldW / (kGround - 1);
        double t = 0.0, x = std::max (0.001, std::min (0.999, th.x)) * kWorldW;
        double y = std::max (groundAt (th, x) + 0.02, th.y * kSkyH);
        const double an = th.angle * 3.14159265358979323846 / 180.0;
        double vx = th.speed * std::cos (an), vy = th.speed * std::sin (an);
        bool sliding = false; int seg = 0; double vt = 0.0;   // sliding: the segment and the speed along it (+ = right)

        auto strike = [&] (double v, bool wall)
        {
            if (f.hits < kEchoes) f.hit[f.hits++] = { t, x, y, v, wall };
        };
        auto addLeg = [&] (double dur, double ax, double ay)
        {
            if (f.legs < Flight::kLegs) f.leg[f.legs++] = { t, t + dur, x, y, vx, vy, ax, ay };
            x += vx * dur + 0.5 * ax * dur * dur; y += vy * dur + 0.5 * ay * dur * dur;
            vx += ax * dur; vy += ay * dur; t += dur;
        };
        // the stone meets segment k: bounce off it, or start to slide along it
        auto meet = [&] (int k)
        {
            const double s = (gy[k + 1] - gy[k]) / dx, n = std::sqrt (1.0 + s * s);
            const double vn = (-s * vx + vy) / n;       // into the ground: negative
            double along = (vx + s * vy) / n;
            if (-vn > still) { strike (-vn, false); along *= grip; }
            const double up = -vn * e;
            seg = k;
            if (up > still) { sliding = false; vx = (along - s * up) / n; vy = (s * along + up) / n; }
            else { sliding = true; vt = along; }
        };

        for (int step = 0; step < Flight::kLegs && f.hits < kEchoes && t < kMaxSeconds; ++step)
        {
            if (! sliding)
            {
                // the first downward crossing of any segment's line inside that segment; a wall may come first
                double best = 1.0e9; int bk = -1; bool wall = false;
                for (int k = 0; k < kGround - 1; ++k)
                {
                    const double x0 = k * dx, s = (gy[k + 1] - gy[k]) / dx;
                    const double c = y - gy[k] - s * (x - x0), b = vy - s * vx, disc = b * b + 2.0 * g * c;
                    if (disc < 0.0) continue;
                    const double tt = (b + std::sqrt (disc)) / g;   // the later root: where the height over the line falls through zero
                    if (tt < 1.0e-7 || tt >= best) continue;
                    const double xx = x + vx * tt;
                    if (xx >= x0 - 1.0e-9 && xx <= x0 + dx + 1.0e-9) { best = tt; bk = k; }
                }
                if (std::abs (vx) > 1.0e-9)
                {
                    const double tw = ((vx > 0.0 ? kWorldW : 0.0) - x) / vx;
                    if (tw >= 0.0 && tw < best) { best = tw; wall = true; }
                }
                if (best > 1.0e8) break;
                if (t + best > kMaxSeconds) { addLeg (kMaxSeconds - t, 0.0, -g); break; }
                addLeg (best, 0.0, -g);
                if (wall)
                {
                    if (! th.walls) break;               // over the edge and gone
                    const double v = std::abs (vx);
                    if (v > still) strike (v, true);
                    vx = -vx * std::max (0.3, e); x = std::max (1.0e-6, std::min (kWorldW - 1.0e-6, x));
                    if (std::abs (vx) < 0.02) vx = 0.0;
                }
                else { y = std::max (y, gy[bk] + (gy[bk + 1] - gy[bk]) / dx * (x - bk * dx)); meet (bk); }
            }
            else
            {
                const double s = (gy[seg + 1] - gy[seg]) / dx, n = std::sqrt (1.0 + s * s);
                if (std::abs (vt) < 1.0e-6)
                {
                    if (std::abs (s) <= mu * 1.05) break;     // at rest
                    vt = s > 0.0 ? -1.0e-6 : 1.0e-6;
                }
                const double dir = vt > 0.0 ? 1.0 : -1.0, a = -g * s / n - dir * mu * g / n;
                const double dist = std::max (0.0, (dir > 0.0 ? (seg + 1) * dx - x : x - seg * dx)) * n;   // to the end of this slope
                const double v0 = std::abs (vt), ad = a * dir;
                double te;
                const double disc = v0 * v0 + 2.0 * ad * dist;
                const bool stops = ad < 0.0 && disc < 0.0;
                if (stops) te = -v0 / ad;
                else te = std::abs (ad) < 1.0e-9 ? dist / v0 : 2.0 * dist / (v0 + std::sqrt (std::max (0.0, disc)));
                vx = vt / n; vy = s * vt / n;
                if (t + te > kMaxSeconds) { addLeg (kMaxSeconds - t, a / n, s * a / n); break; }
                addLeg (te, a / n, s * a / n);
                vt += a * te;
                if (stops)
                {
                    vt = 0.0;
                    if (std::abs (s) <= mu * 1.05) break;     // it has come to rest here
                    continue;                                 // it rolls back down
                }
                const int nk = seg + (dir > 0.0 ? 1 : -1);
                if (nk < 0 || nk >= kGround - 1)
                {
                    if (! th.walls) break;
                    x = dir > 0.0 ? kWorldW - 1.0e-6 : 1.0e-6;
                    if (std::abs (vx) > still) strike (std::abs (vx), true);
                    vt = -vt * std::max (0.3, e);
                    if (std::abs (vt) < 0.05) break;
                    continue;
                }
                const double s2 = (gy[nk + 1] - gy[nk]) / dx;
                x = (dir > 0.0 ? nk : nk + 1) * dx + dir * 1.0e-7; y = gy[dir > 0.0 ? nk : nk + 1];
                if ((s2 - s) * dir < -1.0e-9) { sliding = false; y += 1.0e-9; }    // the ground falls away: it flies off the edge
                else meet (nk);                                                   // the ground rises: it strikes it
            }
        }
        f.end = t;
    }
}
