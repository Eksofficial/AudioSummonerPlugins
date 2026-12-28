#pragma once

// ARM INPUT for the one-shot plugins: arm, and the next thing you play on the
// track (a hit, a word, a phrase) is recorded into memory slot 0 and becomes
// your sound, exactly as if you had dropped a file. It starts on the first
// sound after arming (with a few milliseconds from before it, so the attack is
// kept) and stops when you go quiet or after the longest it may run.
//
// Runs on the audio thread, writing straight into the engine's memory, so
// only call process() with allowed = true when the processor says capture is
// allowed (it holds the memory lock; Lock Randomness freezes the sound).
// A take that meets a block without the lock (a host save reads the memory)
// keeps going: up to a quarter of a second is held and written once the lock
// is back, so a save never cuts a take short over a half-written sound.
//
// setTidy (true), once after prepare(), is the opt-in clean mode. Then call process() for EVERY sample, armed or not:
// it learns the track's noise between sounds. A take starts on a sound that stands above that noise and ends when it is
// back down to it; both ends are trimmed and faded (SkTake.h); and after a lone quiet blip it stays armed, so the sound
// you meant replaces it. Without it nothing changes.

#include "SkDsp.h"
#include "SkTake.h"
#include <algorithm>
#include <array>
#include <vector>

namespace sk
{
    class Capture
    {
    public:
        void prepare (double sampleRate, double maxSeconds)
        {
            sr = sampleRate;
            maxLen = (int) (maxSeconds * sr);
            pre.init ((int) (0.05 * sr));
            hold.assign ((size_t) std::max (1, (int) (0.25 * sr)), 0.0f);
            fast.set (sr, 0.0008, 0.03);
            slow.set (sr, 0.03, 0.35);
            rec.set (sr, 0.001, 0.06);
            kMs = 1.0 - std::exp (-1.0 / (0.02 * sr));
            chunkLen = std::max (1, (int) (0.1 * sr));
            reset();
        }

        void reset()
        {
            armed = recording = false; pre.clear(); holdoff = 0; recLen = 0; held = 0;
            chunks.fill (1.0e30); chunkMin = 1.0e30; chunkIdx = chunkN = 0; warm = chunkLen; ms = floorPow = 0.0;
            onFloor = false;
        }

        void setTidy (bool b) { tidy = b; }

        // Opt-in, after prepare(): a take is built in a buffer of its own and only reaches the slot when it is finished, so a take that is
        // cut short (disarmed, or the engine reset) leaves the sound that was loaded as it was. Without it the slot is written as it records.
        void setScratch (bool b) { if (b) scratch.assign ((size_t) maxLen + (size_t) (0.02 * sr) + 1, 0.0f); else std::vector<float>().swap (scratch); }

        void toggle() { armed = ! armed; recording = false; held = 0; }

        // Feed every input sample. audio: slot 0 of the engine's memory (cap
        // samples); meta: its 3 values (length, peak, flag). Returns true when
        // a recording has just finished and the slot holds the new sound.
        bool process (double x, bool allowed, float* audio, float* meta, int cap)
        {
            if (scratch.empty()) return listen (x, allowed, audio, meta, cap);
            if (! listen (x, allowed, scratch.data(), meta, std::min (cap, (int) scratch.size()))) return false;
            std::copy (scratch.begin(), scratch.begin() + std::min (cap, (int) meta[0]), audio);
            return true;
        }

        // True on the sample an input hit starts (for "Input Hits" triggers).
        bool onset() const { return onsetNow; }

        // 0..1 of the longest recording, for the UI.
        float progress() const { return recording ? (float) std::min (1.0, (double) recLen / std::max (1, maxLen)) : 0.0f; }

        bool armed = false, recording = false;
        int captures = 0;

    private:
        bool listen (double x, bool allowed, float* audio, float* meta, int cap)
        {
            if (tidy) x = std::isfinite (x) ? std::max (-100.0, std::min (100.0, x)) : 0.0;   // (always listening: a broken sample must not stay)
            pre.push (x);
            const double fe = fast.process (x), se = slow.process (x);
            if (holdoff > 0) --holdoff;
            onsetNow = holdoff <= 0 && fe > 0.008 && fe > se * 1.8;
            if (onsetNow) holdoff = (int) (0.12 * sr);
            const double msPrev = ms;
            if (tidy)
            {
                ms += (x * x - ms) * kMs;
                if (! recording) learnFloor();
            }

            if (recording)
            {
                if (! allowed)
                {
                    // no lock for this block (a save is reading the memory): hold the input and go on
                    if (held < (int) hold.size()) { hold[(size_t) held++] = (float) x; return false; }
                    recording = false; held = 0;   // still no lock after a quarter of a second (Lock Randomness): as before, the take stops here
                    return false;
                }
                for (int i = 0; i < held; ++i)
                    if (take (audio, meta, cap, (double) hold[(size_t) i], msPrev)) { held = 0; return true; }   // (the rest of the held input is after the end)
                held = 0;
                return take (audio, meta, cap, x, msPrev);
            }

            if (armed && allowed && (tidy ? fe > 0.008 && std::abs (x) > 6.0 * std::sqrt (noise()) : onsetNow))
            {
                startTake (audio, cap);
                onFloor = tidy; fMin = 1.0e30; fMax = 0.0;
            }
            return false;
        }

        void startTake (float* audio, int cap)
        {
            recording = true;
            recLen = 0; recPeak = 0.0; quiet = 0; rec.v = 0.0;
            const int preN = (int) (0.012 * sr);          // keep the attack
            for (int i = preN - 1; i >= 0; --i) write (audio, cap, pre.readInt (i));
            if (tidy) take::fadeEdge (audio, recLen, (int) (0.005 * sr), false);
            else for (int i = 0; i < 64 && i < recLen; ++i) audio[i] *= (float) (i / 64.0);
        }

        // The floor: the lowest 20 ms power of the last two seconds between takes.
        void learnFloor()
        {
            if (warm > 0) { --warm; return; }   // (the 20 ms power settles first)
            chunkMin = std::min (chunkMin, ms);
            if (++chunkN >= chunkLen)
            {
                chunks[(size_t) chunkIdx] = chunkMin; chunkIdx = (chunkIdx + 1) % (int) chunks.size(); chunkMin = 1.0e30; chunkN = 0;
                floorPow = 1.0e30; for (double c : chunks) floorPow = std::min (floorPow, c);
            }
            else floorPow = std::min (floorPow, chunkMin);
        }

        // A floor louder than -34 dBFS is music that never pauses, not noise: arming then records at once, as without tidy.
        double noise() const { return floorPow < 4.0e-4 ? floorPow : 0.0; }

        // one sample of a take; true when it has just ended and the slot holds the new sound
        bool take (float* audio, float* meta, int cap, double x, double msPrev)
        {
            if (onFloor && recLen > (int) (0.06 * sr))
            {
                // So far only a quiet steady noise (it came in with the clip): a sound well above it is the real start.
                fMin = std::min (fMin, msPrev); fMax = std::max (fMax, msPrev);
                if (std::abs (x) > std::max (0.012, 10.0 * std::sqrt (fMax))) { floorPow = std::sqrt (fMin * fMax); startTake (audio, cap); onFloor = false; return false; }
                if (fMax > 4.0 * fMin || fMax > 1.0e-4) onFloor = false;
            }
            write (audio, cap, x);
            const double e = rec.process (x);
            const bool still = e < std::max (recPeak * 0.006, 2.0e-4) || (tidy && ms < 4.0 * noise());   // quiet, or back down to the noise
            if (recLen > (int) (0.1 * sr) && still) ++quiet; else quiet = 0;
            // a phrase ends when it has been quiet for a moment, or at the limit
            if (recLen >= std::min (cap, maxLen) || quiet > (int) (0.35 * sr))
            {
                recording = false;
                armed = false;
                int n;
                if (tidy)
                {
                    n = take::tidy (audio, nullptr, recLen, recPeak, noise(), sr, true);
                    // a lone quiet blip (a mouse click, a rustle): it is kept, but stay armed for the sound that was meant
                    if (n < (int) (0.05 * sr) && recPeak < 0.03) armed = true;
                }
                else
                {
                    n = std::max (64, recLen - std::max (0, quiet - (int) (0.05 * sr)));
                    for (int i = 0; i < 128 && i < n; ++i) audio[n - 1 - i] *= (float) (i / 128.0);   // fade the end
                }
                meta[0] = (float) n;
                meta[1] = (float) recPeak;
                meta[2] = 1.0f;
                ++captures;
                return true;
            }
            return false;
        }

        void write (float* audio, int cap, double x)
        {
            if (recLen >= cap) return;
            audio[recLen++] = (float) x;
            recPeak = std::max (recPeak, std::abs (x));
        }

        double sr = 48000.0, recPeak = 0.0;
        int maxLen = 48000, holdoff = 0, recLen = 0, quiet = 0, held = 0;
        bool onsetNow = false;
        // the clean mode
        bool tidy = false, onFloor = false;
        double ms = 0.0, kMs = 1.0, floorPow = 0.0, chunkMin = 1.0e30, fMin = 0.0, fMax = 0.0;
        std::array<double, 20> chunks {};   // (1e30: not measured yet)
        int chunkLen = 4800, chunkIdx = 0, chunkN = 0, warm = 0;
        Ring pre;
        std::vector<float> scratch;   // (setScratch: the take being recorded)
        std::vector<float> hold;   // input held through blocks without the memory lock
        Env fast, slow, rec;
    };
}
