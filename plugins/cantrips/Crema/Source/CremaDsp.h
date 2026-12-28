#pragma once

// Crema engine: a three-band upward and downward compressor (the OTT idea) with a Pull that blends it into your sound.
// Plain C++ (no JUCE).
//
// The sound is split into low, mid and high by Linkwitz-Riley crossovers (24 dB per octave) that add back flat (the same split as
// Chisel's multiband: split at High Split, the low half split again at Low Split, the high band carries the all-pass of the low split).
// Each band has a peak detector (13 ms hold, 5 ms fall), and one gain in dB that is the lift from Up (below the Up line, up to 4:1,
// at most +24 dB, faded out over the 6 dB above Floor) minus the cut from Down (above the Down line, up to 20:1), smoothed with the
// band's attack (gain falling) and release (gain rising). Linked: both channels share the band's gain; Dual: each has its own.
// Each band comes out as its clean self x (1 - Pull) + Pull x its squeezed self x Level match x the band's Level, so at Pull 0 the bands
// add back to your sound exactly (only the crossovers' phase). Input drives only the squeezed part, so at Pull 0 Input does nothing.
// Level match compares the squeezed part (before the band Levels and Solo) with the clean bands over about 400 ms and turns the squeezed
// part toward them (at most 12 dB either way; it holds when the sound is near silence).
// Follow Level (2.3.0; off in older sessions): the lines sit where the sound is. A memory of the sound's peaks (before Input) moves both lines of every
// band, and Floor half as far, so a preset does the same to a quiet sound as to a loud one. It holds in gaps and comes down to a quieter part that stays.
// Level match then starts where the settings are heading, and holds in gaps instead of chasing room tone.
// Roast (2.3.0; 0 = not there): colours the squeezed part. Dark: lows and mids thicken (a lopsided soft curve around the band's own Down line), the top folds
// down. Light: a new top made from the mids, less weight below. The curves run at twice the rate with their false tones averaged out.
// Output, then a 1.5 ms look-ahead limiter at Ceiling (the only latency).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "CremaParams.h"
#include "CremaBands.h"      // the split, the detectors, the gain computer and the level match (also Cabal's OTT)
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace crm
{
    // how loud the sound has been: straight up with a peak, 6 dB in 5 s down, held through gaps
    struct Follow
    {
        static constexpr double kRef = -8.0;      // the peak level (dBFS) the lines are written for
        double fast = 0.0, prog = 0.0, off = 0.0, fastC = 0.999, up = 0.01, dn = 1.0, drop = 1.0;
        int low = 0, wait = 72000;
        void prepare (double sr)
        {
            fastC = std::exp (-1.0 / (0.05 * sr)); up = 1.0 - std::exp (-1.0 / (0.002 * sr));
            dn = std::pow (0.5, 1.0 / (5.0 * sr)); drop = std::pow (0.5, 1.0 / sr); wait = (int) (1.5 * sr);
        }
        void reset() { fast = prog = off = 0.0; low = 0; }
        inline void step (double a)
        {
            fast = a > fast ? a : fast * fastC;
            if (fast <= 1.0e-3) return;                                      // nothing under -60 dBFS counts
            if (fast > prog) { prog += (fast - prog) * up; low = 0; }
            else if (fast > prog * 0.316) { prog *= dn; low = 0; }
            else                                                             // 10 dB down or more: a part that stays (1.5 s; 3 s when it is 34 dB down) is gone down to, 6 dB a second
            {
                const bool gap = fast <= prog * 0.02;
                if (++low > (gap ? 2 * wait : wait)) prog *= drop; else if (! gap) prog *= dn;
            }
            off = std::clamp (20.0 * std::log10 (std::max (prog, 1.0e-5)) - kRef, -30.0, 12.0);
        }
        bool gap() const { return fast <= prog * 0.056; }                    // 25 dB under what it follows
    };

    // twice the rate and back, by a pair of all-pass chains (about 50 dB of rejection, 2 samples of delay)
    struct Half
    {
        double x[4] = {}, y[4] = {}, hold = 0.0;
        void reset() { *this = {}; }
        static inline double ap (double in, double c, double& x1, double& y1) { const double o = x1 + c * (in - y1); x1 = in; y1 = o; return o; }
        inline double a (double v) { return ap (ap (v, 0.07986642623635751, x[0], y[0]), 0.5453536510711322, x[1], y[1]); }
        inline double b (double v) { return ap (ap (v, 0.28382934487410993, x[2], y[2]), 0.8344118914807379, x[3], y[3]); }
        inline void up (double v, double* o) { o[0] = a (v); o[1] = b (v); }
        inline double down (double first, double second) { const double r = 0.5 * (a (second) + b (first)); return r; }
        void flush() { for (auto* q : { x, y }) for (int i = 0; i < 4; ++i) if (std::abs (q[i]) < 1.0e-25) q[i] = 0.0; }
    };

    // tanh (u + bias) - tanh (bias) at twice the rate, each step the average of the curve between two samples (that is what keeps false tones down)
    struct Curve
    {
        Half u, d; double last = 0.0, lastF = 0.0; bool fresh = true;
        void reset() { *this = {}; }
        static inline double lnCosh (double v) { const double a = std::abs (v); return a + std::log1p (std::exp (-2.0 * a)); }
        inline double one (double v)
        {
            const double f = lnCosh (v);
            if (fresh) { last = v; lastF = f; fresh = false; }
            const double dv = v - last, o = std::abs (dv) > 1.0e-4 ? (f - lastF) / dv : std::tanh (0.5 * (v + last));
            last = v; lastF = f;
            return o;
        }
        inline double process (double v, double bias, double z)   // z: tanh (bias)
        {
            double t[2]; u.up (v, t);
            const double p = one (t[0] + bias) - z, q = one (t[1] + bias) - z;
            return d.down (p, q);
        }
    };

    class Dsp
    {
    public:
        static constexpr bool kMonoAsStereo = true;    // a mono track comes in as a pair (SkProcessor.h): the right side was silent
        struct View
        {
            float pull = 0.0f, shot = 0.0f;
            float inDb[3] = { -120.0f, -120.0f, -120.0f };    // each band's detector level, after Input
            float gainDb[3] = {};                              // each band's squeeze gain (+ lifted, - pressed)
            float outDb = -120.0f, matchDb = 0.0f;
            float followDb = 0.0f, lineOff = 0.0f;             // Follow Level: the peak level it follows, and how far the lines are moved
            bool follow = false;
            float xLo = 88.0f, xHi = 2500.0f;
            int solo = 0;
        };

        // where Down starts and where Up starts lifting below: each band's two lines (2.0.0; dBFS after Input, -24 and -40 by default)
        static constexpr double kMaxLift = crm::kMaxLift;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            bal.prepare (sr);
            smooth20 = std::exp (-1.0 / (0.02 * sr));
            shotUp = std::exp (-1.0 / (0.05 * sr));     // ~150 ms to get most of the way
            shotDown = std::exp (-1.0 / (0.13 * sr));   // ~400 ms back
            matcher.prepare (sr); matchPow = matcher.powC; matchGlide = matcher.glideC; quickC = std::exp (-1.0 / (0.09 * sr)); quickAt = (int) (0.3 * sr);
            limiter.prepare (sr, 1.5, 80.0, true);
            mem.prepare (sr);
            dcC = 1.0 - std::exp (-sk::twoPi * 12.0 / sr);
            for (int c = 0; c < 2; ++c) { airIn[c].highpass (sr, 1200.0); for (auto& q : airOut[c]) q.highpass (sr, 3000.0); }
            xs[0] = xs[1] = -1.0;
            dirty = true;
            reset();
        }

        void reset()
        {
            for (auto& c : ch) crm::reset (c);
            for (auto& d : det) { d.pk = 0.0; d.hold = 0; d.gDb = 0.0; }
            for (auto& l : lvDb) l = -120.0;
            matcher.reset(); shotEnv = 0.0;
            limiter.reset();
            mem.reset(); lineOff = 0.0; roast = 0.0; clearRoast();
            first = true; outPow = 0.0;
        }

        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        int getLatencySamples() const { return limiter.latency(); }

        void setParams (const float* v)
        {
            pull = v[pPull] * 0.01;
            const double up = v[pUp] * 0.01, down = v[pDown] * 0.01, t = v[pTime] * 0.01;
            shot = v[pShot] > 0.5f;
            const float upTrim[3] = { v[pLoUp], v[pMidUp], v[pHiUp] }, downTrim[3] = { v[pLoDown], v[pMidDown], v[pHiDown] };
            const float lvl[3] = { v[pLoLevel], v[pMidLevel], v[pHiLevel] };
            static const double timeScale[3] = { 1.5, 1.0, 0.6 };
            const double atkMs = 0.5 * std::pow (100.0, t), relMs = 20.0 * std::pow (40.0, t);
            for (int b = 0; b < 3; ++b)
            {
                const double au = std::clamp (up * upTrim[b] * 0.01, 0.0, 1.0), ad = std::clamp (down * downTrim[b] * 0.01, 0.0, 1.0);
                upSlope[b] = 1.0 - 1.0 / std::pow (4.0, au);
                downSlope[b] = 1.0 - 1.0 / std::pow (20.0, ad);
                atkC[b] = std::exp (-1.0 / (atkMs * timeScale[b] * 0.001 * sr));
                relC[b] = std::exp (-1.0 / (relMs * timeScale[b] * 0.001 * sr));
                levelT[b] = sk::dbToLin (lvl[b]);
                downThr[b] = v[pLoDownLine + b];
                upThr[b] = std::min ((double) v[pLoUpLine + b], downThr[b]);   // the lines never cross
            }
            roastT = v[pRoast] * 0.01; follow = v[pFollow] > 0.5f;
            inGain = sk::dbToLin (v[pInput]);
            floorDb = v[pFloor];
            linked = v[pLink] < 0.5f;
            match = v[pMatch] > 0.5f;
            delta = v[pDelta] > 0.5f;
            solo = (int) std::lround (v[pSolo]);
            outT = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            const double x1 = std::clamp ((double) v[pXLo], 30.0, sr * 0.2);
            const double x2 = std::clamp ((double) v[pXHi], x1 * 2.0, sr * 0.45);
            if (x1 != xs[0] || x2 != xs[1]) { xs[0] = x1; xs[1] = x2; redoFilters(); }
            if (first && follow && match) matcher.reset (settledMatch());
            if (first) { roast = roastT; pullNow = pull; for (int b = 0; b < 3; ++b) levelNow[b] = levelT[b]; outNow = outT; inNow = inGain; first = false; }
        }

        inline void process (double inL, double inR, double* out)
        {
            out2 (inL, inR, out);
            for (int k = 2; k < 8; ++k) out[k] = 0.0;
        }

        // Both channels in, both out (out[0], out[1]); the surround wrapper calls this for each pair.
        // shared: the Follow memory of all the speakers together (nullptr = this pair's own).
        inline void out2 (double inL, double inR, double* out, const Follow* shared = nullptr)
        {
            // Pull, with a shot pulled toward 100%
            const double sTarget = shot ? 1.0 : 0.0;
            shotEnv = sTarget + (shotEnv - sTarget) * (sTarget > shotEnv ? shotUp : shotDown);
            pullNow = pull + (pullNow - pull) * smooth20;
            const double p = pullNow + (1.0 - pullNow) * shotEnv;
            outNow = outT + (outNow - outT) * smooth20;
            inNow = inGain + (inNow - inGain) * smooth20;

            if (follow) { mem.step (std::max (std::abs (inL), std::abs (inR))); lineOff = shared != nullptr ? shared->off : mem.off; }
            else if (lineOff != 0.0) { lineOff *= smooth20; if (std::abs (lineOff) < 1.0e-4) lineOff = 0.0; }
            if (roast != roastT) { roast = roastT + (roast - roastT) * smooth20; if (std::abs (roast - roastT) < 1.0e-5) { roast = roastT; if (roast == 0.0) clearRoast(); } }

            if (++flushCount >= 64) { flushCount = 0; flushTiny(); }
            double b[2][3];
            crm::split (ch[0], inL, b[0]);
            crm::split (ch[1], inR, b[1]);

            double cleanL = 0.0, cleanR = 0.0, wetL = 0.0, wetR = 0.0, sumL = 0.0, sumR = 0.0;
            for (int i = 0; i < 3; ++i)
            {
                levelNow[i] = levelT[i] + (levelNow[i] - levelT[i]) * smooth20;
                double gl, gr;
                if (linked)
                {
                    const double a = std::max (std::abs (b[0][i]), std::abs (b[1][i])) * inNow;
                    gl = gr = bandGain (det[i], a, i);
                }
                else
                {
                    gl = bandGain (det[i], std::abs (b[0][i]) * inNow, i);
                    gr = bandGain (det[3 + i], std::abs (b[1][i]) * inNow, i);
                }
                double wl = b[0][i] * inNow * gl, wr = b[1][i] * inNow * gr;
                if (roast != 0.0) { wl = colour (wl, i, 0); wr = colour (wr, i, 1); }
                cleanL += b[0][i]; cleanR += b[1][i];
                wetL += wl; wetR += wr;
                if (solo == 0 || solo == i + 1)
                {
                    sumL += (1.0 - p) * b[0][i] + p * wl * matcher.lin * levelNow[i];
                    sumR += (1.0 - p) * b[1][i] + p * wr * matcher.lin * levelNow[i];
                }
            }

            // level match: the squeezed part against the clean bands
            // (with Follow it holds in gaps, and is quicker once a quieter part has gone on for 0.3 s, so speech after a shout does not start too loud)
            if (follow) { const bool quick = mem.low > quickAt; matcher.powC = quick ? quickC : matchPow; matcher.glideC = quick ? quickC : matchGlide; }
            else { matcher.powC = matchPow; matcher.glideC = matchGlide; }
            if (! follow || ! mem.gap()) matcher.step (0.5 * (cleanL * cleanL + cleanR * cleanR), 0.5 * (wetL * wetL + wetR * wetR), match);

            double o[2];
            if (delta) { o[0] = sumL - cleanL; o[1] = sumR - cleanR; }
            else { o[0] = sumL; o[1] = sumR; }
            o[0] *= outNow; o[1] *= outNow;
            outPow += (0.5 * (o[0] * o[0] + o[1] * o[1]) - outPow) * 0.0005;
            limiter.process (o, 2);
            out[0] = o[0]; out[1] = o[1];
        }

        void fillView (View& v) const
        {
            v.pull = (float) pull; v.shot = (float) shotEnv;
            for (int i = 0; i < 3; ++i)
            {
                v.inDb[i] = (float) lvDb[i];
                double g = det[i].gDb;
                if (! linked) g = 0.5 * (g + det[3 + i].gDb);
                v.gainDb[i] = (float) g;
            }
            v.outDb = (float) (10.0 * std::log10 (std::max (1.0e-12, outPow)) + 3.01);
            v.followDb = follow ? (float) (lineOff + Follow::kRef) : 0.0f; v.lineOff = (float) lineOff; v.follow = follow;
            v.matchDb = (float) matcher.db;
            v.xLo = (float) xs[0]; v.xHi = (float) xs[1];
            v.solo = solo;
        }

        double bandGainDb (int i) const { return det[i].gDb; }
        double matchGainDb() const { return matcher.db; }

    private:
        inline double bandGain (Det& d, double a, int i)
        {
            return crm::bandGain (d, a, bal, { upThr[i] + lineOff, downThr[i] + lineOff, upSlope[i], downSlope[i], atkC[i], relC[i], floorDb + 0.5 * lineOff }, lvDb[i]);
        }

        // Roast on one band's squeezed sample (c: the channel)
        inline double colour (double x, int i, int c)
        {
            if (roast > 0.0)
            {
                if (i == 2) return x * std::exp (-k10 * 9.0 * roast);
                if (c == 0)   // (both channels share these)
                {
                    ref[i] = std::exp (k10 * (std::min (downThr[i], -6.0) + lineOff + 4.0));
                    if (i == 0) biasZ = std::tanh (0.35 * roast);
                }
                const double k = 1.0 + 5.0 * roast, bias = 0.35 * roast, amt = std::min (1.0, roast * 2.0), u = x * k / ref[i];
                const double y = (i == 0 ? std::tanh (u + bias) - biasZ : curve[c].process (u, bias, biasZ)) * ref[i] / k * (1.0 + 1.6 * roast);   // (the low band makes nothing high enough to fold back)
                double& dc = dcS[c][i]; dc += (y - dc) * dcC;
                return (x + (y - dc - x) * amt) * (i == 0 ? std::exp (k10 * 2.5 * roast) : 1.0);
            }
            const double r = -roast;
            if (i == 0) return x * std::exp (-k10 * 5.0 * r);
            if (i == 1)
            {
                if (c == 0) ref[1] = std::exp (k10 * (std::min (downThr[1], -6.0) + lineOff + 2.0));
                air[c] = airOut[c][1].process (airOut[c][0].process (curve[c].process (airIn[c].process (x) * 4.0 / ref[1], 0.5, kTanhHalf) * ref[1])) * r * 1.1;
                return x * std::exp (-k10 * 1.5 * r);
            }
            return x * std::exp (k10 * 4.0 * r) + air[c];
        }
        void clearRoast()
        {
            for (int c = 0; c < 2; ++c)
            {
                curve[c].reset();
                for (double& d : dcS[c]) d = 0.0;
                airIn[c].reset(); for (auto& q : airOut[c]) q.reset(); air[c] = 0.0;
            }
        }
        // where Level match is heading for a sound at the followed level (typical band levels under its peak), so the first hit is not left behind
        double settledMatch() const
        {
            static const double lv[3] = { -13.0, -16.0, -28.0 };
            double clean = 0.0, wet = 0.0;
            for (int b = 0; b < 3; ++b)
            {
                double g = 0.0;
                if (lv[b] > downThr[b]) g -= (lv[b] - downThr[b]) * downSlope[b];
                if (lv[b] < upThr[b]) g += std::min (kMaxLift, (upThr[b] - lv[b]) * upSlope[b]);
                clean += std::pow (10.0, lv[b] * 0.1); wet += std::pow (10.0, (lv[b] + g) * 0.1);
            }
            return std::clamp (10.0 * std::log10 (clean / wet), -12.0, 12.0);
        }

        // the host turns denormals off, but a tail must not depend on it: tiny filter states go to zero
        void flushTiny()
        {
            for (auto& c : ch) crm::flushTiny (c);
            for (auto& d : det) if (d.pk < 1.0e-20) d.pk = 0.0;
            matcher.flushTiny();
            for (int c = 0; c < 2; ++c)
            {
                curve[c].u.flush(); curve[c].d.flush();
                for (double& d : dcS[c]) if (std::abs (d) < 1.0e-25) d = 0.0;
                for (auto* q : { &airIn[c], &airOut[c][0], &airOut[c][1] }) { if (std::abs (q->z1) < 1.0e-25) q->z1 = 0.0; if (std::abs (q->z2) < 1.0e-25) q->z2 = 0.0; }
            }
            if (outPow < 1.0e-30) outPow = 0.0;
        }

        void redoFilters() { for (auto& c : ch) crm::setSplit (c, sr, xs[0], xs[1]); }

        double sr = 48000.0, xs[2] = { -1.0, -1.0 };
        Chan ch[2];
        Det det[6];
        double lvDb[3] = { -120.0, -120.0, -120.0 };
        double upThr[3] = { -40.0, -40.0, -40.0 }, downThr[3] = { -24.0, -24.0, -24.0 }, upSlope[3] = {}, downSlope[3] = {}, atkC[3] = {}, relC[3] = {}, levelT[3] = { 1, 1, 1 }, levelNow[3] = { 1, 1, 1 };
        double pull = 0.4, pullNow = 0.4, inGain = 1.0, floorDb = -60.0, outT = 1.0, outNow = 1.0, inNow = 1.0;
        double smooth20 = 0.999, shotUp = 0.999, shotDown = 0.999, shotEnv = 0.0;
        double outPow = 0.0;
        Ballistics bal; LevelMatch matcher;
        static constexpr double k10 = 0.11512925464970229;                 // dB to e
        Follow mem; double lineOff = 0.0, roast = 0.0, roastT = 0.0, dcC = 0.001, dcS[2][3] = {}, air[2] = {};
        static constexpr double kTanhHalf = 0.46211715726000975;
        double ref[2] = { 1.0, 1.0 }, biasZ = 0.0;
        Curve curve[2]; sk::Biquad airIn[2], airOut[2][2]; double matchPow = 0.9999, matchGlide = 0.9999, quickC = 0.999; int quickAt = 14400; bool follow = false;
        int solo = 0, flushCount = 0;
        bool shot = false, linked = true, match = true, delta = false, first = true, dirty = true;
        sk::Limiter limiter;
    };

    // Surround: every pair (L R) (C) (Ls Rs) (Lsr Rsr) gets its own Crema (a centre is a pair of one); the LFE is only delayed by the
    // limiter's look-ahead, so it stays in time. Mono and stereo are the front pair alone.
    class Multi
    {
    public:
        using View = Dsp::View;

        void prepare (double sr)
        {
            for (auto& e : eng) e.prepare (sr);
            all.prepare (sr); all.reset();
            lfeLen = eng[0].getLatencySamples();
            lfe.assign ((size_t) lfeLen + 1, 0.0); lfePos = 0;
        }
        void reset() { for (auto& e : eng) e.reset(); all.reset(); std::fill (lfe.begin(), lfe.end(), 0.0); lfePos = 0; }
        void setParams (const float* v) { for (auto& e : eng) e.setParams (v); }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        int getLatencySamples() const { return eng[0].getLatencySamples(); }
        void fillView (View& v) const { eng[0].fillView (v); }

        inline void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            double o[2], res[8] = {};
            const Follow* f = nullptr;                    // more than two speakers: one memory for all of them (not the LFE), so quiet rears stay quiet
            if (n >= 6) { double a = 0.0; for (int k = 0; k < n; ++k) if (k != 3) a = std::max (a, std::abs (in[k])); all.step (a); f = &all; }
            eng[0].out2 (in[0], n >= 2 ? in[1] : in[0], o, f);
            res[0] = o[0]; if (n >= 2) res[1] = o[1];
            if (n >= 6)
            {
                eng[1].out2 (in[2], in[2], o, f); res[2] = o[0];
                if (! lfe.empty()) { lfe[(size_t) lfePos] = in[3]; lfePos = (lfePos + 1) % (int) lfe.size(); res[3] = lfe[(size_t) lfePos]; }
                eng[2].out2 (in[4], in[5], o, f); res[4] = o[0]; res[5] = o[1];
            }
            if (n >= 8) { eng[3].out2 (in[6], in[7], o, f); res[6] = o[0]; res[7] = o[1]; }
            for (int k = 0; k < 8; ++k) out[k] = k < n ? res[k] : 0.0;
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

        Dsp& engine (int p) { return eng[(size_t) p]; }

    private:
        std::array<Dsp, 4> eng; Follow all;
        std::vector<double> lfe; int lfePos = 0, lfeLen = 0;
    };
}
