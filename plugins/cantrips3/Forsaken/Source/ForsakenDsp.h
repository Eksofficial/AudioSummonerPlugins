#pragma once

// Forsaken's engine (plain C++, no JUCE). The track passes through untouched (the only latency is the ceiling limiter's 1.5 ms
// look-ahead) while its last 1.5 s are remembered. A cancel (the Cancel setting, a MIDI note, the button) stops it between two
// samples and plays an ending (ForsakenVoice.h) from there; then silence until the sound may return (Sound Returns).
// The kept sound (a file or ARM INPUT, stereo) is auditioned in the window through a voice of its own, the track muted meanwhile.

#include "ForsakenVoice.h"
#include "SkSpatial.h"   // (sk::OutMode)

namespace fsk
{
    // ARM: the next thing on the track becomes the kept sound (the kit's sk::Capture, in stereo).
    class StereoCapture
    {
    public:
        bool armed = false, recording = false;
        int captures = 0;
        void prepare (double sampleRate, int longest)
        {
            sr = sampleRate; maxLen = longest;
            preN = (int) (0.012 * sr);
            for (auto& p : pre) p.assign ((size_t) preN, 0.0f);
            for (auto& h : hold) h.assign ((size_t) (0.25 * sr), 0.0f);
            fast.set (sr, 0.0008, 0.03); slow.set (sr, 0.03, 0.35); env.set (sr, 0.001, 0.06);
            reset();
        }
        void reset() { armed = recording = false; preW = held = len = quiet = 0; for (auto& p : pre) std::fill (p.begin(), p.end(), 0.0f); }
        void toggle() { const bool was = armed || recording; armed = ! was; recording = false; held = 0; }
        // true when a take has just ended and the slots hold it (a = slot 0 left, a + cap = slot 1 right)
        bool process (double l, double r, bool allowed, float* a, float* meta, int cap)
        {
            const double x = std::max (std::abs (l), std::abs (r)), fe = fast.process (x), se = slow.process (x);
            const float v[2] = { (float) l, (float) r };
            bool done = false;
            if (recording)
            {
                if (! allowed)
                {
                    if (held < (int) hold[0].size()) { for (int c = 0; c < 2; ++c) hold[c][(size_t) held] = v[c]; ++held; }
                    else { recording = false; held = 0; }
                }
                else
                {
                    for (int i = 0; i < held && ! done; ++i) { const float h[2] = { hold[0][(size_t) i], hold[1][(size_t) i] }; done = take (h, a, meta, cap); }
                    held = 0;
                    if (! done) done = take (v, a, meta, cap);
                }
            }
            else if (armed && allowed && fe > 0.008 && fe > se * 1.8)
            {
                recording = true; len = 0; loud = 0; peak = 0.0; quiet = 0; env.v = 0.0; held = 0;
                for (int i = 0; i < preN; ++i)
                {
                    const size_t k = (size_t) ((preW + i) % preN); const float g = std::min (1.0f, (float) i / 64.0f);
                    const float h[2] = { pre[0][k] * g, pre[1][k] * g }; take (h, a, meta, cap);
                }
                done = take (v, a, meta, cap);
            }
            for (int c = 0; c < 2; ++c) pre[c][(size_t) preW] = v[c];
            if (++preW >= preN) preW = 0;
            return done;
        }
    private:
        bool take (const float* v, float* a, float* meta, int cap)
        {
            const int most = std::min (cap, maxLen);
            if (len < most) { a[len] = v[0]; a[cap + len] = v[1]; ++len; }
            const double m = std::max (std::abs (v[0]), std::abs (v[1]));
            peak = std::max (peak, m);
            if (m > std::max (peak * 0.006, 2.0e-4)) loud = len;
            const double e = env.process (m);
            quiet = len > (int) (0.1 * sr) && e < std::max (peak * 0.006, 2.0e-4) ? quiet + 1 : 0;
            if (len < most && quiet <= (int) (0.35 * sr)) return false;
            recording = armed = false;
            const int n = std::max (64, std::min (len, loud + (int) (0.05 * sr)));   // (50 ms after the last thing heard)
            for (int c = 0; c < 2; ++c)
            {
                for (int i = 0; i < 128 && i < n; ++i) a[c * cap + n - 1 - i] *= (float) i / 128.0f;
                meta[c * 3] = (float) n; meta[c * 3 + 1] = (float) peak; meta[c * 3 + 2] = 1.0f;
            }
            ++captures;
            return true;
        }
        double sr = 48000.0, peak = 0;
        int maxLen = 1, preN = 1, preW = 0, held = 0, len = 0, quiet = 0, loud = 0;
        std::vector<float> pre[2], hold[2];
        sk::Env fast, slow, env;
    };

    // The last kHistory before `at` of a stereo sound, into a voice (silence before its start). The right may be null (mono).
    inline void giveHistory (Voice& v, const Settings& set, const float* L, const float* R, int at)
    {
        const int H = v.historyLength(), want = v.historyNeeded (set), n = std::min (want, std::max (0, at));
        for (int c = 0; c < 2; ++c)
        {
            float* h = v.history (c); const float* src = c == 0 || R == nullptr ? L : R;
            std::fill (h + (H - want), h + (H - n), 0.0f);
            if (n > 0) std::memcpy (h + (H - n), src + (at - n), sizeof (float) * (size_t) n);
        }
    }

    class Dsp
    {
    public:
        static constexpr int SLOTS = 2;                    // the kept sound: left, right
        static constexpr double kMaxSeconds = 20.0;
        static constexpr int kVoices = 3;

        struct View
        {
            bool cancelled = false, ending = false;        // live: cut, and an ending sounding
            int cuts = 0;                                  // live cancels so far
            bool playing = false, playEnding = false;      // the audition: running up to the cut, or in the ending
            float playAt = 0, cutAt = 0;                   // seconds: where it is reading, where the cut is
            float endT = 0;                                // seconds into the ending
            bool armed = false, recording = false, midi = false;
            int memVersion = 0, captures = 0;
            float reduction = 1;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            for (auto& v : voices) v.prepare (sr);
            aud.prepare (sr);
            H = aud.historyLength();
            for (auto& r : ring) r.assign ((size_t) H, 0.0f);
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            capture.prepare (sr, cap);
            lim.prepare (sr, 1.5, 80.0);
            level.set (sr, 0.001, 0.03);
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            derive();
            reset();
        }

        void reset()
        {
            for (auto& r : ring) std::fill (r.begin(), r.end(), 0.0f);
            w = 0; for (auto& v : voices) v.stop();
            aud.stop(); capture.reset(); lim.reset();
            cancelled = false; gate = 1.0; gateStep = 0.0; cuts = 0; lastVoice = 0; midiHeld = 0; wasOn = false; quietN = 0; heardQuiet = false; level.v = 0;
            playing = false; mute = 1.0; outG = outT;
        }

        void regenerate (unsigned int s) { seed = s ? s : 1u; }
        void setOutput (sk::OutMode, double) {}
        int getLatencySamples() const { return lim.latency(); }
        int maxLatencySamples() const { return lim.latency(); }

        void setParams (const float* v)
        {
            if (std::memcmp (prm.data(), v, sizeof (float) * (size_t) kNumParams) == 0) return;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            derive();
        }

        void command (int c)
        {
            if (c == cmdArm) { stopAudition(); capture.toggle(); }
            else if (c == cmdStop) stopAudition();
            else if (c == cmdCancel) cut();
        }
        void event (int type, float a, float b, float)
        {
            if (type != evAudition || capture.recording) return;
            const int len = soundLength();
            if (len < 256) return;
            stopAudition();
            cutPos = cutSample (a, len, sr);
            readPos = b < 0.0f ? 0 : std::max (0, cutPos - (int) (b * sr));
            readFrom = readPos; playing = true;
        }
        void midiEvent (int type, int, int, int d2)
        {
            if (! midiOn) return;
            if (type == 1 && d2 > 0) { ++midiHeld; cut(); }
            else if (type == 2 || (type == 1 && d2 == 0)) midiHeld = std::max (0, midiHeld - 1);
            else if (type == 3) midiHeld = 0;
        }

        // ---- the kept sound (saved with the session) ----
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
            playing = false; aud.stop();
            ++memVersion;
        }
        int soundLength() const { return mMeta.size() < 3 ? 0 : std::max (0, std::min (cap, (int) mMeta[0])); }

        inline void process (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;
            // the Cancel setting: its rising edge cuts
            if (cancelOn != wasOn) { wasOn = cancelOn; if (cancelOn) cut(); }
            if (cancelled) maybeReturn (inL, inR);

            double l = 0.0, r = 0.0;
            if (gate < 1.0 && ! cancelled) gate = std::min (1.0, gate + gateStep);
            if (! cancelled) { l = inL * gate; r = inR * gate; }
            ring[0][(size_t) w] = (float) inL; ring[1][(size_t) w] = (float) inR; if (++w >= H) w = 0;
            for (auto& v : voices) if (v.isActive()) { double a, b; v.process (a, b); l += a; r += b; }

            if ((capture.armed || capture.recording) && capture.process (inL, inR, captureAllowed, mAudio.data(), mMeta.data(), cap)) ++memVersion;

            // the audition stands in for the track
            const bool aOn = playing || aud.isActive();
            const double mt = aOn ? 0.0 : 1.0;
            if (mute != mt) mute = mt > mute ? std::min (1.0, mute + muteStep) : std::max (0.0, mute - muteStep);
            l *= mute; r *= mute;
            if (playing)
            {
                if (readPos >= cutPos)
                {
                    playing = false;
                    giveHistory (aud, now, mAudio.data(), right(), cutPos);
                    aud.start (now, seed, 0, 1.0);
                }
                else
                {
                    const double f = readFrom > 0 ? std::min (1.0, (readPos - readFrom) / (0.004 * sr)) : 1.0;
                    l += mAudio[(size_t) readPos] * f; r += (right() != nullptr ? right()[readPos] : mAudio[(size_t) readPos]) * f;
                    ++readPos;
                }
            }
            if (aud.isActive()) { double a, b; aud.process (a, b); l += a; r += b; }

            outG += (outT - outG) * outC;
            if (std::abs (outT - outG) < 1.0e-6) outG = outT;
            double io[2] = { l * outG, r * outG };
            lim.process (io, 2);
            out[0] = std::isfinite (io[0]) ? io[0] : 0.0; out[1] = std::isfinite (io[1]) ? io[1] : 0.0;
            for (int k = 2; k < 8; ++k) out[k] = 0.0;
        }

        void fillView (View& v) const
        {
            v.cancelled = cancelled; v.ending = false; v.endT = 0;
            for (auto& x : voices) if (x.isActive()) v.ending = true;
            v.cuts = cuts; v.playing = playing; v.playEnding = aud.isActive();
            v.playAt = (float) (readPos / sr); v.cutAt = (float) (cutPos / sr);
            if (aud.isActive()) v.endT = (float) (aud.elapsed() / sr);
            else if (voices[(size_t) lastVoice].isActive()) v.endT = (float) (voices[(size_t) lastVoice].elapsed() / sr);
            v.armed = capture.armed; v.recording = capture.recording; v.midi = midiHeld > 0;
            v.memVersion = memVersion; v.captures = capture.captures;
            v.reduction = (float) lim.gainReduction();
        }

    private:
        const float* right() const { return mMeta.size() >= 6 && mMeta[3] >= mMeta[0] ? mAudio.data() + cap : nullptr; }

        void stopAudition()
        {
            if (playing) { playing = false; giveHistory (aud, now, mAudio.data(), right(), readPos); aud.start (now, seed, 0, 1.0); }   // (stopped in the run-up: it fades below, without a click)
            aud.fadeOut();
        }

        void cut()
        {
            if (cancelled) return;
            cancelled = true; heardQuiet = false; quietN = 0;
            int k = 0; for (int i = 0; i < kVoices; ++i) { if (! voices[(size_t) i].isActive()) { k = i; break; } if (i == kVoices - 1) k = (lastVoice + 1) % kVoices; }
            auto& v = voices[(size_t) k]; lastVoice = k;
            const int want = v.historyNeeded (now), tail = std::min (want, w), head = want - tail;   // (the ring's newest sample is just before w)
            for (int c = 0; c < 2; ++c)
            {
                float* h = v.history (c) + (H - want);
                if (head > 0) std::memcpy (h, ring[c].data() + (H - head), sizeof (float) * (size_t) head);
                if (tail > 0) std::memcpy (h + head, ring[c].data() + (w - tail), sizeof (float) * (size_t) tail);
            }
            v.start (now, seed, cuts, gate);
            cutLevel = v.level(); ++cuts; gate = 0.0;
        }

        void maybeReturn (double l, double r)
        {
            const double e = level.process (std::max (std::abs (l), std::abs (r)));
            bool open = false;
            if (rearm == raReleased) { if (! cancelOn && midiHeld == 0) { open = true; gateStep = 1.0 / (returnS * sr); } }
            else if (rearm == raEnding)
            {
                const auto& v = voices[(size_t) lastVoice];
                if (! v.isActive() || v.inSpace()) { open = true; gateStep = 1.0 / (returnS * sr); }
            }
            else
            {   // quiet for 60 ms, then something new
                const double floor = std::max (3.0e-4, cutLevel * 0.03);
                if (! heardQuiet) { quietN = e < floor ? quietN + 1 : 0; if (quietN > (int) (0.06 * sr)) heardQuiet = true; }
                else if (e > floor * 1.6) { open = true; gateStep = 1.0 / (0.0005 * sr); }
            }
            if (open) { cancelled = false; gate = 0.0; }
        }

        void derive()
        {
            now = Settings::from (prm.data());
            outT = sk::dbToLin (prm[pOutput]);
            lim.setCeiling (sk::dbToLin (std::min (0.0f, prm[pCeiling])));
            rearm = (int) clampd (std::lround (prm[pRearm]), 0, kNumRearm - 1);
            midiOn = prm[pMidi] > 0.5f; if (! midiOn) midiHeld = 0;
            returnS = clampd (prm[pReturn] * 0.001, 0.0005, 1.0);
            cancelOn = prm[pCancel] > 0.5f;
            outC = 1.0 - std::exp (-1.0 / (0.01 * sr)); muteStep = 1.0 / (0.004 * sr);
        }

        double sr = 48000.0;
        unsigned seed = 1u;
        std::array<float, kNumParams> prm {};
        Settings now;
        // live
        std::vector<float> ring[2];
        int H = 0, w = 0, cuts = 0, lastVoice = 0, midiHeld = 0, rearm = 0, quietN = 0;
        std::array<Voice, kVoices> voices;
        bool cancelled = false, cancelOn = false, wasOn = false, midiOn = true, heardQuiet = false;
        double gate = 1, gateStep = 0, returnS = 0.008, cutLevel = 0;
        sk::Env level;
        // the kept sound
        int cap = 0, memVersion = 0, cutPos = 0, readPos = 0, readFrom = 0;
        std::vector<float> mAudio, mMeta;
        StereoCapture capture;
        bool captureAllowed = true, playing = false;
        Voice aud;
        // out
        double outG = 1, outT = 1, outC = 0.01, mute = 1, muteStep = 0.01;
        sk::Limiter lim;
    };
}
