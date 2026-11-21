#pragma once

// Tumbler DSP (plain C++): a mechanism made of your own recordings, with a state that remembers how it was operated.
// It never generates a sound: it chooses, times, pitches and layers the recordings you put in its eight slots
// (Click, Pin, Spring, Scrape, Catch, Servo, Jam, Release). An empty slot borrows the nearest loaded one (a Jam from a Catch
// pitched down), so a handful of recordings is enough.
//
//   State     - parts set (pins, wheels, stages, seals, gears), tension (how many are set), wear (every failure adds), jam, open,
//               broken (overwound).
//   Actions   - one at a time, from PICK, WRONG, JIGGLE, SOLVE (the automatic sequencer: it works the mechanism by itself until it
//               opens, breaks or gives up after Persistence attempts) or a hit on the track (Trigger: Input Hits).
//               An attempt succeeds with a chance of Skill x (1 - 0.55 wear): it sets the next part (and the spring tightens: the
//               clicks and springs rise in pitch). It fails as a slip (the last set parts come undone, or in a Safe every wheel),
//               a wrong setting (a dull catch and a part undone) or a jam (needs struggling free: JIGGLE, or luck). Every failure wears
//               it: looser (pitch, level, timing vary more), duller (low-pass 16 kHz down to 3.5 kHz), fails more.
//               With every part set the next action turns it: it opens. Another action on an open mechanism overwinds it: it breaks.
//   Templates - decide which recordings play and how an attempt is built (a scrape, a run of ticks, a catch and a slide, a servo).
//   Same seed, same sequence, sample for sample.
// No allocation in process().

#include "SkDsp.h"
#include "SkCapture.h"
#include "SkSpatial.h"
#include "TumblerParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace tmb
{
    enum Action { aIdle = 0, aAttempt, aSet, aSlip, aWrong, aJam, aFree, aStruggle, aTurn, aOpen, aOverwind, aBroken };

    class Dsp
    {
    public:
        static constexpr int SLOTS = kSlots;
        static constexpr double kMaxSeconds = 3.0;
        static constexpr int kVoices = 24, kEvents = 64;

        struct View
        {
            std::array<bool, 8> set {};
            int parts = 5, nSet = 0, action = aIdle, actions = 0, attempts = 0, armed = -1, captures = 0, memVersion = 0;
            float tension = 0, wear = 0, activity = 0;
            bool jam = false, open = false, broken = false, auto_ = false, recording = false;
            std::array<float, kSlots> slotLevel {};
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            capture.prepare (sr, kMaxSeconds);
            limiter.prepare (sr);
            cOut = sk::timeCoef (0.010, sr);
            fastDecay = std::exp (-1.0 / (0.004 * sr)); slowUp = 1.0 - std::exp (-1.0 / (0.040 * sr)); slowDown = 1.0 - std::exp (-1.0 / (0.060 * sr));
            last.fill (-1.0e9f);
            dirty = true;
            reset();
        }

        void reset()
        {
            for (auto& v : voice) v = Voice();
            evN = 0; limiter.reset(); capture.reset(); armSlot = -1;
            fast = slow = 0.0; dead = 0; pickQ = 0;
            outG = tOut; nowS = 0; fresh();
        }

        // a new mechanism (the same seed gives the same sequence)
        void fresh()
        {
            set.fill (false); nSet = 0; wear = 0.0; jam = open = broken = false; attempts = 0; struggles = 0;
            autoOn = false; busyUntil = nowS; action = aIdle; actionCount = 0;
            rng = hash ((uint32_t) prm[pSeed] * 2654435761u + 99u);
        }

        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return limiter.latency(); }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}

        void command (int c)
        {
            if (c >= 0 && c < SLOTS)
            {   // ARM INPUT into slot c; again to cancel
                if (capture.armed && armSlot == c) { capture.toggle(); armSlot = -1; }
                else { armSlot = c; if (! capture.armed) capture.toggle(); }
            }
            else if (c == cmdPick) { if (pickQ < 2) ++pickQ; }
            else if (c == cmdSolve) { if (open || broken) fresh(); autoOn = true; attemptsLeft = (int) prm[pPersist]; struggles = 0; }
            else if (c == cmdWrong) wrongQ = true;
            else if (c == cmdJiggle) jiggleQ = true;
            else if (c == cmdReset) { for (auto& v : voice) v = Voice(); evN = 0; fresh(); }
        }

        void setTransport (double, double, bool playing)
        {
            if (playing && ! wasPlaying && prm[pStart] > 0.5f) { for (auto& v : voice) v = Voice(); evN = 0; fresh(); command (cmdSolve); }
            wasPlaying = playing;
        }

        // ---- the recordings (saved with the session) ----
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
        // for the exports: the packed memory of the processor (audio = slots one after another; meta = [rate, slots, (length, peak, flag) each])
        void loadPacked (const std::vector<float>& audio, const std::vector<float>& meta)
        {
            std::fill (mAudio.begin(), mAudio.end(), 0.0f); std::fill (mMeta.begin(), mMeta.end(), 0.0f);
            if (meta.size() < 2) return;
            const double ratio = meta[0] > 1000.0f ? (double) meta[0] / sr : 1.0;
            size_t off = 0;
            for (int s = 0; s < std::min ((int) meta[1], SLOTS) && (size_t) (2 + s * 3 + 2) < meta.size(); ++s)
            {
                const int len = (int) meta[(size_t) (2 + s * 3)];
                if (off + (size_t) len > audio.size()) break;
                const int outLen = std::min (cap, (int) (len / ratio));
                if (outLen > 0) sk::resampleSinc (audio.data() + off, len, ratio, mAudio.data() + (size_t) s * (size_t) cap, outLen);
                mMeta[(size_t) (s * 3)] = (float) outLen; mMeta[(size_t) (s * 3 + 1)] = meta[(size_t) (3 + s * 3)]; mMeta[(size_t) (s * 3 + 2)] = outLen > 0 ? 1.0f : 0.0f;
                off += (size_t) len;
            }
        }

        // done: nothing is playing and nothing is going to (for the exports)
        bool idle() const
        {
            if (autoOn || nowS < busyUntil || evN > 0) return false;
            for (const auto& v : voice) if (v.len > 0) return false;
            return true;
        }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            dirty = false;
            if (v[pSeed] != prm[pSeed]) rng = hash ((uint32_t) v[pSeed] * 2654435761u + 99u);   // another seed, another sequence
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            tpl = std::clamp ((int) std::lround (v[pTemplate]), 0, 4);
            parts = std::clamp ((int) std::lround (v[pParts]), 3, 8);
            tOut = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            sensK = 3.6 - 2.2 * v[pSens] * 0.01;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if ((capture.armed || capture.recording) && armSlot >= 0
                && capture.process (0.5 * (inL + inR), captureAllowed, mAudio.data() + (size_t) armSlot * (size_t) cap, mMeta.data() + (size_t) armSlot * 3, cap))
            { ++memVersion; armSlot = -1; }

            if (prm[pTrigger] > 0.5f) detect (0.5 * (inL + inR));

            // the sequencer: one action at a time
            if (nowS >= busyUntil)
            {
                if (wrongQ) { wrongQ = false; act (true); }
                else if (jiggleQ) { jiggleQ = false; unjam (true); }
                else if (pickQ > 0) { --pickQ; act (false); }
                else if (autoOn)
                {
                    if (open || broken || attemptsLeft <= 0 || struggles > 6) autoOn = false;
                    else act (false);
                }
            }
            // sounds that are due
            for (int i = 0; i < evN;)
            {
                if (ev[(size_t) i].t <= nowS) { startVoice (ev[(size_t) i]); ev[(size_t) i] = ev[(size_t) --evN]; }
                else ++i;
            }

            double l = 0.0, r = 0.0;
            for (auto& v : voice)
            {
                if (v.len <= 0) continue;
                const double u = (double) v.age;
                double e = 1.0;
                if (u < (double) v.fadeIn) e = u / (double) v.fadeIn;
                const double rem = (double) (v.len - v.age);
                if (rem < (double) v.fadeOut) e = std::min (e, rem / (double) v.fadeOut);
                const double rp = v.pos + v.inc * u;
                const double s = hermite (v.base, v.slotLen, rp);
                v.lp += v.lpA * (s - v.lp);
                const double y = v.lp * e * v.gain;
                l += y * v.panL; r += y * v.panR;
                level[(size_t) v.slot] = std::max (level[(size_t) v.slot], (float) std::abs (y));
                if (++v.age >= v.len || rp >= (double) v.slotLen - 2.0) v.len = 0;
            }
            for (auto& x : level) x *= 0.9996f;
            ++nowS;

            const double dry = prm[pDry] * 0.01;
            outG += (tOut - outG) * (1.0 - cOut);
            double io[2] = { (l + dry * inL) * outG, (r + dry * inR) * outG };
            limiter.process (io, 2);
            out[0] = std::isfinite (io[0]) ? io[0] : 0.0; out[1] = std::isfinite (io[1]) ? io[1] : 0.0;
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
        }

        void fillView (View& vw) const
        {
            for (int k = 0; k < 8; ++k) vw.set[(size_t) k] = set[(size_t) k];
            vw.parts = parts; vw.nSet = nSet; vw.tension = (float) tensionNow(); vw.wear = (float) wear;
            vw.jam = jam; vw.open = open; vw.broken = broken; vw.auto_ = autoOn;
            vw.action = action; vw.actions = actionCount; vw.attempts = attempts;
            vw.armed = capture.armed || capture.recording ? armSlot : -1; vw.recording = capture.recording;
            vw.captures = capture.captures; vw.memVersion = memVersion;
            vw.slotLevel = level;
            vw.activity = (float) std::max (0.0, 1.0 - (double) (nowS - lastActS) / (0.25 * sr));
        }

    private:
        struct Voice { int slot = 0, len = 0, age = 0, fadeIn = 1, fadeOut = 1, slotLen = 0; const float* base = nullptr; double pos = 0, inc = 1, gain = 0, panL = 0.7, panR = 0.7, lp = 0, lpA = 1; };
        struct Ev { int64_t t = 0; int role = 0; double gain = 1, pitch = 1, lenMs = 0, lpHz = 16000, pan = 0.5; };

        static uint32_t hash (uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
        double rnd() { rng = rng * 1664525u + 1013904223u; return (double) (rng >> 8) * (1.0 / 16777216.0); }
        static double hermite (const float* b, int n, double p)
        {
            const int i = (int) p; const double f = p - i;
            auto at = [&] (int k) { return k < 0 || k >= n ? 0.0 : (double) b[k]; };
            const double y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }

        double tensionNow() const { return parts > 0 ? (double) nSet / (double) parts : 0.0; }

        // ---- the track's hits (Trigger: Input Hits) ----
        void detect (double m)
        {
            const double a = std::abs (m);
            fast = std::max (a, fast * fastDecay);
            const bool hit = fast > sensK * slow + 0.004;
            slow += (fast - slow) * (fast > slow ? slowUp : slowDown);
            if (dead > 0) { --dead; return; }
            if (hit) { dead = (int) (0.05 * sr); if (pickQ < 2) ++pickQ; }
        }

        // ---- a sound, scheduled ms from now (jittered by looseness) ----
        void play (int role, double ms, double gain, double pitch, double lenMs = 0.0)
        {
            if (evN >= kEvents) return;
            const double L = std::min (1.5, prm[pLoose] * 0.01 * (1.0 + 1.5 * wear));
            const double jitter = (rnd() * 2.0 - 1.0) * 3.0 * L;
            Ev e; e.t = nowS + (int64_t) std::max (0.0, (ms + jitter) * 0.001 * sr); e.role = role; e.gain = gain; e.pitch = pitch; e.lenMs = lenMs;
            ev[(size_t) evN++] = e;
        }

        // which slot plays a role: its own, else the nearest loaded one (with a pitch change); -1 = none
        int resolve (int role, double& mul) const
        {
            static const int fb[kSlots][3] = { { rPin, rCatch, rSpring }, { rClick, rCatch, rSpring }, { rScrape, rClick, rPin }, { rServo, rSpring, rClick }, { rClick, rPin, rJam }, { rScrape, rSpring, rClick }, { rCatch, rClick, rPin }, { rCatch, rClick, rJam } };
            static const double fm[kSlots][3] = { { 1.0, 1.3, 1.4 }, { 1.0, 1.0, 1.2 }, { 1.0, 1.5, 1.0 }, { 1.0, 1.0, 1.0 }, { 0.75, 0.75, 0.7 }, { 1.0, 1.0, 1.0 }, { 0.7, 0.5, 0.5 }, { 0.85, 0.7, 1.1 } };
            mul = 1.0;
            if (has (role)) return role;
            for (int k = 0; k < 3; ++k) if (has (fb[role][k])) { mul = fm[role][k]; return fb[role][k]; }
            for (int s = 0; s < SLOTS; ++s) if (has (s)) return s;
            return -1;
        }
        bool has (int s) const { return mMeta[(size_t) (s * 3)] > 64.0f && mMeta[(size_t) (s * 3 + 2)] > 0.5f; }

        void startVoice (const Ev& e)
        {
            double mul = 1.0; const int slot = resolve (e.role, mul);
            if (slot < 0) return;
            Voice* vp = nullptr;
            for (auto& v : voice) if (v.len <= 0) { vp = &v; break; }
            if (vp == nullptr) return;
            Voice& v = *vp;
            const int n = (int) mMeta[(size_t) (slot * 3)];
            const double peak = std::max (0.02, (double) mMeta[(size_t) (slot * 3 + 1)]);
            const double L = std::min (1.5, prm[pLoose] * 0.01 * (1.0 + 1.5 * wear));
            double pitch = e.pitch * mul * (1.0 + (rnd() * 2.0 - 1.0) * (0.015 + 0.05 * L));
            if (e.role == rClick || e.role == rPin || e.role == rSpring) pitch *= std::pow (2.0, tensionNow() * prm[pTension] * 0.01 * 0.5);
            double gain = e.gain * std::min (4.0, 0.7 / peak) * std::pow (10.0, (rnd() * 2.0 - 1.0) * (1.0 + 3.0 * L) / 20.0);
            const double pan = std::clamp (0.5 + (rnd() * 2.0 - 1.0) * 0.18 * (1.0 + L), 0.0, 1.0);
            v.slot = slot; v.base = mAudio.data() + (size_t) slot * (size_t) cap; v.slotLen = n; v.age = 0; v.lp = 0.0;
            double inc = pitch; int frames;
            if (e.lenMs > 0.0)
            {   // a stretch of the recording, this long: a window of it, or all of it sped or slowed to fit
                const double want = e.lenMs * 0.001 * sr;
                if ((double) n >= want * inc) { frames = (int) want; v.pos = rnd() * ((double) n - want * inc - 2.0); }
                else { frames = (int) want; inc = std::clamp ((double) n / want, 0.5, 2.0) * (e.role == rServo ? pitch : 1.0); v.pos = 0.0; frames = std::min (frames, (int) ((double) n / inc)); }
            }
            else { frames = std::min ((int) ((double) n / inc), (int) (1.5 * sr)); v.pos = 0.0; }
            v.inc = inc; v.len = std::max (16, frames);
            v.fadeIn = std::max (2, (int) (0.002 * sr)); v.fadeOut = std::min (std::max (4, (int) (0.012 * sr)), v.len / 2);
            v.gain = gain; v.panL = std::cos (pan * 1.5707963267949); v.panR = std::sin (pan * 1.5707963267949);
            const double cut = std::min (e.lpHz, 16000.0 * std::pow (0.22, wear));
            v.lpA = 1.0 - std::exp (-2.0 * 3.14159265358979 * std::min (cut, 0.45 * sr) / sr);
            lastActS = nowS;
        }

        // ---- the actions ----
        void busy (double ms) { busyUntil = nowS + (int64_t) ((ms + prm[pPace]) * 0.001 * sr); ++actionCount; }
        void setAction (int a) { action = a; }

        void act (bool forceFail)
        {
            if (broken) { setAction (aBroken); return; }
            if (open) { overwind(); return; }
            if (jam) { unjam (false); return; }
            if (nSet >= parts) { turn(); return; }
            attempt (forceFail);
        }

        void attempt (bool force)
        {
            ++attempts; if (autoOn) --attemptsLeft;
            const double skill = prm[pSkill] * 0.01;
            const double pOk = std::clamp (skill * (1.0 - 0.55 * wear) + 0.02, 0.03, 0.98);
            const bool ok = ! force && rnd() < pOk;
            // the part it goes for: any unset one in a Lock, in order elsewhere
            int idx = -1;
            if (tpl == 0) { int k = (int) (rnd() * (double) (parts - nSet)); for (int i = 0; i < parts; ++i) if (! set[(size_t) i] && k-- == 0) { idx = i; break; } }
            else for (int i = 0; i < parts; ++i) if (! set[(size_t) i]) { idx = i; break; }
            double t = 0.0;
            const bool failServo = ! ok && (tpl == 3 || tpl == 4);
            switch (tpl)
            {
                case 0: { const double d = 140.0 + rnd() * 200.0; play (rScrape, 0.0, 0.8, 1.0, d); t = d; break; }
                case 1: { const int n = 4 + (int) (rnd() * 5.0); for (int k = 0; k < n; ++k) { play (rClick, t, 0.45 + (k == n - 1 ? 0.3 : 0.0), 1.0 + 0.015 * k); t += 55.0 + rnd() * 25.0; } break; }
                case 2: { play (rCatch, 0.0, 0.7, 1.0); play (rServo, 40.0, 0.6, 1.0, 220.0); t = 260.0; break; }
                default: { const double d = (failServo ? 0.55 : 1.0) * (tpl == 3 ? 450.0 : 300.0 + rnd() * 150.0); play (rServo, 0.0, 0.7, 0.9 + 0.2 * rnd(), d); t = d; break; }
            }
            if (ok)
            {
                set[(size_t) idx] = true; ++nSet;
                if (tpl == 0) { play (rPin, t, 0.9, 1.0); play (rSpring, t + 10.0, 0.4, 1.0, 120.0); }
                else if (tpl == 1) play (rCatch, t, 0.9, 1.0);
                else if (tpl == 2) play (rClick, t, 0.9, 1.0);
                else if (tpl == 3) { play (rClick, t, 0.9, 1.0); play (rCatch, t + 30.0, 0.5, 1.1); }
                else play (rCatch, t, 0.9, 1.0);
                setAction (aSet); busy (t + 80.0);
                return;
            }
            // a failure: it wears, and goes one of three ways
            wear = std::min (1.0, wear + prm[pWear] * 0.01 * 0.12);
            const double r = rnd();
            const bool resetsAll = tpl == 1;
            const bool unsets = tpl != 3;
            if (r < 0.55 || resetsAll)
            {   // a slip
                if (resetsAll) { play (rScrape, t, 0.8, 0.9, 380.0); for (auto& b : set) b = false; nSet = 0; t += 380.0; }
                else
                {
                    play (tpl == 0 ? rPin : rJam, t, 0.7, 0.85); play (rCatch, t + 40.0, 0.35, 0.8);
                    if (unsets && nSet > 0 && rnd() < 0.5 + 0.4 * wear) unset();
                }
                setAction (aSlip); busy (t + 100.0);
            }
            else if (r < 0.85)
            {   // a wrong setting
                play (rCatch, t, 0.85, 0.78); if (unsets && nSet > 0) unset();
                setAction (aWrong); busy (t + 100.0);
            }
            else
            {   // a jam
                play (rJam, t, 1.0, 1.0); jam = true; struggles = 0;
                setAction (aJam); busy (t + 160.0);
            }
        }

        void unset() { int k = (int) (rnd() * (double) nSet); for (int i = 0; i < parts; ++i) if (set[(size_t) i] && k-- == 0) { set[(size_t) i] = false; --nSet; return; } }

        // working a jam free: luck, or JIGGLE for sure
        void unjam (bool sure)
        {
            if (! jam) { if (sure) { play (rScrape, 0.0, 0.4, 1.0, 120.0); setAction (aStruggle); busy (160.0); } return; }
            ++struggles;
            play (rScrape, 0.0, 0.6, 1.0, 120.0); play (rJam, 140.0, 0.5, 0.9);
            const double skill = prm[pSkill] * 0.01;
            if (sure || rnd() < skill * 0.5 * (1.0 - 0.5 * wear) + 0.1)
            { play (rCatch, 280.0, 0.8, 1.0); jam = false; struggles = 0; setAction (aFree); busy (330.0); }
            else { setAction (aStruggle); busy (260.0); }
        }

        // every part set: it turns, and opens
        void turn()
        {
            double d = 700.0;
            switch (tpl)
            {
                case 0: play (rSpring, 0.0, 0.8, 1.2, 300.0); play (rCatch, 220.0, 0.9, 1.0); play (rRelease, 480.0, 1.0, 1.0); d = 700.0; break;
                case 1: play (rServo, 0.0, 0.7, 1.0, 400.0); play (rCatch, 420.0, 1.0, 0.6); play (rRelease, 600.0, 1.0, 1.0); d = 800.0; break;
                case 2: play (rServo, 0.0, 0.7, 1.0, 500.0); play (rSpring, 520.0, 0.7, 1.0, 200.0); play (rRelease, 760.0, 1.0, 1.0); d = 900.0; break;
                case 3: play (rServo, 0.0, 0.8, 1.0, 900.0); play (rCatch, 920.0, 0.9, 1.0); play (rRelease, 1100.0, 1.0, 1.0); d = 1300.0; break;
                default: play (rServo, 0.0, 0.8, 1.0, 800.0); play (rSpring, 800.0, 0.7, 1.0); play (rRelease, 1000.0, 1.0, 1.0); d = 1200.0; break;
            }
            open = true; setAction (aOpen); busy (d);
        }

        // one more turn of an open mechanism: the spring is overwound and something gives
        void overwind()
        {
            play (rSpring, 0.0, 0.8, 1.2, 160.0); play (rSpring, 150.0, 0.9, 1.4, 160.0); play (rSpring, 300.0, 1.0, 1.6, 160.0);
            play (rScrape, 450.0, 0.8, 1.0, 250.0); play (rJam, 700.0, 1.0, 0.6); play (rCatch, 760.0, 0.7, 0.7);
            broken = true; setAction (aOverwind); busy (900.0);
        }

        // ------------------------------------------------------------------------------------------------------
        double sr = 48000.0;
        std::array<float, kNumParams> prm {}, last {};
        bool dirty = true, wasPlaying = false, captureAllowed = true;
        int tpl = 0, parts = 5, cap = 144000, armSlot = -1;
        double tOut = 1.0, outG = 1.0, cOut = 0.99, sensK = 2.4;
        std::vector<float> mAudio, mMeta;
        int memVersion = 0;
        sk::Capture capture;
        sk::Limiter limiter;
        // the mechanism
        std::array<bool, 8> set {};
        int nSet = 0, attempts = 0, struggles = 0, attemptsLeft = 30, action = aIdle, actionCount = 0, pickQ = 0;
        double wear = 0.0;
        bool jam = false, open = false, broken = false, autoOn = false, wrongQ = false, jiggleQ = false;
        int64_t nowS = 0, busyUntil = 0, lastActS = -1000000;
        uint32_t rng = 1u;
        std::array<Ev, kEvents> ev {};
        int evN = 0;
        std::array<Voice, kVoices> voice {};
        std::array<float, kSlots> level {};
        // the track's hits
        double fast = 0.0, slow = 0.0, fastDecay = 0.9995, slowUp = 0.0005, slowDown = 0.0003;
        int dead = 0;
    };
}
