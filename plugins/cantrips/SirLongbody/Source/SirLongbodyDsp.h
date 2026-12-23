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

    // Only what changes the stretch itself (not Track, not Stop After Silence; Level and Ceiling are applied
    // after the render, by the head as it plays and to the file as it is written, so moving them is instant).
    inline std::uint64_t renderParamsHash (const float* v)
    {
        std::uint64_t h = 1469598103934665603ull;
        for (int i : { (int) pStretch, (int) pSmear, (int) pWag, (int) pAttacks, (int) pVoice })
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
        s.level = 1.0;          // (the render is kept at unity: Level and Ceiling come after it, see finishRender)
        s.ceiling = 1.0e9;
        s.seed = seed;
        return s;
    }

    // The file you drag out: the render at Level, through the Ceiling (look-ahead limiter, its delay taken out),
    // as the head plays it through its own output limiter.
    inline void finishRender (const Rendered& r, const float* v, std::vector<float>& L, std::vector<float>& R)
    {
        const double level = sk::dbToLin (v[pLevel]);
        sk::Limiter lim;
        lim.prepare (r.rate);
        lim.setCeiling (sk::dbToLin (v[pCeiling]));
        const int lat = lim.latency(), n = (int) r.L.size();
        L.assign ((size_t) n, 0.0f); R.assign ((size_t) n, 0.0f);
        for (int i = 0; i < n + lat; ++i)
        {
            double io[2] = { 0.0, 0.0 };
            if (i < n) { io[0] = r.L[(size_t) i] * level; io[1] = r.R[(size_t) i] * level; }
            lim.process (io, 2);
            if (i >= lat) { L[(size_t) (i - lat)] = (float) io[0]; R[(size_t) (i - lat)] = (float) io[1]; }
        }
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
            // keep two, but never drop one an engine is holding (several instances: each keeps the render it plays)
            for (size_t i = 0; live.size() > 2 && i + 1 < live.size();)
                if (live[i].r.use_count() == 1) { graveyard.push_back (std::move (live[i].r)); live.erase (live.begin() + (long) i); }
                else ++i;
            collectLocked();
        }

        // The editor says which settings it renders for a sound: its host values. An engine whose own values differ
        // (Summoner Link moves them) plays that render, the file you drag, rather than waiting for one never made.
        void want (unsigned int token, unsigned int seed, std::uint64_t params)
        {
            const std::lock_guard<std::mutex> lock (m);
            for (auto& w : wanted) if (w.token == token) { w.key = { token, params, seed }; return; }
            wanted.push_back ({ token, { token, params, seed } });
            if (wanted.size() > 64) wanted.erase (wanted.begin());
        }

        // audio-thread safe: null if busy or not there
        std::shared_ptr<const Rendered> find (const RenderKey& k)
        {
            std::unique_lock<std::mutex> lock (m, std::try_to_lock);
            if (! lock.owns_lock()) return nullptr;
            for (auto& e : live) if (e.key == k) return e.r;
            for (auto& w : wanted)
                if (w.token == k.token && w.key.seed == k.seed && ! (w.key == k))
                    for (auto& e : live) if (e.key == w.key) return e.r;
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
        struct Want { unsigned int token; RenderKey key; };
        void collectLocked()
        {
            for (size_t i = graveyard.size(); i-- > 0;)
                if (graveyard[i].use_count() == 1) graveyard.erase (graveyard.begin() + (long) i);
        }
        std::mutex m;
        std::vector<Entry> live;
        std::vector<Want> wanted;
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
                for (size_t i = 0; i < entries.size(); ++i)
                    if (entries[i].token == token)
                    {   // most recently used last: with several instances, each keeps its own
                        auto e = entries[i]; entries.erase (entries.begin() + (long) i); entries.push_back (e);
                        return e.a;
                    }
            }
            auto a = analyse (L, R, n, sr, cancel);
            if (a == nullptr) return nullptr;
            const std::lock_guard<std::mutex> lock (m);
            entries.push_back ({ token, a });
            if (entries.size() > 4) entries.erase (entries.begin());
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
    // puts it in the bank. Returns null if cancelled or there is no sound. The render is at
    // unity (no Level, no Ceiling): finishRender() makes the file from it.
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
            playing = false; fadeOut = 0; pending = false; xf = 0; prev = nullptr;
            armed = recording = finishReq = tidy = false; held = 0;
            levelGlide = -1.0;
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
            level = sk::dbToLin (v[pLevel]);
            if (levelGlide < 0.0) levelGlide = level;   // (the first values: no glide from the default)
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
            if (recording || tidy) { recording = false; armed = false; finishReq = false; tidy = false; held = 0; }   // a sound dropped or restored mid-take wins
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
            levelGlide += (level - levelGlide) * kGlide;   // Level: applied here (and to the file), gliding over 5 ms
            const double dg = glidePass (dry);
            out[0] = inL * dg + wl * levelGlide;
            out[1] = inR * dg + wr * levelGlide;
            limiter.process (out, 2);
            outLvl = std::max (outLvl * 0.9995, (std::abs (wl) + std::abs (wr)) * levelGlide);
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

        // ARM INPUT (as Goblin Gate). The floor is the track's level between sounds (a slow minimum of its 20 ms
        // power), so on a noisy track a take starts above the noise, stops when it is back down to it and is trimmed
        // against it. Over silence, or a floor under about -80 dBFS, the fixed thresholds decide, as before.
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
            ready = false; readyBuf = nullptr;
            const int preN = (int) (0.012 * sr);           // keep the attack
            for (int i = preN - 1; i >= 0; --i) write (preL.readInt (i), preR.readInt (i));
            fadeEdge (recLen, std::min (recLen, (int) (0.005 * sr)), false);   // (inside those 12 ms, before the attack)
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
            if (recLen > (int) (0.1 * sr) && still) ++quiet; else quiet = 0;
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

        // How many samples of near-silence the take has at its start (or, fromEnd, at its end), in 2.5 ms steps: under
        // -54 dB of the peak, or within 6 dB of the track's noise floor. A lone blip (up to 20 ms long, 24 dB or more
        // under the peak, with 150 ms of silence between it and the rest) counts as silence too.
        int soundEdge (bool fromEnd) const
        {
            const int B = std::max (16, (int) (0.0025 * sr)), blocks = recLen / B;
            const double thr = std::max ({ recPeak * recPeak * 4.0e-6, 4.0 * floorMs, 1.0e-10 });
            const int gap = (int) (0.15 * sr) / B, blip = (int) (0.02 * sr) / B;
            float pk = 0.0f;
            auto loud = [&] (int b)
            {
                const int i0 = fromEnd ? recLen - (b + 1) * B : b * B;
                double p = 0.0; pk = 0.0f;
                for (int i = i0; i < i0 + B; ++i)
                {
                    const float l = mAudio[(size_t) i], r = mAudio[(size_t) (cap + i)];
                    p += 0.5 * ((double) l * l + (double) r * r);
                    pk = std::max (pk, std::max (std::abs (l), std::abs (r)));
                }
                return p / B > thr;
            };
            int b = 0;
            while (b < blocks && ! loud (b)) ++b;
            if (b >= blocks) return 0;   // nothing stands out: leave the take alone
            for (;;)
            {
                int end = b, k = b;      // the first run of sound: up to its last loud step before a long gap
                float runPk = 0.0f;
                for (; k < blocks && k - end <= gap && end - b < blip; ++k)
                    if (loud (k)) { end = k; runPk = std::max (runPk, pk); }
                if (end - b >= blip || k - end <= gap || runPk > recPeak * 0.063) return b * B;
                while (k < blocks && ! loud (k)) ++k;
                if (k >= blocks) return b * B;
                b = k;
            }
        }

        // a raised-cosine fade over the first (or last) len samples of an n-sample take
        void fadeEdge (int n, int len, bool atEnd)
        {
            for (int i = 0; i < len; ++i)
            {
                const float g = (float) (0.5 - 0.5 * std::cos (sk::twoPi * 0.5 * i / len));
                const int at = atEnd ? n - 1 - i : i;
                mAudio[(size_t) at] *= g; mAudio[(size_t) (cap + at)] *= g;
            }
        }

        void finish()
        {
            recording = false; armed = false; finishReq = false; tidy = false; held = 0;
            // Trim both ends to where the sound is, then fade them. The fades sit in the pads outside the sound, so an
            // attack is untouched; only a take that starts or stops in the middle of a sound is faded itself.
            const int padIn = (int) (0.005 * sr), padOut = (int) (0.02 * sr);
            const int first = std::max (0, soundEdge (false) - padIn);
            const int last = std::min (recLen, recLen - soundEdge (true) + padOut);
            int n = last - first;
            if (n >= 64)
            {
                if (first > 0)
                    for (int c = 0; c < 2; ++c) std::memmove (mAudio.data() + (size_t) c * (size_t) cap, mAudio.data() + (size_t) c * (size_t) cap + first, (size_t) n * sizeof (float));
            }
            else n = std::max (64, recLen);
            if (first > 0) fadeEdge (n, std::min (padIn, n / 2), false);   // (an untrimmed start has the fade startTake() gave it)
            fadeEdge (n, std::min (padOut, n / 2), true);
            mMeta[0] = mMeta[3] = (float) n;
            mMeta[1] = mMeta[4] = (float) recPeak;
            mMeta[2] = mMeta[5] = 1.0f;
            ++captures;
            newSound();
        }

        double sr = 48000.0;
        // the track's own level glides over 10 ms (it clicked when switched); the first value is taken at once
        double passG = -1.0;
        inline double glidePass (double to) { const double st = 100.0 / sr; if (passG < 0.0) passG = to; else passG += std::max (-st, std::min (st, to - passG)); return passG; }
        int cap = 48000;
        std::vector<float> mAudio, mMeta;
        unsigned int seed = 1u;

        // the render being played / found
        std::shared_ptr<const Rendered> readyBuf, cur, prev;
        bool ready = false, pending = false, keyDirty = true, playing = false;
        unsigned int token = 0;
        std::uint64_t paramsHash = 0;
        int pos = 0, fadeOut = 0, plays = 0, pollCount = 0, xf = 0, prevPos = 0;
        double dry = 1.0, outLvl = 0.0, stretchNow = 2.0, level = 1.0, levelGlide = -1.0, kGlide = 1.0;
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
