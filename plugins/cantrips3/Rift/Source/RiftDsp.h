#pragma once

// Rift engine (plain C++, no JUCE).
//
//   in -> M = (L+R)/2, S = (L-R)/2
//   M and S are each split into eight bands by Linkwitz-Riley (24 dB/oct) crossovers; M's bands are added back as they are, S's bands are
//   scaled by their own Width. Both go through the same filters, so left and right stay exactly in step. With every Width at 100 % and
//   Conjure off the engine fades to the plain input (a 30 ms crossfade), so a flat curve is the input exactly.
//   Anchor: the more the sound is centred right now (M against S, over 30 ms), the less the curve moves it.
//   Conjure: for a mono input only, a decorrelated copy of M (a slow seeded drifting delay, four all-passes, nothing under 250 Hz)
//            is added to S. L+R is still 2M, so the mono sum does not change.
//   Ward:    holds S back when the mono fold-down (M against M+S, in power) would lose more than the Ward Limit, never below the
//            width the sound arrived with.
//   out L = M+S, R = M-S, Output, then a look-ahead limiter at the Ceiling (1.5 ms latency).
//
// View: a phase scope (192 recent points), correlation, the fold-down loss, the Ward's gain, the Conjure gate, the width now per band.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "RiftParams.h"
#include <array>
#include <cmath>
#include <vector>

namespace rft
{
    constexpr int kScope = 192;

    // Eight bands from one signal, built from the top down: at each crossover (a Linkwitz-Riley split, 24 dB/oct) the highs are a band and
    // the lows go on to the next split. A band that did not go through the lower crossovers gets their all-passes instead, so the bands
    // add back to a signal with exactly the input's level at every frequency (an all-pass of the input).
    struct Split
    {
        std::array<sk::Biquad, 2 * (kBands - 1)> lp, hp;         // two per crossover (LR4)
        sk::Biquad comp[kBands][kBands - 1];                     // comp[band][j]: all-pass of crossover j on that band's path (j < band - 1)

        static void allpass (sk::Biquad& b, double sr, double f)
        {
            const double w0 = sk::twoPi * sk::clampd (f, 10.0, sr * 0.47) / sr, al = std::sin (w0) / (2.0 * 0.7071067811865476), cs = std::cos (w0);
            const double a0 = 1.0 + al;
            b.b0 = (1.0 - al) / a0; b.b1 = -2.0 * cs / a0; b.b2 = (1.0 + al) / a0; b.a1 = -2.0 * cs / a0; b.a2 = (1.0 - al) / a0;
        }
        void prepare (double sr)
        {
            for (int j = 0; j < kBands - 1; ++j)
                for (int t = 0; t < 2; ++t) { lp[(size_t) (2 * j + t)].lowpass (sr, kCross[j]); hp[(size_t) (2 * j + t)].highpass (sr, kCross[j]); }
            for (int k = 0; k < kBands; ++k) for (int j = 0; j < kBands - 1; ++j) allpass (comp[k][j], sr, kCross[j]);
        }
        void reset()
        {
            for (auto& b : lp) b.reset(); for (auto& b : hp) b.reset();
            for (auto& r : comp) for (auto& b : r) b.reset();
        }
        inline void process (double x, double* band)
        {
            double y = x;
            for (int j = kBands - 2; j >= 0; --j)
            {
                double hi = hp[(size_t) (2 * j)].process (y); hi = hp[(size_t) (2 * j + 1)].process (hi);
                double lo = lp[(size_t) (2 * j)].process (y); lo = lp[(size_t) (2 * j + 1)].process (lo);
                for (int c = 0; c < j; ++c) hi = comp[j + 1][c].process (hi);
                band[j + 1] = hi;
                y = lo;
            }
            band[0] = y;
        }
    };

    class Dsp
    {
    public:
        struct View
        {
            std::array<float, kScope> sl {}, sr {};     // recent output samples (left, right)
            std::array<float, kBands> widthNow {};      // the width each band has now (1 = as it is), anchor included
            float corr = 1.0f;                          // output correlation, -1..1
            float foldLossDb = 0.0f;                    // what the mono fold-down loses against the stereo power (0 = nothing)
            float wardGain = 1.0f;                      // 1 = the Ward is holding nothing back
            float conjure = 0.0f;                       // 0..1: how much Conjure is working (needs a mono input)
            float centre = 0.0f;                        // 0..1: how centred the sound is
            float matchGain = 1.0f;                     // the level Match Level is applying (1 = none)
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            splitM.prepare (sr); splitS.prepare (sr); splitC.prepare (sr);
            hp.highpass (sr, 250.0);
            hp2.highpass (sr, 250.0);
            cE = sk::timeCoef (0.030, sr);
            cG = sk::timeCoef (0.020, sr);
            cAtt = sk::timeCoef (0.005, sr);
            cRel = sk::timeCoef (0.200, sr);
            cCorr = sk::timeCoef (0.100, sr);
            cC = sk::timeCoef (0.050, sr);
            cM = sk::timeCoef (0.150, sr);
            dly.assign (4096, 0.0);
            limiter.prepare (sr);
            reset();
        }

        void reset()
        {
            splitM.reset(); splitS.reset(); splitC.reset();
            hp.reset(); hp2.reset();
            for (auto& g : gain) g = 0.0;
            act = 0.0;
            std::fill (dly.begin(), dly.end(), 0.0);
            dpos = 0; lfo = 0.37;
            for (auto& a : ap) a = {};
            eM = eS = eSo = 0.0; gW = 1.0; gate = 0.0; gateS = 0.0; cen = 0.0; eIn = eOut = 0.0; mG = 1.0;
            sLL = sRR = sLR = 0.0; foldDb = 0.0;
            ring.fill ({}); rpos = 0;
            limiter.reset();
        }

        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return limiter.latency(); }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}
        void command (int) {}

        void setParams (const float* v)
        {
            const double span = v[pSpan] * 0.01;
            for (int k = 0; k < kBands; ++k) dev[(size_t) k] = (v[pW0 + k] * 0.01 - 1.0) * span;
            anchor = v[pAnchor] * 0.01;
            conj = v[pConjure] * 0.01;
            double mx = 0.0; for (int k = 0; k < kBands; ++k) mx = std::max (mx, std::abs (dev[(size_t) k]));
            flat = mx < 1.0e-4;
            wardOn = v[pWard] > 0.5f;
            wardK = std::pow (10.0, v[pWardDb] / 10.0) - 1.0;
            outG = sk::dbToLin (v[pOutput]);
            monoCheck = v[pMono] > 0.5f;
            matchOn = v[pMatch] > 0.5f;
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
        }

        inline void process (double inL, double inR, double* out)
        {
            const double M = 0.5 * (inL + inR), S = 0.5 * (inL - inR);

            // how centred and how mono the sound is (30 ms)
            eM += (1.0 - cE) * (M * M - eM);
            eS += (1.0 - cE) * (S * S - eS);
            const double tot = eM + eS;
            const double c = tot > 1.0e-10 ? eM / tot : 0.0;
            cen += (1.0 - cC) * (c - cen);

            // the curve: M and S in eight bands each; S's bands are scaled
            double bm[kBands], bs[kBands];
            splitM.process (M, bm); splitS.process (S, bs);
            const double f = 1.0 - anchor * cen * cen;
            double mCore = 0.0, sCore = 0.0;
            for (int k = 0; k < kBands; ++k)
            {
                const double tg = dev[(size_t) k] * f;
                gain[(size_t) k] += (1.0 - cG) * (tg - gain[(size_t) k]);
                mCore += bm[k]; sCore += (1.0 + gain[(size_t) k]) * bs[k];
            }
            // a flat curve is the input itself: fade the filtered path out when nothing is asked of it
            act += (1.0 - cG) * (flat ? -act : 1.0 - act);
            const double Mo = M + act * (mCore - M);
            double sOut = S + act * (sCore - S);

            // Conjure: only for a really mono sound
            const double gt = std::min (1.0, std::max (0.0, (c - 0.75) / 0.22));
            gate += (1.0 - cC) * (gt - gate);
            gateS += (1.0 - cC) * (std::min (1.0, std::max (0.0, (c - 0.97) / 0.025)) - gateS);   // (1.2.0: only a sound that is mono to within a fraction of a dB)
            {
                dly[(size_t) dpos] = M;
                lfo += 0.17 / sr; if (lfo >= 1.0) lfo -= 1.0;
                const double d = (0.9 + 0.25 * std::sin (6.283185307179586 * lfo)) * 0.001 * sr;
                double rp = (double) dpos - d; if (rp < 0.0) rp += (double) dly.size();
                const size_t i0 = (size_t) rp, i1 = (i0 + 1) % dly.size();
                const double fr = rp - (double) i0;
                double x = dly[i0] + fr * (dly[i1] - dly[i0]);
                dpos = (dpos + 1) % (int) dly.size();
                static constexpr double a[4] = { 0.55, -0.62, 0.71, -0.48 };
                for (int s = 0; s < 4; ++s)
                {
                    const double y = -a[s] * x + ap[(size_t) s].x1 + a[s] * ap[(size_t) s].y1;
                    ap[(size_t) s].x1 = x; ap[(size_t) s].y1 = y; x = y;
                }
                x = hp2.process (hp.process (x));
                sOut += x * conj * gate * 0.7;
                // 1.2.0: the width curve works on a mono source too. A mono sound has no sides to widen, so the decorrelated copy is split
                // into the same eight bands and every band the curve makes wider than 1 gets that much of it as sides (the mono sum stays as it was)
                double xb[kBands]; splitC.process (x, xb);
                double syn = 0.0; for (int k = 0; k < kBands; ++k) syn += std::max (0.0, gain[(size_t) k]) * xb[k];
                sOut += syn * gateS * 0.7;
            }

            // the Ward: the mono fold-down (M against M+S) may lose wardDb at most, and never less than the sound arrived with
            eSo += (1.0 - cE) * (sOut * sOut - eSo);
            double gT = 1.0;
            if (wardOn && eSo > 1.0e-14)
            {
                const double kIn = eS / (eM + 1.0e-14);
                const double K = (1.0 + kIn) * (1.0 + wardK) - 1.0;   // the fold-down may lose wardDb more than the input already did
                gT = std::min (1.0, std::sqrt (K * eM / eSo));
            }
            gW += (1.0 - (gT < gW ? cAtt : cRel)) * (gT - gW);
            const double sFin = sOut * gW;

            eIn += (1.0 - cM) * (M * M + S * S - eIn);
            eOut += (1.0 - cM) * (Mo * Mo + sFin * sFin - eOut);
            const double gM = (matchOn && eOut > 1.0e-12 && eIn > 1.0e-12) ? std::min (1.4, std::max (0.5, std::sqrt (eIn / eOut))) : 1.0;
            mG += (1.0 - cG) * (gM - mG);
            const double l = (Mo + sFin) * outG * mG, r = (Mo - sFin) * outG * mG;
            const double lMono = Mo * outG * mG;
            double io[2] = { monoCheck ? lMono : l, monoCheck ? lMono : r };
            limiter.process (io, 2);
            out[0] = io[0]; out[1] = io[1];
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;

            // meters
            sLL += (1.0 - cCorr) * (io[0] * io[0] - sLL);
            sRR += (1.0 - cCorr) * (io[1] * io[1] - sRR);
            sLR += (1.0 - cCorr) * (io[0] * io[1] - sLR);
            const double eSf = eSo * gW * gW;
            foldDb += (1.0 - cCorr) * (10.0 * std::log10 ((eM + 1.0e-14) / (eM + eSf + 1.0e-14)) - foldDb);
            ring[(size_t) rpos] = { (float) io[0], (float) io[1] };
            rpos = (rpos + 1) & (kRing - 1);
        }

        void fillView (View& vw) const
        {
            for (int i = 0; i < kScope; ++i)
            {
                const auto& p = ring[(size_t) ((rpos - 2 * (kScope - i)) & (kRing - 1))];
                vw.sl[(size_t) i] = p.l; vw.sr[(size_t) i] = p.r;
            }
            for (int k = 0; k < kBands; ++k) vw.widthNow[(size_t) k] = (float) (1.0 + gain[(size_t) k]);
            const double d = sLL * sRR;
            vw.corr = d > 1.0e-14 ? (float) std::max (-1.0, std::min (1.0, sLR / std::sqrt (d))) : 1.0f;
            vw.foldLossDb = (float) std::min (0.0, foldDb);
            vw.wardGain = (float) gW;
            vw.conjure = (float) (conj * gate);
            vw.centre = (float) cen;
            vw.matchGain = (float) mG;
        }

    private:
        static constexpr int kRing = 1024;
        struct Pt { float l = 0, r = 0; };
        struct AP { double x1 = 0, y1 = 0; };

        double sr = 48000.0;
        Split splitM, splitS, splitC;
        sk::Biquad hp, hp2;
        bool flat = true, monoCheck = false, matchOn = true;
        double eIn = 0, eOut = 0, mG = 1.0, cM = 0;
        double act = 0.0;
        std::array<double, kBands> dev {}, gain {};
        std::array<AP, 4> ap {};
        std::vector<double> dly;
        int dpos = 0;
        double lfo = 0.37;
        double anchor = 0, conj = 0, wardK = 1.0, outG = 1.0;
        bool wardOn = true;
        double cE = 0, cG = 0, cAtt = 0, cRel = 0, cCorr = 0, cC = 0;
        double eM = 0, eS = 0, eSo = 0, gW = 1.0, gate = 0, gateS = 0, cen = 0;
        double sLL = 0, sRR = 0, sLR = 0, foldDb = 0;
        std::array<Pt, kRing> ring {};
        int rpos = 0;
        sk::Limiter limiter;
    };
}
