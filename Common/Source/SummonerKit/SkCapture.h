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

#include "SkDsp.h"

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
            fast.set (sr, 0.0008, 0.03);
            slow.set (sr, 0.03, 0.35);
            rec.set (sr, 0.001, 0.06);
            reset();
        }

        void reset() { armed = recording = false; pre.clear(); holdoff = 0; recLen = 0; }

        void toggle() { armed = ! armed; recording = false; }

        // Feed every input sample. audio: slot 0 of the engine's memory (cap
        // samples); meta: its 3 values (length, peak, flag). Returns true when
        // a recording has just finished and the slot holds the new sound.
        bool process (double x, bool allowed, float* audio, float* meta, int cap)
        {
            pre.push (x);
            const double fe = fast.process (x), se = slow.process (x);
            if (holdoff > 0) --holdoff;
            onsetNow = holdoff <= 0 && fe > 0.008 && fe > se * 1.8;
            if (onsetNow) holdoff = (int) (0.12 * sr);

            if (recording)
            {
                if (! allowed) { recording = false; return false; }
                write (audio, cap, x);
                const double e = rec.process (x);
                if (recLen > (int) (0.1 * sr) && e < std::max (recPeak * 0.006, 2.0e-4)) ++quiet; else quiet = 0;
                // a phrase ends when it has been quiet for a moment, or at the limit
                if (recLen >= std::min (cap, maxLen) || quiet > (int) (0.35 * sr))
                {
                    recording = false;
                    armed = false;
                    const int n = std::max (64, recLen - std::max (0, quiet - (int) (0.05 * sr)));
                    for (int i = 0; i < 128 && i < n; ++i) audio[n - 1 - i] *= (float) (i / 128.0);   // fade the end
                    meta[0] = (float) n;
                    meta[1] = (float) recPeak;
                    meta[2] = 1.0f;
                    ++captures;
                    return true;
                }
                return false;
            }

            if (armed && allowed && onsetNow)
            {
                recording = true;
                recLen = 0; recPeak = 0.0; quiet = 0; rec.v = 0.0;
                const int preN = (int) (0.012 * sr);          // keep the attack
                for (int i = preN - 1; i >= 0; --i) write (audio, cap, pre.readInt (i));
                for (int i = 0; i < 64 && i < recLen; ++i) audio[i] *= (float) (i / 64.0);
            }
            return false;
        }

        // True on the sample an input hit starts (for "Input Hits" triggers).
        bool onset() const { return onsetNow; }

        // 0..1 of the longest recording, for the UI.
        float progress() const { return recording ? (float) std::min (1.0, (double) recLen / std::max (1, maxLen)) : 0.0f; }

        bool armed = false, recording = false;
        int captures = 0;

    private:
        void write (float* audio, int cap, double x)
        {
            if (recLen >= cap) return;
            audio[recLen++] = (float) x;
            recPeak = std::max (recPeak, std::abs (x));
        }

        double sr = 48000.0, recPeak = 0.0;
        int maxLen = 48000, holdoff = 0, recLen = 0, quiet = 0;
        bool onsetNow = false;
        Ring pre;
        Env fast, slow, rec;
    };
}
