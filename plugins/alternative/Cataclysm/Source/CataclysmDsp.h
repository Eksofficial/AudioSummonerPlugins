#pragma once

// Cataclysm engine (plain C++, no JUCE).
//
//   in -> mono -> low-pass (Detect, 4th order) -> pitch tracker (YIN on a 4 kHz copy) and, with Follow Source = Low Band, the level reader
//   level   a rectifier follower (Attack, Release) -> dB -> a window above the Threshold -> Curve -> Follow blends it with a plain gate.
//           Hits (a fast follower jumping over a slow one) fire the Hit Drop and the Boom.
//   pitch   tracked (median of three, held through silence) or the fixed Note -> Transpose -> Quantize -> folded by octaves into
//           Floor .. Floor * 2^Span -> Glide (in log pitch) -> Hit Drop.
//   voice   ten Types (Pure Sub, Saw Stack, Pulse Wall, Reese, FM Growl, Wavetable, Throat Choir, Iron, Rumble, Boom).
//   body    Type -> 4-pole low-pass (opens with the level) -> Drive (six kinds) -> Top Cut -> DC block
//   sub     a clean sine (optionally an octave down) added after the Drive, so it stays pure
//   split   at 140 Hz: the lows stay mono; the highs get a chorus (Width) and a dark 8-line reverb (Cavern)
//   Slam    the kit's three-band squash on the bass; then your dry sound (delayed with the Look-ahead, optional low cut), a bass-safe limiter.
//
// Look-ahead delays the level and the hits (and the dry sound) while the pitch tracker is not delayed, so the pitch of a note is known
// when the bass for it starts.
//
// View: level, pitch, note, confidence, hits, gain reduction, a 160-point min/max trace of the output (about 8 s).

#include "SkDsp.h"
#include "SkSlam.h"
#include "SkSpatial.h"
#include "CataclysmParams.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace cat
{
    constexpr int kScope = 160;

    struct SinTab
    {
        float t[2050];
        SinTab() { for (int i = 0; i < 2050; ++i) t[i] = (float) std::sin (sk::twoPi * i / 2048.0); }
    };
    inline const SinTab kSin;

    inline double sinT (double p)
    {
        p -= std::floor (p);
        const double x = p * 2048.0;
        const int i = (int) x;
        const double f = x - i;
        return kSin.t[i] + (kSin.t[i + 1] - kSin.t[i]) * f;
    }

    inline double blep (double p, double dt)
    {
        if (p < dt) { p /= dt; return p + p - p * p - 1.0; }
        if (p > 1.0 - dt) { p = (p - 1.0) / dt; return p * p + p + p + 1.0; }
        return 0.0;
    }
    inline double sawB (double p, double dt) { return 2.0 * p - 1.0 - blep (p, dt); }
    inline double wrap1 (double p) { return p - std::floor (p); }

    inline double hzToMidi (double f) { return 69.0 + 12.0 * std::log2 (std::max (f, 1.0) / 440.0); }
    inline double midiToHz (double m) { return 440.0 * std::pow (2.0, (m - 69.0) / 12.0); }

    //==========================================================================
    // YIN on a copy of the low band, decimated to about 4 kHz. Feeds a median of the last three estimates.
    struct Tracker
    {
        static constexpr int N = 1024, W = 320, Hop = 80;

        void prepare (double sr)
        {
            dec = std::max (1, (int) std::lround (sr / 4000.0));
            dsr = sr / dec;
            maxLag = std::min (N - W - 2, (int) (dsr / 22.0));
            setDetect (sr, detectHz, true);
            reset();
        }
        void setDetect (double sr, double hz, bool force = false)
        {
            if (! force && hz == detectHz) return;
            detectHz = hz;
            lp[0].lowpass (sr, hz, 0.7071); lp[1].lowpass (sr, hz, 0.7071);
            minLag = std::max (4, (int) (dsr / hz));
        }
        void reset()
        {
            buf.fill (0.0f); pos = 0; acc = 0; accSum = 0.0; hop = 0;
            f0 = 0.0; conf = 0.0; voiced = false; hn = 0; fMed = 0.0;
            lp[0].reset(); lp[1].reset();
        }
        inline double filter (double in) { return lp[1].process (lp[0].process (in)); }
        inline void push (double low)
        {
            accSum += low;
            if (++acc >= dec)
            {
                buf[(size_t) pos] = (float) (accSum / dec);
                pos = (pos + 1) & (N - 1);
                acc = 0; accSum = 0.0;
                if (++hop >= Hop) { hop = 0; analyse(); }
            }
        }

        double f0 = 0.0, fMed = 0.0, conf = 0.0, thr = 0.18, detectHz = 500.0;
        bool voiced = false;

    private:
        void analyse()
        {
            const int len = W + maxLag;
            double e = 0.0;
            for (int j = 0; j < len; ++j)
            {
                x[(size_t) j] = buf[(size_t) ((pos - len + j) & (N - 1))];
                if (j < W) e += x[(size_t) j] * x[(size_t) j];
            }
            if (e / W < 1.0e-8) { voiced = false; return; }

            double running = 0.0;
            cmnd[0] = 1.0;
            for (int t = 1; t <= maxLag; ++t)
            {
                double d = 0.0;
                for (int j = 0; j < W; ++j) { const double df = x[(size_t) j] - x[(size_t) (j + t)]; d += df * df; }
                running += d;
                cmnd[(size_t) t] = running > 1.0e-12 ? d * t / running : 1.0;
            }
            int best = -1;
            for (int t = minLag; t < maxLag; ++t)
                if (cmnd[(size_t) t] < thr)
                {
                    best = t;
                    while (best + 1 < maxLag && cmnd[(size_t) (best + 1)] < cmnd[(size_t) best]) ++best;
                    break;
                }
            if (best < 0) { voiced = false; return; }

            double tau = best;
            if (best > 1 && best < maxLag)
            {
                const double a = cmnd[(size_t) (best - 1)], b = cmnd[(size_t) best], c = cmnd[(size_t) (best + 1)];
                const double den = a - 2.0 * b + c;
                if (std::abs (den) > 1.0e-9) tau += sk::clampd (0.5 * (a - c) / den, -1.0, 1.0);
            }
            f0 = dsr / tau;
            conf = 1.0 - cmnd[(size_t) best];
            voiced = true;

            // median of the last three, in log pitch
            hist[(size_t) (hn % 3)] = std::log2 (f0);
            ++hn;
            if (hn >= 3)
            {
                double a = hist[0], b = hist[1], c = hist[2];
                const double med = std::max (std::min (a, b), std::min (std::max (a, b), c));
                fMed = std::pow (2.0, med);
            }
            else fMed = f0;
        }

        sk::Biquad lp[2];
        std::array<float, N> buf {};
        std::array<double, N> x {}, cmnd {};
        double hist[3] = { 0, 0, 0 };
        double accSum = 0.0, dsr = 4000.0;
        int pos = 0, acc = 0, hop = 0, dec = 12, minLag = 8, maxLag = 180, hn = 0;
    };

    //==========================================================================
    // One band of the subharmonic generator (1.7.0): the band of the input is turned into a square at the input's frequency, divided down by octaves with
    // flip-flops until it is no higher than E1 (41.2 Hz), and low-passed into a sine-like sub. It stays locked to the input without a pitch tracker.
    struct SubBand
    {
        sk::Biquad f1, f2, o1, o2;
        double sr = 48000.0, peak = 0.0, act = 0.0, fEst = 0.0, out = 0.0;
        long cnt = 0;
        bool hi = false, ff[3] = { false, false, false };
        void prepare (double sampleRate) { sr = sampleRate; o1.lowpass (sr, 60.0, 0.7071); o2.lowpass (sr, 60.0, 0.7071); }
        void reset() { f1.reset(); f2.reset(); o1.reset(); o2.reset(); peak = act = fEst = out = 0.0; cnt = 0; hi = false; ff[0] = ff[1] = ff[2] = false; }
        void lowband (double hz) { f1.lowpass (sr, hz, 0.7071); f2.lowpass (sr, hz, 0.7071); }
        void bandband (double hz) { f1.bandpass (sr, hz, 0.7); f2.bandpass (sr, hz * 1.2, 0.7); }
        inline double run (double x)
        {
            const double y = f2.process (f1.process (x));
            const double a = std::abs (y);
            peak = std::max (a, peak * 0.9997);
            act += (a - act) * 0.002;
            const double thr = 0.12 * peak;
            ++cnt;
            if (! hi && y > thr && peak > 1.0e-4)
            {
                hi = true;
                if (cnt > 0)
                {
                    const double f = sr / (double) cnt;
                    if (f > 15.0 && f < 500.0) fEst = fEst <= 0.0 ? f : fEst + (f - fEst) * 0.5;
                }
                cnt = 0;
                ff[0] = ! ff[0];
                if (ff[0]) { ff[1] = ! ff[1]; if (ff[1]) ff[2] = ! ff[2]; }
            }
            else if (hi && y < -thr) hi = false;
            // how many octaves down to be at or under E1
            int n = 0;
            if (fEst > 41.2) n = std::min(3, (int) std::ceil (std::log2 (fEst / 41.2)));
            const bool st = n == 0 ? hi : ff[n - 1];
            const double g = std::min (1.0, std::max (0.0, (act - 0.0004) / 0.003));
            out = o2.process (o1.process ((st ? 1.0 : -1.0) * g));
            return out;
        }
    };

    class Dsp
    {
    public:
        struct View
        {
            float level = 0.0f, envDb = -90.0f, pitchHz = 0.0f, midi = 0.0f, conf = 0.0f, gr = 1.0f, outLevel = 0.0f, dropNow = 0.0f, boom = 0.0f;
            float actA = 0.0f, actB = 0.0f;   // how much each subharmonic band is working
            bool voiced = false, tracking = true;
            int hits = 0, type = 0, scopePos = 0;
            std::array<float, 2 * kScope> scope {};
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            trk.prepare (sr);
            lim.prepareBassSafe (sr);
            slam.prepare (sr);
            fdn.prepare (sr, 2.5, 777u);
            lRing.init ((int) (0.12 * sr) + 64);
            tRing.init ((int) (0.12 * sr) + 64);
            dryRing[0].init ((int) (0.12 * sr) + 64);
            dryRing[1].init ((int) (0.12 * sr) + 64);
            chRing.init ((int) (0.06 * sr) + 64);
            buildTables();
            scopeStep = std::max (1, (int) (sr / 80.0));
            dcC = std::exp (-sk::twoPi * 8.0 / sr);
            cL = 1.0 - sk::timeCoef (0.0015, sr);
            cLo.lowpass (sr, 140.0, 0.7071);
            subA.prepare (sr); subB.prepare (sr);
            reseed();
            reset();
            applied = false; gPrimed = false;
        }

        void reset()
        {
            trk.reset(); lim.reset(); slam.reset(); fdn.reset();
            lRing.clear(); tRing.clear(); dryRing[0].clear(); dryRing[1].clear(); chRing.clear();
            for (auto& b : flt) b.reset();
            for (auto& b : bp) b.reset();
            for (auto& b : dryHp) b.reset();
            cLo.reset(); toneBq.reset();
            subA.reset(); subB.reset(); for (auto& b : duckLp) b.reset(); for (auto& b : duckHp) b.reset(); for (auto& b : trigBp) b.reset();
            tFast = tSlow = 0.0; duckEnv = 0.0; hitT = 1.0e9; decEnv = 0.0; hitG = 1.0;
            env = eFast = eSlow = peakRef = 0.0; Lsm = 0.0; gateOpen = false; hold = 0;
            ph = phS = phB = phC = 0.0; phR = phP1 = phP2 = phM1 = phM2 = 0.0; lfo1 = lfo2 = 0.0; chPh1 = chPh2 = 0.0;
            dropEnv = 0.0; boomEnv = 0.0; clickEnv = 0.0; hitAmp = 0.5;
            lastMidi = 33.0; lf = std::log2 (midiToHz (33.0));
            brown = 0.0; dcXb = dcYb = 0.0; ctl = 0;
            outPk = 0.0; scopeMin = scopeMax = 0.0; scopeCnt = 0; scopeWr = 0; hits = 0;
            scopeArr.fill (0.0f);
            Lcur = 0.0; lastOut = 0.0; peakView = 0.0;
        }

        int getLatencySamples() const { return lookSamples + lim.latency(); }
        int maxLatencySamples() const { return (int) (kLookSecs[3] * sr) + 1 + lim.latency(); }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) { reseed(); }
        void command (int) {}
        void setTransport (double, double, bool) {}

        void setParams (const float* v)
        {
            if (applied && std::memcmp (v, last, sizeof (float) * kNumParams) == 0) return;
            std::memcpy (last, v, sizeof (float) * kNumParams);
            applied = true;
            for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = v[i];

            type = juce_clamp ((int) std::lround (p[pType]), 0, kNumTypes - 1);
            gBass = std::pow (p[pBass] * 0.01, 1.2) * 0.85;
            gSub = std::pow (p[pSub] * 0.01, 1.2) * 0.6;
            shape = p[pShape] * 0.01;
            follow = p[pFollow] * 0.01;
            detune = p[pDetune] * 0.01;
            width = p[pWidth] * 0.01;
            cavern = p[pCavern] * 0.01;
            gDry = p[pDry] * 0.01;
            const double dr = p[pDrive] * 0.01;
            driveAmt = dr;
            driveG = 1.0 + 29.0 * std::pow (dr, 1.6);
            driveNorm = 1.0 / std::tanh (driveG * 0.7);
            distMode = (int) std::lround (p[pDistMode]);
            gOut = sk::dbToLin (p[pOutput]);
            if (! gPrimed) { gOutS = gOut; gBassS = gBass; gSubS = gSub; gDryS = gDry; widthS = width; cavernS = cavern; gPrimed = true; }
            lim.setCeiling (sk::dbToLin (p[pCeiling]));
            lookSamples = (int) (kLookSecs[juce_clamp ((int) std::lround (p[pLook]), 0, 3)] * sr);

            trk.thr = 0.28 - 0.2 * (p[pConfidence] * 0.01);
            {
                const int rg = juce_clamp ((int) std::lround (p[pRange]), 0, 3);
                detectHz = rg == 0 ? (double) p[pDetect] : kRangeDetect[rg];
                trk.setDetect (sr, detectHz);
                const double fa = std::min (300.0, std::max (60.0, detectHz));
                subA.lowband (fa); subB.bandband (fa * 2.0);
                subSrc = juce_clamp ((int) std::lround (p[pSubSrc]), 0, 2);
                const double dk = std::max (1.0, (double) p[pDuckRel]) * 0.001;
                duckAmt = p[pDuck] * 0.01; rDk = 1.0 - sk::timeCoef (dk, sr); aDk = 1.0 - sk::timeCoef (0.003, sr);
                for (auto& b : duckLp) b.lowpass (sr, p[pDuckFreq], 0.7071);
                for (auto& b : duckHp) b.highpass (sr, p[pDuckFreq], 0.7071);
                trigOn = p[pTrigOn] > 0.5;
                trigThrLin = sk::dbToLin (p[pTrigThr]);
                const double tw = std::max (0.3, (double) p[pTrigWidth]);
                const double tq = 1.0 / (2.0 * std::sinh (0.34657359 * tw));   // octave bandwidth to Q
                for (auto& b : trigBp) b.bandpass (sr, p[pTrigFreq], std::max (0.2, tq));
                hitAtkS = p[pHitAtk] * 0.001 * sr; hitSus = p[pHitSus] * 0.01;
                hitC = std::exp (-6.9 / (std::max (30.0, (double) p[pHitDec]) * 0.001 * sr));
            }

            const double aS = p[pAttack] * 0.001, rS = p[pRelease] * 0.001;
            pkC = std::exp (-1.0 / (8.0 * sr));
            aC = 1.0 - sk::timeCoef (aS, sr);
            rC = 1.0 - sk::timeCoef (rS, sr);
            fastA = 1.0 - sk::timeCoef (0.001, sr); fastR = 1.0 - sk::timeCoef (0.015, sr);
            slowA = 1.0 - sk::timeCoef (0.025, sr); slowR = 1.0 - sk::timeCoef (0.120, sr);
            thrDb = p[pThresh];
            thrLin = sk::dbToLin (thrDb);
            winDb = p[pWindow];
            curveExp = std::pow (2.0, (50.0 - p[pCurve]) / 25.0);
            hitRatio = 1.2 + (1.0 - p[pHitSens] * 0.01) * 2.0;
            dropSt = p[pDrop];
            dropC = sk::timeCoef (p[pDropTime] * 0.001, sr);
            boomTail = 0.08 + shape * shape * 1.6;
            boomC = std::exp (-6.9 / (boomTail * sr));
            clickC = sk::timeCoef (0.006, sr);

            fFloor = p[pFloor];
            fCeil = fFloor * std::pow (2.0, p[pSpan]);
            glideS = p[pGlide] * 0.001;

            const double q2 = 0.5 + p[pReso] * 0.01 * 8.0;
            filtQ = q2;
            filtComp = 1.0 / (1.0 + 0.18 * (q2 - 0.7));
            toneBq.lowpass (sr, p[pTone], 0.7071);

            fdn.set (1.0 + 1.2 * std::min (1.0, p[pCavTime] / 6.0), p[pCavTime], 2200.0, 1.0);
            slam.set (p[pSlam] * 0.01, 0.6 * p[pSlam] * 0.01, 0.5 * p[pSlam] * 0.01, 0.8 * p[pSlam] * 0.01);

            dryHpOn = p[pDryLows] > 21.0;
            if (dryHpOn) for (auto& b : dryHp) b.highpass (sr, p[pDryLows], 0.7071);
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double x = 0.5 * (inL + inR);

            // detection
            const double low = trk.filter (x);
            const bool tracking = p[pTrack] > 0.5;
            if (tracking) trk.push (low);
            const double det = p[pFollowSrc] > 0.5 ? x : low;
            const double a = std::abs (det);
            env += (a - env) * (a > env ? aC : rC);
            peakRef = std::max (env, peakRef * pkC);   // the loudest the input has been lately (about 8 s): the level is measured against it
            eFast += (a - eFast) * (a > eFast ? fastA : fastR);
            eSlow += (a - eSlow) * (a > eSlow ? slowA : slowR);
            if (trigOn)
            {
                const double ta = std::abs (trigBp[1].process (trigBp[0].process (x)));
                tFast += (ta - tFast) * (ta > tFast ? fastA : fastR);
                tSlow += (ta - tSlow) * (ta > tSlow ? slowA : slowR);
            }
            const double shA = subA.run (low), shB = subB.run (x);   // the subharmonic bands (read before the pitch tracker's own low-pass)

            double trig = 0.0;
            if (--ctl <= 0) { ctl = kCtl; trig = control(); }

            Lsm += (Ltarget - Lsm) * cL;
            lRing.push (Lsm);
            tRing.push (trig);
            const double Ld = lRing.readInt (lookSamples);
            const double td = tRing.readInt (lookSamples);

            // hits (delayed with the level)
            if (td > 0.5)
            {
                hitAmp = sk::clampd (Ld, 0.25, 1.0);
                dropEnv = 1.0;
                boomEnv = 1.0;
                clickEnv = 1.0;
                hitT = 0.0; decEnv = 1.0;
                ++hits;
            }
            dropEnv *= dropC; boomEnv *= boomC; clickEnv *= clickC;
            if (dropEnv < 1.0e-5) dropEnv = 0.0;
            if (boomEnv < 1.0e-5) boomEnv = 0.0;

            // pitch of this sample
            const double dropNow = (type == tBoom ? std::max (dropSt, 10.0) : dropSt) * dropEnv;
            const double f = std::pow (2.0, lf + dropNow / 12.0);
            double L = type == tBoom ? boomEnv * (0.4 + 0.6 * hitAmp) : Ld;
            if (hitSus < 0.999)
            {
                // the shape of every hit: swell over Hit Attack, fall over Hit Decay to the Hit Sustain level
                if (hitT < hitAtkS) hitG = hitAtkS > 0.0 ? hitT / hitAtkS : 1.0;
                else { decEnv *= hitC; hitG = hitSus + (1.0 - hitSus) * decEnv; }
                hitT += 1.0;
                L *= hitG;
            }
            else hitG = 1.0;
            Lcur = L;

            const double body = gen (f, L) * L;
            // the sub: a clean sine
            phS += f * (p[pSubOct] > 0.5 ? 0.5 : 1.0) / sr;
            phS -= std::floor (phS);
            {   // the gains glide to a new setting (about 7 ms): a jump from the host or a preset step steps the bass (27 times the signal's own step on Output)
                constexpr double kG = 0.0033;
                gOutS += (gOut - gOutS) * kG; gBassS += (gBass - gBassS) * kG; gSubS += (gSub - gSubS) * kG;
                gDryS += (gDry - gDryS) * kG; widthS += (width - widthS) * kG; cavernS += (cavern - cavernS) * kG;
            }
            const double oscSub = sinT (phS) * L * gSubS;
            const double shSub = (shA + shB) * 0.6 * L * gSubS * 1.2;
            const double sub = subSrc == 0 ? oscSub : (subSrc == 1 ? shSub : 0.7 * oscSub + 0.7 * shSub);

            // body -> filter -> drive -> top cut -> DC block
            double y = flt[1].process (flt[0].process (body)) * filtComp;
            y = distort (y);
            y = toneBq.process (y);
            const double yd = y - dcXb + dcC * dcYb; dcXb = y; dcYb = yd; y = yd * gBassS;

            const double bass = y + sub;

            // lows mono, highs wide
            const double lo = cLo.process (bass), hi = bass - lo;
            chRing.push (hi);
            chPh1 += 0.23 / sr; chPh2 += 0.31 / sr;
            if (chPh1 >= 1.0) chPh1 -= 1.0;
            if (chPh2 >= 1.0) chPh2 -= 1.0;
            const double depth = (0.002 + 0.004 * widthS) * sr;
            const double dL = chRing.read (0.013 * sr + depth * sinT (chPh1)), dR = chRing.read (0.016 * sr + depth * sinT (chPh2 + 0.25));
            const double mixW = 0.5 * widthS;
            double hL = hi * (1.0 - mixW) + 0.75 * mixW * dL, hR = hi * (1.0 - mixW) + 0.75 * mixW * dR;
            double cvL = 0.0, cvR = 0.0;
            fdn.process (hi, cvL, cvR);
            double bL = lo + hL + cavernS * 0.9 * cvL, bR = lo + hR + cavernS * 0.9 * cvR;
            slam.process (bL, bR);

            // your own sound, delayed with the look-ahead
            dryRing[0].push (inL); dryRing[1].push (inR);
            double dl = dryRing[0].readInt (lookSamples), dr = dryRing[1].readInt (lookSamples);
            if (dryHpOn) { dl = dryHp[0].process (dl); dr = dryHp[1].process (dr); }
            if (duckAmt > 0.0)
            {
                // the dry lows give way to the bass (1.7.0): below Duck Below they are turned down by as much bass as is playing
                const double ab = std::abs (bass);
                duckEnv += (ab - duckEnv) * (ab > duckEnv ? aDk : rDk);
                const double dg = 1.0 - duckAmt * std::min (1.0, duckEnv * 12.0);
                // a Linkwitz-Riley split (two Butterworth stages each side), so the part that gives way is really below Duck Below
                const double ll = duckLp[1].process (duckLp[0].process (dl)), lr = duckLp[3].process (duckLp[2].process (dr));
                const double hl = duckHp[1].process (duckHp[0].process (dl)), hr = duckHp[3].process (duckHp[2].process (dr));
                dl = hl + ll * dg; dr = hr + lr * dg;
            }

            double io[2] = { (bL + dl * gDryS) * gOutS, (bR + dr * gDryS) * gOutS };
            lim.process (io, 2);
            out[0] = io[0]; out[1] = io[1];
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;

            // the trace
            const double m = 0.5 * (io[0] + io[1]);
            scopeMin = std::min (scopeMin, m); scopeMax = std::max (scopeMax, m);
            outPk = std::max (outPk * 0.9995, std::abs (m));
            if (++scopeCnt >= scopeStep)
            {
                scopeCnt = 0;
                scopeArr[(size_t) (2 * scopeWr)] = (float) scopeMin; scopeArr[(size_t) (2 * scopeWr + 1)] = (float) scopeMax;
                scopeWr = (scopeWr + 1) % kScope;
                scopeMin = scopeMax = 0.0;
            }
        }

        void fillView (View& v) const
        {
            v.level = (float) Lcur;
            v.envDb = (float) envDbNow;
            v.pitchHz = (float) std::pow (2.0, lf);
            v.midi = (float) hzToMidi (std::pow (2.0, lf));
            v.conf = (float) trk.conf;
            v.voiced = trk.voiced;
            v.tracking = p[pTrack] > 0.5;
            v.gr = (float) lim.gainReduction();
            v.outLevel = (float) outPk;
            v.dropNow = (float) dropEnv;
            v.boom = (float) boomEnv;
            v.actA = (float) std::min (1.0, subA.act * 12.0); v.actB = (float) std::min (1.0, subB.act * 12.0);
            v.hits = hits;
            v.type = type;
            v.scopePos = scopeWr;
            v.scope = scopeArr;
        }

    private:
        static constexpr int kCtl = 16;
        static constexpr double kMaxHz = 41.2034;   // E1: the bass never goes above it
        static int juce_clamp (int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

        void reseed()
        {
            sk::Rng r; r.seed (90210u);
            for (auto& s : stackPh) s = r.uni();
            rng.seed (4242u);
        }

        void buildTables()
        {
            struct H { int n; double a, ph; };
            const std::vector<std::vector<H>> defs =
            {
                { { 1, 1.0, 0 } },
                { { 1, 1.0, 0 }, { 3, -1.0 / 9, 0 }, { 5, 1.0 / 25, 0 }, { 7, -1.0 / 49, 0 }, { 9, 1.0 / 81, 0 }, { 11, -1.0 / 121, 0 } },
                { { 1, 1, 0 }, { 2, 0.5, 0 }, { 3, 0.333, 0 }, { 4, 0.25, 0 }, { 5, 0.2, 0 }, { 6, 0.167, 0 }, { 7, 0.143, 0 }, { 8, 0.125, 0 }, { 9, 0.111, 0 }, { 10, 0.1, 0 }, { 12, 0.083, 0 }, { 14, 0.071, 0 } },
                { { 1, 1, 0 }, { 3, 0.333, 0 }, { 5, 0.2, 0 }, { 7, 0.143, 0 }, { 9, 0.111, 0 }, { 11, 0.091, 0 }, { 13, 0.077, 0 } },
                { { 1, 1, 0 }, { 3, 0.7, 0 }, { 5, 0.55, 0 }, { 7, 0.45, 0 }, { 9, 0.3, 0 }, { 11, 0.2, 0 } },
                { { 1, 0.5, 0 }, { 2, 0.8, 0 }, { 3, 1.0, 0 }, { 4, 0.9, 0 }, { 5, 0.5, 0 }, { 6, 0.25, 0 }, { 7, 0.1, 0 } },
                { { 1, 1, 0 }, { 2, 0.7, 0 }, { 4, 0.7, 0 }, { 8, 0.5, 0 }, { 16, 0.3, 0 } },
                { { 1, 1, 0 }, { 3, 0.5, 1.3 }, { 5, 0.7, 2.6 }, { 6, 0.5, 3.9 }, { 9, 0.6, 5.2 }, { 11, 0.3, 0.7 }, { 13, 0.4, 2.0 } },
            };
            for (size_t t = 0; t < 8; ++t)
            {
                auto& tb = tables[t];
                tb.assign (2049, 0.0f);
                double pk = 1.0e-9;
                for (int i = 0; i < 2048; ++i)
                {
                    double s = 0.0;
                    for (auto& h : defs[t]) s += h.a * std::sin (sk::twoPi * (double) h.n * (double) i / 2048.0 + h.ph);
                    tb[(size_t) i] = (float) s;
                    pk = std::max (pk, std::abs (s));
                }
                for (int i = 0; i < 2048; ++i) tb[(size_t) i] = (float) (tb[(size_t) i] / pk);
                tb[2048] = tb[0];
            }
        }

        inline double tableRead (double pos, double phase) const
        {
            pos = sk::clampd (pos, 0.0, 6.9999);
            const int i0 = (int) pos;
            const double fr = pos - i0;
            phase -= std::floor (phase);
            const double x = phase * 2048.0;
            const int i = (int) x;
            const double f = x - i;
            const auto& A = tables[(size_t) i0]; const auto& B = tables[(size_t) i0 + 1];
            const double a = A[(size_t) i] + (A[(size_t) i + 1] - A[(size_t) i]) * f;
            const double b = B[(size_t) i] + (B[(size_t) i + 1] - B[(size_t) i]) * f;
            return a + (b - a) * fr;
        }

        // quantise a MIDI pitch
        double quantise (double m) const
        {
            const int q = (int) std::lround (p[pQuant]);
            if (q == qOff) return m;
            if (q == qChromatic) return std::round (m);
            static const int major[] = { 0, 2, 4, 5, 7, 9, 11 }, minor[] = { 0, 2, 3, 5, 7, 8, 10 }, penta[] = { 0, 3, 5, 7, 10 }, fifths[] = { 0, 7 }, oct[] = { 0 };
            const int* set = major; int n = 7;
            if (q == qMinor) { set = minor; n = 7; }
            else if (q == qPenta) { set = penta; n = 5; }
            else if (q == qFifths) { set = fifths; n = 2; }
            else if (q == qOctaves) { set = oct; n = 1; }
            const int key = (int) std::lround (p[pKey]);
            const int c = (int) std::lround (m);
            double best = m; double bd = 1.0e9;
            for (int cand = c - 12; cand <= c + 12; ++cand)
            {
                const int pc = ((cand - key) % 12 + 12) % 12;
                bool ok = false;
                for (int k = 0; k < n; ++k) if (set[k] == pc) ok = true;
                if (ok && std::abs ((double) cand - m) < bd) { bd = std::abs ((double) cand - m); best = cand; }
            }
            return best;
        }

        // every kCtl samples: the level, the hits, the pitch, the filter. Returns 1 when a hit fired.
        double control()
        {
            const double dt = (double) kCtl / sr;
            envDbNow = 20.0 * std::log10 (env + 1.0e-9);
            if (! gateOpen && envDbNow > thrDb) gateOpen = true;
            else if (gateOpen && envDbNow < thrDb - 4.0) gateOpen = false;

            // 1.6.0: the level follows the AMPLITUDE of the input (a half-amplitude input gives half the bass at Curve 50), measured against the loudest the
            // input has been lately, with the Window as the floor below it (before, it was a straight line in dB across the Window, so a 6 dB drop moved the level by a fifth)
            const double top = std::max (peakRef, thrLin * 3.0);
            const double flo = std::pow (10.0, -std::max (winDb, 1.0) / 20.0);
            const double prop = std::pow (sk::clampd ((env / top - flo) / (1.0 - flo), 0.0, 1.0), curveExp);
            Ltarget = gateOpen ? (1.0 - follow) + follow * prop : 0.0;

            double trig = 0.0;
            if (hold > 0) hold -= kCtl;
            if (hold <= 0 && (trigOn ? (tFast > tSlow * hitRatio && tFast > trigThrLin) : (gateOpen && eFast > eSlow * hitRatio && eFast > thrLin)))
            {
                trig = 1.0;
                hold = (int) (0.07 * sr);
            }

            // pitch
            double midi = lastMidi;
            if (p[pTrack] > 0.5)
            {
                if (trk.voiced && gateOpen) { lastMidi = hzToMidi (trk.fMed); midi = lastMidi; }
            }
            else midi = p[pNote];
            midi = quantise (midi);
            double f = midiToHz (midi);
            // the bass never goes above E1 (41.2 Hz). Fold into the range first (the Floor and Span, never above E1), and only then transpose,
            // so Transpose is not undone by the fold (1.5.0 transposed first, and the fold put an octave shift straight back); a result above E1 drops by octaves
            const double ceilHz = std::min (fCeil, kMaxHz), floorHz = std::min (fFloor, ceilHz * 0.5);   // at least an octave, so every note name has a place in it
            if (p[pFold] > 0.5)
            {
                int guard = 0;
                while (f > ceilHz * 1.003 && guard++ < 12) f *= 0.5;
                while (f < floorHz && guard++ < 24) f *= 2.0;
                if (f > ceilHz) f = ceilHz;
            }
            f *= std::pow (2.0, p[pTranspose] / 12.0);
            { int guard = 0; while (f > kMaxHz && guard++ < 12) f *= 0.5; while (f < 18.0 && guard++ < 24) f *= 2.0; }
            f = sk::clampd (f, 18.0, kMaxHz);
            const double target = std::log2 (f);
            if (glideS <= 0.001) lf = target;
            else lf += (target - lf) * (1.0 - std::exp (-dt / (glideS * 0.45)));

            // the filter
            const double fc = sk::clampd (p[pCutoff] * std::pow (2.0, p[pFiltFollow] * 0.01 * 4.0 * Lsm), 30.0, 12000.0);
            flt[0].lowpass (sr, fc, 0.7071);
            flt[1].lowpass (sr, fc, filtQ);

            // the type's own tables
            const double fNow = std::pow (2.0, lf);
            if (type == tRumble)
            {
                const double q1 = 2.0 + shape * 28.0;
                bp[0].bandpass (sr, fNow, q1);
                bp[1].bandpass (sr, fNow * 2.0, 1.5 + shape * 10.0);
                rumbleGain = 0.9 + 0.55 * std::sqrt (q1);
            }
            else if (type == tChoir)
            {
                const double fc2 = 120.0 + shape * shape * 800.0 + Lsm * 150.0;
                const double bw = 0.4 * fc2;
                const int nh = std::min (kHarm, std::max (4, (int) (5000.0 / fNow)));
                double sumSq = 0.0;
                for (int n = 1; n <= kHarm; ++n)
                {
                    double am = 0.0;
                    if (n <= nh)
                    {
                        const double hz = n * fNow, z = (hz - fc2) / bw;
                        am = std::pow ((double) n, -0.9) * (1.0 + 5.0 * std::exp (-0.5 * z * z));
                    }
                    choirAmp[(size_t) (n - 1)] = am;
                    sumSq += am * am;
                }
                const double sc = 0.85 / std::sqrt (std::max (sumSq, 1.0e-9));
                for (auto& am : choirAmp) am *= sc;
            }
            return trig;
        }

        // one sample of the Type at frequency f (peak about 0.7..1)
        inline double gen (double f, double L)
        {
            const double inc = f / sr;
            ph += inc; ph -= std::floor (ph);
            switch (type)
            {
                case tPure:
                {
                    const double k = 1.0 + shape * 6.0;
                    double y = std::tanh (k * sinT (ph)) / std::tanh (k);
                    if (detune > 0.01)
                    {
                        phB += inc * (1.0 + detune * 0.02); phB -= std::floor (phB);
                        y = 0.6 * y + 0.5 * sinT (phB);
                    }
                    return 0.9 * y;
                }
                case tStack:
                {
                    const double nv = 1.0 + shape * 6.0;
                    const double spread = detune * 55.0;
                    static const double off[7] = { 0.0, -1.0, 1.0, -2.0, 2.0, -3.0, 3.0 };
                    double s = 0.0, w2 = 0.0;
                    for (int i = 0; i < 7; ++i)
                    {
                        const double w = sk::clampd (nv - i, 0.0, 1.0);
                        if (w <= 0.0) continue;
                        const double d = inc * std::pow (2.0, off[i] * spread / 1200.0);
                        double& q = stackPh[(size_t) i];
                        q += d; q -= std::floor (q);
                        s += w * sawB (q, d);
                        w2 += w * w;
                    }
                    return s * 0.9 / std::max (1.0, std::sqrt (w2));
                }
                case tPulse:
                {
                    lfo1 += 0.31 / sr; lfo1 -= std::floor (lfo1);
                    const double pwm = sinT (lfo1) * detune * 0.25;
                    const double wA = sk::clampd (0.5 - 0.45 * shape + pwm, 0.04, 0.5);
                    const double wB = sk::clampd (0.5 - 0.45 * shape - pwm, 0.04, 0.5);
                    const double incB = inc * std::pow (2.0, detune * 40.0 / 1200.0);
                    phB += incB; phB -= std::floor (phB);
                    const double a = sawB (ph, inc) - sawB (wrap1 (ph + wA), inc);
                    const double b = sawB (phB, incB) - sawB (wrap1 (phB + wB), incB);
                    return 0.5 * (a + b) * 0.8;
                }
                case tReese:
                {
                    lfo1 += 0.37 / sr; lfo1 -= std::floor (lfo1);
                    const double cents = (3.0 + detune * 30.0) * (1.0 + shape * 0.9 * sinT (lfo1));
                    const double iu = inc * std::pow (2.0, cents / 1200.0), id = inc * std::pow (2.0, -cents / 1200.0);
                    phB += iu; phB -= std::floor (phB);
                    phC += id; phC -= std::floor (phC);
                    return (sawB (ph, inc) + sawB (phB, iu) + sawB (phC, id)) * 0.4;
                }
                case tFm:
                {
                    phM1 += inc * (1.0 + detune * 0.06); phM1 -= std::floor (phM1);
                    phM2 += inc * 2.0 * (1.0 + detune * 0.04); phM2 -= std::floor (phM2);
                    const double idx = shape * 9.0 * (0.5 + 0.5 * std::sqrt (std::max (L, 0.0)));
                    const double m = idx * sinT (phM1) + 0.5 * idx * sinT (phM2);
                    return 0.9 * sinT (ph + m / sk::twoPi);
                }
                case tTable:
                {
                    const double pos = shape * 6.0 + L * 1.0;
                    double y = tableRead (pos, ph);
                    if (detune > 0.01)
                    {
                        phB += inc * (1.0 + detune * 0.012); phB -= std::floor (phB);
                        y = 0.65 * y + 0.5 * tableRead (pos, phB);
                    }
                    return 0.9 * y;
                }
                case tChoir:
                {
                    lfo1 += 5.2 / sr; lfo1 -= std::floor (lfo1);
                    ph += inc * detune * 0.02 * sinT (lfo1); ph -= std::floor (ph);
                    double s = 0.0;
                    for (int n = 1; n <= kHarm; ++n)
                    {
                        const double am = choirAmp[(size_t) (n - 1)];
                        if (am > 0.0) s += am * sinT (ph * n);
                    }
                    return s;
                }
                case tIron:
                {
                    const double r1 = 1.4142 + detune * 0.4, r2 = 2.756 * (1.0 + detune * 0.2), r3 = 5.404 * (1.0 + detune * 0.2);
                    phR += inc * r1; phR -= std::floor (phR);
                    phP1 += inc * r2; phP1 -= std::floor (phP1);
                    phP2 += inc * r3; phP2 -= std::floor (phP2);
                    const double a = sinT (ph), b = sinT (phR);
                    const double s = shape;
                    return 0.85 * (a * (1.0 - 0.6 * s) + s * (1.1 * a * b + 0.35 * sinT (phP1) + 0.18 * sinT (phP2)));
                }
                case tRumble:
                {
                    brown = brown * 0.985 + rng.bip() * 0.12;
                    const double n = rng.bip();
                    const double y = bp[0].process (n) + 0.5 * bp[1].process (n) + 0.6 * brown;
                    return y * rumbleGain * 0.5;
                }
                case tBoom:
                default:
                {
                    const double k = 1.5;
                    double y = std::tanh (k * sinT (ph)) / std::tanh (k);
                    y += detune * 0.8 * clickEnv * rng.bip();
                    return 0.9 * y;
                }
            }
        }

        inline double distort (double x)
        {
            if (driveAmt < 0.005) return x;
            const double d = driveG;
            double y;
            switch (distMode)
            {
                case dTube:    y = std::tanh (d * x + 0.4) - std::tanh (0.4); y *= driveNorm; break;
                case dFold:    y = std::sin (d * x * 1.2) * 0.85; break;
                case dHard:    y = sk::clampd (d * x, -1.0, 1.0) * 0.8; break;
                case dRectify: { const double t = std::tanh (d * x); y = (0.5 * t + 0.8 * std::abs (t)) * driveNorm * 0.7; break; }
                case dCrush:   { const double q = std::pow (2.0, 9.0 - 6.0 * driveAmt); y = std::round (sk::clampd (x * 1.2, -1.0, 1.0) * q) / q; break; }
                default:       y = std::tanh (d * x) * driveNorm; break;
            }
            return y;
        }

        //======================================================================
        double sr = 48000.0;
        std::array<double, kNumParams> p {};
        float last[kNumParams] = {};
        bool applied = false;

        Tracker trk;
        sk::Rng rng;
        sk::Biquad flt[2], bp[2], dryHp[2], cLo, toneBq;
        sk::Ring lRing, tRing, dryRing[2], chRing;
        sk::Fdn8 fdn;
        sk::Limiter lim;
        sk::Slam slam;
        std::array<std::vector<float>, 8> tables;

        // derived
        int type = 0, distMode = 0, lookSamples = 0;
        double gBass = 0.9, gSub = 0.5, shape = 0.4, follow = 0.8, detune = 0.25, width = 0.4, cavern = 0.0, gDry = 1.0, gOut = 1.0;
        double gOutS = 1.0, gBassS = 0.9, gSubS = 0.5, gDryS = 1.0, widthS = 0.4, cavernS = 0.0; bool gPrimed = false;   // the gains as heard (glided)
        double driveAmt = 0.0, driveG = 1.0, driveNorm = 1.0, filtQ = 1.0, filtComp = 1.0, rumbleGain = 1.0;
        double peakRef = 0.0, pkC = 0.99999, aC = 0.01, rC = 0.001, fastA = 0.1, fastR = 0.01, slowA = 0.01, slowR = 0.002, cL = 0.02;
        double thrDb = -42.0, thrLin = 0.008, winDb = 30.0, curveExp = 1.0, hitRatio = 1.8, dropSt = 0.0, dropC = 0.999, boomTail = 0.2, boomC = 0.999, clickC = 0.99;
        double fFloor = 30.0, fCeil = 120.0, glideS = 0.06, dcC = 0.999;
        bool dryHpOn = false;

        // state
        double env = 0.0, eFast = 0.0, eSlow = 0.0, Lsm = 0.0, Ltarget = 0.0, Lcur = 0.0, envDbNow = -90.0;
        bool gateOpen = false;
        int hold = 0, ctl = 0, hits = 0;
        double ph = 0, phS = 0, phB = 0, phC = 0, phR = 0, phP1 = 0, phP2 = 0, phM1 = 0, phM2 = 0, lfo1 = 0, lfo2 = 0, chPh1 = 0, chPh2 = 0;
        std::array<double, 7> stackPh {};
        static constexpr int kHarm = 24;
        std::array<double, kHarm> choirAmp {};
        double dropEnv = 0.0, boomEnv = 0.0, clickEnv = 0.0, hitAmp = 0.5;
        SubBand subA, subB;
        sk::Biquad duckLp[4], duckHp[4], trigBp[2];
        double detectHz = 500.0, duckAmt = 0.0, rDk = 0.01, aDk = 0.1, duckEnv = 0.0, tFast = 0.0, tSlow = 0.0, trigThrLin = 0.01;
        double hitAtkS = 0.0, hitSus = 1.0, hitC = 0.9999, hitT = 1.0e9, decEnv = 0.0, hitG = 1.0;
        bool trigOn = false; int subSrc = 0;
        double lastMidi = 33.0, lf = 5.0;
        double brown = 0.0, dcXb = 0.0, dcYb = 0.0;
        double outPk = 0.0, scopeMin = 0.0, scopeMax = 0.0, lastOut = 0.0, peakView = 0.0;
        int scopeCnt = 0, scopeStep = 600, scopeWr = 0;
        std::array<float, 2 * kScope> scopeArr {};
    };
}
