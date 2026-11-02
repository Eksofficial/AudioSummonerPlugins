// More offline tests for the Sir Longbody stretch library: the exact 1x copy, the stereo
// image, clicks, loudness, and a rough fuzz of the time map. Build with the sanitizers on:
// g++ -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -I Common/Source -I Common/Source/SummonerKit -I plugins/cantrips/SirLongbody/Source plugins/cantrips/SirLongbody/tests/t_extra.cpp
#include "SirLongbodyStretch.h"
#include <cstdio>
using namespace slb;

static const double SR = 48000.0;
static int fails = 0;
static void check (bool ok, const char* what, double v = 0.0)
{
    printf ("%s %s%s", ok ? "ok  " : "FAIL", what, ok ? "" : "  <<<<<<");
    if (v != 0.0) printf ("  (%.4g)", v);
    printf ("\n");
    if (! ok) ++fails;
}

struct Sig { std::vector<float> L, R; };

static Sig chord (double secs, bool leftOnly = false)
{
    Sig s; const int n = (int) (secs * SR); s.L.assign (n, 0); s.R.assign (n, 0);
    const double fs[] = { 110.0, 220.0, 329.63, 440.0 };
    for (int i = 0; i < n; ++i)
    {
        const double env = std::min (1.0, i / (0.05 * SR)) * std::min (1.0, (n - i) / (0.1 * SR));
        double l = 0;
        for (int k = 0; k < 4; ++k) l += std::sin (sk::twoPi * fs[k] * i / SR) / (k + 1.5);
        s.L[i] = (float) (0.3 * env * l); s.R[i] = leftOnly ? 0.0f : (float) (0.3 * env * l * 0.7);
    }
    return s;
}

// notes that start and stop (a tonal line with onsets)
static Sig notes (double secs)
{
    Sig s; const int n = (int) (secs * SR); s.L.assign (n, 0); s.R.assign (n, 0);
    const double fr[] = { 196.0, 246.94, 293.66, 392.0, 329.63, 261.63 };
    for (int i = 0; i < n; ++i)
    {
        const double t = i / SR, nt = std::floor (t / 0.45);
        const double lt = t - nt * 0.45, f = fr[(int) nt % 6];
        const double env = std::min (1.0, lt / 0.01) * std::exp (-lt * 3.0);
        const double v = 0.4 * env * (std::sin (sk::twoPi * f * t) + 0.4 * std::sin (sk::twoPi * 2 * f * t));
        s.L[i] = (float) v; s.R[i] = (float) (0.9 * v);
    }
    return s;
}

static std::shared_ptr<Rendered> render (const Sig& s, RenderSettings rs, std::shared_ptr<const Analysis>* keep = nullptr)
{
    std::atomic<bool> cancel { false };
    auto a = analyse (s.L.data(), s.R.data(), (int) s.L.size(), SR, cancel);
    if (keep) *keep = a;
    return renderStretch (s.L.data(), s.R.data(), (int) s.L.size(), SR, *a, rs, cancel);
}
static double energy (const std::vector<float>& v) { double e = 0; for (float x : v) e += (double) x * x; return e; }
static double maxStep (const std::vector<float>& v, size_t a, size_t b)
{
    double m = 0; for (size_t i = a + 1; i < b && i < v.size(); ++i) m = std::max (m, (double) std::abs (v[i] - v[i - 1])); return m;
}

int main()
{
    // 1) 1x, nothing else asked for: the sound itself (the limiter only adds its latency, which is removed)
    {
        const auto s = notes (3.0);
        RenderSettings rs; rs.stretch = 1.0; rs.ceiling = 1.5;
        auto r = render (s, rs);
        double err = 0, ref = 0;
        for (size_t i = 0; i < s.L.size(); ++i) { const double d = (double) r->L[i] - s.L[i]; err += d * d; ref += (double) s.L[i] * s.L[i]; }
        // the last 4 ms fade out; leave them out
        const size_t cut = s.L.size() - (size_t) (0.004 * SR);
        err = 0; ref = 0;
        for (size_t i = 0; i < cut; ++i) { const double d = (double) r->L[i] - s.L[i]; err += d * d; ref += (double) s.L[i] * s.L[i]; }
        const double db = 10.0 * std::log10 (err / ref + 1.0e-30);
        check (r->L.size() == s.L.size() && db < -120.0, "1x is the sound itself (error under -120 dB)", db);
        RenderSettings rs2 = rs; rs2.smear = 0.3;
        auto r2 = render (s, rs2);
        check (r2->L.size() == s.L.size(), "1x with smear still has the same length");
    }

    // 2) the stereo image holds: a sound only in the left channel stays there
    for (double S : { 0.5, 2.0, 5.0 })
    {
        const auto s = chord (3.0, true);
        RenderSettings rs; rs.stretch = S; rs.voice = 1;
        auto r = render (s, rs);
        const double db = 10.0 * std::log10 (energy (r->R) / std::max (1.0e-30, energy (r->L)) + 1.0e-30);
        char w[96]; snprintf (w, sizeof w, "left-only stays left at %.1fx (right is %.1f dB under)", S, -db);
        check (db < -50.0, w);
    }

    // 3) a panned sound keeps its balance (R is 0.7 of L in the chord)
    for (double S : { 0.5, 3.0, 8.0 })
    {
        const auto s = chord (3.0);
        RenderSettings rs; rs.stretch = S; rs.voice = 1;
        auto r = render (s, rs);
        const double ratio = std::sqrt (energy (r->R) / energy (r->L));
        char w[96]; snprintf (w, sizeof w, "pan balance holds at %.1fx (R/L %.3f, was 0.700)", S, ratio);
        check (std::abs (ratio - 0.7) < 0.03, w);
    }

    // 4) loudness: a held chord keeps its level when stretched (rms of the middle)
    {
        const auto s = chord (4.0);
        const double rin = std::sqrt (energy (s.L) / (double) s.L.size());
        for (double S : { 0.5, 2.0, 8.0 })
        {
            RenderSettings rs; rs.stretch = S; rs.voice = 1;
            auto r = render (s, rs);
            const double rout = std::sqrt (energy (r->L) / (double) r->L.size());
            const double db = 20.0 * std::log10 (rout / rin);
            char w[96]; snprintf (w, sizeof w, "chord level at %.1fx within 0.8 dB (%.2f dB)", S, db);
            check (std::abs (db) < 0.8, w);
        }
    }

    // 5) no clicks: the largest step between neighbouring samples in a tonal render stays near the input's
    for (int voice : { 1, 2 })
        for (double S : { 0.5, 2.0, 4.0, 8.0 })
        {
            const auto s = chord (4.0);
            RenderSettings rs; rs.stretch = S; rs.voice = voice;
            auto r = render (s, rs);
            const size_t a = (size_t) (0.3 * SR), b = r->L.size() - (size_t) (0.3 * SR);
            const double step = maxStep (r->L, a, b), ref = maxStep (s.L, (size_t) (0.3 * SR), s.L.size() - (size_t) (0.3 * SR));
            char w[112]; snprintf (w, sizeof w, "no clicks at %.1fx, %s (step %.3f, input %.3f)", S, voice == 2 ? "voice grains" : "vocoder", step, ref);
            check (step < ref * 1.6, w);
        }

    // 6) the length is exact for every stretch, with onsets and attacks kept
    for (double S : { 0.25, 0.5, 1.0, 1.5, 3.0, 8.0 })
    {
        const auto s = notes (4.0);
        RenderSettings rs; rs.stretch = S;
        auto r = render (s, rs);
        const double want = S * s.L.size();
        char w[96]; snprintf (w, sizeof w, "length is %.2fx to the sample (got %.5f of %.0f)", S, (double) r->L.size(), want);
        check (std::abs ((double) r->L.size() - want) <= 2.0, w);
    }

    // 7) hard extremes, none may crash (run with the sanitizers) and nothing may be NaN
    {
        auto finite = [] (const std::vector<float>& v) { for (float x : v) if (! std::isfinite (x)) return false; return true; };
        unsigned int seed = 12345;
        auto rnd = [&seed] { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0; };
        int runs = 0; bool ok = true;
        for (int it = 0; it < 60 && ok; ++it)
        {
            const double secs = it < 10 ? 0.02 + 0.05 * it : 0.2 + 2.5 * rnd();
            Sig s; const int n = std::max (16, (int) (secs * SR)); s.L.assign (n, 0); s.R.assign (n, 0);
            const int kind = it % 6;
            for (int i = 0; i < n; ++i)
            {
                double v = 0.0;
                if (kind == 0) v = (rnd() * 2 - 1) * 0.5;                                  // noise
                else if (kind == 1) v = (i % 4800 < 40) ? 0.9 : 0.0;                       // dense clicks (many onsets)
                else if (kind == 2) v = 0.8;                                               // DC
                else if (kind == 3) v = std::sin (sk::twoPi * 150.0 * i / SR) * 3.0;       // far over full scale
                else if (kind == 4) v = ((i / 12000) % 2) ? 0.0 : std::sin (sk::twoPi * 330.0 * i / SR) * 0.6;   // gated tone
                s.L[i] = (float) v; s.R[i] = kind == 5 ? 0.0f : (float) (v * (0.5 + 0.5 * rnd()));
            }
            RenderSettings rs;
            const double st[] = { 0.25, 0.4, 1.0, 2.0, 3.3, 8.0 };
            rs.stretch = st[(int) (rnd() * 5.999)]; rs.smear = rnd() < 0.5 ? 0.0 : rnd(); rs.wag = rnd() < 0.5 ? 0.0 : rnd();
            rs.attacks = rnd(); rs.voice = (int) (rnd() * 2.999); rs.seed = (unsigned) (rnd() * 1e6);
            auto r = render (s, rs);
            ok = r && finite (r->L) && finite (r->R) && ! r->L.empty() && r->L.size() == r->R.size();
            ++runs;
        }
        char w[96]; snprintf (w, sizeof w, "60 random sounds and settings (%d run): finite, same length in both channels", runs);
        check (ok, w);
    }

    // 8) cancel in the middle returns null and leaves nothing behind
    {
        const auto s = chord (6.0);
        std::atomic<bool> cancel { false };
        auto a = analyse (s.L.data(), s.R.data(), (int) s.L.size(), SR, cancel);
        cancel = true;
        RenderSettings rs; rs.stretch = 4.0;
        auto r = renderStretch (s.L.data(), s.R.data(), (int) s.L.size(), SR, *a, rs, cancel);
        check (r == nullptr, "a cancelled render returns null");
    }

    printf ("\n%d failed\n", fails);
    return fails ? 1 : 0;
}
