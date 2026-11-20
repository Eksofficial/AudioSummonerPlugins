// Offline test for the 1.2 additions: openings echoes, the sound made in the coupled room.
// g++ -std=c++17 -O2 -I plugins/standalones/Hollow/Source -I Common/Source/SummonerKit plugins/standalones/Hollow/tests/hollow_new_test.cpp
#include "HollowDsp.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <functional>
using namespace hollow;
using Buf = std::vector<std::vector<float>>;
static int failures = 0;
#define CHECK(c, ...) do { if (! (c)) { ++failures; std::printf ("  FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static Buf run (const Params& p, int n, bool impulse)
{
    Engine e; e.prepare (48000.0, 512); e.setParams (p); e.reset();
    Buf out (8, std::vector<float> ((size_t) n, 0.f));
    std::vector<float> in ((size_t) 512);
    for (int pos = 0; pos < n; pos += 512)
    {
        const int b = std::min (512, n - pos);
        for (int i = 0; i < b; ++i) in[(size_t) i] = impulse ? (pos + i == 0 ? 1.f : 0.f) : 0.f;
        float* o[8]; for (int c = 0; c < 8; ++c) o[c] = out[(size_t) c].data() + pos;
        e.process (in.data(), in.data(), o, b);
    }
    return out;
}
static double energy (const Buf& b, int from, int to)
{
    double s = 0; for (auto& ch : b) for (int i = from; i < to && i < (int) ch.size(); ++i) s += (double) ch[(size_t) i] * ch[(size_t) i];
    return s;
}
static bool finite (const Buf& b) { for (auto& ch : b) for (float x : ch) if (! std::isfinite (x)) return false; return true; }

int main()
{
    const int sr = 48000;
    // 1. openings add early echoes (first 120 ms), more when more open, every outside type
    for (int ty = 0; ty < kNumOutsideTypes; ++ty)
    {
        Params closed; closed.outsideType = ty; closed.openness = 0.8f; closed.outsideLevelDb = -60.f;   // echoes off
        Params open = closed; open.outsideLevelDb = 0.f;
        auto a = run (closed, sr, true), b = run (open, sr, true);
        const double e0 = energy (a, 0, sr / 8), e1 = energy (b, 0, sr / 8);
        std::printf ("outside %d: first 125 ms energy closed %.3g open %.3g\n", ty, e0, e1);
        CHECK (finite (a) && finite (b), "non-finite");
        CHECK (e1 > e0 * 1.02, "outside %d: open doors add no early energy", ty);
    }
    // 2. the sound in the coupled room: finite, audible, different from the main-room source; needs chamberOn
    {
        Params p; p.chamberOn = 1; p.chamberSize = 0.5f; p.doorway = 0.5f;
        Params q = p; q.sourceChamber = 1;
        auto a = run (p, 2 * sr, true), b = run (q, 2 * sr, true);
        const double ea = energy (a, 0, 2 * sr), eb = energy (b, 0, 2 * sr);
        std::printf ("main source energy %.3g, chamber source energy %.3g\n", ea, eb);
        CHECK (finite (b), "non-finite with the source in the chamber");
        CHECK (eb > ea * 0.01 && eb < ea * 20.0, "chamber source level off (%g vs %g)", eb, ea);
        CHECK (std::abs (energy (a, 0, sr / 20) - energy (b, 0, sr / 20)) > 1e-9, "same early sound");
        Params r = p; r.chamberOn = 0; r.sourceChamber = 1;
        Params r0 = r; r0.sourceChamber = 0;
        auto c = run (r, sr, true), d = run (r0, sr, true);
        double diff = 0; for (int ch = 0; ch < 8; ++ch) for (int i = 0; i < sr; ++i) diff += std::abs (c[(size_t) ch][(size_t) i] - d[(size_t) ch][(size_t) i]);
        std::printf ("sourceChamber without chamberOn: difference from plain %.3g\n", diff);
        CHECK (diff < 1e-3, "sourceChamber must do nothing when the chamber is off");
        // closed doorway: nothing reaches the main room, still finite
        Params z = q; z.doorway = 0.f; auto zz = run (z, sr, true);
        CHECK (finite (zz), "closed doorway not finite");
    }
    // 3. switching the source room live does not click: noise in, no sample jump above the loud-signal level
    {
        Params p; p.chamberOn = 1; p.chamberSize = 0.5f;
        Engine e; e.prepare (48000.0, 256); e.setParams (p); e.reset();
        std::vector<float> in (256); float prev[8] = {}; double worst = 0, typ = 0; int cnt = 0;
        unsigned s = 1;
        for (int blk = 0; blk < 400; ++blk)
        {
            if (blk == 200) { p.sourceChamber = 1; e.setParams (p); }
            std::vector<std::vector<float>> o (8, std::vector<float> (256));
            for (auto& x : in) { s = s * 1664525u + 1013904223u; x = ((s >> 9) / 4194304.0f - 1.f) * 0.3f; }
            float* op[8]; for (int c = 0; c < 8; ++c) op[c] = o[(size_t) c].data();
            e.process (in.data(), in.data(), op, 256);
            for (int i = 0; i < 256; ++i) { const double j = std::abs (o[0][(size_t) i] - prev[0]); prev[0] = o[0][(size_t) i]; if (blk > 100) { typ += j; ++cnt; if (blk >= 200 && blk < 260) worst = std::max (worst, j); } }
        }
        typ /= cnt;
        std::printf ("live switch: typical sample step %.4g, worst after the switch %.4g\n", typ, worst);
        CHECK (worst < typ * 12.0, "click when switching the source room");
    }
    std::printf (failures ? "%d FAILURES\n" : "all ok\n", failures);
    return failures != 0;
}
