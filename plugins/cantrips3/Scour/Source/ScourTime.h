#pragma once

// Scour's time stage (plain C++): De-click and De-crackle (a predictive model), and the hum notches. One of each per channel.
//
// Clicks: a 16th-order linear predictor (autocorrelation and Levinson-Durbin on the last 21 ms, every 256 samples) predicts each new
// sample; the residual is what it could not predict, scaled by a robust running level (big residuals are clipped before they enter it).
// A residual over the click threshold (or over the crackle threshold, for events under 0.3 ms) opens a region; it closes 8 samples after
// the last residual over half the threshold. A closed region is drawn again from both sides: the predictor run forwards from before it and
// backwards from after it, crossfaded with a raised cosine. A region longer than Click Width is left alone, or (Remove past 200 %) cut
// to Click Width. Everything is read out LT samples late, so every region is repaired before it is heard; the removed part (the original
// minus the repair) comes out with it, marked click or crackle.
// Hum: a notch on each harmonic of the mains (each stage takes away its 0 dB band-pass), in series: a comb of notches. Past 100 % they widen.

#include "SkDsp.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace scr
{
    class Clicks
    {
    public:
        static constexpr int kP = 16;

        void prepare (double sr, int lookahead)
        {
            LT = lookahead;
            win = sr > 50000.0 ? 2048 : 1024;
            n = 1; while (n < LT + win + 4 * kP + 64) n <<= 1;
            xr.assign ((size_t) n, 0.0); orig.assign ((size_t) n, 0.0); cg.assign ((size_t) n, 0.0); tp.assign ((size_t) n, 0);
            fw.assign ((size_t) LT, 0.0); bw.assign ((size_t) LT, 0.0);
            wnd.assign ((size_t) win, 0.0);
            for (int i = 0; i < win; ++i) wnd[(size_t) i] = 0.5 - 0.5 * std::cos (6.283185307179586 * (i + 0.5) / win);
            cSig = 1.0 - std::exp (-1.0 / (0.02 * sr));
            reset();
        }
        void reset()
        {
            std::fill (xr.begin(), xr.end(), 0.0); std::fill (orig.begin(), orig.end(), 0.0); std::fill (cg.begin(), cg.end(), 0.0); std::fill (tp.begin(), tp.end(), (unsigned char) 0);
            for (auto& c : coef) c = 0.0;
            w = -1; sig2 = 1.0e-8; inReg = false; pend = 0; lpcCnt = 0; holdUntil = -1; clicks = crackles = 0;
        }
        int maxRegion() const { return std::max (4, LT - 2 * kP - 16); }

        // x: the next input sample. tc, tk: the click and crackle thresholds (in units of the residual's level; 0 = off).
        // maxClick, maxCrackle: the longest regions in samples. clampLong: cut long click regions to maxClick instead of leaving them.
        // Out: the repaired sample LT behind, and what was removed from it as click and as crackle.
        void push (double x, double tc, double tk, int maxClick, int maxCrackle, bool clampLong, double& y, double& rClick, double& rCrackle)
        {
            ++w;
            const int m = n - 1;
            xr[(size_t) (w & m)] = x; orig[(size_t) (w & m)] = x; cg[(size_t) (w & m)] = x; tp[(size_t) (w & m)] = 0;
            const bool on = tc > 0.0 || tk > 0.0;
            if (on)
            {
                if (++lpcCnt >= 256) { lpcCnt = 0; if (w > win) fitPredictor(); }
                // the prediction runs on the clean guess: inside an open region the predicted samples stand in for the suspect ones, so
                // an impulse does not echo through the next 16 residuals
                double pr = 0.0;
                for (int k = 1; k <= kP; ++k) pr += coef[k] * cg[(size_t) ((w - k) & m)];
                const double e = x - pr, e2 = e * e, lim = 9.0 * sig2;
                sig2 += ((e2 < lim ? e2 : lim) - sig2) * cSig * (e2 < lim ? 1.0 : 0.25);
                sig2 = std::max (sig2, 1.0e-14);
                const double s = std::abs (e) / std::sqrt (sig2);
                lastScore = s;
                const bool loud = std::abs (e) > 1.0e-4;                                    // never on a residual under -80 dBFS
                const double tA = std::min (tc > 0.0 ? tc : 1.0e9, tk > 0.0 ? tk : 1.0e9);
                maxClk = std::min (maxClick, maxRegion()); maxCrk = std::min (maxCrackle, maxRegion());
                if (! inReg && w > holdUntil && loud && s > tA)
                {
                    inReg = true; rs = w - 3; last = w; type = (tc > 0.0 && s > tc) ? 1 : 2;
                    cg[(size_t) (w & m)] = pr;
                }
                else if (inReg)
                {
                    const double tUse = type == 1 ? tc : tk;
                    if (loud && s > 0.5 * tUse) last = w;
                    if (loud && s > tUse) cg[(size_t) (w & m)] = pr;              // only a sample over the full threshold is replaced in the guess
                    if (tc > 0.0 && loud && s > tc) type = 1;
                    const int lim2 = type == 1 ? maxClk : maxCrk;
                    if (w - rs + 1 > lim2 + 8)
                    {
                        // too long for what it is: a crackle that goes on is not one; a click is cut (clampLong) or left alone
                        if (type == 1 && clampLong) close (rs + maxClk - 1);
                        else { inReg = false; holdUntil = w + lim2; for (long long j = rs; j <= w; ++j) cg[(size_t) (j & m)] = orig[(size_t) (j & m)]; }
                    }
                    else if (w - last > 8) close (last + 3);
                }
            }
            else inReg = false;
            // repair the regions that have the samples after them
            int k = 0;
            for (int i = 0; i < pend; ++i)
            {
                if (w >= reg[i].e + kP + 1) repair (reg[i]);
                else reg[k++] = reg[i];
            }
            pend = k;
            // read out LT samples late
            const long long ro = w - LT;
            if (ro < 0) { y = rClick = rCrackle = 0.0; return; }
            const size_t ri = (size_t) (ro & m);
            y = xr[ri];
            const double d = orig[ri] - xr[ri];
            rClick = tp[ri] == 1 ? d : 0.0; rCrackle = tp[ri] == 2 ? d : 0.0;
        }

        int clicks = 0, crackles = 0;   // repaired so far (the engine reads and clears them)
        double lastScore = 0.0;         // the newest residual over its level (for tests)
        bool open() const { return inReg; }

    private:
        struct Region { long long s, e; int type; };

        void close (long long e)
        {
            inReg = false;
            if (e < rs) return;
            if (pend < 8) reg[pend++] = { rs, e, type };
            holdUntil = e;
        }

        void repair (const Region& r)
        {
            const int m = n - 1;
            const int L = (int) (r.e - r.s + 1);
            if (L <= 0 || L > maxRegion()) return;
            if (r.s < w - LT) return;                                          // too late: part of it is already out
            if (r.s - kP < w - (n - 1)) return;
            auto at = [&] (long long j) { return xr[(size_t) (j & m)]; };
            // forwards from before the region
            for (int i = 0; i < L; ++i)
            {
                double p = 0.0;
                for (int k = 1; k <= kP; ++k) { const long long j = r.s + i - k; p += coef[k] * (j < r.s ? at (j) : fw[(size_t) (j - r.s)]); }
                fw[(size_t) i] = p;
            }
            // backwards from after it (a stationary predictor runs the same backwards)
            for (int i = L - 1; i >= 0; --i)
            {
                double p = 0.0;
                for (int k = 1; k <= kP; ++k) { const long long j = r.s + i + k; p += coef[k] * (j > r.e ? at (j) : bw[(size_t) (j - r.s)]); }
                bw[(size_t) i] = p;
            }
            for (int i = 0; i < L; ++i)
            {
                const double a = 0.5 - 0.5 * std::cos (3.141592653589793 * (i + 1) / (L + 1));
                double v = fw[(size_t) i] * (1.0 - a) + bw[(size_t) i] * a;
                if (! std::isfinite (v)) v = 0.0;
                xr[(size_t) ((r.s + i) & m)] = v; cg[(size_t) ((r.s + i) & m)] = v; tp[(size_t) ((r.s + i) & m)] = (unsigned char) r.type;
            }
            if (r.type == 1) ++clicks; else ++crackles;
        }

        void fitPredictor()
        {
            const int m = n - 1;
            double R[kP + 1] = {};
            const long long st = w - win + 1;
            for (int i = 0; i < win; ++i)
            {
                const double a = xr[(size_t) ((st + i) & m)] * wnd[(size_t) i];
                buf[i & 4095] = a;
            }
            for (int k = 0; k <= kP; ++k)
            {
                double s = 0.0;
                for (int i = k; i < win; ++i) s += buf[i] * buf[i - k];
                R[k] = s;
            }
            if (R[0] < 1.0e-12) { for (auto& c : coef) c = 0.0; return; }
            R[0] *= 1.0001;                                                      // a little white noise: a steady filter
            for (int k = 1; k <= kP; ++k) R[k] *= std::exp (-0.5 * std::pow (0.01 * k, 2.0));   // lag window
            double a[kP + 1] = { 1.0 }, tmp[kP + 1];
            double err = R[0];
            for (int i = 1; i <= kP; ++i)
            {
                double acc = R[i];
                for (int j = 1; j < i; ++j) acc += a[j] * R[i - j];
                const double kk = -acc / err;
                for (int j = 0; j <= i; ++j) tmp[j] = a[j];
                for (int j = 1; j < i; ++j) a[j] = tmp[j] + kk * tmp[i - j];
                a[i] = kk;
                err *= (1.0 - kk * kk);
                if (err <= 0.0) break;
            }
            for (int k = 1; k <= kP; ++k) coef[k] = -a[k];
        }

        int LT = 1024, win = 1024, n = 4096;
        std::vector<double> xr, orig, cg, fw, bw, wnd;
        std::vector<unsigned char> tp;
        double buf[4096] = {};
        double coef[kP + 1] = {};
        long long w = -1, rs = 0, last = 0, holdUntil = -1;
        double sig2 = 1.0e-8, cSig = 0.001;
        bool inReg = false; int type = 1, lpcCnt = 0, maxClk = 96, maxCrk = 14;
        Region reg[8]; int pend = 0;
    };

    //==========================================================================
    class Hum
    {
    public:
        static constexpr int kMax = 40;
        void prepare (double sampleRate) { sr = sampleRate; cG = 1.0 - std::exp (-1.0 / (0.02 * sr)); reset(); }
        void reset() { for (auto& b : bp) b.reset(); g = gT; }
        // f0: the mains, harmonics: how many, bw: notch width in Hz, r: Remove (1 = 100 %)
        void set (double f0, int harmonics, double bw, double r)
        {
            const double wide = bw * std::pow (std::max (1.0, r), 1.5);
            gT = std::min (1.0, std::max (0.0, r));
            if (f0 == lastF && harmonics == lastH && wide == lastW) return;
            lastF = f0; lastH = harmonics; lastW = wide;
            nh = 0;
            for (int h = 1; h <= std::min (kMax, harmonics); ++h)
            {
                const double f = f0 * h;
                if (f > sr * 0.45) break;
                bp[nh].bandpass (sr, f, std::max (0.5, f / std::max (0.1, wide)));
                ++nh;
            }
        }
        inline double process (double x, double& removed)
        {
            g += (gT - g) * cG;
            if (g < 1.0e-6 && gT == 0.0) { removed = 0.0; return x; }
            // notches in series: each stage takes its band-pass away (1 - band-pass is a notch), so every harmonic is a true null
            double y = x;
            for (int i = 0; i < nh; ++i) y -= g * bp[i].process (y);
            removed = x - y;
            return y;
        }
        int harmonics() const { return nh; }
        bool active() const { return nh > 0 && (g > 1.0e-6 || gT > 0.0); }

    private:
        double sr = 48000.0, g = 0.0, gT = 0.0, cG = 0.001, lastF = -1.0, lastW = -1.0;
        int lastH = -1, nh = 0;
        sk::Biquad bp[kMax];
    };

    // Listens for 50 or 60 Hz hum (three harmonics of each, two seconds of energy) on one channel.
    class MainsGuess
    {
    public:
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            for (int h = 0; h < 3; ++h) { f50[h].bandpass (sr, 50.0 * (h + 1), 12.0); f60[h].bandpass (sr, 60.0 * (h + 1), 12.0); }
            c = 1.0 - std::exp (-1.0 / (2.0 * sr));
            reset();
        }
        void reset() { for (auto& f : f50) f.reset(); for (auto& f : f60) f.reset(); e50 = e60 = 0.0; is60 = false; cnt = 0; }
        inline void push (double x)
        {
            double a = 0.0, b = 0.0;
            for (int h = 0; h < 3; ++h) { const double u = f50[h].process (x), v = f60[h].process (x); a += u * u; b += v * v; }
            e50 += (a - e50) * c; e60 += (b - e60) * c;
            if (++cnt >= 4096) { cnt = 0; if (is60 && e50 > 1.5 * e60) is60 = false; else if (! is60 && e60 > 1.5 * e50) is60 = true; }
        }
        bool sixty() const { return is60; }

    private:
        double sr = 48000.0, c = 0.0001, e50 = 0.0, e60 = 0.0;
        bool is60 = false; int cnt = 0;
        sk::Biquad f50[3], f60[3];
    };
}
