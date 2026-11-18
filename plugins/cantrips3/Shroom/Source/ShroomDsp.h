#pragma once

// Shroom DSP: an EQ, a compressor and a transient shaper as one grid.
//
//   Bands   - eight: a low shelf (100 Hz), six bells an octave apart (200 Hz to 6.4 kHz) and a high shelf (10 kHz). The sound
//             goes through the eight filters in series (RBJ shapes), so a band's gain in dB adds to its neighbours' and a band
//             at 0 dB is an exact identity: with every cell flat the output is the input delayed, and there is no multiband
//             crossover phase shift, so hits keep their punch.
//   Phases  - a fast follower over a slow one finds hits (Sense = how readily). Each hit starts a timer: Attack for Attack Length,
//             Body for Body Length, then Tail. Steady sound is all Tail. The three weights always sum to 1 (smoothed over 0.3 ms)
//             and the sound is held back 2.5 ms so they are set before a hit is heard.
//   Cells   - every (phase, band) has a Gain and a Squeeze. A band's gain at any moment is
//                 G = sum over phases of weight x (Gain - Squeeze x d)
//             where d is how far the band's level now (a 0.7 ms / 35 ms follower on an analysis filter) is above its own recent level
//             (the same level smoothed over 0.8 s, in dB; limited to +-12 dB; 0 below -72 dB). Squeeze 100 % holds the band to its
//             average, -100 % doubles every excursion: it is a compressor and an expander with no threshold, and because it works
//             by phase, "compress the attack of the highs" is one cell.
//   Control - every 16 samples: the gains are smoothed (1 ms) and the filters are re-tuned. Series bells overlap, so the filter gains are
//             solved (an 8 x 8 ridge inverse, made once) so that the response at each band's target frequency (the bell centre, or well inside a shelf) is the gain the cells ask for
//             to within a fraction of a dB, without the shelves overshooting.
//   Match   - optional: the output is kept as loud as the input (400 ms power, gain limited to -9 / +9 dB, 300 ms).
//   Mix     - parallel dry (time-aligned). Output, then a look-ahead limiter at the Ceiling.
// Latency = 2.5 ms + the limiter's 1.5 ms.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "ShroomParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>

namespace shr
{
    constexpr int kCtl = 16;   // samples between control updates

    // one band's filter: a low shelf, a bell or a high shelf, RBJ, gain in dB
    struct BandFilter
    {
        sk::Biquad f[2];

        static void design (sk::Biquad& q, int band, double sr, double gainDb)
        {
            const double A = std::pow (10.0, gainDb / 40.0);
            const double hz = std::min ((double) kBandHz[band], sr * 0.45);
            const double w0 = sk::twoPi * hz / sr, cs = std::cos (w0), sn = std::sin (w0);
            double b0, b1, b2, a0, a1, a2;
            if (band == 0 || band == kBands - 1)
            {
                const double al = sn * 0.5 * std::sqrt (2.0), tsa = 2.0 * std::sqrt (A) * al;
                if (band == 0)
                {
                    b0 = A * ((A + 1) - (A - 1) * cs + tsa); b1 = 2 * A * ((A - 1) - (A + 1) * cs); b2 = A * ((A + 1) - (A - 1) * cs - tsa);
                    a0 = (A + 1) + (A - 1) * cs + tsa;       a1 = -2 * ((A - 1) + (A + 1) * cs);     a2 = (A + 1) + (A - 1) * cs - tsa;
                }
                else
                {
                    b0 = A * ((A + 1) + (A - 1) * cs + tsa); b1 = -2 * A * ((A - 1) + (A + 1) * cs); b2 = A * ((A + 1) + (A - 1) * cs - tsa);
                    a0 = (A + 1) - (A - 1) * cs + tsa;       a1 = 2 * ((A - 1) - (A + 1) * cs);      a2 = (A + 1) - (A - 1) * cs - tsa;
                }
            }
            else
            {
                const double al = sn / (2.0 * 1.0);   // Q = 1: about an octave wide
                b0 = 1 + al * A; b1 = -2 * cs; b2 = 1 - al * A;
                a0 = 1 + al / A; a1 = -2 * cs; a2 = 1 - al / A;
            }
            q.b0 = b0 / a0; q.b1 = b1 / a0; q.b2 = b2 / a0; q.a1 = a1 / a0; q.a2 = a2 / a0;
        }
        void set (int band, double sr, double gainDb) { design (f[0], band, sr, gainDb); f[1].b0 = f[0].b0; f[1].b1 = f[0].b1; f[1].b2 = f[0].b2; f[1].a1 = f[0].a1; f[1].a2 = f[0].a2; }
        void reset() { f[0].reset(); f[1].reset(); }
    };

    // |H| in dB of a biquad at a frequency
    inline double responseDb (const sk::Biquad& q, double hz, double sr)
    {
        const double w = sk::twoPi * hz / sr;
        const std::complex<double> z1 (std::cos (w), -std::sin (w)), z2 = z1 * z1;
        const auto num = q.b0 + q.b1 * z1 + q.b2 * z2, den = 1.0 + q.a1 * z1 + q.a2 * z2;
        return 20.0 * std::log10 (std::abs (num / den) + 1.0e-30);
    }

    class Dsp
    {
    public:
        struct View
        {
            std::array<float, kPhases> weight {};        // Attack, Body, Tail now
            std::array<float, kBands> gain {};           // dB being applied to each band now
            std::array<float, kBands> level {};          // 0..1: how loud each band is now
            int   hits = 0;                              // counts every hit
            float hitStrength = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            la = std::max (1, (int) std::lround (0.0025 * sr));
            dl.assign ((size_t) la, 0.0); dr.assign ((size_t) la, 0.0);
            fast.set (sr, 0.00005, 0.008);
            slow.set (sr, 0.015, 0.15);
            cW = sk::timeCoef (0.0003, sr);
            kS = 1.0 - std::exp (-(double) kCtl / sr / 0.001);
            kR = 1.0 - std::exp (-(double) kCtl / sr / 0.8);
            cOut = sk::timeCoef (0.010, sr);
            cMatch = 1.0 - std::exp (-1.0 / (0.3 * sr));
            cPow = 1.0 - std::exp (-1.0 / (0.4 * sr));
            for (int b = 0; b < kBands; ++b)
            {
                for (auto& a : ana[(size_t) b])
                {
                    const double hz = std::min ((double) kBandHz[b], sr * 0.45);
                    if (b == 0) a.lowpass (sr, 150.0, 0.7071);
                    else if (b == kBands - 1) a.highpass (sr, std::min (8000.0, sr * 0.45), 0.7071);
                    else a.bandpass (sr, hz, 1.4);
                }
                lvl[(size_t) b].set (sr, 0.0007, 0.035);
            }
            buildSolver();
            limiter.prepare (sr);
            last.fill (-1.0e9f);
            dirty = true;
            reset();
        }

        void reset()
        {
            std::fill (dl.begin(), dl.end(), 0.0); std::fill (dr.begin(), dr.end(), 0.0);
            wp = 0;
            fast.v = slow.v = 0.0;
            for (auto& a : ana) a.fill (sk::Biquad());
            for (auto& l : lvl) l.v = 0.0;
            for (auto& f : filt) { f.reset(); }
            for (int b = 0; b < kBands; ++b) { gs[(size_t) b] = 0.0; gc[(size_t) b] = 1.0e9; refDb[(size_t) b] = -120.0; levDb[(size_t) b] = -120.0; dd[(size_t) b] = 0.0; filt[(size_t) b].set (b, sr, 0.0); gc[(size_t) b] = 0.0; }
            tSince = 1000000000LL; strength = 0.0; wA = wB = 0.0; wT = 1.0;
            ctl = 0; pIn = pOutP = 1.0e-9; matchG = 1.0;
            limiter.reset();
            outG = tOut;
        }

        int getLatencySamples() const { return la + limiter.latency(); }
        int maxLatencySamples() const { return la + limiter.latency(); }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}
        void command (int) {}

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            dirty = false;
            for (int p = 0; p < kPhases; ++p)
                for (int b = 0; b < kBands; ++b)
                {
                    gain[(size_t) p][(size_t) b] = v[cellParam (p, b, fGain)];
                    sq[(size_t) p][(size_t) b] = v[cellParam (p, b, fSqueeze)] * 0.01;
                }
            sense = v[pSense] * 0.01;
            thLo = 1.15 + (1.0 - sense) * 3.0;
            aLen = std::max (1.0, v[pAtkLen] * 0.001 * sr);
            bLen = std::max (1.0, v[pBodyLen] * 0.001 * sr);
            mix = v[pMix] * 0.01;
            match = v[pMatch] > 0.5f;
            tOut = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            // listen (undelayed): the bands, and the hits
            const double mid = 0.5 * (inL + inR);
            for (int b = 0; b < kBands; ++b) lvl[(size_t) b].process (ana[(size_t) b][0].process (mid));
            const double f = fast.process (mid), sl = slow.process (mid);
            double t = 0.0;
            if (sense > 0.0 && f >= 0.0004) t = std::min (1.0, std::max (0.0, (f / (sl + 0.0008) - thLo) / 0.8));
            if (tSince < (long long) (0.001 * sr)) strength = std::max (strength, t);
            if (t > 0.25 && tSince > (long long) (0.012 * sr)) { tSince = 0; strength = t; ++hitCount; hitStr = t; }
            else if (tSince < 1000000000LL) ++tSince;

            double aT = 0.0, bT = 0.0;
            if (tSince < 1000000000LL)
            {
                const double ts = (double) tSince;
                aT = 1.0 - smooth ((ts / aLen - 0.7) / 0.6);
                const double sT = std::min (1.0 - aT, smooth (((ts - aLen) / bLen - 0.7) / 0.6));
                bT = std::max (0.0, 1.0 - aT - sT);
            }
            wA += (strength * aT - wA) * (1.0 - cW); wB += (strength * bT - wB) * (1.0 - cW);
            wT = 1.0 - wA - wB;

            if (--ctl <= 0) { ctl = kCtl; control(); }

            // the delayed sound through the eight filters
            const double xl = dl[(size_t) wp], xr = dr[(size_t) wp];
            dl[(size_t) wp] = inL; dr[(size_t) wp] = inR;
            if (++wp >= la) wp = 0;
            double yl = xl, yr = xr;
            for (int b = 0; b < kBands; ++b) { yl = filt[(size_t) b].f[0].process (yl); yr = filt[(size_t) b].f[1].process (yr); }

            // keep the level (optional)
            pIn += (0.5 * (xl * xl + xr * xr) - pIn) * cPow;
            pOutP += (0.5 * (yl * yl + yr * yr) - pOutP) * cPow;
            const double mt = match ? std::min (2.8, std::max (0.35, std::sqrt ((pIn + 1.0e-12) / (pOutP + 1.0e-12)))) : 1.0;
            matchG += (mt - matchG) * cMatch;
            yl *= matchG; yr *= matchG;

            const double zl = (1.0 - mix) * xl + mix * yl, zr = (1.0 - mix) * xr + mix * yr;
            outG += (tOut - outG) * (1.0 - cOut);
            double io[2] = { zl * outG, zr * outG };
            limiter.process (io, 2);
            out[0] = io[0]; out[1] = io[1];
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
        }

        void fillView (View& vw) const
        {
            vw.weight = { (float) wA, (float) wB, (float) wT };
            for (int b = 0; b < kBands; ++b)
            {
                vw.gain[(size_t) b] = (float) gs[(size_t) b];
                vw.level[(size_t) b] = (float) std::min (1.0, std::max (0.0, (levDb[(size_t) b] + 80.0) / 80.0));
            }
            vw.hits = hitCount;
            vw.hitStrength = (float) hitStr;
        }

    private:
        // Series bells overlap, so a band's filter gain is not the response at its centre. Measure how much each filter moves
        // every centre (per dB of its own gain), invert that once, and the response at the eight centres is what the cells say.
        void buildSolver()
        {
            double M[kBands][kBands];
            for (int j = 0; j < kBands; ++j)
            {
                sk::Biquad q; BandFilter::design (q, j, sr, 6.0);
                for (int i = 0; i < kBands; ++i) M[i][j] = responseDb (q, std::min ((double) kTargetHz[i], sr * 0.45), sr) / 6.0;
            }
            // ridge solve: inv = (M'M + lambda I)^-1 M'. Exact inversion would make the two shelves overshoot to cancel a cut's spill
            // (a 12 dB cut over the middle needs the 10 kHz shelf lifted all the way up); the ridge keeps the filters honest and the
            // centres within a fraction of a dB.
            constexpr double lambda = 0.012;
            double A[kBands][2 * kBands];
            for (int i = 0; i < kBands; ++i)
                for (int j = 0; j < kBands; ++j)
                {
                    double acc = 0.0; for (int k = 0; k < kBands; ++k) acc += M[k][i] * M[k][j];
                    A[i][j] = acc + (i == j ? lambda : 0.0);
                    A[i][kBands + j] = i == j ? 1.0 : 0.0;
                }
            for (int c = 0; c < kBands; ++c)   // Gauss-Jordan
            {
                int piv = c; for (int r = c + 1; r < kBands; ++r) if (std::abs (A[r][c]) > std::abs (A[piv][c])) piv = r;
                for (int k = 0; k < 2 * kBands; ++k) std::swap (A[c][k], A[piv][k]);
                const double d = A[c][c] != 0.0 ? A[c][c] : 1.0e-9;
                for (int k = 0; k < 2 * kBands; ++k) A[c][k] /= d;
                for (int r = 0; r < kBands; ++r) if (r != c) { const double f = A[r][c]; for (int k = 0; k < 2 * kBands; ++k) A[r][k] -= f * A[c][k]; }
            }
            for (int i = 0; i < kBands; ++i)
                for (int j = 0; j < kBands; ++j)
                {
                    double acc = 0.0; for (int k = 0; k < kBands; ++k) acc += A[i][kBands + k] * M[j][k];   // (inv of M'M + lambda I) times M'
                    inv[(size_t) i][(size_t) j] = acc;
                }
        }

        static double smooth (double x) { x = std::min (1.0, std::max (0.0, x)); return x * x * (3.0 - 2.0 * x); }

        // every kCtl samples: how far each band is above its own recent level, the gain of each band, the filters
        void control()
        {
            const double w[3] = { wA, wB, wT };
            for (int b = 0; b < kBands; ++b)
            {
                const double L = 20.0 * std::log10 (std::max (lvl[(size_t) b].v * 1.25, 1.0e-5));
                levDb[(size_t) b] = L;
                if (refDb[(size_t) b] < -110.0) refDb[(size_t) b] = L;
                refDb[(size_t) b] += (L - refDb[(size_t) b]) * kR;
                double d = 0.0;
                if (L > -72.0) d = std::max (-12.0, std::min (12.0, L - std::max (refDb[(size_t) b], -72.0)));   // against its own recent level (floored, so a lone hit in silence counts as well above it)
                dd[(size_t) b] = d;
                double G = 0.0;
                for (int p = 0; p < kPhases; ++p) G += w[p] * (gain[(size_t) p][(size_t) b] - sq[(size_t) p][(size_t) b] * d);
                G = std::max (-24.0, std::min (24.0, G));
                gs[(size_t) b] += (G - gs[(size_t) b]) * kS;
            }
            double tmax = 0.0; for (int j = 0; j < kBands; ++j) tmax = std::max (tmax, std::abs (gs[(size_t) j]));
            for (int b = 0; b < kBands; ++b)
            {
                double gf = 0.0;
                for (int j = 0; j < kBands; ++j) gf += inv[(size_t) b][(size_t) j] * gs[(size_t) j];
                gf = std::max (-tmax - 4.0, std::min (tmax + 4.0, gf));
                if (std::abs (gf - gc[(size_t) b]) > 0.002) { gc[(size_t) b] = gf; filt[(size_t) b].set (b, sr, gf); }
            }
        }

        double sr = 48000.0;
        int la = 120, wp = 0, ctl = 0;
        std::vector<double> dl, dr;
        sk::Env fast, slow;
        long long tSince = 1000000000LL;
        double strength = 0.0, thLo = 2.05, sense = 0.7, aLen = 384.0, bLen = 3840.0, wA = 0.0, wB = 0.0, wT = 1.0, cW = 0.99;
        int hitCount = 0; double hitStr = 0.0;
        std::array<std::array<sk::Biquad, 1>, kBands> ana;
        std::array<sk::Env, kBands> lvl;
        std::array<BandFilter, kBands> filt;
        std::array<std::array<double, kBands>, kPhases> gain {}, sq {};
        std::array<double, kBands> gs {}, gc {}, refDb {}, levDb {}, dd {};
        std::array<std::array<double, kBands>, kBands> inv {};   // (the ridge) inverse of how much each filter moves each centre
        double kS = 0.1, kR = 0.001;
        double mix = 1.0; bool match = false;
        double pIn = 1.0e-9, pOutP = 1.0e-9, matchG = 1.0, cMatch = 0.0001, cPow = 0.0001;
        sk::Limiter limiter;
        double tOut = 1.0, outG = 1.0, cOut = 0.99;
        std::array<float, kNumParams> last {};
        bool dirty = true;
    };
}
