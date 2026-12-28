#pragma once

// Bell of Silence DSP: a hush that swallows the wearer's own sounds.
//
//   Delay   - the audio is held back 2 ms; the detector listens to the undelayed
//             input, so the gain is already down when a sharp sound arrives.
//   Split   - (4th-order low-pass, the highs are what is left) the sound is split at a crossover set by Radius (3 kHz at 0 down to
//             60 Hz near 100; at 100 there is no split): the highs are what the
//             wearer's noise is made of (cloth, buckles, steel); the lows join
//             them as Radius grows.
//   Sharp   - a fast follower over a slow one on the highs of the mid signal. A
//             sound that comes in above the slow level by more than a threshold
//             (Wearer sets it: 4.15x at 0, 2.05x at 70 %, 1.15x at 100 %; 0 =
//             off) is "sharp" (0..1, full 0.8x above the threshold). It is held closed for Absorb, so its body and ring
//             go with it, then lets go over 50 ms. Steady sound is never sharp.
//   Hush    - the highs are turned down by Hush x sharp (attack 0.3 ms,
//             release 40 ms). Silence (a switch) closes over everything: highs
//             and lows go down by Hush, over Close Time (smoothstep).
//   Muffle  - what was removed is also sent through a 700 Hz low-pass and mixed
//             back at Muffle x 0.8: a dull felted remnant. 0 is dead air.
//   Bell    - a muffled bell (eight inharmonic partials, felt-clapper roll-off,
//             a 3 ms soft strike) tolls when Silence closes (at Toll) and when it
//             opens (a fourth lower, quieter); the Toll button strikes it too.
//   Output  - sum, Output, look-ahead limiter at the Ceiling.
//
// Hush 0 (or nothing sharp, Silence off) leaves the input unchanged, delayed.
// Latency = 2 ms + the limiter's 1.5 ms.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "BellOfSilenceParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace bos
{
    struct BellVoice
    {
        static constexpr int kP = 8;
        bool on = false;
        std::array<double, kP> re {}, im {}, c {}, s {}, dec {}, amp {};
        double env = 0.0, envDec = 0.0, att = 0.0, level = 0.0;

        void strike (double sr, double f0, double lev, double dark, double tauScale)
        {
            static const double ratio[kP] = { 0.5, 1.0, 1.19, 1.56, 2.0, 2.51, 2.66, 3.3 };
            static const double ba[kP]    = { 0.50, 1.0, 0.55, 0.40, 0.45, 0.20, 0.18, 0.08 };
            static const double tau[kP]   = { 1.4, 1.0, 0.7, 0.55, 0.4, 0.3, 0.25, 0.15 };
            const double fc = 2200.0 - 1500.0 * dark;   // the felt: 2200 Hz (clear) to 700 Hz (very dull)
            const double tsc = tauScale * std::sqrt (196.0 / std::max (60.0, f0));
            double slowest = 0.0;
            for (int k = 0; k < kP; ++k)
            {
                const double f = f0 * ratio[k];
                const double w = sk::twoPi * f / sr;
                c[(size_t) k] = std::cos (w); s[(size_t) k] = std::sin (w);
                const double t = std::max (0.05, tau[k] * tsc);
                dec[(size_t) k] = std::exp (-1.0 / (t * sr));
                amp[(size_t) k] = f < sr * 0.45 ? ba[k] / (1.0 + (f / fc) * (f / fc)) : 0.0;
                re[(size_t) k] = 1.0; im[(size_t) k] = 0.0;
                slowest = std::max (slowest, t);
            }
            envDec = std::exp (-1.0 / (slowest * sr));
            env = 1.0; att = 0.0; level = lev; on = true;
        }

        // one sample; the strike is soft (3 ms)
        inline double process (double attCoef)
        {
            if (! on) return 0.0;
            double y = 0.0;
            for (int k = 0; k < kP; ++k)
            {
                const double r = dec[(size_t) k] * (re[(size_t) k] * c[(size_t) k] - im[(size_t) k] * s[(size_t) k]);
                const double i = dec[(size_t) k] * (re[(size_t) k] * s[(size_t) k] + im[(size_t) k] * c[(size_t) k]);
                re[(size_t) k] = r; im[(size_t) k] = i;
                y += amp[(size_t) k] * i;
            }
            att += (1.0 - att) * (1.0 - attCoef);
            env *= envDec;
            if (env < 1.0e-4) on = false;
            return y * att * level;
        }
    };

    class Dsp
    {
    public:
        struct View
        {
            float sharp = 0;      // 0..1: how sharp the sound being swallowed is now (after Wearer)
            float silence = 0;    // 0..1: how far the Silence has closed
            float swallowed = 0;  // dB being taken off the highs now (0 = none)
            float bell = 0;       // 0..1: how loud the bell is ringing now
            float inDb = -120;
            int   tolls = 0;      // counts every toll (the bell scene swings on a change)
            int   tollKind = 0;   // 0 closing, 1 opening, 2 hand
        };

        static constexpr double kBellNorm = 0.21;   // measured: Bell 100 % peaks near -8 dBFS (see tests/t_bos.cpp)

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            la = std::max (1, (int) std::lround (0.002 * sr));
            dl.assign ((size_t) la, 0.0); dr.assign ((size_t) la, 0.0); ll.assign ((size_t) la, 0.0); lr.assign ((size_t) la, 0.0);
            limiter.prepare (sr);
            fast.set (sr, 0.00005, 0.008);
            slow.set (sr, 0.015, 0.15);
            cAtk = sk::timeCoef (0.0003, sr);
            cRel = sk::timeCoef (0.040, sr);
            cClosed = sk::timeCoef (0.050, sr);
            cOut = sk::timeCoef (0.010, sr);
            cAtt = sk::timeCoef (0.003, sr);
            for (auto& b : rem) b.lowpass (sr, 700.0, 0.6);
            dirty = true;
            reset();
        }

        void reset()
        {
            std::fill (dl.begin(), dl.end(), 0.0); std::fill (dr.begin(), dr.end(), 0.0);
            std::fill (ll.begin(), ll.end(), 0.0); std::fill (lr.begin(), lr.end(), 0.0);
            wp = 0;
            for (auto& b : lo) b.reset();
            for (auto& b : rem) b.reset();
            fast.v = slow.v = 0.0;
            hold = 0; closedV = 0.0; sharp = 0.0;
            gHi = 1.0; gLo = 1.0;
            sRaw = silenceOn ? 1.0 : 0.0; sPos = sRaw;
            haveSilence = false;
            for (auto& v : voices) v.on = false;
            limiter.reset();
            outG = tOut; bellView = 0.0; swallowDb = 0.0;
        }

        int getLatencySamples() const { return la + limiter.latency(); }
        int maxLatencySamples() const { return la + limiter.latency(); }

        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}

        // 0: the Toll button
        void command (int c)
        {
            if (c == 0) toll (0.85, 1.0, 2);
        }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            dirty = false;

            hush = v[pHush] * 0.01;
            wearer = v[pWearer] * 0.01;
            thLo = 1.15 + (1.0 - wearer) * 3.0;   // Wearer is how readily a sound counts as sharp
            muffle = v[pMuffle] * 0.01;
            absorbN = std::max (1, (int) std::lround (v[pAbsorb] * 0.001 * sr));
            closeS = v[pClose];
            cSil = sk::timeCoef (closeS / 3.0, sr);
            bellAmt = v[pBell] * 0.01;
            tollHz = v[pToll];
            tOut = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));

            const double radius = v[pRadius] * 0.01;
            split = radius < 0.995;
            if (split)
            {
                const double fc = 3000.0 * std::pow (60.0 / 3000.0, radius);
                for (auto& b : lo) b.lowpass (sr, fc, 0.7071);
            }

            const bool on = v[pSilence] > 0.5f;
            if (! haveSilence) { haveSilence = true; silenceOn = on; sRaw = sPos = on ? 1.0 : 0.0; }
            else if (on != silenceOn)
            {
                silenceOn = on;
                toll (on ? 1.0 : 0.6, on ? 1.0 : 0.75, on ? 0 : 1);
            }
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            // the undelayed highs (what the detector hears)
            double loL = 0.0, loR = 0.0;
            if (split) { loL = lo[2].process (lo[0].process (inL)); loR = lo[3].process (lo[1].process (inR)); }   // 4th order
            const double h = 0.5 * ((inL - loL) + (inR - loR));

            // the delayed signal and its delayed low band
            const double xl = dl[(size_t) wp], xr = dr[(size_t) wp];
            const double dlo[2] = { ll[(size_t) wp], lr[(size_t) wp] };
            dl[(size_t) wp] = inL; dr[(size_t) wp] = inR; ll[(size_t) wp] = loL; lr[(size_t) wp] = loR;
            if (++wp >= la) wp = 0;
            const double dhiL = xl - dlo[0], dhiR = xr - dlo[1];

            // sharpness
            const double f = fast.process (h), sl = slow.process (h);
            double t = 0.0;
            if (wearer > 0.0 && f >= 0.0004) t = std::min (1.0, std::max (0.0, (f / (sl + 0.0008) - thLo) / 0.8));
            if (t > 0.25) { hold = absorbN; closedV = std::max (closedV, t); }
            else if (hold > 0) --hold;
            if (hold <= 0) closedV *= cClosed;
            sharp = closedV;

            // the silence
            sRaw += ((silenceOn ? 1.0 : 0.0) - sRaw) * (1.0 - cSil);
            sPos = sRaw * sRaw * (3.0 - 2.0 * sRaw);
            if (std::abs (sRaw - (silenceOn ? 1.0 : 0.0)) < 1.0e-6) sRaw = silenceOn ? 1.0 : 0.0;

            const double aTot = std::max (sharp, sPos);
            const double tHi = 1.0 - hush * aTot, tLo = 1.0 - hush * sPos;
            gHi += (tHi - gHi) * (1.0 - (tHi < gHi ? cAtk : cRel));
            gLo += (tLo - gLo) * (1.0 - (tLo < gLo ? sk::timeCoef (0.002, sr) : cRel));

            // mix
            const double yHiL = dhiL * gHi, yHiR = dhiR * gHi;
            const double yLoL = dlo[0] * gLo, yLoR = dlo[1] * gLo;
            double yl = yHiL + yLoL, yr = yHiR + yLoR;
            if (muffle > 0.0)
            {
                const double remL = (dhiL + dlo[0]) - yl, remR = (dhiR + dlo[1]) - yr;
                yl += rem[0].process (remL) * muffle * 0.8;
                yr += rem[1].process (remR) * muffle * 0.8;
            }
            else { rem[0].process ((dhiL + dlo[0]) - yl); rem[1].process ((dhiR + dlo[1]) - yr); }

            // the bell
            double b = 0.0;
            for (auto& v : voices) b += v.process (cAtt);
            b *= bellAmt * kBellNorm;
            yl += b; yr += b;
            bellView += (std::min (1.0, std::abs (b) * 3.0) - bellView) * 0.0006;

            outG += (tOut - outG) * (1.0 - cOut);
            double io[2] = { yl * outG, yr * outG };
            limiter.process (io, 2);
            out[0] = io[0]; out[1] = io[1];
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;

            const double sw = 20.0 * std::log10 (std::max (1.0e-3, gHi));
            swallowDb += (sw - swallowDb) * 0.002;
            { const double pk = std::max (std::abs (inL), std::abs (inR)); inDbV += (pk - inDbV) * (pk > inDbV ? 0.05 : 0.0008); }
        }

        void fillView (View& vw) const
        {
            vw.sharp = (float) sharp;
            vw.silence = (float) sPos;
            vw.swallowed = (float) -swallowDb;
            vw.bell = (float) bellView;
            vw.inDb = (float) (20.0 * std::log10 (inDbV + 1.0e-6));
            vw.tolls = tollCount;
            vw.tollKind = lastKind;
        }

    private:
        void toll (double level, double pitchMul, int kind)
        {
            BellVoice* pick = &voices[0];
            for (auto& v : voices)
            {
                if (! v.on) { pick = &v; break; }
                if (v.env < pick->env) pick = &v;
            }
            pick->strike (sr, tollHz * pitchMul, level, muffle, kind == 1 ? 0.7 : 1.0);
            ++tollCount; lastKind = kind;
        }

        double sr = 48000.0;
        int la = 96, wp = 0;
        std::vector<double> dl, dr, ll, lr;   // the delayed input and its delayed low band
        std::array<sk::Biquad, 4> lo;      // the crossover low-pass: two stages per channel
        std::array<sk::Biquad, 2> rem;
        sk::Env fast, slow;
        sk::Limiter limiter;
        std::array<BellVoice, 3> voices;
        bool split = true, dirty = true, silenceOn = false, haveSilence = false;
        int hold = 0, absorbN = 5760, tollCount = 0, lastKind = 0;
        double closedV = 0.0, sharp = 0.0, gHi = 1.0, gLo = 1.0, sRaw = 0.0, sPos = 0.0;
        double thLo = 2.05; double hush = 0.85, wearer = 0.7, muffle = 0.35, closeS = 1.2, bellAmt = 0.4, tollHz = 196.0;
        double cAtk = 0.99, cRel = 0.99, cClosed = 0.99, cOut = 0.99, cAtt = 0.99, cSil = 0.99;
        double tOut = 1.0, outG = 1.0, bellView = 0.0, swallowDb = 0.0, inDbV = 0.0;
        std::array<float, kNumParams> last {};
    };
}
