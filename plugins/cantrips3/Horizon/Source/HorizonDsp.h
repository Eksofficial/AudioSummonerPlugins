#pragma once

// Horizon DSP (plain C++): a sound falls into a black hole.
//
// Your sound (looped without a seam if it is shorter than the fall, or played once) is read at a rate that falls as it nears the
// horizon: rate = (1 - u)^(Pull - 1), u = how far along the fall (1 at the horizon). It starts at normal speed and slows for ever
// without quite stopping, so the end of the fall is the same few milliseconds stretched across seconds. Two readers share that clock:
//   - a tape reader (pitch follows the rate: the redshift) and
//   - a grain stretcher (two to three overlapping Hann grains: the time stretches, the pitch holds);
// Redshift blends them. Over the fall the highs close (a state-variable low-pass from 16 kHz down to Darkness), the dry sound is
// swallowed (1 - u^3), and these grow:
//   - Lensing: a ping-pong echo whose delay times stretch (the echoes bend as they repeat) and whose repeats darken, fed by the sound and
//     the disc; after the horizon nothing feeds it and it rings out as the last echo (Last Echo seconds);
//   - the Disc: a cloud of short grains of your sound that orbit round the stereo field (pan = sin of an angle that turns faster and
//     faster, pitch leaning with the side: a Doppler lean);
//   - Decay: erosion (a held, lower sample rate, fewer bits, holes) that grows with u^3 and stays at the end;
//   - Tidal Sub: a low note that swells and sinks.
//
// One sample at a time (Voice::next), so the audition on the track and the file render are the same code, and nothing allocates
// while playing. A take is the whole thing, the fall only (up to the horizon) or the last echo only (from the horizon).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkCapture.h"
#include "HorizonParams.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <vector>

namespace hzn
{
    enum Part { partWhole = 0, partFall = 1, partEcho = 2 };

    struct Settings
    {
        double length = 8.0, pull = 2.2, redshift = 0.6, lens = 0.55, decay = 0.45, darkHz = 700.0, disc = 0.4, orbitHz = 2.5, sub = 0.3, after = 4.0;
        double echoG = 1.0, outG = 1.0;
        bool loop = true;

        static Settings from (const float* p)
        {
            Settings s;
            s.length = p[pLength]; s.pull = std::max (1.0f, p[pPull]); s.redshift = p[pRedshift] * 0.01; s.lens = p[pLens] * 0.01; s.decay = p[pDecay] * 0.01;
            s.darkHz = p[pDark]; s.disc = p[pDisc] * 0.01; s.orbitHz = p[pOrbit]; s.sub = p[pSub] * 0.01; s.after = p[pAfter];
            s.echoG = sk::dbToLin (p[pEchoLvl]); s.outG = sk::dbToLin (p[pOutput]); s.loop = p[pLoop] > 0.5f;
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
            maxDelay = (int) (1.6 * sr) + 8;
            dlL.assign ((size_t) maxDelay, 0.0); dlR.assign ((size_t) maxDelay, 0.0);
            finished = true;
        }

        // x: the sound (mono, n samples, must stay valid while the voice plays). false if it is too short.
        bool begin (const float* x, int nIn, const Settings& s, unsigned seed, int part)
        {
            if (x == nullptr || nIn < 256) { finished = true; return false; }
            src = x; n = nIn; st = s;
            xf = std::max (1, std::min (n / 4, (int) (0.25 * sr)));
            loopLen = std::max (1, n - xf);
            Ls = std::max (1, (int) (st.length * sr));
            afterS = std::max (1, (int) (st.after * sr));
            tailFade = (int) (0.4 * sr);
            totalS = Ls + afterS + tailFade;
            rng.seed (seed * 2654435761u + 31u);
            pos = pos2 = 0.0; theta = 0.0; subPh = 0.0; spawnIn = 0; discIn = 0; hold = 0.0;
            for (auto& g : grains) g = Grain();
            for (auto& g : dgrains) g = DGrain();
            std::fill (dlL.begin(), dlL.end(), 0.0); std::fill (dlR.begin(), dlR.end(), 0.0);
            wp = 0; ic1 = ic2 = 0.0; dcX = dcY = 0.0; fbL = fbR = 0.0;
            for (int c = 0; c < 2; ++c) { holdCnt[c] = 0; held[c] = 0.0; holeLeft[c] = 0; }
            t = 0; part_ = part;
            endAt = (part == partFall) ? Ls : totalS;
            startAt = (part == partEcho) ? Ls : 0;
            finished = false; uNow = 0.0; rateNow = 1.0; erodeNow = 0.0; dBlock = 0;
            setFilter (0.0);
            // level hold: the loudness of the sound (gated, so a hit followed by silence is measured on the hit); the fall keeps near it
            { double e = 0.0; long long cnt = 0; const int m = std::min (n, (int) (10.0 * sr));
              for (int i = 0; i < m; ++i) { const double v = (double) x[i] * x[i]; if (v > 1e-5) { e += v; ++cnt; } }   // above -50 dB
              srcRms = cnt > 0 ? std::sqrt (e / (double) cnt) : 0.1; }
            envP = 0.0; agc = 1.0;
            return true;
        }

        bool done() const { return finished; }
        long long position() const { return t; }
        int fallSamples() const { return Ls; }
        int totalSamples() const { return totalS; }
        double progress() const { return uNow; }
        double rate() const { return rateNow; }
        double erode() const { return erodeNow; }
        double angle() const { return theta; }
        bool afterHorizon() const { return t >= Ls; }

        // One stereo sample. (The whole take is always run from the start: the last echo depends on the fall.)
        inline void next (double& l, double& r)
        {
            l = r = 0.0;
            if (finished) return;
            if (t >= endAt) { finished = true; return; }
            const bool falling = t < Ls;
            const double u = falling ? (double) t / (double) Ls : 1.0;
            uNow = u;

            // ---- the readers ----
            double sTape = 0.0, sGrain = 0.0;
            if (falling)
            {
                if ((dBlock++ & 7) == 0) { rateNow = std::pow (std::max (0.0, 1.0 - u), st.pull - 1.0); setFilter (u); }
                pos += rateNow; pos2 += std::max (rateNow, 0.03);
                if (st.redshift > 0.0) sTape = readAt (pos2);
                if (st.redshift < 1.0)
                {
                    if (--spawnIn <= 0)
                    {
                        const double lr = 1.0 - rateNow;
                        const int G = (int) ((0.09 + 0.16 * lr * lr) * sr);
                        for (auto& g : grains)
                            if (! g.on)
                            {
                                g.on = true; g.age = 0; g.len = G;
                                g.start = pos + (rateNow < 0.6 ? (rng.uni() - 0.5) * 0.5 * (double) G : 0.0);
                                break;
                            }
                        spawnIn = std::max (1, G / 2);
                    }
                    for (auto& g : grains)
                    {
                        if (! g.on) continue;
                        const double w = 0.5 - 0.5 * std::cos (sk::twoPi * (double) g.age / (double) g.len);
                        sGrain += readAt (g.start + (double) g.age) * w;
                        if (++g.age >= g.len) g.on = false;
                    }
                }
            }
            else rateNow = 0.0;
            double s = st.redshift * sTape + (1.0 - st.redshift) * sGrain;
            s = svf (s);
            // no DC from the slowed reader
            const double dc = s - dcX + 0.995 * dcY; dcX = s; dcY = dc; s = dc;
            const double dryG = falling ? 1.0 - u * u * u : 0.0;

            // ---- the disc ----
            double dL = 0.0, dR = 0.0;
            {
                const double om = 0.12 + (st.orbitHz - 0.12) * u * u;
                theta += sk::twoPi * om / sr; if (theta > sk::twoPi) theta -= sk::twoPi;
                if (falling && st.disc > 0.0 && --discIn <= 0)
                {
                    for (auto& g : dgrains)
                        if (! g.on)
                        {
                            g.on = true; g.age = 0; g.len = (int) ((0.06 + 0.07 * rng.uni()) * sr);
                            g.p = pos + (rng.uni() - 0.5) * 0.3 * sr;
                            g.inc = 1.0 + 0.12 * std::cos (theta) * (0.4 + 0.6 * u);
                            g.pan = std::sin (theta + (rng.uni() - 0.5) * 0.6);
                            g.gain = st.disc * (0.25 + 0.75 * u) * 0.5;
                            break;
                        }
                    discIn = (int) (sr / (12.0 + 30.0 * u) * (0.6 + 0.8 * rng.uni()));
                }
                for (auto& g : dgrains)
                {
                    if (! g.on) continue;
                    const double w = 0.5 - 0.5 * std::cos (sk::twoPi * (double) g.age / (double) g.len);
                    const double y = readAt (g.p + (double) g.age * g.inc) * w * g.gain;
                    const double a = (g.pan + 1.0) * 0.7853981633974483;
                    dL += y * std::cos (a); dR += y * std::sin (a);
                    if (++g.age >= g.len) g.on = false;
                }
            }

            // ---- the lensing echoes (they keep ringing after the horizon, fed by nothing) ----
            const double lensAmt = st.lens;
            double yL = 0.0, yR = 0.0;
            if (lensAmt > 0.0)
            {
                const double uu = std::min (1.0, u);
                const double d0 = 0.07 + 0.75 * lensAmt * std::pow (uu, 1.5);
                const double fb = std::min (0.86, lensAmt * (0.35 + 0.5 * uu));
                yL = tapAt (dlL, d0 * sr); yR = tapAt (dlR, d0 * 1.31 * sr);
                const double in = (s * 0.7 + 0.5 * (dL + dR)) * (0.5 + 0.5 * lensAmt);   // (the lens sees the sound the dry path has lost)
                fbL += (yR - fbL) * 0.35; fbR += (yL - fbR) * 0.35;         // each repeat is darker
                dlL[(size_t) wp] = std::tanh (in + fb * fbL); dlR[(size_t) wp] = std::tanh (in * 0.8 + fb * fbR);
                if (++wp >= maxDelay) wp = 0;
            }
            const double lensMix = lensAmt * (0.3 + 0.7 * std::min (1.0, u)) * 1.5;

            // ---- the tidal sub ----
            double sub = 0.0;
            if (st.sub > 0.0)
            {
                const double f = 40.0 * (1.0 - 0.35 * u);
                subPh += sk::twoPi * f / sr; if (subPh > sk::twoPi) subPh -= sk::twoPi;
                sub = std::sin (subPh) * st.sub * 0.45 * (falling ? u * u : 1.0);
            }

            double wl = s * dryG + dL + yL * lensMix + sub;
            double wr = s * dryG + dR + yR * lensMix + sub;

            if (falling)
            {
                // Level hold (1.1.0): the fall lost 6 to 10 dB against the sound (the dry path is swallowed, the highs close). A slow gain,
                // up to +6 dB, keeps the fall near 0.6 of the sound's own loudness; the last echo then rings out from where the fall ended.
                const double pw = 0.5 * (wl * wl + wr * wr);
                envP += (pw - envP) * (1.0 / (0.3 * sr));
                const double want = std::min (2.0, std::max (1.0, 0.6 * srcRms / std::sqrt (envP + 1e-12)));
                agc += (want - agc) * (want > agc ? 1.0 / (0.6 * sr) : 1.0 / (0.15 * sr));
                wl *= agc; wr *= agc;
            }

            // ---- erosion ----
            const double e = st.decay * (falling ? u * u * u : 1.0);
            erodeNow = e;
            if (e > 0.001) { wl = erodeCh (wl, 0, e); wr = erodeCh (wr, 1, e); }

            // ---- the last echo ----
            double g = 1.0;
            if (! falling)
            {
                const double m = (double) (t - Ls);
                g = std::pow (0.001, m / (double) afterS);
                g *= 1.0 + (st.echoG - 1.0) * std::min (1.0, m / (0.05 * sr));
                if (t >= Ls + afterS) g *= std::max (0.0, 1.0 - (double) (t - Ls - afterS) / (double) std::max (1, tailFade));
            }
            else if (part_ == partFall && t > Ls - (int) (0.03 * sr)) g = (double) (Ls - t) / (0.03 * sr);   // the fall file ends softly
            if (t < 64) g *= (double) t / 64.0;
            wl *= 0.95 * g * st.outG; wr *= 0.95 * g * st.outG;   // (after the fall the hold is frozen into the echoes it fed)
            ++t;
            if (t <= startAt) return;                                           // (the part before the take: run, not heard)
            l = softLimit (wl); r = softLimit (wr);
            if (! std::isfinite (l)) l = 0.0;
            if (! std::isfinite (r)) r = 0.0;
        }

    private:
        struct Grain { bool on = false; double start = 0.0; int age = 0, len = 1; };
        struct DGrain { bool on = false; double p = 0.0, inc = 1.0, pan = 0.0, gain = 0.0; int age = 0, len = 1; };

        static inline double softLimit (double x)
        {
            const double a = std::abs (x);
            if (a < 0.85) return x;
            return (x < 0 ? -1.0 : 1.0) * (0.85 + 0.15 * std::tanh ((a - 0.85) / 0.15));
        }

        // the sound as a seamless loop (or played once, then nothing)
        inline double fetch (long long i) const
        {
            if (st.loop)
            {
                i %= loopLen; if (i < 0) i += loopLen;
                if (i < xf)
                {
                    const double w = (double) i / (double) xf;
                    return (double) src[(size_t) i] * std::sin (w * 1.5707963267948966) + (double) src[(size_t) (loopLen + i)] * std::cos (w * 1.5707963267948966);
                }
                return (double) src[(size_t) i];
            }
            return (i < 0 || i >= n) ? 0.0 : (double) src[(size_t) i];
        }
        inline double readAt (double p) const
        {
            const long long i = (long long) std::floor (p);
            const double f = p - (double) i;
            const double y0 = fetch (i - 1), y1 = fetch (i), y2 = fetch (i + 1), y3 = fetch (i + 2);
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }
        // a delay line tap, linear, d samples back from the write point
        inline double tapAt (const std::vector<double>& line, double d) const
        {
            d = std::max (1.0, std::min ((double) maxDelay - 4.0, d));
            double rp = (double) wp - d; if (rp < 0.0) rp += (double) maxDelay;
            const int i0 = (int) rp, i1 = i0 + 1 >= maxDelay ? 0 : i0 + 1;
            const double f = rp - (double) i0;
            return line[(size_t) i0] * (1.0 - f) + line[(size_t) i1] * f;
        }

        // erosion for one channel: a held (lower-rate) sample, fewer bits, and holes
        inline double erodeCh (double x, int c, double e)
        {
            if (--holdCnt[c] <= 0)
            {   // a new held sample, with fewer bits (the depth is fixed for as long as it is held)
                const double lv = std::pow (2.0, 16.0 - 11.0 * e);
                held[c] = std::round (x * lv) / lv;
                holdCnt[c] = std::max (1, (int) (1.0 + 23.0 * e * e + 3.0 * e * rng.uni()));
            }
            double y = held[c];
            if (holeLeft[c] > 0) { --holeLeft[c]; y = 0.0; }
            else if (rng.uni() < e * e * 0.00012) holeLeft[c] = (int) ((0.005 + 0.055 * rng.uni()) * sr);
            return y;
        }

        // a state-variable low-pass (trapezoidal), steady at any cutoff
        void setFilter (double u)
        {
            const double open = 16000.0, closed = std::min (st.darkHz, open);
            const double fc = open * std::pow (closed / open, std::pow (std::min (1.0, u), 1.3));
            const double q = 0.8 + 1.0 * std::min (1.0, u);
            g_ = std::tan (sk::pi * sk::clampd (fc, 20.0, sr * 0.45) / sr);
            const double kk = 1.0 / q;
            a1 = 1.0 / (1.0 + g_ * (g_ + kk)); a2 = g_ * a1; a3 = g_ * a2;
        }
        inline double svf (double x)
        {
            const double v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0 * v1 - ic1; ic2 = 2.0 * v2 - ic2;
            return v2;
        }

        double sr = 48000.0, pos = 0.0, pos2 = 0.0, theta = 0.0, subPh = 0.0, hold = 0.0;
        double uNow = 0.0, rateNow = 1.0, erodeNow = 0.0;
        double srcRms = 0.1, envP = 0.0, agc = 1.0;
        double g_ = 0.1, a1 = 1.0, a2 = 0.0, a3 = 0.0, ic1 = 0.0, ic2 = 0.0, dcX = 0.0, dcY = 0.0, fbL = 0.0, fbR = 0.0;
        const float* src = nullptr;
        int n = 0, loopLen = 1, xf = 1, Ls = 1, afterS = 1, tailFade = 1, totalS = 1, part_ = 0, dBlock = 0, spawnIn = 0, discIn = 0, maxDelay = 1, wp = 0;
        int holdCnt[2] {}, holeLeft[2] {};
        double held[2] {};
        long long t = 0, endAt = 0, startAt = 0;
        bool finished = true;
        Settings st;
        sk::Rng rng;
        std::array<Grain, 4> grains {};
        std::array<DGrain, 12> dgrains {};
        std::vector<double> dlL, dlR;
    };

    // A whole take, now (the editor's render thread). Fills L and R. false if cancelled or too short.
    inline bool renderTake (const float* x, int n, double sr, const float* prm, unsigned seed, int part,
                            std::vector<float>& L, std::vector<float>& R, const std::atomic<bool>* cancel = nullptr)
    {
        Voice v; v.prepare (sr);
        if (! v.begin (x, n, Settings::from (prm), seed, part)) return false;
        const int total = v.totalSamples(), fall = v.fallSamples();
        const int from = part == partEcho ? fall : 0, to = part == partFall ? fall : total;
        L.assign ((size_t) (to - from), 0.0f); R.assign ((size_t) (to - from), 0.0f);
        for (int i = 0; i < to; ++i)
        {
            double l, r; v.next (l, r);
            if (i >= from) { L[(size_t) (i - from)] = (float) l; R[(size_t) (i - from)] = (float) r; }
            if ((i & 0xffff) == 0 && cancel != nullptr && cancel->load()) return false;
        }
        return true;
    }

    //==========================================================================
    class Dsp
    {
    public:
        static constexpr int SLOTS = 1;
        static constexpr double kMaxSeconds = 30.0;
        static constexpr int kHist = 96;

        struct View
        {
            std::array<float, kHist> hist {};              // recent output levels, newest last
            float level = 0.0f, pos = 0.0f, u = 0.0f, rate = 1.0f, erode = 0.0f, theta = 0.0f, lengthSec = 8.0f, afterSec = 4.0f;
            int memVersion = 0, captures = 0;
            bool hasSound = false, armed = false, recording = false, playing = false, after = false;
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
            double l = inL, r = inR;                       // not auditioning: the track passes straight through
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
            v.lengthSec = (float) cfg.length; v.afterSec = (float) cfg.after;
            v.memVersion = memVersion; v.hasSound = mMeta.size() >= 3 && mMeta[0] >= 512.0f;
            v.armed = capture.armed; v.recording = capture.recording; v.playing = playing; v.captures = capture.captures;
            v.pos = 0.0f; v.u = 0.0f; v.rate = 1.0f; v.erode = 0.0f; v.theta = 0.0f; v.after = false;
            if (playing)
            {
                const double total = cfg.length + cfg.after;
                v.pos = (float) (voice.position() / sr / std::max (0.001, total));
                v.u = (float) voice.progress(); v.rate = (float) voice.rate(); v.erode = (float) voice.erode(); v.theta = (float) voice.angle(); v.after = voice.afterHorizon();
            }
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
