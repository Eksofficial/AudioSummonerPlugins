#pragma once
// Lich audit helpers (offline, synthetic): a speech-like input and the measurements used for loudness, noise in silence,
// hiss, garble (periodicity) and preset distinctness. Synthetic numbers only: they cannot show a real-voice or real-DAW result.
#include <cstdio>
#include <cmath>
#include <vector>
#include <string>
#include <algorithm>
#include <chrono>
#include <complex>
#include "LichDsp.h"

namespace lau
{
    static constexpr double sr = 48000.0;
    static constexpr int kSecs = 10;
    static constexpr int N = kSecs * 48000;

    inline std::vector<float> defaults()
    {
        std::vector<float> p ((size_t) lch::kNumParams);
        for (int i = 0; i < lch::kNumParams; ++i) p[(size_t) i] = lch::kParams[i].def;
        return p;
    }
    inline std::vector<float> presetVals (const sk::Preset& pr) { return sk::presetValues (pr, lch::kParams, lch::kNumParams); }

    // Speech-like voice: a glottal source (pulse train, f0 gliding) through three formants, syllable envelope, fricatives,
    // silence gaps. Speech ends at 6.0 s; 6 s to 10 s is silence (tail and floor are measured there).
    // noiseDb: room noise (white) added everywhere, dBFS rms (<= -200: none).
    struct Voice
    {
        std::vector<float> x;
        std::vector<char> active;   // speech present (for the loudness gating of the input and the periodicity)
        std::vector<char> gap;      // silent stretches between phrases while the room noise is on
    };

    inline Voice makeVoice (double noiseDb, double f0base = 120.0, double level = 1.0)
    {
        Voice v; v.x.assign ((size_t) N, 0.0f); v.active.assign ((size_t) N, 0); v.gap.assign ((size_t) N, 0);
        struct Phrase { double t0, t1; int kind; };   // kind 0 vowel run, 1 fricative
        const Phrase ph[] = { { 0.5, 1.9, 0 }, { 1.9, 2.1, 1 }, { 2.9, 4.1, 0 }, { 4.1, 4.25, 1 }, { 4.9, 5.9, 0 } };
        // formant resonators (two-pole), vowel formants drift through a few vowels
        struct Res { double y1 = 0, y2 = 0; };
        Res r1, r2, r3;
        const double F1[] = { 700, 300, 500, 400 }, F2[] = { 1200, 2300, 1500, 900 }, F3[] = { 2600, 3000, 2500, 2400 };
        double phase = 0.0, seed = 12345.0;
        auto rnd = [&]() { seed = std::fmod (seed * 16807.0, 2147483647.0); return seed / 2147483647.0 * 2.0 - 1.0; };
        double nlp = 0.0, fr1 = 0.0;
        double sy = 0.0;
        for (int i = 0; i < N; ++i)
        {
            const double t = i / sr;
            double s = 0.0, a = 0.0;
            for (auto& p : ph)
                if (t >= p.t0 && t < p.t1)
                {
                    const double u = (t - p.t0) / (p.t1 - p.t0);
                    const double edge = std::min (1.0, std::min (t - p.t0, p.t1 - t) / 0.03);
                    if (p.kind == 0)
                    {
                        const double syl = 0.55 + 0.45 * std::sin (6.2831853 * 3.6 * (t - p.t0) - 1.2);
                        a = edge * syl;
                        const double f0 = f0base * (1.0 + 0.12 * std::sin (6.2831853 * 0.8 * t) + 0.1 * (0.5 - u));
                        phase += f0 / sr; if (phase >= 1.0) phase -= 1.0;
                        // glottal-ish source: a sawtooth smoothed (-12 dB/oct tilt through one pole)
                        const double src = (2.0 * phase - 1.0) * 0.7 + 0.5 * (rnd() * 0.02);
                        sy += (src - sy) * 0.25;
                        const int k = (int) (u * 4.0) % 4;
                        auto res = [&] (Res& r, double in, double f, double bw)
                        {
                            const double rr = std::exp (-3.14159265 * bw / sr), c = 2.0 * rr * std::cos (6.2831853 * f / sr);
                            const double y = in + c * r.y1 - rr * rr * r.y2; r.y2 = r.y1; r.y1 = y; return y * (1.0 - rr);
                        };
                        s = (res (r1, sy, F1[k], 90.0) * 1.0 + res (r2, sy, F2[k], 120.0) * 0.8 + res (r3, sy, F3[k], 160.0) * 0.5) * 1.6 * a;
                    }
                    else
                    {
                        a = edge * 0.6;
                        const double n = rnd(); nlp += (n - nlp) * 0.55; fr1 = nlp - fr1 * 0.0;   // bright noise (s)
                        s = (n - 0.4 * nlp) * 0.22 * a;
                    }
                    v.active[(size_t) i] = 1;
                }
            v.x[(size_t) i] = (float) (s * level);
        }
        // scale the active speech to a realistic level: peak 0.45 (-7 dBFS)
        double pk = 0.0; for (float f : v.x) pk = std::max (pk, (double) std::abs (f));
        const double g = 0.45 * level / std::max (pk, 1e-9);
        for (auto& f : v.x) f = (float) (f * g);
        if (noiseDb > -200.0)
        {
            const double na = std::pow (10.0, noiseDb / 20.0) * std::sqrt (3.0);
            for (int i = 0; i < N; ++i) { v.x[(size_t) i] += (float) (rnd() * na); }
        }
        for (int i = 0; i < N; ++i) v.gap[(size_t) i] = ! v.active[(size_t) i];
        return v;
    }

    //======================================================================
    // loudness: BS.1770 K-weighting (48 kHz coefficients), 400 ms blocks, abs gate -70, relative gate -10 (LUFS-like)
    struct Kw
    {
        double b[3], a[3], z[2] = { 0, 0 };
        double p (double x) { const double y = b[0] * x + z[0]; z[0] = b[1] * x - a[1] * y + z[1]; z[1] = b[2] * x - a[2] * y; return y; }
    };
    // two channels: the mean of the channels' powers (one channel: itself)
    inline double lufs (const std::vector<double>& s, const std::vector<double>* s2 = nullptr)
    {
        auto energy = [] (const std::vector<double>& x)
        {
            Kw s1 { { 1.53512485958697, -2.69169618940638, 1.19839281085285 }, { 1.0, -1.69065929318241, 0.73248077421585 } };
            Kw sb { { 1.0, -2.0, 1.0 }, { 1.0, -1.99004745483398, 0.99007225036621 } };
            std::vector<double> e (x.size());
            for (size_t i = 0; i < x.size(); ++i) { const double y = sb.p (s1.p (x[i])); e[i] = y * y; }
            return e;
        };
        std::vector<double> e = energy (s);
        if (s2) { const auto e2 = energy (*s2); for (size_t i = 0; i < e.size(); ++i) e[i] = 0.5 * (e[i] + e2[i]); }
        const int B = 19200, H = 4800;
        std::vector<double> blocks;
        for (size_t i = 0; i + B <= e.size(); i += H) { double a = 0; for (int k = 0; k < B; ++k) a += e[i + (size_t) k]; blocks.push_back (a / B); }
        auto db = [] (double m) { return -0.691 + 10.0 * std::log10 (m + 1e-20); };
        double sum = 0; int c = 0;
        for (double m : blocks) if (db (m) > -70.0) { sum += m; ++c; }
        if (! c) return -99.0;
        const double rel = db (sum / c) - 10.0;
        sum = 0; c = 0;
        for (double m : blocks) if (db (m) > -70.0 && db (m) > rel) { sum += m; ++c; }
        return c ? db (sum / c) : -99.0;
    }

    struct Res
    {
        std::vector<double> L, R;
        bool bad = false;
        int lat = 0;
        double ms = 0.0;
    };

    inline Res render (const std::vector<float>& p, const std::vector<float>& in, unsigned seed = 1u, sk::OutMode om = sk::OutMode::stereo)
    {
        lch::Dsp d; d.prepare (sr); d.regenerate (seed); d.setOutput (om, 0); d.setParams (p.data());
        Res r; r.L.resize (in.size()); r.R.resize (in.size());
        double o[8];
        r.lat = d.getLatencySamples();
        const auto t0 = std::chrono::steady_clock::now();
        for (size_t i = 0; i < in.size(); ++i)
        {
            d.process (in[i], in[i], o);
            if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) r.bad = true;
            r.L[i] = o[0]; r.R[i] = o[1];
        }
        r.ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        return r;
    }

    inline std::vector<double> mono (const Res& r) { std::vector<double> m (r.L.size()); for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5 * (r.L[i] + r.R[i]); return m; }
    inline std::vector<double> asD (const std::vector<float>& x) { return std::vector<double> (x.begin(), x.end()); }
    inline double dbf (double lin) { return 20.0 * std::log10 (lin + 1e-12); }

    inline double peakDb (const Res& r) { double pk = 0; for (size_t i = 0; i < r.L.size(); ++i) pk = std::max (pk, std::max (std::abs (r.L[i]), std::abs (r.R[i]))); return dbf (pk); }

    // rms (dBFS, both channels) over [t0, t1) seconds
    inline double rmsDb (const Res& r, double t0, double t1)
    {
        double s = 0; size_t a = (size_t) (t0 * sr), b = std::min ((size_t) (t1 * sr), r.L.size());
        for (size_t i = a; i < b; ++i) s += 0.5 * (r.L[i] * r.L[i] + r.R[i] * r.R[i]);
        return 10.0 * std::log10 (s / std::max<size_t> (1, b - a) + 1e-20);
    }

    // second-order band energy (Goertzel-free): 1/3-octave band levels of the active (speech) part, via a naive DFT on blocks
    inline std::vector<double> bandLevels (const std::vector<double>& x, size_t a, size_t b)
    {
        const int NF = 4096;
        std::vector<double> acc (NF / 2 + 1, 0.0);
        std::vector<double> w (NF); for (int i = 0; i < NF; ++i) w[(size_t) i] = 0.5 - 0.5 * std::cos (6.2831853 * i / NF);
        // radix-2 FFT
        auto fft = [] (std::vector<std::complex<double>>& v)
        {
            const size_t n = v.size();
            for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (v[i], v[j]); }
            for (size_t len = 2; len <= n; len <<= 1)
            {
                const double ang = -6.283185307179586 / (double) len; const std::complex<double> wl (std::cos (ang), std::sin (ang));
                for (size_t i = 0; i < n; i += len) { std::complex<double> ww (1); for (size_t k = 0; k < len / 2; ++k) { auto u = v[i + k], t = v[i + k + len / 2] * ww; v[i + k] = u + t; v[i + k + len / 2] = u - t; ww *= wl; } }
            }
        };
        int cnt = 0;
        std::vector<std::complex<double>> buf (NF);
        for (size_t i = a; i + NF <= b; i += NF / 2)
        {
            for (int k = 0; k < NF; ++k) buf[(size_t) k] = x[i + (size_t) k] * w[(size_t) k];
            fft (buf);
            for (int k = 0; k <= NF / 2; ++k) acc[(size_t) k] += std::norm (buf[(size_t) k]);
            ++cnt;
        }
        std::vector<double> bands;
        for (double fc = 100.0; fc < 12000.0; fc *= std::pow (2.0, 1.0 / 3.0))
        {
            const double lo = fc / std::pow (2.0, 1.0 / 6.0), hi = fc * std::pow (2.0, 1.0 / 6.0);
            double e = 0;
            for (int k = 0; k <= NF / 2; ++k) { const double f = k * sr / NF; if (f >= lo && f < hi) e += acc[(size_t) k]; }
            bands.push_back (10.0 * std::log10 (e / std::max (1, cnt) / ((double) NF * NF) + 1e-20));
        }
        return bands;
    }

    // share of energy above 10 kHz (dB relative to the total) over the speech stretch
    inline double hfShare (const std::vector<double>& x, size_t a, size_t b)
    {
        const int NF = 4096; double hi = 0, all = 0;
        std::vector<std::complex<double>> buf (NF);
        auto fft = [] (std::vector<std::complex<double>>& v)
        {
            const size_t n = v.size();
            for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (v[i], v[j]); }
            for (size_t len = 2; len <= n; len <<= 1)
            {
                const double ang = -6.283185307179586 / (double) len; const std::complex<double> wl (std::cos (ang), std::sin (ang));
                for (size_t i = 0; i < n; i += len) { std::complex<double> ww (1); for (size_t k = 0; k < len / 2; ++k) { auto u = v[i + k], t = v[i + k + len / 2] * ww; v[i + k] = u + t; v[i + k + len / 2] = u - t; ww *= wl; } }
            }
        };
        for (size_t i = a; i + NF <= b; i += NF / 2)
        {
            for (int k = 0; k < NF; ++k) buf[(size_t) k] = x[i + (size_t) k] * (0.5 - 0.5 * std::cos (6.2831853 * k / NF));
            fft (buf);
            for (int k = 1; k <= NF / 2; ++k) { const double e = std::norm (buf[(size_t) k]); all += e; if (k * sr / NF > 10000.0) hi += e; }
        }
        return 10.0 * std::log10 (hi / (all + 1e-30) + 1e-20);
    }

    // garble indicator: mean normalised autocorrelation peak (1.5 to 14 ms) of 40 ms frames in the speech vowels (1 = a clean
    // periodic voice, low = noisy or smeared)
    inline double periodicity (const std::vector<double>& x, const std::vector<char>& act, int latency)
    {
        const int F = (int) (0.04 * sr), l0 = (int) (0.0015 * sr), l1 = (int) (0.022 * sr);
        double sum = 0; int cnt = 0;
        for (size_t i = (size_t) (0.7 * sr); i + F + l1 < x.size() && i < (size_t) (5.8 * sr); i += F)
        {
            const size_t j = i - (size_t) latency;
            if (j >= act.size() || ! act[j] || ! act[std::min (act.size() - 1, j + F)]) continue;
            if (j > (size_t) (1.8 * sr) && j < (size_t) (3.0 * sr) ) continue;
            if (j > (size_t) (4.0 * sr) && j < (size_t) (4.8 * sr)) continue;
            double e0 = 0; for (int k = 0; k < F; ++k) e0 += x[i + (size_t) k] * x[i + (size_t) k];
            if (e0 < 1e-6) continue;
            double best = 0;
            for (int l = l0; l < l1; ++l)
            {
                double c = 0, e1 = 0;
                for (int k = 0; k < F; ++k) { c += x[i + (size_t) k] * x[i + (size_t) (k + l)]; e1 += x[i + (size_t) (k + l)] * x[i + (size_t) (k + l)]; }
                best = std::max (best, c / std::sqrt (e0 * e1 + 1e-20));
            }
            sum += best; ++cnt;
        }
        return cnt ? sum / cnt : 0.0;
    }

    struct Feat
    {
        double lufsOut = -99, lufsIn = -99, dLufs = 0, peak = -99, floorDb = -200, tailDb = -200, hf = 0, per = 0, cpu = 0, gapGain = 0;
        bool bad = false;
        std::vector<double> bands;
    };

    // full measure: clean voice (loudness, peak, periodicity, hf, bands, floor in the final silence) and the voice with room noise
    // (gap level in dBFS: what the creature makes of -noise in the pauses)
    inline Feat measure (const std::vector<float>& p, const Voice& clean, const Voice& noisy, double noiseDbIn)
    {
        Feat f;
        const Res r = render (p, clean.x);
        f.bad = r.bad; f.cpu = 100.0 * r.ms / (kSecs * 1000.0);
        const auto m = mono (r);
        f.lufsOut = lufs (r.L, &r.R);
        f.lufsIn = lufs (asD (clean.x));
        f.dLufs = f.lufsOut - f.lufsIn;
        f.peak = peakDb (r);
        f.floorDb = rmsDb (r, 8.5, 10.0);
        f.tailDb = rmsDb (r, 6.3, 7.3);
        f.hf = hfShare (m, (size_t) (0.7 * sr), (size_t) (6.0 * sr));
        f.per = periodicity (m, clean.active, r.lat);
        f.bands = bandLevels (m, (size_t) (0.7 * sr), (size_t) (6.0 * sr));
        // room noise through the creature, as it happens in a take: three seconds of the voice in the same room noise (so Auto Level and the noise floor have settled), then 6 s of
        // white room noise alone at noiseDbIn dBFS; the level that comes out in the last 2 s against what went in (negative = the
        // creature closes on it)
        {
            sk::Rng rg; rg.seed (7u);
            const double na = std::pow (10.0, noiseDbIn / 20.0) * std::sqrt (3.0);
            std::vector<float> in ((size_t) (9 * sr));
            for (size_t i = 0; i < in.size(); ++i) in[i] = i < (size_t) (3 * sr) ? noisy.x[i] : (float) (rg.bip() * na);
            const Res rn = render (p, in);
            f.gapGain = rmsDb (rn, 7.0, 9.0) - noiseDbIn;
        }
        return f;
    }

    // distance between two renders: rms over the 1/3-octave band levels (dB), plus the loudness difference counts as one band
    inline double distance (const Feat& a, const Feat& b)
    {
        double s = 0; size_t n = std::min (a.bands.size(), b.bands.size());
        for (size_t i = 0; i < n; ++i) { const double d = a.bands[i] - b.bands[i]; s += d * d; }
        return std::sqrt (s / std::max<size_t> (1, n));
    }
}
