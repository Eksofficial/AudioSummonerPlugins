// Horizon offline tests: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Horizon/Source plugins/cantrips3/Horizon/tests/t_hzn.cpp
#include "HorizonDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <set>

static int fails = 0, checks = 0;
#define CHECK(c) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

using namespace hzn;
static const double SR = 48000.0;

static std::vector<float> sine (double hz, double secs, double amp = 0.6)
{
    std::vector<float> v ((size_t) (SR * secs));
    for (size_t i = 0; i < v.size(); ++i) v[i] = (float) (amp * std::sin (6.283185307179586 * hz * (double) i / SR));
    return v;
}
static std::vector<float> noise (double secs, double amp = 0.4)
{
    std::vector<float> v ((size_t) (SR * secs)); unsigned s = 12345u;
    for (auto& x : v) { s = s * 1664525u + 1013904223u; x = (float) (amp * ((s >> 8) / 16777216.0 * 2.0 - 1.0)); }
    return v;
}
static std::vector<float> hit (double secs = 0.4)
{
    std::vector<float> v ((size_t) (SR * secs)); unsigned s = 777u;
    for (size_t i = 0; i < v.size(); ++i) { s = s * 1664525u + 1013904223u; const double t = (double) i / SR; v[i] = (float) (((s >> 8) / 16777216.0 - 0.5) * 0.6 * std::exp (-t * 12.0) + 0.5 * std::sin (6.28318 * 180.0 * t) * std::exp (-t * 9.0)); }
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
// pitch by upward zero crossings in a window
static double hzOf (const std::vector<float>& x, size_t a, size_t b)
{
    b = std::min (b, x.size()); int c = 0; double first = -1, last = -1;
    for (size_t i = a + 1; i < b; ++i) if (x[i - 1] < 0 && x[i] >= 0) { const double fr = (double) i - x[i] / (x[i] - x[i - 1]); if (first < 0) first = fr; last = fr; ++c; }
    return c > 2 ? (double) (c - 1) * SR / (last - first) : 0.0;
}
// energy above hz, crude (difference filter twice)
static double highRatio (const std::vector<float>& x, size_t a, size_t b)
{
    b = std::min (b, x.size()); double hi = 0, all = 1e-12;
    for (size_t i = a + 2; i < b; ++i) { const double d = x[i] - 2.0 * x[i - 1] + x[i - 2]; hi += d * d; all += (double) x[i] * x[i]; }
    return hi / all;
}

int main()
{
    auto p = defaults();
    const auto src = hit (0.4);

    // ---- takes line up ----
    {
        p[pLength] = 4; p[pAfter] = 2;
        std::vector<float> wL, wR, fL, fR, eL, eR;
        CHECK (renderTake (src.data(), (int) src.size(), SR, p.data(), 1, partWhole, wL, wR));
        CHECK (renderTake (src.data(), (int) src.size(), SR, p.data(), 1, partFall, fL, fR));
        CHECK (renderTake (src.data(), (int) src.size(), SR, p.data(), 1, partEcho, eL, eR));
        const size_t Ls = (size_t) (4 * SR);
        CHECK (fL.size() == Ls);
        const size_t lead = (size_t) (int) (0.03 * SR);   // (1.2.0) the echo take starts 30 ms early, fading in as the fall fades out
        CHECK (wL.size() + lead == Ls + eL.size());
        double d1 = 0, d2 = 0, d3 = 0;
        for (size_t i = 0; i + (size_t) (0.04 * SR) < Ls; ++i) d1 = std::max (d1, (double) std::abs (wL[i] - fL[i]));
        for (size_t i = lead; i < eL.size(); ++i) d2 = std::max (d2, (double) std::abs (wL[Ls - lead + i] - eL[i]));
        for (size_t i = 0; i < lead; ++i) d3 = std::max (d3, (double) std::abs (wL[Ls - lead + i] - fL[Ls - lead + i] - eL[i]));
        CHECK (d1 == 0.0 && d2 == 0.0);
        CHECK (d3 < 1e-6 && std::abs (eL[0]) < 1e-6);   // the halves add up to the whole, and the echo file starts from silence
        CHECK (rms (wL, 0, Ls) > 0.02);
        std::printf ("take lengths: whole %.2f s, fall %.2f s, last echo %.2f s\n", wL.size() / SR, fL.size() / SR, eL.size() / SR);
    }
    // ---- time dilation: the rate falls and never goes up; Pull 1 is no dilation ----
    {
        Voice v; v.prepare (SR); auto q = p; q[pLength] = 6; q[pPull] = 2.5f;
        v.begin (src.data(), (int) src.size(), Settings::from (q.data()), 1, partWhole);
        double last = 2.0, first = -1; bool mono = true; double l, r;
        for (int i = 0; i < (int) (6 * SR); ++i) { v.next (l, r); if (i == 16) first = v.rate(); if (i > 16) { if (v.rate() > last + 1e-9) mono = false; last = v.rate(); } }
        std::printf ("rate: %.3f at the start, %.4f at the end\n", first, last);
        CHECK (mono && first > 0.98 && last < 0.01);
        Voice w; w.prepare (SR); q[pPull] = 1.0f; w.begin (src.data(), (int) src.size(), Settings::from (q.data()), 1, partWhole);
        for (int i = 0; i < (int) (3 * SR); ++i) w.next (l, r);
        CHECK (std::abs (w.rate() - 1.0) < 1e-9);
    }
    // ---- redshift: the pitch falls with the slowing at 100 %, holds at 0 % ----
    {
        const auto tone = sine (1000.0, 1.0);
        auto q = p; q[pLength] = 6; q[pPull] = 2.5f; q[pLens] = 0; q[pDisc] = 0; q[pDecay] = 0; q[pSub] = 0; q[pDark] = 8000;
        std::vector<float> L, R;
        q[pRedshift] = 100; renderTake (tone.data(), (int) tone.size(), SR, q.data(), 1, partWhole, L, R);
        const double a100 = hzOf (L, (size_t) (0.5 * SR), (size_t) (0.9 * SR)), b100 = hzOf (L, (size_t) (3.5 * SR), (size_t) (3.9 * SR));
        q[pRedshift] = 0; renderTake (tone.data(), (int) tone.size(), SR, q.data(), 1, partWhole, L, R);
        const double a0 = hzOf (L, (size_t) (0.5 * SR), (size_t) (0.9 * SR)), b0 = hzOf (L, (size_t) (3.5 * SR), (size_t) (3.9 * SR));
        std::printf ("pitch (Hz), early / late: Redshift 100: %.0f / %.0f   Redshift 0: %.0f / %.0f\n", a100, b100, a0, b0);
        CHECK (a100 > 750 && b100 < 0.5 * a100 && b100 > 50);
        CHECK (a0 > 850 && std::abs (b0 - a0) < 0.1 * a0);
    }
    // ---- the highs close ----
    {
        const auto nz = noise (3.0);
        auto q = p; q[pLength] = 6; q[pPull] = 1.5f; q[pLens] = 0; q[pDisc] = 0; q[pDecay] = 0; q[pSub] = 0; q[pRedshift] = 0; q[pDark] = 300;
        std::vector<float> L, R; renderTake (nz.data(), (int) nz.size(), SR, q.data(), 1, partWhole, L, R);
        const double early = highRatio (L, (size_t) (0.3 * SR), (size_t) (0.8 * SR)), late = highRatio (L, (size_t) (4.5 * SR), (size_t) (5.2 * SR));
        std::printf ("highs (share of energy): early %.3f, late %.5f\n", early, late);
        CHECK (early > 0.2 && late < 0.1 * early);
    }
    // ---- erosion: holes and a held sample rate at 100 %, none at 0 % ----
    {
        const auto tone = sine (440.0, 1.0, 0.5);
        auto q = p; q[pLength] = 5; q[pPull] = 1.2f; q[pLens] = 0; q[pDisc] = 0; q[pSub] = 0; q[pRedshift] = 0; q[pDark] = 8000; q[pAfter] = 1;
        auto runs = [&] (float decay)
        {
            q[pDecay] = decay; std::vector<float> L, R; renderTake (tone.data(), (int) tone.size(), SR, q.data(), 5, partFall, L, R);
            int holes = 0, run = 0;
            for (size_t i = (size_t) (3.5 * SR); i < (size_t) (4.9 * SR); ++i) { if (L[i] == 0.0f) ++run; else { if (run > 200) ++holes; run = 0; } }
            std::set<float> distinct; for (size_t i = (size_t) (4.0 * SR); i < (size_t) (4.5 * SR); ++i) distinct.insert (L[i]);
            return std::make_pair (holes, (int) distinct.size());
        };
        const auto a = runs (0.0f), b = runs (100.0f);
        std::printf ("erosion: holes %d / distinct values %d at 0 %%, holes %d / %d at 100 %%\n", a.first, a.second, b.first, b.second);
        CHECK (a.first == 0 && b.first >= 1 && b.second * 4 < a.second);
    }
    // ---- lensing: a last echo rings after the horizon and dies by the end ----
    {
        auto q = p; q[pLength] = 4; q[pAfter] = 4; q[pSub] = 0; q[pDisc] = 0;
        std::vector<float> L, R, L0, R0;
        q[pLens] = 80; renderTake (src.data(), (int) src.size(), SR, q.data(), 1, partEcho, L, R);
        q[pLens] = 0;  renderTake (src.data(), (int) src.size(), SR, q.data(), 1, partEcho, L0, R0);
        const double e1 = rms (L, 0, (size_t) (1.0 * SR)), e0 = rms (L0, 0, (size_t) (1.0 * SR));
        const double tailEnd = rms (L, (size_t) (3.8 * SR), (size_t) (4.0 * SR));
        std::printf ("last echo: first second rms %.4f with Lensing 80, %.5f with 0; last 0.2 s of the ring %.6f\n", e1, e0, tailEnd);
        CHECK (e1 > 0.01 && e0 < 0.2 * e1 && tailEnd < 0.1 * e1);
        CHECK (std::abs (L.back()) < 1e-3 && std::abs (R.back()) < 1e-3);
    }
    // ---- the disc moves round the stereo field; Tidal Sub adds lows ----
    {
        auto q = p; q[pLength] = 8; q[pLens] = 0; q[pDecay] = 0; q[pSub] = 0; q[pDark] = 8000; q[pRedshift] = 0; q[pOrbit] = 3;
        const auto nz = noise (2.0, 0.3);
        auto swings = [&] (float disc)
        {
            q[pDisc] = disc; std::vector<float> L, R; renderTake (nz.data(), (int) nz.size(), SR, q.data(), 1, partFall, L, R);
            int flips = 0; double last = 0;
            const size_t win = (size_t) (0.04 * SR);
            for (size_t i = (size_t) (4.0 * SR); i + win < (size_t) (7.5 * SR); i += win)
            {
                const double d = rms (L, i, i + win) - rms (R, i, i + win);
                if (std::abs (d) > 0.002 && last != 0 && ((d > 0) != (last > 0))) ++flips;
                if (std::abs (d) > 0.002) last = d;
            }
            return flips;
        };
        const int f100 = swings (100), f0 = swings (0);
        std::printf ("disc: the stereo balance swings %d times with Disc 100, %d with 0\n", f100, f0);
        CHECK (f100 >= 4 && f0 == 0);
        q[pDisc] = 0;
        auto lows = [&] (float sub) { q[pSub] = sub; std::vector<float> L, R; renderTake (nz.data(), (int) nz.size(), SR, q.data(), 1, partFall, L, R); return rms (L, (size_t) (6.5 * SR), (size_t) (7.8 * SR)); };
        CHECK (lows (100) > lows (0) + 0.05);
    }
    // ---- seeds repeat and differ; non-looped plays once; short sounds are refused ----
    {
        std::vector<float> a, b, c, d;
        renderTake (src.data(), (int) src.size(), SR, p.data(), 3, partWhole, a, d);
        renderTake (src.data(), (int) src.size(), SR, p.data(), 3, partWhole, b, d);
        renderTake (src.data(), (int) src.size(), SR, p.data(), 4, partWhole, c, d);
        CHECK (a == b); CHECK (a != c);
        auto q = p; q[pLoop] = 0; q[pLens] = 0; q[pDisc] = 0; q[pSub] = 0; q[pDecay] = 0; q[pLength] = 6;
        std::vector<float> L, R; renderTake (src.data(), (int) src.size(), SR, q.data(), 1, partFall, L, R);
        // a 0.4 s hit played once while slowing: it is over well before the end of the fall
        CHECK (rms (L, (size_t) (4.5 * SR), (size_t) (5.9 * SR)) < 1e-4);
        std::vector<float> tiny (100, 0.3f);
        CHECK (! renderTake (tiny.data(), 100, SR, p.data(), 1, partWhole, L, R));
    }
    // ---- every preset and every extreme: finite, in range ----
    {
        const auto& ps = presets();
        for (size_t k = 0; k < ps.size() + 2; ++k)
        {
            std::vector<float> q;
            if (k < ps.size()) q = sk::presetValues (ps[k], kParams, kNumParams);
            else { q.resize ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) q[(size_t) i] = k == ps.size() ? kParams[i].lo : kParams[i].hi; }
            q[pLength] = std::min (q[pLength], 6.0f); q[pAfter] = std::min (q[pAfter], 3.0f);
            for (int srcKind = 0; srcKind < 2; ++srcKind)
            {
                const auto s = srcKind ? noise (1.0, 0.9) : src;
                std::vector<float> L, R; CHECK (renderTake (s.data(), (int) s.size(), SR, q.data(), 1, partWhole, L, R));
                bool finite = true; double pk = 0; for (size_t i = 0; i < L.size(); ++i) { if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) finite = false; pk = std::max (pk, (double) std::max (std::abs (L[i]), std::abs (R[i]))); }
                CHECK (finite && pk <= 1.0001);
            }
        }
    }
    // ---- the live engine: ARM INPUT, AUDITION, the track passes through ----
    {
        auto d = std::make_unique<Dsp>(); d->prepare (SR);
        auto q = p; q[pLength] = 2; q[pAfter] = 1; d->setParams (q.data());
        double out[8];
        for (int i = 0; i < 4800; ++i) { d->process (0.25, -0.25, out); }
        CHECK (std::abs (out[0] - 0.25) < 1e-9 && std::abs (out[1] + 0.25) < 1e-9);
        d->command (cmdArm);
        for (int i = 0; i < (int) (SR * 1.5); ++i) { const double in = i > 4800 && i < 24000 ? 0.5 * std::sin (i * 0.1) : 0.0; d->process (in, in, out); }
        Dsp::View v; d->fillView (v);
        CHECK (v.hasSound && ! v.playing);
        d->command (cmdPlay);
        double pk = 0; int n = 0;
        auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < (int) (SR * 4); ++i) { d->process (0.0, 0.0, out); pk = std::max (pk, std::abs (out[0])); if (std::abs (out[0]) > 1e-4) n = i; }
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        d->fillView (v);
        std::printf ("audition: peak %.3f, sound until %.2f s, %.0fx real time\n", pk, n / SR, 4.0 / secs);
        CHECK (pk > 0.02 && ! v.playing && n > (int) (SR * 2.0));
    }
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
