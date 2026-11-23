// Temper 2.0 offline test: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Temper/Source plugins/cantrips3/Temper/tests/t_tpr.cpp
// SYNTHETIC sounds only: it shows the maths (the streams add back to the input, each mode puts the right thing in the right stream, stems by solo);
// it cannot show how it sounds on real material.
#include "TemperDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <random>
using namespace tpr;
static const double SR = 48000.0;
static int fails = 0;
static void check (bool ok, const char* w, double a = 0, double b = 0) { std::printf ("%s %s (%.4g, %.4g)\n", ok ? "ok  " : "FAIL", w, a, b); if (! ok) ++fails; }

static std::vector<float> defaults() { std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
struct Res { std::vector<double> l, r; int lat = 0; bool finite = true; };
template <class G> static Res run (const std::vector<float>& p, int n, G gen)
{
    Dsp d; d.prepare (SR); d.setParams (p.data());
    Res o; o.lat = d.getLatencySamples(); o.l.resize ((size_t) n); o.r.resize ((size_t) n);
    double out[8];
    for (int i = 0; i < n; ++i) { double a, b; gen (i, a, b); d.process (a, b, out); o.l[(size_t) i] = out[0]; o.r[(size_t) i] = out[1]; if (! std::isfinite (out[0]) || ! std::isfinite (out[1])) o.finite = false; }
    return o;
}
static double rms (const std::vector<double>& x, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += x[(size_t) i] * x[(size_t) i]; return std::sqrt (s / std::max (1, b - a)); }
static double db (double x) { return 20.0 * std::log10 (x + 1e-12); }

int main()
{
    std::mt19937 rg (3); std::normal_distribution<double> nd (0, 1);
    const int N = (int) (3 * SR);
    // a drum-like signal: a steady 220 Hz harmonic tone (with harmonics) plus clicks of noise every 0.25 s
    std::vector<double> sig ((size_t) N), sigR ((size_t) N);
    for (int i = 0; i < N; ++i)
    {
        const double t = i / SR; double s = 0;
        for (int h = 1; h <= 8; ++h) s += 0.12 / h * std::sin (6.283185307 * 220.0 * h * t);
        const double ph = std::fmod (t, 0.25);
        if (ph < 0.02) s += 0.5 * nd (rg) * std::exp (-ph / 0.004);
        sig[(size_t) i] = s; sigR[(size_t) i] = 0.9 * s;
    }
    auto gen = [&] (int i, double& a, double& b) { a = sig[(size_t) i]; b = sigR[(size_t) i]; };

    // 1. every mode, every quality: the streams add back to the input (defaults: all 0 dB)
    for (int mode = 0; mode < kNumModes; ++mode)
        for (int q = 0; q < 3; ++q)
        {
            auto p = defaults(); p[pMode] = (float) mode; p[pQuality] = (float) q;
            const auto o = run (p, N, gen);
            double err = 0, ref = 0;
            for (int i = (int) (0.5 * SR); i < N - o.lat; ++i) { const double e = o.l[(size_t) (i + o.lat)] - sig[(size_t) i]; err += e * e; ref += sig[(size_t) i] * sig[(size_t) i]; const double e2 = o.r[(size_t) (i + o.lat)] - sigR[(size_t) i]; err += e2 * e2; ref += sigR[(size_t) i] * sigR[(size_t) i]; }
            char w[96]; std::snprintf (w, sizeof w, "mode %d quality %d: the streams add back to the input (error dB)", mode, q);
            check (o.finite && 10 * std::log10 (err / ref + 1e-30) < -60.0, w, 10 * std::log10 (err / ref + 1e-30));
        }

    // 2. Transient: the clicks are in stream 0, the tone in stream 1
    {
        auto pt = defaults(); pt[pMode] = mTransient; pt[streamParam (0, fSolo)] = 1;
        auto pn = defaults(); pn[pMode] = mTransient; pn[streamParam (1, fSolo)] = 1;
        const auto a = run (pt, N, gen), b = run (pn, N, gen);
        // the tone's harmonic energy at 220 Hz in each (a click has little there)
        auto tone = [&] (const Res& r) { double re = 0, im = 0; for (int i = (int) (1.0 * SR); i < (int) (2.5 * SR); ++i) { re += r.l[(size_t) i] * std::cos (6.283185307 * 220 * i / SR); im += r.l[(size_t) i] * std::sin (6.283185307 * 220 * i / SR); } return std::hypot (re, im) / (1.5 * SR) * 2; };
        std::printf ("  transients stream: 220 Hz %.4f; tones stream: 220 Hz %.4f\n", tone (a), tone (b));
        check (tone (b) > 5.0 * tone (a), "Transient: the steady tone is in Tones, not in Transients");
        // the click bursts: energy just after a click against between clicks
        auto burst = [&] (const Res& r) { double e = 0; int n = 0; for (int c = 4; c < 11; ++c) { const int s = (int) (c * 0.25 * SR) + a.lat; e += rms (r.l, s, s + 600); ++n; } return e / n; };
        auto gap = [&] (const Res& r) { double e = 0; int n = 0; for (int c = 4; c < 11; ++c) { const int s = (int) ((c * 0.25 + 0.1) * SR) + a.lat; e += rms (r.l, s, s + 2000); ++n; } return e / n; };
        std::printf ("  transients stream: burst %.1f dB, gap %.1f dB\n", db (burst (a)), db (gap (a)));
        check (burst (a) > 3.0 * gap (a), "Transient: the transients stream is loud on the clicks and quiet between them");
    }
    // 3. Freq: each stream is a comb of the spectrum, and the four are different
    {
        double e[4];
        for (int s = 0; s < 4; ++s)
        {
            auto p = defaults(); p[pMode] = mFreq; p[pFqSpin] = 0; p[streamParam (s, fSolo)] = 1;
            const auto o = run (p, N, [&] (int i, double& a, double& b) { a = b = 0.3 * nd (rg); });
            e[s] = rms (o.l, (int) SR, N - 4000);
        }
        std::printf ("  freq streams (noise in): %.1f %.1f %.1f %.1f dB\n", db (e[0]), db (e[1]), db (e[2]), db (e[3]));
        double mn = 1, mx = 0; for (double v : e) { mn = std::min (mn, v); mx = std::max (mx, v); }
        check (mx < 2.0 * mn && mn > 0.05 * 0.3, "Freq: the four streams carry about a quarter of the noise each");
    }
    // 4. Loud: a loud tone and a quiet tone at different frequencies go to Loud and Quiet
    {
        auto two = [&] (int i, double& a, double& b) { const double t = i / SR; a = b = 0.3 * std::sin (6.283185307 * 1000 * t) + 0.0006 * std::sin (6.283185307 * 3000 * t); };
        auto lvl = [&] (int stream, double hz) { auto p = defaults(); p[pMode] = mLoud; p[streamParam (stream, fSolo)] = 1; const auto o = run (p, N, two);
            double re = 0, im = 0; for (int i = (int) SR; i < (int) (2.5 * SR); ++i) { re += o.l[(size_t) i] * std::cos (6.283185307 * hz * i / SR); im += o.l[(size_t) i] * std::sin (6.283185307 * hz * i / SR); } return std::hypot (re, im) / (1.5 * SR) * 2; };
        const double l1 = lvl (0, 1000), l3 = lvl (0, 3000), q1 = lvl (2, 1000), q3 = lvl (2, 3000);
        std::printf ("  loud stream: 1 kHz %.4f, 3 kHz %.5f; quiet stream: 1 kHz %.4f, 3 kHz %.5f\n", l1, l3, q1, q3);
        check (l1 > 10.0 * l3 && q3 > 10.0 * q1, "Loud: the loud tone is in Loud, the quiet one in Quiet");
    }
    // 5. Harmonic: a 200 Hz tone with harmonics 1..8: odds in stream 0, evens in 1, noise in 2
    {
        std::vector<double> hs ((size_t) N);
        for (int i = 0; i < N; ++i) { const double t = i / SR; double s = 0; for (int h = 1; h <= 8; ++h) s += 0.1 * std::sin (6.283185307 * 200.0 * h * t); hs[(size_t) i] = s + 0.004 * nd (rg); }
        auto g2 = [&] (int i, double& a, double& b) { a = b = hs[(size_t) i]; };
        auto amp = [&] (int stream, int h) { auto p = defaults(); p[pMode] = mHarmonic; p[pHaLow] = 80; p[pHaHigh] = 400; p[streamParam (stream, fSolo)] = 1; const auto o = run (p, N, g2);
            double re = 0, im = 0; for (int i = (int) SR; i < (int) (2.5 * SR); ++i) { re += o.l[(size_t) i] * std::cos (6.283185307 * 200 * h * i / SR); im += o.l[(size_t) i] * std::sin (6.283185307 * 200 * h * i / SR); } return std::hypot (re, im) / (1.5 * SR) * 2; };
        const double odd1 = amp (0, 1), odd2 = amp (0, 2), ev2 = amp (1, 2), ev1 = amp (1, 1), odd3 = amp (0, 3), ev4 = amp (1, 4);
        std::printf ("  odds stream: h1 %.4f h2 %.4f h3 %.4f; evens stream: h1 %.4f h2 %.4f h4 %.4f\n", odd1, odd2, odd3, ev1, ev2, ev4);
        check (odd1 > 4.0 * odd2 && ev2 > 4.0 * ev1 && odd3 > 4.0 * amp (1, 3) && ev4 > 4.0 * amp (0, 4), "Harmonic: odd harmonics are in stream 1, even ones in stream 2");
    }
    // 6. gains: a muted stream is gone, a stream at +6 dB is louder, Mix 0 is the input
    {
        auto p = defaults(); p[pMode] = mTransient; p[streamParam (0, fMute)] = 1;
        auto q = defaults(); q[pMode] = mTransient;
        const auto a = run (p, N, gen), b = run (q, N, gen);
        check (rms (a.l, (int) SR, N - 100) < rms (b.l, (int) SR, N - 100), "muting the transients stream lowers the sound", rms (a.l, (int) SR, N - 100), rms (b.l, (int) SR, N - 100));
        auto m = defaults(); m[pMode] = mHarmonic; m[streamParam (0, fMute)] = 1; m[pMix] = 0;
        const auto c = run (m, N, gen); double err = 0; for (int i = (int) SR; i < N - c.lat; ++i) err = std::max (err, std::abs (c.l[(size_t) (i + c.lat)] - sig[(size_t) i]));
        check (err < 1e-9, "Mix 0 is the input, whatever the streams do (max error)", err);
        auto pn = defaults(); pn[pMode] = mFreq; pn[streamParam (0, fPan)] = 100; pn[streamParam (1, fPan)] = 100; pn[streamParam (2, fPan)] = 100; pn[streamParam (3, fPan)] = 100;
        const auto d = run (pn, N, [&] (int i, double& x, double& y) { x = y = sig[(size_t) i]; });
        check (rms (d.l, (int) SR, N - 100) < 0.05 * rms (d.r, (int) SR, N - 100), "Pan 100 puts the streams on the right");
    }
    // 7. CPU and extremes
    {
        auto p = defaults(); p[pQuality] = 2;
        for (int mode = 0; mode < kNumModes; ++mode)
        {
            p[pMode] = (float) mode;
            const auto t0 = std::chrono::steady_clock::now();
            const auto o = run (p, (int) (10 * SR), [&] (int i, double& a, double& b) { a = b = 0.5 * nd (rg); });
            const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            char w[96]; std::snprintf (w, sizeof w, "mode %d at Fine: finite, CPU under 10 %% of a core (%.1f %%)", mode, s / 10.0 * 100.0);
            check (o.finite && s / 10.0 < 0.10, w, s / 10.0 * 100.0);
        }
        bool ok = true;
        for (auto& pr : presets())
        {
            auto q = defaults(); for (auto& kv : pr.values) q[(size_t) kv.first] = kv.second;
            const auto o = run (q, (int) (2 * SR), gen);
            double pk = 0; for (double v : o.l) pk = std::max (pk, std::abs (v));
            if (! o.finite || pk > 4.0) { std::printf ("  preset %s bad\n", pr.name); ok = false; }
        }
        check (ok, "every preset renders finite and bounded");
        // same input, same output
        const auto a = run (defaults(), (int) SR, gen), b = run (defaults(), (int) SR, gen);
        check (a.l == b.l, "the same input gives the same output");
    }
    std::printf (fails ? "%d FAILED\n" : "ALL OK\n", fails);
    return fails ? 1 : 0;
}
