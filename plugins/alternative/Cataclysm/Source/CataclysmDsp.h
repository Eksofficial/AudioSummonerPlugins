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
// View: level, pitch, note, confidence, hits, gain reduction, a 160-point min/max trace of the output (about 2 s).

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
    constexpr int kScope = 160, kTrail = 96, kCyc = 64;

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
    // YIN on a copy of the low band, decimated to about 4 kHz, every 10 ms.
    // Four window lengths (32, 50, 80 and 120 ms): the shortest one that holds 2.4 periods of the note decides, so a note change is
    // heard in about 30 ms and a very low note still gets a long window. A found period is checked an octave down (a strong second
    // harmonic must not win over the fundamental). Then a stability stage: a small move follows at once, a jump must be seen again
    // (twice, three times for an octave jump) before the pitch changes; after silence the first note is taken as it comes.
    struct Tracker
    {
        static constexpr int N = 1024, Hop = 40, NW = 4;
        static constexpr int Wl[NW] = { 128, 200, 320, 480 };

        void prepare (double sr)
        {
            dec = std::max (1, (int) std::lround (sr / 4000.0));
            dsr = sr / dec;
            maxLag = std::min (N - Wl[NW - 1] - 2, (int) (dsr / 22.0));
            setDetect (sr, detectHz, true);
            hp.highpass (sr, 22.0, 0.7071);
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
            f0 = 0.0; conf = 0.0; voiced = false; fMed = 0.0; have = false; pending = 0; miss = 0;
            lp[0].reset(); lp[1].reset(); hp.reset();
        }
        // the low band of x (what the level and the pitch are read from)
        inline double filter (double x) { return lp[1].process (lp[0].process (hp.process (x))); }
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
        int stabNeed = 1;          // 0..3: extra sightings a jump needs (Pitch Stability)
        bool voiced = false;

    private:
        // the normalised difference for a window of W samples and lags up to tm (newest samples)
        void diff (int len, int W, int tm)
        {
            const int o = len - (W + tm);
            double running = 0.0;
            cmnd[0] = 1.0;
            for (int t = 1; t <= tm; ++t)
            {
                double d = 0.0;
                for (int j = 0; j < W; ++j) { const double df = x[(size_t) (o + j)] - x[(size_t) (o + j + t)]; d += df * df; }
                running += d;
                cmnd[(size_t) t] = running > 1.0e-12 ? d * t / running : 1.0;
            }
        }
        int firstDip (int tm, double th) const
        {
            for (int t = minLag; t < tm; ++t)
                if (cmnd[(size_t) t] < th)
                {
                    int b = t;
                    while (b + 1 < tm && cmnd[(size_t) (b + 1)] < cmnd[(size_t) b]) ++b;
                    return b;
                }
            return -1;
        }
        double refine (int best, int tm) const
        {
            double tau = best;
            if (best > 1 && best < tm)
            {
                const double a = cmnd[(size_t) (best - 1)], b = cmnd[(size_t) best], c = cmnd[(size_t) (best + 1)];
                const double den = a - 2.0 * b + c;
                if (std::abs (den) > 1.0e-9) tau += sk::clampd (0.5 * (a - c) / den, -1.0, 1.0);
            }
            return tau;
        }

        void analyse()
        {
            const int len = Wl[NW - 1] + maxLag;
            double e = 0.0;
            for (int j = 0; j < len; ++j)
            {
                x[(size_t) j] = buf[(size_t) ((pos - len + j) & (N - 1))];
                if (j >= len - 160) e += x[(size_t) j] * x[(size_t) j];
            }
            if (e / 160.0 < 1.0e-8) { lost(); return; }

            double tau = 0.0, c = 0.0;
            int usedW = -1;
            for (int w = 0; w < NW && usedW < 0; ++w)
            {
                const int W = Wl[w];
                const int tm = std::min (maxLag, (int) (0.42 * W));
                if (tm <= minLag + 2) continue;
                diff (len, W, tm);
                const int b = firstDip (tm, thr);
                if (b < 0) continue;
                tau = refine (b, tm); c = 1.0 - cmnd[(size_t) b]; usedW = w;
            }
            if (usedW < 0) { lost(); return; }

            // an octave down: a longer window may show that twice the period is just as good
            for (int w = usedW + 1; w < NW; ++w)
            {
                const int W = Wl[w], tm = std::min (maxLag, (int) (0.42 * W));
                const int t2 = (int) std::lround (2.0 * tau);
                if (t2 + 2 > tm) continue;
                diff (len, W, tm);
                int b = t2;
                for (int t = std::max (minLag, t2 - 2); t <= std::min (tm - 1, t2 + 2); ++t) if (cmnd[(size_t) t] < cmnd[(size_t) b]) b = t;
                const double c2 = cmnd[(size_t) b];
                int bt = (int) std::lround (tau);
                for (int t = std::max (minLag, bt - 2); t <= std::min (tm - 1, bt + 2); ++t) if (cmnd[(size_t) t] < cmnd[(size_t) bt]) bt = t;
                if (c2 < thr && c2 + 0.06 < cmnd[(size_t) bt]) { tau = refine (b, tm); c = 1.0 - c2; }
                break;
            }

            f0 = dsr / tau;
            conf = c;
            voiced = true;
            miss = 0;
            stabilise (std::log2 (f0));
        }

        void lost()
        {
            voiced = false;
            if (++miss > 12) { have = false; pending = 0; }   // after 120 ms of nothing the next note is taken as it comes
        }

        void stabilise (double lg)
        {
            if (! have) { stable = lg; have = true; pending = 0; }
            else
            {
                const double ac = std::abs (1200.0 * (lg - stable));
                if (ac <= 200.0) { stable += (lg - stable) * 0.6; pending = 0; }
                else
                {
                    const bool octave = std::abs (ac - 1200.0) < 120.0 || std::abs (ac - 2400.0) < 120.0;
                    const int need = 1 + stabNeed + (octave ? 1 : 0);
                    if (pending > 0 && std::abs (1200.0 * (lg - pendingLg)) < 100.0) { ++pending; pendingLg = lg; }
                    else { pending = 1; pendingLg = lg; }
                    if (pending >= need) { stable = pendingLg; pending = 0; }
                }
            }
            fMed = std::pow (2.0, stable);
        }

        sk::Biquad lp[2], hp;
        std::array<float, N> buf {};
        std::array<double, N> x {}, cmnd {};
        double accSum = 0.0, dsr = 4000.0, stable = 5.0, pendingLg = 5.0;
        int pos = 0, acc = 0, hop = 0, dec = 12, minLag = 8, maxLag = 180, pending = 0, miss = 0;
        bool have = false;
    };

    //==========================================================================
    // A feed-forward compressor in dB with a soft knee, a ripple-free peak detector (a bass sine must not be followed wave by wave),
    // and, optionally, a release that quickens with the depth (a bus glue).
    struct Comp
    {
        double thr = 0.0, ratio = 1.0, knee = 6.0, makeupDb = 0.0, aC = 0.1, rC = 0.001, relFast = 0.01, relSlow = 0.001, pkFall = 0.999;
        double gr = 0.0, pk = 0.0;   // gr: the gain reduction now, in dB (never above 0)
        bool adaptive = false;

        void setTimes (double sr, double attackMs, double releaseMs, double fastMs = 0.0, double slowMs = 0.0)
        {
            aC = 1.0 - sk::timeCoef (attackMs * 0.001, sr);
            rC = 1.0 - sk::timeCoef (releaseMs * 0.001, sr);
            adaptive = fastMs > 0.0;
            if (adaptive) { relFast = 1.0 - sk::timeCoef (fastMs * 0.001, sr); relSlow = 1.0 - sk::timeCoef (slowMs * 0.001, sr); }
            pkFall = sk::timeCoef (0.030, sr);
        }
        void reset() { gr = 0.0; pk = 0.0; }
        inline double process (double det)
        {
            pk = std::max (det, pk * pkFall);
            const double over = 20.0 * std::log10 (pk + 1.0e-9) - thr;
            const double sl = 1.0 - 1.0 / ratio;
            double g;
            if (2.0 * over < -knee) g = 0.0;
            else if (2.0 * std::abs (over) <= knee) { const double q = over + knee * 0.5; g = -sl * q * q / (2.0 * knee); }
            else g = -sl * over;
            double rc = rC;
            if (adaptive) rc = relSlow + (relFast - relSlow) * std::min (1.0, -gr / 8.0);
            gr += (g - gr) * (g < gr ? aC : rc);
            return std::pow (10.0, (gr + makeupDb) / 20.0);
        }
    };

    //==========================================================================
    class Dsp
    {
    public:
        struct View
        {
            float level = 0.0f, envDb = -90.0f, pitchHz = 0.0f, midi = 0.0f, conf = 0.0f, gr = 1.0f, outLevel = 0.0f, dropNow = 0.0f, boom = 0.0f;
            bool voiced = false, tracking = true;
            int hits = 0, type = 0, scopePos = 0;
            std::array<float, 2 * kScope> scope {};
            // 1.4.0: what the four card pictures draw
            std::array<float, kTrail> trMidi {}, trRaw {}, trEnv {}, trLvl {}, trHit {};   // about 3 s, a point every 31 ms
            int trPos = 0;
            std::array<float, kCyc> cycBody {}, cycPost {};                                 // one cycle of the voice, before and after the drive
            float grSqueeze = 0.0f, grGlue = 0.0f, edgeNow = 0.0f, xNow = 0.0f, topDb = -12.0f, subLevel = 0.0f, bodyLevel = 0.0f;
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
            trailStep = std::max (1, (int) (sr / 32.0));
            pkFall = sk::timeCoef (0.012, sr);
            biteC = sk::timeCoef (0.07, sr);
            edHp.highpass (sr, 120.0, 0.7071); edHp2.highpass (sr, 120.0, 0.7071); edLp.lowpass (sr, 1000.0, 0.7071); edLp2.lowpass (sr, 1600.0, 0.7071);
            for (auto& b : glueHp) b.highpass (sr, 90.0, 0.7071);
            reseed();
            reset();
            applied = false;
        }

        void reset()
        {
            trk.reset(); lim.reset(); slam.reset(); fdn.reset();
            lRing.clear(); tRing.clear(); dryRing[0].clear(); dryRing[1].clear(); chRing.clear();
            for (auto& b : flt) b.reset();
            for (auto& b : bp) b.reset();
            for (auto& b : dryHp) b.reset();
            cLo.reset(); toneBq.reset(); toneBq2.reset(); edHp.reset(); edHp2.reset(); edLp.reset(); edLp2.reset();
            for (auto& b : glueHp) b.reset();
            sq.reset(); glue.reset();
            pk = 0.0; pkHold = 0; refDb = -60.0; biteEnv = 0.0; edgeNowV = 0.0; xNowV = 0.0;
            cycBody.fill (0.0f); cycPost.fill (0.0f);
            trMidi.fill (0.0f); trRaw.fill (-1.0f); trEnv.fill (0.0f); trLvl.fill (0.0f); trHit.fill (0.0f); trPos = 0; trailCnt = 0; hitSince = 0.0f;
            env = eFast = eSlow = 0.0; Lsm = 0.0; gateOpen = false; hold = 0;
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
            lim.setCeiling (sk::dbToLin (p[pCeiling]));
            lookSamples = (int) (kLookSecs[juce_clamp ((int) std::lround (p[pLook]), 0, 3)] * sr);

            trk.thr = 0.28 - 0.2 * (p[pConfidence] * 0.01);
            trk.stabNeed = (int) std::lround (p[pStability] * 0.03);

            // Squeeze (on the bass alone) and Glue (on the bass and your sound, deaf below 90 Hz)
            {
                const double a = p[pSqueeze] * 0.01;
                sqOn = a > 0.001;
                sq.thr = -6.0 - 24.0 * a; sq.ratio = 1.8 + 7.2 * a; sq.knee = 8.0;
                sq.makeupDb = 0.6 * (-sq.thr) * (1.0 - 1.0 / sq.ratio);
                sq.setTimes (sr, 4.0, 120.0 - 60.0 * a);
                const double g = p[pGlue] * 0.01;
                glueOn = g > 0.001;
                glue.thr = -6.0 - 18.0 * g; glue.ratio = 1.4 + 2.6 * g; glue.knee = 10.0;
                glue.makeupDb = 0.5 * (-glue.thr) * (1.0 - 1.0 / glue.ratio);
                glue.setTimes (sr, 30.0 - 15.0 * g, 400.0, 60.0, 400.0);
                if (! sqOn) sq.reset();
                if (! glueOn) glue.reset();
            }
            edgeAmt = p[pEdge] * 0.01;
            subWarm = p[pSubWarm] * 0.01;
            autoAmt = p[pAuto] * 0.01;
            trk.setDetect (sr, p[pDetect]);

            const double aS = p[pAttack] * 0.001, rS = p[pRelease] * 0.001;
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
            toneBq.lowpass (sr, p[pTone], 0.7071); toneBq2.lowpass (sr, p[pTone], 0.7071);   // 24 dB per octave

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
            // a peak that holds for half a period of the note and then falls quickly: no ripple at twice the frequency of a low sine
            if (a >= pk) { pk = a; pkHold = holdSamples; }
            else if (pkHold > 0) --pkHold;
            else pk *= pkFall;
            env += (pk - env) * (pk > env ? aC : rC);
            eFast += (pk - eFast) * (pk > eFast ? fastA : fastR);
            eSlow += (pk - eSlow) * (pk > eSlow ? slowA : slowR);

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
                biteEnv = 1.0;
                hitSince = 1.0f;
                ++hits;
            }
            dropEnv *= dropC; boomEnv *= boomC; clickEnv *= clickC; biteEnv *= biteC;
            if (dropEnv < 1.0e-5) dropEnv = 0.0;
            if (boomEnv < 1.0e-5) boomEnv = 0.0;

            // pitch of this sample
            const double dropNow = (type == tBoom ? std::max (dropSt, 10.0) : dropSt) * dropEnv;
            const double f = std::pow (2.0, lf + dropNow / 12.0);
            const double L = type == tBoom ? boomEnv * (0.4 + 0.6 * hitAmp) : Ld;
            Lcur = L;

            const double genOut = gen (f, L);
            const double body = genOut * L;
            cycBody[(size_t) ((int) (ph * kCyc) & (kCyc - 1))] += (float) ((genOut - cycBody[(size_t) ((int) (ph * kCyc) & (kCyc - 1))]) * 0.25);

            // the sub: a clean sine, warmed with a little third and second harmonic if you ask
            phS += f * (p[pSubOct] > 0.5 ? 0.5 : 1.0) / sr;
            phS -= std::floor (phS);
            const double s1 = sinT (phS);
            const double subWave = subWarm > 0.001 ? (1.0 - subWarm) * s1 + subWarm * (std::tanh (2.6 * s1) * 1.0057 + 0.2 * sinT (2.0 * phS + 0.25)) * 0.9 : s1;
            const double sub = subWave * L * gSub;

            // body -> filter -> drive (+ the edge, in parallel) -> top cut -> DC block
            const double yf = flt[1].process (flt[0].process (body)) * filtComp;
            double y = distort (yf);
            if (edgeAmt > 0.001)
            {
                const double amt = std::min (1.4, edgeAmt * (1.0 + biteEnv));
                const double g = 2.0 + 12.0 * amt, t = std::tanh (g * yf);
                y += edLp2.process (edLp.process (edHp2.process (edHp.process (t + 0.5 * std::abs (t))))) * 1.0 * amt;
                edgeNowV = (float) amt;
            }
            else edgeNowV = 0.0f;
            y = toneBq2.process (toneBq.process (y));
            const double yd = y - dcXb + dcC * dcYb; dcXb = y; dcYb = yd; y = yd * gBass;
            xNowV = (float) yf;
            cycPost[(size_t) ((int) (ph * kCyc) & (kCyc - 1))] += (float) ((sk::clampd (yd / std::max (L, 0.1), -1.5, 1.5) - cycPost[(size_t) ((int) (ph * kCyc) & (kCyc - 1))]) * 0.25);

            double bass = y + sub;
            if (sqOn) bass *= sq.process (std::abs (bass));

            // lows mono, highs wide
            const double lo = cLo.process (bass), hi = bass - lo;
            chRing.push (hi);
            chPh1 += 0.23 / sr; chPh2 += 0.31 / sr;
            if (chPh1 >= 1.0) chPh1 -= 1.0;
            if (chPh2 >= 1.0) chPh2 -= 1.0;
            const double depth = (0.002 + 0.004 * width) * sr;
            const double dL = chRing.read (0.013 * sr + depth * sinT (chPh1)), dR = chRing.read (0.016 * sr + depth * sinT (chPh2 + 0.25));
            const double mixW = 0.5 * width;
            double hL = hi * (1.0 - mixW) + 0.75 * mixW * dL, hR = hi * (1.0 - mixW) + 0.75 * mixW * dR;
            double cvL = 0.0, cvR = 0.0;
            fdn.process (hi, cvL, cvR);
            double bL = lo + hL + cavern * 0.9 * cvL, bR = lo + hR + cavern * 0.9 * cvR;
            slam.process (bL, bR);

            // your own sound, delayed with the look-ahead
            dryRing[0].push (inL); dryRing[1].push (inR);
            double dl = dryRing[0].readInt (lookSamples), dr = dryRing[1].readInt (lookSamples);
            if (dryHpOn) { dl = dryHp[0].process (dl); dr = dryHp[1].process (dr); }

            double sumL = bL + dl * gDry, sumR = bR + dr * gDry;
            if (glueOn)
            {
                const double gg = glue.process (std::max (std::abs (glueHp[0].process (sumL)), std::abs (glueHp[1].process (sumR))));
                sumL *= gg; sumR *= gg;
            }
            double io[2] = { sumL * gOut, sumR * gOut };
            lim.process (io, 2);
            out[0] = io[0]; out[1] = io[1];
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;

            // the trails for the card pictures
            if (++trailCnt >= trailStep)
            {
                trailCnt = 0;
                trMidi[(size_t) trPos] = (float) hzToMidi (std::pow (2.0, lf));
                trRaw[(size_t) trPos] = trk.voiced && p[pTrack] > 0.5 ? (float) hzToMidi (trk.f0) : -1.0f;
                trEnv[(size_t) trPos] = (float) sk::clampd ((envDbNow + 72.0) / 72.0, 0.0, 1.0);
                trLvl[(size_t) trPos] = (float) Lcur;
                trHit[(size_t) trPos] = hitSince; hitSince = 0.0f;
                trPos = (trPos + 1) % kTrail;
            }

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
            v.hits = hits;
            v.type = type;
            v.scopePos = scopeWr;
            v.scope = scopeArr;
            v.trMidi = trMidi; v.trRaw = trRaw; v.trEnv = trEnv; v.trLvl = trLvl; v.trHit = trHit; v.trPos = trPos;
            v.cycBody = cycBody; v.cycPost = cycPost;
            v.grSqueeze = (float) sq.gr; v.grGlue = (float) glue.gr; v.edgeNow = edgeNowV; v.xNow = xNowV;
            v.topDb = (float) topEffDb;
            v.subLevel = (float) (Lcur * gSub); v.bodyLevel = (float) (Lcur * gBass);
        }

    private:
        static constexpr int kCtl = 16;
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

            // Auto Level: the full bass sits at the recent loudest part (it falls back at 6 dB a second), not at a fixed level
            if (envDbNow > refDb) refDb = envDbNow; else refDb -= 6.0 * dt;
            refDb = std::max (refDb, thrDb + 6.0);
            const double top = thrDb + winDb;
            topEffDb = top + autoAmt * (refDb - top);
            const double prop = std::pow (sk::clampd ((envDbNow - (topEffDb - winDb)) / std::max (winDb, 1.0), 0.0, 1.0), curveExp);
            Ltarget = gateOpen ? (1.0 - follow) + follow * prop : 0.0;

            double trig = 0.0;
            if (hold > 0) hold -= kCtl;
            if (gateOpen && hold <= 0 && eFast > eSlow * hitRatio && eFast > thrLin)
            {
                trig = 1.0;
                hold = (int) (0.07 * sr);
            }

            // pitch
            const double inHz = p[pTrack] > 0.5 && trk.fMed > 0.0 ? trk.fMed : std::pow (2.0, lf);
            holdSamples = (int) sk::clampd (0.55 * sr / inHz, 0.003 * sr, 0.022 * sr);
            double midi = lastMidi;
            if (p[pTrack] > 0.5)
            {
                if (trk.voiced && gateOpen) { lastMidi = hzToMidi (trk.fMed); midi = lastMidi; }
            }
            else midi = p[pNote];
            midi = quantise (midi);
            double f = midiToHz (midi);
            if (p[pFold] > 0.5)
            {
                int guard = 0;
                while (f > fCeil && guard++ < 12) f *= 0.5;
                while (f < fFloor && guard++ < 24) f *= 2.0;
            }
            f = sk::clampd (f * std::pow (2.0, p[pTranspose] / 12.0), 16.0, 500.0);   // Transpose is after the fold, so it really moves the bass
            const double target = std::log2 (f);
            if (glideS <= 0.001) lf = target;
            else lf += (target - lf) * (1.0 - std::exp (-dt / (glideS * 0.45)));

            // the filter
            const double fc = sk::clampd (p[pCutoff] * std::pow (2.0, p[pFiltFollow] * 0.01 * 3.0 * Lsm), 30.0, 12000.0);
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
        sk::Biquad flt[2], bp[2], dryHp[2], cLo, toneBq, toneBq2, edHp, edHp2, edLp, edLp2, glueHp[2];
        Comp sq, glue;
        bool sqOn = false, glueOn = false;
        double edgeAmt = 0.3, subWarm = 0.25, autoAmt = 0.35, pk = 0.0, pkFall = 0.99, biteC = 0.999, biteEnv = 0.0, refDb = -60.0, topEffDb = -12.0;
        int pkHold = 0, holdSamples = 200, trailStep = 1500, trailCnt = 0, trPos = 0;
        float edgeNowV = 0.0f, xNowV = 0.0f, hitSince = 0.0f;
        std::array<float, kTrail> trMidi {}, trRaw {}, trEnv {}, trLvl {}, trHit {};
        std::array<float, kCyc> cycBody {}, cycPost {};
        sk::Ring lRing, tRing, dryRing[2], chRing;
        sk::Fdn8 fdn;
        sk::Limiter lim;
        sk::Slam slam;
        std::array<std::vector<float>, 8> tables;

        // derived
        int type = 0, distMode = 0, lookSamples = 0;
        double gBass = 0.9, gSub = 0.5, shape = 0.4, follow = 0.8, detune = 0.25, width = 0.4, cavern = 0.0, gDry = 1.0, gOut = 1.0;
        double driveAmt = 0.0, driveG = 1.0, driveNorm = 1.0, filtQ = 1.0, filtComp = 1.0, rumbleGain = 1.0;
        double aC = 0.01, rC = 0.001, fastA = 0.1, fastR = 0.01, slowA = 0.01, slowR = 0.002, cL = 0.02;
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
        double lastMidi = 33.0, lf = 5.0;
        double brown = 0.0, dcXb = 0.0, dcYb = 0.0;
        double outPk = 0.0, scopeMin = 0.0, scopeMax = 0.0, lastOut = 0.0, peakView = 0.0;
        int scopeCnt = 0, scopeStep = 600, scopeWr = 0;
        std::array<float, 2 * kScope> scopeArr {};
    };
}
