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
#include <algorithm>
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
            rateNow = 0.0; travelled = 0.0; stopping = false; stopT = 0;
            lvl = set.level; lvlK = 1.0 - std::exp (-1.0 / (0.005 * sr));   // Level glides (5 ms) when it is moved while it plays
            fitRamps();
        }

        void update (const TapeSettings& s) { set = s; fitRamps(); }

        // Looping: the tape never reaches its end, so Tape Stop winds it down when you stop it (over Ramp Time).
        bool windDown()
        {
            if (done || ! set.loop || (set.ramp & 2) == 0) return false;
            if (! stopping) { stopping = true; stopT = 0; }
            return true;
        }
        bool windingDown() const { return stopping; }
        double travelledSamples() const { return travelled; }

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
            lvl += (set.level - lvl) * lvlK;
            double gain = lvl;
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
                const double k = std::min (1.0, t / (rampS * sr));
                rt *= k * k * (3.0 - 2.0 * k);
            }
            if (! set.loop && (set.ramp & 2) != 0)   // tape stop: decelerate evenly so it halts exactly at the end
            {
                const double rem = len - pos;
                const double stopLen = set.ratio * rampS * sr * 0.5;
                if (rem < stopLen) rt = std::min (rt, std::sqrt (std::max (0.0, 2.0 * rem * set.ratio / (rampS * sr))));
                if (rem <= 0.5 || (rem < stopLen && rt < 1.0e-4 && t > 0)) { finishOut (outL, outR); return false; }
            }
            if (stopping)   // a loop wound down: the same even deceleration, over Ramp Time from where it was stopped
            {
                const double k = 1.0 - (double) stopT++ / (set.rampS * sr);
                if (k <= 0.0) { finishOut (outL, outR); return false; }
                rt *= k;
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
            travelled += rt;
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
        // Ramp Time, shortened when the ramps would not fit in the sound: Start + Stop share it (half each), a Stop
        // alone must begin at full speed. (A sound shorter than the ramps gave an empty file, or a stop that began slow.)
        void fitRamps()
        {
            rampS = set.rampS;
            const double perSec = set.ratio * sr;   // source samples per second at full speed
            if (set.loop || len <= 0 || perSec <= 0.0) return;
            if (set.ramp == 3)      rampS = std::min (rampS, (double) len / perSec);
            else if (set.ramp == 2) rampS = std::min (rampS, 2.0 * (double) len / perSec);
            rampS = std::max (rampS, 1.0e-4);
        }
        void finishOut (double& l, double& r) { done = true; l = r = 0.0; }
        int stumbleGap()
        {
            const double perSec = std::pow (std::max (0.0, set.stumble), 1.3) * 1.3 + 1.0e-6;
            return std::max (1, (int) (-std::log (std::max (1.0e-6, rng.uni())) / perSec * sr));
        }

        const float* L = nullptr;
        const float* R = nullptr;
        int len = 0;
        double sr = 48000.0, pos = 0.0, rateNow = 0.0, travelled = 0.0, rampS = 0.8, lvl = 1.0, lvlK = 1.0;
        long long t = 0, stopT = 0;
        bool done = true, stopping = false;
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
        if (memMeta.size() < 5 || memMeta[2] < 1.0f) return false;   // (a file under 64 samples is refused below)
        const int lenL = (int) memMeta[2];
        const int lenR = memMeta.size() >= 8 && memMeta[1] >= 2.0f ? (int) memMeta[5] : 0;
        if ((int) memAudio.size() < lenL) return false;
        const float* l = memAudio.data();
        const float* r = lenR == lenL && (int) memAudio.size() >= lenL * 2 ? memAudio.data() + lenL : l;
        const double rate = memMeta[0] > 1000.0f ? memMeta[0] : sr;   // play at the memory's rate

        TapeSettings s = TapeSettings::from (params.data());
        if (s.loop) s.ramp &= ~1;   // a loop file is the steady loop: no spin-up inside it (the audition still spins up once)
        TapeVoice v;
        v.start (l, r, lenL, rate, s, seed);
        sk::Limiter lim;
        lim.prepare (rate);
        lim.setCeiling (sk::dbToLin (params[(size_t) pCeiling]));
        const int lat = lim.latency();
        const long long maxN = (long long) (600.0 * rate);
        // a loop file holds exactly one turn of the tape (however wow and stumbles moved it), so it loops without a seam
        long long loopN = -1;
        outL.clear(); outR.clear();
        outL.reserve ((size_t) std::min<long long> (maxN, (long long) (lenL / std::max (0.125, s.ratio)) + 1024));
        outR.reserve (outL.capacity());
        long long n = 0;
        int tail = lat;
        for (;;)
        {
            if ((n & 4095) == 0 && cancel.load()) return false;
            double o[2] = { 0.0, 0.0 };
            const double at = v.travelledSamples();
            const bool more = v.next (o[0], o[1]);
            if (s.loop)
            {
                if (loopN < 0 && at + 0.5 * v.rate() >= (double) lenL) loopN = n;   // this sample starts the second turn
                if (loopN >= 0 && n >= loopN + lat) break;                       // (the limiter still looks ahead into it)
            }
            if (! more && tail-- <= 0) break;
            lim.process (o, 2);
            if (n >= lat) { outL.push_back ((float) o[0]); outR.push_back ((float) o[1]); }
            if (++n > maxN) break;
        }
        // a short fade at the very end (not on a loop: its end runs on into its start)
        if (! s.loop)
        {
            const size_t fade = std::min (outL.size(), (size_t) (0.004 * rate));
            for (size_t i = 0; i < fade; ++i) { const float g = (float) i / (float) fade; outL[outL.size() - 1 - i] *= g; outR[outR.size() - 1 - i] *= g; }
        }
        return outL.size() >= 64;   // a sound of a few samples: no file (an empty file looked valid)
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
            hold.assign ((size_t) std::max (1, (int) (0.15 * sr)), Held {});
            kMs = 1.0 - std::exp (-1.0 / (0.02 * sr));
            chunkLen = std::max (1, (int) (0.1 * sr));
            floorChunks.fill (1.0e30); chunkIdx = chunkN = 0; chunkMin = 1.0e30; warm = (int) (0.1 * sr);
            kGlide = 1.0 - std::exp (-1.0 / (0.005 * sr));
            ms20 = floorMs = 0.0;
            limiter.prepare (sr);
            reset();
        }

        void reset()
        {
            playing = false; fadeOut = 0;
            armed = recording = finishReq = tidy = false; held = 0;
            dryGlide = -1.0;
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
                else { armed = ! armed; if (armed) stopPlay (true); }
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
            if (dryGlide < 0.0) dryGlide = dry;   // (the first values: no glide from the default)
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
            if (recording || tidy) { recording = false; armed = false; finishReq = false; tidy = false; held = 0; }   // a sound dropped or restored mid-take wins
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
            dryGlide += (dry - dryGlide) * kGlide;   // Track glides (5 ms) when it is moved
            out[0] = inL * dryGlide + wl;
            out[1] = inR * dryGlide + wr;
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
            if (len < 1 || recording || armed) return;   // armed: the next take may overwrite what it would play
            const int lenR = (int) mMeta[3];
            voice.start (mAudio.data(), lenR == len ? mAudio.data() + cap : mAudio.data(), len, sr, TapeSettings::from (last.data()), seed);
            playing = true; fadeOut = 0;
            ++plays;
        }
        void stopPlay (bool now = false)
        {
            if (! playing || fadeOut != 0) return;
            if (! now && ! voice.windingDown() && voice.windDown()) return;   // a loop with Tape Stop winds down
            fadeOut = kFade;
        }

        // ARM INPUT. The floor is the track's level between sounds (a slow minimum of its 20 ms power), so on a
        // noisy track a take starts above the noise, stops when it is back down to it and is trimmed against it.
        // Over silence, or a floor under about -70 dBFS, the fixed thresholds decide, as before.
        // The take is written straight into the memory and the length in meta follows it, so a save at any moment
        // stores a whole sound; a block without the memory lock (a host save) is held and written afterwards.
        void capture (double l, double r)
        {
            preL.push (l); preR.push (r);
            ms20 += (0.5 * (l * l + r * r) - ms20) * kMs;
            if (! captureAllowed)
            {
                if (recording)
                {
                    if (held < (int) hold.size()) hold[(size_t) held++] = { (float) l, (float) r, (float) ms20 };
                    else { recording = false; tidy = true; held = 0; }   // still no lock after 0.15 s (Lock Randomness): the take ends here
                }
                return;
            }
            if (tidy) finish();
            if (recording)
            {
                double msPrev = msLast;
                for (int i = 0; i < held && recording; ++i) { take (hold[(size_t) i].l, hold[(size_t) i].r, hold[(size_t) i].ms, msPrev); msPrev = hold[(size_t) i].ms; }
                held = 0;
                if (recording) take (l, r, ms20, msPrev);
                msLast = ms20;
                return;
            }
            msLast = ms20;
            // between takes, the floor is the lowest 20 ms power of the last two seconds (a slow swell or a long
            // sound does not lift it; a noise that came in is learned within two seconds)
            if (warm > 0) --warm;   // (the 20 ms power settles first)
            else
            {
                chunkMin = std::min (chunkMin, ms20);
                if (++chunkN >= chunkLen) { floorChunks[(size_t) chunkIdx] = chunkMin; chunkIdx = (chunkIdx + 1) % (int) floorChunks.size(); chunkMin = 1.0e30; chunkN = 0; }
                floorMs = chunkMin;
                for (double c : floorChunks) floorMs = std::min (floorMs, c);
            }
            if (armed && std::max (std::abs (l), std::abs (r)) > std::max (0.002, 6.0 * std::sqrt (floorMs))) startTake();
        }

        void startTake()
        {
            recording = true; finishReq = false;
            recLen = 0; recPeak = 0.0; quiet = 0; recEnv.v = 0.0;
            onFloor = true; fMin = 1.0e30; fMax = 0.0;
            const int preN = (int) (0.012 * sr);           // keep the attack
            for (int i = preN - 1; i >= 0; --i) write (preL.readInt (i), preR.readInt (i));
            for (int i = 0; i < 64 && i < recLen; ++i) { const float g = (float) (i / 64.0); mAudio[(size_t) i] *= g; mAudio[(size_t) (cap + i)] *= g; }
        }

        // one sample of a take (ms: the 20 ms power with it, msPrev: before it)
        void take (double l, double r, double ms, double msPrev)
        {
            const double pk = std::max (std::abs (l), std::abs (r));
            if (onFloor && recLen > (int) (0.06 * sr))
            {
                // The take so far is only a steady floor (a noisy track that came in from silence): a sound well
                // above it is the real start, so the take starts again there, and that floor is the floor.
                const bool rising = msPrev > fMax && recLen > (int) (0.3 * sr);
                fMin = std::min (fMin, msPrev); fMax = std::max (fMax, msPrev);
                if (fMax > 4.0 * fMin || fMax > 1.0e-3)
                {
                    onFloor = false;
                    if (rising && fMax <= 1.0e-3) floorMs = std::max (floorMs, fMin);   // a sound rising slowly out of a steady floor: that floor is the floor
                }
                else if (pk > std::max (0.002, 10.0 * std::sqrt (fMax))) { floorMs = std::sqrt (fMin * fMax); startTake(); onFloor = false; return; }
                else if (recLen > (int) (2.0 * sr)) { floorMs = std::sqrt (fMin * fMax); startTake(); return; }   // two seconds of floor alone: keep waiting for the sound, holding only the last moment
            }
            write (l, r);
            const double e = recEnv.process (pk);
            const bool still = e < std::max (recPeak * 0.003, 1.0e-4) || ms < 4.0 * floorMs;   // quiet, or back down to the floor
            if (recLen > (int) (0.1 * sr) && still && ! onFloor) ++quiet; else quiet = 0;   // 1.12.0: a take of nothing but the floor keeps waiting (it ended as 50 ms of noise and disarmed)
            if (finishReq || recLen >= cap - 1 || quiet > (int) (silenceS * sr)) finish();
        }

        void write (double l, double r)
        {
            if (recLen >= cap) return;
            mAudio[(size_t) recLen] = (float) l;
            mAudio[(size_t) (cap + recLen)] = (float) r;
            ++recLen;
            recPeak = std::max (recPeak, std::max (std::abs (l), std::abs (r)));
            mMeta[0] = mMeta[3] = (float) recLen;   // (the memory always holds a whole sound: the take so far)
            mMeta[1] = mMeta[4] = (float) recPeak;
            mMeta[2] = mMeta[5] = 1.0f;
        }

        void finish()
        {
            recording = false; armed = false; finishReq = false; tidy = false; held = 0;
            // trim the silent tail: back to the last sample above -60 dB of the peak, plus 50 ms
            const float thr = (float) std::max (recPeak * 0.001, 1.0e-5);
            int lastLoud = recLen - 1;
            if (3.0 * std::sqrt (floorMs) <= thr)   // (a floor well under the threshold: as before)
                while (lastLoud > 0 && std::abs (mAudio[(size_t) lastLoud]) < thr && std::abs (mAudio[(size_t) (cap + lastLoud)]) < thr) --lastLoud;
            else
            {   // over a noise floor: back to the last 5 ms that stand 6 dB above it
                const int B = std::max (16, (int) (0.005 * sr));
                while (lastLoud > 0)
                {
                    const int b0 = std::max (0, lastLoud - B + 1);
                    double p = 0.0;
                    for (int i = b0; i <= lastLoud; ++i) p += 0.5 * ((double) mAudio[(size_t) i] * mAudio[(size_t) i] + (double) mAudio[(size_t) (cap + i)] * mAudio[(size_t) (cap + i)]);
                    if (p / (lastLoud - b0 + 1) > 4.0 * floorMs) break;
                    lastLoud = b0 - 1;
                }
                lastLoud = std::max (0, lastLoud);
            }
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
        double dry = 1.0, dryGlide = -1.0, kGlide = 1.0, outLvl = 0.0;
        sk::Limiter limiter;

        // capture
        bool armed = false, recording = false, finishReq = false, captureAllowed = true, tidy = false, onFloor = false;
        int recLen = 0, quiet = 0, captures = 0, memVersion = 0, held = 0;
        double recPeak = 0.0, silenceS = 1.5;
        double ms20 = 0.0, msLast = 0.0, floorMs = 0.0, fMin = 0.0, fMax = 0.0, kMs = 1.0, chunkMin = 1.0e30;
        std::array<double, 20> floorChunks {};   // (1e30: not measured yet)
        int chunkLen = 4800, chunkIdx = 0, chunkN = 0, warm = 0;
        struct Held { float l = 0.0f, r = 0.0f, ms = 0.0f; };
        std::vector<Held> hold;   // input held through blocks without the memory lock
        sk::Ring preL, preR;
        sk::Env recEnv;
    };
}
