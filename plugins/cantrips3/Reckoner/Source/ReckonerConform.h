#pragma once

// Reckoner's House Curve (plain C++, no JUCE). A batch of sounds is rendered through the plugin's settings; the first one is the reference. For each of the
// others the average spectrum (forty-eight bands from 40 Hz to 16 kHz, quiet passages left out) is compared with the reference's, the difference
// (without its mean: loudness is separate) is limited to +-8 dB, smoothed, scaled by the amount and applied as a zero-phase filter (a short-time Fourier
// transform); then, if asked, the loudness (K-weighted, gated) is matched to the reference's.

#include "SkMeter.h"
#include "ReckonerDsp.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <string>
#include <vector>

namespace rkn::conform
{
    constexpr int kB = 48, kN = 4096, kHop = 1024;
    using Curve = std::array<double, kB>;
    struct Spectrum { Curve db {}; bool valid = false; };

    inline double bandCentre (int b) { return 40.0 * std::pow (16000.0 / 40.0, (double) b / (double) (kB - 1)); }

    inline void fft (std::vector<std::complex<double>>& a, bool inverse)
    {
        const size_t n = a.size();
        for (size_t i = 1, j = 0; i < n; ++i)
        {
            size_t bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap (a[i], a[j]);
        }
        for (size_t len = 2; len <= n; len <<= 1)
        {
            const double ang = 2.0 * 3.14159265358979323846 / (double) len * (inverse ? 1.0 : -1.0);
            const std::complex<double> wl (std::cos (ang), std::sin (ang));
            for (size_t i = 0; i < n; i += len)
            {
                std::complex<double> w (1.0, 0.0);
                for (size_t j = 0; j < len / 2; ++j)
                {
                    const auto u = a[i + j], v = a[i + j + len / 2] * w;
                    a[i + j] = u + v; a[i + j + len / 2] = u - v; w *= wl;
                }
            }
        }
        if (inverse) for (auto& x : a) x /= (double) n;
    }
    inline const std::vector<double>& hann()
    {
        static const std::vector<double> w = [] { std::vector<double> v ((size_t) kN); for (int i = 0; i < kN; ++i) v[(size_t) i] = 0.5 - 0.5 * std::cos (6.283185307179586 * i / kN); return v; }();
        return w;
    }

    // the average spectrum of a sound: frames more than 40 dB under the loudest are not counted
    inline Spectrum analyse (const std::vector<float>& L, const std::vector<float>& R, double sr)
    {
        Spectrum s; const size_t n = std::min (L.size(), R.size());
        if (n < (size_t) kN) return s;
        const auto& w = hann();
        std::vector<std::vector<double>> frames; std::vector<double> energy;
        std::vector<std::complex<double>> buf ((size_t) kN);
        for (size_t pos = 0; pos + kN <= n; pos += kHop)
        {
            double e = 0;
            for (int i = 0; i < kN; ++i) { const double m = 0.5 * ((double) L[pos + (size_t) i] + (double) R[pos + (size_t) i]); buf[(size_t) i] = m * w[(size_t) i]; e += m * m; }
            fft (buf, false);
            std::vector<double> p ((size_t) kN / 2);
            for (int k = 0; k < kN / 2; ++k) p[(size_t) k] = std::norm (buf[(size_t) k]);
            frames.push_back (std::move (p)); energy.push_back (e);
        }
        const double emax = *std::max_element (energy.begin(), energy.end());
        if (emax <= 1.0e-12) return s;
        std::vector<double> avg ((size_t) kN / 2, 0.0); int cnt = 0;
        for (size_t f = 0; f < frames.size(); ++f) if (energy[f] > emax * 1.0e-4) { for (size_t k = 0; k < avg.size(); ++k) avg[k] += frames[f][k]; ++cnt; }
        if (cnt == 0) return s;
        for (int b = 0; b < kB; ++b)
        {
            const double lo = b == 0 ? bandCentre (0) / 1.07 : std::sqrt (bandCentre (b - 1) * bandCentre (b)), hi = b == kB - 1 ? bandCentre (kB - 1) * 1.07 : std::sqrt (bandCentre (b) * bandCentre (b + 1));
            const int k0 = std::max (1, (int) std::floor (lo * kN / sr)), k1 = std::min (kN / 2 - 1, std::max (k0, (int) std::ceil (hi * kN / sr)));
            double sum = 0; int m = 0; for (int k = k0; k <= k1; ++k) { sum += avg[(size_t) k]; ++m; }
            s.db[(size_t) b] = 10.0 * std::log10 (sum / std::max (1, m) / (double) cnt + 1.0e-20);
        }
        s.valid = true;
        return s;
    }

    // the curve (dB per band) that pulls `own` towards `ref`
    inline Curve makeCurve (const Spectrum& ref, const Spectrum& own, double amount, double maxDb = 8.0)
    {
        Curve c {};
        if (! ref.valid || ! own.valid) return c;
        double mean = 0; for (int b = 0; b < kB; ++b) mean += ref.db[(size_t) b] - own.db[(size_t) b]; mean /= kB;
        Curve d {};
        for (int b = 0; b < kB; ++b) d[(size_t) b] = std::clamp (ref.db[(size_t) b] - own.db[(size_t) b] - mean, -maxDb, maxDb);
        for (int pass = 0; pass < 2; ++pass)
        {
            Curve t = d;
            for (int b = 0; b < kB; ++b) t[(size_t) b] = 0.25 * d[(size_t) std::max (0, b - 1)] + 0.5 * d[(size_t) b] + 0.25 * d[(size_t) std::min (kB - 1, b + 1)];
            d = t;
        }
        for (int b = 0; b < kB; ++b) { const double f = bandCentre (b); c[(size_t) b] = d[(size_t) b] * amount * ((f < 60.0 || f > 14000.0) ? 0.5 : 1.0); }
        return c;
    }

    // a zero-phase filter with the curve's magnitude (a short-time transform, Hann at 75 % overlap)
    inline void apply (std::vector<float>& L, std::vector<float>& R, const Curve& curve, double sr)
    {
        const size_t n = std::min (L.size(), R.size());
        if (n < 8) return;
        std::vector<double> gain ((size_t) kN / 2 + 1);
        for (int k = 0; k <= kN / 2; ++k)
        {
            const double f = std::max (1.0, k * sr / kN);
            const double pos = std::log (std::clamp (f, bandCentre (0), bandCentre (kB - 1)) / bandCentre (0)) / std::log (bandCentre (kB - 1) / bandCentre (0)) * (kB - 1);
            const int i0 = std::clamp ((int) pos, 0, kB - 2); const double fr = pos - i0;
            gain[(size_t) k] = std::pow (10.0, (curve[(size_t) i0] + (curve[(size_t) i0 + 1] - curve[(size_t) i0]) * fr) / 20.0);
        }
        const auto& w = hann();
        for (std::vector<float>* ch : { &L, &R })
        {
            std::vector<double> out (n + (size_t) kN * 2, 0.0), norm (n + (size_t) kN * 2, 0.0);
            std::vector<std::complex<double>> buf ((size_t) kN);
            for (long pos = -(long) kN + kHop; pos < (long) n; pos += kHop)
            {
                for (int i = 0; i < kN; ++i) { const long j = pos + i; buf[(size_t) i] = (j >= 0 && j < (long) n ? (double) (*ch)[(size_t) j] : 0.0) * w[(size_t) i]; }
                fft (buf, false);
                for (int k = 0; k <= kN / 2; ++k) { buf[(size_t) k] *= gain[(size_t) k]; if (k > 0 && k < kN / 2) buf[(size_t) (kN - k)] = std::conj (buf[(size_t) k]); }
                fft (buf, true);
                for (int i = 0; i < kN; ++i) { const long j = pos + i; if (j >= 0 && j < (long) n) { out[(size_t) j] += buf[(size_t) i].real() * w[(size_t) i]; norm[(size_t) j] += w[(size_t) i] * w[(size_t) i]; } }
            }
            for (size_t i = 0; i < n; ++i) (*ch)[i] = (float) (norm[i] > 1.0e-6 ? out[i] / norm[i] : (double) (*ch)[i]);
        }
    }

    // K-weighted loudness (LUFS): the power average of the momentary readings above -50 LUFS (so silence between hits is not counted)
    inline double loudness (const std::vector<float>& L, const std::vector<float>& R, double sr)
    {
        sk::LoudMeter m; m.prepare (sr);
        const size_t n = std::min (L.size(), R.size()); double sum = 0; int cnt = 0;
        const size_t step = std::max<size_t> (1, (size_t) (sr * 0.05));
        for (size_t i = 0; i < n; ++i)
        {
            m.process ((double) L[i], (double) R[i]);
            if (i > (size_t) (sr * 0.4) && i % step == 0) { const double l = m.momentary(); if (l > -50.0) { sum += std::pow (10.0, l / 10.0); ++cnt; } }
        }
        return cnt > 0 ? 10.0 * std::log10 (sum / cnt) : -70.0;
    }

    //==========================================================================
    struct Item { std::vector<float> L, R; double sr = 48000.0; };

    // run one sound through the plugin's settings (Carve off)
    inline void process (Item& it, const float* params)
    {
        Dsp d; d.prepare (it.sr);
        float v[kNumParams]; std::copy (params, params + kNumParams, v); v[pCarveMode] = 0.0f;
        d.setParams (v);
        const int lat = d.getLatencySamples(); const size_t n = std::min (it.L.size(), it.R.size());
        std::vector<float> oL (n), oR (n); double out[8];
        for (size_t i = 0; i < n + (size_t) lat; ++i)
        {
            const double l = i < n ? it.L[i] : 0.0, r = i < n ? it.R[i] : 0.0;
            d.process (l, r, out);
            if (i >= (size_t) lat) { oL[i - (size_t) lat] = (float) out[0]; oR[i - (size_t) lat] = (float) out[1]; }
        }
        it.L = std::move (oL); it.R = std::move (oR);
    }

    struct Report { std::string note; double deltaDb = 0.0, gainDb = 0.0, maxCurveDb = 0.0; };

    // the batch, one sound at a time: the first sound added is the reference
    struct Batch
    {
        float params[kNumParams] {};
        Spectrum ref; double refLufs = -70.0; bool first = true;
        explicit Batch (const float* p) { std::copy (p, p + kNumParams, params); }
        Report add (Item& it)
        {
            Report r;
            const bool on = params[pConform] > 0.5f, match = params[pMatch] > 0.5f; const double amount = params[pConformAmt] * 0.01;
            process (it, params);
            if (first)
            {
                first = false;
                if (on) { ref = analyse (it.L, it.R, it.sr); refLufs = loudness (it.L, it.R, it.sr); }
                r.note = "reference"; return r;
            }
            if (! on) { r.note = "processed"; return r; }
            const auto own = analyse (it.L, it.R, it.sr);
            if (own.valid && ref.valid)
            {
                const auto c = makeCurve (ref, own, amount);
                for (double x : c) r.maxCurveDb = std::max (r.maxCurveDb, std::abs (x));
                apply (it.L, it.R, c, it.sr);
                r.note = "matched to the reference";
            }
            else r.note = "too short or silent to match";
            if (match && refLufs > -69.0)
            {
                const double l = loudness (it.L, it.R, it.sr);
                double g = std::clamp (refLufs - l, -12.0, 12.0);
                double pk = 0; for (size_t k = 0; k < it.L.size(); ++k) pk = std::max (pk, std::max (std::abs ((double) it.L[k]), std::abs ((double) it.R[k])));
                const double lim = pk > 1.0e-6 ? 20.0 * std::log10 (0.98 / pk) : g;
                if (g > lim) g = lim;                                     // never past the ceiling
                const float gl = (float) std::pow (10.0, g / 20.0); for (auto& x : it.L) x *= gl; for (auto& x : it.R) x *= gl;
                r.gainDb = g;
            }
            return r;
        }
    };

    // the whole batch at once: item 0 is the reference
    inline std::vector<Report> processBatch (std::vector<Item>& items, const float* params)
    {
        std::vector<Report> rep; Batch b (params);
        for (auto& it : items) rep.push_back (b.add (it));
        return rep;
    }
}
