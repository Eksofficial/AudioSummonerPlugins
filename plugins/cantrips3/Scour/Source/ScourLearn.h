#pragma once

// Scour's hum learner (0.6.0): listens to a stretch of hum alone and works out its fundamental (to about 0.01 Hz) and how many harmonics it
// has. Plain C++ (no JUCE). The sound is low-passed at 900 Hz and decimated to about 2 kHz (up to 14 s kept), windowed, and read with one
// 32768-point FFT (0.06 Hz bins; the peaks are refined by a parabola on the log spectrum). The fundamental is the candidate (any spectral
// peak from 20 to 450 Hz) whose harmonics 1..H, up to 900 Hz and 40, land on peaks the most (a hit counts 1, a miss 0.5 against it; a tie
// goes to the higher candidate, so a hum with only even harmonics is read as the higher fundamental). Then the fundamental is the
// amplitude-weighted mean of (peak / harmonic number). Learning needs at least 1.5 s.

#include "SkDsp.h"
#include "ScourSpectral.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace scr
{
    class HumLearn
    {
    public:
        static constexpr int kN = 32768;
        bool ok = false; double f0 = 50.0; int harmonics = 8;

        void prepare (double sampleRate)
        {
            sr = sampleRate; dec = std::max (1, (int) std::lround (sr / 2000.0)); fsd = sr / dec;
            lp[0].lowpass (sr, 900.0, 0.7071); lp[1].lowpass (sr, 900.0, 0.7071);
            buf.assign ((size_t) kN, 0.0); reset();
        }
        void reset() { n = 0; phase = 0; lp[0].reset(); lp[1].reset(); active = false; }
        void begin() { n = 0; phase = 0; active = true; ok = false; }
        bool isActive() const { return active; }
        double seconds() const { return n * 1.0 / fsd; }
        void push (double x)
        {
            if (! active) return;
            const double y = lp[1].process (lp[0].process (x));
            if (++phase >= dec) { phase = 0; buf[(size_t) (n % kN)] = y; ++n; }
        }
        // stop and analyse (a one-off of a few ms); ok says whether a hum was found
        bool end()
        {
            active = false; ok = false;
            const int len = std::min (n, kN);
            if (len < (int) (1.5 * fsd)) return false;
            if (fft.n != kN) fft.init (kN);
            std::vector<double> re ((size_t) kN, 0.0), im ((size_t) kN, 0.0);
            const int start = n > kN ? n % kN : 0;   // the oldest sample kept
            double mean = 0.0; for (int i = 0; i < len; ++i) mean += buf[(size_t) ((start + i) % kN)]; mean /= len;
            for (int i = 0; i < len; ++i) re[(size_t) i] = (buf[(size_t) ((start + i) % kN)] - mean) * (0.5 - 0.5 * std::cos (6.283185307179586 * (i + 0.5) / len));
            fft.run (re.data(), im.data(), false);
            const int K = kN / 2;
            std::vector<double> P ((size_t) K);
            for (int k = 0; k < K; ++k) P[(size_t) k] = re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k];
            const double binHz = fsd / kN;
            const int kLo = (int) std::floor (15.0 / binHz), kHi = std::min (K - 2, (int) std::ceil (std::min (900.0, 0.45 * fsd) / binHz));
            // a floor: the median of P in blocks of 64 bins over +-3 blocks
            const int B = 64, nb = (K + B - 1) / B;
            std::vector<double> med ((size_t) nb), sc;
            for (int b = 0; b < nb; ++b)
            {
                sc.clear();
                for (int k = std::max (0, (b - 3) * B); k < std::min (K, (b + 4) * B); ++k) sc.push_back (P[(size_t) k]);
                std::nth_element (sc.begin(), sc.begin() + (long) sc.size() / 2, sc.end());
                med[(size_t) b] = sc[sc.size() / 2];
            }
            auto floorAt = [&] (int k) { return med[(size_t) std::min (nb - 1, k / B)] + 1.0e-30; };
            std::vector<char> pk ((size_t) K, 0);
            for (int k = std::max (2, kLo); k <= kHi; ++k) if (P[(size_t) k] >= P[(size_t) k - 1] && P[(size_t) k] > P[(size_t) k + 1] && P[(size_t) k] > 10.0 * floorAt (k)) pk[(size_t) k] = 1;
            // the peak nearest a frequency (within tol bins), refined
            auto nearest = [&] (double f, double tolHz, double& fOut, double& amp)
            {
                const int c = (int) std::lround (f / binHz), tol = std::max (2, (int) std::ceil (tolHz / binHz));
                int best = -1; double bp = 0.0;
                for (int k = std::max (2, c - tol); k <= std::min (K - 2, c + tol); ++k) if (pk[(size_t) k] && P[(size_t) k] > bp) { bp = P[(size_t) k]; best = k; }
                if (best < 0) return false;
                const double a = std::log (P[(size_t) best - 1] + 1.0e-30), b = std::log (P[(size_t) best] + 1.0e-30), c2 = std::log (P[(size_t) best + 1] + 1.0e-30);
                const double den = a - 2.0 * b + c2, d = std::abs (den) > 1.0e-12 ? 0.5 * (a - c2) / den : 0.0;
                fOut = (best + std::clamp (d, -0.5, 0.5)) * binHz; amp = bp;
                return true;
            };
            double bestScore = -1.0, bestF = 0.0;
            for (int k = std::max (2, (int) std::ceil (20.0 / binHz)); k <= std::min (kHi, (int) std::floor (450.0 / binHz)); ++k)
            {
                if (! pk[(size_t) k]) continue;
                const double cf = k * binHz;
                const int hmax = std::min (40, (int) std::floor (std::min (900.0, 0.45 * fsd) / cf));
                double hits = 0.0, miss = 0.0, fo, am;
                for (int h = 1; h <= hmax; ++h) { if (nearest (cf * h, std::max (0.4, 0.004 * cf * h), fo, am)) hits += 1.0; else miss += 1.0; }
                const double score = hits - 0.5 * miss;
                if (score > bestScore + 1.0e-9 || (std::abs (score - bestScore) <= 1.0e-9 && cf > bestF)) { bestScore = score; bestF = cf; }
            }
            if (bestScore < 2.0 || bestF <= 0.0) return false;
            // refine: the weighted mean of peak / h
            const int hmax = std::min (40, (int) std::floor (std::min (900.0, 0.45 * fsd) / bestF));
            double sw = 0.0, sf = 0.0; int top = 0;
            for (int h = 1; h <= hmax; ++h)
            {
                double fo, am;
                if (nearest (bestF * h, std::max (0.4, 0.004 * bestF * h), fo, am)) { sw += am; sf += am * fo / h; top = h; }
            }
            if (sw <= 0.0) return false;
            f0 = sf / sw; harmonics = std::clamp (top, 1, 40); ok = true;
            return true;
        }

    private:
        double sr = 48000.0, fsd = 2000.0; int dec = 24, n = 0, phase = 0; bool active = false;
        sk::Biquad lp[2]; std::vector<double> buf; Fft fft;
    };
}
