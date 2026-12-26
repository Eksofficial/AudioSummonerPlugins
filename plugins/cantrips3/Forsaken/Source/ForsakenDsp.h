#pragma once

// Forsaken's engine (plain C++, no JUCE). The track passes through untouched (the only latency is the ceiling limiter's 1.5 ms
// look-ahead) while its last 1.5 s are remembered. A cancel (the Cancel setting, a MIDI note, the button) stops it between two
// samples and plays an ending (ForsakenVoice.h) from there; then silence until the sound may return (Sound Returns).
// Every channel of the track (mono, stereo, quad, 5.0, 5.1, 7.1) is passed, cut, ended and brought back on its own, all at the same sample.
// The kept sound (a file or ARM INPUT, stereo) is auditioned in the window through a voice of its own, the track muted meanwhile.

#include "ForsakenVoice.h"
#include "SkSpatial.h"   // (sk::OutMode)
#include "SkLayout.h"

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

    // The engine's memory of the last moments: written twice, so that the last kHistory lies in one piece wherever the writing is.
    // A piece handed out stays untouched for `spare` samples more, by when the voice has its own copy.
    class History
    {
    public:
        void prepare (int history, int spare, int channels) { H = history; N = history + spare; have = 0; for (auto& c : ch) c.clear(); allocate (channels); for (auto& m : sum) m.assign ((size_t) (2 * N), 0.0f); w = 0; }
        void allocate (int channels) { for (; have < std::min (channels, kMaxCh); ++have) ch[have].assign ((size_t) (2 * N), 0.0f); }
        void clear() { for (auto& c : ch) std::fill (c.begin(), c.end(), 0.0f); for (auto& m : sum) std::fill (m.begin(), m.end(), 0.0f); w = 0; }
        void push (const float* x, int n)
        {
            for (int c = 0; c < n; ++c) ch[c][(size_t) w] = ch[c][(size_t) (w + N)] = x[c];
            float m[2]; sums (x, n, m[0], m[1]);
            for (int k = 0; k < 2; ++k) sum[k][(size_t) w] = sum[k][(size_t) (w + N)] = m[k];
            if (++w >= N) w = 0;
        }
        Past last() const
        {
            Past p; const int at = w + N - H;
            for (int c = 0; c < have; ++c) p.ch[c] = ch[c].data() + at;
            for (int k = 0; k < 2; ++k) p.sum[k] = sum[k].data() + at;
            return p;
        }
        int channels() const { return have; }
    private:
        int H = 1, N = 1, w = 0, have = 0;
        std::vector<float> ch[kMaxCh], sum[2];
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
        const float* a = v.history (0); const float* b = v.history (1); float* p = v.historySum (0); float* m = v.historySum (1);
        for (int i = H - want; i < H; ++i) { p[i] = a[i] + b[i]; m[i] = a[i] - b[i]; }
    }

    class Dsp
    {
    public:
        static constexpr int SLOTS = 2;                    // the kept sound: left, right
        static constexpr double kMaxSeconds = 20.0;
        static constexpr int kVoices = 3;
        static constexpr bool kMonoAsStereo = true;        // a mono track is heard on both sides

        struct View
        {
            bool cancelled = false, ending = false;        // live: cut, and an ending sounding
            bool tapped = false;                           // this cut returns by itself after its ending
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
            nch = lastN = limN = 2;                          // (setLayoutMask follows, and makes room for the rest)
            for (auto& v : voices) v.prepare (sr, nch);
            aud.prepare (sr);
            H = aud.historyLength();
            ring.prepare (H, H / Voice::kCopy + 256, nch);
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
            ring.clear(); for (auto& v : voices) v.stop();
            aud.stop(); capture.reset(); lim.reset();
            cancelled = false; gate = 1.0; gateStep = 0.0; cuts = 0; lastVoice = 0; midiHeld = 0; wasOn = false; tapped = tapWanted = false; quietN = 0; heardQuiet = false; level.v = 0;
            playing = false; mute = 1.0; outG = outT;
        }

        void regenerate (unsigned int s) { seed = s ? s : 1u; }
        void setOutput (sk::OutMode m, double) { stereoOut = m == sk::OutMode::stereo || m == sk::OutMode::binaural; }
        // Which speakers the track has (from the kit when a layout is set, never while audio runs: room is made for its channels here, so a
        // stereo track does not pay for eight). Without it the engine is stereo.
        void setLayoutMask (int mask)
        {
            layout.set (mask);
            nch = std::max (nch, std::max (2, layout.nch));
            ring.allocate (nch); for (auto& v : voices) v.allocate (nch);
        }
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
            else if (c == cmdCancel) { tapped = false; cut (lastN); }
            else if (c == cmdTap) tapWanted = true;   // (cut at the next sample, with the settings this block brings)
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
            if (type == 1 && d2 > 0) { ++midiHeld; tapped = false; cut (lastN); }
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

        void process (double inL, double inR, double* out) { const double x[2] = { inL, inR }; processMulti (x, 2, out); }

        // in and out in the kit's order: L R C LFE Ls Rs Lsr Rsr
        void processMulti (const double* in, int numIn, double* out)
        {
            const int n = std::min (numIn < 2 ? 2 : numIn, ring.channels());
            float x[kMaxCh] = {}; double y[kMaxCh] = {}, loud = 0.0;
            for (int c = 0; c < n; ++c) { const double v = in[c < numIn ? c : 0]; x[c] = std::isfinite (v) ? (float) v : 0.0f; loud = std::max (loud, (double) std::abs (x[c])); }
            // the Cancel setting: its rising edge cuts
            if (cancelOn != wasOn) { wasOn = cancelOn; if (cancelOn) { tapped = false; cut (n); } }   // (also takes over a tapped cut, and holds it)
            if (tapWanted) { tapWanted = false; if (! cancelled) { cut (n); tapped = true; } }
            if (cancelled) maybeReturn (loud);

            if (gate < 1.0 && ! cancelled) gate = std::min (1.0, gate + gateStep);
            if (! cancelled) for (int c = 0; c < n; ++c) y[c] = x[c] * gate;
            ring.push (x, n); lastN = n;
            for (auto& v : voices) if (v.isActive()) v.process (y);

            if (capture.armed || capture.recording)
            {   // (what is kept is stereo: the front pair as it is, the others folded into it, the LFE left out)
                double l = x[0], r = x[1];
                if (n > 2) { l += 0.7071 * (x[2] + x[4] + x[6]); r += 0.7071 * (x[2] + x[5] + x[7]); }
                if (capture.process (l, r, captureAllowed, mAudio.data(), mMeta.data(), cap)) ++memVersion;
            }

            // the audition stands in for the track
            const bool aOn = playing || aud.isActive();
            const double mt = aOn ? 0.0 : 1.0;
            if (mute != mt) mute = mt > mute ? std::min (1.0, mute + muteStep) : std::max (0.0, mute - muteStep);
            if (mute != 1.0) for (int c = 0; c < n; ++c) y[c] *= mute;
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
                    y[0] += mAudio[(size_t) readPos] * f; y[1] += (right() != nullptr ? right()[readPos] : mAudio[(size_t) readPos]) * f;
                    ++readPos;
                }
            }
            if (aud.isActive()) aud.process (y);

            if (stereoOut && n > 2)
            {   // a surround track into two speakers
                y[0] += 0.7071 * (y[2] + y[4] + y[6]); y[1] += 0.7071 * (y[2] + y[5] + y[7]);
                for (int c = 2; c < n; ++c) y[c] = 0.0;
            }
            outG += (outT - outG) * outC;
            if (std::abs (outT - outG) < 1.0e-6) outG = outT;
            for (int c = 0; c < n; ++c) y[c] *= outG;
            lim.process (y, limN = std::max (limN, n));
            for (int c = 0; c < 8; ++c) out[c] = c < n && std::isfinite (y[c]) ? y[c] : 0.0;
        }

        void fillView (View& v) const
        {
            v.cancelled = cancelled; v.tapped = cancelled && tapped; v.ending = false; v.endT = 0;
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

        void cut (int channels)
        {
            if (cancelled) return;
            cancelled = true; heardQuiet = false; quietN = 0;
            int k = 0; for (int i = 0; i < kVoices; ++i) { if (! voices[(size_t) i].isActive()) { k = i; break; } if (i == kVoices - 1) k = (lastVoice + 1) % kVoices; }
            auto& v = voices[(size_t) k]; lastVoice = k;
            v.start (now, seed, cuts, gate, ring.last(), channels);
            cutLevel = v.level(); ++cuts; gate = 0.0;
        }

        void maybeReturn (double loud)
        {
            const double e = level.process (loud);
            bool open = false;
            if (tapped || rearm == raEnding)
            {
                const auto& v = voices[(size_t) lastVoice];
                if (! v.isActive() || v.inSpace()) { open = true; gateStep = 1.0 / (returnS * sr); }
            }
            else if (rearm == raReleased) { if (! cancelOn && midiHeld == 0) { open = true; gateStep = 1.0 / (returnS * sr); } }
            else
            {   // quiet for 60 ms, then something new
                const double floor = std::max (3.0e-4, cutLevel * 0.03);
                if (! heardQuiet) { quietN = e < floor ? quietN + 1 : 0; if (quietN > (int) (0.06 * sr)) heardQuiet = true; }
                else if (e > floor * 1.6) { open = true; gateStep = 1.0 / (0.0005 * sr); }
            }
            if (open) { cancelled = false; tapped = false; gate = 0.0; }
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
        History ring;
        sk::Layout layout;
        int H = 0, nch = 2, lastN = 2, limN = 2, cuts = 0, lastVoice = 0, midiHeld = 0, rearm = 0, quietN = 0;
        std::array<Voice, kVoices> voices;
        bool stereoOut = false, cancelled = false, cancelOn = false, wasOn = false, midiOn = true, heardQuiet = false, tapped = false, tapWanted = false;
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
