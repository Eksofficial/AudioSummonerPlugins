#pragma once

// Forsaken's engine (plain C++, no JUCE). The track passes through untouched while its last 1.5 s are remembered. A cancel (the Cancel setting, a MIDI note, the button) stops it between two
// samples and plays an ending (ForsakenVoice.h) from there; then silence until the sound may return (Sound Returns).
// Every channel of the track (mono, stereo, quad, 5.0, 5.1, 7.1) is passed, cut, ended and brought back on its own, all at the same sample.
// Where it cuts (Cut At): Exact, on the very next sample (the only latency is the ceiling limiter's 1.5 ms). Best spot and By itself hear the
// track early: it waits in a delay (Look-ahead) in front of all of the above, which stays as it is, and a cut asked for now goes to the best
// place in that delay (SkCutSpot.h), so never later than it was asked for. Settings travel through the same delay; a cut takes the settings
// of the moment it was asked for. By itself asks on its own: once in every new sound, when it has been heard for a while.
// The kept sound (a file or ARM INPUT, stereo) is auditioned in the window through a voice of its own, the track muted meanwhile.

#include "ForsakenVoice.h"
#include "SkSpatial.h"   // (sk::OutMode)
#include "SkLayout.h"
#include "SkCutSpot.h"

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
            // the look-ahead
            int way = 0, latency = 0;                      // latency: all of it, in samples
            bool waiting = false;                          // By itself: cut, until it has been quiet
            int spots = 0;                                 // cuts placed by the chooser so far; the last of them:
            float asked = 0, chosen = 0, look = 0;         // seconds in the close-up: where it was asked for, where it cut, how far ahead it hears
            std::array<float, 100> close {};               // the sound round it, a peak every 5 ms (half a second)
        };
        static constexpr double kCloseStep = 0.005;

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
            maxLook = (int) std::lround (kLooks[2] * sr);
            for (auto& c : line) c.clear();
            lineHave = 0; allocateLine (nch);
            spot.prepare (sr, kLooks[2]);
            sets.assign (kSets, {});
            peakHop = std::max (1, (int) std::lround (kCloseStep * sr));
            t = 0;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = seen[(size_t) i] = kParams[i].def;
            L = lookFor (seen.data(), sr); way = wayOf (seen.data());
            hear(); derive();
            reset();
        }

        void reset()
        {
            ring.clear(); for (auto& v : voices) v.stop();
            aud.stop(); capture.reset(); lim.reset();
            cancelled = false; gate = 1.0; gateStep = 0.0; cuts = 0; lastVoice = 0; midiHeld = 0; wasOn = false; tapped = tapWanted = false; quietN = 0; heardQuiet = false; level.v = 0;
            playing = false; mute = 1.0; outG = outT;
            fresh = true; dropLook(); spot.clear(); held = heldOut = false; clicked = false; dip = 1.0; wantL = L; posValid = false; sinceStop = 1 << 30; expect = 0;
            floorN = floorAt = 0; floorTop = noise = env = 0.0; startOver(); returnedAt = -1; barrier = t; spots = 0; closeAt = -1;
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
            allocateLine (nch);
        }
        int getLatencySamples() const { return L + lim.latency(); }
        int maxLatencySamples() const { return maxLook + lim.latency(); }
        static int wayOf (const float* p) { return (int) clampd (std::lround (p[pWay]), 0, kNumWays - 1); }
        static int lookFor (const float* p, double sr) { return wayOf (p) == wayExact ? 0 : (int) std::lround (kLooks[(size_t) clampd (std::lround (p[pLook]), 0, 2)] * sr); }
        static int latencyFor (const float* p, double sr) { sk::Limiter l; l.prepare (sr, 1.5, 80.0); return lookFor (p, sr) + l.latency(); }

        void setParams (const float* v)
        {
            if (! fresh && std::memcmp (seen.data(), v, sizeof (float) * (size_t) kNumParams) == 0) return;
            for (int i = 0; i < kNumParams; ++i) seen[(size_t) i] = v[i];
            const int w = wayOf (v), l = lookFor (v, sr);
            hear();
            if (fresh) { fresh = false; way = w; L = wantL = l; }                  // nothing has been heard yet: at once
            if (w != way) { if (way == wayItself) openAlone (t); way = w; startOver(); }
            wantL = l;                                                             // (another look-ahead: a short dip, see turn())
            if (L == 0) { prm = seen; derive(); }
            else
            {   // they reach the engine with the sound that is passing now
                if (setN == kSets) { prm = sets[(size_t) setAt].v; derive(); setAt = (setAt + 1) % kSets; --setN; }
                auto& q = sets[(size_t) ((setAt + setN) % kSets)]; q.at = t; q.v = seen; ++setN;
            }
        }
        // the host's timeline: the 2 ms grid lies on it, and no cut goes back over a jump
        void setPlayhead (long long samplePos, bool valid)
        {
            if (! valid) { if (posValid) sinceStop = 0; posValid = false; return; }
            const bool start = ! posValid;
            if (start || std::abs (samplePos - expect) > 32)
            {
                if (start && sinceStop < L) dropLook();                              // stopped without another sample: what waits is from another place
                spot.clear(); spot.anchor (samplePos); barrier = t;
                if (way == wayItself) { openAlone (t); startOver(); floorAt = floorN = 0; floorTop = noise = 0.0; }   // (and what was the room there says nothing here)
            }
            posValid = true; expect = samplePos;
        }

        void command (int c)
        {
            if (c == cmdArm) { stopAudition(); capture.toggle(); }
            else if (c == cmdStop) stopAudition();
            else if (c == cmdCancel) { if (L > 0) clicked = true; else { tapped = false; cut (lastN, now); } }
            else if (c == cmdOpen) { if (aloneCut) aloneOpen = true; }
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
            if (type == 1 && d2 > 0) { ++midiHeld; if (L > 0) ask (rHold, ! posValid); else { tapped = false; cut (lastN, now); } }
            else if (type == 2 || (type == 1 && d2 == 0)) midiHeld = std::max (0, midiHeld - 1);
            else if (type == 3) midiHeld = 0;
            if (L > 0) letGo();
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
            for (int c = 0; c < n; ++c) { const double v = in[c < numIn ? c : 0]; x[c] = std::isfinite (v) ? (float) v : 0.0f; }
            if (L != wantL || dip < 1.0) turn();
            lastN = n;
            if (L > 0) lookAhead (x, n);
            else
            {   // the Cancel setting: its rising edge cuts
                if (cancelOn != wasOn) { wasOn = cancelOn; if (cancelOn) { tapped = false; cut (n, now); } }   // (also takes over a tapped cut, and holds it)
                if (tapWanted) { tapWanted = false; if (! cancelled) { cut (n, now); tapped = true; } }
            }
            ++t; ++expect; if (sinceStop < (1 << 30)) ++sinceStop;
            for (int c = 0; c < n; ++c) loud = std::max (loud, (double) std::abs (x[c]));
            if (cancelled) maybeReturn (loud);

            if (gate < 1.0 && ! cancelled) gate = std::min (1.0, gate + gateStep);
            if (! cancelled) for (int c = 0; c < n; ++c) y[c] = x[c] * gate;
            ring.push (x, n);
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
                    giveHistory (aud, asSet, mAudio.data(), right(), cutPos);
                    aud.start (asSet, seed, 0, 1.0);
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
            if (dip < 1.0) for (int c = 0; c < n; ++c) y[c] *= dip;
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
            v.way = way; v.latency = getLatencySamples(); v.waiting = cancelled && aloneCut; v.spots = spots;
            if (spots > 0)
            {   // the close-up: from 0.2 s before the cut; what has not been heard yet is still empty
                const long long from = spotAt - (long long) (0.2 * sr);
                v.chosen = 0.2f; v.asked = (float) ((askedAt - from) / sr); v.look = (float) (spotLook / sr);
                if (closeAt < 0) v.close = closed; else closeUp (v.close);
            }
        }

    private:
        const float* right() const { return mMeta.size() >= 6 && mMeta[3] >= mMeta[0] ? mAudio.data() + cap : nullptr; }

        void stopAudition()
        {
            if (playing) { playing = false; giveHistory (aud, asSet, mAudio.data(), right(), readPos); aud.start (asSet, seed, 0, 1.0); }   // (stopped in the run-up: it fades below, without a click)
            aud.fadeOut();
        }

        void cut (int channels, const Settings& with)
        {
            if (cancelled) return;
            cancelled = true; heardQuiet = false; quietN = 0; aloneCut = aloneOpen = false;
            int k = 0; for (int i = 0; i < kVoices; ++i) { if (! voices[(size_t) i].isActive()) { k = i; break; } if (i == kVoices - 1) k = (lastVoice + 1) % kVoices; }
            auto& v = voices[(size_t) k]; lastVoice = k;
            v.start (with, seed, cuts, gate, ring.last(), channels);
            cutLevel = v.level(); ++cuts; gate = 0.0;
        }

        void maybeReturn (double loud)
        {
            const double e = level.process (loud);
            const bool keep = L > 0 ? heldOut : cancelOn || midiHeld > 0;
            bool open = false;
            if (tapped || rearm == raEnding)
            {
                const auto& v = voices[(size_t) lastVoice];
                if (! v.isActive() || v.inSpace()) { open = true; gateStep = 1.0 / (returnS * sr); }
            }
            else if (aloneCut) { if (aloneOpen && ! keep) { open = true; gateStep = 1.0 / (std::min (returnS, 0.004) * sr); } }   // (By itself: its own quiet has passed)
            else if (rearm == raReleased) { if (! keep) { open = true; gateStep = 1.0 / (returnS * sr); } }
            else
            {   // quiet for 60 ms, then something new
                const double floor = std::max (3.0e-4, cutLevel * 0.03);
                if (! heardQuiet) { quietN = e < floor ? quietN + 1 : 0; if (quietN > (int) (0.06 * sr)) heardQuiet = true; }
                else if (e > floor * 1.6) { open = true; gateStep = 1.0 / (0.0005 * sr); }
            }
            if (! open) return;
            if (aloneCut && rearm == raEnding && way == wayItself && in) { done = false; soundAt = t - 1 - L; }    // (After the ending: what comes back is cut again in its turn)
            cancelled = tapped = aloneCut = aloneOpen = false; gate = 0.0; returnedAt = t - 1 - L;
        }

        //======================================================================
        // The look-ahead. t counts the samples taken in; the one that is heard is L behind.
        enum { rHold, rClick, rTap, rAlone, rRelease, rOpen };
        struct Request { long long at = 0, latest = 0, asked = 0; int kind = rHold; Settings with; };
        struct Set { long long at = 0; std::array<float, kNumParams> v {}; };

        void allocateLine (int channels) { for (; lineHave < std::min (channels, kMaxCh); ++lineHave) line[lineHave].assign ((size_t) maxLook, 0.0f); }

        // one sample in, the one from L ago out, and what falls on it
        void lookAhead (float* x, int n)
        {
            if (cancelOn != wasOn) { wasOn = cancelOn; if (cancelOn) ask (rHold, ! posValid); }
            if (clicked) { clicked = false; ask (rClick, true); }
            if (tapWanted) { tapWanted = false; ask (rTap, true); }
            letGo();

            spot.push (x, n);
            double pk = 0.0; for (int c = 0; c < n; ++c) pk = std::max (pk, std::abs (x[c]) * (c == 3 ? 0.01 : 1.0));
            closePk = std::max (closePk, (float) pk);
            if (t % peakHop == peakHop - 1) { peaks[(size_t) ((t / peakHop) % kPeaks)] = closePk; closePk = 0.0f; }
            if (closeAt >= 0 && t >= closeAt) { closeUp (closed); closeAt = -1; }
            if (way == wayItself) alone (pk);

            for (int c = 0; c < n; ++c) std::swap (x[c], line[c][(size_t) lineAt]);
            for (int c = n; c < lineHave; ++c) line[c][(size_t) lineAt] = 0.0f;
            if (++lineAt >= L) lineAt = 0;

            const long long pos = t - L;
            while (setN > 0 && sets[(size_t) setAt].at <= pos) { prm = sets[(size_t) setAt].v; setAt = (setAt + 1) % kSets; --setN; derive(); }
            for (int i = 0; i < askN;)
            {
                const Request q = asks[(size_t) i];
                // the best place may lie in what is still cut: then as soon as the track is back, and at the latest where it was asked for
                const bool cuts_ = q.kind < rRelease;
                if (q.at > pos || (cuts_ && pos < q.latest && (cancelled || gate < 1.0))) { ++i; continue; }
                for (int k = i + 1; k < askN; ++k) asks[(size_t) (k - 1)] = asks[(size_t) k];
                --askN; meet (q, pos, n);
            }
        }
        void meet (const Request& q, long long pos, int n)
        {
            if (q.kind == rRelease) { heldOut = false; return; }
            if (q.kind == rOpen) { aloneOpen = true; return; }
            if (q.kind == rHold) heldOut = true;
            if (q.kind == rTap && cancelled) return;
            if (q.kind == rAlone && cancelled) return;
            const bool made = ! cancelled;
            if (q.kind != rAlone) tapped = false;
            cut (n, q.with);
            if (q.kind == rTap) tapped = true;
            if (q.kind == rAlone) aloneCut = true;
            if (made)
            {
                ++spots; askedAt = q.asked; spotAt = pos; spotLook = L;
                closeAt = pos + (long long) (0.3 * sr) + peakHop;
            }
        }
        void add (long long at, long long latest, long long asked, int kind)
        {
            if (askN == kAsks)
            {   // (far more notes than anyone plays: the oldest gives way)
                if (asks[0].kind == rRelease) heldOut = false;
                if (asks[0].kind == rOpen) aloneOpen = true;
                for (int k = 1; k < askN; ++k) asks[(size_t) (k - 1)] = asks[(size_t) k];
                --askN;
            }
            asks[(size_t) askN++] = { at, latest, asked, kind, asSet };
        }
        // a cut asked for now: the best place that has not been heard yet, not over a jump or the last return
        void ask (int kind, bool early)
        {
            if (kind == rHold) held = true;
            const long long least = std::max (std::max (barrier, returnedAt + (long long) ((returnS + 0.002) * sr)), t - L);
            const int back = spot.choose ((int) std::max (0LL, t - least), early);
            add (t - back, t, t, kind);
            if (way == wayItself) done = true;
        }
        // nothing holds the cut any more
        void letGo()
        {
            if (! held || cancelOn || midiHeld > 0) return;
            held = false; add (t, t, t, rRelease); returnedAt = std::max (returnedAt, t);
        }
        void openAlone (long long at) { add (at, at, at, rOpen); }

        // By itself: is a sound passing, for how long, and where is it cut
        void startOver() { in = done = false; quiet = 0; top = 0.0; }
        void alone (double pk)
        {
            env = std::max (pk, env * envC);
            floorTop = std::max (floorTop, env);
            if (++floorN >= (int) (0.05 * sr))
            {   // the quietest 50 ms of the last 3 s: the room behind the sounds
                floors[(size_t) (floorAt++ % 60)] = (float) floorTop; floorN = 0; floorTop = 0.0;
                if (floorAt >= 6) { float m = 9.0f; for (int i = 0; i < std::min (60, floorAt); ++i) m = std::min (m, floors[(size_t) i]); noise = m; }
                if (floorAt >= 6000) floorAt -= 5940;
            }
            const double floor = in ? std::max (5.0e-4, std::max (top * 0.016, std::min (2.0 * noise, top * 0.1))) : std::max (5.0e-4, 2.0 * noise);
            if (in && top < 0.02 && env > 4.0 * top)
            {   // what was taken for a sound was only the room
                if (done) openAlone (std::max (t - (long long) (0.004 * sr), t - L));
                in = true; done = false; soundAt = t; quiet = 0; top = env;
            }
            else if (! in) { if (env > floor * 1.6) { in = true; done = false; soundAt = t; quiet = 0; top = env; } }
            else
            {
                top = std::max (top, env); quiet = env < floor ? quiet + 1 : 0;
                if (quiet > (int) (kApart * sr)) { if (done) openAlone (t); in = false; top = 0.0; }
            }
            if (! in || done || quiet > (int) (0.1 * sr) + L || t % spot.step() != 0) return;
            const long long due = soundAt + (long long) (seen[pThrough] * sr);
            if (t - L < due || t - L < barrier) return;
            const int back = spot.choose (L, true);                                 // is there nothing better ahead of what is about to be heard?
            if (back >= L - 2 * spot.step() && spot.scoreAt (back) > -20.0f) { done = true; add (t + 1 - back, t + 1 - back, due, rAlone); }
        }

        void closeUp (std::array<float, 100>& to) const
        {
            const long long first = (spotAt - (long long) (0.2 * sr)) / peakHop, now = t / peakHop;
            for (int i = 0; i < 100; ++i) { const long long k = first + i; to[(size_t) i] = k >= 0 && k < now && now - k < kPeaks ? peaks[(size_t) (k % kPeaks)] : 0.0f; }
        }
        // forget what is on its way
        void dropLook()
        {
            for (int c = 0; c < lineHave; ++c) std::fill (line[c].begin(), line[c].end(), 0.0f);
            for (int i = 0; i < askN; ++i) { if (asks[(size_t) i].kind == rRelease) heldOut = false; if (asks[(size_t) i].kind == rOpen) aloneOpen = true; }
            askN = 0; lineAt = 0;
            if (setN > 0) { prm = seen; setN = 0; derive(); }
        }
        // another look-ahead while audio runs: 5 ms down, the delay starts empty, and 5 ms up as the track arrives
        void turn()
        {
            const double step = 1.0 / (0.005 * sr);
            if (L != wantL)
            {
                dip = std::max (0.0, dip - step); if (dip > 0.0) return;
                dropLook(); L = wantL; dipWait = L; heldOut = held = cancelOn || midiHeld > 0; wasOn = cancelOn;
                spot.clear(); barrier = t; startOver(); if (aloneCut) aloneOpen = true; tapWanted = clicked = false;
                if (L == 0) { prm = seen; derive(); }
                dip = 1.0e-9;
            }
            else if (dipWait > 0) --dipWait;
            else dip = std::min (1.0, dip + step);
        }

        // what the settings mean to what comes in: at once
        void hear()
        {
            asSet = Settings::from (seen.data());
            midiOn = seen[pMidi] > 0.5f; if (! midiOn) midiHeld = 0;
            cancelOn = seen[pCancel] > 0.5f;
            envC = std::exp (-1.0 / (0.01 * sr));
        }
        // and to the sound that is heard
        void derive()
        {
            now = Settings::from (prm.data());
            outT = sk::dbToLin (prm[pOutput]);
            lim.setCeiling (sk::dbToLin (std::min (0.0f, prm[pCeiling])));
            rearm = (int) clampd (std::lround (prm[pRearm]), 0, kNumRearm - 1);
            returnS = clampd (prm[pReturn] * 0.001, 0.0005, 1.0);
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
        // the look-ahead
        static constexpr int kAsks = 64, kSets = 2048, kPeaks = 256;
        static constexpr double kApart = 0.4;              // By itself: this much quiet lies between two sounds
        std::array<float, kNumParams> seen {};             // the settings as they come in (prm: as they are heard)
        Settings asSet;
        int way = 0, L = 0, wantL = 0, maxLook = 1, lineAt = 0, lineHave = 0, dipWait = 0;
        std::vector<float> line[kMaxCh];
        sk::CutSpot spot;
        std::array<Request, kAsks> asks {}; int askN = 0;
        std::vector<Set> sets; int setAt = 0, setN = 0;
        long long t = 0, barrier = 0, returnedAt = -1, expect = 0;
        int sinceStop = 1 << 30;
        double dip = 1;
        bool fresh = true, held = false, heldOut = false, clicked = false, posValid = false, aloneCut = false, aloneOpen = false;
        // By itself
        bool in = false, done = false;
        int quiet = 0, floorN = 0, floorAt = 0;
        long long soundAt = 0;
        double top = 0, env = 0, envC = 0.998, floorTop = 0, noise = 0;
        std::array<float, 60> floors {};
        // the last cut, close up
        int peakHop = 240, spots = 0, spotLook = 0;
        long long askedAt = 0, spotAt = 0, closeAt = -1;
        float closePk = 0;
        std::array<float, kPeaks> peaks {};
        std::array<float, 100> closed {};
        // out
        double outG = 1, outT = 1, outC = 0.01, mute = 1, muteStep = 0.01;
        sk::Limiter lim;
    };
}
