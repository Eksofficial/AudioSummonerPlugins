#pragma once

// Hum-to-sound (plain C++, offline analysis, may allocate: run it on a background thread).
// Reads a recording of your voice or taps and sets up a sound: the pitch contour becomes the Body's
// pitch and pitch envelope, the loudness shape becomes its attack, length and curve, a sharp start
// adds a click, and breathy or noisy parts add a whoosh.
//
//   analyse (x, n, sr, result)   false if there is nothing usable in the recording
//   toParams (result, v)         the sound-shaping parameters for it (key follow on: the root key plays what you hummed)

#include "ConjureParams.h"

namespace conjure { namespace hum
{
    struct Result
    {
        Patch patch;
        double pitchHz = 0, voicedFrac = 0, lengthMs = 0, attackMs = 0, noiseHz = 0;
        bool pitched = false, noisy = false, sharp = false;
    };

    namespace detail4
    {
        inline double median (std::vector<double> v) { if (v.empty()) return 0; std::sort (v.begin(), v.end()); return v[v.size() / 2]; }

        // Normalised autocorrelation pitch on a decimated copy. Returns f0 (0 = unvoiced).
        inline double framePitch (const std::vector<float>& x, size_t start, int len, double sr, double& conf)
        {
            conf = 0;
            const int minLag = std::max (2, (int) (sr / 900.0)), maxLag = std::min (len / 2, (int) (sr / 60.0));
            if (maxLag <= minLag + 2) return 0;
            std::vector<double> r ((size_t) maxLag + 2, 0.0);
            double e0 = 0;
            for (int i = 0; i < len; ++i) e0 += (double) x[start + (size_t) i] * x[start + (size_t) i];
            if (e0 < 1.0e-9) return 0;
            for (int lag = minLag; lag <= maxLag; ++lag)
            {
                double s = 0, e1 = 0;
                for (int i = 0; i + lag < len; ++i) { s += (double) x[start + (size_t) i] * x[start + (size_t) (i + lag)]; e1 += (double) x[start + (size_t) (i + lag)] * x[start + (size_t) (i + lag)]; }
                r[(size_t) lag] = s / std::sqrt (e0 * e1 + 1.0e-12);
            }
            // the first strong peak: avoids picking a multiple of the period
            double best = 0; for (int lag = minLag; lag <= maxLag; ++lag) best = std::max (best, r[(size_t) lag]);
            if (best < 0.75) return 0;
            for (int lag = minLag + 1; lag < maxLag; ++lag)
                if (r[(size_t) lag] >= best * 0.9 && r[(size_t) lag] >= r[(size_t) lag - 1] && r[(size_t) lag] >= r[(size_t) lag + 1])
                {
                    const double a = r[(size_t) lag - 1], b = r[(size_t) lag], c = r[(size_t) lag + 1];
                    const double den = a - 2 * b + c;
                    const double off = std::abs (den) > 1e-12 ? 0.5 * (a - c) / den : 0.0;
                    conf = b;
                    return sr / (lag + off);
                }
            return 0;
        }
    }

    inline bool analyse (const float* in, int n, double sr, Result& res)
    {
        using namespace detail4;
        res = Result();
        if (n < (int) (0.05 * sr) || sr < 8000.0) return false;

        // loudness in 10 ms frames
        const int hop = std::max (1, (int) (0.01 * sr));
        const int frames = n / hop;
        std::vector<double> rms ((size_t) frames, 0.0), zcr ((size_t) frames, 0.0);
        double pk = 0;
        for (int f = 0; f < frames; ++f)
        {
            double s = 0; int z = 0;
            for (int i = 0; i < hop; ++i)
            {
                const float x = in[f * hop + i];
                s += (double) x * x;
                if (i > 0 && ((x >= 0) != (in[f * hop + i - 1] >= 0))) ++z;
            }
            rms[(size_t) f] = std::sqrt (s / hop); zcr[(size_t) f] = z / (hop / sr) * 0.5;
            pk = std::max (pk, rms[(size_t) f]);
        }
        if (pk < 1.0e-4) return false;

        int first = 0, last = frames - 1, peakF = 0;
        while (first < frames && rms[(size_t) first] < 0.05 * pk) ++first;
        while (last > first && rms[(size_t) last] < 0.01 * pk) --last;
        for (int f = first; f <= last; ++f) if (rms[(size_t) f] > rms[(size_t) peakF] || peakF < first) peakF = f;
        if (last < first) return false;

        // attack: to 90% of the peak; length: peak to -40 dB
        int a90 = first; while (a90 < peakF && rms[(size_t) a90] < 0.9 * pk) ++a90;
        res.attackMs = std::max (0.5, (a90 - first) * 10.0);
        int endF = peakF; while (endF < last && rms[(size_t) endF] > 0.01 * pk) ++endF;
        res.lengthMs = std::max (40.0, (endF - peakF) * 10.0 * 1.15 + 20.0);
        const int halfF = peakF + (endF - peakF) / 2;
        const double eHalf = std::max (0.02, std::min (0.98, rms[(size_t) halfF] / pk));
        const double curve = std::max (0.3, std::min (8.0, std::log (eHalf) / std::log (0.5)));

        // pitch on a ~12 kHz copy
        const int dec = std::max (1, (int) std::lround (sr / 12000.0));
        std::vector<float> d ((size_t) (n / dec));
        for (size_t i = 0; i < d.size(); ++i) { double s = 0; for (int k = 0; k < dec; ++k) s += in[i * (size_t) dec + (size_t) k]; d[i] = (float) (s / dec); }
        const double dsr = sr / dec;
        const int flen = std::max (64, (int) (0.04 * dsr));
        std::vector<double> t, f0;
        int active = 0, voiced = 0; double zSum = 0; int zN = 0;
        for (int f = first; f <= last; ++f)
        {
            if (rms[(size_t) f] < 0.1 * pk) continue;
            ++active;
            const size_t s = (size_t) ((double) f * hop / dec);
            if (s + (size_t) flen >= d.size()) break;
            double conf; const double p = framePitch (d, s, flen, dsr, conf);
            if (p > 0) { ++voiced; t.push_back ((f - first) * 0.01); f0.push_back (p); }
            else { zSum += zcr[(size_t) f]; ++zN; }
        }
        if (active < 1) return false;
        res.voicedFrac = (double) voiced / active;
        res.sharp = res.attackMs < 12.0;
        res.pitched = res.voicedFrac >= 0.3 && f0.size() >= 3;
        res.noisy = res.voicedFrac <= 0.7 && zN >= 2;

        Patch& p = res.patch;
        const float len = (float) res.lengthMs;
        if (res.sharp)
        {
            p.layer[0] = mk (gClick, 0.6f, 0, 30, 2, 0, 0, 60, 0.7f, 0.4f);
        }
        if (res.pitched)
        {
            const size_t q = std::max<size_t> (1, f0.size() / 4);
            const double fStart = median (std::vector<double> (f0.begin(), f0.begin() + (long) q));
            const double fEnd = median (std::vector<double> (f0.end() - (long) q, f0.end()));
            res.pitchHz = fEnd;
            const double base = 12.0 * std::log2 (fEnd / 261.6256), pe = std::max (-48.0, std::min (48.0, 12.0 * std::log2 (fStart / fEnd)));
            double tau = 150.0;
            if (std::abs (pe) > 0.5)
            {
                const double target = 0.37 * std::abs (pe);
                for (size_t i = 0; i < f0.size(); ++i)
                    if (std::abs (12.0 * std::log2 (f0[i] / fEnd)) < target) { tau = std::max (20.0, (t[i] - t[0]) * 1000.0); break; }
            }
            const bool voice = fEnd >= 80.0 && fEnd <= 500.0 && len > 250.0;
            Layer y = mk (voice ? gFormant : gOsc, 0.8f, 0, len, (float) curve, (float) base, (float) pe, (float) tau, voice ? 0.15f : 0.33f, voice ? 0.3f : 0.1f);
            y.attackMs = (float) std::max (1.0, res.attackMs);
            p.layer[1] = y;
        }
        if (res.noisy)
        {
            res.noiseHz = zN > 0 ? zSum / zN : 2000.0;
            Layer y = mk (gWhoosh, (float) std::min (0.9, 0.3 + 0.7 * (1.0 - res.voicedFrac)), 0, len, (float) curve, (float) (12.0 * std::log2 (std::max (80.0, res.noiseHz) / 2.0 / 261.6256)), 0, 60, 0.5f, 0.4f);
            y.keyFollow = 0; y.attackMs = (float) std::max (1.0, res.attackMs);
            p.layer[2] = y;
        }
        if (! res.pitched && ! res.noisy && ! res.sharp)   // something tonal-less and short: a thump
            p.layer[1] = mk (gThwack, 0.8f, 0, len, (float) curve, -12, 0, 60, 0.4f, 0.5f);
        p.space = 0.1f;
        return true;
    }

    inline void toParams (const Result& r, float* v)
    {
        for (int i = 0; i < kNumParams; ++i) v[i] = params()[i].def;
        paramsFromPatch (r.patch, v);
    }
}}
