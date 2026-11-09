// Offline test of SkMotion.h's plain-C++ core.
// g++ -std=c++17 -O2 -DSK_MOTION_CORE_ONLY -I Common/Source Common/Source/SummonerKit/tests/motion_test.cpp -o /tmp/motion_test
#include "SkMotion.h"
#include <cstdio>
using namespace sk::motion;
static int fails = 0;
#define CHECK(c) do { if (! (c)) { std::printf ("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

int main()
{
    // Ease: reaches the target, monotonic, settles in ~150 ms at 60 fps, first call snaps
    { Ease e; CHECK (! e.step (0.0f, 0.016f, 0.035f, 0.002f)); float prev = 0; int frames = 0; bool mv = true;
      while (mv && frames < 100) { mv = e.step (1.0f, 0.016f, 0.035f, 0.002f); CHECK (e.v >= prev); prev = e.v; ++frames; }
      CHECK (e.v == 1.0f); CHECK (frames <= 14); std::printf ("ease settles in %d frames\n", frames);
      Ease s; s.step (0.0f, 0.016f, 0.035f, 0.002f); s.step (1.0f, 0.016f, 0.035f, 0.002f, false); CHECK (s.v == 1.0f); }
    // Glow rises faster than it falls
    { Glow g; int up = 0, dn = 0; while (g.step (true, 0.016f) && up < 200) ++up; while (g.step (false, 0.016f) && dn < 200) ++dn;
      CHECK (up < dn); CHECK (g.v == 0.0f); std::printf ("glow up %d down %d frames\n", up, dn); }
    // Flash decays to zero in 0.4 s
    { Flash f; f.fire(); int n = 0; while (f.step (0.016f) && n < 100) ++n; CHECK (n >= 23 && n <= 27); }
    // PeakHold: instant attack, the marker holds then falls
    { PeakHold p; p.step (1.0f, 0.016f); CHECK (p.v == 1.0f); for (int i = 0; i < 20; ++i) p.step (0.0f, 0.016f);
      CHECK (p.v < 0.5f); CHECK (p.held > 0.9f); for (int i = 0; i < 200; ++i) p.step (0.0f, 0.016f); CHECK (p.held < 0.01f); }
    // Dip: goes 1 -> 0 -> 1, smooth (no step bigger than a few %), idle again afterwards, retrigger OK
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        Dip d; d.prepare (sr); float prev = 1.0f, mn = 1.0f, maxStep = 0.0f; d.trigger(); int n = 0;
        do { const float g = d.next(); mn = std::min (mn, g); maxStep = std::max (maxStep, std::fabs (g - prev)); prev = g; ++n; if (n == 100) d.trigger(); } while (d.active() && n < 100000);
        CHECK (mn == 0.0f); CHECK (prev == 1.0f); CHECK (! d.active()); CHECK (maxStep < 0.03f);
        std::printf ("dip %g Hz: %d samples (%.1f ms), max step %.4f\n", sr, n, 1000.0 * n / sr, maxStep);
        CHECK (d.next() == 1.0f);
    }
    // Motes, every style: deterministic, finite, stay near the box, alpha in range, they actually move
    for (int st = 0; st <= (int) Style::ripples; ++st)
    {
        Motes a, b; a.seed (7, (Style) st); b.seed (7, (Style) st);
        const auto first = a.m;
        for (int i = 0; i < 4000; ++i) { const float e = (i % 200) < 100 ? 0.0f : 1.0f; a.step (1.0f / 24.0f, e, 1.4f); b.step (1.0f / 24.0f, e, 1.4f); }
        float moved = 0.0f;
        for (int i = 0; i < Motes::N; ++i)
        {
            const auto& m = a.m[(size_t) i];
            CHECK (m.x == b.m[(size_t) i].x && m.y == b.m[(size_t) i].y);
            CHECK (std::isfinite (m.x) && std::isfinite (m.y) && std::isfinite (m.phase));
            CHECK (m.x > -0.2f && m.x < 1.2f); CHECK (m.y > -0.3f && m.y < 1.3f);
            const float al = a.alpha (m, 1.0f); CHECK (al >= 0.0f && al <= 0.5f && std::isfinite (al));
            moved += std::fabs (m.x - first[(size_t) i].x) + std::fabs (m.y - first[(size_t) i].y) + std::fabs (m.life - first[(size_t) i].life);
        }
        CHECK (moved > 0.1f || (Style) st == Style::stars);
        CHECK (Motes::pad ((Style) st) >= 8.0f);
    }
    std::printf (fails ? "FAILED %d\n" : "all ok\n", fails);
    return fails != 0;
}
