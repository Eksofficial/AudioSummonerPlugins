#pragma once

// Prism's stone (4.2): a body with a size, a shape and a spin, thrown over the ground the user drew. Plain C++, no allocation.
//
// The stone is a rounded seven-sided body: how far it reaches in a direction is h = (1 - s) R + s max (r_i cos), s = Shape. In the air it is exact (a
// parabola and a steady spin); a contact is found by steps that cannot pass through the ground and a bisection to under a microsecond.
// An impact is a rigid body's: restitution that falls with the speed, Coulomb friction, and the lever arm of the corner that touches, on
// ground whose small bumps lean against the way the stone travels. Everything is rounded to a millionth after every impact, so the last
// bits of a machine's arithmetic cannot grow into other echoes.
//
// A throw costs 0.1 to 0.8 ms, too much for the moment of a hit: the engine lets a Flyer run a little at a time (run (evals)), ahead of need.
// Sources for the numbers and how they were checked: docs/PRISM.md.

#include "PrismTerrain.h"
#include <cstdint>

namespace prm
{
    // e: what comes back of a gentle hit with Bounce at 85 %; v0: the speed, m/s, from which harder hits give back less; mu: friction;
    // roll: what rolling costs; along: the speed along the ground a strike leaves (mud ploughs); bumps: how far the ground's bumps lean, radians
    struct Footing { double e, v0, mu, roll, along, bumps; };
    inline constexpr Footing kFootings[6] = {
        { 0.85, 1.0e9, 0.30, 0.020, 1.00, 0.04 },    // bare: the same share of every hit
        { 0.80, 2.0,   0.30, 0.030, 1.00, 0.08 },    // stone
        { 0.88, 1.0,   0.22, 0.008, 1.00, 0.02 },    // metal
        { 0.70, 2.0,   0.30, 0.020, 1.00, 0.04 },    // wood
        { 0.82, 1.5,   0.05, 0.006, 1.00, 0.02 },    // ice
        { 0.30, 3.0,   0.60, 0.250, 0.80, 0.04 } };  // mud

    inline double stoneRadius (double size01) { return 0.020 * std::pow (10.0, size01); }     // 2 to 20 cm

    struct StoneThrow : Throw { double size = 0.35, shape = 0.3, turn = 0.0; int surface = 1; int need = 0; };   // need > 0: stop when nothing louder than the need loudest blows can still come

    struct Body
    {
        double R = 0.04, s = 0.3, c[7] {}, a[7] {};
        Body() = default;
        Body (double radius, double shape) : R (radius), s (shape)
        { for (int i = 0; i < 7; ++i) { const double an = i * 0.8975979 + 0.22 * std::sin (i * 1.9 + 0.5), q = 0.88 + 0.12 * std::sin (i * 2.7); c[i] = q * std::cos (an); a[i] = q * std::sin (an); } }
        // how far it reaches in the direction (ux, uy) when turned by th, and the lever arm there, a quarter turn anticlockwise of u
        void reach (double th, double ux, double uy, double& h, double& d) const
        {
            const double C = std::cos (th), S = std::sin (th), bx = C * ux + S * uy, by = -S * ux + C * uy; double m = -9.0, k = 0.0;
            for (int i = 0; i < 7; ++i) { const double q = c[i] * bx + a[i] * by; if (q > m) { m = q; k = -c[i] * by + a[i] * bx; } }
            h = R * ((1.0 - s) * kRound + s * m); d = R * s * k;
        }
        static constexpr double kRound = 0.94;     // the round part's radius, so that turning Shape does not change the size much
    };

    // the ground as a smooth line through the 24 points that never overshoots them (Fritsch-Carlson), in short straight pieces
    struct Land
    {
        static constexpr int kFine = 4, kSeg = (kGround - 1) * kFine;
        static constexpr double dx = kWorldW / kSeg;
        double y[kSeg + 1] {}, top = 0.0, low = 0.0;
        void set (const double* g)
        {
            double m[kGround], D[kGround - 1]; for (int i = 0; i < kGround - 1; ++i) D[i] = g[i + 1] - g[i];
            m[0] = D[0]; m[kGround - 1] = D[kGround - 2]; for (int i = 1; i < kGround - 1; ++i) m[i] = D[i - 1] * D[i] <= 0.0 ? 0.0 : 2.0 * D[i - 1] * D[i] / (D[i - 1] + D[i]);
            for (int i = 0; i < kGround - 1; ++i) for (int k = 0; k < kFine; ++k)
            { const double u = (double) k / kFine, u2 = u * u, u3 = u2 * u; y[i * kFine + k] = kGroundH * ((2 * u3 - 3 * u2 + 1) * g[i] + (u3 - 2 * u2 + u) * m[i] + (3 * u2 - 2 * u3) * g[i + 1] + (u3 - u2) * m[i + 1]); }
            y[kSeg] = kGroundH * g[kGround - 1]; top = low = y[0]; for (double v : y) { top = std::max (top, v); low = std::min (low, v); }
        }
        double at (double x) const { const double p = std::max (0.0, std::min (1.0, x / kWorldW)) * kSeg; const int i = std::min (kSeg - 1, (int) p); return y[i] + (y[i + 1] - y[i]) * (p - i); }
        // the nearest point of the ground: the distance (negative below it) and the direction from it to (x, yy)
        double near (double x, double yy, double& nx, double& ny) const
        {
            const int c = std::max (0, std::min (kSeg - 1, (int) (x / dx))); double best = 1.0e18; nx = 0.0; ny = 1.0;
            auto seg = [&] (int i)
            {
                const double ax = i * dx, ay = y[i], by = y[i + 1] - y[i], px = x - ax, py = yy - ay, t = std::max (0.0, std::min (1.0, (px * dx + py * by) / (dx * dx + by * by))), qx = px - t * dx, qy = py - t * by, q = qx * qx + qy * qy;
                if (q < best) { best = q; if (q > 1.0e-16) { nx = qx; ny = qy; } else { nx = -by; ny = dx; } }
            };
            seg (c); for (int k = 1; k < kSeg; ++k) { const double far = (k - 1) * dx; if (far * far > best) break; if (c - k >= 0) seg (c - k); if (c + k < kSeg) seg (c + k); }
            const double n = std::sqrt (nx * nx + ny * ny); nx /= n; ny /= n; double d = std::sqrt (best);
            if (yy < at (x)) { d = -d; nx = -nx; ny = -ny; }
            return d;
        }
    };

    // One impact of a body of unit mass and inertia I. n: towards the stone; h, d: its reach and lever arm there. Returns the blow: the closing speed it amounts to.
    inline double stoneStrike (double nx, double ny, double h, double d, double I, double e0, double v0, double mu, double along, double& vx, double& vy, double& om)
    {
        const double tx = ny, ty = -nx, vt = vx * tx + vy * ty, vn = vx * nx + vy * ny;      // t: to the right on flat ground
        const double ct = vt + om * h, cn = vn + om * d; if (cn >= 0.0) return 0.0;          // the corner's own speed
        const double Knn = 1.0 + d * d / I, Ktt = 1.0 + h * h / I, Knt = d * h / I, had = vt * vt + vn * vn + I * om * om, det = Knn * Ktt - Knt * Knt;
        double e = e0 * std::pow (1.0 + cn * cn / (v0 * v0), -0.125), jn = 0, a = 0, b = 0, w = 0;   // (about v^-1/4 for hard hits: Johnson, Thornton)
        for (int k = 0; k < 8; ++k)
        {
            const double rn = -(1.0 + e) * cn, rt = -ct; jn = (rn * Ktt - rt * Knt) / det; double jt = (rt * Knn - rn * Knt) / det;        // it grips
            if (std::abs (jt) > mu * jn || jn <= 0.0) { const double sg = ct > 0.0 ? -1.0 : 1.0; jn = rn / std::max (0.2, Knn + sg * mu * Knt); jt = sg * mu * jn; }   // it slips
            a = vt + jt; b = vn + jn; w = om + (d * jn + h * jt) / I;
            if (a * a + b * b + I * w * w <= had * 1.0000001) break;
            e *= 0.7;                                                                        // no impact gives energy
        }
        a *= along; vx = a * tx + b * nx; vy = a * ty + b * ny; om = w; return jn / (1.0 + e);
    }

    // The way of the stone, for the window: position and turn at any time.
    struct StoneWay
    {
        struct Piece { double t0 = 0, x = 0, y = 0, vx = 0, vy = 0, ay = 0, th = 0, om = 0; };
        static constexpr int kPieces = 1400;
        Piece piece[kPieces]; int pieces = 0; double end = 0.0;
        bool at (double t, double& x, double& y, double& th) const
        {
            if (pieces == 0 || t < 0.0) return false;
            int lo = 0, hi = pieces - 1; while (lo < hi) { const int m = (lo + hi + 1) / 2; if (piece[m].t0 <= t) lo = m; else hi = m - 1; }
            const auto& l = piece[lo]; const double u = std::min (t, end) - l.t0;
            x = l.x + l.vx * u; y = l.y + l.vy * u + 0.5 * l.ay * u * u; th = l.th + l.om * u; return t <= end;
        }
    };

    class Flyer
    {
    public:
        static constexpr int kBlows = 64;
        Impact hit[kBlows]; int hits = 0; double end = 0.0, R = 0.04;

        void start (const StoneThrow& t, StoneWay* w = nullptr)
        {
            T = t; way = w; if (way) way->pieces = 0;
            f = kFootings[std::max (0, std::min (5, T.surface))]; g = 9.81 * std::max (0.02, T.gravity); R = stoneRadius (std::max (0.0, std::min (1.0, T.size))); s = std::max (0.0, std::min (1.0, T.shape)); I = 0.4 * R * R;
            e0 = std::max (0.0, std::min (0.97, T.bounce / 0.85 * f.e)); still = g * 0.004; drag = (f.roll + 0.05 * s * s) * g; land.set (T.ground); body = Body (R, s);
            stuck = 0; hits = 0; end = 0.0; tm = 0.0; steps = rolls = calm = quiet = rollN = 0; rolling = known = haveN = false; turned = 0.0; done = false;
            const double an = T.angle * 0.017453292519943295; x = std::max (R, std::min (kWorldW - R, T.x * kWorldW)); vx = T.speed * std::cos (an); vy = T.speed * std::sin (an); th = T.turn; om = 0.0;
            y = std::max (T.y * kSkyH, land.at (x) + 1.2 * R + 0.02); while (land.near (x, y, nx, ny) < 1.05 * R) y += 0.01;
            tidy(); note (-g);
        }
        bool finished() const { return done; }
        // goes on for about this many looks at the ground (one is some 0.1 us)
        void run (int looks) { left = looks; while (! done && left > 0) step(); }
        void finish() { while (! done) step(); }

    private:
        static double rnd (double v) { return std::round (v * 1.0e6) * 1.0e-6; }
        void tidy() { x = rnd (x); y = rnd (y); vx = rnd (vx); vy = rnd (vy); om = rnd (om); th = rnd (th); tm = rnd (tm); }
        void note (double ay) { if (way && way->pieces < StoneWay::kPieces) way->piece[way->pieces++] = { tm, x, y, vx, vy, ay, th, om }; }
        void stop() { done = true; end = std::min (tm, kMaxSeconds); if (way) way->end = end; }
        double gap (double X, double Y, double A) { --left; if (Y - land.top > 1.2 * R) return Y - land.top - R; const double D = land.near (X, Y, nx, ny); if (D > 1.1 * R) return D - R; double h, d; body.reach (A, -nx, -ny, h, d); return D - h; }
        void blow (double v, bool wall)
        {
            const double px = wall ? x : x - nx * R * Body::kRound, py = wall ? y : y - ny * R * Body::kRound;
            if (hits > 0 && tm - hit[hits - 1].t < 0.008) { auto& q = hit[hits - 1]; if (v > q.v) q = { q.t, px, py, v, wall }; return; }   // two blows closer than 8 ms are one sound
            if (hits < kBlows) hit[hits++] = { tm, px, py, v, wall };
        }
        // Can nothing that is still to come be heard? (all its energy in one blow is quieter than what is kept)
        bool spent() const
        {
            if (T.need <= 0 || hits == 0) return false;
            double v[kBlows], top = 0.0; for (int i = 0; i < hits; ++i) { v[i] = hit[i].v; top = std::max (top, v[i]); }
            double lim = std::max (still, 0.012 * top); if (hits >= T.need) { std::nth_element (v, v + (T.need - 1), v + hits, [] (double a, double b) { return a > b; }); lim = std::max (lim, v[T.need - 1]); }
            return vx * vx + vy * vy + I * om * om + 2.0 * g * std::max (0.0, y - land.low - 0.7 * R) < lim * lim;
        }
        // the ground's small bumps: the same place and turn always lean the same way; a stone on the move meets the sides that face it
        void lean (double& ax, double& ay) const
        {
            if (s <= 0.0 || f.bumps <= 0.0) return;
            uint32_t q = (uint32_t) (int64_t) std::llround (x * 1.0e5) * 2654435761u ^ (uint32_t) (int64_t) std::llround (th * 1.0e4) * 40503u; q ^= q >> 15; q *= 2246822519u; q ^= q >> 13;
            const double luck = (q & 0xffffu) / 32767.5 - 1.0, tx = ay, ty = -ax, vt = vx * tx + vy * ty, vn = std::abs (vx * ax + vy * ay);
            const double lean = f.bumps * std::min (1.0, 1.6 * s) * (0.6 * luck - 0.9 * std::max (-1.0, std::min (1.0, vt / (vn + 1.0e-6) * 0.5)));
            const double c = 1.0 - 0.5 * lean * lean, bx = ax * c + tx * lean, by = ay * c + ty * lean, n = std::sqrt (bx * bx + by * by); ax = bx / n; ay = by / n;
        }

        void step()
        {
            if (++steps > 6000 || rolls >= 24 || tm >= kMaxSeconds || hits >= kBlows) { stop(); return; }
            if (rolling) roll(); else fly();
        }

        void fly()
        {
            const double here = known ? next : gap (x, y, th), S = std::sqrt (vx * vx + vy * vy) + std::abs (om) * R * s * 0.6, room = std::max (0.0, here);
            double dt = std::max (std::max (2.0e-4, std::min (4.0e-3, 1.0e-3 / (S + 1.0e-6))), 0.98 * room / (S + std::sqrt (2.0 * g * room) + 1.0e-3)); dt = std::min (dt, kMaxSeconds - tm + 1.0e-6);
            bool wall = false; const double edge = vx > 0.0 ? kWorldW - R - x : x - R; if (std::abs (vx) > 1.0e-9 && edge / std::abs (vx) < dt) { dt = std::max (0.0, edge / std::abs (vx)); wall = true; }
            const double X = x + vx * dt, Y = y + vy * dt - 0.5 * g * dt * dt, A = th + om * dt;
            next = gap (X, Y, A); known = true;
            if (next < 0.0)
            {
                known = false; double lo = 0.0, hi = dt; for (int k = 0; k < 15; ++k) { const double m = 0.5 * (lo + hi); if (gap (x + vx * m, y + vy * m - 0.5 * g * m * m, th + om * m) < 0.0) hi = m; else lo = m; }
                x += vx * lo; y += vy * lo - 0.5 * g * lo * lo; vy -= g * lo; th += om * lo; tm += lo;
                land.near (x, y, nx, ny); double ax = nx, ay = ny, h, d; lean (ax, ay); body.reach (th, -nx, -ny, h, d);
                double v = stoneStrike (ax, ay, h, d, I, e0, f.v0, f.mu, f.along, vx, vy, om);
                if (vx * nx + vy * ny < 0.0) v = std::max (v, stoneStrike (nx, ny, h, d, I, e0, f.v0, f.mu, 1.0, vx, vy, om));   // the bump sent it on into the ground
                if (v > still) { blow (v, false); calm = quiet = 0; } else ++quiet;
                if ((vx * nx + vy * ny < still || quiet > 12) && (++calm > 3 || quiet > 12))
                {   // it bounces no more: it grips and rolls
                    quiet = 0; rolling = true; ++rolls; haveN = false; turned = 0.0;
                    const double tx = ny, ty = -nx, v0 = vx * tx + vy * ty, vt = v0 - (v0 + om * R * Body::kRound) * 0.2857142857142857; vx = vt * tx; vy = vt * ty; om = -vt / (R * Body::kRound);
                }
                x += nx * 1.0e-7; y += ny * 1.0e-7; tidy(); note (rolling ? 0.0 : -g); if (spent()) stop();
                return;
            }
            x = X; y = Y; th = A; vy -= g * dt; tm += dt;
            if (! wall) return;
            known = false; if (! T.walls) { stop(); return; }                                 // over the edge and gone
            nx = vx > 0.0 ? -1.0 : 1.0; ny = 0.0; double h, d; body.reach (th, -nx, 0.0, h, d);
            const double v = stoneStrike (nx, ny, h, d, I, e0, f.v0, f.mu, 1.0, vx, vy, om); if (v > still) blow (v, true);
            if (vx * nx <= 0.0) vx = nx * 0.05;
            tidy(); note (-g);
        }

        void roll()
        {
            if ((++rollN & 31) == 0 && spent()) { stop(); return; }
            constexpr double dt = 0.004; const double rr = Body::kRound * R; if (! haveN) land.near (x, y, nx, ny); haveN = true;
            const double tx = ny, ty = -nx, drive = -g * ty / 1.4, held = drag * std::max (0.0, ny); double vt = vx * tx + vy * ty;
            if (std::abs (vt) < held * dt && std::abs (drive) <= held) { stop(); return; }    // at rest
            const double had = 0.7 * vt * vt + g * y; vt += drive * dt; vt = vt > 0.0 ? std::max (0.0, vt - held * dt) : std::min (0.0, vt + held * dt);
            const double X = x + vt * tx * dt, Y = y + vt * ty * dt; tm += dt; double mx, my; --left; const double D = land.near (X, Y, mx, my);
            if (X < R || X > kWorldW - R)
            {
                if (! T.walls) { stop(); return; }
                nx = 0.0; if (std::abs (vt) > still) blow (std::abs (vt), true);
                vx = -vt * tx * e0; vy = 0.0; x = std::max (R, std::min (kWorldW - R, X)); haveN = false; tidy(); note (0.0); if (std::abs (vx) < 0.05) stop();
                return;
            }
            auto takeOff = [&] { rolling = known = haveN = false; calm = 0; om = -vt / rr; tidy(); note (-g); };
            if (D > rr + 0.75 * g * dt * dt + 2.0e-5 && vt * vt > 0.1 * g * R) { x = X; y = Y; vx = vt * tx; vy = vt * ty; takeOff(); return; }   // the ground falls away
            const double lift = Y + my * (rr - D);
            if (g * lift > had + 1.0e-9) { if (++stuck > 3) { stop(); return; } vt = -0.3 * vt; vx = vt * tx; vy = vt * ty; note (0.0); return; }   // it has not the strength to climb this: it rocks back
            stuck = 0; x = X + mx * (rr - D); y = lift;
            const double most = std::sqrt (std::max (0.0, (had - g * y) / 0.7)); if (std::abs (vt) > most) vt = vt > 0.0 ? most : -most;                 // a roll gains nothing
            const double into = std::abs (vt * (tx * mx + ty * my)); const bool rises = vt * (tx * mx + ty * my) < 0.0; nx = mx; ny = my;
            if (rises && into > 2.0 * still)
            {   // the ground rises: it strikes it
                blow (into, false); vx = vt * tx; vy = vt * ty; const double vn = vx * mx + vy * my; vx -= (1.0 + 0.5 * e0) * vn * mx; vy -= (1.0 + 0.5 * e0) * vn * my; x += mx * 1.0e-6; y += my * 1.0e-6; takeOff(); return;
            }
            om = -vt / rr; th += om * dt; turned += std::abs (om) * dt;
            if (turned > 0.8975979 && s > 0.02) { turned -= 0.8975979; const double v = std::abs (vt) * 0.43 * s; if (v > still) { blow (v, false); vt *= 1.0 - 0.10 * s; } }   // a corner comes down
            vx = vt * my; vy = -vt * mx; note (0.0);
        }

        StoneThrow T; StoneWay* way = nullptr; Footing f {}; Land land; Body body;
        double g = 9.81, s = 0, I = 0, e0 = 0, still = 0, drag = 0, tm = 0, x = 0, y = 0, vx = 0, vy = 0, th = 0, om = 0, nx = 0, ny = 1, next = 0, turned = 0;
        int steps = 0, rolls = 0, calm = 0, quiet = 0, rollN = 0, left = 0, stuck = 0; bool rolling = false, known = false, haveN = false, done = true;
    };
}
