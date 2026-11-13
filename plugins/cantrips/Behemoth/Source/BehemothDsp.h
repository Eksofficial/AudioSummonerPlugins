#pragma once

// Behemoth DSP: weight for any sound, made from the sound itself.
//
//   Nothing here is an oscillator or a sampler. The sound's own low band
//   (everything under Range, tuned in real time to sit just above its pitch)
//   is turned into an analytic signal (a Hilbert pair), which gives its
//   amplitude A and its phase theta at every sample. The new notes are that
//   same signal with the phase multiplied:
//
//        octave up       A * cos(2 theta)         (and 3 theta for Bite)
//        octave down     A * cos(theta / 2)       (half-angle, sign-tracked)
//        two down        A * cos(theta / 4)
//
//   so they always follow the pitch, the volume and the shape of what comes
//   in (a boom that falls in pitch, a voice with vibrato, a kick that decays),
//   with no pitch detector to lose its lock and no octave dividers to click.
//   The pitch estimate only sets the low-pass that isolates the fundamental
//   (and the scale of the quadrature), so a wrong estimate costs a little
//   purity, never the pitch.
//
//   Level Lock - the added notes are limited so that dry + added never goes
//   above the recent peak of the dry sound: weight without loudness. Only the
//   added notes are turned down, never your own sound.
//
// The analysis runs at about 12 kHz; the result is interpolated back.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkDelta.h"
#include "BehemothParams.h"
#include <array>
#include <cmath>
#include <vector>

namespace bhm
{
    //==========================================================================
    // 4th-order Butterworth low-pass from two TPT state-variable stages. Safe to
    // retune every sample (a direct-form biquad glitches when modulated).
    struct Lp4
    {
        double ic1[2] = { 0, 0 }, ic2[2] = { 0, 0 };

        void reset() { ic1[0] = ic1[1] = ic2[0] = ic2[1] = 0.0; }

        // g = tan (pi * fc / fs)
        inline double process (double x, double g)
        {
            static constexpr double k[2] = { 1.8477590650, 0.7653668647 };   // 1 / Q
            for (int s = 0; s < 2; ++s)
            {
                const double a1 = 1.0 / (1.0 + g * (g + k[s])), a2 = g * a1, a3 = g * a2;
                const double v3 = x - ic2[s];
                const double v1 = a1 * ic1[s] + a2 * v3;
                const double v2 = ic2[s] + a2 * ic1[s] + a3 * v3;
                ic1[s] = 2.0 * v1 - ic1[s];
                ic2[s] = 2.0 * v2 - ic2[s];
                if (std::abs (ic1[s]) < 1.0e-30) ic1[s] = 0.0;
                if (std::abs (ic2[s]) < 1.0e-30) ic2[s] = 0.0;
                x = v2;
            }
            return x;
        }
    };

    //==========================================================================
    // IIR Hilbert pair (Niemitalo's 8-pole design): two chains of second-order
    // all-passes whose outputs are 90 degrees apart (+-0.7 deg) from about
    // 0.1% to 99.9% of Nyquist when branch I is delayed one sample.
    // Returns the analytic signal re + j im (re = x delayed, im = its Hilbert transform).
    struct Hilbert
    {
        void reset() { for (auto& s : st) s = {}; prevI = 0.0; }

        inline void process (double x, double& re, double& im)
        {
            double a = x, b = x;
            for (int k = 0; k < 4; ++k)
            {
                a = st[(size_t) k].run (a, kA[k]);
                b = st[(size_t) (4 + k)].run (b, kB[k]);
            }
            re = prevI;
            prevI = a;
            im = -b;   // sign so that positive frequencies turn counter-clockwise
        }

    private:
        struct Ap
        {
            double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
            inline double run (double x, double c2)
            {
                const double y = c2 * (x + y2) - x2;
                x2 = x1; x1 = x; y2 = y1; y1 = y;
                if (std::abs (y1) < 1.0e-30) y1 = 0.0;
                return y;
            }
        };
        static constexpr double kA[4] = { 0.6923878 * 0.6923878, 0.9360654322959 * 0.9360654322959,
                                          0.9882295226860 * 0.9882295226860, 0.9987488452737 * 0.9987488452737 };
        static constexpr double kB[4] = { 0.4021921162426 * 0.4021921162426, 0.8561710882420 * 0.8561710882420,
                                          0.9722909545651 * 0.9722909545651, 0.9952884791278 * 0.9952884791278 };
        std::array<Ap, 8> st {};
        double prevI = 0.0;
    };

    //==========================================================================
    // Half-angle of a unit phasor, continuous through the wrap: gives e^{i theta/2}
    // (or its negative, which it tracks so the result never jumps).
    struct HalfAngle
    {
        double hx = 1.0, hy = 0.0, px = 1.0, py = 0.0, s = 1.0;
        void reset() { hx = 1.0; hy = 0.0; px = 1.0; py = 0.0; s = 1.0; }

        inline void process (double ux, double uy, double& wx, double& wy)
        {
            const double tx = 1.0 + ux, ty = uy;
            const double tm = std::sqrt (tx * tx + ty * ty);
            if (tm > 1.0e-7) { hx = tx / tm; hy = ty / tm; }   // (at exactly theta = pi keep the last direction)
            wx = s * hx; wy = s * hy;
            if (wx * px + wy * py < 0.0) { s = -s; wx = -wx; wy = -wy; }
            px = wx; py = wy;
        }
    };

    //==========================================================================
    // Saturation scaled to the note's own level, so it changes the shape and not the
    // loudness. One per note: saturating the sum would make intermodulation between them.
    struct NoteSat
    {
        double env = 1.0e-4;
        void reset() { env = 1.0e-4; }
        inline double process (double x, double amount, double atk, double dec)
        {
            const double ax = std::abs (x);
            env = ax > env ? atk * env + (1.0 - atk) * ax : dec * env + (1.0 - dec) * ax;
            if (amount <= 1.0e-3) return x;
            const double e = std::max (env, 1.0e-6);
            const double sat = e * std::tanh (4.0 * x / e) * (1.0 / std::tanh (4.0));
            return x + amount * (sat - x);
        }
    };

    //==========================================================================
    // The slam stage (1.9), after Matterize: three-band squash, punch, crunch and a push into the ceiling.
    // Amounts are smoothed; with every amount at 0 the stage is skipped and the signal is untouched.
    struct Matter
    {
        double sr = 48000.0, aLo = 0.0, aHi = 0.0, atk = 0.0, relLow = 0.0, relMid = 0.0, relHi = 0.0, dcA = 0.0;
        double lo[2] {}, mLP[2] {}, eLow = 0, eMid = 0, eHigh = 0, gLow = 1, gMid = 1, gHigh = 1, fast = 0, slow = 0, dcX[2] {}, dcY[2] {};
        double sq = 0, pn = 0, cr = 0, sl = 0, tsq = 0, tpn = 0, tcr = 0, tsl = 0;
        bool active = false;

        void prepare (double rate)
        {
            sr = rate;
            aLo = 1.0 - std::exp (-sk::twoPi * 140.0 / sr);
            aHi = 1.0 - std::exp (-sk::twoPi * 2400.0 / sr);
            atk = 1.0 - std::exp (-1.0 / (0.002 * sr));
            relLow = 1.0 - std::exp (-1.0 / (0.120 * sr));
            relMid = 1.0 - std::exp (-1.0 / (0.070 * sr));
            relHi = 1.0 - std::exp (-1.0 / (0.040 * sr));
            dcA = std::exp (-sk::twoPi * 8.0 / sr);
            reset();
        }
        void reset()
        {
            for (int c = 0; c < 2; ++c) { lo[c] = mLP[c] = 0.0; dcX[c] = dcY[c] = 0.0; }
            eLow = eMid = eHigh = fast = slow = 0.0; gLow = gMid = gHigh = 1.0; sq = pn = cr = sl = 0.0; active = false;
        }
        // squash / punch / crunch / slam in 0..1 (Slam also raises the first three)
        void set (double squash, double punch, double crunch, double slam)
        {
            tsq = std::max (squash, 0.9 * slam); tpn = std::max (punch, 0.7 * slam); tcr = std::max (crunch, 0.6 * slam); tsl = slam;
        }
        static double reduce (double env, double thrLin, double ratio)
        {
            return env <= thrLin ? 1.0 : std::pow (env / thrLin, 1.0 / ratio - 1.0);
        }
        inline void process (double& xl, double& xr)
        {
            const double k = 0.0005;
            sq += (tsq - sq) * k; pn += (tpn - pn) * k; cr += (tcr - cr) * k; sl += (tsl - sl) * k;
            if (sq < 1.0e-5 && pn < 1.0e-5 && cr < 1.0e-5 && sl < 1.0e-5 && tsq == 0.0 && tpn == 0.0 && tcr == 0.0 && tsl == 0.0)
            {
                if (active) { sq = pn = cr = sl = 0.0; active = false; gLow = gMid = gHigh = 1.0; }
                return;
            }
            active = true;
            double x[2] = { xl, xr }, low[2], mid[2], high[2];
            for (int c = 0; c < 2; ++c)
            {
                lo[c] += (x[c] - lo[c]) * aLo;
                const double rest = x[c] - lo[c];
                mLP[c] += (rest - mLP[c]) * aHi;
                mid[c] = mLP[c]; low[c] = lo[c]; high[c] = rest - mLP[c];
            }
            // linked detectors, one per band
            const double dL = std::max (std::abs (low[0]), std::abs (low[1])), dM = std::max (std::abs (mid[0]), std::abs (mid[1])), dH = std::max (std::abs (high[0]), std::abs (high[1]));
            eLow += (dL - eLow) * (dL > eLow ? atk : relLow);
            eMid += (dM - eMid) * (dM > eMid ? atk : relMid);
            eHigh += (dH - eHigh) * (dH > eHigh ? atk : relHi);
            const double ratio = 1.0 + 9.0 * sq;
            const double thrLow = 0.5 - 0.4 * sq, thrMid = 0.45 - 0.35 * sq, thrHi = 0.4 - 0.3 * sq;   // lower thresholds as the amount rises
            gLow = reduce (std::max (eLow, 1.0e-6), thrLow, ratio);
            gMid = reduce (std::max (eMid, 1.0e-6), thrMid, ratio);
            gHigh = reduce (std::max (eHigh, 1.0e-6), thrHi, ratio);
            // make-up: about 60 % of what the squash takes at the threshold
            const double mk = std::pow (3.0 / (thrLow + thrMid + thrHi), 0.75 * (1.0 - 1.0 / ratio));   // peaks keep their height, so the squash makes it denser, not quieter
            // punch: the front of a hit comes forward (fast envelope against slow, never below 1)
            const double tot = std::max (dM + dH, 1.0e-9);   // (detected on the middle and high only, so a steady bass does not ripple the gain)
            fast += (tot - fast) * (tot > fast ? 0.5 : 0.01);
            slow += (tot - slow) * 0.0006;
            const double punch = 1.0 + pn * 2.2 * std::min (1.5, std::max (0.0, (fast - slow) / (slow + 1.0e-5)));
            const double push = 1.0 + 2.2 * sl;   // up to about +10 dB into the ceiling
            for (int c = 0; c < 2; ++c)
            {
                double l = low[c] * gLow * mk, m = mid[c] * gMid * mk, h = high[c] * gHigh * mk;
                // crunch: asymmetric saturation of the middle, with its DC always taken out (so switching it never steps)
                {
                    const double s = std::tanh (3.2 * m + 0.9 * m * std::abs (m)) * 0.55;
                    const double y = m + cr * (s - m);
                    const double yd = y - dcX[c] + dcA * dcY[c]; dcX[c] = y; dcY[c] = yd;
                    m = yd;
                }
                double y = (l + m + h) * punch * push;
                // slam: soft clip into the ceiling, blended in with the amount
                if (sl > 1.0e-4) { const double sc = std::tanh (y * 1.1) / 1.1 * 1.05; y = y + sl * (sc - y); }
                x[c] = y;
            }
            xl = x[0]; xr = x[1];
        }
    };

    //==========================================================================
    class Dsp
    {
    public:
        struct View
        {
            float inLevel = 0, genLevel = 0, freq = 0, lockGr = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            dec = std::max (1, (int) std::lround (sr / 12000.0));
            fd = sr / dec;
            for (auto& b : aa) b.reset();
            if (dec > 1)
            {
                aa[0].lowpass (sr, 0.4 * fd, 0.5412);
                aa[1].lowpass (sr, 0.4 * fd, 1.3066);
            }
            for (auto& h : hp) h.reset();
            look = std::max (8, (int) std::lround (0.004 * sr));
            lockLen = look + 1;
            bufL.assign ((size_t) lockLen, 0.0);
            bufR.assign ((size_t) lockLen, 0.0);
            bufG.assign ((size_t) lockLen, 0.0);
            dqCap = lockLen + 2;
            dqV.assign ((size_t) dqCap, 1.0);
            dqT.assign ((size_t) dqCap, 0);
            held.assign ((size_t) lockLen, 1.0);
            relC = sk::timeCoef (0.060, sr);
            envFast = sk::timeCoef (0.030, sr);
            envDecay = sk::timeCoef (0.600, sr);   // the peak is remembered through a boom's tail
            limiter.prepare (sr);
            matter.prepare (sr);
            delta.prepare (sr);
            dcR = std::exp (-sk::twoPi * 10.0 / fd);
            smoothD = sk::timeCoef (0.008, fd);
            smoothF = sk::timeCoef (0.008, sr);
            freqC = sk::timeCoef (0.014, fd);
            purC = sk::timeCoef (0.03, fd);
            gritDecay = sk::timeCoef (0.120, fd);
            gritAttack = sk::timeCoef (0.001, fd);
            viewDecay = sk::timeCoef (0.4, fd);
            dirty = true;   // the Floor filters are tuned to the sample rate: retune them at the next setParams
            reset();
        }

        void reset()
        {
            lp.reset(); hil.reset(); half1.reset(); half2.reset();
            for (auto& b : aa) b.reset();
            for (auto& h : hp) h.reset();
            std::fill (bufL.begin(), bufL.end(), 0.0);
            std::fill (bufR.begin(), bufR.end(), 0.0);
            std::fill (bufG.begin(), bufG.end(), 0.0);
            std::fill (dqV.begin(), dqV.end(), 1.0);
            std::fill (dqT.begin(), dqT.end(), (long long) 0);
            dqHead = dqTail = 0; tick = 0;
            std::fill (held.begin(), held.end(), 1.0);
            pos = 0; rel = 1.0; sum = (double) lockLen; dryPeak = 0.0; dEnv = gEnv = 0.0;
            limiter.reset();
            matter.reset();
            delta.reset();
            dcX = dcY = 0.0; fNum = fDen = 0.0; pur = 1.0;
            fEst = std::sqrt (std::max (tRange, 40.0) * 40.0);
            pux = 1.0; puy = 0.0;
            cnt = 0;
            h0 = h1 = h2 = h3 = 0.0;
            for (auto& n : sats) n.reset();
            inEnv = genEnv = 0.0;
            cWeight = tWeight; cSub = tSub; cDeep = tDeep; cUp = tUp; cBite = tBite; cGrit = tGrit;
            cOut = tOut; cDry = tDry;
            cShape = tShape; cSus = tSus; cWob = tWob; cDrive = tDrive;
            susRef = 0.0; rng = 0x9E3779B9u; wobN = 0.0; slowEnv = 0.0; stumbleLeft = 0; stumbleG = 1.0; driveEnv = 0.0; pIn = pOut = 0.0;
            cRange = tRange; cFloor = tFloor; cFold = tFold; cPh = tPh; tuneRot(); tuneFloor();
            lastGain = 1.0;
        }

        int getLatencySamples() const { return look + limiter.latency(); }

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

            tWeight = v[pWeight] * 0.015;                  // 100% = 1.5x the fundamental
            tSub    = v[pSub] / 100.0;
            tDeep   = v[pDeep] / 100.0;
            tUp     = v[pUp] / 100.0;
            tBite   = v[pBite] / 100.0;
            tGrit   = v[pGrit] / 100.0;
            tRange  = v[pRange];
            gate    = sk::dbToLin (v[pGate]);
            lockOn  = v[pLock] > 0.5f;
            slack   = sk::dbToLin (0.3 + (1.0 - v[pLock] / 100.0) * 6.0);   // 100% = dry's peak + 0.3 dB, 1% = +6 dB
            delta.set (v[pDelta] > 0.5f);
            tDry    = v[pSubOnly] > 0.5f && v[pDelta] < 0.5f ? 0.0 : 1.0;   // (Delta Solo already shows the added weight)
            tShape  = v[pShape] / 100.0;
            tSus    = v[pSustain] / 100.0;
            tWob    = v[pWobble] / 100.0;
            tDrive  = v[pDrive] / 100.0;
            matter.set (v[pSquash] / 100.0, v[pPunch] / 100.0, v[pCrunch] / 100.0, v[pSlam] / 100.0);
            tFloor  = v[pFloor];
            tFold   = v[pFold] / 100.0;
            tOut    = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));

            tPh     = v[pPhase] * sk::pi / 180.0;

            // Range, Floor, Fold and Phase glide like the levels (they moved in one step and clicked)
            if (! primed)   // the first settings are taken as they are, not faded in
            {
                cWeight = tWeight; cSub = tSub; cDeep = tDeep; cUp = tUp; cBite = tBite; cGrit = tGrit; cOut = tOut; cDry = tDry;
                cShape = tShape; cSus = tSus; cWob = tWob; cDrive = tDrive;
                cRange = tRange; cFloor = tFloor; cFold = tFold; cPh = tPh;
                primed = true;
            }
            tuneRot(); tuneFloor();
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            // ---- analysis at ~12 kHz --------------------------------------------------
            double m = 0.5 * (inL + inR);
            if (dec > 1) m = aa[1].process (aa[0].process (m));
            if (cnt >= dec)
            {
                cnt = 0;
                h0 = h1; h1 = h2; h2 = h3;
                h3 = analyse (m);
                if (cFloor != hpFloor) tuneFloor();
            }
            const double t = (double) cnt / (double) dec;
            ++cnt;
            double g = h1 + 0.5 * t * (h2 - h0 + t * (2.0 * h0 - 5.0 * h1 + 4.0 * h2 - h3 + t * (3.0 * (h1 - h2) + h3 - h0)));
            g = hp[1].process (hp[0].process (g));

            // ---- Level Lock: the added notes may not push dry + added over the dry's own recent peak
            const double dpk = std::max (std::abs (inL), std::abs (inR));
            dryPeak = dpk > dryPeak ? dpk : dryPeak * envDecay + dpk * (1.0 - envDecay);
            // Smooth, not per-sample: the allowed gain follows the *envelopes* (the last ~30 ms of peaks) of the dry
            // and the added notes, so it never moves inside one cycle of a low note and so adds no distortion.
            dEnv = std::max (dpk, dEnv * envFast);
            gEnv = std::max (std::abs (g), gEnv * envFast);
            double r = 1.0;
            if (lockOn && gEnv > 1.0e-9)
            {
                const double ceil = std::max (dryPeak * slack, 0.05);
                r = sk::clampd ((ceil - dEnv) / (kAlign * gEnv), 0.0, 1.0);
            }
            // sliding minimum of the requests over the look-ahead window (monotonic queue: O(1) per sample)
            while (dqTail != dqHead && dqV[(size_t) ((dqTail - 1 + dqCap) % dqCap)] >= r) dqTail = (dqTail - 1 + dqCap) % dqCap;
            dqV[(size_t) dqTail] = r; dqT[(size_t) dqTail] = tick;
            dqTail = (dqTail + 1) % dqCap;
            while (dqT[(size_t) dqHead] <= tick - lockLen) dqHead = (dqHead + 1) % dqCap;
            const double hmin = dqV[(size_t) dqHead];
            ++tick;
            rel = hmin < rel ? hmin : relC * rel + (1.0 - relC) * hmin;
            sum += rel - held[(size_t) pos];
            held[(size_t) pos] = rel;
            const double gain = std::min (sum / lockLen, 1.0);
            lastGain = gain;
            const int rd = (pos + 1) % lockLen;
            bufL[(size_t) pos] = inL; bufR[(size_t) pos] = inR; bufG[(size_t) pos] = g;
            const double oldL = bufL[(size_t) rd], oldR = bufR[(size_t) rd], oldG = bufG[(size_t) rd] * gain;
            if (++pos >= lockLen) pos = 0;

            // ---- out
            cDry += (tDry - cDry) * (1.0 - smoothF);
            cOut += (tOut - cOut) * (1.0 - smoothF);
            cDrive += (tDrive - cDrive) * (1.0 - smoothF);
            double mixL = oldL * cDry + oldG, mixR = oldR * cDry + oldG;
            if (cDrive > 1.0e-3)   // Drive: dry and added notes saturated together, scaled to the dry's own level
            {
                const double ax = std::max (std::abs (mixL), std::abs (mixR));
                driveEnv = ax > driveEnv ? 0.9 * driveEnv + 0.1 * ax : driveEnv * 0.9995 + ax * 0.0005;
                const double e = std::max (driveEnv, 1.0e-5), k = 1.0 + 5.0 * cDrive, nrm = e / std::tanh (k);
                const double sL = mixL + cDrive * (nrm * std::tanh (k * mixL / e) - mixL), sR = mixR + cDrive * (nrm * std::tanh (k * mixR / e) - mixR);
                // keep the loudness (rms over ~100 ms), so it adds colour and not level; it only ever turns down
                const double cp = 1.0 / (0.1 * sr);
                pIn += (0.5 * (mixL * mixL + mixR * mixR) - pIn) * cp;
                pOut += (0.5 * (sL * sL + sR * sR) - pOut) * cp;
                const double mk = std::min (1.0, std::sqrt ((pIn + 1.0e-12) / (pOut + 1.0e-12)));
                mixL = sL * mk; mixR = sR * mk;
            }
            double io[2] = { mixL * cOut, mixR * cOut };
            matter.process (io[0], io[1]);   // 1.9: Squash, Punch, Crunch and Slam (skipped when all are 0)
            limiter.process (io, 2);
            delta.process (inL, inR, getLatencySamples(), cOut, io[0], io[1]);
            out[0] = io[0]; out[1] = io[1];
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
        }

        void fillView (View& vw) const
        {
            vw.inLevel = (float) std::min (1.0, inEnv * 4.0);
            vw.genLevel = (float) std::min (1.0, genEnv * 4.0);
            vw.freq = (float) fEst;
            vw.lockGr = (float) (1.0 - lastGain);
        }

    private:
        static constexpr double kCut = 1.5;     // isolation low-pass at 1.5 x the pitch
        static constexpr double kFcMin = 30.0;
        static constexpr double kAlign = 0.85;   // the added notes rarely peak exactly with the dry

        //======================================================================
        // One step of the analysis (about 12 kHz). Returns the weight to add.
        double analyse (double xm)
        {
            // smooth the controls
            const double sm = 1.0 - smoothD;
            cWeight += (tWeight - cWeight) * sm; cSub += (tSub - cSub) * sm; cDeep += (tDeep - cDeep) * sm;
            cUp += (tUp - cUp) * sm; cBite += (tBite - cBite) * sm; cGrit += (tGrit - cGrit) * sm;
            cShape += (tShape - cShape) * sm; cSus += (tSus - cSus) * sm; cWob += (tWob - cWob) * sm;
            cRange += (tRange - cRange) * sm; cFold += (tFold - cFold) * sm;
            cFloor = std::abs (tFloor - cFloor) < 1.0e-3 ? tFloor : cFloor + (tFloor - cFloor) * sm;
            if (cPh != tPh) { cPh = std::abs (tPh - cPh) < 1.0e-6 ? tPh : cPh + (tPh - cPh) * sm; tuneRot(); }
            const double range = cRange, floorHz = cFloor, fold = cFold;

            // isolate the fundamental: a low-pass that follows the pitch
            const double xd = xm - dcX + dcR * dcY;
            dcX = xm; dcY = xd;
            const double fc = sk::clampd (kCut * fEst, kFcMin, std::max (range, kFcMin + 1.0));
            const double x = lp.process (xd, std::tan (sk::pi * fc / fd));

            // analytic signal: amplitude and phase
            double re, im;
            hil.process (x, re, im);
            const double a2 = re * re + im * im;
            const double a = std::sqrt (a2);
            inEnv = std::max (a, inEnv * viewDecay);
            if (a < 1.0e-9) { genEnv *= viewDecay; return 0.0; }
            const double ux = re / a, uy = im / a;

            // pitch (only used to tune the low-pass and nothing else): the mean turning rate
            // of the phase, weighted by power, so a loud fundamental wins over a quiet overtone
            const double cr = ux * pux + uy * puy, ci = uy * pux - ux * puy;
            pux = ux; puy = uy;
            if (a2 > 1.0e-14)
            {
                const double fi = std::atan2 (ci, cr) * fd / sk::twoPi;
                fNum = freqC * fNum + (1.0 - freqC) * a2 * fi;
                fDen = freqC * fDen + (1.0 - freqC) * a2;
                if (fDen > 1.0e-16) fEst = sk::clampd (fNum / fDen, kFcMin / kCut, std::max (range, kFcMin + 1.0));
                // purity: how steadily the phase turns. A single note turns at one rate; a chord, a mix or noise wobbles, and the
                // octave-down of a wobbling phase is a rumble, so the added notes are held back by how unsteady it is (1.5)
                const double dev = std::abs (fi - fEst) / (0.25 * fEst + 4.0);
                pur += (std::exp (-dev * dev) - pur) * purC;
            }

            // the new notes: the same phasor with its angle multiplied or divided
            const double u2x = ux * ux - uy * uy, u2y = 2.0 * ux * uy;
            const double u3x = u2x * ux - u2y * uy, u3y = u2x * uy + u2y * ux;
            double w1x, w1y, w2x, w2y;
            half1.process (ux, uy, w1x, w1y);
            half2.process (w1x, w1y, w2x, w2y);

            const double amp = a * a2 / (a2 + gate * gate) * pur;   // gated amplitude (and held back while the pitch is unsteady)

            // Low Fold: a sub that would land under the Floor (a 48 Hz kick, a bass E) is faded out and its
            // weight moves to the notes that can be heard: the octave up and the fifth above the pitch
            const double fs = 0.5 * fEst, fdp = 0.25 * fEst;
            const double fadeS = sk::clampd ((fs - 0.8 * floorHz) / (0.7 * floorHz), 0.0, 1.0);
            const double fadeD = sk::clampd ((fdp - 0.8 * floorHz) / (0.7 * floorHz), 0.0, 1.0);
            const double lost = fold * (cSub * (1.0 - fadeS) + 0.5 * cDeep * (1.0 - fadeD));
            const double sS = fadeS * fadeS * (3.0 - 2.0 * fadeS), sD = fadeD * fadeD * (3.0 - 2.0 * fadeD);   // smooth fades

            const double fx = w1x * ux - w1y * uy, fy = w1x * uy + w1y * ux;   // the fifth (3/2): half-angle plus the angle
            // Sustain: the sub holds the note's peak level (slowly released) instead of following it down
            susRef = std::max (a, susRef * susDecay);
            const double gateF = a2 / (a2 + gate * gate);
            const double ampSub = cSus > 1.0e-3 ? std::pow (susRef, cSus) * std::pow (a, 1.0 - cSus) * gateF * pur : amp;

            // Wobble: flutter, and now and then a stumble at the start of a note (a seeded generator: renders repeat)
            double wob = 1.0;
            if (cWob > 1.0e-3)
            {
                rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
                const double u = (double) rng * (2.0 / 4294967296.0) - 1.0;
                wobN += (u * 11.0 - wobN) * 0.012;                            // noise low-passed to roughly 20 Hz
                slowEnv += (a - slowEnv) * 0.004;
                if (stumbleLeft <= 0 && a > 1.6 * slowEnv + 1.0e-5)
                {
                    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
                    const double r1 = (double) rng / 4294967296.0;
                    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
                    const double r2 = (double) rng / 4294967296.0;
                    if (r1 < 0.15 + 0.85 * cWob) stumbleLeft = (int) ((0.005 + 0.045 * r2 * cWob) * fd);
                    else stumbleLeft = 0;
                    slowEnv = a;                                              // one decision per onset
                }
                stumbleG += ((stumbleLeft > 0 ? 0.0 : 1.0) - stumbleG) * 0.08;
                if (stumbleLeft > 0) --stumbleLeft;
                wob = std::max (0.0, 1.0 + cWob * 0.5 * wobN) * (1.0 - cWob * (1.0 - stumbleG));
            }

            const double wSub = cSub * sS, wDeep = cDeep * sD, wUp = cUp + 0.6 * lost, wBite = cBite, wFifth = 0.45 * lost;
            const double amps[5] = { wSub, wDeep, wUp, wBite, wFifth };
            const double ph0[5] = { w1x * rotC[0] - w1y * rotS[0], w2x * rotC[1] - w2y * rotS[1],
                                    u2x * rotC[2] - u2y * rotS[2], u3x * rotC[3] - u3y * rotS[3], fx * rotC[4] - fy * rotS[4] };
            double gen = 0.0;
            for (int k = 0; k < 5; ++k)
            {
                double c = ph0[k], am = amp;
                if (k < 2)
                {
                    am = ampSub * wob;
                    if (cShape > 1.0e-3)   // Shape: add the 3rd and 5th harmonics of a square wave (band-limited; the fundamental stays put)
                    {
                        const double c2 = c * c, c3 = c * (4.0 * c2 - 3.0), c5 = c * (c2 * (16.0 * c2 - 20.0) + 5.0);
                        c += cShape * (4.0 / sk::pi) * (-c3 / 3.0 + c5 / 5.0);
                    }
                }
                gen += sats[(size_t) k].process (cWeight * amps[k] * am * c, cGrit, gritAttack, gritDecay);
            }

            genEnv = std::max (std::abs (gen), genEnv * viewDecay);
            return gen;
        }

        void tuneRot()
        {
            static constexpr double n[5] = { 0.5, 0.25, 2.0, 3.0, 1.5 };    // a time shift inside one cycle: n * phase
            for (int i = 0; i < 5; ++i) { rotC[i] = std::cos (n[i] * cPh); rotS[i] = std::sin (n[i] * cPh); }
        }
        void tuneFloor()
        {
            hpFloor = cFloor;
            hp[0].highpass (sr, cFloor, 0.5412);
            hp[1].highpass (sr, cFloor, 1.3066);
        }

        //======================================================================
        double sr = 48000.0, fd = 12000.0;
        int dec = 4, cnt = 0;
        bool dirty = true, primed = false;
        std::array<float, kNumParams> last {};

        std::array<sk::Biquad, 2> aa, hp;
        Lp4 lp;
        Hilbert hil;
        HalfAngle half1, half2;
        sk::Limiter limiter;
        Matter matter;
        sk::Delta delta;

        double pur = 1.0, purC = 0.001;
        double tRange = 160.0, cRange = 160.0, gate = 0.001, slack = 2.0;
        bool lockOn = true;
        double tWeight = 0.9, tSub = 0.8, tDeep = 0.4, tUp = 0.25, tBite = 0.0, tGrit = 0.2, tOut = 1.0, tDry = 1.0;
        double cWeight = 0.9, cSub = 0.8, cDeep = 0.4, cUp = 0.25, cBite = 0.0, cGrit = 0.2, cOut = 1.0, cDry = 1.0;
        double rotC[5] = { 1, 1, 1, 1, 1 }, rotS[5] = { 0, 0, 0, 0, 0 };
        double tFloor = 24.0, cFloor = 24.0, hpFloor = -1.0, tFold = 0.7, cFold = 0.7, tPh = 0.0, cPh = 0.0;
        double tShape = 0, cShape = 0, tSus = 0, cSus = 0, tWob = 0, cWob = 0, tDrive = 0, cDrive = 0;
        double susRef = 0, susDecay = 0.99993, wobN = 0, slowEnv = 0, stumbleG = 1.0, driveEnv = 0, pIn = 0, pOut = 0;
        unsigned int rng = 0x9E3779B9u;
        int stumbleLeft = 0;
        std::array<NoteSat, 5> sats;
        double smoothD = 0.99, smoothF = 0.99, freqC = 0.99, gritDecay = 0.99, gritAttack = 0.9, viewDecay = 0.99;

        double dcX = 0, dcY = 0, dcR = 0.995;
        double fNum = 0, fDen = 0, fEst = 80.0;
        double pux = 1.0, puy = 0.0;
        double h0 = 0, h1 = 0, h2 = 0, h3 = 0;
        double inEnv = 0, genEnv = 0;

        // Level Lock
        int look = 192, lockLen = 193, pos = 0;
        std::vector<double> bufL, bufR, bufG, held, dqV;
        std::vector<long long> dqT;
        int dqCap = 195, dqHead = 0, dqTail = 0;
        long long tick = 0;
        double rel = 1.0, sum = 193.0, relC = 0.99, envDecay = 0.9999, envFast = 0.999, dryPeak = 0.0, dEnv = 0.0, gEnv = 0.0, lastGain = 1.0;
    };
}
