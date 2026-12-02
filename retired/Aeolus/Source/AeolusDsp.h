#pragma once

// Aeolus DSP: a ten-band frequency shaper with two curves, Calm and Gale. The EQ morphs between them with how loud the sound is.
//
//   Bands   - a low shelf (80 Hz), eight bells (140 Hz to 8 kHz, Q 1.6 at Width 100 %) and a high shelf (12 kHz), ordinary RBJ
//             filters in series: no crossovers, no phase smear, and with every gain 0 the output is the input exactly. Series bells
//             overlap, so the filter gains are solved (a 10 x 10 ridge inverse, rebuilt when Width changes) so that the response at each
//             band's target frequency (the bell centre; 50 Hz and 16 kHz for the shelves) is the gain asked for.
//   Level   - Follow = Whole sound: the RMS of the mid signal (50 ms) in dBFS; Each band: the RMS of a band-pass at each band.
//   Morph   - m = smoothstep ((level - Calm Level) / (Gale Level - Calm Level)), smoothed by Gust. Quiet is 0 (the Calm curve), loud is 1
//             (the Gale curve).
//   Gain    - gain of a band = Calm + (Gale - Calm) x m + Tilt x log2 (target / 1 kHz).
//   Process - Both (left and right), Mid (only the middle is filtered) or Side (only the sides).
//   Output  - Match Level (optional), Mix, Output, a bass-safe look-ahead limiter at the Ceiling (8 ms, true peak). Latency: 8 ms.
// Control runs every 16 samples.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "AeolusParams.h"
#include "SkMeter.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>

namespace aeo
{
    constexpr int kCtl = 16;

    struct BandFilter
    {
        sk::Biquad f[2];

        static void design (sk::Biquad& q, int band, double sr, double gainDb, double Q)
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
                const double al = sn / (2.0 * Q);
                b0 = 1 + al * A; b1 = -2 * cs; b2 = 1 - al * A;
                a0 = 1 + al / A; a1 = -2 * cs; a2 = 1 - al / A;
            }
            q.b0 = b0 / a0; q.b1 = b1 / a0; q.b2 = b2 / a0; q.a1 = a1 / a0; q.a2 = a2 / a0;
        }
        void set (int band, double sr, double gainDb, double Q) { design (f[0], band, sr, gainDb, Q); f[1].b0 = f[0].b0; f[1].b1 = f[0].b1; f[1].b2 = f[0].b2; f[1].a1 = f[0].a1; f[1].a2 = f[0].a2; }
        void reset() { f[0].reset(); f[1].reset(); }
    };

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
            float morph = 0;                           // 0 (Calm) .. 1 (Gale), the whole sound's
            std::array<float, kBands> bandMorph {};    // each band's own (the same when Follow is the whole sound)
            std::array<float, kBands> gain {};         // dB being applied to each band now
            float levelDb = -120;                      // the loudness the morph follows (whole sound)
            float inLufs = -120, outLufs = -120, inCrest = 0, outCrest = 0;   // the footer's meters
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cE = 1.0 - std::exp (-1.0 / (0.05 * sr));
            cOut = sk::timeCoef (0.010, sr);
            cMatch = 1.0 - std::exp (-1.0 / (0.3 * sr));
            cPow = 1.0 - std::exp (-1.0 / (0.4 * sr));
            for (int b = 0; b < kBands; ++b)
            {
                const double hz = std::min ((double) kBandHz[b], sr * 0.45);
                if (b == 0) ana[(size_t) b].lowpass (sr, 120.0, 0.7071);
                else if (b == kBands - 1) ana[(size_t) b].highpass (sr, std::min (10000.0, sr * 0.45), 0.7071);
                else ana[(size_t) b].bandpass (sr, hz, 1.6);
            }
            limiter.prepareBassSafe (sr); dirtySpk = true;
            mIn.prepare (sr); mOut.prepare (sr);
            width = 1.0; buildSolver();
            last.fill (-1.0e9f);
            dirty = true;
            reset();
        }

        void reset()
        {
            for (auto& a : ana) a.reset();
            for (int b = 0; b < kBands; ++b) { filt[(size_t) b].reset(); filt[(size_t) b].set (b, sr, 0.0, 1.6 / width); gc[(size_t) b] = 0.0; gs[(size_t) b] = 0.0; mb[(size_t) b] = 0.0; eb[(size_t) b] = 0.0; }
            e0 = 0.0; mWhole = 0.0; ctl = 0;
            pIn = pOutP = 1.0e-9; matchG = 1.0;
            limiter.reset(); mIn.reset(); mOut.reset();
            for (auto& s : spk) for (auto& q : s) q.reset();
            outG = tOut;
        }

        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return limiter.latency(); }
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
            for (int b = 0; b < kBands; ++b) { calmG[(size_t) b] = v[calmParam (b)]; galeG[(size_t) b] = v[galeParam (b)]; }
            calmAt = v[pCalmAt]; galeAt = std::max ((double) v[pGaleAt], calmAt + 3.0);
            follow = (int) std::lround (v[pFollow]);
            kM = 1.0 - std::exp (-(double) kCtl / sr / (std::max (0.005, (double) v[pGust] * 0.001)));
            tilt = v[pTilt];
            procMode = std::max (0, std::min (2, (int) std::lround (v[pProcess])));
            mix = v[pMix] * 0.01; match = v[pMatch] > 0.5f;
            tOut = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            delta = v[pDelta] > 0.5f;
            setSpeaker (std::max (0, std::min ((int) kNumSpeakers - 1, (int) std::lround (v[pSpeaker]))));
            const double w = v[pWidth] * 0.01;
            if (std::abs (w - width) > 1.0e-6) { width = w; buildSolver(); for (int b = 0; b < kBands; ++b) gc[(size_t) b] = 1.0e9; }
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            mIn.process (inL, inR);
            const double mid = 0.5 * (inL + inR);
            e0 += (mid * mid - e0) * cE;
            for (int b = 0; b < kBands; ++b) { const double a = ana[(size_t) b].process (mid); eb[(size_t) b] += (a * a - eb[(size_t) b]) * cE; }
            if (--ctl <= 0) { ctl = kCtl; control(); }

            double wl, wr;
            if (processMode() == prBoth)
            {
                wl = inL; wr = inR;
                for (int b = 0; b < kBands; ++b) { wl = filt[(size_t) b].f[0].process (wl); wr = filt[(size_t) b].f[1].process (wr); }
            }
            else
            {
                double m = 0.5 * (inL + inR), s = 0.5 * (inL - inR);
                if (processMode() == prMid) { for (int b = 0; b < kBands; ++b) m = filt[(size_t) b].f[0].process (m); }
                else                         { for (int b = 0; b < kBands; ++b) s = filt[(size_t) b].f[0].process (s); }
                wl = m + s; wr = m - s;
            }

            const double dl = wl - inL, dr = wr - inR;   // what the shaper adds (Delta Listen)
            pIn += (0.5 * (inL * inL + inR * inR) - pIn) * cPow;
            pOutP += (0.5 * (wl * wl + wr * wr) - pOutP) * cPow;
            const double mt = match ? std::min (2.8, std::max (0.35, std::sqrt ((pIn + 1.0e-12) / (pOutP + 1.0e-12)))) : 1.0;
            matchG += (mt - matchG) * cMatch;
            wl *= matchG; wr *= matchG;

            double zl = (1.0 - mix) * inL + mix * wl, zr = (1.0 - mix) * inR + mix * wr;
            if (delta) { zl = dl * mix * matchG; zr = dr * mix * matchG; }
            outG += (tOut - outG) * (1.0 - cOut);
            double io[2] = { zl * outG, zr * outG };
            limiter.process (io, 2);
            mOut.process (io[0], io[1]);
            if (spkOn)
            {
                // speaker preview: a small speaker's band and presence (mono for the small ones)
                double a = io[0], b = io[1];
                if (spkMono) a = b = 0.5 * (a + b);
                for (auto& q : spk[0]) a = q.process (a);
                for (auto& q : spk[1]) b = q.process (b);
                io[0] = a; io[1] = b;
            }
            out[0] = io[0]; out[1] = io[1];
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
        }

        void fillView (View& vw) const
        {
            vw.morph = (float) mWhole;
            for (int b = 0; b < kBands; ++b) { vw.bandMorph[(size_t) b] = (float) mb[(size_t) b]; vw.gain[(size_t) b] = (float) gs[(size_t) b]; }
            vw.levelDb = (float) (10.0 * std::log10 (e0 + 1.0e-12));
            vw.inLufs = (float) mIn.momentary(); vw.outLufs = (float) mOut.momentary(); vw.inCrest = (float) mIn.crestDb(); vw.outCrest = (float) mOut.crestDb();
        }

    private:
        int processMode() const { return procMode; }

        void setSpeaker (int k)
        {
            if (k == spkKind && ! dirtySpk) return;
            spkKind = k; dirtySpk = false;
            spkOn = k != spOff; spkMono = kSpeakers[k].mono;
            const auto& s = kSpeakers[k];
            const double hp = std::min ((double) s.hp, sr * 0.45), lp = std::min ((double) s.lp, sr * 0.45);
            for (auto& ch : spk)
            {
                ch[0].highpass (sr, hp, 0.7071); ch[1].highpass (sr, hp, 0.7071);
                ch[2].lowpass (sr, lp, 0.7071);  ch[3].lowpass (sr, lp, 0.7071);
                ch[4].peaking (sr, std::min ((double) s.peakHz, sr * 0.45), s.peakQ, s.peakDb);
            }
        }

        static double smooth (double x) { x = std::min (1.0, std::max (0.0, x)); return x * x * (3.0 - 2.0 * x); }

        // Series bells overlap, so a band's filter gain is not the response at its target. Measure how much each filter moves every
        // target (per dB of its own gain) and ridge-invert that: (M'M + lambda I)^-1 M'.
        void buildSolver()
        {
            const double Q = 1.6 / width;
            double M[kBands][kBands];
            for (int j = 0; j < kBands; ++j)
            {
                sk::Biquad q; BandFilter::design (q, j, sr, 6.0, Q);
                for (int i = 0; i < kBands; ++i) M[i][j] = responseDb (q, std::min ((double) kTargetHz[i], sr * 0.45), sr) / 6.0;
            }
            constexpr double lambda = 0.02;
            double A[kBands][2 * kBands];
            for (int i = 0; i < kBands; ++i)
                for (int j = 0; j < kBands; ++j)
                {
                    double acc = 0.0; for (int k = 0; k < kBands; ++k) acc += M[k][i] * M[k][j];
                    A[i][j] = acc + (i == j ? lambda : 0.0);
                    A[i][kBands + j] = i == j ? 1.0 : 0.0;
                }
            for (int c = 0; c < kBands; ++c)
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
                    double acc = 0.0; for (int k = 0; k < kBands; ++k) acc += A[i][kBands + k] * M[j][k];
                    inv[(size_t) i][(size_t) j] = acc;
                }
        }

        // every kCtl samples: the morph, the gain of each band, the filters
        void control()
        {
            const double Lw = 10.0 * std::log10 (e0 + 1.0e-12);
            mWhole += (smooth ((Lw - calmAt) / (galeAt - calmAt)) - mWhole) * kM;
            double tmax = 0.0;
            for (int b = 0; b < kBands; ++b)
            {
                double m = mWhole;
                if (follow == flBand)
                {
                    const double Lb = 10.0 * std::log10 (eb[(size_t) b] + 1.0e-12);
                    mb[(size_t) b] += (smooth ((Lb - calmAt) / (galeAt - calmAt)) - mb[(size_t) b]) * kM;
                    m = mb[(size_t) b];
                }
                else mb[(size_t) b] = mWhole;
                const double G = calmG[(size_t) b] + (galeG[(size_t) b] - calmG[(size_t) b]) * m + tilt * std::log2 ((double) kTargetHz[b] / 1000.0);
                gs[(size_t) b] = std::max (-30.0, std::min (30.0, G));
                tmax = std::max (tmax, std::abs (gs[(size_t) b]));
            }
            for (int b = 0; b < kBands; ++b)
            {
                double gf = 0.0;
                for (int j = 0; j < kBands; ++j) gf += inv[(size_t) b][(size_t) j] * gs[(size_t) j];
                gf = std::max (-tmax - 4.0, std::min (tmax + 4.0, gf));
                if (std::abs (gf - gc[(size_t) b]) > 0.002) { gc[(size_t) b] = gf; filt[(size_t) b].set (b, sr, gf, 1.6 / width); }
            }
        }

        double sr = 48000.0, width = 1.0;
        int ctl = 0, follow = 0, procMode = 0;
        std::array<sk::Biquad, kBands> ana;
        std::array<BandFilter, kBands> filt;
        std::array<double, kBands> calmG {}, galeG {}, gs {}, gc {}, mb {}, eb {};
        std::array<std::array<double, kBands>, kBands> inv {};
        double e0 = 0.0, mWhole = 0.0, calmAt = -50.0, galeAt = -15.0, kM = 0.1, tilt = 0.0, cE = 0.001;
        double mix = 1.0; bool match = false;
        double pIn = 1.0e-9, pOutP = 1.0e-9, matchG = 1.0, cMatch = 0.0001, cPow = 0.0001;
        sk::Limiter limiter;
        sk::LoudMeter mIn, mOut;
        bool delta = false, spkOn = false, spkMono = false, dirtySpk = true; int spkKind = 0;
        std::array<std::array<sk::Biquad, 5>, 2> spk;
        double tOut = 1.0, outG = 1.0, cOut = 0.99;
        std::array<float, kNumParams> last {};
        bool dirty = true;
    };
}
