// Reach offline tests: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Reach/Source -I plugins/batch4/Liturgy/Source plugins/cantrips3/Reach/tests/t_rch.cpp
#include "ReachDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <set>
#include <string>

static int fails = 0, checks = 0;
#define CHECK(c) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

using namespace rch;
static const double SR = 48000.0;

// a synthetic voice: a glottal saw gliding 110 -> 170 Hz through three formants, in syllables
static std::vector<float> voice (double secs)
{
    const int n = (int) (SR * secs);
    std::vector<float> v ((size_t) n);
    double ph = 0.0, y1[3] = { 0, 0, 0 }, y2[3] = { 0, 0, 0 };
    const double fr[3] = { 700, 1200, 2600 }, bw[3] = { 90, 110, 160 };
    for (int i = 0; i < n; ++i)
    {
        const double t = (double) i / SR, f0 = 110.0 + 60.0 * t / secs;
        ph += f0 / SR; if (ph >= 1.0) ph -= 1.0;
        const double src = (ph - 0.5) * 2.0 - 0.6 * std::sin (6.28318 * ph * 2.0);
        double s = 0.0;
        for (int k = 0; k < 3; ++k)
        {
            const double r = std::exp (-3.14159 * bw[k] / SR), c1 = 2.0 * r * std::cos (6.283185 * fr[k] / SR), c2 = -r * r;
            const double y = (1.0 - r) * src + c1 * y1[k] + c2 * y2[k]; y2[k] = y1[k]; y1[k] = y; s += y * (k == 0 ? 1.0 : 0.6);
        }
        const double syl = 0.5 + 0.5 * std::sin (6.28318 * 3.0 * t - 1.5);
        v[(size_t) i] = (float) (s * 0.22 * (0.15 + 0.85 * syl));
    }
    return v;
}
static std::vector<float> defaults()
{
    std::vector<float> p ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    return p;
}
static double rms (const std::vector<float>& x, size_t a, size_t b)
{
    b = std::min (b, x.size()); if (b <= a) return 0.0;
    double e = 0; for (size_t i = a; i < b; ++i) e += (double) x[i] * x[i];
    return std::sqrt (e / (double) (b - a));
}
// dominant period (samples) by autocorrelation between lags 100 and 900
static int periodOf (const std::vector<float>& x, size_t a, size_t b)
{
    int best = 0; double bv = -1e18;
    for (int lag = 100; lag < 900; ++lag)
    {
        double c = 0; for (size_t i = a; i + (size_t) lag < b; ++i) c += (double) x[i] * x[i + (size_t) lag];
        if (c > bv) { bv = c; best = lag; }
    }
    return best;
}
static std::vector<float> run (const std::vector<float>& in, const std::vector<float>& p, unsigned seed = 1, bool right = false)
{
    Dsp d; d.prepare (SR); d.regenerate (seed); d.setParams (p.data());
    std::vector<float> o; o.reserve (in.size());
    double out[8];
    const int lat = d.getLatencySamples();
    for (size_t i = 0; i < in.size() + (size_t) lat; ++i)
    {
        d.process (i < in.size() ? in[i] : 0.0f, i < in.size() ? in[i] : 0.0f, out);
        if ((int) i >= lat) o.push_back ((float) (right ? out[1] : out[0]));
    }
    return o;
}

int main()
{
    const auto v = voice (3.0);
    auto p = defaults();

    // ---- Reach 0: the voice, delayed by one frame, untouched ----
    {
        auto q = p; q[pReach] = 0; q[pSpark] = 100;
        const auto o = run (v, q);
        double worst = 0; for (size_t i = 0; i < v.size(); ++i) worst = std::max (worst, (double) std::abs (o[i] - v[i]));
        std::printf ("Reach 0: worst difference from the voice %.2g\n", worst);
        CHECK (worst < 1.0e-6);
        Dsp d; d.prepare (SR); CHECK (d.getLatencySamples() == 512);
    }
    // ---- Reach 100: the machine, on its own pitch ----
    {
        auto q = p; q[pReach] = 100; q[pSpark] = 0; q[pGrit] = 0; q[pHold] = 1;
        for (float hz : { 110.0f, 130.0f, 200.0f, 300.0f })
        {
            q[pPitch] = hz;
            const auto o = run (v, q);
            const int per = periodOf (o, (size_t) (1.0 * SR), (size_t) (1.15 * SR));
            std::printf ("Machine Pitch %.0f Hz: period %d samples (%.1f Hz)\n", hz, per, SR / per);
            { const double k = std::round (per * hz / SR); CHECK (k >= 1 && std::abs (per - k * SR / hz) < 0.03 * per); }   // (the autocorrelation may pick a multiple of the period)
        }
        // not the voice any more: no more correlated with it than chance
        q[pPitch] = 130;
        const auto o = run (v, q);
        double num = 0, a = 0, b = 0; for (size_t i = 0; i < v.size(); ++i) { num += (double) o[i] * v[i]; a += (double) o[i] * o[i]; b += (double) v[i] * v[i]; }
        std::printf ("Reach 100: correlation with the voice %.3f\n", num / std::sqrt (a * b));
        CHECK (std::abs (num / std::sqrt (a * b)) < 0.4);
        // level: about the voice's
        const double rv = rms (v, (size_t) (0.5 * SR), (size_t) (2.5 * SR)), ro = rms (o, (size_t) (0.5 * SR), (size_t) (2.5 * SR));
        std::printf ("level: voice %.4f, machine %.4f (%.1f dB)\n", rv, ro, 20 * std::log10 (ro / rv));
        CHECK (std::abs (20 * std::log10 (ro / rv)) < 5.0);
        // a quiet voice stays quiet
        std::vector<float> quiet (v); for (auto& x : quiet) x *= 0.05f;
        const auto oq = run (quiet, q);
        CHECK (rms (oq, (size_t) (0.5 * SR), (size_t) (2.5 * SR)) < 0.15 * ro);
    }
    // ---- the pixels: Colours limit the levels, Frame Hold slows the picture, Bands coarsen it ----
    {
        auto q = p; q[pReach] = 100; q[pSpark] = 0;
        auto cols = [&] (float colours, float hold, float bands, int& pushes)
        {
            q[pColours] = colours; q[pHold] = hold; q[pBands] = bands;
            Dsp d; d.prepare (SR); d.setParams (q.data());
            double out[8]; Dsp::View vw; std::set<int> levels; int lastHead = -1; pushes = 0;
            for (int i = 0; i < (int) (2.0 * SR); ++i)
            {
                d.process (v[(size_t) i], v[(size_t) i], out);
                if ((i & 63) == 0) { d.fillView (vw); if (vw.pixHead != lastHead) { ++pushes; lastHead = vw.pixHead; } }
            }
            d.fillView (vw);
            for (int c = 0; c < kCols; ++c) for (int r = 0; r < kRows; ++r) { const int u = vw.pix[(size_t) (c * kRows + r)]; if (u > 0) levels.insert (u); }
            return (int) levels.size();
        };
        int p1, p2, p3;
        const int lv3 = cols (3, 1, 20, p1), lv30 = cols (30, 1, 20, p2);
        std::printf ("pixels: %d distinct levels at Colours 3, %d at 30\n", lv3, lv30);
        CHECK (lv3 <= 4 && lv30 > lv3);
        cols (10, 1, 20, p1); cols (10, 4, 20, p3);
        std::printf ("pixels: %d new columns seen at Frame Hold 1, %d at 4\n", p1, p3);
        CHECK (p3 * 2 < p1);
    }
    // ---- grit lowers the number of distinct values ----
    {
        auto q = p; q[pReach] = 100; q[pSpark] = 0;
        auto distinct = [&] (float grit) { q[pGrit] = grit; const auto o = run (v, q); std::set<float> s; for (size_t i = (size_t) SR; i < (size_t) (1.5 * SR); ++i) s.insert (o[i]); return (int) s.size(); };
        const int a = distinct (0), b = distinct (100);
        std::printf ("grit: %d distinct values at 0, %d at 100\n", a, b);
        CHECK (b * 4 < a);
    }
    // ---- the spark: only in the gap, only while the voice speaks ----
    {
        auto hf = [&] (const std::vector<float>& x, size_t a, size_t b) { double e = 0; for (size_t i = a + 1; i < b; ++i) { const double d = x[i] - x[i - 1]; e += d * d; } return e; };
        auto q = p; q[pGrit] = 0;
        q[pReach] = 100; q[pSpark] = 100; const auto a100 = run (v, q); q[pSpark] = 0; const auto b100 = run (v, q);
        CHECK (a100 == b100);                                   // no gap, no spark
        q[pReach] = 0; q[pSpark] = 100; const auto a0 = run (v, q); q[pSpark] = 0; const auto b0 = run (v, q);
        CHECK (a0 == b0);
        q[pReach] = 50; q[pSpark] = 100; const auto a50 = run (v, q); q[pSpark] = 0; const auto b50 = run (v, q);
        const double e1 = hf (a50, (size_t) SR, (size_t) (2.5 * SR)), e0 = hf (b50, (size_t) SR, (size_t) (2.5 * SR));
        std::printf ("spark at Reach 50: high-frequency energy %.2f with, %.2f without\n", e1, e0);
        CHECK (e1 > 1.2 * e0);
        // silence in, silence out, even with the spark up
        std::vector<float> sil ((size_t) (SR * 2.0), 0.0f);
        q[pSpark] = 100; const auto os = run (sil, q);
        CHECK (rms (os, 0, os.size()) == 0.0);
        // the spark follows the voice: a quiet voice sparks less
        std::vector<float> quiet (v); for (auto& x : quiet) x *= 0.02f;
        q[pSpark] = 100; const auto oq = run (quiet, q), oq0 = [&] { auto r = q; r[pSpark] = 0; return run (quiet, r); }();
        double d = 0; for (size_t i = 0; i < oq.size(); ++i) d += std::abs (oq[i] - oq0[i]);
        std::printf ("spark under a very quiet voice: total difference %.4f\n", d);
        CHECK (d < 2.0);
    }
    // ---- stereo: both channels, finite, the same seed repeats ----
    {
        auto q = p; q[pReach] = 50;
        const auto a = run (v, q, 3), b = run (v, q, 3), c = run (v, q, 4);
        CHECK (a == b); CHECK (a != c);
        const auto r = run (v, q, 3, true);
        CHECK (rms (r, (size_t) SR, (size_t) (2 * SR)) > 0.01);
    }
    // ---- the export: the sound at several Reach settings and a sweep ----
    {
        auto q = p; q[pSpark] = 0;
        std::vector<float> L, R, L2, R2;
        CHECK (renderTake (v.data(), (int) v.size(), SR, q.data(), 1, true, L, R));
        CHECK (L.size() == v.size() + (size_t) (0.35 * SR));
        // early: close to the voice; late: not
        auto corr = [&] (size_t a, size_t b) { double n = 0, x = 0, y = 0; for (size_t i = a; i < b; ++i) { n += (double) L[i] * v[i]; x += (double) L[i] * L[i]; y += (double) v[i] * v[i]; } return n / std::sqrt (x * y + 1e-12); };
        const double early = corr ((size_t) (0.05 * SR), (size_t) (0.4 * SR)), late = corr ((size_t) (2.6 * SR), (size_t) (2.95 * SR));
        std::printf ("sweep: correlation with the voice %.2f early, %.2f late\n", early, late);
        CHECK (early > 0.8 && std::abs (late) < 0.5);
        q[pReach] = 0; CHECK (renderTake (v.data(), (int) v.size(), SR, q.data(), 1, false, L2, R2));
        double w = 0; for (size_t i = 0; i < v.size(); ++i) w = std::max (w, (double) std::abs (L2[i] - v[i]));
        CHECK (w < 1e-6);
        std::vector<float> tiny (100, 0.2f); CHECK (! renderTake (tiny.data(), 100, SR, q.data(), 1, false, L2, R2));
    }
    // ---- every preset and every extreme: finite, in range, and CPU ----
    {
        const auto& ps = presets();
        for (size_t k = 0; k < ps.size() + 2; ++k)
        {
            std::vector<float> q;
            if (k < ps.size()) q = sk::presetValues (ps[k], kParams, kNumParams);
            else { q.resize ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) q[(size_t) i] = k == ps.size() ? kParams[i].lo : kParams[i].hi; }
            std::vector<float> loud (v); for (auto& x : loud) x *= 1.8f;
            const auto o = run (loud, q);
            bool finite = true; double pk = 0; for (float x : o) { if (! std::isfinite (x)) finite = false; pk = std::max (pk, (double) std::abs (x)); }
            CHECK (finite && pk <= 1.0001);
        }
        auto q = p; q[pReach] = 60; q[pPitch] = 400; q[pBands] = 64;
        auto t0 = std::chrono::steady_clock::now();
        run (v, q);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("worst case (400 Hz, 64 bands): %.0fx real time\n", 3.0 / secs);
        CHECK (3.0 / secs > 20.0);
    }
    // ---- the live engine: ARM INPUT, AUDITION ----
    {
        Dsp d; d.prepare (SR); auto q = p; d.setParams (q.data());
        double out[8];
        d.command (cmdArm);
        for (int i = 0; i < (int) (SR * 4.0); ++i) { const double in = i > 4800 && i < (int) (1.5 * SR) ? (double) v[(size_t) i] : 0.0; d.process (in, in, out); }
        Dsp::View vw; d.fillView (vw);
        CHECK (vw.hasSound && ! vw.playing);
        d.command (cmdPlay);
        double pk = 0; int last = 0;
        for (int i = 0; i < (int) (SR * 3.0); ++i) { d.process (0.0, 0.0, out); pk = std::max (pk, std::abs (out[0])); if (std::abs (out[0]) > 1e-4) last = i; }
        d.fillView (vw);
        std::printf ("audition: peak %.3f, sound until %.2f s\n", pk, last / SR);
        CHECK (pk > 0.02 && ! vw.playing && last > (int) (SR * 1.0));
    }
    // ---- The Core (2.0) ----
    {
        auto q = sk::presetValues (presets()[10], kParams, kNumParams);
        CHECK (std::string (presets()[10].name) == "Ancient Core" && q[pMachine] == mCore);
        const int n = (int) v.size();
        // it is Liturgy's Ancient Core, sample for sample, with the same seed
        {
            Dsp d; d.prepare (SR); d.regenerate (7u); d.setParams (q.data());
            ltg::Dsp t; t.prepare (SR); t.setOutput (sk::OutMode::stereo, 0.0); t.regenerate (7u);
            const auto w = sk::presetValues (ltg::presets()[0], ltg::kParams, ltg::kNumParams); t.setParams (w.data());
            CHECK (std::string (ltg::presets()[0].name) == "Ancient Core");
            CHECK (d.getLatencySamples() == t.getLatencySamples());
            double diff = 0.0, big = 0.0;
            for (int i = 0; i < n; ++i)
            {
                double a[8] = {}, b[8] = {}; d.process (v[(size_t) i], v[(size_t) i], a); t.process (v[(size_t) i], v[(size_t) i], b);
                diff = std::max (diff, std::max (std::abs (a[0] - softLimit (b[0])), std::abs (a[1] - softLimit (b[1])))); big = std::max (big, std::abs (a[0]));
            }
            std::printf ("The Core against Liturgy: biggest difference %g (peak %.2f)\n", diff, big);
            CHECK (diff == 0.0 && big > 0.05);
        }
        // the latency the host is told is the engine's, at every rate and for both machines
        for (double r : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
            for (int m = 0; m < 2; ++m)
            {
                auto z = p; z[pMachine] = (float) m; Dsp d; d.prepare (r); d.setParams (z.data());
                CHECK (d.getLatencySamples() == latencyOf (z.data(), r) && d.getLatencySamples() <= d.maxLatencySamples());
            }
        // Machine Pitch picks the nearest note, inside Liturgy's four octaves over its whole range
        CHECK (coreNote (73.0f) == 38 && coreNote (130.0f) == 48 && coreNote (440.0f) == 69);
        for (float hz = 60.0f; hz <= 400.0f; hz += 1.0f)
        {
            auto z = q; z[pPitch] = hz; CoreValues c; coreSettings (z.data(), c);
            CHECK ((int) (12 * (c[ltg::pOctave] + 1) + c[ltg::pRoot]) == coreNote (hz));
        }
        // Reach 0 is the voice (late by the latency); its dials do something; a seed repeats
        auto full = q; full[pReach] = 100;
        const auto base = run (v, full);
        {
            auto z = q; z[pReach] = 0; std::vector<float> half (v); for (auto& x : half) x *= 0.4f;   // (under the ceiling)
            const auto o = run (half, z);   // (run() has taken the latency off)
            double worst = 0; for (int i = 0; i < n; ++i) worst = std::max (worst, (double) std::abs (o[(size_t) i] - half[(size_t) i]));
            std::printf ("The Core at Reach 0: worst difference from the voice %g\n", worst);
            CHECK (worst < 1e-3);
            CHECK (run (v, full) == base);
            for (auto [id, val] : std::vector<std::pair<int, float>> { { pIntone, 0 }, { pDepth, 100 }, { pChamber, 100 }, { pGrit, 80 }, { pPitch, 200 } })
            {
                auto y = full; y[(size_t) id] = val; const auto o2 = run (v, y);
                double e = 0; for (size_t i = 0; i < o2.size(); ++i) e += std::pow (o2[i] - base[i], 2.0);
                CHECK (std::sqrt (e / (double) o2.size()) > 0.02 * rms (base, 0, base.size()));
            }
            // Pixel's own dials leave it alone
            auto y = full; y[pBands] = 4; y[pHold] = 16; y[pColours] = 2; y[pMachineLvl] = 12; CHECK (run (v, y) == base);
            // the spark is heard near the middle and nowhere at 0
            auto a = q; a[pReach] = 50; a[pSpark] = 0; auto b = a; b[pSpark] = 100; CHECK (run (v, a) != run (v, b));
            a[pReach] = 0; b[pReach] = 0; CHECK (run (v, a) == run (v, b));
        }
        // and The Core's dials leave Pixel alone
        { auto y = p; y[pIntone] = 0; y[pDepth] = 100; y[pChamber] = 100; CHECK (run (v, y) == run (v, p)); }
        // changing the machine while it sounds: no step bigger than the sound's own, and no gap longer than The Core's look-ahead
        {
            Dsp d; d.prepare (SR); auto z = p; z[pSpark] = 0; z[pGrit] = 0; z[pReach] = 60; d.setParams (z.data());
            double prev = 0, atSwitch = 0, usual = 0; int quiet = 0, longest = 0;
            for (int i = 0; i < (int) (SR * 6.0); ++i)
            {
                if (i % 24000 == 0) { z[pMachine] = (float) ((i / 24000) & 1); d.setParams (z.data()); }
                const double x = 0.2 * std::sin (6.283185307 * 200.0 * i / SR); double o[8] = {}; d.process (x, x, o);
                const double step = std::abs (o[0] - prev); prev = o[0];
                if (i > 24000) { if (i % 24000 < 4000) atSwitch = std::max (atSwitch, step); else usual = std::max (usual, step); }
                quiet = std::abs (o[0]) < 1e-4 ? quiet + 1 : 0; if (i > 24000) longest = std::max (longest, quiet);
            }
            std::printf ("change of machine: biggest step %.4f, usual %.4f, longest gap %.1f ms\n", atSwitch, usual, 1000.0 * longest / SR);
            CHECK (atSwitch < usual * 1.6 + 1e-3); CHECK (longest < (int) (0.06 * SR));
        }
        // the exported takes: the same as live, and the sweep starts as the voice
        {
            std::vector<float> L2, R2; CHECK (renderTake (v.data(), n, SR, full.data(), 1, false, L2, R2));
            double worst = 0;
            for (int i = 0; i < n; ++i) worst = std::max (worst, (double) std::abs (base[(size_t) i] - L2[(size_t) i]));
            CHECK (worst < 1e-6);
            CHECK (renderTake (v.data(), n, SR, full.data(), 1, true, L2, R2));
            auto corr = [&] (int a, int b) { double xy = 0, xx = 0, yy = 0; for (int i = a; i < b; ++i) { xy += (double) v[(size_t) i] * L2[(size_t) i]; xx += (double) v[(size_t) i] * v[(size_t) i]; yy += (double) L2[(size_t) i] * L2[(size_t) i]; } return xy / std::sqrt (xx * yy + 1e-18); };
            std::printf ("The Core's sweep: correlation with the voice %.2f early, %.2f late\n", corr (4000, 14000), corr (n - 20000, n - 4000));
            CHECK (corr (4000, 14000) > 0.95 && corr (n - 20000, n - 4000) < 0.7);
        }
        auto t0 = std::chrono::steady_clock::now(); run (v, full);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("The Core: %.0fx real time\n", (double) n / SR / secs); CHECK ((double) n / SR / secs > 8.0);
    }
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
