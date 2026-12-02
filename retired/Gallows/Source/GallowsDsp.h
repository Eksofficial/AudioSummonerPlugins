#pragma once

// Gallows DSP (plain C++): tension and release.
//
// Your sound (looped without a seam if it is shorter than the build) climbs an Arc over Length:
//   the filter closes, the pitch sags (a tape slowing), a pulse quickens and deepens, the level rises;
// then the Hush (the sound fades away and the quiet holds) and, at the Snap, the blow:
//   a sub drop, a thump, your own sound at full brightness, and the aftermath (a dark room ringing out).
//
// One sample at a time (Voice::next), so the audition on the track and the file render are the same code
// and nothing allocates while playing. A take is the whole thing, the build only (up to the Snap) or
// the blow only (from the Snap).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkCapture.h"
#include "GallowsParams.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <vector>

namespace gal
{
    enum Part { partWhole = 0, partBuild = 1, partBlow = 2 };

    struct Settings
    {
        double length = 6.0, shape = 0.5, hush = 0.4, impact = 0.7, after = 3.0;
        double openHz = 14000.0, closedHz = 350.0, sagSt = -5.0, pulseHz = 10.0, pulseDepth = 0.45;
        double subHz = 48.0, toneHz = 5000.0, hitSrc = 0.6, buildG = 1.0, hitG = 1.0, outG = 1.0;

        static Settings from (const float* p)
        {
            Settings s;
            s.length = p[pLength]; s.shape = p[pShape] * 0.01; s.hush = p[pHush] * 0.001; s.impact = p[pImpact] * 0.01;
            s.after = p[pAfter]; s.openHz = p[pOpen]; s.closedHz = std::min ((double) p[pClosed], (double) p[pOpen]);
            s.sagSt = std::min (0.0, (double) p[pSag]); s.pulseHz = p[pPulse]; s.pulseDepth = p[pPulseDepth] * 0.01;
            s.subHz = p[pSub]; s.toneHz = p[pTone]; s.hitSrc = p[pHitSrc] * 0.01;
            s.buildG = sk::dbToLin (p[pBuildLvl]); s.hitG = sk::dbToLin (p[pHitLvl]); s.outG = sk::dbToLin (p[pOutput]);
            return s;
        }
    };

    //==========================================================================
    class Voice
    {
    public:
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            fdn.prepare (sr, 2.5, 9101u);
            finished = true;
        }

        // x: the sound (mono, n samples, must stay valid while the voice plays). false if it is too short.
        bool begin (const float* x, int nIn, const Settings& s, unsigned seed, int part)
        {
            if (x == nullptr || nIn < 256) { finished = true; return false; }
            src = x; n = nIn; st = s; partKind = part;
            xf = std::max (1, std::min (n / 4, (int) (0.25 * sr)));
            loopLen = n - xf;
            Ls = std::max (1, (int) (st.length * sr));
            hushS = std::min ((int) (st.hush * sr), std::max (0, Ls - (int) (0.5 * sr)));
            buildEnd = Ls - hushS;                                      // the arc reaches 1 here
            fallS = std::max (1, std::min (hushS, (int) (std::min (st.hush * 0.35, 0.25) * sr)));
            afterS = (int) (st.after * sr);
            tailFade = (int) (0.3 * sr);
            totalS = Ls + afterS + tailFade;
            k = std::pow (2.0, (st.shape - 0.5) * 3.2);                 // shape 0 -> early (k < 1), 0.5 -> straight, 1 -> late (k > 1)
            rng.seed (seed * 2654435761u + 77u);
            pos = 0.0; ph = 0.0; subPh = 0.0; noiseLp = 0.0; dBlock = 0;
            ic1 = ic2 = 0.0; tailLp = 0.0; tailLp2 = 0.0;
            fdn.reset();
            fdn.set (0.9 + 0.8 * st.impact, std::max (0.3, st.after), std::min (st.toneHz * 1.4, 14000.0), 1.0);
            toneC = sk::lpCoef (st.toneHz, sr);
            t = (part == partBlow) ? (long long) Ls : 0;
            endAt = (part == partBuild) ? (long long) Ls : (long long) totalS;
            finished = false; arcNow = 0.0;
            setFilter (0.0);
            return true;
        }

        // jump straight to the blow (the SNAP button)
        void snap() { if (! finished && t < Ls) t = Ls; }

        bool done() const { return finished; }
        long long position() const { return t; }
        int totalSamples() const { return (int) endAt - (partKind == partBlow ? Ls : 0); }
        int snapSample() const { return Ls; }
        int hushSamples() const { return hushS; }
        double arc() const { return arcNow; }
        bool inBlow() const { return t >= Ls; }

        inline void next (double& l, double& r)
        {
            l = r = 0.0;
            if (finished) return;
            if (t >= endAt) { finished = true; return; }
            double out = 0.0, wl = 0.0, wr = 0.0;
            if (t < Ls)
            {
                // ---- the build ----
                const double u = t < buildEnd ? (double) t / (double) std::max (1, buildEnd) : 1.0;
                const double a = std::pow (u, k);
                arcNow = a;
                const double rate = std::pow (2.0, st.sagSt * a / 12.0);
                double s = hermite (pos);
                pos += rate; while (pos >= (double) loopLen) pos -= (double) loopLen;
                if ((dBlock++ & 15) == 0) setFilter (a);
                s = svf (s);
                const double hz = 1.0 + (st.pulseHz - 1.0) * a * a;
                ph += sk::twoPi * hz / sr; if (ph > sk::twoPi) ph -= sk::twoPi;
                const double gate = 1.0 - st.pulseDepth * a * 0.5 * (1.0 - std::cos (ph));
                const double lvl = st.buildG * (0.35 + 0.65 * std::pow (a, 0.8));
                double hg = 1.0;
                if (t >= buildEnd)
                {
                    const double h = (double) (t - buildEnd) / (double) fallS;
                    hg = h < 1.0 ? 0.5 + 0.5 * std::cos (sk::pi * h) : 0.0;
                }
                out = s * gate * lvl * hg;
                // a hair of fade-in so a take never starts with a click
                if (t < 64) out *= (double) t / 64.0;
                wl = wr = out;
            }
            else
            {
                // ---- the blow and its aftermath ----
                const long long m = t - Ls;
                const double ht = (double) m / sr;
                const double tau = 0.35 + 1.0 * st.impact;
                const double f = st.subHz * (1.0 + 0.8 * std::exp (-ht / 0.05));
                subPh += sk::twoPi * f / sr; if (subPh > sk::twoPi) subPh -= sk::twoPi;
                const double ramp = std::min (1.0, ht / 0.002);
                double sub = std::sin (subPh) * std::exp (-ht / tau) * st.impact * 0.9 * ramp;
                noiseLp = 0.82 * noiseLp + 0.18 * rng.bip();
                const double thump = noiseLp * std::exp (-ht / 0.04) * 0.9 * st.impact;
                double own = 0.0;
                if (m < (long long) n) own = (double) src[(size_t) m] * std::exp (-ht / 0.8) * st.hitSrc;
                const double hit = (sub + thump + own) * st.hitG;
                double fl, fr;
                fdn.process (hit * (0.35 + 0.4 * st.impact), fl, fr);
                tailLp = toneC * tailLp + (1.0 - toneC) * fl; tailLp2 = toneC * tailLp2 + (1.0 - toneC) * fr;
                wl = 0.7 * (hit + tailLp * 1.6 * st.hitG); wr = 0.7 * (hit + tailLp2 * 1.6 * st.hitG);   // (0.7: a full blow sits near 0 dBFS; the limiter catches the rare over)
                if (t >= Ls + afterS)
                {
                    const double g = 1.0 - (double) (t - Ls - afterS) / (double) std::max (1, tailFade);
                    wl *= std::max (0.0, g); wr *= std::max (0.0, g);
                }
            }
            l = softLimit (wl * st.outG); r = softLimit (wr * st.outG);
            if (! std::isfinite (l)) l = 0.0;
            if (! std::isfinite (r)) r = 0.0;
            ++t;
        }

    private:
        static inline double softLimit (double x)
        {
            const double a = std::abs (x);
            if (a < 0.85) return x;
            return (x < 0 ? -1.0 : 1.0) * (0.85 + 0.15 * std::tanh ((a - 0.85) / 0.15));
        }

        // the sound as a seamless loop of loopLen samples
        inline double loopAt (long long i) const
        {
            i %= loopLen; if (i < 0) i += loopLen;
            if (i < xf)
            {
                const double w = (double) i / (double) xf;
                return (double) src[(size_t) i] * std::sin (w * 1.5707963267948966) + (double) src[(size_t) (loopLen + i)] * std::cos (w * 1.5707963267948966);
            }
            return (double) src[(size_t) i];
        }
        inline double hermite (double p) const
        {
            const long long i = (long long) std::floor (p);
            const double f = p - (double) i;
            const double y0 = loopAt (i - 1), y1 = loopAt (i), y2 = loopAt (i + 1), y3 = loopAt (i + 2);
            const double c0 = y1, c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + c0;
        }

        // a state-variable low-pass (trapezoidal), steady at any cutoff
        void setFilter (double a)
        {
            const double fc = st.openHz * std::pow (std::max (1.0e-3, st.closedHz / st.openHz), a);
            const double q = 0.8 + 1.4 * a;
            g = std::tan (sk::pi * sk::clampd (fc, 20.0, sr * 0.45) / sr);
            const double kk = 1.0 / q;
            a1 = 1.0 / (1.0 + g * (g + kk)); a2 = g * a1; a3 = g * a2;
        }
        inline double svf (double x)
        {
            const double v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0 * v1 - ic1; ic2 = 2.0 * v2 - ic2;
            return v2;
        }

        double sr = 48000.0, k = 1.0, pos = 0.0, ph = 0.0, subPh = 0.0, noiseLp = 0.0, arcNow = 0.0;
        double g = 0.1, a1 = 1.0, a2 = 0.0, a3 = 0.0, ic1 = 0.0, ic2 = 0.0, toneC = 0.5, tailLp = 0.0, tailLp2 = 0.0;
        const float* src = nullptr;
        int n = 0, loopLen = 1, xf = 1, Ls = 1, hushS = 0, buildEnd = 1, fallS = 1, afterS = 0, tailFade = 1, totalS = 1, partKind = 0, dBlock = 0;
        long long t = 0, endAt = 0;
        bool finished = true;
        Settings st;
        sk::Rng rng;
        sk::Fdn8 fdn;
    };

    // A whole take, now (the editor's render thread). Fills L and R. false if cancelled or too short.
    inline bool renderTake (const float* x, int n, double sr, const float* prm, unsigned seed, int part,
                            std::vector<float>& L, std::vector<float>& R, const std::atomic<bool>* cancel = nullptr)
    {
        Voice v; v.prepare (sr);
        if (! v.begin (x, n, Settings::from (prm), seed, part)) return false;
        const int total = v.totalSamples();
        L.assign ((size_t) total, 0.0f); R.assign ((size_t) total, 0.0f);
        for (int i = 0; i < total; ++i)
        {
            double l, r; v.next (l, r);
            L[(size_t) i] = (float) l; R[(size_t) i] = (float) r;
            if ((i & 0xffff) == 0 && cancel != nullptr && cancel->load()) return false;
        }
        return true;
    }

    //==========================================================================
    class Dsp
    {
    public:
        static constexpr int SLOTS = 1;
        static constexpr double kMaxSeconds = 60.0;
        static constexpr int kHist = 96;

        struct View
        {
            std::array<float, kHist> hist {};              // recent output levels, newest last
            float level = 0.0f, pos = 0.0f, arc = 0.0f, snapAt = 0.0f, lengthSec = 6.0f, hushSec = 0.4f, afterSec = 3.0f;
            int memVersion = 0, captures = 0;
            bool hasSound = false, armed = false, recording = false, playing = false, blow = false;
            float recProgress = 0.0f;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            capture.prepare (sr, kMaxSeconds);
            voice.prepare (sr);
            prm.fill (0.0f);
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            derive();
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            reset();
        }

        void reset()
        {
            capture.reset(); playing = false; lvl = 0.0; hist.fill (0.0f); histMax = 0.0; histTick = 0;
        }

        void regenerate (unsigned int s) { seed = s ? s : 1u; }
        void setOutput (sk::OutMode, double) {}
        void setTransport (double, double, bool) {}
        int getLatencySamples() const { return 0; }
        int maxLatencySamples() const { return 0; }

        void command (int c)
        {
            if (c == cmdArm) { playing = false; capture.toggle(); }
            else if (c == cmdPlay)
            {
                if (playing) { playing = false; return; }
                if (mMeta.size() < 3 || mMeta[0] < 512.0f || capture.recording) return;
                const int len = std::min ((int) mMeta[0], (int) mAudio.size());
                playing = voice.begin (mAudio.data(), len, cfg, seed, partWhole);
            }
            else if (c == cmdSnap) { if (playing) voice.snap(); }
        }

        // ---- your sound (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
            {
                mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
                mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            }
            playing = false;
            ++memVersion;
        }

        void setParams (const float* v)
        {
            if (std::memcmp (prm.data(), v, sizeof (float) * (size_t) kNumParams) == 0) return;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            derive();
        }

        inline void process (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;
            if ((capture.armed || capture.recording) && capture.process (0.5 * (inL + inR), captureAllowed, mAudio.data(), mMeta.data(), cap)) ++memVersion;
            double l = inL * cfg.outG, r = inR * cfg.outG;       // not auditioning: the track passes straight through
            if (playing)
            {
                voice.next (l, r);
                if (voice.done()) playing = false;
            }
            out[0] = l; out[1] = r;
            for (int k = 2; k < 8; ++k) out[k] = 0.0;
            lvl = std::max (lvl * 0.9997, std::abs (l) + std::abs (r));
            histMax = std::max (histMax, std::abs (l) + std::abs (r));
            if (++histTick >= (int) (sr * 0.05))
            {
                histTick = 0;
                for (int i = 0; i < kHist - 1; ++i) hist[(size_t) i] = hist[(size_t) i + 1];
                hist[kHist - 1] = (float) std::min (1.0, histMax * 0.9); histMax = 0.0;
            }
        }

        void fillView (View& v) const
        {
            v.hist = hist; v.level = (float) std::min (1.0, lvl * 1.5);
            v.lengthSec = (float) cfg.length; v.hushSec = (float) cfg.hush; v.afterSec = (float) cfg.after;
            v.memVersion = memVersion; v.hasSound = mMeta.size() >= 3 && mMeta[0] >= 512.0f;
            v.armed = capture.armed; v.recording = capture.recording; v.playing = playing; v.captures = capture.captures;
            v.recProgress = capture.progress();
            v.pos = 0.0f; v.arc = 0.0f; v.blow = false;
            const double total = cfg.length + cfg.after;
            v.snapAt = (float) (cfg.length / std::max (0.001, total));
            if (playing) { v.pos = (float) (voice.position() / sr / std::max (0.001, total)); v.arc = (float) voice.arc(); v.blow = voice.inBlow(); }
        }

    private:
        void derive() { cfg = Settings::from (prm.data()); }

        double sr = 48000.0, lvl = 0.0, histMax = 0.0;
        int cap = 0, memVersion = 0, histTick = 0;
        unsigned seed = 1u;
        std::array<float, kNumParams> prm {};
        std::array<float, kHist> hist {};
        std::vector<float> mAudio, mMeta;
        Settings cfg;
        Voice voice;
        bool captureAllowed = true, playing = false;
        sk::Capture capture;
    };
}
