#pragma once

// Goblin Gate DSP: tape-style varispeed of a captured (or dropped) stereo sound.
//
//   - ARM INPUT records the next thing on the track, in stereo, into memory
//     (slot 0 = left, slot 1 = right; saved with the session), up to 30 s.
//     It stops after a silence (Stop After Silence), at 30 s, or when ARM is
//     pressed again.
//   - TapeVoice plays it back at a speed (pitch and time together, like tape)
//     through a band-limited windowed-sinc interpolator: when it plays faster,
//     the kernel widens so nothing aliases. Wow & flutter, stumbles and the
//     start/stop ramps all move the same tape speed.
//   - The live audition and the offline render (the file you drag out) run
//     the same TapeVoice with the same seed, so they sound the same.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "GoblinGateParams.h"
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace ggt
{
    //==========================================================================
    // Blackman-Harris windowed sinc, 16 zero crossings each side.
    struct SincTable
    {
        static constexpr int Z = 16, Res = 512;
        std::vector<float> t;

        SincTable()
        {
            t.resize ((size_t) (Z * Res + 2));
            for (int i = 0; i < (int) t.size(); ++i)
            {
                const double u = (double) i / Res;
                if (u >= Z) { t[(size_t) i] = 0.0f; continue; }
                const double s = u < 1.0e-9 ? 1.0 : std::sin (sk::pi * u) / (sk::pi * u);
                const double w = 0.5 + 0.5 * u / Z;   // 0.5 at centre .. 1 at the edge, mapped to the symmetric window
                const double a = sk::twoPi * w;
                const double win = 0.35875 - 0.48829 * std::cos (a) + 0.14128 * std::cos (2.0 * a) - 0.01168 * std::cos (3.0 * a);
                t[(size_t) i] = (float) (s * win);
            }
        }
        inline double at (double u) const
        {
            u = std::abs (u) * Res;
            const int i = (int) u;
            if (i >= Z * Res) return 0.0;
            const double f = u - i;
            return t[(size_t) i] + (t[(size_t) (i + 1)] - t[(size_t) i]) * f;
        }
        static const SincTable& get() { static const SincTable s; return s; }
    };

    //==========================================================================
    struct TapeSettings
    {
        double ratio = 0.5, wow = 0.0, rampS = 0.8, stumble = 0.0, level = 1.0;
        int ramp = 0;
        bool loop = false;

        static TapeSettings from (const float* v)
        {
            TapeSettings s;
            s.ratio = std::pow (2.0, (double) v[pSpeed] / 12.0);
            s.wow = v[pWow] / 100.0;
            s.ramp = std::max (0, std::min (3, (int) std::lround (v[pRamp])));
            s.rampS = std::max (0.05, (double) v[pRampTime]);
            s.stumble = v[pStumble] / 100.0;
            s.level = sk::dbToLin (v[pLevel]);
            s.loop = v[pLoop] > 0.5f;
            return s;
        }
    };

    // One pass of the tape over a stereo sound.
    class TapeVoice
    {
    public:
        void start (const float* l, const float* r, int length, double sampleRate, const TapeSettings& s, unsigned int seed)
        {
            L = l; R = r; len = length; sr = sampleRate; set = s;
            rng.seed (seed * 2654435761u + 17u);
            pos = 0.0; t = 0; done = len <= 0;
            wowPh = rng.uni(); flutPh = rng.uni(); wowHz = 0.75; wowDrift.set (sr, 1.3); wowDrift.v = rng.uni();
            nextStumble = stumbleGap();
            stT = -1; stLen = 1; stDepth = 0; stDrop = 0;
            rateNow = 0.0;
        }

        void update (const TapeSettings& s) { set = s; }

        bool finished() const { return done; }
        double progress() const { return len > 0 ? std::min (1.0, pos / len) : 0.0; }
        double rate() const { return rateNow; }
        int stumbles() const { return stumbleCount; }

        // Next output sample; false when the tape has run out.
        inline bool next (double& outL, double& outR)
        {
            if (done) { outL = outR = 0.0; return false; }

            // ---- the tape speed ----
            double rt = set.ratio;
            if (set.wow > 0.0)
            {
                const double wd = wowDrift.process (rng);
                wowPh += wowHz * (0.8 + 0.5 * wd) / sr; if (wowPh >= 1.0) wowPh -= 1.0;
                flutPh += (6.5 + 2.0 * wd) / sr;       if (flutPh >= 1.0) flutPh -= 1.0;
                rt *= 1.0 + set.wow * (0.009 * sk::sin01 (wowPh) * (0.6 + 0.8 * wd) + 0.0022 * sk::sin01 (flutPh));
            }
            double gain = set.level;
            if (set.stumble > 0.0)
            {
                if (stT < 0)
                {
                    if (--nextStumble <= 0)
                    {
                        stT = 0;
                        stLen = std::max (16, (int) (rng.range (0.06, 0.22) * sr));
                        stDepth = rng.range (0.12, 0.5) * (0.4 + 0.6 * set.stumble);
                        stDrop = set.stumble > 0.5 && rng.chance (0.3) ? rng.range (0.4, 0.85) : 0.0;
                        ++stumbleCount;
                    }
                }
                else
                {
                    const double ph = (double) stT / stLen;
                    const double bump = std::sin (sk::pi * ph);
                    rt *= 1.0 - stDepth * bump * bump;
                    gain *= 1.0 - stDrop * std::min (1.0, 4.0 * bump);
                    if (++stT >= stLen) { stT = -1; nextStumble = stumbleGap(); }
                }
            }
            if ((set.ramp & 1) != 0)   // tape start
            {
                const double k = std::min (1.0, t / (set.rampS * sr));
                rt *= k * k * (3.0 - 2.0 * k);
            }
            if (! set.loop && (set.ramp & 2) != 0)   // tape stop: decelerate evenly so it halts exactly at the end
            {
                const double rem = len - pos;
                const double stopLen = set.ratio * set.rampS * sr * 0.5;
                if (rem < stopLen) rt = std::min (rt, std::sqrt (std::max (0.0, 2.0 * rem * set.ratio / (set.rampS * sr))));
                if (rem <= 0.5 || (rem < stopLen && rt < 1.0e-4 && t > 0)) { finishOut (outL, outR); return false; }
            }
            rateNow = rt;

            // ---- read the tape: band-limited at the current speed ----
            const auto& K = SincTable::get();
            const double c = 0.97 * std::min (1.0, 1.0 / std::max (1.0e-6, rt));
            const double reach = SincTable::Z / c;
            const int i0 = (int) std::floor (pos - reach) + 1, i1 = (int) std::floor (pos + reach);
            double yl = 0.0, yr = 0.0;
            if (set.loop && len > 0)
            {
                for (int i = i0; i <= i1; ++i)
                {
                    const double w = K.at ((i - pos) * c);
                    int idx = i % len;
                    if (idx < 0) idx += len;
                    yl += L[idx] * w;
                    yr += R[idx] * w;
                }
            }
            else
            {
                for (int i = std::max (0, i0); i <= std::min (len - 1, i1); ++i)
                {
                    const double w = K.at ((i - pos) * c);
                    yl += L[i] * w;
                    yr += R[i] * w;
                }
            }
            outL = yl * c * gain;
            outR = yr * c * gain;

            pos += rt;
            ++t;
            if (set.loop && len > 0)
            {
                while (pos >= len) pos -= len;
            }
            else
            {
                if (pos >= len + 2.0) done = true;
            }
            return true;
        }

    private:
        void finishOut (double& l, double& r) { done = true; l = r = 0.0; }
        int stumbleGap()
        {
            const double perSec = std::pow (std::max (0.0, set.stumble), 1.3) * 1.3 + 1.0e-6;
            return std::max (1, (int) (-std::log (std::max (1.0e-6, rng.uni())) / perSec * sr));
        }

        const float* L = nullptr;
        const float* R = nullptr;
        int len = 0;
        double sr = 48000.0, pos = 0.0, rateNow = 0.0;
        long long t = 0;
        bool done = true;
        TapeSettings set;
        sk::Rng rng;
        double wowPh = 0, flutPh = 0, wowHz = 0.75;
        sk::Drift wowDrift;
        int nextStumble = 1, stT = -1, stLen = 1, stumbleCount = 0;
        double stDepth = 0, stDrop = 0;
    };

    //==========================================================================
    // The whole pass offline (the file you drag out). Packed memory: audio = left
    // then right; meta = [rate, slots, (len, peak, flag) per slot].
    inline bool renderTape (const std::vector<float>& memAudio, const std::vector<float>& memMeta, const std::vector<float>& params,
                            unsigned int seed, double sr, const std::atomic<bool>& cancel,
                            std::vector<float>& outL, std::vector<float>& outR)
    {
        if (memMeta.size() < 5 || memMeta[2] < 1.0f) return false;
        const int lenL = (int) memMeta[2];
        const int lenR = memMeta.size() >= 8 && memMeta[1] >= 2.0f ? (int) memMeta[5] : 0;
        if ((int) memAudio.size() < lenL) return false;
        const float* l = memAudio.data();
        const float* r = lenR == lenL && (int) memAudio.size() >= lenL * 2 ? memAudio.data() + lenL : l;
        const double rate = memMeta[0] > 1000.0f ? memMeta[0] : sr;   // play at the memory's rate

        const TapeSettings s = TapeSettings::from (params.data());
        TapeVoice v;
        v.start (l, r, lenL, rate, s, seed);
        sk::Limiter lim;
        lim.prepare (rate);
        lim.setCeiling (sk::dbToLin (params[(size_t) pCeiling]));
        const int lat = lim.latency();
        const long long maxN = (long long) (600.0 * rate);
        const long long loopN = s.loop ? (long long) std::ceil (lenL / std::max (0.01, s.ratio)) : maxN;
        outL.clear(); outR.clear();
        outL.reserve ((size_t) std::min<long long> (s.loop ? loopN + 1024 : maxN, (long long) (lenL / std::max (0.125, s.ratio)) + 1024));
        outR.reserve (outL.capacity());
        long long n = 0;
        int tail = lat;
        for (;;)
        {
            if ((n & 4095) == 0 && cancel.load()) return false;
            double o[2] = { 0.0, 0.0 };
            const bool more = v.next (o[0], o[1]);
            if (s.loop && n >= loopN + lat) break;
            if (! more && tail-- <= 0) break;
            lim.process (o, 2);
            if (n >= lat) { outL.push_back ((float) o[0]); outR.push_back ((float) o[1]); }
            if (++n > maxN) break;
        }
        // a short fade at the very end
        const size_t fade = std::min (outL.size(), (size_t) (0.004 * rate));
        for (size_t i = 0; i < fade; ++i) { const float g = (float) i / (float) fade; outL[outL.size() - 1 - i] *= g; outR[outR.size() - 1 - i] *= g; }
        return ! outL.empty();
    }

    //==========================================================================
    class Dsp
    {
    public:
        static constexpr double kMaxSeconds = 30.0;

        struct View
        {
            bool hasSound = false, playing = false, armed = false, recording = false;
            float seconds = 0, progress = 0, rate = 0, recProgress = 0, level = 0;
            int captures = 0, memVersion = 0, stumbles = 0, plays = 0;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr) + 64;
            mAudio.assign ((size_t) cap * 2, 0.0f);
            mMeta.assign (6, 0.0f);
            preL.init ((int) (0.05 * sr)); preR.init ((int) (0.05 * sr));
            recEnv.set (sr, 0.001, 0.06);
            limiter.prepare (sr);
            reset();
        }

        void reset()
        {
            playing = false; fadeOut = 0;
            armed = recording = finishReq = false;
            preL.clear(); preR.clear();
            limiter.reset();
        }

        int getLatencySamples() const { return limiter.latency(); }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int newSeed) { seed = newSeed; }

        void command (int c)
        {
            if (c == cmdArm)
            {
                if (recording) finishReq = true;
                else { armed = ! armed; if (armed) stopPlay(); }
            }
            else if (c == cmdPlay)
            {
                if (playing) stopPlay();
                else startPlay();
            }
            else if (c == cmdStop) stopPlay();
        }

        void setParams (const float* v)
        {
            for (int i = 0; i < kNumParams; ++i) last[(size_t) i] = v[i];
            dry = v[pDry] / 100.0;
            silenceS = v[pSilence];
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            if (playing) voice.update (TapeSettings::from (last.data()));
        }

        // ---- memory: slot 0 left, slot 1 right ----
        int memSlots() const { return 2; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped()
        {
            playing = false;
            // a mono sound (only slot 0): play it on both sides
            if (mMeta[3] < 1.0f && mMeta[0] > 0.0f)
            {
                std::copy (mAudio.begin(), mAudio.begin() + (long) mMeta[0], mAudio.begin() + cap);
                mMeta[3] = mMeta[0]; mMeta[4] = mMeta[1]; mMeta[5] = mMeta[2];
            }
            ++memVersion;
        }

        inline void process (double inL, double inR, double* out)
        {
            capture (inL, inR);

            double wl = 0.0, wr = 0.0;
            if (playing)
            {
                if (! voice.next (wl, wr) && fadeOut == 0) { playing = false; }
                if (fadeOut > 0)
                {
                    const double g = (double) fadeOut / kFade;
                    wl *= g; wr *= g;
                    if (--fadeOut == 0) playing = false;
                }
            }
            for (int i = 0; i < 8; ++i) out[i] = 0.0;
            out[0] = inL * dry + wl;
            out[1] = inR * dry + wr;
            limiter.process (out, 2);
            outLvl = std::max (outLvl * 0.9995, std::abs (wl) + std::abs (wr));
        }

        void fillView (View& v) const
        {
            v.hasSound = mMeta[0] > 0.0f;
            v.seconds = (float) (mMeta[0] / sr);
            v.playing = playing;
            v.progress = playing ? (float) voice.progress() : 0.0f;
            v.rate = playing ? (float) voice.rate() : 0.0f;
            v.armed = armed;
            v.recording = recording;
            v.recProgress = recording ? (float) std::min (1.0, (double) recLen / cap) : 0.0f;
            v.level = (float) std::min (1.0, outLvl);
            v.captures = captures;
            v.memVersion = memVersion;
            v.stumbles = voice.stumbles();
            v.plays = plays;
        }

    private:
        static constexpr int kFade = 256;

        void startPlay()
        {
            const int len = (int) mMeta[0];
            if (len < 1 || recording) return;
            const int lenR = (int) mMeta[3];
            voice.start (mAudio.data(), lenR == len ? mAudio.data() + cap : mAudio.data(), len, sr, TapeSettings::from (last.data()), seed);
            playing = true; fadeOut = 0;
            ++plays;
        }
        void stopPlay() { if (playing && fadeOut == 0) fadeOut = kFade; }

        void capture (double l, double r)
        {
            preL.push (l); preR.push (r);
            if (recording)
            {
                if (! captureAllowed) { recording = false; armed = false; return; }
                write (l, r);
                const double e = recEnv.process (std::max (std::abs (l), std::abs (r)));
                if (recLen > (int) (0.1 * sr) && e < std::max (recPeak * 0.003, 1.0e-4)) ++quiet; else quiet = 0;
                if (finishReq || recLen >= cap - 1 || quiet > (int) (silenceS * sr)) finish();
                return;
            }
            if (armed && captureAllowed && std::max (std::abs (l), std::abs (r)) > 0.002)
            {
                recording = true; finishReq = false;
                recLen = 0; recPeak = 0.0; quiet = 0; recEnv.v = 0.0;
                const int preN = (int) (0.012 * sr);           // keep the attack
                for (int i = preN - 1; i >= 0; --i) write (preL.readInt (i), preR.readInt (i));
                for (int i = 0; i < 64 && i < recLen; ++i) { const float g = (float) (i / 64.0); mAudio[(size_t) i] *= g; mAudio[(size_t) (cap + i)] *= g; }
            }
        }

        void write (double l, double r)
        {
            if (recLen >= cap) return;
            mAudio[(size_t) recLen] = (float) l;
            mAudio[(size_t) (cap + recLen)] = (float) r;
            ++recLen;
            recPeak = std::max (recPeak, std::max (std::abs (l), std::abs (r)));
        }

        void finish()
        {
            recording = false; armed = false; finishReq = false;
            // trim the silent tail: back to the last sample above -60 dB of the peak, plus 50 ms
            const float thr = (float) std::max (recPeak * 0.001, 1.0e-5);
            int lastLoud = recLen - 1;
            while (lastLoud > 0 && std::abs (mAudio[(size_t) lastLoud]) < thr && std::abs (mAudio[(size_t) (cap + lastLoud)]) < thr) --lastLoud;
            const int n = std::max (64, std::min (recLen, lastLoud + 1 + (int) (0.05 * sr)));
            for (int i = 0; i < 128 && i < n; ++i)
            {
                const float g = (float) (i / 128.0);
                mAudio[(size_t) (n - 1 - i)] *= g;
                mAudio[(size_t) (cap + n - 1 - i)] *= g;
            }
            mMeta[0] = mMeta[3] = (float) n;
            mMeta[1] = mMeta[4] = (float) recPeak;
            mMeta[2] = mMeta[5] = 1.0f;
            ++captures;
            ++memVersion;
        }

        double sr = 48000.0;
        int cap = 48000;
        std::vector<float> mAudio, mMeta;
        std::array<float, kNumParams> last {};
        unsigned int seed = 1u;

        // playback
        TapeVoice voice;
        bool playing = false;
        int fadeOut = 0, plays = 0;
        double dry = 1.0, outLvl = 0.0;
        sk::Limiter limiter;

        // capture
        bool armed = false, recording = false, finishReq = false, captureAllowed = true;
        int recLen = 0, quiet = 0, captures = 0, memVersion = 0;
        double recPeak = 0.0, silenceS = 1.5;
        sk::Ring preL, preR;
        sk::Env recEnv;
    };
}
