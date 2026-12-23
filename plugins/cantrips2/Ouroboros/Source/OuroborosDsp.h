#pragma once

// Ouroboros DSP: any sound becomes a seamless loop (plain C++).
//
// LoopBuilder takes a stretch of the sound and hunts for the best place to
// join its tail to its head:
//   1. a coarse search on a decimated copy: for each candidate length, how well
//      does the sound there match the start of the loop (normalised correlation,
//      with a small cost for lengths far from the one you asked for)
//   2. a fine search at full rate around the best few candidates
//   3. the join: the head is faded into the tail's continuation (the next Seam
//      samples after the loop's end), with a correlation-adaptive law (equal
//      power when they differ, equal gain when they agree), the tail's level
//      matched to the head's, and, with Smear, both blurred in time by a few
//      grains (zero at both ends of the join, so it stays continuous)
// The loop is out[0..N): after out[N-1] comes out[0], and out[0] is the source
// sample that followed the end, so it is sample-exact continuous. The same
// builder runs in slices in the live engine and to the end for the file.
// No allocation in process() or begin().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkCapture.h"
#include "OuroborosParams.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace our
{
    class LoopBuilder
    {
    public:
        struct Spec { double end = 1.0, start = 0.0, seam = 0.25, match = 0.6, smear = 0.25; double breathe = 0.0, ghost = 0.0; };

        void prepare (int maxSamples)
        {
            out.assign ((size_t) std::max (16, maxSamples), 0.0f);
            sh.assign ((size_t) std::max (16, maxSamples), 0.0f);
            ds.assign ((size_t) std::max (16, maxSamples / kDec + 8), 0.0f);
            state = 4; ok = false;
        }

        // src must stay unchanged while it builds
        void begin (const float* source, int length, double sampleRate, const Spec& spec)
        {
            src = source; n = length; sr = sampleRate; sp = spec;
            ok = false; progress = 0.0f; score = 0.0; N = X = s = 0;
            if (n < 512 || n > (int) out.size() || src == nullptr) { state = 4; return; }
            // Start and End are places in the sound (fractions): the loop plays from Start and returns to it at End
            const int s0 = std::max (0, std::min (n - 512, (int) std::lround (std::max (0.0, std::min (1.0, spec.start)) * n)));
            int e0 = (int) std::lround (std::max (0.0, std::min (1.0, spec.end)) * n);
            e0 = std::max (e0, s0 + std::max (256, n / 20));
            const int T = std::max (128, std::min (n - s0, e0 - s0));
            X = std::max (64, std::min ((int) (spec.seam * T), std::min (T, n) / 2));
            X = std::min (X, n / 3);
            Nmax = std::max (X * 2, std::min (T, n - X - s0));
            s = std::max (0, std::min (s0, n - X * 3));
            const int r = (int) (Nmax * (0.02 + 0.28 * std::max (0.0, std::min (1.0, spec.match))));
            Nhi = std::min (n - X - s, Nmax + r / 3);
            Nlo = std::max (X * 2, Nmax - r);
            if (Nhi < Nlo) Nhi = Nlo = std::max (X * 2, std::min (Nmax, n - X - s));
            bestN = std::min (Nmax, Nhi);
            for (auto& c : cand) c = { -2.0, 0 };
            dPos = 0; cN = Nlo; fi = 0; fk = 0; fineBest = -2.0;
            rng.seed (0x51ed270bu + (uint32_t) n * 31u + (uint32_t) (spec.smear * 1000.0));
            state = 0;
        }

        // Runs about 'budget' multiply-adds of work. True when finished.
        bool step (int budget)
        {
            while (budget > 0 && state < 4)
            {
                if (state == 0)           // decimate (box average)
                {
                    const int nd = n / kDec;
                    const int stop = std::min (nd, dPos + 4096);
                    for (; dPos < stop; ++dPos)
                    {
                        double a = 0.0;
                        const float* p = src + (size_t) dPos * kDec;
                        for (int k = 0; k < kDec; ++k) a += p[k];
                        ds[(size_t) dPos] = (float) (a / kDec);
                    }
                    budget -= 4096 * kDec / 4;
                    if (dPos >= nd) { state = 1; prepCoarse(); }
                }
                else if (state == 1)      // coarse search
                {
                    int done = 0;
                    while (cN <= Nhi && done < 24 && budget > 0)
                    {
                        coarseOne (cN);
                        cN += kDec;
                        budget -= Wd * 2; ++done;
                    }
                    progress = 0.5f * (float) (cN - Nlo) / (float) std::max (1, Nhi - Nlo);
                    if (cN > Nhi) { state = 2; fi = 0; fk = 0; fineBest = -2.0; }
                }
                else if (state == 2)      // fine search around the best few
                {
                    if (fk >= kTop || cand[(size_t) fk].score < -1.5) { state = 3; startBuild(); continue; }
                    const int centre = cand[(size_t) fk].n;
                    const int lo = centre - kDec, hi = centre + kDec;
                    int done = 0;
                    if (fi == 0) fi = lo;
                    while (fi <= hi && done < 6 && budget > 0)
                    {
                        if (fi >= Nlo && fi <= Nhi)
                        {
                            const double sc = corrAt (fi, Wf, 1) - penalty (fi);
                            if (sc > fineBest) { fineBest = sc; bestN = fi; }
                        }
                        ++fi; ++done; budget -= Wf * 3;
                    }
                    if (fi > hi) { ++fk; fi = 0; }
                    progress = 0.5f + 0.2f * (float) fk / (float) kTop;
                }
                else if (state == 3)       // build the loop
                {
                    const int stop = std::min (N, bPos + 16384);
                    for (; bPos < stop; ++bPos) out[(size_t) bPos] = sample (bPos);
                    budget -= 16384 * 3;
                    progress = 0.7f + 0.3f * (float) bPos / (float) std::max (1, N);
                    if (bPos >= N) { finish(); state = 4; ok = true; progress = 1.0f; }
                }
            }
            return state >= 4;
        }

        void run() { while (! step (1 << 30)) {} }

        bool done() const { return state >= 4; }
        bool good() const { return ok; }
        int length() const { return ok ? N : 0; }
        int seamLength() const { return X; }
        int startSample() const { return s; }
        int sourceLength() const { return n; }
        double joinScore() const { return score; }
        float progressNow() const { return progress; }
        std::vector<float> out;

    private:
        std::vector<float> sh;

        // Breathe and Ghost (1.7): both are periodic in the loop length, so the join stays a join.
        double circ (const std::vector<float>& v, double pos) const
        {
            const double L = (double) N;
            pos = std::fmod (pos, L); if (pos < 0.0) pos += L;
            const int i0 = (int) pos, i1 = (i0 + 1) % N;
            const double fr = pos - i0;
            return v[(size_t) i0] * (1.0 - fr) + v[(size_t) i1] * fr;
        }
        void finish()
        {
            if (N < 64) return;
            if (sp.breathe > 0.0)
            {
                const double D = std::max (0.0, std::min (1.0, sp.breathe)) * 0.035 * sr;   // up to 35 ms of swell
                for (int i = 0; i < N; ++i)
                {
                    const double ph = 6.283185307179586 * (double) i / (double) N;
                    sh[(size_t) i] = (float) circ (out, (double) i - D * (std::sin (ph) + 0.35 * std::sin (2.0 * ph + 0.7)));
                }
                std::copy (sh.begin(), sh.begin() + N, out.begin());
            }
            if (sp.ghost > 0.0)
            {
                const double g = std::max (0.0, std::min (1.0, sp.ghost)) * 0.8, k = 1.0 / std::sqrt (1.0 + g * g);
                const int off = N / 2;
                for (int i = 0; i < N; ++i) sh[(size_t) i] = (float) ((out[(size_t) i] + g * out[(size_t) ((i + off) % N)]) * k);
                std::copy (sh.begin(), sh.begin() + N, out.begin());
            }
        }
        static constexpr int kDec = 32;
        static constexpr int kTop = 3;
        struct Cand { double score; int n; };

        double penalty (int cn) const
        {
            return 0.05 * std::abs (cn - Nmax) / (double) std::max (1, Nhi - Nlo + 1);
        }

        // normalised correlation of the head window with the window at the tail, times a level factor
        double corrAt (int cn, int W, int stride) const
        {
            const float* a = src + s;
            const float* b = src + s + cn;
            const int w = std::min (W, std::min (X, n - (s + cn)));
            if (w < 16) return -2.0;
            double dot = 0.0, ea = 0.0, eb = 0.0;
            for (int i = 0; i < w; i += stride) { dot += (double) a[i] * b[i]; ea += (double) a[i] * a[i]; eb += (double) b[i] * b[i]; }
            if (ea < 1.0e-12 || eb < 1.0e-12) return 0.0;
            const double ncc = dot / std::sqrt (ea * eb);
            const double lv = std::sqrt (std::min (ea, eb) / std::max (ea, eb));
            return ncc * std::sqrt (lv);
        }

        void prepCoarse() { Wd = std::max (8, std::min(X / kDec, 3000)); Wf = std::min (X, 6144); cN = Nlo; }

        void coarseOne (int cn)
        {
            const int ia = s / kDec, ib = (s + cn) / kDec;
            const int w = std::min (Wd, (int) (ds.size()) - ib - 1);
            if (w < 8 || ia + w >= (int) ds.size()) return;
            double dot = 0.0, ea = 0.0, eb = 0.0;
            for (int i = 0; i < w; ++i) { const double u = ds[(size_t) (ia + i)], v = ds[(size_t) (ib + i)]; dot += u * v; ea += u * u; eb += v * v; }
            double sc = 0.0;
            if (ea > 1.0e-14 && eb > 1.0e-14) sc = dot / std::sqrt (ea * eb) * std::pow (std::min (ea, eb) / std::max (ea, eb), 0.25);
            sc -= penalty (cn);
            // keep the best few, at least 4 steps apart
            for (int k = 0; k < kTop; ++k)
            {
                if (std::abs (cand[(size_t) k].n - cn) < 4 * kDec && cand[(size_t) k].score > -1.5)
                {
                    if (sc > cand[(size_t) k].score) { cand[(size_t) k] = { sc, cn }; std::sort (cand.begin(), cand.end(), [] (const Cand& x, const Cand& y) { return x.score > y.score; }); }
                    return;
                }
            }
            if (sc > cand[kTop - 1].score)
            {
                cand[kTop - 1] = { sc, cn };
                std::sort (cand.begin(), cand.end(), [] (const Cand& x, const Cand& y) { return x.score > y.score; });
            }
        }

        void startBuild()
        {
            N = std::max (X * 2, std::min (bestN, n - X - s));
            // join statistics at the chosen length
            score = std::max (0.0, corrAt (N, std::min (X, 16384), 1));
            const float* a = src + s;
            const float* b = src + s + N;
            double ea = 0.0, eb = 0.0, dot = 0.0;
            const int w = std::min (X, 16384);
            for (int i = 0; i < w; ++i) { ea += (double) a[i] * a[i]; eb += (double) b[i] * b[i]; dot += (double) a[i] * b[i]; }
            corr = (ea > 1.0e-12 && eb > 1.0e-12) ? std::max (0.0, dot / std::sqrt (ea * eb)) : 0.0;
            gainT = (eb > 1.0e-12 && ea > 1.0e-12) ? std::max (0.25, std::min (4.0, std::sqrt (ea / eb))) : 1.0;
            G = std::max (64, (int) (sr * (0.02 + 0.18 * sp.smear)));
            const int K = std::min ((int) offH.size() - 3, X / G + 3);
            for (int k = 0; k < K + 2; ++k) { offH[(size_t) k] = (float) (rng.bip() * 0.5 * G * sp.smear); offT[(size_t) k] = (float) (rng.bip() * 0.5 * G * sp.smear); }
            eh = em = et = emt = 0.0;
            envC = 1.0 - std::exp (-1.0 / std::max (16.0, 0.5 * G));
            bPos = 0;
        }

        inline float at (int idx) const { return src[std::max (0, std::min (n - 1, idx))]; }

        // a few overlapping grains, each reading from a little earlier or later
        inline double smeared (int base, int i, const std::array<float, 1024>& off) const
        {
            const int k0 = i / G;
            const double f = (double) (i - k0 * G) / (double) G;     // 0..1 across the hop
            // grains k0 (rising past its peak) and k0 + 1; weights hann-like, summing to 1
            const double w1 = 0.5 - 0.5 * std::cos (f * sk::pi);
            const double w0 = 1.0 - w1;
            return at (base + i + (int) off[(size_t) std::min (k0, 1020)]) * w0 + at (base + i + (int) off[(size_t) std::min (k0 + 1, 1021)]) * w1;
        }

        float sample (int i)
        {
            const double base = src[s + i];
            if (i >= X) return (float) base;
            const double u = ((double) i + 0.5) / (double) X;
            double h = base, t = src[s + N + i];
            if (sp.smear > 0.0)
            {
                const double m = sp.smear * std::sin (u * sk::pi) * std::sin (u * sk::pi);
                // keep the blurred sound at the loudness of the sound itself (a tone and noise blur very differently)
                const double hm = h * (1.0 - m) + smeared (s, i, offH) * m, tm = t * (1.0 - m) + smeared (s + N, i, offT) * m;
                eh += (h * h - eh) * envC; em += (hm * hm - em) * envC;
                et += (t * t - et) * envC; emt += (tm * tm - emt) * envC;
                h = hm * std::max (0.5, std::min (2.0, std::sqrt ((eh + 1.0e-12) / (em + 1.0e-12))));
                t = tm * std::max (0.5, std::min (2.0, std::sqrt ((et + 1.0e-12) / (emt + 1.0e-12))));
            }
            t *= 1.0 + (gainT - 1.0) * u;
            const double mixLin = corr * corr;
            const double gin = u * mixLin + std::sin (u * sk::pi * 0.5) * (1.0 - mixLin);
            const double gout = (1.0 - u) * mixLin + std::cos (u * sk::pi * 0.5) * (1.0 - mixLin);
            return (float) (h * gin + t * gout);
        }

        const float* src = nullptr;
        int n = 0, N = 0, X = 0, s = 0, Nmax = 0, Nlo = 0, Nhi = 0, bestN = 0, state = 4;
        int dPos = 0, cN = 0, fi = 0, fk = 0, Wd = 8, Wf = 1024, G = 1024, bPos = 0;
        double sr = 48000.0, fineBest = -2.0, corr = 0.0, gainT = 1.0, eh = 0.0, em = 0.0, et = 0.0, emt = 0.0, envC = 0.01;
        double score = 0.0;
        float progress = 0.0f;
        bool ok = false;
        Spec sp;
        std::vector<float> ds;
        std::array<Cand, kTop> cand {};
        std::array<float, 1024> offH {}, offT {};
        sk::Rng rng;
    };

    //==========================================================================
    class Dsp
    {
    public:
        static constexpr int SLOTS = 1;
        static constexpr double kMaxSeconds = 30.0;

        struct View
        {
            float level = 0.0f, in = 0.0f, loopSec = 0.0f, seamSec = 0.0f, startFrac = 0.0f, endFrac = 0.0f, join = 0.0f, build = 1.0f, head = 0.0f;
            bool playing = false, armed = false, recording = false, hasSound = false, hasLoop = false;
            int captures = 0, memVersion = 0;
            float recProgress = 0.0f, seconds = 0.0f;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            capture.prepare (sr, kMaxSeconds);
            builder.prepare (cap);
            front.assign ((size_t) cap, 0.0f);
            old.assign ((size_t) cap, 0.0f);
            fadeStep = 1.0 / (0.005 * sr); entStep = 1.0 / (0.020 * sr);
            limiter.prepareBassSafe (sr);
            spatial.prepare (sr);
            spatial.place (panL, -0.4, 0.0, 1.0, 0.0);
            spatial.place (panR, 0.4, 0.0, 0.0, 1.0);
            envOut.set (sr, 0.01, 0.15);
            envIn.set (sr, 0.005, 0.2);
            reset();
        }

        void reset()
        {
            capture.reset();
            limiter.reset();
            envOut.v = envIn.v = 0.0;
            playing = false; pos = 0; frontLen = 0; ctl = 0; outLvl = inLvl = 0.0;
            mg = 0.0; ent = 1.0; xfBuf = nullptr; xfLen = xfPos = 0;
            building = false; keyValid = false;
            snap = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) spatial.setMode (m);
        }

        void regenerate (unsigned int) {}

        void command (int c)
        {
            if (c == cmdPlay) { if (frontLen > 0) { if (playing) playing = false; else startPlay(); } else wantPlay = true; }
            else if (c == cmdStop) playing = false;   // (the loop fades out over 5 ms)
            else if (c == cmdArm) capture.toggle();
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
            ++memVersion;
        }

        void setParams (const float* v)
        {
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (--ctl <= 0) { ctl = kCtl; control(); }

            const double liveMono = 0.5 * (inL + inR);
            if ((capture.armed || capture.recording) && capture.process (liveMono, captureAllowed, mAudio.data(), mMeta.data(), cap))
            {
                ++memVersion;
                wantPlay = true;
            }
            inLvl = envIn.process (liveMono);

            // 1.15.0: Play and Stop ramp over 5 ms, and a loop that is rebuilt (or started again) while it sounds crossfades from where
            // the old one was over 20 ms (equal power); the loop used to start, stop and change on the spot, with a click
            double lp = 0.0;
            mg = playing ? std::min (1.0, mg + fadeStep) : std::max (0.0, mg - fadeStep);
            if (mg > 0.0 && frontLen > 0)
            {
                if (pos >= frontLen) pos = 0;
                double a = front[(size_t) pos++];
                if (ent < 1.0)
                {
                    ent = std::min (1.0, ent + entStep);
                    const double e = ent * 1.5707963267948966;
                    double b = 0.0;
                    if (xfBuf != nullptr && xfLen > 0) { if (xfPos >= xfLen) xfPos = 0; b = (*xfBuf)[(size_t) xfPos++]; }
                    a = a * std::sin (e) + b * std::cos (e);
                }
                lp = a * mg;
            }
            lpS += (lp - lpS) * 1.0;
            const double pass = glidePass (prm[pPass] > 0.5f ? 1.0 : 0.0);
            double oL = (inL * pass + lp) * kTrim * gainS, oR = (inR * pass + lp) * kTrim * gainS;

            spatial.begin (bus);
            bus.add (oL, panL);
            bus.add (oR, panR);
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            const double ol = std::abs (out[0]) + std::abs (out[1]);
            outLvl = std::max (outLvl * 0.9996, ol);
            envOut.process (ol);
        }

        void fillView (View& v) const
        {
            v.level = (float) std::min (1.0, outLvl * 1.6);
            v.in = (float) std::min (1.0, inLvl * 3.0);
            v.hasLoop = frontLen > 0;
            v.loopSec = (float) (frontLen / sr);
            v.seamSec = (float) (frontSeam / sr);
            const double n = mMeta.size() >= 3 ? std::max (1.0, (double) mMeta[0]) : 1.0;
            v.startFrac = (float) (frontStart / n);
            v.endFrac = (float) std::min (1.0, (frontStart + frontLen + frontSeam) / n);
            v.join = (float) frontJoin;
            v.build = building ? builder.progressNow() : 1.0f;
            v.head = frontLen > 0 ? (float) pos / (float) frontLen : 0.0f;
            v.playing = playing; v.armed = capture.armed; v.recording = capture.recording;
            v.hasSound = mMeta.size() >= 3 && mMeta[0] >= 512.0f;
            v.captures = capture.captures; v.memVersion = memVersion;
            v.recProgress = capture.progress();
            v.seconds = mMeta.size() >= 3 ? (float) (mMeta[0] / sr) : 0.0f;
        }

    private:
        static constexpr int kCtl = 64;
        static constexpr double kTrim = 0.8;
        static constexpr int kBudget = 60000;

        void control()
        {
            const auto P = [this] (int i) { return (double) prm[(size_t) i]; };
            gainT = sk::dbToLin (P (pOutput));
            gainS += (gainT - gainS) * (snap ? 1.0 : 0.3);
            limiter.setCeiling (sk::dbToLin (P (pCeiling)));
            snap = false;

            // does the loop need building?
            const long long key = (long long) (P (pEnd) * 11) * 1000000007LL + (long long) (P (pStart) * 7) * 100003LL + (long long) (P (pSeam) * 13) * 1009LL
                                + (long long) (P (pMatch) * 3) * 31LL + (long long) (P (pSmear) * 5) + (long long) memVersion * 7919LL
                                + (long long) std::lround (P (pBreathe)) * 104729LL + (long long) std::lround (P (pGhost)) * 1299721LL;
            const bool soundOk = mMeta.size() >= 3 && mMeta[0] >= 512.0f && ! capture.recording;
            if (soundOk && (! keyValid || key != lastKey))
            {
                LoopBuilder::Spec sp;
                sp.end = P (pEnd) * 0.01; sp.start = P (pStart) * 0.01; sp.seam = P (pSeam) * 0.01; sp.match = P (pMatch) * 0.01; sp.smear = P (pSmear) * 0.01;
                sp.breathe = P (pBreathe) * 0.01; sp.ghost = P (pGhost) * 0.01;
                builder.begin (mAudio.data(), std::min (cap, (int) mMeta[0]), sr, sp);
                building = true; lastKey = key; keyValid = true;
            }
            if (building && soundOk && ent >= 1.0)   // (a finished loop waits for a crossfade still running)
            {
                if (builder.step (kBudget))
                {
                    building = false;
                    if (builder.good())
                    {
                        if (mg > 0.0 && frontLen > 0) { std::swap (old, front); xfBuf = &old; xfLen = frontLen; xfPos = pos; ent = 0.0; }   // the loop now sounding fades out
                        std::swap (front, builder.out);
                        frontLen = builder.length(); frontSeam = builder.seamLength(); frontStart = builder.startSample(); frontJoin = builder.joinScore();
                        if (pos >= frontLen) pos = 0;
                        if (wantPlay) { startPlay(); wantPlay = false; }
                    }
                    else frontLen = 0;
                }
            }
        }

        // from the top of the loop; if it is sounding now, from where it is, crossfaded
        void startPlay()
        {
            if (mg > 0.0 && frontLen > 0 && ent >= 1.0) { xfBuf = &front; xfLen = frontLen; xfPos = pos; ent = 0.0; }
            pos = 0; playing = true;
        }

        //======================================================================
        double sr = 48000.0;
        // the track's own level glides over 10 ms (it clicked when switched); the first value is taken at once
        double passG = -1.0;
        inline double glidePass (double to) { const double st = 100.0 / sr; if (passG < 0.0) passG = to; else passG += std::max (-st, std::min (st, to - passG)); return passG; }
        int cap = 1440000, ctl = 0;
        bool snap = true, captureAllowed = true, building = false, keyValid = false, wantPlay = false;
        std::vector<float> old;
        const std::vector<float>* xfBuf = nullptr;
        int xfLen = 0, xfPos = 0;
        double mg = 0.0, ent = 1.0, fadeStep = 1.0 / 240.0, entStep = 1.0 / 960.0;
        long long lastKey = 0;
        std::array<float, kNumParams> prm {};
        std::vector<float> mAudio, mMeta;
        int memVersion = 0;
        sk::Capture capture;

        LoopBuilder builder;
        std::vector<float> front;
        int frontLen = 0, frontSeam = 0, frontStart = 0, pos = 0;
        double frontJoin = 0.0;
        bool playing = false;

        double gainT = 1.0, gainS = 1.0, outLvl = 0.0, inLvl = 0.0, lpS = 0.0;
        sk::Env envOut, envIn;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan panL, panR;
    };
}
