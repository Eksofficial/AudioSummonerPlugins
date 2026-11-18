// Offline test for the Pan71 engine.
// g++ -std=c++17 -O2 -I plugins/standalones/Pan71/Source plugins/standalones/Pan71/tests/pan_test.cpp -o pan_test && ./pan_test
#include "PanDsp.h"

#include <chrono>
#include <cstdio>
#include <functional>
#include <random>
#include <vector>

using namespace pan71;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("\n"); } } while (0)

static const float kAng[8] = { -30.f, 30.f, 0.f, 0.f, -90.f, 90.f, -150.f, 150.f };   // kit order (LFE unused)
static const int kRing[7] = { OutC, OutR, OutRs, OutRsr, OutLsr, OutLs, OutL };

struct Out { std::vector<float> ch[8]; };
using Sched = std::vector<std::pair<int, Params>>;   // (sample position, params), sorted

// Renders n samples. Params from the schedule are applied at their sample positions
// (blocks are split there), block = nominal block size, transport per block.
static Out render (double sr, const Sched& sched, int n, int block,
                   const std::function<float (int, int)>& in, bool stereo,
                   const std::function<void (Engine&, int)>& perBlock = nullptr,
                   Engine* keep = nullptr)
{
    Engine local; Engine& e = keep ? *keep : local;
    e.prepare (sr, block);
    Out o; for (auto& c : o.ch) c.assign ((size_t) n, 0.f);
    std::vector<float> L ((size_t) n), R ((size_t) n);
    for (int i = 0; i < n; ++i) { L[(size_t) i] = in (0, i); R[(size_t) i] = in (1, i); }
    size_t si = 0;
    int pos = 0;
    while (pos < n)
    {
        while (si < sched.size() && sched[si].first <= pos) { e.setParams (sched[si].second); ++si; }
        int len = std::min (block, n - pos);
        if (si < sched.size()) len = std::min (len, sched[si].first - pos);
        if (perBlock) perBlock (e, pos);
        float* outs[8]; for (int c = 0; c < 8; ++c) outs[c] = o.ch[c].data() + pos;
        e.process (L.data() + pos, stereo ? R.data() + pos : nullptr, outs, len);
        pos += len;
    }
    return o;
}

static float angDiff (float a, float b) { float d = std::fmod (a - b, 360.f); if (d > 180.f) d -= 360.f; if (d < -180.f) d += 360.f; return d; }

//==============================================================================
static void testPanLaw()
{
    std::printf ("[pan law]\n");
    float maxErr = 0.f;
    float maxDerivByFocus[6] = {};
    for (int uc = 0; uc < 2; ++uc)
        for (int si = 0; si <= 10; ++si)
            for (int fi = 0; fi <= 10; ++fi)
            {
                const float sp = si / 10.f, fo = fi / 10.f;
                float prev[8]; Engine::speakerGains (-180.f, sp, fo, uc, prev);
                for (int a10 = -1800 + 1; a10 <= 1800; ++a10)   // 0.1 degree steps
                {
                    float g[8]; Engine::speakerGains (a10 * 0.1f, sp, fo, uc, g);
                    if (a10 % 10 == 0)
                    {
                        float ss = 0.f; for (int c = 0; c < 8; ++c) ss += g[c] * g[c];
                        maxErr = std::max (maxErr, std::fabs (ss - 1.f));
                    }
                    float md = 0.f; for (int c = 0; c < 8; ++c) md = std::max (md, std::fabs (g[c] - prev[c]));
                    if (fi % 2 == 0) maxDerivByFocus[fi / 2] = std::max (maxDerivByFocus[fi / 2], md * 10.f);   // per degree
                    std::memcpy (prev, g, sizeof g);
                }
            }
    std::printf ("  energy: max |sum g^2 - 1| = %.2e (all spread/focus, 1 deg steps, C on/off)\n", maxErr);
    CHECK (maxErr < 0.01f, "energy not preserved");
    std::printf ("  max gain change per degree (0.1 deg probe) by focus 0/.2/.4/.6/.8/1: %.3f %.3f %.3f %.3f %.3f %.3f\n",
                 maxDerivByFocus[0], maxDerivByFocus[1], maxDerivByFocus[2], maxDerivByFocus[3], maxDerivByFocus[4], maxDerivByFocus[5]);
    CHECK (maxDerivByFocus[0] < 0.06f, "focus 0 slope too steep");
    CHECK (maxDerivByFocus[5] < 1.2f, "focus 1 slope unbounded");

    // no hole: at each speaker angle and behind, the gain vector is full (energy 1) and on the speaker
    for (int uc = 0; uc < 2; ++uc)
        for (int k = 0; k < 7; ++k)
        {
            if (! uc && k == 0) continue;
            const int c = kRing[k];
            float g[8]; Engine::speakerGains (kAng[c], 0.f, 0.f, uc, g);
            CHECK (g[c] > 0.999f, "hole at speaker %d (C %d): %f", c, uc, g[c]);
        }
    {
        float g[8]; Engine::speakerGains (180.f, 0.f, 0.f, true, g);
        float g2[8]; Engine::speakerGains (-180.f, 0.f, 0.f, true, g2);
        CHECK (std::fabs (g[OutLsr] - 0.70710678f) < 1e-3f && std::fabs (g[OutRsr] - 0.70710678f) < 1e-3f, "behind not Lsr/Rsr equal");
        float d = 0.f; for (int c = 0; c < 8; ++c) d = std::max (d, std::fabs (g[c] - g2[c]));
        CHECK (d < 1e-6f, "discontinuity at +-180");
        float gc[8]; Engine::speakerGains (0.f, 0.f, 0.f, false, gc);
        CHECK (gc[OutC] == 0.f && std::fabs (gc[OutL] - 0.70710678f) < 1e-3f, "phantom centre wrong");
        std::printf ("  behind (180): Lsr %.4f Rsr %.4f; phantom centre (C off) L %.4f R %.4f C %.1f\n", g[OutLsr], g[OutRsr], gc[OutL], gc[OutR], gc[OutC]);
    }

    // spread 0: >98 % in two adjacent; spread 1: even within 10 %
    float minPair = 1.f, worstEven = 0.f;
    for (int uc = 0; uc < 2; ++uc)
        for (int a = -180; a < 180; ++a)
        {
            float g[8];
            Engine::speakerGains ((float) a, 0.f, 0.f, uc, g);
            float r[7]; for (int k = 0; k < 7; ++k) r[k] = g[kRing[k]] * g[kRing[k]];
            float best = 0.f;
            for (int k = 0; k < 7; ++k)
            {
                int k2 = (k + 1) % 7;
                if (! uc) { if (k == 0) continue; if (k == 6) k2 = 1; }
                best = std::max (best, r[k] + r[k2]);
            }
            minPair = std::min (minPair, best);
            Engine::speakerGains ((float) a, 1.f, 0.f, uc, g);
            const float ideal = uc ? 1.f / 7.f : 1.f / 6.f;
            for (int k = 0; k < 7; ++k)
            {
                if (! uc && k == 0) continue;
                worstEven = std::max (worstEven, std::fabs (g[kRing[k]] * g[kRing[k]] / ideal - 1.f));
            }
        }
    std::printf ("  spread 0: min energy in best adjacent pair = %.4f; spread 1: worst speaker energy deviation from even = %.2f %%\n", minPair, worstEven * 100.f);
    CHECK (minPair > 0.98f, "spread 0 not pairwise");
    CHECK (worstEven < 0.10f, "spread 1 not even");

    // spread curve (energy share outside the nearest pair, angle 0) for the report
    std::printf ("  spread curve (angle 10, C on): energy outside top-2 speakers at spread 0/.25/.5/.75/.9/1:");
    for (float sp : { 0.f, 0.25f, 0.5f, 0.75f, 0.9f, 1.f })
    {
        float g[8]; Engine::speakerGains (10.f, sp, 0.f, true, g);
        float e[8]; for (int c = 0; c < 8; ++c) e[c] = g[c] * g[c];
        std::sort (e, e + 8);
        std::printf (" %.3f", 1.f - e[7] - e[6]);
    }
    std::printf ("\n");

    // focus 1 sticks to one speaker
    int stick = 0, total = 0; float minNear = 1.f;
    for (int uc = 0; uc < 2; ++uc)
        for (int a10 = -1800; a10 < 1800; ++a10)
        {
            const float a = a10 * 0.1f;
            float g[8]; Engine::speakerGains (a, 0.f, 1.f, uc, g);
            float mx = 0.f; for (int c = 0; c < 8; ++c) mx = std::max (mx, g[c] * g[c]);
            ++total; if (mx > 0.99f) ++stick;
            // within 40 % of the gap of a speaker: must be on it
            float nearest = 1e9f; float gap = 30.f;
            for (int k = 0; k < 7; ++k)
            {
                if (! uc && k == 0) continue;
                const float d = std::fabs (angDiff (a, kAng[kRing[k]]));
                if (d < nearest) { nearest = d; gap = (k == 0 || ((k == 1 || k == 6) && uc)) ? 30.f : 60.f; }
            }
            if (nearest < 0.4f * gap) minNear = std::min (minNear, mx);
        }
    std::printf ("  focus 1: %.1f %% of angles have >99 %% energy on one speaker; min single-speaker energy within 40 %% of a gap: %.4f\n", 100.f * stick / total, minNear);
    CHECK (stick > 0.85f * total, "focus 1 does not stick");
    CHECK (minNear > 0.999f, "focus 1 leaks near speakers");
}

//==============================================================================
static Params base()
{
    Params p; p.air = 0.f; return p;
}

// steady-state DC gains: feed constant inputs, read last sample of each output
static void dcGains (const Params& p, float l, float r, bool stereo, float g[8], double sr = 48000.0)
{
    Out o = render (sr, { { 0, p } }, 4800, 256, [&] (int c, int) { return c == 0 ? l : r; }, stereo);
    for (int c = 0; c < 8; ++c) g[c] = o.ch[c].back();
}

static void testStereo()
{
    std::printf ("[stereo width]\n");
    Params p = base(); p.angle = 0.f; p.width = 60.f;
    float g[8];
    dcGains (p, 1.f, 0.f, true, g);
    CHECK (std::fabs (g[OutL] - 1.f) < 1e-4f && std::fabs (g[OutR]) < 1e-4f, "width 60: L input not on L (%f %f)", g[OutL], g[OutR]);
    dcGains (p, 0.f, 1.f, true, g);
    CHECK (std::fabs (g[OutR] - 1.f) < 1e-4f && std::fabs (g[OutL]) < 1e-4f, "width 60: R input not on R");
    p.width = 180.f;
    dcGains (p, 1.f, 0.f, true, g);
    CHECK (std::fabs (g[OutLs] - 1.f) < 1e-4f, "width 180: L input not on Ls (%f)", g[OutLs]);
    dcGains (p, 0.f, 1.f, true, g);
    CHECK (std::fabs (g[OutRs] - 1.f) < 1e-4f, "width 180: R input not on Rs");
    p.angle = 180.f; p.width = 60.f;
    dcGains (p, 1.f, 0.f, true, g);
    CHECK (std::fabs (g[OutRsr] - 1.f) < 1e-4f, "angle 180 width 60: L input (at 150) not on Rsr (%f)", g[OutRsr]);
    p.angle = 0.f; p.width = 0.f;
    dcGains (p, 1.f, 1.f, true, g);
    std::printf ("  width 60 @0: L->L, R->R; width 180: L->Ls, R->Rs; angle 180 w60: L->Rsr; width 0, L=R=1: C = %.3f (sum, +6 dB)\n", g[OutC]);
    CHECK (std::fabs (g[OutC] - 2.f) < 1e-3f, "width 0 sum");
    // energy direction of a stereo source at width 90 about 45
    p.angle = 45.f; p.width = 90.f;
    dcGains (p, 1.f, 0.f, true, g);
    float x = 0, y = 0; for (int c = 0; c < 8; ++c) if (c != OutLFE) { x += g[c] * g[c] * std::sin (kAng[c] * 0.0174533f); y += g[c] * g[c] * std::cos (kAng[c] * 0.0174533f); }
    std::printf ("  angle 45 width 90: L-source energy direction %.1f deg (expected ~0)\n", std::atan2 (x, y) * 57.2958f);
    CHECK (std::fabs (std::atan2 (x, y) * 57.2958f) < 1.f, "L source direction");
}

//==============================================================================
static void testDistance()
{
    std::printf ("[distance]\n");
    const float d1 = Engine::distanceGainDb (1.f, 1.f, 6.f, -60.f);
    const float d2 = Engine::distanceGainDb (2.f, 1.f, 6.f, -60.f);
    const float d4 = Engine::distanceGainDb (4.f, 1.f, 6.f, -60.f);
    const float d30 = Engine::distanceGainDb (30.f, 1.f, 6.f, -60.f);
    const float d05 = Engine::distanceGainDb (0.5f, 1.f, 6.f, -60.f);
    const float fl = Engine::distanceGainDb (300.f, 1.f, 24.f, -60.f);
    std::printf ("  rolloff 6: 0.5 m %.2f, 1 m %.2f, 2 m %.2f, 4 m %.2f, 30 m %.2f dB; rolloff 24 @300 m (floor -60) %.1f dB\n", d05, d1, d2, d4, d30, fl);
    CHECK (std::fabs (d2 - d1 + 6.f) < 1e-4f && std::fabs (d4 - d2 + 6.f) < 1e-4f, "6 dB per doubling");
    CHECK (d05 == 0.f && fl == -60.f, "ref / floor");

    // engine level: distMax 30, dist 4/30 -> 4 m -> -12 dB
    Params p = base(); p.distMaxM = 30.f; p.dist = Engine::distFor (4.f, 30.f);
    float g[8]; dcGains (p, 1.f, 0.f, false, g);
    float ss = 0.f; for (int c = 0; c < 8; ++c) if (c != OutLFE) ss += g[c] * g[c];
    std::printf ("  engine @4 m: output energy %.3f dB (expected -12.000)\n", 10.f * std::log10 (ss));
    CHECK (std::fabs (10.f * std::log10 (ss) + 12.f) < 0.01f, "engine level");

    // air absorption
    std::printf ("  air cutoff: d0 %.0f, d.25 %.0f, d.5 %.0f, d.75 %.0f, d1 %.0f Hz (air 1); d1 air .5 %.0f Hz\n",
                 Engine::airCutoffHz (0, 1), Engine::airCutoffHz (.25f, 1), Engine::airCutoffHz (.5f, 1), Engine::airCutoffHz (.75f, 1), Engine::airCutoffHz (1, 1), Engine::airCutoffHz (1, .5f));
    CHECK (std::fabs (Engine::airCutoffHz (1, 1) - 2500.f) < 1.f && std::fabs (Engine::airCutoffHz (0, 1) - 20000.f) < 1.f, "air endpoints");
    for (float dd : { 0.5f, 1.f })
    {
        Params q; q.dist = dd; q.rolloff = 0.f; q.air = 1.f;
        const double sr = 48000.0;
        const float fc = Engine::airCutoffHz (dd, 1.f);
        auto rms = [&] (float f) {
            Out o = render (sr, { { 0, q } }, 48000, 512, [&] (int, int i) { return (float) std::sin (2.0 * 3.14159265358979 * f * i / sr); }, false);
            double s = 0; for (int i = 24000; i < 48000; ++i) s += o.ch[OutC][(size_t) i] * o.ch[OutC][(size_t) i];
            return std::sqrt (s / 24000.0);
        };
        const double att = 20.0 * std::log10 (rms (fc) / rms (50.f));
        std::printf ("  air @dist %.2f: response at fc %.0f Hz = %.2f dB\n", dd, fc, att);
        CHECK (std::fabs (att + 3.01) < 0.1, "air -3 dB point");
    }
    {
        Params q; q.dist = 0.f; q.air = 1.f;
        const double sr = 44100.0;
        auto rms = [&] (float f) {
            Out o = render (sr, { { 0, q } }, 44100, 512, [&] (int, int i) { return (float) std::sin (2.0 * 3.14159265358979 * f * i / sr); }, false);
            double s = 0; for (int i = 22050; i < 44100; ++i) s += o.ch[OutC][(size_t) i] * o.ch[OutC][(size_t) i];
            return std::sqrt (s / 22050.0);
        };
        std::printf ("  air @dist 0, 44.1k: 10 kHz %.2f dB, 16 kHz %.2f dB\n", 20 * std::log10 (rms (10000) / rms (50)), 20 * std::log10 (rms (16000) / rms (50)));
    }

    // pre-delay = distance / 343
    for (auto dm : { std::pair<float, float> { 34.3f, 0.5f }, { 30.f, 0.5f }, { 300.f, 1.f } })
    {
        Params q = base(); q.distMaxM = dm.first; q.dist = Engine::distFor (dm.first * dm.second, dm.first); q.delayOn = 1; q.rolloff = 0.f;
        const int n = 48000;
        Out o = render (48000.0, { { 0, q } }, n, 256, [] (int, int i) { return i == 100 ? 1.f : 0.f; }, false);
        double s = 0, st = 0; int pk = 0;
        for (int i = 0; i < n; ++i) { const double v = o.ch[OutC][(size_t) i]; s += v; st += v * i; if (std::fabs (v) > std::fabs (o.ch[OutC][(size_t) pk])) pk = i; }
        const double expect = dm.first * dm.second / 343.0 * 48000.0;
        std::printf ("  delay %.2f m: expected %.3f samples, impulse centroid %.3f, peak at %d (sum %.4f)\n", dm.first * dm.second, expect, st / s - 100.0, pk - 100, s);
        CHECK (std::fabs (st / s - 100.0 - expect) < 0.02, "delay value");
    }
    {
        Params q = base(); q.distMaxM = 34.3f; q.dist = Engine::distFor (17.15f, 34.3f); q.delayOn = 1; q.rolloff = 0.f;
        Out o = render (48000.0, { { 0, q } }, 6000, 256, [] (int, int i) { return i == 100 ? 1.f : 0.f; }, false);
        CHECK (std::fabs (o.ch[OutC][2500] - 1.f) < 1e-3f, "integer delay not exact (%f)", o.ch[OutC][2500]);
    }
}

//==============================================================================
static double measureFreq (const std::vector<float>& x, int a, int b)
{
    double first = -1, last = -1; int cnt = 0;
    for (int i = a + 1; i < b; ++i)
        if (x[(size_t) i - 1] < 0.f && x[(size_t) i] >= 0.f)
        {
            const double t = i - 1 + x[(size_t) i - 1] / (x[(size_t) i - 1] - x[(size_t) i]);
            if (first < 0) first = t;
            last = t; ++cnt;
        }
    return cnt > 1 ? (cnt - 1) / (last - first) : 0.0;
}

static void testDoppler()
{
    std::printf ("[doppler]\n");
    const double sr = 48000.0, f0 = 1000.0;
    for (double v : { 34.3, 3.43 })
        for (int dop = 1; dop >= 0; --dop)
        {
            const int n = (int) (sr * 6);
            Params q = base(); q.distMaxM = 300.f; q.delayOn = 1; q.doppler = dop; q.rolloff = 0.f;
            Sched s;
            for (int pos = 0; pos < n; pos += 32) { q.dist = Engine::distFor ((float) (15.0 + v * pos / sr), 300.f); s.push_back ({ pos, q }); }
            Out o = render (sr, s, n, 512, [&] (int, int i) { return (float) std::sin (2.0 * 3.14159265358979 * f0 * i / sr); }, false);
            const auto& x = o.ch[OutC];
            const double expect = f0 * (1.0 - v / 343.0);
            if (dop)
            {
                const double f = measureFreq (x, (int) sr * 2, (int) sr * 5) * sr;
                std::printf ("  Doppler on, v = %.2f m/s: %.2f Hz (physical %.2f)\n", v, f, expect);
                CHECK (std::fabs (f - expect) < 0.5, "doppler shift");
            }
            else
            {
                // 20 ms windows from 1 s to 6 s
                int win = (int) (sr * 0.02), bad = 0, tot = 0; double worst = 0, sumAbs = 0;
                std::vector<double> devs;
                for (int a = (int) sr; a + win <= n; a += win)
                {
                    const double f = measureFreq (x, a, a + win) * sr;
                    const double cents = 1200.0 * std::log2 (f / f0);
                    devs.push_back (std::fabs (cents));
                    worst = std::max (worst, std::fabs (cents)); sumAbs += std::fabs (cents);
                    ++tot; if (std::fabs (cents) > 5.0) ++bad;
                }
                std::sort (devs.begin(), devs.end());
                std::printf ("  Doppler off, v = %.2f m/s: median |dev| %.2f cents, %.1f %% of 20 ms windows > 5 cents (crossfades), max %.1f cents (physical would be %.0f cents)\n",
                             v, devs[devs.size() / 2], 100.0 * bad / tot, worst, 1200.0 * std::log2 (expect / f0));
                CHECK (devs[devs.size() / 2] < 4.0, "doppler-off median pitch deviation");
                CHECK (bad < tot * 0.45, "doppler-off crossfade share");
            }
        }
}

//==============================================================================
// trajectory: process in P-sample blocks, read View after each
struct Traj { std::vector<float> ang, dist; std::vector<int> moving; };
static Traj trajectory (const Params& p, double seconds, double sr = 48000.0,
                        const std::function<void (Engine&, int)>& perBlock = nullptr)
{
    Engine e; e.prepare (sr, 32); e.setParams (p);
    const int blocks = (int) (seconds * sr / 32);
    std::vector<float> z (32, 0.f), o[8]; float* outs[8];
    for (int c = 0; c < 8; ++c) { o[c].assign (32, 0.f); outs[c] = o[c].data(); }
    Traj t;
    View v; e.fillView (v);
    t.ang.push_back (p.angle); t.dist.push_back (p.dist); t.moving.push_back (0);
    for (int b = 0; b < blocks; ++b)
    {
        if (perBlock) perBlock (e, b * 32);
        e.process (z.data(), nullptr, outs, 32);
        e.fillView (v);
        t.ang.push_back (v.angleDeg); t.dist.push_back (v.distance); t.moving.push_back (v.moving);
    }
    return t;   // index k = time k*32/sr
}
static size_t at (double sec, double sr = 48000.0) { return (size_t) std::llround (sec * sr / 32.0); }

static void testMotion()
{
    std::printf ("[motion]\n");
    {
        Params p = base(); p.mode = ModeOrbit; p.speed = 90.f; p.angle = 10.f;
        Traj t = trajectory (p, 8.0);
        float err = 0.f;
        for (size_t k = 1; k < t.ang.size(); ++k) err = std::max (err, std::fabs (angDiff (t.ang[k], 10.f + 90.f * (float) (k * 32 / 48000.0))));
        std::printf ("  Orbit 90 deg/s: angle @1s %.3f @2s %.3f @4s %.3f (period 4 s), max trajectory error %.4f deg\n", t.ang[at (1)], t.ang[at (2)], t.ang[at (4)], err);
        CHECK (err < 0.01f, "orbit trajectory");
        p.orbitDir = -1; t = trajectory (p, 1.0);
        CHECK (std::fabs (angDiff (t.ang[at (1)], -80.f)) < 0.01f, "orbit direction -1");
        p.orbitDir = 1; p.phase = 0.25f; t = trajectory (p, 1.0);
        CHECK (std::fabs (angDiff (t.ang[at (1)], 10.f + 90.f + 90.f)) < 0.01f, "orbit phase offset");
    }
    {
        Params p = base(); p.mode = ModeLine; p.pathA = -60.f; p.pathB = 60.f; p.dist = 0.5f; p.speed = 60.f;
        Traj t = trajectory (p, 8.0);
        std::printf ("  Line A-60 B60 60 deg/s (period 4 s): t0+ %.2f/%.3f, t1 %.2f/%.3f, t2 %.2f/%.3f, t3 %.2f, t4 %.2f/%.3f (angle/dist)\n",
                     t.ang[1], t.dist[1], t.ang[at (1)], t.dist[at (1)], t.ang[at (2)], t.dist[at (2)], t.ang[at (3)], t.ang[at (4)], t.dist[at (4)]);
        CHECK (std::fabs (t.ang[at (1)]) < 0.05f && std::fabs (t.dist[at (1)] - 0.25f) < 1e-3f, "line mid chord");
        CHECK (std::fabs (t.ang[at (2)] - 60.f) < 0.05f && std::fabs (t.ang[at (4)] + 60.f) < 0.05f && std::fabs (t.ang[at (8)] + 60.f) < 0.05f, "line endpoints / period");
    }
    {
        Params p = base(); p.mode = ModeSweep; p.pathA = -90.f; p.pathB = 90.f; p.angle = 180.f; p.speed = 90.f;   // across the back, period 4 s
        Traj t = trajectory (p, 4.0);
        std::printf ("  Sweep across back (180 +- 90), period 4 s: t0+ %.2f t1 %.2f t2 %.2f t3 %.2f t4 %.2f\n", t.ang[1], t.ang[at (1)], t.ang[at (2)], t.ang[at (3)], t.ang[at (4)]);
        CHECK (std::fabs (angDiff (t.ang[at (1)], 180.f)) < 0.05f && std::fabs (t.ang[at (2)] + 90.f) < 0.05f && std::fabs (t.ang[at (4)] - 90.f) < 0.05f, "sweep");
    }
    {
        Params p = base(); p.mode = ModeFigure8; p.speed = 90.f; p.dist = 0.5f; p.fig8Angle = 60.f; p.fig8Dist = 0.2f;
        Traj t = trajectory (p, 8.0);
        float closeErr = 0.f;
        for (size_t k = 0; k + at (4) < t.ang.size(); ++k)
            closeErr = std::max (closeErr, std::fabs (angDiff (t.ang[k], t.ang[k + at (4)])) + std::fabs (t.dist[k] - t.dist[k + at (4)]));
        std::printf ("  Figure-8 (period 4 s): t0 %.2f/%.3f t0.5 %.2f/%.3f t1 %.2f/%.3f t2 %.2f/%.3f t3 %.2f; closure error %.2e\n",
                     t.ang[0], t.dist[0], t.ang[at (.5)], t.dist[at (.5)], t.ang[at (1)], t.dist[at (1)], t.ang[at (2)], t.dist[at (2)], t.ang[at (3)], closeErr);
        CHECK (closeErr < 1e-3f, "figure-8 not closed");
        CHECK (std::fabs (t.ang[at (1)] - 60.f) < 0.05f && std::fabs (t.dist[at (.5)] - 0.7f) < 1e-3f && std::fabs (t.ang[at (2)]) < 0.05f && std::fabs (t.dist[at (2)] - 0.5f) < 1e-3f, "figure-8 shape");
    }
    {
        Params p = base(); p.mode = ModeRandom; p.angle = 90.f; p.wanderAmount = 40.f; p.wanderRate = 2.f; p.seed = 7;
        Traj a = trajectory (p, 30.0), b = trajectory (p, 30.0);
        p.seed = 8; Traj c = trajectory (p, 30.0);
        float mx = 0.f, mxStep = 0.f, diff = 0.f; bool same = true;
        for (size_t k = 0; k < a.ang.size(); ++k)
        {
            mx = std::max (mx, std::fabs (angDiff (a.ang[k], 90.f)));
            if (a.ang[k] != b.ang[k]) same = false;
            diff = std::max (diff, std::fabs (angDiff (a.ang[k], c.ang[k])));
            if (k > 1) mxStep = std::max (mxStep, std::fabs (angDiff (a.ang[k], a.ang[k - 1])));
        }
        std::printf ("  Random walk +-40 @2 Hz: max excursion %.2f deg, same seed identical %d, seeds 7 vs 8 max difference %.1f deg, max step per 32 samples %.3f deg\n", mx, (int) same, diff, mxStep);
        CHECK (same && diff > 10.f && mx <= 40.0001f && mx > 25.f, "random walk");
    }
    {
        // tempo sync: 120 BPM, 4 beats per rev = 2 s; transport stopped (free at tempo) and playing (locked to ppq)
        Params p = base(); p.mode = ModeOrbit; p.sync = 1; p.syncBeats = 4.f;
        Traj t = trajectory (p, 2.0, 48000.0, [] (Engine& e, int) { e.setTransport (120.0, 0.0, false); });
        std::printf ("  Sync 120 BPM / 4 beats, stopped: @0.5 s %.3f @1 s %.3f @2 s %.3f\n", t.ang[at (.5)], t.ang[at (1)], t.ang[at (2)]);
        CHECK (std::fabs (t.ang[at (.5)] - 90.f) < 0.01f && std::fabs (std::fabs (t.ang[at (1)]) - 180.f) < 0.01f && std::fabs (t.ang[at (2)]) < 0.01f, "sync free");
        Traj u = trajectory (p, 2.0, 48000.0, [] (Engine& e, int pos) { e.setTransport (120.0, 1.0 + pos * 2.0 / 48000.0, true); });
        std::printf ("  Sync playing from ppq 1: @0 s %.3f @0.5 s %.3f @1 s %.3f\n", u.ang[1], u.ang[at (.5)], u.ang[at (1)]);
        CHECK (std::fabs (u.ang[at (.5)] - 180.f) < 0.05f || std::fabs (u.ang[at (.5)] + 180.f) < 0.05f, "sync locked");
        CHECK (std::fabs (u.ang[at (1)] + 90.f) < 0.05f, "sync locked 2");
    }
    {
        Params p = base(); p.mode = ModeOrbit; p.speed = 180.f; p.loop = 0; p.angle = 20.f;
        Traj t = trajectory (p, 4.0);
        std::printf ("  Loop off orbit 180 deg/s: @1 s %.2f moving %d; @2.5 s %.2f moving %d; @4 s %.2f\n", t.ang[at (1)], t.moving[at (1)], t.ang[at (2.5)], t.moving[at (2.5)], t.ang[at (4)]);
        CHECK (t.moving[at (1)] == 1 && t.moving[at (2.5)] == 0 && std::fabs (angDiff (t.ang[at (4)], 20.f)) < 0.01f, "loop off orbit");
        p.mode = ModeSweep; p.pathA = -30.f; p.pathB = 30.f; p.speed = 60.f;   // A->B takes 1 s
        t = trajectory (p, 3.0);
        CHECK (t.moving[at (3)] == 0 && std::fabs (angDiff (t.ang[at (3)], 50.f)) < 0.01f, "loop off sweep stops at B (%f)", t.ang[at (3)]);
        // restart counter and restart on play
        Params q = p; q.restartCount = 1;
        t = trajectory (p, 4.0, 48000.0, [&] (Engine& e, int pos) { if (pos == 48000 * 2) e.setParams (q); });
        CHECK (t.moving[at (1.5)] == 0 && t.moving[at (2.5)] == 1 && t.moving[at (3.5)] == 0 && std::fabs (angDiff (t.ang[at (2.5)], 20.f)) < 0.01f, "restartCount");
        p.restartOnPlay = 1; p.loop = 1; p.mode = ModeOrbit; p.speed = 90.f;
        t = trajectory (p, 2.0, 48000.0, [] (Engine& e, int pos) { e.setTransport (120.0, 0.0, pos >= 48000); });
        std::printf ("  restartOnPlay: @1 s %.2f, play starts @1 s, @2 s %.2f (expected 110)\n", t.ang[at (1)], t.ang[at (2)]);
        CHECK (std::fabs (angDiff (t.ang[at (2)], 110.f)) < 0.2f, "restartOnPlay");
    }
}

//==============================================================================
static float maxStep (const Out& o, int a, int b)
{
    float m = 0.f;
    for (int c = 0; c < 8; ++c)
        for (int i = std::max (1, a); i < b; ++i) m = std::max (m, std::fabs (o.ch[c][(size_t) i] - o.ch[c][(size_t) i - 1]));
    return m;
}

static void testClicks()
{
    std::printf ("[click-free jumps] (DC input 1.0, max per-sample output step)\n");
    const double sr = 48000.0;
    auto dc = [] (int, int) { return 1.f; };
    Params a = base();
    struct J { float from, to; const char* name; };
    for (J j : { J { 0.f, 180.f, "0 -> 180" }, J { -170.f, 170.f, "-170 -> 170 (across back)" }, J { -30.f, 30.f, "L -> R" }, J { 0.f, 90.f, "0 -> 90" } })
    {
        Params p = a, q = a; p.angle = j.from; q.angle = j.to;
        Out o = render (sr, { { 0, p }, { 24000, q } }, 48000, 512, dc, false);
        float ss = 0.f; for (int c = 0; c < 8; ++c) ss += o.ch[c][24000 + 120] * o.ch[c][24000 + 120];
        std::printf ("  jump %-28s max step %.4f, energy mid-crossfade %.4f\n", j.name, maxStep (o, 24000, 48000), ss);
        CHECK (maxStep (o, 24000, 48000) < 0.05f, "jump click");
        CHECK (std::fabs (ss - 1.f) < 0.01f, "crossfade energy dip");
    }
    {
        Params p = a, q = a; q.dist = 1.f; q.rolloff = 6.f; q.trimDb = 12.f; q.spread = 1.f; q.width = 180.f;
        Out o = render (sr, { { 0, p }, { 24000, q } }, 48000, 512, dc, true);
        std::printf ("  jump dist 0->1 + trim +12 + spread + width (stereo): max step %.4f\n", maxStep (o, 24000, 48000));
        CHECK (maxStep (o, 24000, 48000) < 0.05f, "param jump click");
    }
    for (float sp : { 90.f, 720.f })
    {
        Params p = a; p.mode = ModeOrbit; p.speed = sp;
        Out o = render (sr, { { 0, p } }, 96000, 512, dc, false);
        std::printf ("  reference: smooth orbit %.0f deg/s, max step %.4f\n", sp, maxStep (o, 4800, 96000));
    }
    {
        Params p = a, q = a; p.delayOn = 1; p.dist = 0.2f; q = p; q.delayOn = 0;
        Out o = render (sr, { { 0, p }, { 24000, q } }, 48000, 512, [] (int, int i) { return (float) std::sin (i * 0.01); }, false);
        std::printf ("  delayOn toggle (6 m, slow sine): max step %.4f (signal's own step %.4f)\n", maxStep (o, 24000, 48000), 0.01f * 0.71f);
    }
}

//==============================================================================
static bool isSub (float v) { return std::fpclassify (v) == FP_SUBNORMAL; }

static void testRobustness()
{
    std::printf ("[robustness]\n");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        std::mt19937 rng (1234);
        std::uniform_real_distribution<float> U (0.f, 1.f);
        const int n = (int) (sr * 10), silenceFrom = (int) (sr * 7);
        Sched s;
        for (int pos = 0; pos < silenceFrom; pos += 256 + (int) (U (rng) * 2000))
        {
            Params p;
            p.angle = U (rng) * 400 - 200; p.dist = U (rng) * 1.2f - 0.1f; p.distMaxM = U (rng) * 320;
            p.spread = U (rng); p.focus = U (rng); p.width = U (rng) * 200; p.useCentre = U (rng) > 0.5f;
            p.rolloff = U (rng) * 24; p.air = U (rng); p.delayOn = U (rng) > 0.5f; p.doppler = U (rng) > 0.5f;
            p.distSpreadOn = U (rng) > 0.5f; p.distSpread = U (rng); p.lfeSend = U (rng); p.trimDb = U (rng) * 36 - 24;
            p.mode = (int) (U (rng) * 6); p.speed = U (rng) * 720; p.orbitDir = U (rng) > 0.5f ? 1 : -1; p.sync = U (rng) > 0.7f;
            p.syncBeats = U (rng) * 16; p.loop = U (rng) > 0.3f; p.phase = U (rng); p.pathA = U (rng) * 360 - 180; p.pathB = U (rng) * 360 - 180;
            p.fig8Angle = U (rng) * 180; p.fig8Dist = U (rng); p.wanderAmount = U (rng) * 180; p.wanderRate = U (rng) * 10; p.seed = (int) (U (rng) * 1000);
            if (U (rng) > 0.95f) p.angle = NAN;
            if (U (rng) > 0.95f) p.dist = INFINITY;
            s.push_back ({ pos, p });
        }
        std::mt19937 rn (99);
        std::uniform_real_distribution<float> N (-1.f, 1.f);
        std::vector<float> noise ((size_t) n * 2);
        for (auto& v : noise) v = N (rn);
        for (int stereo = 0; stereo < 2; ++stereo)
        {
            Out o = render (sr, s, n, 300, [&] (int c, int i) { return i < silenceFrom ? noise[(size_t) i * 2 + c] : 0.f; }, stereo != 0,
                            [] (Engine& e, int pos) { e.setTransport (60.0 + (pos % 7) * 20.0, pos / 10000.0, (pos / 30000) % 2 == 0); });
            bool finite = true; int subs = 0; float mx = 0.f; bool tailZero = true;
            for (int c = 0; c < 8; ++c)
                for (int i = 0; i < n; ++i)
                {
                    const float v = o.ch[c][(size_t) i];
                    if (! std::isfinite (v)) finite = false;
                    if (isSub (v)) ++subs;
                    mx = std::max (mx, std::fabs (v));
                    if (i > n - (int) (sr * 0.5) && v != 0.f) tailZero = false;
                }
            std::printf ("  %.1f kHz %s: finite %d, max |out| %.2f, subnormal samples %d, exact zero 2.5 s into silence %d\n", sr / 1000, stereo ? "stereo" : "mono  ", (int) finite, mx, subs, (int) tailZero);
            CHECK (finite && subs == 0 && mx < 20.f && tailZero, "robustness");
        }
    }
    // silence in = exact zero out (from reset, motion + LFE + delay)
    {
        Params p; p.mode = ModeRandom; p.lfeSend = 1.f; p.delayOn = 1; p.doppler = 1; p.dist = 0.5f; p.spread = 0.5f; p.trimDb = 12.f;
        Out o = render (48000.0, { { 0, p } }, 96000, 333, [] (int, int) { return 0.f; }, true);
        bool zero = true; for (int c = 0; c < 8; ++c) for (float v : o.ch[c]) if (v != 0.f || std::signbit (v)) zero = false;
        std::printf ("  silence in -> exact +0 out: %d\n", (int) zero);
        CHECK (zero, "silence not exact zero");
    }
    // in-place: out[0], out[1] alias inL, inR
    {
        Params p = base(); p.angle = 37.f; p.spread = 0.3f; p.delayOn = 1; p.dist = 0.1f;
        const int n = 4800;
        std::vector<float> L (n), R (n);
        for (int i = 0; i < n; ++i) { L[(size_t) i] = std::sin (i * 0.03f); R[(size_t) i] = std::cos (i * 0.05f); }
        Out ref = render (48000.0, { { 0, p } }, n, 256, [&] (int c, int i) { return c ? R[(size_t) i] : L[(size_t) i]; }, true);
        Engine e; e.prepare (48000.0, 256); e.setParams (p);
        std::vector<float> o[8]; float* outs[8];
        for (int c = 0; c < 8; ++c) { o[c].assign (n, 0.f); outs[c] = o[c].data(); }
        outs[0] = L.data(); outs[1] = R.data();
        for (int pos = 0; pos < n; pos += 256)
        {
            float* op[8]; for (int c = 0; c < 8; ++c) op[c] = outs[c] + pos;
            e.process (L.data() + pos, R.data() + pos, op, std::min (256, n - pos));
        }
        bool same = std::memcmp (L.data(), ref.ch[0].data(), n * 4) == 0 && std::memcmp (R.data(), ref.ch[1].data(), n * 4) == 0;
        std::printf ("  in-place (out[0]=inL, out[1]=inR) identical: %d\n", (int) same);
        CHECK (same, "in-place");
    }
}

static void testBlockSize()
{
    std::printf ("[block-size independence]\n");
    const double sr = 48000.0;
    const int n = 48000 * 6;
    Sched s;
    Params p = base(); p.air = 1.f; p.lfeSend = 0.5f; p.delayOn = 1; p.dist = 0.3f; p.mode = ModeFigure8; p.spread = 0.3f;
    s.push_back ({ 0, p });
    p.mode = ModeRandom; p.doppler = 1; p.width = 120.f; s.push_back ({ 50001, p });
    p.mode = ModeLine; p.angle = 170.f; p.focus = 0.6f; s.push_back ({ 100003, p });
    p.mode = ModeOrbit; p.doppler = 0; p.distSpreadOn = 1; p.dist = 0.05f; s.push_back ({ 150007, p });
    p.delayOn = 0; p.angle = -100.f; p.trimDb = -6.f; s.push_back ({ 200011, p });
    p.mode = ModeSweep; p.loop = 0; p.useCentre = 0; s.push_back ({ 250013, p });
    std::mt19937 rn (5); std::uniform_real_distribution<float> N (-1.f, 1.f);
    std::vector<float> noise ((size_t) n * 2); for (auto& v : noise) v = N (rn);
    auto in = [&] (int c, int i) { return noise[(size_t) i * 2 + c]; };
    for (int stereo = 0; stereo < 2; ++stereo)
    {
        Out ref = render (sr, s, n, 512, in, stereo != 0);
        bool all = true;
        for (int b : { 1, 7, 32, 64, 333, 4096 })
        {
            Out o = render (sr, s, n, b, in, stereo != 0);
            for (int c = 0; c < 8; ++c) if (std::memcmp (o.ch[c].data(), ref.ch[c].data(), sizeof (float) * n) != 0) all = false;
        }
        std::printf ("  %s, blocks 1/7/32/64/333/4096 vs 512: bit-identical %d\n", stereo ? "stereo" : "mono", (int) all);
        CHECK (all, "block size dependence");
    }
}

static void testLfe()
{
    std::printf ("[lfe]\n");
    const double sr = 48000.0;
    auto rmsLfe = [&] (Params q, float f, bool stereo) {
        Out o = render (sr, { { 0, q } }, 48000, 512, [&] (int, int i) { return (float) std::sin (2.0 * 3.14159265358979 * f * i / sr); }, stereo);
        double s = 0; for (int i = 24000; i < 48000; ++i) s += o.ch[OutLFE][(size_t) i] * o.ch[OutLFE][(size_t) i];
        return std::sqrt (s / 24000.0) * std::sqrt (2.0);
    };
    Params q = base(); q.lfeSend = 1.f;
    const double g30 = rmsLfe (q, 30.f, false), g120 = rmsLfe (q, 120.f, false), g480 = rmsLfe (q, 480.f, false);
    std::printf ("  send 1, mono: 30 Hz %.2f dB, 120 Hz %.2f dB, 480 Hz %.1f dB\n", 20 * std::log10 (g30), 20 * std::log10 (g120), 20 * std::log10 (g480));
    CHECK (std::fabs (20 * std::log10 (g120) + 3.01) < 0.1 && g480 < 0.01, "lfe filter");
    float mn = 1e9f, mx = 0.f;
    for (float a : { 0.f, 45.f, 90.f, 150.f, 180.f, -120.f }) { q.angle = a; q.spread = a / 360.f + 0.5f; const float v = (float) rmsLfe (q, 40.f, true); mn = std::min (mn, v); mx = std::max (mx, v); }
    std::printf ("  stereo, angle/spread varied: LFE level spread %.4f dB\n", 20 * std::log10 (mx / mn));
    CHECK (mx / mn < 1.0001f, "lfe depends on angle");
    q.lfeSend = 0.f;
    CHECK (rmsLfe (q, 40.f, false) == 0.0, "lfe send 0 not silent");
    std::printf ("  distance spread (spread 0 / 0.5, amount 1): d0 %.2f/%.2f d.1 %.2f/%.2f d.5 %.2f/%.2f d1 %.2f/%.2f\n",
                 Engine::effectiveSpread (0, 0, true, 1), Engine::effectiveSpread (.5f, 0, true, 1), Engine::effectiveSpread (0, .1f, true, 1), Engine::effectiveSpread (.5f, .1f, true, 1),
                 Engine::effectiveSpread (0, .5f, true, 1), Engine::effectiveSpread (.5f, .5f, true, 1), Engine::effectiveSpread (0, 1, true, 1), Engine::effectiveSpread (.5f, 1, true, 1));
}

static void testCpu()
{
    std::printf ("[cpu]\n");
    const double sr = 48000.0;
    const int secs = 30, n = (int) sr * secs;
    struct C { const char* name; Params p; bool stereo; };
    Params a; a.mode = ModeOrbit; a.speed = 120.f;
    Params b = a; b.spread = 0.6f; b.delayOn = 1; b.doppler = 1; b.dist = 0.4f; b.lfeSend = 0.5f; b.distSpreadOn = 1;
    Params c = b; c.doppler = 0; c.mode = ModeFigure8;
    for (C cfg : { C { "mono orbit, spread 0, no delay", a, false }, C { "stereo orbit, spread .6, delay+doppler, LFE", b, true }, C { "stereo fig-8, spread .6, delay no doppler", c, true } })
    {
        Engine e; e.prepare (sr, 512); e.setParams (cfg.p);
        std::vector<float> L (512, 0.1f), R (512, -0.1f), o[8]; float* outs[8];
        for (int k = 0; k < 8; ++k) { o[k].assign (512, 0.f); outs[k] = o[k].data(); }
        for (int k = 0; k < 512; ++k) { L[(size_t) k] = std::sin (k * 0.1f); R[(size_t) k] = std::cos (k * 0.07f); }
        const auto t0 = std::chrono::steady_clock::now();
        for (int pos = 0; pos < n; pos += 512) e.process (L.data(), cfg.stereo ? R.data() : nullptr, outs, 512);
        const double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("  %-48s %.2f ms per second of audio (%.2f %% of one core)\n", cfg.name, el / secs * 1000.0, el / secs * 100.0);
    }
}

int main()
{
    testPanLaw();
    testStereo();
    testDistance();
    testDoppler();
    testMotion();
    testClicks();
    testRobustness();
    testBlockSize();
    testLfe();
    testCpu();
    std::printf (failures ? "\n%d FAILURE(S)\n" : "\nALL PASSED\n", failures);
    return failures ? 1 : 0;
}
