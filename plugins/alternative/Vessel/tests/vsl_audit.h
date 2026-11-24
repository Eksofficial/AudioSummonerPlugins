#pragma once
// Preset audit helpers for Vessel: synthesised test signals and measurements. Plain C++, no JUCE.
#include <memory>
#include <cstdio>
#include <vector>
#include <cmath>
#include <complex>
#include <algorithm>
#include <string>
#include "VesselDsp.h"

namespace vslaudit
{
    using namespace vsl;
    constexpr double SR = 48000.0;
    constexpr int kSig = 4;
    inline const char* const kSigName[kSig] = { "drums", "bass", "vocal", "mix" };
    constexpr double kSec = 8.0;
    constexpr int kWarm = (int) (1.5 * SR);

    inline double dB (double x) { return 20.0 * std::log10 (std::max (x, 1e-12)); }

    struct Noise { uint32_t s; explicit Noise (uint32_t seed) : s (seed) {} double bip() { s = s * 1664525u + 1013904223u; return ((s >> 8) & 0xFFFF) / 32768.0 - 1.0; } };
    struct OneP { double a = 0, y = 0; void lp (double fc) { a = std::exp (-2 * M_PI * fc / SR); } double run (double x) { y = a * y + (1 - a) * x; return y; } };
    struct Pk { Noise n; double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0; explicit Pk (uint32_t s) : n (s) {}
        double next() { const double w = n.bip(); b0 = .99886 * b0 + w * .0555179; b1 = .99332 * b1 + w * .0750759; b2 = .969 * b2 + w * .153852; b3 = .8665 * b3 + w * .3104856; b4 = .55 * b4 + w * .5329522; b5 = -.7616 * b5 - w * .016898; const double y = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * .5362) * .11; b6 = w * .115926; return y; } };

    inline void normalise (std::vector<double>& v, double rmsDb)
    {
        double s = 0; const int a = kWarm; for (size_t i = (size_t) a; i < v.size(); ++i) s += v[i] * v[i];
        const double r = std::sqrt (s / (double) (v.size() - (size_t) a)); const double g = std::pow (10.0, rmsDb / 20.0) / std::max (r, 1e-9);
        for (auto& x : v) x *= g;
    }

    // 120 bpm drum loop with a room tail
    inline std::vector<double> drums()
    {
        const int N = (int) (kSec * SR); std::vector<double> v ((size_t) N, 0.0), room ((size_t) N, 0.0); Noise nz (11); Noise rn (12);
        const double beat = 0.5 * SR;
        auto hit = [&] (double t0, int kind, double vel)
        {
            const int s0 = (int) t0;
            const int len = kind == 0 ? (int) (0.35 * SR) : kind == 1 ? (int) (0.25 * SR) : (int) (0.06 * SR);
            OneP hp; hp.lp (kind == 2 ? 6000.0 : 1500.0); double ph = 0;
            for (int i = 0; i < len && s0 + i < N; ++i)
            {
                const double t = i / SR; double y = 0;
                if (kind == 0) { const double f = 50.0 + 90.0 * std::exp (-t * 40.0); ph += 2 * M_PI * f / SR; y = std::sin (ph) * std::exp (-t * 14.0) + 0.3 * nz.bip() * std::exp (-t * 300.0); }
                else if (kind == 1) { const double n = nz.bip(); const double h = n - hp.run (n); y = 0.55 * h * std::exp (-t * 22.0) + 0.5 * std::sin (2 * M_PI * 190.0 * t) * std::exp (-t * 28.0); }
                else { const double n = nz.bip(); const double h = n - hp.run (n); y = 0.25 * h * std::exp (-t * 90.0); }
                v[(size_t) (s0 + i)] += y * vel;
                if (kind != 2) room[(size_t) (s0 + i)] += 0;
            }
        };
        for (int bar = 0; bar < 4; ++bar)
            for (int st = 0; st < 16; ++st)
            {
                const double t = (bar * 16 + st) * beat * 0.25;
                const bool kick = st == 0 || st == 8 || (st == 10 && bar % 2) || (st == 14 && bar == 3);
                if (kick) hit (t, 0, 1.0);
                if (st == 4 || st == 12) hit (t, 1, 0.9);
                if (st == 15 && bar == 3) hit (t, 1, 0.4);
                if (st % 2 == 0) hit (t, 2, st % 4 == 0 ? 0.8 : 0.5);
            }
        // room: the dry loop through a decaying noise comb (cheap diffuse tail)
        std::vector<double> tail ((size_t) N, 0.0); OneP rl; rl.lp (2500.0);
        const int D = (int) (0.037 * SR); double env = 0;
        for (int i = 0; i < N; ++i)
        {
            env = env * std::exp (-1.0 / (0.35 * SR)) + std::abs (v[(size_t) i]) * 0.02;
            tail[(size_t) i] = rl.run (rn.bip()) * env;
        }
        for (int i = 0; i < N; ++i) v[(size_t) i] += tail[(size_t) i] * 0.4 + (i > D ? 0 : 0);
        normalise (v, -18.0); return v;
    }

    // sawtooth-ish bass line, one note with a resonant hump
    inline std::vector<double> bass()
    {
        const int N = (int) (kSec * SR); std::vector<double> v ((size_t) N, 0.0);
        const double notes[8] = { 41.2, 41.2, 49.0, 55.0, 41.2, 61.7, 55.0, 49.0 };
        const double step = 0.25 * SR; OneP lp; lp.lp (700.0); double ph = 0;
        for (int i = 0; i < N; ++i)
        {
            const int k = (int) (i / step), nn = k % 8; const double t = (i - k * step) / SR;
            const double f = notes[nn] * (nn == 5 ? 1.0 : 1.0); ph += f / SR; if (ph > 1) ph -= 1;
            double saw = 2 * ph - 1; double env = (t < 0.004 ? t / 0.004 : 1.0) * std::exp (-t * 3.0);
            double y = lp.run (saw) * 1.2 + 0.5 * std::sin (2 * M_PI * ph);
            if (nn == 5) y += 1.6 * std::sin (2 * M_PI * 124.0 * i / SR);   // a boomy room mode
            v[(size_t) i] = y * env;
        }
        normalise (v, -18.0); return v;
    }

    // vowels with moving formants, level steps, sibilants, a little breath
    inline std::vector<double> vocal()
    {
        const int N = (int) (kSec * SR); std::vector<double> v ((size_t) N, 0.0); Noise nz (21);
        const double fm[3][3] = { { 700, 1200, 2600 }, { 330, 2200, 2900 }, { 500, 900, 2400 } };
        const double lev[8] = { 0.35, 0.8, 0.5, 1.0, 0.4, 0.9, 0.6, 1.0 };
        double ph = 0; OneP sib, br; sib.lp (5000.0); br.lp (800.0);
        for (int i = 0; i < N; ++i)
        {
            const double t = i / SR, sy = t * 3.2; const int k = (int) sy; const double fr = sy - k;
            const double env = (fr < 0.12 ? fr / 0.12 : fr > 0.82 ? std::max (0.0, (1.0 - fr) / 0.18) : 1.0) * lev[k % 8];
            const double f0 = (150.0 + 14.0 * (k % 4)) * (1.0 + 0.012 * std::sin (2 * M_PI * 5.5 * t));
            ph += f0 / SR; if (ph > 1) ph -= 1;
            const double* F = fm[k % 3]; double y = 0;
            for (int h = 1; h < 60; ++h)
            {
                const double fh = f0 * h; if (fh > 9000) break; double a = 1.0 / h;
                double r = 0; for (int q = 0; q < 3; ++q) { const double d = (fh - F[q]) / (F[q] * 0.18); r += (q == 0 ? 1.0 : 0.6) * std::exp (-d * d); }
                a *= (0.15 + r) * (1.0 + 1.2 * std::exp (-std::pow ((fh - 250.0) / 80.0, 2)));   // a little mud around 250 Hz
                y += a * std::sin (2 * M_PI * h * ph);
            }
            v[(size_t) i] = y * env;
            const double n = nz.bip(); const double s = n - sib.run (n);
            const double sibEnv = std::fmod (t, 1.25) < 0.09 ? 1.0 : 0.0;
            v[(size_t) i] += (s * 0.35 * sibEnv * std::sin (M_PI * std::fmod (t, 1.25) / 0.09)) + br.run (n) * 0.02;
        }
        normalise (v, -20.0); return v;
    }

    // full mix: drums, bass, vocal, a chord pad and breathing pink noise
    inline std::vector<double> mix()
    {
        auto d = drums(), b = bass(), vo = vocal(); const int N = (int) d.size(); std::vector<double> v ((size_t) N, 0.0); Pk pk (31); OneP lp; lp.lp (3000.0);
        const double ch[4] = { 196.0, 246.9, 293.7, 392.0 }; double ph[4] = { 0, 0, 0, 0 };
        for (int i = 0; i < N; ++i)
        {
            const double t = i / SR; double pad = 0;
            for (int q = 0; q < 4; ++q) { ph[q] += ch[q] / SR; if (ph[q] > 1) ph[q] -= 1; pad += (2 * ph[q] - 1); }
            pad = lp.run (pad) * 0.25 * (0.6 + 0.4 * std::sin (2 * M_PI * 0.25 * t));
            const double swell = std::pow (10.0, (-20.0 + 18.0 * std::pow (0.5 + 0.5 * std::sin (2 * M_PI * 0.2 * t), 2.0)) / 20.0);
            v[(size_t) i] = d[(size_t) i] * 0.9 + b[(size_t) i] * 0.8 + vo[(size_t) i] * 0.7 + pad * 0.5 + pk.next() * swell * 0.5;
        }
        normalise (v, -17.0); return v;
    }

    inline const std::vector<std::vector<double>>& signals()
    {
        static const std::vector<std::vector<double>> s = { drums(), bass(), vocal(), mix() };
        return s;
    }

    // --- analysis
    inline void fft (std::vector<std::complex<double>>& a)
    {
        const size_t n = a.size();
        for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
        for (size_t len = 2; len <= n; len <<= 1)
        {
            const double ang = -2 * M_PI / (double) len; const std::complex<double> wl (std::cos (ang), std::sin (ang));
            for (size_t i = 0; i < n; i += len) { std::complex<double> w (1); for (size_t j = 0; j < len / 2; ++j) { const auto u = a[i + j], t = a[i + j + len / 2] * w; a[i + j] = u + t; a[i + j + len / 2] = u - t; w *= wl; } }
        }
    }
    constexpr int kBands = 18;   // half-octaves 31.5 Hz .. 16 kHz
    inline void bandPower (const std::vector<double>& x, double* out)
    {
        const int n = 4096; std::vector<double> acc ((size_t) n / 2 + 1, 0.0); int cnt = 0;
        for (int s = kWarm; s + n <= (int) x.size(); s += n / 2)
        {
            std::vector<std::complex<double>> a ((size_t) n);
            for (int i = 0; i < n; ++i) a[(size_t) i] = x[(size_t) (s + i)] * (0.5 - 0.5 * std::cos (2 * M_PI * i / n));
            fft (a); for (int k = 0; k <= n / 2; ++k) acc[(size_t) k] += std::norm (a[(size_t) k]); ++cnt;
        }
        for (int b = 0; b < kBands; ++b)
        {
            const double lo = 31.5 * std::pow (2.0, b * 0.5) / std::sqrt (std::sqrt (2.0)), hi = lo * std::sqrt (2.0); double p = 0;
            for (int k = 1; k <= n / 2; ++k) { const double f = k * SR / n; if (f >= lo && f < hi) p += acc[(size_t) k]; }
            out[b] = p / std::max (1, cnt);
        }
    }
    inline double rmsOf (const std::vector<double>& x) { double s = 0; for (size_t i = (size_t) kWarm; i < x.size(); ++i) s += x[i] * x[i]; return std::sqrt (s / (double) (x.size() - (size_t) kWarm)); }
    inline double peakOf (const std::vector<double>& x) { double p = 0; for (size_t i = (size_t) kWarm; i < x.size(); ++i) p = std::max (p, std::abs (x[i])); return p; }
    // loudness range of 50 ms windows: P95 - P10, dB
    inline double rangeOf (const std::vector<double>& x)
    {
        std::vector<double> l; const int w = (int) (0.05 * SR);
        for (int s = kWarm; s + w <= (int) x.size(); s += w) { double e = 0; for (int i = 0; i < w; ++i) e += x[(size_t) (s + i)] * x[(size_t) (s + i)]; l.push_back (10 * std::log10 (e / w + 1e-12)); }
        std::sort (l.begin(), l.end()); return l[(size_t) (l.size() * 0.95)] - l[(size_t) (l.size() * 0.10)];
    }

    // attack and tail: fast (2 ms) against slow (60 ms) envelope in dB; P95 = how hard the fronts stick out, P20 = how far the tails sit down
    inline void envShape (const std::vector<double>& x, double& tr, double& tl)
    {
        std::vector<double> d; double f = 0, sl = 0; const double af = 1 - std::exp (-1.0 / (0.002 * SR)), as = 1 - std::exp (-1.0 / (0.06 * SR));
        for (size_t i = 0; i < x.size(); ++i) { const double e = x[i] * x[i]; f += af * (e - f); sl += as * (e - sl); if (i >= (size_t) kWarm && i % 24 == 0) d.push_back (10 * std::log10 ((f + 1e-12) / (sl + 1e-12))); }
        std::sort (d.begin(), d.end()); tr = d[(size_t) (d.size() * 0.95)]; tl = d[(size_t) (d.size() * 0.20)];
    }
    struct Ref { double p[kBands]; double rms, peak, crest, range, tr, tl; };
    inline const Ref& ref (int sig)
    {
        static Ref r[kSig]; static bool done = false;
        if (! done) { for (int s = 0; s < kSig; ++s) { const auto& x = signals()[(size_t) s]; bandPower (x, r[s].p); r[s].rms = rmsOf (x); r[s].peak = peakOf (x); r[s].crest = dB (r[s].peak / r[s].rms); r[s].range = rangeOf (x); envShape (x, r[s].tr, r[s].tl); } done = true; }
        return r[sig];
    }

    struct Feat
    {
        double loud[kSig] = {}, peakDb[kSig] = {}, crest[kSig] = {}, range[kSig] = {}, tr[kSig] = {}, tl[kSig] = {};   // dB change (loud), dBFS (peak), dB change
        double shape[kSig][kBands] = {};   // dB change per band with the overall level change removed, clamped
        bool bad = false, silent = false;
    };

    inline Feat render (const std::vector<float>& params, double outTrimDb = 0.0)
    {
        Feat f;
        for (int s = 0; s < kSig; ++s)
        {
            auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setOutput (sk::OutMode::stereo, 0);
            auto p = params; p[pOutput] += (float) outTrimDb; d->setParams (p.data());
            const auto& x = signals()[(size_t) s]; std::vector<double> y (x.size()); double o[8];
            for (size_t i = 0; i < x.size(); ++i) { d->process (x[i], x[i], o); y[i] = o[0]; if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) f.bad = true; }
            const Ref& r = ref (s); double pw[kBands]; bandPower (y, pw);
            const double rms = rmsOf (y);
            if (rms < 1e-5) f.silent = true;
            f.loud[s] = dB (rms / r.rms); f.peakDb[s] = dB (peakOf (y)); f.crest[s] = dB (peakOf (y) / std::max (rms, 1e-9)) - r.crest; f.range[s] = rangeOf (y) - r.range; { double a, b; envShape (y, a, b); f.tr[s] = a - r.tr; f.tl[s] = b - r.tl; }
            double tin = 0, tout = 0; for (int b = 0; b < kBands; ++b) { tin += r.p[b]; tout += pw[b]; }
            const double floorP = tin * 1e-7;
            for (int b = 0; b < kBands; ++b)
            {
                const double a = std::max (r.p[b], floorP), c = std::max (pw[b], floorP);
                double dlt = 10 * std::log10 (c / a) - 10 * std::log10 (std::max (tout, 1e-30) / tin);
                if (r.p[b] < tin * 1e-5 && pw[b] < tin * 1e-5) dlt = 0.0;     // band empty in both
                f.shape[s][b] = std::max (-12.0, std::min (12.0, dlt));
            }
        }
        return f;
    }

    // Distance between two presets: RMS over (shape bands, crest, range) of all four signals, in dB.
    inline double distance (const Feat& a, const Feat& b)
    {
        double s = 0; int n = 0;
        for (int i = 0; i < kSig; ++i)
        {
            for (int k = 0; k < kBands; ++k) { const double d = a.shape[i][k] - b.shape[i][k]; s += d * d; ++n; }
            const double dc = a.crest[i] - b.crest[i], dr = a.range[i] - b.range[i]; const double dt = a.tr[i] - b.tr[i], dl = a.tl[i] - b.tl[i]; s += 2 * dc * dc + 2 * dr * dr + 2 * dt * dt + 2 * dl * dl; n += 8;
        }
        return std::sqrt (s / n);
    }
    // How far a preset moves the sound at all (distance from the untouched input), same metric.
    inline double strength (const Feat& a)
    {
        double s = 0; int n = 0;
        for (int i = 0; i < kSig; ++i)
        {
            for (int k = 0; k < kBands; ++k) { s += a.shape[i][k] * a.shape[i][k]; ++n; }
            s += 2 * a.crest[i] * a.crest[i] + 2 * a.range[i] * a.range[i] + 2 * a.tr[i] * a.tr[i] + 2 * a.tl[i] * a.tl[i]; n += 8;
        }
        return std::sqrt (s / n);
    }

    // --- which signals a preset is judged on, and how much louder than the input it is meant to be
    inline bool startsWith (const char* n, const char* p) { return std::string (n).rfind (p, 0) == 0; }
    inline int targetMask (const char* n)   // bit s = signals()[s]; drums 1, bass 2, vocal 4, mix 8
    {
        if (startsWith (n, "Drums:")) return 1;
        if (startsWith (n, "Bass:")) return 2;
        if (startsWith (n, "Vocals:") || startsWith (n, "Creature:")) return 4;
        if (startsWith (n, "Guitars:") || startsWith (n, "Keys:")) return 4 | 8;
        return 1 | 4 | 8;
    }
    inline double targetLoud (const char* n)
    {
        const std::string s (n);
        if (s == "Vocals: Loud Voice" || s == "Vocals: Polish Loud" || s == "Guitars: Loud Solo" || s == "Quicksilver: Slam" || s == "Sound Design: Squashed Sea") return 3.0;
        if (s == "Master: Loud Safe" || s == "Storm: Overflow" || s == "Drums: Parallel Smash") return 2.0;
        if (s.rfind ("Creature:", 0) == 0 && s != "Creature: Tame the Harsh" && s != "Creature: Spirit Whisper") return 3.0;
        if (s == "Vocals: Polish Bright") return 2.0;
        if (s == "Vocals: Air and Body") return 1.0;
        if (s == "Master: Gentle Lift" || s == "Storm: Whiplash" || s == "Mix Bus: Parallel Squeeze") return 1.0;
        return 0.0;
    }
    inline double meanLoud (const Feat& f, int mask) { double s = 0; int n = 0; for (int i = 0; i < kSig; ++i) if (mask >> i & 1) { s += f.loud[i]; ++n; } return s / n; }
    inline double maxPeak (const Feat& f, int mask = 15) { double p = -99; for (int i = 0; i < kSig; ++i) if (mask >> i & 1) p = std::max (p, f.peakDb[i]); return p; }
}
