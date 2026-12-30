#pragma once

// Scour's pre-stage (0.4.0): De-clip, De-plosive and Wind, three time-domain modules (and De-bleed, 0.6.0) that run before the rest unless you drag them. Plain C++ (no JUCE).
// It is P samples late (about 3.2 ms: the longest repaired clip plus the look-ahead of the two detectors) and gives, for each channel, the
// repaired sound and each module's removed part (original minus repaired), all P late, so the engine can line them up with the others.
//   De-clip: a flat-topped run (|x| at the clip level, neighbours within a tiny step, 3 samples up to Longest Clip) is redrawn with a cubic
//     Hermite curve through the two samples either side, never lower than the flat top; Remove scales the overshoot (past 100 % it goes higher).
//   De-plosive: the low band (a 2nd-order Butterworth low-pass at Plosive Band for the detector; the band that is turned down is a Linkwitz-Riley 4th-order low band) of the early signal against its own slow baseline; when it jumps past
//     the threshold while the low band outweighs the 500 Hz to 2 kHz band, that band alone is turned down (1 ms in, 80 ms out) by gain^Remove.
//   Wind: the low band against the 300 Hz to 3 kHz band; where the low band is louder by more than the threshold, that band is turned down
//     (20 ms in, 250 ms out) until it is not, by gain^Remove. Both detectors sum the power of the channels of the pair, so a pair is
//     turned down together.
// A module that is off (or Remove 0) leaves the sound exactly as it came, P late.

#include "SkDsp.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace scr
{
    class PreStage
    {
    public:
        static int delayFor (double sr) { return (int) std::ceil (0.0032 * sr); }

        struct Set
        {
            bool clipOn = false, plOn = false, wnOn = false;
            double clipRemove = 1.0, plRemove = 1.0, wnRemove = 1.0;
            bool blOn = false; double blRemove = 1.0, blMaxDb = -6.0, blLenMs = 6.0, blSpeed = 0.5;
            double clipLevelDb = -24.0, clipRunMs = 1.0, plFreq = 160.0, plSens = 0.5, wnFreq = 160.0, wnSens = 0.5;   // sens 0 to 1
        };
        Set set;
        double clipsFound = 0.0;            // a counter the engine reads and clears
        double plRedDb = 0.0, wnRedDb = 0.0;   // what each is doing now (dB down, positive)

        void prepare (double sampleRate)
        {
            sr = sampleRate; P = delayFor (sr);
            M = 1; while (M < 4 * P + 64) M <<= 1;
            blMaxT = (int) std::ceil (0.020 * sr) + 2; blD0 = std::max (1, (int) std::lround (0.00025 * sr));
            for (int c = 0; c < 2; ++c) { rbO[c].assign ((size_t) M, 0.0); rbY[c].assign ((size_t) M, 0.0); blRing[c].assign ((size_t) M, 0.0); blH[c].assign ((size_t) blMaxT, 0.0); keepH[c].assign ((size_t) blMaxT, 0.0); blX[c].assign ((size_t) (blMaxT + blD0 + 8), 0.0); }
            pkDecay = std::exp (-1.0 / (0.5 * sr));
            cF = coef (0.003); cS = coef (1.2); cSInit = coef (0.1); cMid = coef (0.010); cAp = coef (0.001); cRp = coef (0.080);
            cAct = coef (0.010); cDw = coef (0.020); cAw = coef (0.020); cRw = coef (0.250);
            lastPlF = lastWnF = -1.0;
            reset();
        }
        void reset()
        {
            for (int c = 0; c < 2; ++c)
            {
                std::fill (rbO[c].begin(), rbO[c].end(), 0.0); std::fill (rbY[c].begin(), rbY[c].end(), 0.0); std::fill (blRing[c].begin(), blRing[c].end(), 0.0);
                std::fill (blH[c].begin(), blH[c].end(), 0.0); std::fill (blX[c].begin(), blX[c].end(), 0.0);
                pk[c] = 0.0; runLen[c] = 0; tooLong[c] = false; pendT[c] = -1;
                for (int k = 0; k < 2; ++k) { plX[c][k].reset(); wnX[c][k].reset(); for (int j = 0; j < 2; ++j) { lrL[j][c][k].reset(); lrH[j][c][k].reset(); } }
                for (int k = 0; k < 2; ++k) { midP[c][k].reset(); midW[c][k].reset(); }
            }
            act[0] = act[1] = 0.0; blPos = 0; t = 0; pFast = pBase = pMid = 0.0; pBaseWarm = 0; gP = gW = 1.0; wL = wM = 0.0; clipsFound = 0.0; plRedDb = wnRedDb = 0.0;
        }
        int delay() const { return P; }
        // 0.8.0: a new order empties the stage but not what De-bleed has learned of the leak, which moves to the stage De-bleed runs in now
        void flushAudio() { blH[0].swap (keepH[0]); blH[1].swap (keepH[1]); reset(); blH[0].swap (keepH[0]); blH[1].swap (keepH[1]); }
        void swapLeak (PreStage& o) { blH[0].swap (o.blH[0]); blH[1].swap (o.blH[1]); }

        // nch samples in (x), P late out: y repaired, rc / rp / rw the removed parts of De-clip, De-plosive and Wind
        // rem[0] De-clip, rem[1] De-plosive, rem[2] Wind, rem[3] De-bleed
        void push (const double* x, int nch, double* y, double (*rem)[2])
        {
            if (set.plFreq != lastPlF) { lastPlF = set.plFreq; for (int c = 0; c < 2; ++c) { plX[c][0].lowpass (sr, lastPlF, 0.7071); plX[c][1].bypass(); setLR (0, c, lastPlF); } }
            if (set.wnFreq != lastWnF) { lastWnF = set.wnFreq; for (int c = 0; c < 2; ++c) { wnX[c][0].lowpass (sr, lastWnF, 0.7071); wnX[c][1].bypass(); setLR (1, c, lastWnF); } }
            if (! midInit)
            {
                midInit = true;
                for (int c = 0; c < 2; ++c)
                {
                    midP[c][0].highpass (sr, 500.0, 0.7071); midP[c][1].lowpass (sr, 2000.0, 0.7071);
                    midW[c][0].highpass (sr, 300.0, 0.7071); midW[c][1].lowpass (sr, 3000.0, 0.7071);
                }
            }
            const int mask = M - 1;
            double lowP = 0.0, midPe = 0.0, lowW = 0.0, midWe = 0.0;
            for (int c = 0; c < nch; ++c)
            {
                const double xc = x[c];
                const size_t wi = (size_t) (t & mask);
                rbO[c][wi] = xc; rbY[c][wi] = xc;
                if (set.clipOn && set.clipRemove > 0.0) clipTrack (c, xc);
                else { runLen[c] = 0; pendT[c] = -1; tooLong[c] = false; }
                if (set.plOn) { const double l = plX[c][1].process (plX[c][0].process (xc)); lowP += l * l; const double m = midP[c][1].process (midP[c][0].process (xc)); midPe += m * m; }
                if (set.wnOn) { const double l = wnX[c][1].process (wnX[c][0].process (xc)); lowW += l * l; const double m = midW[c][1].process (midW[c][0].process (xc)); midWe += m * m; }
            }
            // the De-plosive detector
            if (set.plOn)
            {
                pFast += (lowP - pFast) * cF; pMid += (midPe - pMid) * cMid;
                const bool burst = pBaseWarm > 0 && pFast > pBase * 36.0;   // (6 x in amplitude)
                if (pBaseWarm < (int) (0.1 * sr)) { ++pBaseWarm; pBase += (pFast - pBase) * cSInit; }
                else if (! burst) pBase += (pFast - pBase) * cS;
                const double thr = std::pow (10.0, (12.0 - 10.0 * set.plSens) / 20.0);
                const double rho = std::sqrt (pFast / (pBase + 1.0e-12)), dom = std::sqrt (pFast / (pMid + 1.0e-12));
                double gT = 1.0;
                if (pBaseWarm >= (int) (0.1 * sr) && pFast > 1.0e-9 && rho > thr && dom > 0.7) gT = std::max (0.03, thr / rho);
                gP += (gT - gP) * (gT < gP ? cAp : cRp);
            }
            else { gP = 1.0; pFast = pBase = pMid = 0.0; pBaseWarm = 0; }
            // the Wind detector
            if (set.wnOn)
            {
                wL += (lowW - wL) * cDw; wM += (midWe - wM) * cDw;
                const double thr = std::pow (10.0, (6.0 - 12.0 * set.wnSens) / 20.0);
                const double w = std::sqrt (wL / (wM + 1.0e-12));
                const double gT = (wL > 1.0e-9 && w > thr) ? std::max (0.03, thr / w) : 1.0;
                gW += (gT - gW) * (gT < gW ? cAw : cRw);
            }
            else { gW = 1.0; wL = wM = 0.0; }
            // De-bleed: each channel of a pair predicts the other's leak (NLMS from 0.25 ms on); the leak is removed P late with the rest
            double bleedNow[2] = {};
            if (set.blOn && nch == 2) bleed (x[0], x[1], bleedNow);
            blRing[0][(size_t) (t & mask)] = bleedNow[0]; blRing[1][(size_t) (t & mask)] = bleedNow[1];
            // the delayed side
            const double fp = set.plOn ? 1.0 - std::pow (gP, std::max (0.0, set.plRemove)) : 0.0;
            const double fw = set.wnOn ? 1.0 - std::pow (gW, std::max (0.0, set.wnRemove)) : 0.0;
            plRedDb += ((fp > 0.0 ? -20.0 * std::log10 (std::max (1.0e-3, 1.0 - fp)) : 0.0) - plRedDb) * 0.002;
            wnRedDb += ((fw > 0.0 ? -20.0 * std::log10 (std::max (1.0e-3, 1.0 - fw)) : 0.0) - wnRedDb) * 0.002;
            for (int c = 0; c < nch; ++c)
            {
                const size_t ri = (size_t) ((t - P) & mask);
                const double orig = t >= P ? rbO[c][ri] : 0.0, u = t >= P ? rbY[c][ri] : 0.0;
                rem[0][c] = orig - u;
                const double bl = t >= P ? blRing[c][ri] * std::max (0.0, set.blRemove) : 0.0;
                rem[3][c] = bl;
                // each band module: a Linkwitz-Riley split (low + high is an all-pass of the sound, not the sound), so the low band can be turned
                // down without the phase of a plain subtraction amplifying it; the all-pass is faded in with the module (off: the sound itself)
                double v = u - bl, rm[2] = {};
                for (int k = 0; k < 2; ++k)
                {
                    const double f = k == 0 ? fp : fw, a = act[k];
                    const double low = lrL[k][c][1].process (lrL[k][c][0].process (v)), high = lrH[k][c][1].process (lrH[k][c][0].process (v));
                    if (a > 0.0) { rm[k] = a * f * low; v = (1.0 - a) * v + a * (low + high) - rm[k]; }
                }
                y[c] = v; rem[1][c] = rm[0]; rem[2][c] = rm[1];
            }
            for (int k = 0; k < 2; ++k) { const double tg = (k == 0 ? set.plOn : set.wnOn) ? 1.0 : 0.0; act[k] += (tg - act[k]) * cAct; if (std::abs (act[k] - tg) < 1.0e-6) act[k] = tg; }
            ++t;
        }

    private:
        double coef (double tau) const { return 1.0 - std::exp (-1.0 / (tau * sr)); }
        double at (int c, long long i) const { return rbO[c][(size_t) (i & (M - 1))]; }

        // run tracking for one channel's newest sample (index t)
        void clipTrack (int c, double x)
        {
            const double prev = at (c, t - 1);
            pk[c] = std::max (std::abs (x), pk[c] * pkDecay);
            const double thr = set.clipLevelDb > -23.95 ? std::pow (10.0, set.clipLevelDb / 20.0) * 0.995 : std::max (0.1, 0.99 * pk[c]);
            const double tol = std::max (1.0e-6, 0.0005 * thr);
            const int maxRun = std::max (3, std::min (P - 5, (int) std::lround (set.clipRunMs * 0.001 * sr)));
            // a fix waits one sample for the slope after the run
            if (pendT[c] == t) { fix (c, pendS[c], pendE[c]); pendT[c] = -1; }
            const bool flat = std::abs (x) >= thr && std::abs (prev) >= thr && (x > 0.0) == (prev > 0.0) && std::abs (x - prev) <= tol;
            if (runLen[c] > 0)
            {
                if (flat) { if (++runLen[c] > maxRun) { runLen[c] = 0; tooLong[c] = true; } }
                else
                {
                    if (runLen[c] >= 3) { pendS[c] = t - runLen[c]; pendE[c] = t - 1; pendT[c] = t + 1; }
                    runLen[c] = 0;
                }
            }
            else if (tooLong[c]) { if (! flat) tooLong[c] = false; }
            else if (flat) runLen[c] = 2;
        }

        // NLMS cross-talk cancellers on the raw pair: A's leak of B is predicted from B's past (delays blD0 to blD0 + T), and B's of A
        void bleed (double a, double b, double* out)
        {
            const int H = (int) blX[0].size();
            const int T = std::clamp ((int) std::lround (set.blLenMs * 0.001 * sr), 8, blMaxT);
            const double mu = 0.0003 * std::pow (40.0, set.blSpeed), maxG = std::pow (10.0, set.blMaxDb / 20.0);
            const double in[2] = { a, b };
            for (int c = 0; c < 2; ++c) blX[c][(size_t) blPos] = in[c];
            for (int c = 0; c < 2; ++c)
            {
                const double* ref = blX[1 - c].data();
                double* h = blH[c].data();
                double pred = 0.0, pw = 0.0;
                for (int k = 0; k < T; ++k) { int i = blPos - blD0 - k; if (i < 0) i += H; const double xr = ref[i]; pred += h[k] * xr; pw += xr * xr; }
                out[c] = pred;
                if (pw > 1.0e-7)   // (about -70 dBFS over the window: below it the reference is silence)
                {
                    const double g = mu * (in[c] - pred) / (pw + 1.0e-6);
                    double sum = 0.0;
                    for (int k = 0; k < T; ++k) { int i = blPos - blD0 - k; if (i < 0) i += H; h[k] += g * ref[i]; sum += std::abs (h[k]); }
                    if (sum > maxG) { const double s = maxG / sum; for (int k = 0; k < T; ++k) h[k] *= s; }
                }
            }
            if (++blPos >= H) blPos = 0;
        }
        void setLR (int k, int c, double f)
        {
            lrL[k][c][0].lowpass (sr, f, 0.7071); lrL[k][c][1].lowpass (sr, f, 0.7071);
            lrH[k][c][0].highpass (sr, f, 0.7071); lrH[k][c][1].highpass (sr, f, 0.7071);
        }
        void fix (int c, long long s, long long e)
        {
            const int len = (int) (e - s + 1);
            if (s < 2 || len < 3) return;
            const double a = at (c, s - 1), da = a - at (c, s - 2), b = at (c, e + 1), db = at (c, e + 2) - b;
            const double L = (double) (len + 1), r = set.clipRemove;
            for (int k = 1; k <= len; ++k)
            {
                const double u = (double) k / L, u2 = u * u, u3 = u2 * u;
                double y = (2.0 * u3 - 3.0 * u2 + 1.0) * a + (u3 - 2.0 * u2 + u) * L * da + (-2.0 * u3 + 3.0 * u2) * b + (u3 - u2) * L * db;
                const double v = at (c, s + k - 1), sg = v >= 0.0 ? 1.0 : -1.0;
                y = sg * std::max (std::abs (y), std::abs (v));
                double out = v + r * (y - v);
                out = std::clamp (out, -2.0, 2.0);
                if (sg * out < std::abs (v)) out = v;
                rbY[c][(size_t) ((s + k - 1) & (M - 1))] = out;
            }
            clipsFound += 1.0;
        }

        double sr = 48000.0; int P = 154, M = 1024; long long t = 0;
        std::vector<double> rbO[2], rbY[2];
        double pk[2] = {}, pkDecay = 0.9999;
        int runLen[2] = {}; bool tooLong[2] = {}; long long pendT[2] = { -1, -1 }, pendS[2] = {}, pendE[2] = {};
        sk::Biquad plX[2][2], wnX[2][2], midP[2][2], midW[2][2], lrL[2][2][2], lrH[2][2][2];
        double act[2] = {}, cAct = 0.01;
        // De-bleed
        std::vector<double> blRing[2], blH[2], blX[2], keepH[2];
        int blMaxT = 970, blD0 = 12, blPos = 0;
        bool midInit = false;
        double lastPlF = -1.0, lastWnF = -1.0;
        double pFast = 0.0, pBase = 0.0, pMid = 0.0, gP = 1.0, wL = 0.0, wM = 0.0, gW = 1.0;
        int pBaseWarm = 0;
        double cF = 0.01, cS = 0.001, cSInit = 0.01, cMid = 0.01, cAp = 0.1, cRp = 0.001, cDw = 0.01, cAw = 0.01, cRw = 0.001;
    };
}
