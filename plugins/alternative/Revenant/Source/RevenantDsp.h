#pragma once

// Revenant DSP (plain C++): a reversed-reverb swell before every phrase, from the sound itself.
//
// The plugin reports a latency L (the Look-ahead). The voice comes out L late, and everything the
// plugin hears is therefore L ahead of what it plays: that look-ahead is how it can put a swell
// *before* a phrase that has not been played yet. Per phrase:
//   1. an onset is found in the input (after a Pause of quiet);
//   2. when the first Source seconds of the phrase have arrived they are pitched (Aether, formants
//      follow, so down an octave is a bigger throat), with an optional octave-up Shimmer copy;
//   3. that goes through an 8-line reverb for Swell seconds (fed by the source, then left to ring);
//   4. the ringing is REVERSED, tilted by Curve, low-passed by Tone and written into the output
//      timeline so that it ends Gap before the phrase's first sample.
// All of 2 to 4 is done a few samples per call (no spike, no allocation in process()), and has to
// finish before the swell's start reaches the output: L >= Source + Swell + Gap + a margin, so the
// Swell is shortened if the Look-ahead cannot hold it. One phrase is handled at a time.
// Offline (the file render) is the same engine fed the file with a lead-in of silence.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkCapture.h"
#include "RevenantParams.h"
#include "../../Aether/Source/AetherEngine.h"
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

namespace rev
{
    class Dsp
    {
    public:
        static constexpr int SLOTS = 1;
        static constexpr double kMaxSeconds = 60.0;
        static constexpr int kHist = 96;

        struct View
        {
            std::array<float, kHist> voice {}, swell {};   // recent levels, newest last (at the output)
            float level = 0.0f, lookSec = 2.5f, swellSec = 1.6f;
            int state = 0;                                 // 0 listening, 1 gathering, 2 building
            int phrases = 0, memVersion = 0, captures = 0;
            bool hasSound = false, armed = false, recording = false, playing = false;
            float recProgress = 0.0f;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            M = sk::nextPow2 ((int) (12.0 * sr)); mask = M - 1;
            for (auto& r : dry) r.assign ((size_t) M, 0.0f);
            for (auto& r : acc) r.assign ((size_t) M, 0.0f);
            headCap = (int) (1.5 * sr) + 8192;
            headIn.assign ((size_t) headCap, 0.0f); headA.assign ((size_t) headCap, 0.0f); headB.assign ((size_t) headCap, 0.0f);
            maxSwell = (int) (3.5 * sr) + 16;
            revL.assign ((size_t) maxSwell, 0.0f); revR.assign ((size_t) maxSwell, 0.0f);
            capture.prepare (sr, kMaxSeconds);
            engA.prepare (sr); engB.prepare (sr);
            fdn.prepare (sr, 2.5, 9001u);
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
            now = 0; quietFor = (long long) (10.0 * sr); stage = 0; envFast.v = 0.0; phrases = 0;
            histVoice = histSwell = 0.0; histTick = 0; hv.fill (0.0f); hs.fill (0.0f);
            outGain = outGainT; lvl = 0.0;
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
                resetEngine();
                srcRate = sr;                                   // memory is kept at the host's rate
                soundLen = std::min ((int) mMeta[0], (int) mAudio.size());
                playPre = swellLen + gapS + (int) (0.5 * sr);
                playTotal = playPre + (int) (soundLen * sr / srcRate) + look + (int) (1.0 * sr);
                playPos = 0; playing = true;
                // the engine's own delay is the look-ahead: run it ahead now, so the audition starts at once instead of that long silence
                double skip[8];
                for (int i = 0; i < look && playPos < playTotal; ++i) playSample (skip);
            }
        }
        void setTransport (double, double, bool) {}
        int getLatencySamples() const { return mode == mLive ? look : 0; }
        int lookSamples() const { return look; }
        int maxLatencySamples() const { return (int) (kLookSecs[3] * sr) + 1; }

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
            if (std::memcmp (prm.data(), v, sizeof (float) * (size_t) kNumParams) == 0) return;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            derive();
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;
            if ((capture.armed || capture.recording) && capture.process (0.5 * (inL + inR), captureAllowed, mAudio.data(), mMeta.data(), cap)) ++memVersion;
            if (mode == mLive) { processEngine (inL, inR, out); return; }
            if (playing)
            {
                // Render mode: the stored sound goes through the engine (silence ahead of it, for the swell)
                playSample (out);
                if (playPos >= playTotal) { playing = false; resetEngine(); }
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
            const double k = (double) (playPos - playPre) * srcRate / sr;
            if (k >= 0.0 && k < (double) soundLen - 1.0)
            {
                const int i = (int) k; const double f = k - i;
                x = mAudio[(size_t) i] * (1.0 - f) + mAudio[(size_t) i + 1] * f;
            }
            processEngine (x, x, out);
            ++playPos;
        }

        // the swell engine itself (Live mode, the audition, and the file render all use it)
        inline void processEngine (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;
            const size_t w = (size_t) (now & mask);
            dry[0][w] = (float) inL; dry[1][w] = (float) inR;
            ++now;

            // listening
            const double e = envFast.process (0.5 * (inL + inR));
            if (e < 0.003) ++quietFor; else if (e > gateOn && stage == 0 && quietFor >= pauseS) { beginPhrase(); }
            if (e >= 0.003) quietFor = e > gateOn ? 0 : quietFor;
            if (stage == 1 && now >= onset + srcLen) beginBuild();
            else if (stage == 2) buildStep();

            // output: the voice, late by the look-ahead, and whatever swell is due now
            const long long p = now - 1 - look;
            double vl = 0.0, vr = 0.0, sl = 0.0, sr_ = 0.0;
            if (p >= 0)
            {
                const size_t q = (size_t) (p & mask);
                vl = dry[0][q]; vr = dry[1][q];
                sl = acc[0][q]; sr_ = acc[1][q];
                acc[0][q] = 0.0f; acc[1][q] = 0.0f;
            }
            outGain += (outGainT - outGain) * 0.002;
            const double yl = (vl * voiceG * (solo ? 0.0 : 1.0) + sl) * outGain, yr = (vr * voiceG * (solo ? 0.0 : 1.0) + sr_) * outGain;
            out[0] = std::isfinite (yl) ? yl : 0.0; out[1] = std::isfinite (yr) ? yr : 0.0;
            for (int k = 2; k < 8; ++k) out[k] = 0.0;      // the host's other channels (7.1 tracks): silent
            lvl = std::max (lvl * 0.9997, std::abs (out[0]) + std::abs (out[1]));
            histVoice = std::max (histVoice, std::abs (vl) + std::abs (vr)); histSwell = std::max (histSwell, std::abs (sl) + std::abs (sr_));
            if (++histTick >= (int) (sr * 0.05))
            {
                histTick = 0;
                for (int i = 0; i < kHist - 1; ++i) { hv[(size_t) i] = hv[(size_t) i + 1]; hs[(size_t) i] = hs[(size_t) i + 1]; }
                hv[kHist - 1] = (float) std::min (1.0, histVoice * 1.2); hs[kHist - 1] = (float) std::min (1.0, histSwell * 1.5);
                histVoice = histSwell = 0.0;
            }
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

        int effectiveSwellSamples() const { return swellLen; }

    private:
        void derive()
        {
            look = (int) (kLookSecs[std::clamp ((int) std::lround (prm[pLook]), 0, 3)] * sr);
            srcLen = std::min (headCap - 4096, (int) (prm[pSource] * sr));
            gapS = (int) (prm[pGap] * 0.001 * sr);
            const int margin = (int) (0.35 * sr);
            swellLen = std::max ((int) (0.2 * sr), std::min ({ (int) (prm[pSwell] * sr), look - srcLen - gapS - margin, maxSwell - 8 }));
            const double sens = prm[pSens] * 0.01;
            gateOn = 0.004 + (1.0 - sens) * 0.05;
            pauseS = (long long) (prm[pPause] * 0.001 * sr);
            voiceG = sk::dbToLin (prm[pVoice]); levelG = sk::dbToLin (prm[pLevel]);
            solo = prm[pSolo] > 0.5f; outGainT = sk::dbToLin (prm[pOutput]);
            mode = std::clamp ((int) std::lround (prm[pMode]), 0, 1);
        }

        void beginPhrase()
        {
            onset = now - (long long) (0.004 * sr) - 64;       // the detector is a little late: take the attack too
            stage = 1; ++phrases;
        }

        // the first Source seconds of the phrase are in; set up the swell
        void beginBuild()
        {
            const int n = srcLen;
            for (int i = 0; i < n; ++i)
            {
                const size_t q = (size_t) ((onset + i) & mask);
                headIn[(size_t) i] = 0.5f * (dry[0][q] + dry[1][q]);
            }
            // a short fade on the source edges
            const int f = std::min (n / 4, (int) (0.02 * sr));
            for (int i = 0; i < f; ++i) { const float g = (float) i / (float) f; headIn[(size_t) (n - 1 - i)] *= g; }
            aether::Params p; p.quality = 0; p.tonalityHz = 20000.0f; p.formantLock = false; p.link = false; p.mix = 1.0f; p.transient = 0.5f;
            p.semitones = prm[pPitch]; engA.set (p); engA.reset();
            p.semitones = prm[pPitch] + 12.0f; engB.set (p); engB.reset();
            shimmer = prm[pShimmer] * 0.01;
            const double size = 0.5 + prm[pSize] * 0.01 * 1.9;
            fdn.reset(); fdn.set (size, std::max (0.6, swellLen / sr * 1.1), 5500.0, 1.0);
            flush = engA.latency();
            jobN = n; jobPos = 0; phase = 0; stage = 2;
            lpL = lpR = 0.0; lpC = sk::lpCoef (prm[pDark], sr);
            writePos = 0; target = onset - gapS - swellLen;
        }

        // a few samples of the job per call
        void buildStep()
        {
            constexpr int K = 24;
            if (phase == 0)             // the pitch pass over the source (plus the engine's own delay)
            {
                for (int k = 0; k < K && jobPos < jobN + flush; ++k, ++jobPos)
                {
                    const float x = jobPos < jobN ? headIn[(size_t) jobPos] : 0.0f;
                    float a, b, c, d;
                    engA.process (x, x, a, b);
                    if (shimmer > 0.001) engB.process (x, x, c, d); else c = 0.0f;
                    if (jobPos >= flush) { headA[(size_t) (jobPos - flush)] = a; headB[(size_t) (jobPos - flush)] = c; }
                }
                if (jobPos >= jobN + flush) { phase = 1; jobPos = 0; }
            }
            else if (phase == 1)        // the reverb rings
            {
                for (int k = 0; k < K && jobPos < swellLen; ++k, ++jobPos)
                {
                    const double x = jobPos < jobN ? headA[(size_t) jobPos] * (1.0 - 0.5 * shimmer) + headB[(size_t) jobPos] * shimmer : 0.0;
                    double l, r; fdn.process (x, l, r);
                    revL[(size_t) jobPos] = (float) l; revR[(size_t) jobPos] = (float) r;
                }
                if (jobPos >= swellLen)
                {
                    // level it to the phrase: the swell's loud end (the reverb's first third, reversed) matches the source's loudness
                    double eR = 1.0e-12, eS = 1.0e-12; const int third = std::max (1, swellLen / 3);
                    for (int i = 0; i < third; ++i) eR += (double) revL[(size_t) i] * revL[(size_t) i] + (double) revR[(size_t) i] * revR[(size_t) i];
                    for (int i = 0; i < jobN; ++i) eS += (double) headIn[(size_t) i] * headIn[(size_t) i];
                    eR = std::sqrt (eR / (2.0 * third)); eS = std::sqrt (eS / jobN);
                    swellScale = std::min (30.0, 0.9 * eS / eR);
                    phase = 2; jobPos = 0;
                }
            }
            else                        // reverse, shape, write
            {
                const double width = prm[pWidth] * 0.01, curve = prm[pCurve] * 0.01;
                const double expn = 0.5 + 2.5 * curve;
                for (int k = 0; k < K * 4 && jobPos < swellLen; ++k, ++jobPos)
                {
                    const int i = jobPos, src = swellLen - 1 - i;                    // i = position in the swell, src = the ring being read backwards
                    double l = revL[(size_t) src], r = revR[(size_t) src];
                    const double m = 0.5 * (l + r);
                    l = m + (l - m) * width; r = m + (r - m) * width;
                    const double t = (double) i / (double) swellLen;
                    double env = std::pow (t, expn);
                    env *= std::min (1.0, t * 40.0);                                  // no click at the start
                    env *= std::min (1.0, (1.0 - t) * 60.0 + 0.0);                    // and none at the end
                    lpL = lpC * lpL + (1.0 - lpC) * l; lpR = lpC * lpR + (1.0 - lpC) * r;
                    const long long pos = target + i;
                    if (pos >= now - 1 - look && pos >= 0)
                    {
                        const size_t q = (size_t) (pos & mask);
                        acc[0][q] += (float) (lpL * env * levelG * swellScale); acc[1][q] += (float) (lpR * env * levelG * swellScale);
                    }
                }
                if (jobPos >= swellLen) { stage = 0; quietFor = 0; }
            }
        }

        double sr = 48000.0;
        int M = 0, mask = 0, look = 0, srcLen = 0, gapS = 0, swellLen = 0, headCap = 0, maxSwell = 0, cap = 0;
        std::array<float, kNumParams> prm {};
        std::array<std::vector<float>, 2> dry, acc;
        std::vector<float> headIn, headA, headB, revL, revR, mAudio, mMeta;
        aether::Engine engA, engB;
        sk::Fdn8 fdn;
        sk::Env envFast;
        long long now = 0, onset = 0, quietFor = 0, pauseS = 0, target = 0;
        double gateOn = 0.02, voiceG = 1.0, levelG = 0.7, outGain = 1.0, outGainT = 1.0, shimmer = 0.0, lpL = 0, lpR = 0, lpC = 0.5, lvl = 0.0;
        double histVoice = 0, histSwell = 0; int histTick = 0;
        std::array<float, kHist> hv {}, hs {};
        int stage = 0, phase = 0, jobN = 0, jobPos = 0, flush = 0, writePos = 0, phrases = 0, memVersion = 0;
        double swellScale = 1.0;
        bool solo = false, captureAllowed = true, playing = false;
        int mode = 0, playPre = 0, playTotal = 0;
        long long playPos = 0;
        double srcRate = 48000.0;
        int soundLen = 0;
        sk::Capture capture;
    };
}
