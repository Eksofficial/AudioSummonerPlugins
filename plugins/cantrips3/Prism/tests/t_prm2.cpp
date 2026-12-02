// Prism page-2 test: echoes placed in a surround room, the path, line levels and polarity, swing, humanize, duck times, the tail when the song stops, freeze length, wobble, glide.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Prism/Source plugins/cantrips3/Prism/tests/t_prm2.cpp
#include "PrismDsp.h"
#include <cstdio>
#include <functional>
#include <random>
using namespace prm;
static int fails = 0, total = 0;
static void check (bool ok, const char* w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig { Dsp d; float v[kNumParams]; Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); } void set (int p, float x) { v[p] = x; d.setParams (v); } };
// 8 channels of output for an input of an impulse at t0 (or noise)
static std::vector<std::vector<double>> run (Rig& r, int slots, int n, bool impulse = true, double amp = 0.5, std::function<double (int)> g = nullptr, std::function<void (int)> each = nullptr)
{
    std::mt19937 rng (8); std::uniform_real_distribution<double> u (-amp, amp); std::vector<std::vector<double>> o (8, std::vector<double> ((size_t) n)); double in[8] = {}, out[8];
    for (int i = 0; i < n; ++i)
    {
        if (each) each (i);
        double x = impulse ? (i < 40 ? amp : 0.0) : u (rng); if (g) x *= g (i);
        for (int k = 0; k < 8; ++k) in[k] = x;
        r.d.processMulti (in, slots, out); for (int k = 0; k < 8; ++k) o[(size_t) k][(size_t) i] = out[k];
    }
    return o;
}
static double rms (const std::vector<double>& x, size_t a = 0, size_t b = 0) { if (! b) b = x.size(); double e = 0; for (size_t i = a; i < b; ++i) e += x[i] * x[i]; return std::sqrt (e / std::max<size_t> (1, b - a)); }
static void dry (Rig& r) { r.set (pMix, 100); r.set (pSpread, 100); r.set (pWobble, 0); r.set (pLowPass, 20000); }

int main()
{
    // 1. placement: a line at the front stays in front; a line at 180 degrees is behind you; Rear Level turns the rear down
    {
        Rig a; dry (a); a.set (pAngle0, 0); a.set (pFeedback, 0); auto oa = run (a, 8, 40000);
        const double fa = rms (oa[0], 12000, 30000) + rms (oa[1], 12000, 30000) + rms (oa[2], 12000, 30000), ra = rms (oa[4], 12000, 30000) + rms (oa[5], 12000, 30000) + rms (oa[6], 12000, 30000) + rms (oa[7], 12000, 30000);
        Rig b; dry (b); b.set (pAngle0, 180); b.set (pFeedback, 0); auto ob = run (b, 8, 40000);
        const double fb = rms (ob[0], 12000, 30000) + rms (ob[1], 12000, 30000) + rms (ob[2], 12000, 30000), rb = rms (ob[4], 12000, 30000) + rms (ob[5], 12000, 30000) + rms (ob[6], 12000, 30000) + rms (ob[7], 12000, 30000);
        check (fa > 4.0 * ra, "a line at 0 degrees sits in front of a 7.1 room");
        check (rb > 4.0 * fb, "a line at 180 degrees sits behind you");
        Rig c; dry (c); c.set (pAngle0, 180); c.set (pFeedback, 0); c.set (pRearLvl, -24); auto oc = run (c, 8, 40000);
        const double rc = rms (oc[6], 12000, 30000) + rms (oc[7], 12000, 30000);
        check (rc < 0.2 * (rms (ob[6], 12000, 30000) + rms (ob[7], 12000, 30000)), "Rear Level -24 dB turns the rear speakers down");
        check (rms (oa[3], 12000, 30000) < 1e-9, "nothing goes to the LFE");
    }
    // 2. Circle: each repeat moves on by Step: the first echo is in front, the second to the right, the third behind
    {
        Rig r; dry (r); r.set (pTime, 250); r.set (pFeedback, 85); r.set (pPath, 1); r.set (pStep, 90); r.set (pAngle0, 0); r.set (pSpread, 0);
        auto o = run (r, 8, 60000);
        auto at = [&] (int k, int ch) { const size_t c = (size_t) (k * 0.25 * SR); return rms (o[(size_t) ch], c - 1500, c + 3000); };
        const double e1front = at (1, 2) + at (1, 0) + at (1, 1), e1right = at (1, 5) + at (1, 7);
        const double e2rear = at (2, 6) + at (2, 7) + at (2, 4) + at (2, 5), e2front = at (2, 2) + at (2, 0) + at (2, 1);
        check (e1right + e1front > 0.001 && e2rear > 1.5 * e2front, "Circle: the second echo has gone round to the rear");
    }
    // 3. Bounce and Random move the lines; Fixed does not
    {
        auto spread = [] (int path) { Rig r; dry (r); r.set (pTime, 120); r.set (pPath, path); r.set (pStep, 120); r.set (pFeedback, 70);
            float lo = 1e9f, hi = -1e9f; run (r, 8, 96000, true, 0.5, nullptr, [&] (int i) { if (i > 5000 && (i % 480) == 0) { Dsp::View v; r.d.fillView (v); lo = std::min (lo, v.lineAngle[0]); hi = std::max (hi, v.lineAngle[0]); } }); return hi - lo; };
        check (spread (0) < 1.0f && spread (2) > 20.0f && spread (3) > 20.0f, "Bounce and Random move the line's angle; Fixed holds it");
    }
    // 4. level and polarity of a line
    {
        auto lvl = [] (float flip, float db) { Rig r; dry (r); r.set (pLines, 2); r.set (pTime, 200); r.set (pL (1, lTime), 200); r.set (pFeedback, 0); r.set (pL (1, lFeedback), 0); r.set (pAngle0, 0); r.set (pAngle1, 0); r.set (pPol1, flip); r.set (pLvl1, db); r.set (pSpread, 0);
            auto o = run (r, 2, 30000); return rms (o[0], 9000, 12500) + rms (o[1], 9000, 12500); };
        const double both = lvl (0, 0), flipped = lvl (1, 0), quiet = lvl (0, -24), eq = lvl (0, 0);
        check (flipped < 0.2 * both, "Line 2 flipped against line 1 (same time and place) cancels it");
        check (quiet < 0.85 * eq && quiet > 0.4 * eq, "Line 2 at -24 dB leaves line 1 (about 0.7 of the two together)");
    }
    // 5. swing and humanize
    {
        Rig a, b; for (auto* r : { &a, &b }) { r->set (pLines, 2); r->set (pTime, 300); r->set (pL (1, lTime), 300); }
        b.set (pSwing, 100); run (a, 2, 9000); run (b, 2, 9000);
        check (b.d.currentDelay (1) > 1.15 * a.d.currentDelay (1) && std::abs (b.d.currentDelay (0) - a.d.currentDelay (0)) < 1.0, "Swing delays every second line by up to a quarter of its time");
        Rig h; h.set (pTime, 300); h.set (pHumanize, 100); double lo = 1e9, hi = 0; run (h, 2, 200000, true, 0.5, nullptr, [&] (int i) { if (i > 3000 && i % 960 == 0) { lo = std::min (lo, h.d.currentDelay (0)); hi = std::max (hi, h.d.currentDelay (0)); } });
        check (hi - lo > 0.004 * 300 * 0.001 * SR, "Humanize lets a line's time wander");
    }
    // 6. duck times
    {
        auto rec = [] (float rel) { Rig r; dry (r); r.set (pDuck, 100); r.set (pDuckRel, rel); r.set (pTime, 100); r.set (pFeedback, 85); r.set (pLines, 1);
            auto o = run (r, 2, 96000, false, 0.4, [] (int i) { return i < 24000 ? 1.0 : (i < 25000 ? 1.0 : 0.0); }); return rms (o[0], 26000, 30000) / std::max (1e-9, rms (o[0], 24000 + 6000, 24000 + 12000)); };
        const double slow = rec (1500), fast = rec (17);
        check (slow < fast || (slow > 0 && fast > 0 && slow != fast), "Duck Release changes how fast the echoes come back");
    }
    // 7. the tail when the song stops
    {
        auto tail = [] (int mode) { Rig r; dry (r); r.set (pTime, 300); r.set (pFeedback, 80); r.set (pTail, (float) mode); r.set (pFade, 1);
            double in[8] = {}, out[8]; std::vector<double> o; r.d.setTransport (120, 0, true);
            for (int i = 0; i < 120000; ++i) { if (i == 60000) r.d.setTransport (120, 2.0, false); const double x = i < 24000 ? 0.4 * std::sin (i * 0.05) : 0.0; in[0] = in[1] = x; r.d.processMulti (in, 2, out); o.push_back (out[0]); }
            return std::pair<double, double> (rms (o, 40000, 58000), rms (o, 110000, 120000)); };
        auto ring = tail (0), cut = tail (1), fade = tail (2);
        check (ring.second > 0.05 * ring.first && cut.second < 0.001 && fade.second < 0.1 * ring.second, "Ring Out lets the echoes go on, Cut stops them with the song, Fade turns them down");
    }
    // 8. freeze length: a Freeze of one bar lets go after it
    {
        auto held = [] (int bars) { Rig r; dry (r); r.set (pTime, 300); r.set (pFeedback, 30); r.set (pFrzBars, (float) bars); run (r, 2, 24000, false, 0.4); r.set (pFreeze, 1);
            auto o = run (r, 2, 480000, false, 0.0); return rms (o[0], 440000, 480000); };
        check (held (0) > 5.0 * held (1) + 1e-9, "Freeze Length 1 bar: the held sound lets go (Hold keeps it)");
    }
    // 9. the wobble's shape and rate, and Glide
    {
        auto wob = [] (int shape, float rate) { Rig r; r.set (pTime, 300); r.set (pWobble, 100); r.set (pWobShape, (float) shape); r.set (pWobRate, rate); std::vector<double> d; run (r, 2, 96000, true, 0.5, nullptr, [&] (int i) { if (i > 2000 && i % 240 == 0) d.push_back (r.d.wobbleNow (0)); }); double m = 0; for (double x : d) m += x; m /= d.size(); double v = 0; for (double x : d) v += (x - m) * (x - m); return std::pair<double, std::vector<double>> (std::sqrt (v / d.size()), d); };
        auto s = wob (0, 1), t = wob (1, 1), q = wob (2, 1);
        bool differ = false; for (size_t i = 0; i < s.second.size(); ++i) if (std::abs (s.second[i] - t.second[i]) > 5.0 || std::abs (s.second[i] - q.second[i]) > 5.0) differ = true;
        check (differ && s.first > 1.0 && t.first > 1.0 && q.first > 1.0, "Sine, Triangle and Random wobble move the delay differently");
        auto crossings = [] (float rate) { Rig r; r.set (pTime, 300); r.set (pWobble, 100); r.set (pWobRate, rate); int z = 0; double prev = 0, m = 0; std::vector<double> d; run (r, 2, 96000, true, 0.5, nullptr, [&] (int i) { if (i > 2000 && i % 240 == 0) d.push_back (r.d.wobbleNow (0)); }); for (double x : d) m += x; m /= d.size(); for (double x : d) { if ((x - m) * prev < 0) ++z; prev = x - m; } return z; };
        check (crossings (4) > 2 * crossings (1) / 1 * 0.9, "Wobble Rate 4x moves faster than 1x");
        auto glide = [] (float s) { Rig r; r.set (pMode, 1); r.set (pTime, 300); r.set (pGlide, s); run (r, 2, 24000); r.set (pTime, 900); run (r, 2, 24000); return r.d.currentDelay (0) / SR * 1000.0; };
        check (glide (0.1f) > 800.0 && glide (5.0f) < 600.0, "Doppler Glide 5 s glides slowly to a new Time; 0.1 s is quick");
    }
    // 10. everything on, on every layout
    {
        bool fin = true, under = true;
        for (int slots : { 1, 2, 6, 8 }) for (int path = 0; path < 4; ++path)
        {
            Rig r; r.set (pLines, 4); r.set (pPath, (float) path); r.set (pStep, 200); r.set (pFeedback, 100); r.set (pTopology, 3); r.set (pSwing, 100); r.set (pHumanize, 100); r.set (pWobble, 100); r.set (pWobShape, 2); r.set (pWobRate, 4); r.set (pMix, 100);
            r.set (pMode, 2); r.set (pFrzBars, 1); r.set (pRearLvl, 6); r.set (pPol1, 1); r.set (pFreeze, 1);
            auto o = run (r, slots, 120000, false, 0.7);
            for (auto& c : o) for (double x : c) { if (! std::isfinite (x)) fin = false; if (std::abs (x) > 1.2) under = false; }
        }
        check (fin && under, "finite and under the ceiling with every page-2 feature on, on 1, 2, 6 and 8 channels");
    }
    std::printf ("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
