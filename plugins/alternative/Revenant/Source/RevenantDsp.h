#pragma once

// Revenant DSP (plain C++): the classic reverse reverb, made from the sound itself.
//
//   reverse the sound  ->  put a reverb on it, and let the reverb ring out (the Tail)  ->  reverse the result.
//
// The result is the whole sound's reversed reverb: it starts before the sound, builds up to the moment the
// sound starts and carries on underneath it, with the sound's own phrases ghosting in backwards. It is
// N + Tail long, and the sound belongs at Tail (plus Gap) from its start. Render mode gives you that 100 %
// wet (drag it out and lay the sound on it); Live mode lays it into the track's output timeline.
//
// Live: the plugin reports a latency L (the Look-ahead). The voice comes out L late, so everything the plugin
// hears is L ahead of what it plays. A phrase is found (an onset, then quiet for Pause), taken whole (up to
// Longest Phrase), and made into its reverse reverb a few samples per call (no spike, no allocation in
// process()). That has to finish before the start of the swell reaches the output:
//   L >= phrase + Tail + Gap + Pause + a margin,
// so Tail and the longest phrase are shortened if the Look-ahead cannot hold them.
// Offline (the file render) is the same Reverser run to the end on the whole file.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkCapture.h"
#include "RevenantParams.h"
#include "RevenantTension.h"
#include "../../Aether/Source/AetherEngine.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <memory>
#include <thread>
#include <vector>

namespace rev
{
    //==========================================================================
    // sound in, its reversed reverb out (whole-sound, in steps)
    class Reverser
    {
    public:
        struct Settings { double pitch = 0.0, shimmer = 0.0, size = 1.0, toneHz = 6000.0, width = 0.8, curve = 0.0, level = 1.0; int tail = 0, gap = 0; };

        static Settings settingsFrom (const float* p, double sr)
        {
            Settings s;
            s.pitch = p[pPitch]; s.shimmer = p[pShimmer] * 0.01;
            s.size = 0.5 + p[pSize] * 0.01 * 1.9;
            s.toneHz = p[pDark]; s.width = p[pWidth] * 0.01; s.curve = p[pCurve] * 0.01;
            s.level = sk::dbToLin (p[pLevel]);
            s.tail = (int) (p[pSwell] * sr); s.gap = (int) (p[pGap] * 0.001 * sr);
            return s;
        }

        void prepare (double sampleRate, int maxN, int maxTail)
        {
            sr = sampleRate; capN = maxN; capT = maxTail;
            headIn.assign ((size_t) capN, 0.0f); headA.assign ((size_t) capN, 0.0f); headB.assign ((size_t) capN, 0.0f);
            revL.assign ((size_t) (capN + capT), 0.0f); revR.assign ((size_t) (capN + capT), 0.0f);
            engA.prepare (sr); engB.prepare (sr); fdn.prepare (sr, 2.5, 9001u);
            active = false;
        }

        // x: n samples (mono). Returns false if there is nothing to do.
        bool begin (const float* x, int nIn, const Settings& s)
        {
            n = std::min (nIn, capN);
            if (n < 64) { active = false; return false; }
            st = s; st.tail = std::max (1, std::min (st.tail, capT));
            std::copy (x, x + n, headIn.begin());
            const int f = std::min (n / 4, (int) (0.01 * sr));   // a hair of fade on the sound's own edge
            for (int i = 0; i < f; ++i) headIn[(size_t) (n - 1 - i)] *= (float) i / (float) f;
            srcPeak = 1.0e-9;
            for (int i = 0; i < n; ++i) srcPeak = std::max (srcPeak, (double) std::abs (headIn[(size_t) i]));
            usePitch = std::abs (st.pitch) > 0.01; useShim = st.shimmer > 0.001;
            aether::Params p; p.quality = 0; p.tonalityHz = 20000.0f; p.formantLock = false; p.link = false; p.mix = 1.0f; p.transient = 0.5f;
            if (usePitch) { p.semitones = (float) st.pitch; engA.set (p); engA.reset(); }
            if (useShim) { p.semitones = (float) st.pitch + 12.0f; engB.set (p); engB.reset(); }
            flush = (usePitch || useShim) ? engA.latency() : 0;
            fdn.reset(); fdn.set (st.size, std::max (0.3, (double) st.tail / sr), std::min (st.toneHz * 1.4, 14000.0), 1.0);
            lpC = sk::lpCoef (st.toneHz, sr); lpL = lpR = 0.0;
            total = n + st.tail; jobPos = 0; peak = 1.0e-9; scale = 1.0;
            phase = (usePitch || useShim) ? 0 : 1; active = true;
            return true;
        }

        // work out about 'budget' units; true when the whole job is done
        bool step (int budget)
        {
            if (! active) return true;
            if (phase == 0)             // the pitch pass (forward)
            {
                for (int k = 0; k < budget && jobPos < n + flush; ++k, ++jobPos)
                {
                    const float x = jobPos < n ? headIn[(size_t) jobPos] : 0.0f;
                    float a = x, b = 0.0f, c = 0.0f, d = 0.0f;
                    if (usePitch) engA.process (x, x, a, b);
                    if (useShim) engB.process (x, x, c, d);
                    if (jobPos >= flush) { headA[(size_t) (jobPos - flush)] = usePitch ? a : x; headB[(size_t) (jobPos - flush)] = c; }
                }
                if (jobPos >= n + flush) { phase = 1; jobPos = 0; }
            }
            else if (phase == 1)        // the reverb rings over the reversed sound, then on into its tail
            {
                const bool pitched = usePitch || useShim;
                const double ga = useShim ? (1.0 - 0.5 * st.shimmer) : 1.0;
                for (int k = 0; k < budget && jobPos < total; ++k, ++jobPos)
                {
                    double x = 0.0;
                    if (jobPos < n)
                    {
                        const int j = n - 1 - jobPos;
                        x = pitched ? headA[(size_t) j] * ga + headB[(size_t) j] * st.shimmer : headIn[(size_t) j];
                    }
                    double l, r; fdn.process (x, l, r);
                    lpL = lpC * lpL + (1.0 - lpC) * l; lpR = lpC * lpR + (1.0 - lpC) * r;
                    revL[(size_t) jobPos] = (float) lpL; revR[(size_t) jobPos] = (float) lpR;
                    peak = std::max (peak, std::max (std::abs (lpL), std::abs (lpR)));
                }
                if (jobPos >= total)
                {
                    // level: the swell's loudest point matches the sound's loudest point (then Swell Level)
                    scale = std::min (200.0, srcPeak / peak) * st.level;
                    phase = 2; active = false;
                }
            }
            return ! active;
        }

        bool done() const { return ! active; }
        int length() const { return total; }                 // N + Tail
        int tailSamples() const { return st.tail; }
        int soundStart() const { return st.tail + st.gap; }  // where the dry sound belongs in the file
        int gapSamples() const { return st.gap; }
        int latency() const { return flush; }

        // the swell at position m (0 .. length-1), reversed, shaped, leveled
        inline void wet (int m, double& l, double& r) const
        {
            const int src = total - 1 - m;
            double a = revL[(size_t) src], b = revR[(size_t) src];
            const double mid = 0.5 * (a + b);
            a = mid + (a - mid) * st.width; b = mid + (b - mid) * st.width;
            double env = std::min (1.0, (double) m / (0.03 * sr)) * std::min (1.0, (double) (total - 1 - m) / (0.02 * sr));
            if (m < st.tail && st.curve > 0.0) { const double t = (double) m / st.tail; env *= 1.0 - st.curve * (1.0 - t * t); }
            const double g = scale * env;
            l = a * g; r = b * g;
        }

    private:
        double sr = 48000.0, srcPeak = 1.0, peak = 1.0, scale = 1.0, lpC = 0.5, lpL = 0, lpR = 0;
        int capN = 0, capT = 0, n = 0, total = 0, jobPos = 0, phase = 0, flush = 0;
        bool active = false, usePitch = false, useShim = false;
        Settings st;
        std::vector<float> headIn, headA, headB, revL, revR;
        aether::Engine engA, engB;
        sk::Fdn8 fdn;
    };

    // The whole sound, to the end, now (the editor's render thread). Fills L and R (length N + Tail); the sound
    // belongs at soundStart samples. false if cancelled or too short.
    inline bool renderWet (const float* x, int n, double sr, const float* prm, std::vector<float>& L, std::vector<float>& R,
                           int& soundStart, const std::atomic<bool>* cancel = nullptr)
    {
        const auto s = Reverser::settingsFrom (prm, sr);
        Reverser rv;
        rv.prepare (sr, n, std::max (1, s.tail));
        if (! rv.begin (x, n, s)) return false;
        while (! rv.step (1 << 14))
            if (cancel != nullptr && cancel->load()) return false;
        L.resize ((size_t) rv.length()); R.resize ((size_t) rv.length());
        for (int m = 0; m < rv.length(); ++m)
        {
            double l, r; rv.wet (m, l, r);
            L[(size_t) m] = (float) l; R[(size_t) m] = (float) r;
        }
        soundStart = rv.soundStart();
        return true;
    }

    // What you drag out, kept for the audition: the wet file, where the sound belongs in it, and which sound it was made from.
    struct Take
    {
        std::vector<float> L, R;
        int start = 0, len = 0;
        double rate = 0.0;
        unsigned long long mark = 0;
        static unsigned long long markOf (const float* x, int n)
        {
            unsigned long long h = 1469598103934665603ull;
            for (int i = 0; i < 256; ++i) { unsigned int b; std::memcpy (&b, x + (long long) (n - 1) * i / 255, sizeof b); h = (h ^ b) * 1099511628211ull; }
            return h;
        }
    };

    // Hands takes from the render thread to the audio thread. The audio thread never waits and never frees one: the box keeps
    // every take until nobody plays it.
    class TakeBox
    {
    public:
        TakeBox() = default;
        TakeBox (const TakeBox&) {}                                  // (the engine is put back to new by assignment:
        TakeBox& operator= (const TakeBox&) { return *this; }        //  the box keeps what it holds, another thread may be in it)
        void offer (std::shared_ptr<const Take> t)
        {
            while (busy.test_and_set (std::memory_order_acquire)) std::this_thread::yield();
            all.erase (std::remove_if (all.begin(), all.end(), [] (const std::shared_ptr<const Take>& p) { return p.use_count() == 1; }), all.end());
            latest = t.get();
            if (t != nullptr) all.push_back (std::move (t));
            busy.clear (std::memory_order_release);
        }
        std::shared_ptr<const Take> take()
        {
            std::shared_ptr<const Take> r;
            if (busy.test_and_set (std::memory_order_acquire)) return r;
            for (auto& p : all) if (p.get() == latest) r = p;
            busy.clear (std::memory_order_release);
            return r;
        }
    private:
        std::atomic_flag busy = ATOMIC_FLAG_INIT;
        std::vector<std::shared_ptr<const Take>> all;
        const Take* latest = nullptr;
    };

    //==========================================================================
    class Dsp
    {
    public:
        // The editor's render, for AUDITION to play (any thread but the audio thread).
        void offerTake (std::shared_ptr<const Take> t) const { box.offer (std::move (t)); }

        static constexpr int SLOTS = 1;
        static constexpr double kMaxSeconds = 60.0;
        static constexpr double kWetSeconds = 10.0;      // the longest sound + tail the streaming engine (Live, audition) makes in one go
        static constexpr int kHist = 96;

        struct View
        {
            std::array<float, kHist> voice {}, swell {};   // recent levels, newest last (at the output)
            float level = 0.0f, lookSec = 4.0f, swellSec = 2.0f;
            int state = 0;                                 // 0 listening, 1 gathering a phrase, 2 building its swell
            int phrases = 0, memVersion = 0, captures = 0;
            bool hasSound = false, armed = false, recording = false, playing = false;
            float recProgress = 0.0f;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            M = sk::nextPow2 ((int) (10.5 * sr)); mask = M - 1;
            for (auto& r : dry) r.assign ((size_t) M, 0.0f);
            for (auto& r : acc) r.assign ((size_t) M, 0.0f);
            wetCap = (int) (kWetSeconds * sr);
            rv.prepare (sr, wetCap, wetCap);
            phraseBuf.assign ((size_t) wetCap, 0.0f);
            tv.prepare (sr);
            capture.prepare (sr, kMaxSeconds); capture.setTidy (true);
            envFast.set (sr, 0.0005, 0.030);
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
            capture.reset(); playing = false;
            resetEngine();
        }

        void resetEngine()
        {
            for (auto& r : dry) std::fill (r.begin(), r.end(), 0.0f);
            for (auto& r : acc) std::fill (r.begin(), r.end(), 0.0f);
            now = 0; quietFor = (long long) (10.0 * sr); stage = 0; envFast.v = 0.0; phrases = 0; forceEnd = -1;
            histVoice = histSwell = 0.0; histTick = 0; hv.fill (0.0f); hs.fill (0.0f);
            outGain = outGainT; lvl = 0.0; rvActive = false; lookEff = look;
        }

        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int c)
        {
            if (c == cmdArm) { playing = false; capture.toggle(); }
            else if (c == cmdPlay)
            {
                if (playing) { playing = false; return; }
                if (mMeta.size() < 3 || mMeta[0] < 512.0f || capture.recording) return;
                if (mode == mTension)
                {
                    const int len = std::min ((int) mMeta[0], (int) mAudio.size());
                    playing = tv.begin (mAudio.data(), len, ten::Settings::from (prm.data()), 1u, ten::partWhole);
                    return;
                }
                resetEngine();
                srcRate = sr;                                   // memory is kept at the host's rate
                const int whole = std::min ((int) mMeta[0], (int) mAudio.size());
                // the render you drag out, whole, with the voice on top: what you hear is what you get
                playTake = box.take();
                if (playTake != nullptr && (playTake->len != whole || playTake->rate != sr || playTake->mark != Take::markOf (mAudio.data(), whole))) playTake.reset();
                if (playTake != nullptr)
                {
                    soundLen = whole;
                    playTotal = std::max ((int) playTake->L.size(), playTake->start + whole) + (int) (0.05 * sr);
                    playPos = 0; playing = true; ++phrases;
                    return;
                }
                // no render at hand: the streaming engine, as much as it holds (about 10 s with the tail)
                const int tail = std::max ((int) (0.2 * sr), std::min ((int) (prm[pSwell] * sr), wetCap / 2));
                soundLen = std::min ({ whole, wetCap - tail, M - 4096 - tail - gapS - (int) (1.0 * sr) });
                playTail = tail;
                // the audition runs the same engine with a look-ahead made to fit this sound
                lookEff = soundLen + tail + gapS + (int) (1.0 * sr);
                lookEff = std::min (lookEff, M - 4096);
                playPre = tail + gapS + (int) (0.3 * sr);
                playTotal = playPre + soundLen + lookEff + (int) (1.0 * sr);
                playPos = 0; playing = true;
                forceEnd = playPre + soundLen;                  // the whole stored sound is one phrase
                onset = playPre; stage = 1; ++phrases;
                double skip[8];
                for (int i = 0; i < lookEff && playPos < playTotal; ++i) playSample (skip);
            }
        }
        void setTransport (double, double, bool) {}
        int getLatencySamples() const { return mode == mLive ? look : 0; }
        int lookSamples() const { return look; }
        int maxLatencySamples() const { return (int) (kLookSecs[3] * sr) + 1; }
        int effectiveSwellSamples() const { return swellLen; }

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
            if (playTake != nullptr) { playing = false; playTake.reset(); }   // another sound: the take no longer fits it
            ++memVersion;
        }

        void setParams (const float* v)
        {
            if (std::memcmp (prm.data(), v, sizeof (float) * (size_t) kNumParams) == 0) return;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            derive();
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;
            if (capture.process (0.5 * (inL + inR), captureAllowed, mAudio.data(), mMeta.data(), cap)) ++memVersion;
            if (mode == mLive) { processEngine (inL, inR, out); return; }
            if (mode == mTension)
            {
                double l = inL * tOut, r = inR * tOut;
                if (playing) { tv.next (l, r); if (tv.done()) playing = false; }
                out[0] = l; out[1] = r;
                for (int k = 2; k < 8; ++k) out[k] = 0.0;
                lvl = std::max (lvl * 0.9997, std::abs (l) + std::abs (r));
                histVoice = std::max (histVoice, std::abs (l) + std::abs (r));
                if (++histTick >= (int) (sr * 0.05))
                {
                    histTick = 0;
                    for (int i = 0; i < kHist - 1; ++i) { hv[(size_t) i] = hv[(size_t) i + 1]; hs[(size_t) i] = hs[(size_t) i + 1]; }
                    hv[kHist - 1] = (float) std::min (1.0, histVoice * 1.2); hs[kHist - 1] = 0.0f; histVoice = 0.0;
                }
                return;
            }
            if (playing)
            {
                playSample (out);
                if (playPos >= playTotal) { playing = false; playTake.reset(); resetEngine(); }
                return;
            }
            // not auditioning: the track passes straight through
            outGain += (outGainT - outGain) * 0.002;
            out[0] = inL * outGain; out[1] = inR * outGain;
            for (int k = 2; k < 8; ++k) out[k] = 0.0;
            lvl = std::max (lvl * 0.9997, std::abs (out[0]) + std::abs (out[1]));
        }

        // one sample of the audition: the stored sound (or the silence round it) into the engine
        inline void playSample (double* out)
        {
            double x = 0.0;
            if (playTake != nullptr) { playTakeSample (out); return; }
            const long long k = playPos - playPre;
            if (k >= 0 && k < (long long) soundLen) x = mAudio[(size_t) k];
            processEngine (x, x, out);
            ++playPos;
        }

        inline void playTakeSample (double* out)
        {
            const Take& t = *playTake;
            const size_t p = (size_t) playPos;
            const long long k = playPos - t.start;
            const double v = k >= 0 && k < (long long) soundLen ? (double) mAudio[(size_t) k] : 0.0;
            const double sl = p < t.L.size() ? t.L[p] : 0.0, sr_ = p < t.R.size() ? t.R[p] : 0.0, vg = solo ? 0.0 : voiceG;
            outGain += (outGainT - outGain) * 0.002;
            out[0] = softLimit ((v * vg + sl) * outGain); out[1] = softLimit ((v * vg + sr_) * outGain);
            for (int c = 2; c < 8; ++c) out[c] = 0.0;
            lvl = std::max (lvl * 0.9997, std::abs (out[0]) + std::abs (out[1]));
            meter (2.0 * std::abs (v), std::abs (sl) + std::abs (sr_));
            ++playPos;
        }

        // the level history the disc draws
        inline void meter (double voice, double swell)
        {
            histVoice = std::max (histVoice, voice); histSwell = std::max (histSwell, swell);
            if (++histTick < (int) (sr * 0.05)) return;
            histTick = 0;
            for (int i = 0; i < kHist - 1; ++i) { hv[(size_t) i] = hv[(size_t) i + 1]; hs[(size_t) i] = hs[(size_t) i + 1]; }
            hv[kHist - 1] = (float) std::min (1.0, histVoice * 1.2); hs[kHist - 1] = (float) std::min (1.0, histSwell * 1.5);
            histVoice = histSwell = 0.0;
        }

        // the engine itself (Live mode and the audition)
        inline void processEngine (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;
            const size_t w = (size_t) (now & mask);
            dry[0][w] = (float) inL; dry[1][w] = (float) inR;
            ++now;

            // listening, gathering, building
            const double e = envFast.process (0.5 * (inL + inR));
            const bool loud = e > gateOn;
            if (stage == 0)
            {
                if (forceEnd < 0 && loud && quietFor >= pauseS) { onset = now - (long long) (0.004 * sr) - 64; lastLoud = now; stage = 1; ++phrases; }
                if (loud) quietFor = 0; else if (e < gateOn * 0.5) ++quietFor;
            }
            else if (stage == 1)
            {
                if (loud) lastLoud = now;
                if (forceEnd >= 0) { if (now >= forceEnd) beginBuild (forceEnd - onset); }
                else if (now - lastLoud >= pauseS || now - onset >= maxPhrase) beginBuild (std::min<long long> (lastLoud - onset + (long long) (0.03 * sr), maxPhrase));
            }
            else if (stage == 2) buildStep();

            // output: the voice, late by the look-ahead, and whatever swell is due now
            const long long p = now - 1 - lookEff;
            double vl = 0.0, vr = 0.0, sl = 0.0, sr_ = 0.0;
            if (p >= 0)
            {
                const size_t q = (size_t) (p & mask);
                vl = dry[0][q]; vr = dry[1][q];
                sl = acc[0][q]; sr_ = acc[1][q];
                acc[0][q] = 0.0f; acc[1][q] = 0.0f;
            }
            outGain += (outGainT - outGain) * 0.002;
            const double vg = solo ? 0.0 : voiceG;
            const double yl = softLimit ((vl * vg + sl) * outGain), yr = softLimit ((vr * vg + sr_) * outGain);
            out[0] = std::isfinite (yl) ? yl : 0.0; out[1] = std::isfinite (yr) ? yr : 0.0;
            for (int k = 2; k < 8; ++k) out[k] = 0.0;      // the host's other channels (7.1 tracks): silent
            lvl = std::max (lvl * 0.9997, std::abs (out[0]) + std::abs (out[1]));
            meter (std::abs (vl) + std::abs (vr), std::abs (sl) + std::abs (sr_));
        }

        void fillView (View& v) const
        {
            v.voice = hv; v.swell = hs;
            v.level = (float) std::min (1.0, lvl * 1.5);
            v.lookSec = (float) (look / sr); v.swellSec = (float) (swellLen / sr);
            v.state = stage; v.phrases = phrases; v.memVersion = memVersion;
            v.hasSound = mMeta.size() >= 3 && mMeta[0] >= 512.0f;
            v.armed = capture.armed; v.recording = capture.recording; v.playing = playing;
            v.captures = capture.captures; v.recProgress = capture.progress();
        }

    private:
        static inline double softLimit (double x)
        {
            const double a = std::abs (x);
            if (a < 0.85) return x;
            return (x < 0 ? -1.0 : 1.0) * (0.85 + 0.15 * std::tanh ((a - 0.85) / 0.15));
        }

        void derive()
        {
            look = (int) (kLookSecs[std::clamp ((int) std::lround (prm[pLook]), 0, 3)] * sr);
            if (! playing) lookEff = look;                      // (the audition keeps its own while it plays)
            gapS = (int) (prm[pGap] * 0.001 * sr);
            pauseS = (long long) (prm[pPause] * 0.001 * sr);
            const int margin = (int) (0.45 * sr);
            // the tail first, then the longest phrase that still fits: look >= phrase + tail + gap + pause + margin
            swellLen = std::max ((int) (0.2 * sr), std::min ((int) (prm[pSwell] * sr), look - gapS - (int) pauseS - margin - (int) (0.3 * sr)));
            swellLen = std::min (swellLen, wetCap / 2);
            maxPhrase = std::max ((long long) (0.3 * sr), std::min ({ (long long) (prm[pSource] * sr), (long long) (look - swellLen - gapS - (int) pauseS - margin), (long long) (wetCap - swellLen) }));
            const double sens = prm[pSens] * 0.01;
            gateOn = 0.004 + (1.0 - sens) * 0.05;
            voiceG = sk::dbToLin (prm[pVoice]);
            solo = prm[pSolo] > 0.5f; outGainT = sk::dbToLin (prm[pOutput]);
            mode = std::clamp ((int) std::lround (prm[pMode]), 0, 2);
            tOut = sk::dbToLin (prm[pOutput]);
        }

        // the phrase [onset, onset + n) is in: make its reverse reverb
        void beginBuild (long long n)
        {
            const bool aud = playing && mode == mRender;        // the audition is not held to Live's phrase and look-ahead
            n = std::max<long long> (0, std::min<long long> (n, aud ? (long long) soundLen : maxPhrase));
            if (n < 256) { stage = 0; quietFor = 0; forceEnd = -1; return; }
            std::vector<float>& tmp = phraseBuf;
            for (long long i = 0; i < n; ++i)
            {
                const size_t q = (size_t) ((onset + i) & mask);
                tmp[(size_t) i] = 0.5f * (dry[0][q] + dry[1][q]);
            }
            auto s = Reverser::settingsFrom (prm.data(), sr);
            const int tail = aud ? playTail : swellLen;
            s.tail = tail; s.gap = gapS;
            if (! rv.begin (tmp.data(), (int) n, s)) { stage = 0; quietFor = 0; forceEnd = -1; return; }
            // enough work per call to finish inside ~0.3 s of the timeline
            const long long units = n * 2 + (long long) rv.length() + (long long) rv.length() / 4;
            budget = (int) std::max<long long> (8, units / (long long) (0.3 * sr) + 1);
            wrote = 0; target = onset - gapS - (long long) tail; rvActive = true; stage = 2;
        }

        // a few samples of the job per call
        void buildStep()
        {
            if (! rv.done()) { rv.step (budget); return; }
            const int total = rv.length();
            const double lg = 1.0;
            for (int k = 0; k < budget * 4 && wrote < total; ++k, ++wrote)
            {
                const long long pos = target + wrote;
                if (pos >= now - 1 - lookEff && pos >= 0)
                {
                    double l, r; rv.wet (wrote, l, r);
                    const size_t q = (size_t) (pos & mask);
                    acc[0][q] += (float) (l * lg); acc[1][q] += (float) (r * lg);
                }
            }
            if (wrote >= total) { stage = 0; quietFor = 0; forceEnd = -1; rvActive = false; }
        }

        double sr = 48000.0;
        int M = 0, mask = 0, look = 0, lookEff = 0, gapS = 0, swellLen = 0, cap = 0, wetCap = 0, budget = 8;
        long long maxPhrase = 0;
        std::array<float, kNumParams> prm {};
        std::array<std::vector<float>, 2> dry, acc;
        std::vector<float> mAudio, mMeta, phraseBuf;
        Reverser rv;
        sk::Env envFast;
        long long now = 0, onset = 0, lastLoud = 0, quietFor = 0, pauseS = 0, target = 0, forceEnd = -1, wrote = 0;
        double gateOn = 0.02, voiceG = 1.0, outGain = 1.0, outGainT = 1.0, lvl = 0.0;
        double histVoice = 0, histSwell = 0; int histTick = 0;
        std::array<float, kHist> hv {}, hs {};
        int stage = 0, phrases = 0, memVersion = 0;
        bool solo = false, captureAllowed = true, playing = false, rvActive = false;
        int mode = 0, playPre = 0, playTotal = 0, playTail = 0;
        mutable TakeBox box;
        std::shared_ptr<const Take> playTake;
        ten::Voice tv;
        double tOut = 1.0;
        long long playPos = 0;
        double srcRate = 48000.0;
        int soundLen = 0;
        sk::Capture capture;
    };
}
