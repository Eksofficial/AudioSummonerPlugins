// The ground: landing times against closed forms and against an independent fine-step integration.
#include "../Source/HailstoneTerrain.h"
#include <cstdio>
#include <vector>
#include <random>
using namespace hail;
static int fails = 0;
#define CHECK(c, ...) do { const bool ok_ = (c); printf ("%s ", ok_ ? "ok  " : "FAIL"); printf (__VA_ARGS__); printf ("\n"); if (! ok_) ++fails; } while (0)

int main()
{
    {   // flat ground: the first landing sqrt (2 h / g), every next 2 e^k v / g later
        Throw th; th.x = 0.5; th.y = 1.0; th.speed = 0.0; th.bounce = 0.8; Flight f; fly (th, f);
        const double v = std::sqrt (2 * 9.81 * kSkyH); double t = v / 9.81, e = 0.8, worst = 0, worstV = 0;
        for (int i = 0; i < f.hits; ++i) { worst = std::max (worst, std::abs (f.hit[i].t - t)); worstV = std::max (worstV, std::abs (f.hit[i].v - v * std::pow (0.8, i))); t += 2 * v * e / 9.81; e *= 0.8; }
        CHECK (f.hits >= 7 && worst < 1e-9 && worstV < 1e-9, "flat ground: %d landings, worst time error %.2e s, speed %.2e m/s", f.hits, worst, worstV);
    }
    {   // a ramp of slope s, dropped from rest: closed form for the second landing
        Throw th; for (int i = 0; i < kGround; ++i) th.ground[i] = 1.0 - i / 23.0;
        th.x = 0.3; th.y = 0.9; th.speed = 0; th.bounce = 0.5; Flight f; fly (th, f);
        const double s = -kGroundH / kWorldW, n2 = 1 + s * s, h = 0.9 * kSkyH - (kGroundH + s * 0.3 * kWorldW), t1 = std::sqrt (2 * h / 9.81), v = 9.81 * t1;
        const double vn = v / std::sqrt (n2), along = 0.94 * (-s * v) / std::sqrt (n2), up = 0.5 * vn;
        const double vx = (along - s * up) / std::sqrt (n2), vy = (s * along + up) / std::sqrt (n2);
        CHECK (std::abs (f.hit[0].t - t1) < 1e-9 && std::abs (f.hit[1].t - (t1 + 2 * (vy - s * vx) / 9.81)) < 1e-9, "ramp: landings %.6f %.6f s", f.hit[0].t, f.hit[1].t);
    }
    {   // rough ground: 200 random grounds against a 5 microsecond integration (independent code), until the first slide
        std::mt19937 rg (7); std::uniform_real_distribution<double> u (0, 1);
        double worst = 0; int compared = 0, missed = 0, bad = 0;
        for (int c = 0; c < 200; ++c)
        {
            Throw th; double h = u (rg); for (auto& g : th.ground) { h = std::max (0.0, std::min (1.0, h + (u (rg) - 0.5) * 0.35)); g = h; }
            th.x = 0.05 + 0.9 * u (rg); th.y = 0.75 + 0.25 * u (rg); th.speed = 6 * u (rg); th.angle = 360 * u (rg) - 180; th.bounce = 0.6 + 0.3 * u (rg); th.gravity = 0.5 + 1.5 * u (rg);
            Flight f; fly (th, f);
            for (int i = 0; i < f.hits; ++i) if (! std::isfinite (f.hit[i].t) || (i && f.hit[i].t < f.hit[i - 1].t)) ++bad;
            const double g = 9.81 * th.gravity, dt = 5e-6; double x = th.x * kWorldW, y = std::max (groundAt (th, x) + 0.02, th.y * kSkyH), a = th.angle * M_PI / 180, vx = th.speed * cos (a), vy = th.speed * sin (a);
            int k = 0;
            for (double t = 0; t < 2.5 && k < std::min (4, f.hits); t += dt)
            {
                x += vx * dt; y += vy * dt - 0.5 * g * dt * dt; vy -= g * dt; bool hit = false;
                if (x <= 0 || x >= kWorldW) { vx = -vx * th.bounce; x = std::min (kWorldW - 1e-6, std::max (1e-6, x)); hit = true; }
                else if (y <= groundAt (th, x))
                {
                    const double s = (groundAt (th, std::min (kWorldW, x + 1e-5)) - groundAt (th, x - 1e-5)) / 2e-5, n = sqrt (1 + s * s), vn = (vy - s * vx) / n, al = 0.94 * (vx + s * vy) / n;
                    if (vn < 0) { const double up = -vn * th.bounce; if (up < 0.15) break; vx = (al - s * up) / n; vy = (s * al + up) / n; y = groundAt (th, x) + 1e-9; hit = true; }
                }
                if (hit) { const double d = std::abs (f.hit[k].t - t); if (d > 0.004) { ++missed; break; } worst = std::max (worst, d); ++compared; ++k; }
            }
        }
        CHECK (bad == 0, "times finite and in order");
        CHECK (compared > 500 && missed <= 6, "rough ground against stepping: %d landings within %.3f ms, %d of 200 runs part ways (a landing on a corner or grazing it)", compared, worst * 1000, missed);
    }
    {   // steps, no bounce: the stone rolls off each and strikes the next
        Throw th; for (int i = 0; i < kGround; ++i) th.ground[i] = 1.0 - std::floor (i / 4.0) * 0.18;
        th.x = 0.02; th.y = 0.75; th.speed = 3; th.bounce = 0.1; Flight f; fly (th, f);
        CHECK (f.hits >= 5, "steps with a dead stone: %d strikes, rest at %.2f s", f.hits, f.end);
        double x = 0, y = 0, w = 0; for (int i = 0; i < f.hits; ++i) { f.at (f.hit[i].t, x, y); w = std::max (w, std::hypot (x - f.hit[i].x, y - f.hit[i].y)); }
        CHECK (w < 1e-5, "the drawn stone is where it strikes (%.1e m)", w);
    }
    printf (fails ? "%d FAILED\n" : "all ok\n", fails); return fails;
}
