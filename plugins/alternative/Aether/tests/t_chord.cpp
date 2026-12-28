// Aether Chord mode offline test (synthetic chords, distorted). g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Aether/Source plugins/alternative/Aether/tests/t_chord.cpp
#include "AetherDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <random>
static int fails = 0;
static void check (bool ok, const char* w, double v = 0) { std::printf ("%s %s (%.4g)\n", ok ? "ok  " : "FAIL", w, v); if (! ok) ++fails; }
static const double PI = 3.14159265358979;
using V = std::vector<float>;
static V chord (double sr, std::vector<double> hz, double secs, double drive)
{
    V x ((size_t) (sr * secs));
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = i / sr - 0.1; double s = 0; if (t > 0) for (double f : hz) for (int k = 1; k <= 12; ++k) s += std::exp (-t * (0.8 + 0.2 * k)) / k * std::sin (2 * PI * k * f * t);
        x[i] = (float) (0.35 * (std::tanh (drive * s * 0.4 + 0.2) - std::tanh (0.2)));
    }
    return x;
}
static double level (const V& x, double sr, double f, double a, double b) { double re = 0, im = 0, ws = 0; for (size_t i = (size_t) (a * sr); i < (size_t) (b * sr); ++i) { const double u = (i / sr - a) / (b - a), w = 0.5 - 0.5 * std::cos (2 * PI * u); re += w * x[i] * std::cos (2 * PI * f * i / sr); im += w * x[i] * std::sin (2 * PI * f * i / sr); ws += w; } return 20 * std::log10 (2 * std::sqrt (re * re + im * im) / ws + 1e-9); }
struct Set { int id; float v; };
static std::array<float, aet::kNumParams> table (std::vector<Set> s) { std::array<float, aet::kNumParams> p; for (int i = 0; i < aet::kNumParams; ++i) p[(size_t) i] = aet::kParams[i].def; for (auto& q : s) p[(size_t) q.id] = q.v; return p; }
static V run (aet::Dsp& d, const V& x, V* right = nullptr) { const int L = d.getLatencySamples(); V y (x.size()); if (right) right->resize (x.size()); for (size_t i = 0; i < x.size() + (size_t) L; ++i) { double o[8]; const double v = i < x.size() ? x[i] : 0; d.process (v, right ? -0.5 * v : v, o); if (i >= (size_t) L) { y[i - (size_t) L] = (float) o[0]; if (right) (*right)[i - (size_t) L] = (float) o[1]; } } return y; }
int main()
{
    using namespace aet; const double A = 110.0, E = 110.0 * std::pow (2, 7 / 12.0), Cs = 110.0 * std::pow (2, 16 / 12.0), C = 110.0 * std::pow (2, 15 / 12.0);
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        auto d = std::make_unique<Dsp>(); d->prepare (sr); std::printf ("-- %.0f Hz\n", sr);
        const V x = chord (sr, { A, E, Cs }, 1.6, 6);
        d->setParams (table ({ { pMode, 3 } }).data()); d->reset(); V y = run (*d, x); double e = 0; for (size_t i = 0; i < x.size(); ++i) e = std::max (e, (double) std::fabs (y[i] - Dsp::safe (x[i]))); check (e < 1e-7, "nothing moved: the input, delayed", e);
        check (d->getLatencySamples() <= d->maxLatencySamples() && std::fabs (d->getLatencySamples() / sr - 0.181) < 0.004, "latency", d->getLatencySamples() / sr);
        d->setParams (table ({ { pMode, 3 }, { pMove3, -1 } }).data()); d->reset(); const auto t0 = std::chrono::steady_clock::now(); V r; y = run (*d, x, &r); const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 1.78;
        double pk = 0; bool fin = true; for (float v : y) { fin = fin && std::isfinite (v); pk = std::max (pk, (double) std::fabs (v)); } check (fin && pk < 1.0, "finite, peak", pk);
        // against the chord as it would really have sounded: every line of either chord up to order 4 and 3 kHz (its own harmonics, sums and differences)
        const V truth = chord (sr, { A, E, C }, 1.6, 6); double e0 = 0, e1 = 0; int n = 0;
        for (int a = -4; a <= 4; ++a) for (int b = -4; b <= 4; ++b) for (int c = -4; c <= 4; ++c) for (double T : { Cs, C })
        {
            const double f = a * A + b * E + c * T; if (c == 0 || std::abs (a) + std::abs (b) + std::abs (c) > 4 || f < 60 || f > 3000) continue;
            const auto l = [&] (const V& q) { return std::max (-60.0, level (q, sr, f, .5, 1.4)); }; const double t = l (truth); e0 += std::pow (l (x) - t, 2); e1 += std::pow (l (y) - t, 2); ++n;
        }
        e0 = std::sqrt (e0 / n); e1 = std::sqrt (e1 / n); std::printf ("     %d lines: error %.1f dB untouched, %.1f dB moved\n", n, e0, e1); check (e1 < 0.6 * e0, "closer to the chord really played", e1 / e0);
        check (level (y, sr, Cs, .5, 1.4) < level (x, sr, Cs, .5, 1.4) - 25, "the old third is gone", level (y, sr, Cs, .5, 1.4) - level (x, sr, Cs, .5, 1.4));
        double s = 0; for (size_t i = 0; i < y.size(); ++i) s = std::max (s, (double) std::fabs (r[i] + 0.5 * y[i])); check (s < 0.02, "a scaled right channel stays scaled", s);
        std::printf ("     cpu %.1f %% of one core\n", 100 * cpu);
        V z = run (*d, V ((size_t) sr, 0.0f)); double tail = 0; for (size_t i = (size_t) (0.5 * sr); i < z.size(); ++i) tail = std::max (tail, (double) std::fabs (z[i])); check (tail < 1e-5, "silence after", tail);
    }
    {   // 1.24.0: Keep Formants and Formant in Chord
        const double sr = 48000; const V x = chord (sr, { A, E, Cs }, 1.6, 6);
        const auto render = [&] (std::vector<Set> s, const V& in) { auto d = std::make_unique<Dsp>(); d->prepare (sr); s.push_back ({ pMode, 3 }); d->setParams (table (s).data()); d->reset(); return run (*d, in); };
        const auto apart = [&] (const V& a, const V& b) { double m = 0; for (size_t i = 0; i < a.size(); ++i) m = std::max (m, (double) std::fabs (a[i] - b[i])); return m; };
        const V up = render ({ { pPitch, 12 } }, x), kept = render ({ { pPitch, 12 }, { pLock, 1 } }, x);
        check (apart (up, kept) > 0.05, "Keep Formants is heard with Pitch", apart (up, kept));
        check (apart (render ({ { pMove3, -1 }, { pSound, 0 } }, x), render ({ { pMove3, -1 }, { pSound, 0 }, { pLock, 1 }, { pFormant, 5 } }, x)) == 0, "with the 1.23 sound it does nothing, as before");
        check (apart (render ({ { pLock, 1 } }, x), render ({}, x)) < 1e-7, "Keep Formants with nothing moved: the input");
        check (apart (render ({ { pFormant, 5 } }, x), x) > 0.02, "Formant by itself changes the tone", apart (render ({ { pFormant, 5 } }, x), x));
        // a steady chord whose top opens and closes 3 times a second: what lies above 11 kHz (there is nothing there) shows steps at the frames' borders
        V m = x; double l = 0; for (size_t i = 0; i < m.size(); ++i) { const double c = 0.03 + 0.25 * (0.5 + 0.5 * std::sin (2 * PI * 3 * i / sr)); l += c * (m[i] - l); m[i] = (float) l; }
        const auto high = [&] (const V& q) { double a[8] = {}, s = 0; size_t n = 0; for (size_t i = (size_t) (0.4 * sr); i < (size_t) (1.4 * sr); ++i) { double v = q[i]; for (int k = 0; k < 8; ++k) { const double c = 1 - std::exp (-2 * PI * 11000 / sr); a[k] += c * (v - a[k]); v -= a[k]; } s += v * v; ++n; } return 10 * std::log10 (s / n + 1e-14); };
        const double h0 = high (render ({ { pPitch, 5 } }, m)), h1 = high (render ({ { pPitch, 5 }, { pLock, 1 } }, m)); check (h1 < h0 + 6.0, "no steps at the frames' borders: change above 11 kHz, dB", h1 - h0);
    }
    {   // changing everything while it runs
        auto d = std::make_unique<Dsp>(); d->prepare (48000); std::mt19937 g (5); std::uniform_real_distribution<float> U (0, 1); const V x = chord (48000, { A, E, Cs }, 1.5, 9); double pk = 0; bool fin = true; double o[8]; auto p = table ({ { pMode, 3 } });
        for (int k = 0; k < 48000 * 40; ++k) { if (k % 3001 == 0) { const int j = (int) (U (g) * kNumParams) % kNumParams; const auto& q = kParams[j]; p[(size_t) j] = q.lo + U (g) * (q.hi - q.lo); if (q.kind) p[(size_t) j] = std::round (p[(size_t) j]); if (U (g) < .7f) p[pMode] = 3; d->setParams (p.data()); } const double v = k % 200000 < 72000 ? x[(size_t) (k % 72000)] : U (g) * .4 - .2; d->process (v, v * .8, o); fin = fin && std::isfinite (o[0]); pk = std::max (pk, std::fabs (o[0])); }
        check (fin && pk < 4.1, "random settings for 40 s", pk);
    }
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails); return fails != 0;
}
