#pragma once

// Sir Longbody DSP: stretch a captured (or dropped) stereo sound without changing its pitch.
//
//   - ARM INPUT records the next thing on the track, in stereo, into memory
//     (slot 0 = left, slot 1 = right; saved with the session), up to 30 s.
//     It stops after a silence (Stop After Silence), at 30 s, or when ARM is
//     pressed again. (Same as Goblin Gate.)
//   - The stretch itself is in SirLongbodyStretch.h. It is too heavy for the
//     audio thread, so it is rendered in the background (by the editor, which
//     needs the very same render for the file you drag out) and put in the
//     RenderBank, under a key made of: which sound (token), which settings
//     and the seed. The engine finds the render with that key and plays it.
//     What you hear is the file you drag, sample for sample.
//   - Changing Stretch, Smear, Wag (or anything that shapes the sound) while it
//     plays: the editor renders the new setting at once, and when it is there
//     the head crossfades into it at the same place in the sound (by fraction
//     of its length), so you hear the change while it plays.
//   - Engine copies (Lock Randomness restarts) are cheap: the render is shared.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SirLongbodyParams.h"
#include "SirLongbodyStretch.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>
#include <vector>

namespace slb
{
    //==========================================================================
    // What makes a render: the sound, the settings that shape it, the seed.
    struct RenderKey
    {
        unsigned int token = 0;
        std::uint64_t params = 0;
        unsigned int seed = 0;
        bool operator== (const RenderKey& o) const { return token == o.token && params == o.params && seed == o.seed; }
    };

    // Only what changes the sound of the render (not Track, not Stop After Silence).
    inline std::uint64_t renderParamsHash (const float* v)
    {
        std::uint64_t h = 1469598103934665603ull;
        for (int i : { (int) pStretch, (int) pSmear, (int) pWag, (int) pAttacks, (int) pVoice, (int) pLevel, (int) pCeiling })
        {
            std::uint32_t bits; std::memcpy (&bits, &v[i], sizeof bits);
            for (int b = 0; b < 4; ++b) { h ^= (bits >> (8 * b)) & 0xffu; h *= 1099511628211ull; }
        }
        return h;
    }

    inline RenderSettings settingsFrom (const float* v, unsigned int seed)
    {
        RenderSettings s;
        s.stretch = std::max (0.25, std::min (8.0, (double) v[pStretch]));
        s.smear = std::max (0.0, std::min (1.0, v[pSmear] / 100.0));
        s.wag = std::max (0.0, std::min (1.0, v[pWag] / 100.0));
        s.attacks = std::max (0.0, std::min (1.0, v[pAttacks] / 100.0));
        s.voice = std::max (0, std::min (2, (int) std::lround (v[pVoice])));
        s.level = sk::dbToLin (v[pLevel]);
        s.ceiling = sk::dbToLin (v[pCeiling]);
        s.seed = seed;
        return s;
    }

    //==========================================================================
    // Finished renders, shared between the editor's background thread (which makes
    // them) and the audio thread (which plays them). The audio thread only ever
    // try-locks. Old renders wait in a graveyard until nobody plays them, so the
    // audio thread never frees a big buffer.
    class RenderBank
    {
    public:
        static RenderBank& get() { static RenderBank b; return b; }

        void put (const RenderKey& k, std::shared_ptr<const Rendered> r)
        {
            const std::lock_guard<std::mutex> lock (m);
            for (size_t i = 0; i < live.size(); ++i) if (live[i].key == k) { graveyard.push_back (std::move (live[i].r)); live.erase (live.begin() + (long) i); break; }
            live.push_back ({ k, std::move (r) });
            while (live.size() > 2) { graveyard.push_back (std::move (live.front().r)); live.erase (live.begin()); }
            collectLocked();
        }

        // audio-thread safe: null if busy or not there
        std::shared_ptr<const Rendered> find (const RenderKey& k)
        {
            std::unique_lock<std::mutex> lock (m, std::try_to_lock);
            if (! lock.owns_lock()) return nullptr;
            for (auto& e : live) if (e.key == k) return e.r;
            return nullptr;
        }

        std::shared_ptr<const Rendered> findBlocking (const RenderKey& k)
        {
            const std::lock_guard<std::mutex> lock (m);
            for (auto& e : live) if (e.key == k) return e.r;
            return nullptr;
        }

        void collect() { const std::lock_guard<std::mutex> lock (m); collectLocked(); }

    private:
        struct Entry { RenderKey key; std::shared_ptr<const Rendered> r; };
        void collectLocked()
        {
            for (size_t i = graveyard.size(); i-- > 0;)
                if (graveyard[i].use_count() == 1) graveyard.erase (graveyard.begin() + (long) i);
        }
        std::mutex m;
        std::vector<Entry> live;
        std::vector<std::shared_ptr<const Rendered>> graveyard;
    };

    // The sound's analysis (HPSS, onsets, pitch) is kept per sound: moving the stretch never redoes it.
    class AnalysisBank
    {
    public:
        static AnalysisBank& get() { static AnalysisBank b; return b; }

        std::shared_ptr<const Analysis> forSound (unsigned int token, const float* L, const float* R, int n, double sr, const std::atomic<bool>& cancel)
        {
            {
                const std::lock_guard<std::mutex> lock (m);
                for (auto& e : entries) if (e.token == token) return e.a;
            }
            auto a = analyse (L, R, n, sr, cancel);
            if (a == nullptr) return nullptr;
            const std::lock_guard<std::mutex> lock (m);
            entries.push_back ({ token, a });
            if (entries.size() > 2) entries.erase (entries.begin());
            return a;
        }

    private:
        struct Entry { unsigned int token; std::shared_ptr<const Analysis> a; };
        std::mutex m;
        std::vector<Entry> entries;
    };

    //==========================================================================
    // The whole job for one setting, from the packed memory (audio = left then right;
    // meta = [rate, slots, (len, peak, flag) per slot]). Makes (or finds) the render and
    // puts it in the bank. Returns null if cancelled or there is no sound.
    inline std::shared_ptr<const Rendered> renderMemory (const std::vector<float>& memAudio, const std::vector<float>& memMeta,
                                                         const std::vector<float>& params, unsigned int seed, unsigned int token,
                                                         double sr, const std::atomic<bool>& cancel)
    {
        if (memMeta.size() < 5 || memMeta[2] < 1.0f || (int) params.size() < kNumParams) return nullptr;
        const RenderKey key { token, renderParamsHash (params.data()), seed };
        if (auto have = RenderBank::get().findBlocking (key)) return have;

        const int lenL = (int) memMeta[2];
        const int lenR = memMeta.size() >= 8 && memMeta[1] >= 2.0f ? (int) memMeta[5] : 0;
        if ((int) memAudio.size() < lenL) return nullptr;
        const float* l = memAudio.data();
        const float* r = lenR == lenL && (int) memAudio.size() >= lenL * 2 ? memAudio.data() + lenL : l;
        const double rate = memMeta[0] > 1000.0f ? memMeta[0] : sr;

        auto an = AnalysisBank::get().forSound (token, l, r, lenL, rate, cancel);
        if (an == nullptr) return nullptr;
        auto out = renderStretch (l, r, lenL, rate, *an, settingsFrom (params.data(), seed), cancel);
        if (out == nullptr || out->L.empty()) return nullptr;
        std::shared_ptr<const Rendered> done = out;
        RenderBank::get().put (key, done);
        return done;
    }

    //==========================================================================
    class Dsp
    {
    public:
        static constexpr double kMaxSeconds = 30.0;

        struct View
        {
            bool hasSound = false, playing = false, armed = false, recording = false;
            bool ready = false, waiting = false;     // a render for the current settings exists / the head is waiting for one
            float seconds = 0, progress = 0, recProgress = 0, level = 0, outSeconds = 0;
            int captures = 0, memVersion = 0, plays = 0;
            unsigned int token = 0;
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
            playing = false; fadeOut = 0; pending = false; xf = 0; prev = nullptr;
            armed = recording = finishReq = false;
            preL.clear(); preR.clear();
            limiter.reset();
            keyDirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int newSeed) { seed = newSeed; keyDirty = true; }

        void command (int c)
        {
            if (c == cmdArm)
            {
                if (recording) finishReq = true;
                else { armed = ! armed; if (armed) { stopPlay(); pending = false; } }
            }
            else if (c == cmdPlay)
            {
                if (playing || pending) { stopPlay(); pending = false; }
                else if (mMeta[0] > 0.0f && ! recording) { poll(); if (ready) startPlay(); else pending = true; }
            }
            else if (c == cmdStop) { stopPlay(); pending = false; }
        }

        void setParams (const float* v)
        {
            const auto h = renderParamsHash (v);
            if (h != paramsHash) { paramsHash = h; keyDirty = true; }
            dry = v[pDry] / 100.0;
            silenceS = v[pSilence];
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            stretchNow = v[pStretch];
        }

        // ---- memory: slot 0 left, slot 1 right ----
        int memSlots() const { return 2; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped()
        {
            playing = false; pending = false; xf = 0; prev = nullptr;
            // a mono sound (only slot 0): play it on both sides
            if (mMeta[3] < 1.0f && mMeta[0] > 0.0f)
            {
                std::copy (mAudio.begin(), mAudio.begin() + (long) mMeta[0], mAudio.begin() + cap);
                mMeta[3] = mMeta[0]; mMeta[4] = mMeta[1]; mMeta[5] = mMeta[2];
            }
            newSound();
        }

        inline void process (double inL, double inR, double* out)
        {
            capture (inL, inR);
            if (keyDirty || ((++pollCount & 1023) == 0 && (pending || ! ready))) poll();

            double wl = 0.0, wr = 0.0;
            if (pending && ready) { pending = false; startPlay(); }
            // a new render of this sound arrived while it plays: slide into it, at the same place
            if (playing && ready && fadeOut == 0 && xf == 0 && cur != nullptr && readyBuf != nullptr && readyBuf != cur && ! readyBuf->L.empty())
            {
                const double frac = cur->L.empty() ? 0.0 : (double) pos / (double) cur->L.size();
                prev = cur; prevPos = pos;
                cur = readyBuf;
                pos = std::min ((int) cur->L.size() - 1, (int) (frac * (double) cur->L.size()));
                xf = kXfade;
            }
            if (playing)
            {
                if (pos < (int) cur->L.size())
                {
                    wl = cur->L[(size_t) pos]; wr = cur->R[(size_t) pos];
                    ++pos;
                    if (xf > 0)
                    {
                        const double t = 1.0 - (double) xf / kXfade;   // 0 = all old, 1 = all new
                        double ol = 0.0, orr = 0.0;
                        if (prev != nullptr && prevPos < (int) prev->L.size()) { ol = prev->L[(size_t) prevPos]; orr = prev->R[(size_t) prevPos]; ++prevPos; }
                        wl = ol * (1.0 - t) + wl * t; wr = orr * (1.0 - t) + wr * t;
                        if (--xf == 0) prev = nullptr;
                    }
                }
                else if (fadeOut == 0) playing = false;
                if (pos >= (int) cur->L.size() && fadeOut == 0) playing = false;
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
            v.progress = playing && cur != nullptr && ! cur->L.empty() ? (float) pos / (float) cur->L.size() : 0.0f;
            v.armed = armed;
            v.recording = recording;
            v.ready = ready;
            v.waiting = pending;
            v.outSeconds = ready && readyBuf != nullptr ? (float) (readyBuf->L.size() / sr) : (float) (mMeta[0] / sr * stretchNow);
            v.recProgress = recording ? (float) std::min (1.0, (double) recLen / cap) : 0.0f;
            v.level = (float) std::min (1.0, outLvl);
            v.captures = captures;
            v.memVersion = memVersion;
            v.plays = plays;
            v.token = token;
        }

    private:
        static constexpr int kFade = 256, kXfade = 2400;

        void newSound()
        {
            token = ++tokenCounter();
            ++memVersion;
            ready = false; readyBuf = nullptr; keyDirty = true;
        }
        static std::atomic<unsigned int>& tokenCounter() { static std::atomic<unsigned int> c { 0 }; return c; }

        // look for the render of this sound with these settings (audio thread: only try-locks)
        void poll()
        {
            keyDirty = false;
            if (mMeta[0] <= 0.0f || token == 0) { ready = false; readyBuf = nullptr; return; }
            const RenderKey key { token, paramsHash, seed };
            if (auto r = RenderBank::get().find (key)) { readyBuf = std::move (r); ready = true; }
            else
            {
                // busy or not there yet: ask again soon
                if (ready) { ready = false; readyBuf = nullptr; }
                keyDirty = false;
            }
        }

        void startPlay()
        {
            if (readyBuf == nullptr || readyBuf->L.empty()) return;
            cur = readyBuf; pos = 0; playing = true; fadeOut = 0; xf = 0; prev = nullptr; ++plays;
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
                ready = false; readyBuf = nullptr;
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
            newSound();
        }

        double sr = 48000.0;
        int cap = 48000;
        std::vector<float> mAudio, mMeta;
        unsigned int seed = 1u;

        // the render being played / found
        std::shared_ptr<const Rendered> readyBuf, cur, prev;
        bool ready = false, pending = false, keyDirty = true, playing = false;
        unsigned int token = 0;
        std::uint64_t paramsHash = 0;
        int pos = 0, fadeOut = 0, plays = 0, pollCount = 0, xf = 0, prevPos = 0;
        double dry = 1.0, outLvl = 0.0, stretchNow = 2.0;
        sk::Limiter limiter;

        // capture
        bool armed = false, recording = false, finishReq = false, captureAllowed = true;
        int recLen = 0, quiet = 0, captures = 0, memVersion = 0;
        double recPeak = 0.0, silenceS = 1.5;
        sk::Ring preL, preR;
        sk::Env recEnv;
    };
}
