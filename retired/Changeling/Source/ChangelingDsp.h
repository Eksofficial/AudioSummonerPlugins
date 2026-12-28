#pragma once

// Changeling DSP: a live repetition killer for game audio (plain C++).
//
// The input runs through a short look-ahead delay (the reported latency). A
// transient detector (a fast against a slow envelope, so quiet and loud hits
// both count) fires once per hit. Each hit gets a "roll": seven numbers in -1..1
// (pitch, tone, level, decay, stereo offset, timing, attack) that the ranges and
// Amount turn into real changes. Hit N draws its roll from Seed + N, so a render
// repeats. No-repeat: the roll must differ from the previous two by a minimum
// distance (a golden-ratio style low-discrepancy first try, then random tries,
// then the best of them).
//   Roll   a fresh roll per hit
//   Cycle  round-robin through N pre-rolled variants
//   Drift  no per-hit jumps: a slow wander of pitch, tone, level and stereo
// A roll lasts for the hit (until it has died away to a tenth, or 0.7 s), then
// everything relaxes back to neutral, so sustained material between hits passes
// untouched (in Drift mode it carries the wander).
//
// Pitch and timing are a resampling reader of the delay (cubic interpolation),
// three heads that crossfade at a hit. A pitch glides back to the true pitch (a
// longer glide for pitch-downs, one that fits the look-ahead for pitch-ups).
// Amount 0 (or Mix 0) gives the input delayed by exactly the latency.
// No allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkDelta.h"
#include "ChangelingParams.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace chn
{
    constexpr int kDims = 7;
    enum Dim { dPitch, dTone, dLevel, dDecay, dPan, dTime, dAttack };

    struct Roll { std::array<double, kDims> u {}; };   // each -1..1

    inline uint32_t mixSeed (uint32_t x)
    {
        x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
        return x ? x : 1u;
    }
    inline double frac (double x) { return x - std::floor (x); }

    // the generalised golden ratio for kDims dimensions: a low-discrepancy walk
    inline const std::array<double, kDims>& ldAlpha()
    {
        static const std::array<double, kDims> a = []
        {
            std::array<double, kDims> r {};
            double x = 1.2;
            for (int i = 0; i < 80; ++i) x = std::pow (x + 1.0, 1.0 / (kDims + 1));
            for (int i = 0; i < kDims; ++i) r[(size_t) i] = frac (std::pow (1.0 / x, i + 1));
            return r;
        }();
        return a;
    }

    // rms distance between two rolls over the dimensions in mask
    inline double rollDist (const Roll& a, const Roll& b, unsigned mask)
    {
        double s = 0.0; int n = 0;
        for (int i = 0; i < kDims; ++i)
            if (mask >> i & 1u) { const double d = a.u[(size_t) i] - b.u[(size_t) i]; s += d * d; ++n; }
        return n ? std::sqrt (s / n) : 1.0e9;
    }

    inline Roll makeRoll (uint32_t seed, uint32_t n, const Roll* p1, const Roll* p2, double minDist, unsigned mask)
    {
        constexpr int kTries = 24;
        sk::Rng r; r.seed (mixSeed (seed + n));
        sk::Rng rp; rp.seed (mixSeed (seed ^ 0x5bd1e995u));
        double ph[kDims];
        for (auto& p : ph) p = rp.uni();
        const auto& al = ldAlpha();
        Roll best; double bestScore = -1.0;
        for (int k = 0; k < kTries; ++k)
        {
            Roll c;
            for (int i = 0; i < kDims; ++i)
            {
                double v = k == 0 ? frac (ph[i] + (double) (n + 1) * al[(size_t) i]) * 2.0 - 1.0 + 0.25 * r.bip() : r.bip();
                c.u[(size_t) i] = v < -1.0 ? -1.0 : (v > 1.0 ? 1.0 : v);
            }
            double score = 1.0e9;
            if (p1) score = std::min (score, rollDist (c, *p1, mask));
            if (p2) score = std::min (score, rollDist (c, *p2, mask));
            if (score >= minDist) return c;
            if (score > bestScore) { bestScore = score; best = c; }
        }
        return best;
    }

    class Dsp
    {
    public:
        static constexpr int kDots = 24;
        static constexpr int kMaxVariants = 16;

        struct HitDot { float cents = 0, levelDb = 0, toneDb = 0, pan = 0, loud = 0; };

        struct View
        {
            std::array<HitDot, kDots> dots {};   // newest first
            int count = 0;                       // how many are valid
            unsigned seq = 0;                    // hits so far (changes with every hit)
            float level = 0, in = 0, hit = 0;
            float cents = 0, toneDb = 0, levelDb = 0, pan = 0;   // what is being applied right now
            int mode = 0, latencyMs10 = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            ldAlpha();
            rL.init ((int) (0.6 * sr)); rR.init ((int) (0.6 * sr));
            dMax = (double) (rL.size - 8);
            delta.prepare (sr);
            envFast.set (sr, 0.0001, 0.012);
            envSlow.set (sr, 0.015, 0.060);
            envWin.set (sr, 0.001, 0.020);
            envIn.set (sr, 0.005, 0.2);
            envOut.set (sr, 0.01, 0.15);
            tiltC = 1.0 - sk::lpCoef (900.0, sr);
            kFast = 1.0 - std::exp (-1.0 / (0.002 * sr));
            kSlow = 1.0 - std::exp (-1.0 / (0.080 * sr));
            kShapeIn = 1.0 - std::exp (-1.0 / (0.005 * sr));
            kShapeOut = 1.0 - std::exp (-1.0 / (0.300 * sr));
            kDrift = 1.0 - std::exp (-1.0 / (0.020 * sr));
            kEng = 1.0 - std::exp (-1.0 / (0.010 * sr));
            kAttDown = 1.0 - std::exp (-1.0 / (0.0005 * sr));
            kGain = 1.0 - std::exp (-1.0 / (0.020 * sr));
            prm.fill (0.0f);
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            forceDerive = true;
            derive();
            reset();
        }

        void reset()
        {
            rL.clear(); rR.clear();
            delta.reset();
            envFast.v = envSlow.v = envWin.v = envIn.v = envOut.v = 0.0;
            tlL = tlR = 0.0;
            toneSm = levSm = panSm = shapeSm = 0.0;
            toneT = levT = panT = shapeT = 0.0;
            ag = agT = 1.0; attHold = 0;
            winOn = false; tSince = 0; winPeak = 0.0; slopeDbPerSamp = 0.0;
            holdLeft = 0; nPend = 0;
            eng = 0.0; outGain = sk::dbToLin (prm[pOutput]);
            hitPulse = 0.0; outLvl = 0.0; inLvl = 0.0;
            for (auto& d : dots) d = HitDot();
            dotSeq = 0;
            resetRolls();
            for (auto& w : wander) w = Wander();
            ctl = 0;
            latchHeads();
        }

        // hit N draws from the Seed param (the kit's own seed is deliberately not used: renders repeat)
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}

        void command (int c) { if (c == cmdReset) resetRolls(); }

        void setTransport (double, double, bool playing)
        {
            if (playing && ! wasPlaying) resetRolls();
            wasPlaying = playing;
        }

        int getLatencySamples() const { return lat; }
        int maxLatencySamples() const { return (int) (0.024 * sr + 1.0); }

        void setParams (const float* v)
        {
            if (std::memcmp (prm.data(), v, sizeof (float) * (size_t) kNumParams) == 0) return;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            derive();
        }

        //======================================================================
        // for tests
        unsigned hits() const { return hitIdx; }
        const Roll& lastRoll() const { return lastRollV; }
        unsigned activeMask() const { return mask; }
        double minDistance() const { return minDist; }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;
            if (--ctl <= 0) { ctl = kCtl; control(); }
            for (int c = 2; c < 8; ++c) out[c] = 0.0;

            rL.push (inL); rR.push (inR);
            const double dL = rL.readInt (lat), dR = rR.readInt (lat);

            // the hit detector, on the input as it arrives
            const double m = 0.5 * (std::abs (inL) + std::abs (inR));
            const double fe = envFast.process (m), se = envSlow.process (m);
            envIn.process (m);
            if (holdLeft > 0) --holdLeft;
            else if (fe > floorLin && fe > se * thr)
            {
                holdLeft = holdSamp;
                onHit (fe);
            }

            // a roll lands when its hit is about to come out
            for (int q = 0; q < nPend;)
            {
                if (--pend[(size_t) q].left <= 0)
                {
                    const Roll r = pend[(size_t) q].r;
                    for (int k = q; k < nPend - 1; ++k) pend[(size_t) k] = pend[(size_t) k + 1];
                    --nPend;
                    activate (r);
                }
                else ++q;
            }

            // the hit's window: it lasts until the hit has died away
            const double dm = envWin.process (0.5 * (std::abs (dL) + std::abs (dR)));
            if (winOn)
            {
                ++tSince;
                winPeak = std::max (winPeak, dm);
                if ((tSince > minWin && dm < winPeak * 0.1) || tSince > maxWin) endWindow();
                else shapeT = clampd (slopeDbPerSamp * (double) tSince, -24.0, 4.0);
            }

            // heads: the resampling reader
            double accL = 0.0, accR = 0.0, sumW = 0.0;
            for (int i = 0; i < 3; ++i)
            {
                Head& h = hd[(size_t) i];
                if (h.w <= 0.0 && h.wT <= 0.0) continue;
                if (h.w < h.wT) h.w = std::min (h.wT, h.w + h.dw);
                else if (h.w > h.wT) h.w = std::max (h.wT, h.w - h.dw);
                if (h.w > 0.0)
                {
                    accL += h.w * cubic (rL, h.D);
                    accR += h.w * cubic (rR, h.D);
                    sumW += h.w;
                }
                h.dr *= h.gl;
                h.D -= h.dr;
                if (h.D < 0.0) h.D = 0.0;
                else if (h.D > dMax) h.D = dMax;
            }
            {
                Head& c = hd[(size_t) curH];
                if (! curNominal)
                {
                    if (mode != mDrift)
                    {
                        if (c.dr > 0.0 && c.D < 2.0) { c.D = 2.0; recover (0.015); }
                        else if (c.dr != 0.0 && std::abs (c.dr) < 0.0012) recover (0.015);
                    }
                }
            }
            double wl = sumW > 1.0e-9 ? accL / sumW : dL, wr = sumW > 1.0e-9 ? accR / sumW : dR;

            // smoothers
            const double kT = winOn || mode == mDrift ? (mode == mDrift ? kDrift : kFast) : kSlow;
            toneSm += (toneT - toneSm) * kT;
            levSm += (levT - levSm) * kT;
            panSm += (panT - panSm) * kT;
            shapeSm += (shapeT - shapeSm) * (winOn ? kShapeIn : kShapeOut);
            if (attHold > 0) --attHold; else agT = 1.0;
            ag += (agT - ag) * (agT < ag ? kAttDown : attK);

            // tone tilt around 900 Hz
            tlL += tiltC * (wl - tlL); tlR += tiltC * (wr - tlR);
            const double tg = toneSm * 0.0575646273;
            const double gLo = std::exp (-tg), gHi = std::exp (tg);
            wl = tlL * gLo + (wl - tlL) * gHi;
            wr = tlR * gLo + (wr - tlR) * gHi;

            // level, tail shape, attack, stereo offset
            const double g = std::exp ((levSm + shapeSm) * 0.1151292546) * ag;
            const double ang = (clampd (panSm, -1.0, 1.0) + 1.0) * 0.78539816339;
            wl *= g * 1.41421356237 * std::cos (ang);
            wr *= g * 1.41421356237 * std::sin (ang);

            // dry against changed
            eng += (engT - eng) * kEng;
            if (engT == 0.0 && eng < 1.0e-6) eng = 0.0;
            if (engT == 1.0 && eng > 1.0 - 1.0e-6) eng = 1.0;
            double yl, yr;
            if (eng <= 0.0) { yl = dL; yr = dR; }
            else if (eng >= 1.0) { yl = wl; yr = wr; }
            else { yl = dL + eng * (wl - dL); yr = dR + eng * (wr - dR); }

            outGain += (outGainT - outGain) * kGain;
            if (std::abs (outGainT - outGain) < 1.0e-9) outGain = outGainT;
            yl = safe (yl * outGain); yr = safe (yr * outGain);
            delta.process (inL, inR, lat, outGain, yl, yr);
            out[0] = yl; out[1] = yr;

            const double ol = std::abs (yl) + std::abs (yr);
            outLvl = std::max (outLvl * 0.9996, ol);
            inLvl = envIn.v;
            hitPulse *= 0.9995;
        }

        void fillView (View& v) const
        {
            v.level = (float) std::min (1.0, outLvl * 1.6);
            v.in = (float) std::min (1.0, inLvl * 3.0);
            v.hit = (float) hitPulse;
            v.seq = dotSeq;
            v.count = (int) std::min<unsigned> (dotSeq, (unsigned) kDots);
            for (int i = 0; i < v.count; ++i) v.dots[(size_t) i] = dots[(size_t) ((dotSeq - 1u - (unsigned) i) % (unsigned) kDots)];
            const Head& c = hd[(size_t) curH];
            v.cents = (float) (1200.0 * std::log2 (std::max (0.01, 1.0 + c.dr)));
            v.toneDb = (float) toneSm; v.levelDb = (float) levSm; v.pan = (float) panSm;
            v.mode = mode;
            v.latencyMs10 = (int) std::lround (1.0e4 * lat / sr);
        }

    private:
        static constexpr int kCtl = 16;

        struct Head { double D = 0.0, dr = 0.0, gl = 1.0, w = 0.0, wT = 0.0, dw = 1.0; };
        struct Pend { Roll r; int left = 0; };
        struct Wander
        {
            double tgt = 0.0, x1 = 0.0, x2 = 0.0; int left = 0;
            double step (sk::Rng& rng, double tauSamp, int ticks)
            {
                left -= ticks;
                if (left <= 0) { tgt = rng.bip(); left = (int) (tauSamp * rng.range (0.6, 1.4)); }
                const double k = 1.0 - std::exp (-(double) ticks / std::max (1.0, tauSamp * 0.4));
                x1 += (tgt - x1) * k; x2 += (x1 - x2) * k;
                return x2;
            }
        };
        struct Phys { double cents, toneDb, levelDb, slope, pan, timeSamp, attack; };

        static inline double clampd (double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }

        static inline double cubic (const sk::Ring& r, double d)
        {
            const double rp = (double) (r.pos - 1) - d;
            const double fl = std::floor (rp);
            const int i = (int) fl;
            const double f = rp - fl;
            const float* b = r.buf.data();
            const int m = r.mask;
            const double y0 = b[(i - 1) & m], y1 = b[i & m], y2 = b[(i + 1) & m], y3 = b[(i + 2) & m];
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }

        // identity below 0.95, a soft knee up to 0.999
        static inline double safe (double x)
        {
            const double a = std::abs (x);
            if (a <= 0.95) return x;
            const double y = 0.95 + 0.049 * std::tanh ((a - 0.95) / 0.049);
            return x < 0.0 ? -y : y;
        }

        //======================================================================
        void derive()
        {
            const auto P = [this] (int i) { return (double) prm[(size_t) i]; };
            const int oldMode = mode;
            const unsigned oldMask = mask;
            const double oldMin = minDist;
            const int oldCyc = cycN;
            const uint32_t oldSeed = seedV;
            const int oldLat = lat;

            mode = (int) std::lround (P (pMode));
            A = P (pAmount) * 0.01;
            rPitch = P (pPitch); rTone = P (pTone); rLevel = P (pLevel);
            rDecay = P (pDecay) * 0.01; rStereo = P (pStereo) * 0.01; rTime = P (pTiming); rAttack = P (pAttack) * 0.01;
            thr = std::pow (10.0, (2.0 + 18.0 * std::pow (1.0 - P (pSens) * 0.01, 1.6)) / 20.0);   // 1.1: 100% catches nearly every hit (2 dB over the slow envelope), 50% about 8 dB, 0% only the big ones
            holdSamp = (int) (P (pHold) * 0.001 * sr);
            floorLin = std::pow (10.0, P (pFloor) / 20.0);
            minDist = 0.6 * P (pNoRepeat) * 0.01;
            cycN = std::max (2, std::min (kMaxVariants, (int) std::lround (P (pCycle))));
            driftTau = 12.0 * std::pow (0.03, P (pDrift) * 0.01) * sr;
            const int li = std::max (0, std::min (5, (int) std::lround (P (pLook))));
            int L = (int) std::lround (kLookMs[li] * 0.001 * sr);
            if (mode == mDrift) L = std::max (L, (int) std::lround (0.008 * sr));
            lat = L;
            seedV = (uint32_t) std::max (1.0, P (pSeed));
            engT = (A > 0.0 && P (pMix) > 0.0) ? P (pMix) * 0.01 : 0.0;
            outGainT = sk::dbToLin (P (pOutput));
            delta.set (prm[pDelta] > 0.5f);
            attK = 1.0 - std::exp (-1.0 / (0.004 * sr));

            mask = 0;
            if (A > 0.0)
            {
                if (rPitch > 0.0) mask |= 1u << dPitch;
                if (rTone > 0.0) mask |= 1u << dTone;
                if (rLevel > 0.0) mask |= 1u << dLevel;
                if (rDecay > 0.0) mask |= 1u << dDecay;
                if (rStereo > 0.0) mask |= 1u << dPan;
                if (rTime > 0.0) mask |= 1u << dTime;
                if (rAttack > 0.0) mask |= 1u << dAttack;
            }

            if (forceDerive || seedV != oldSeed) { if (! forceDerive) resetRolls(); }
            if (forceDerive || cycN != oldCyc || seedV != oldSeed || mask != oldMask || minDist != oldMin) rebuildVariants();
            if (! forceDerive)
            {
                if (lat != oldLat) latchHeads();
                else if (mode != oldMode && ! curNominal) recover (0.015);
                if (mode != oldMode) { winOn = false; toneT = levT = panT = shapeT = 0.0; }
            }
            forceDerive = false;
        }

        void resetRolls()
        {
            hitIdx = 0; nHist = 0; nPend = 0;
            hist1 = hist2 = Roll();
            rng.seed (mixSeed (seedV ^ 0xa5a5u));
        }

        void rebuildVariants()
        {
            for (int k = 0; k < cycN; ++k)
                variants[(size_t) k] = makeRoll (seedV + 7919u, (uint32_t) k,
                                                 k >= 1 ? &variants[(size_t) k - 1] : nullptr,
                                                 k >= 2 ? &variants[(size_t) k - 2] : nullptr, minDist, mask);
        }

        void latchHeads()
        {
            for (auto& h : hd) h = Head();
            hd[0].D = (double) lat; hd[0].w = hd[0].wT = 1.0;
            curH = 0; curNominal = true;
            nPend = 0;
        }

        Phys physOf (const Roll& r) const
        {
            Phys p;
            p.cents = r.u[dPitch] * rPitch * A;
            p.toneDb = r.u[dTone] * rTone * A;
            p.levelDb = r.u[dLevel] * rLevel * A;
            p.slope = r.u[dDecay] * rDecay * A * 60.0;   // dB per second
            p.pan = r.u[dPan] * rStereo * A;
            p.timeSamp = r.u[dTime] * rTime * A * 0.001 * sr;
            p.attack = 0.5 * (r.u[dAttack] + 1.0) * rAttack * A;
            return p;
        }

        void onHit (double loud)
        {
            const unsigned n = hitIdx++;
            hitPulse = 1.0;
            HitDot dot;
            dot.loud = (float) std::min (1.0, loud * 2.0);
            if (mode == mDrift)
            {
                const Head& c = hd[(size_t) curH];
                dot.cents = (float) (1200.0 * std::log2 (std::max (0.01, 1.0 + c.dr)));
                dot.toneDb = (float) toneT; dot.levelDb = (float) levT; dot.pan = (float) panT;
            }
            else
            {
                Roll r;
                if (mode == mCycle) r = variants[(size_t) (n % (unsigned) cycN)];
                else
                {
                    r = makeRoll (seedV, n, nHist > 0 ? &hist1 : nullptr, nHist > 1 ? &hist2 : nullptr, minDist, mask);
                    hist2 = hist1; hist1 = r; ++nHist;
                }
                lastRollV = r;
                const Phys p = physOf (r);
                dot.cents = (float) p.cents; dot.toneDb = (float) p.toneDb; dot.levelDb = (float) p.levelDb; dot.pan = (float) p.pan;
                const int xf = xfSamples();
                if (nPend >= 4) { for (int k = 0; k < 3; ++k) pend[(size_t) k] = pend[(size_t) k + 1]; --nPend; }
                pend[(size_t) nPend].r = r;
                pend[(size_t) nPend].left = std::max (1, lat - xf - (int) (0.001 * sr));
                ++nPend;
            }
            dots[dotSeq % (unsigned) kDots] = dot;
            ++dotSeq;
        }

        int xfSamples() const { return (int) clampd (0.4 * (double) lat, 0.001 * sr, 0.003 * sr); }

        void switchHead (double D, double dr, double tauSamp, int xf)
        {
            int s = -1;
            for (int i = 0; i < 3; ++i) if (hd[(size_t) i].w <= 0.0 && hd[(size_t) i].wT <= 0.0) { s = i; break; }
            if (s < 0) { s = 0; for (int i = 1; i < 3; ++i) if (hd[(size_t) i].w < hd[(size_t) s].w) s = i; }
            const double xfd = (double) std::max (1, xf);
            for (int i = 0; i < 3; ++i)
            {
                if (i == s) continue;
                hd[(size_t) i].wT = 0.0;
                hd[(size_t) i].dw = std::max (hd[(size_t) i].w, 1.0e-3) / xfd;
            }
            Head h;
            h.D = clampd (D, 0.0, dMax); h.dr = dr;
            h.gl = tauSamp > 0.0 ? std::exp (-1.0 / tauSamp) : 1.0;
            h.w = 0.0; h.wT = 1.0; h.dw = 1.0 / xfd;
            hd[(size_t) s] = h;
            curH = s;
            curNominal = (dr == 0.0 && D == (double) lat);
        }

        void recover (double seconds)
        {
            switchHead ((double) lat, 0.0, 0.0, (int) (seconds * sr));
            curNominal = true;
        }

        void activate (const Roll& r)
        {
            const Phys p = physOf (r);
            toneT = p.toneDb; levT = p.levelDb; panT = p.pan;
            slopeDbPerSamp = p.slope / sr;
            winOn = true; tSince = 0; winPeak = 0.0;
            minWin = (int) (0.05 * sr); maxWin = (int) (0.7 * sr);
            // attack: a dip that lifts as the hit arrives
            const int xf = xfSamples();
            const int actDelay = std::max (1, lat - xf - (int) (0.001 * sr));
            agT = 1.0 - 0.85 * p.attack;
            attHold = std::max (0, lat - (int) (0.001 * sr) - actDelay);
            attK = 1.0 - std::exp (-1.0 / ((0.001 + 0.007 * p.attack) * sr));
            // pitch and timing: a new head
            double D = (double) lat + p.timeSamp;
            if (D < 0.0) D = 0.0;
            double ratio = std::pow (2.0, p.cents / 1200.0);
            double dr = ratio - 1.0, tau = 0.35 * sr;
            if (dr > 0.0)
            {
                const double budget = D - 3.0;
                if (budget < 24.0) dr = 0.0;
                else tau = std::min (tau, 0.9 * budget / dr);
            }
            if (std::abs (dr) < 0.0015) dr = 0.0;
            if (dr == 0.0 && std::abs (D - (double) lat) < 0.5)
            {
                if (! curNominal) recover (0.010);
            }
            else switchHead (D, dr, tau, xf);
        }

        void endWindow()
        {
            winOn = false;
            toneT = levT = panT = shapeT = 0.0;
            if (! curNominal && mode != mDrift) recover (0.015);
        }

        void control()
        {
            if (mode != mDrift) return;
            // Drift: a wander of pitch, tone, level and stereo; the delay stays within its budget
            const double ds = driftTau;
            const double wp = wander[0].step (rng, ds, kCtl), wt = wander[1].step (rng, ds, kCtl);
            const double wlv = wander[2].step (rng, ds, kCtl), wpn = wander[3].step (rng, ds, kCtl);
            toneT = wt * rTone * A; levT = wlv * rLevel * A; panT = wpn * rStereo * A;
            Head& c = hd[(size_t) curH];
            const double Dc = std::max (1.0, (double) lat);
            const double cents = wp * rPitch * A + 60.0 * clampd ((c.D - (double) lat) / Dc, -1.0, 1.0);
            c.dr = std::pow (2.0, cents / 1200.0) - 1.0;
            c.gl = 1.0;
            curNominal = false;
        }

        //======================================================================
        double sr = 48000.0;
        std::array<float, kNumParams> prm {};
        bool forceDerive = true, wasPlaying = false;

        // derived settings
        int mode = 0, cycN = 4, lat = 384, holdSamp = 4800;
        double A = 0.6, rPitch = 200, rTone = 4, rLevel = 3, rDecay = 0.4, rStereo = 0.2, rTime = 2, rAttack = 0.3;
        double thr = 3.0, floorLin = 0.002, minDist = 0.42, driftTau = 48000.0;
        double engT = 1.0, outGainT = 1.0;
        unsigned mask = 0;
        uint32_t seedV = 1;

        // delay line and heads
        sk::Ring rL, rR;
        double dMax = 60000.0;
        std::array<Head, 3> hd {};
        int curH = 0;
        bool curNominal = true;

        // detector
        sk::Env envFast, envSlow, envWin, envIn, envOut;
        int holdLeft = 0;
        std::array<Pend, 4> pend {};
        int nPend = 0;

        // rolls
        unsigned hitIdx = 0, nHist = 0;
        Roll hist1, hist2, lastRollV;
        std::array<Roll, kMaxVariants> variants {};
        sk::Rng rng;
        std::array<Wander, 4> wander {};

        // the hit's window and the smoothed applied values
        bool winOn = false;
        int tSince = 0, minWin = 2400, maxWin = 33600;
        double winPeak = 0.0, slopeDbPerSamp = 0.0;
        double toneT = 0, levT = 0, panT = 0, shapeT = 0, toneSm = 0, levSm = 0, panSm = 0, shapeSm = 0;
        double ag = 1.0, agT = 1.0, attK = 0.01;
        int attHold = 0;
        double tlL = 0, tlR = 0, tiltC = 0.1;
        double kFast = 0.01, kSlow = 0.001, kShapeIn = 0.01, kShapeOut = 0.0001, kDrift = 0.001, kEng = 0.01, kAttDown = 0.04, kGain = 0.001;
        double eng = 0.0, outGain = 1.0;
        int ctl = 0;

        // view
        std::array<HitDot, kDots> dots {};
        unsigned dotSeq = 0;
        double hitPulse = 0.0, outLvl = 0.0, inLvl = 0.0;

        sk::Delta delta;
    };
}
