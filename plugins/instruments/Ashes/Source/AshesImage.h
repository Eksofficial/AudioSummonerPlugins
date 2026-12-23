#pragma once

// AFTERIMAGE (plain C++, no JUCE, nothing allocated after prepare()): pictures of a sound, played back as tones.
//
// On every tick of its clock it takes a snapshot of the last moments of the input: the loudest sine tones in it (up to 33,
// with their place between left and right) and the noise the tones do not explain (10 bands). A bank of oscillators plays
// the snapshot, and each one smears into the next: a tone fades in or out where it is, or slides to the nearest new one
// (Glide). The snapshots then go round an echo of up to eight repeats; every repeat keeps fewer tones, the most telling
// first (loud, and well apart), so a sound decays into a chord. Our own design, after the idea of the Rossum Panharmonium.
//
// Time: a snapshot is taken on the exact sample of the clock and heard kLag samples later (the work is spread over them).
// Its window is 2048 samples (4096 below 640 Hz) at 44.1 / 48 kHz, twice and four times that at 96 / 192 kHz.

#include "AshesEngine.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace ash
{
    constexpr int kIT = 33;                 // tones in a snapshot
    constexpr int kIS = 66;                 // oscillators in a layer (a snapshot and the one it replaces)
    constexpr int kIR = 8;                  // repeats
    constexpr int kIL = kIR + 1;            // layers: the image and its repeats
    constexpr int kIV = 8;                  // notes that can play the image
    constexpr int kIN = 10;                 // noise bands
    constexpr int kIHist = 4096;            // snapshots remembered for the repeats
    constexpr int kLag = 64;                // samples from the clock to the sound
    constexpr int kIC = 32;                 // the longest run rendered at once

    // Everything the parameters say, in the engine's units.
    struct ImageSet
    {
        int clock = 0;                      // 0 Free, 1 Hits, 2.. a division of the beat
        double sliceMs = 120.0, smearMs = 300.0, glide = 0.0, fadeMs = 0.0;   // fadeMs 0: an image holds until the next
        int tones = kIT, wave = 0, echoClock = 0;
        bool freeze = false;
        double warp = 0.0, shift = 0.0, spread = 0.0;
        double echo = 0.0, echoMs = 400.0, loss = 0.5, climb = 0.0;
        double hits = 0.0, breath = 0.0, low = 40.0, high = 16000.0;
        int notes = 0;                      // 0 the notes are not for the image, 1 they tune it, 2 they play it
        double attack = 0.004, decay = 0.6, sustain = 1.0, release = 0.25, velocity = 0.6;
    };
    // beats of a division; the clock's list has Free and Hits before them, the echo's has Free
    constexpr int kDivs = 11;
    inline double divBeats (int d)
    {
        static const double b[kDivs] = { 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 2.0, 4.0 };
        return b[(size_t) std::clamp (d, 0, kDivs - 1)];
    }

    struct Snapshot
    {
        long long at = 0;                   // the sample it is heard from
        int n = 0;                          // tones, the most telling first
        float power = 0.0f;                 // mean square of the sound it was taken from (inside Lowest..Highest, both sides added)
        std::array<float, kIT> st {}, l {}, r {};   // note number (69 = 440 Hz), level left and right (peak)
        std::array<float, kIN> noise {};    // rms per band
    };

    class Afterimage
    {
    public:
        struct View
        {
            struct Lay { int n = 0, tones = 0; float gain = 0.0f; std::array<float, kIT> st {}, a {}; };
            std::array<Lay, kIL> lay {};
            int snaps = 0, hits = 0, held = 0, voices = 0;
            float in = 0.0f, out = 0.0f, breath = 0.0f, toNext = 0.0f;
            bool have = false, frozen = false;
        };

        void prepare (double sampleRate, const SineTable& sineTable)
        {
            sr = sampleRate; sine = &sineTable;
            nLong = sr > 150000.0 ? 16384 : (sr > 70000.0 ? 8192 : 4096); nShort = nLong / 2;
            fftL.prepare (nLong); fftS.prepare (nShort);
            re.assign ((size_t) nLong, 0.0); im.assign ((size_t) nLong, 0.0);
            winL = hann (nLong); winS = hann (nShort);
            for (auto& v : specL) v.assign ((size_t) nLong / 2 + 1, 0.0f);
            for (auto& v : specS) v.assign ((size_t) nShort / 2 + 1, 0.0f);
            ringN = nLong * 2; ringL.assign ((size_t) ringN, 0.0f); ringR.assign ((size_t) ringN, 0.0f);
            hist.assign ((size_t) kIHist, Snapshot {});
            // the richer waves: a few harmonics, each table at the power of the sine
            const std::vector<std::pair<int, double>> mix[3] = {
                { { 1, 1.0 }, { 3, 0.42 }, { 5, 0.24 }, { 7, 0.12 } },
                { { 1, 1.0 }, { 2, 0.62 }, { 3, 0.45 }, { 4, 0.33 }, { 5, 0.26 }, { 6, 0.2 }, { 7, 0.16 }, { 8, 0.12 } },
                { { 1, 1.0 }, { 4, 0.55 }, { 9, 0.28 } } };
            for (int w = 0; w < 3; ++w)
            {
                double p = 0.0; for (auto& h : mix[w]) p += h.second * h.second;
                topHarm[(size_t) w] = mix[w].back().first;
                for (int i = 0; i <= kSineN; ++i)
                {
                    double s = 0.0; for (auto& h : mix[w]) s += h.second * std::sin (kTwoPi * h.first * i / kSineN);
                    table[(size_t) w].t[(size_t) i] = (float) (s / std::sqrt (p));
                }
            }
            for (int b = 0; b < kIN; ++b)
            {
                nBp[(size_t) b].set (nCentre (b), 2.2, sr);
                BpState s; sk::Rng q; q.seed (91u + (unsigned) b); double e = 0.0; const int n = 12000;
                for (int i = 0; i < n + 1500; ++i) { const float y = s.run (nBp[(size_t) b], (float) q.bip()); if (i >= 1500) e += (double) y * y; }
                nNorm[(size_t) b] = (float) (1.0 / std::sqrt (e / n + 1.0e-20));
            }
            cFast = std::exp (-1.0 / (0.010 * sr)); cSlow = std::exp (-1.0 / (0.060 * sr));
            cGateUp = 1.0 - std::exp (-1.0 / (0.0004 * sr)); cGateDn = 1.0 - std::exp (-1.0 / (0.022 * sr));
            seed (seedV); reset();
        }

        void seed (unsigned int s) { seedV = s; }
        // held: with nothing to hold yet, Freeze waits for a sound and for it to stop growing (caught)
        bool frozen() const { return set.freeze && caught && cur.n > 0; }

        // Everything back to the start. The picture stays only if it is frozen (then it is played again from here).
        void reset()
        {
            now = 0; chunkAt = chunkLen = 0; sinceSnap = 0.0; snapAt = -1; lastIdx = -(1LL << 60); hitAt = -1; hitWait = 0; quiet = 0;
            stage = 0; histN = 0; relaunch = addCur = false;
            std::fill (ringL.begin(), ringL.end(), 0.0f); std::fill (ringR.begin(), ringR.end(), 0.0f); ringPos = 0;
            for (auto& l : lay) { l = Layer {}; }
            for (int v = 0; v <= kIV; ++v)
                for (int k = 0; k < kIL; ++k)
                    for (int i = 0; i < kIS; ++i) phase[(size_t) v][(size_t) k][(size_t) i] = hash ((std::uint32_t) (v * 7919 + k * 263 + i));
            for (auto& v : voice) v = Voice {};
            noteCount = 0; clockNote = 0; drone = set.notes == 2 ? 0.0 : 1.0;
            envFast = envSlow = gate = 0.0; inLevel = outLevel = 0.0f; snaps = hitsSeen = 0;
            for (auto& s : nState) for (auto& b : s) b = {};
            warp = set.warp; shift = set.shift + moveBend; noteBend = bend; spread = set.spread; climb = set.climb; hitGain = set.hits * 1.5; breath = set.breath; alive = frozen() ? 0.0 : 1.0;
            rng.seed (seedV * 69069u + 5u);
            if (frozen()) relaunch = true;
            else { cur = {}; caught = false; publish(); }
        }

        void setParams (const ImageSet& s)
        {
            if (stagedPending.load (std::memory_order_acquire)) { cur = staged; stagedPending.store (false, std::memory_order_release); publish(); relaunch = addCur = caught = true; }
            // a held picture follows Tones and Loss too
            if (s.freeze && frozen() && (s.tones != set.tones || s.loss != set.loss)) relaunch = true;
            if (s.clock != set.clock) { lastIdx = -(1LL << 60); }
            if (s.freeze && ! set.freeze) caught = cur.n > 0;
            set = s;
        }
        void setTransport (double bpmNow, double ppqNow, bool isPlaying)
        {
            bpm = std::clamp (bpmNow, 10.0, 999.0); ppq = ppqNow; ppqCount = 0;
            if (isPlaying && ! playing) lastIdx = -(1LL << 60);
            playing = isPlaying;
        }
        void setSurround (bool on) { surround = on; }

        // ---- notes (Tune: held notes pull the tones onto them; Play: each note plays the picture, 60 = as it is)
        void noteOn (int note, int vel, double velocityCurve)
        {
            if (noteCount < (int) heldNote.size()) heldNote[(size_t) noteCount++] = note;
            if (set.notes != 2) return;
            int best = 0; long long bestScore = -(1LL << 60);
            for (int v = 0; v < kIV; ++v)
            {
                auto& vo = voice[(size_t) v];
                bool idle = ! vo.held; for (auto& e : vo.env) idle = idle && e.stage == 0 && e.level < 1.0e-4;
                const long long score = (idle ? (1LL << 50) : 0) + (vo.held ? 0 : (1LL << 40)) - vo.age;
                if (score > bestScore) { bestScore = score; best = v; }
            }
            auto& vo = voice[(size_t) best];
            vo.held = true; vo.note = note; vo.age = ++clockNote;
            vo.push ({ now, note, (float) velocityCurve, true });
            (void) vel;
        }
        void noteOff (int note)
        {
            int w = 0; for (int i = 0; i < noteCount; ++i) if (heldNote[(size_t) i] != note) heldNote[(size_t) w++] = heldNote[(size_t) i];
            noteCount = w;
            for (auto& vo : voice) if (vo.held && vo.note == note) { vo.held = false; vo.push ({ now, note, 0.0f, false }); }
        }
        void allOff() { noteCount = 0; for (auto& vo : voice) if (vo.held) { vo.held = false; vo.push ({ now, vo.note, 0.0f, false }); } }
        void panic() { noteCount = 0; for (auto& vo : voice) vo = Voice {}; }
        // inputBent: the sound that comes in is bent already, so only the notes that Tune pulls to move
        void setBend (double semis, bool inputBent) { bend = semis; moveBend = inputBent ? 0.0 : semis; }

        // one sample: the input in, the image out (front left / right and, with surround on, the repeats at the sides)
        inline void process (double inL, double inR, double& oL, double& oR, double& sL, double& sR)
        {
            ringL[(size_t) ringPos] = (float) inL; ringR[(size_t) ringPos] = (float) inR;
            if (++ringPos >= ringN) ringPos = 0;
            const double mag = std::max (std::abs (inL), std::abs (inR));
            watch (mag);
            tickClock();
            if (stage != 0) work();
            if (chunkAt >= chunkLen) renderChunk();
            const size_t i = (size_t) chunkAt++;
            // the hits of the sound itself, let through as they come
            const double h = gate * hitGain;
            oL = bufL[i] + inL * h; oR = bufR[i] + inR * h; sL = bufSL[i]; sR = bufSR[i];
            ++now;
        }

        void fillView (View& v) const
        {
            for (int k = 0; k < kIL; ++k)
            {
                auto& o = v.lay[(size_t) k]; const auto& l = lay[(size_t) k];
                o.gain = (float) l.gain; o.n = 0; o.tones = l.any ? tonesOf (k) : 0;   // n: heard now, with those still fading; tones: the snapshot's own
                for (int i = 0; i < kIS && o.n < kIT; ++i)
                {
                    const auto& s = l.slot[(size_t) i];
                    const float a = std::max (s.l, s.r);
                    if (a < 1.0e-5f) continue;
                    o.st[(size_t) o.n] = s.shown; o.a[(size_t) o.n++] = a;
                }
            }
            v.snaps = snaps; v.hits = hitsSeen; v.held = noteCount; v.have = cur.n > 0; v.frozen = frozen();
            int on = 0; for (auto& vo : voice) on += vo.held ? 1 : 0; v.voices = on;
            v.in = inLevel; v.out = outLevel; v.breath = 0.0f; for (auto x : lay[0].noise) v.breath = std::max (v.breath, x);
            const double sl = sliceSamples(); v.toNext = set.clock == 1 ? 0.0f : (float) std::clamp (sinceSnap / std::max (1.0, sl), 0.0, 1.0);
        }

        // ---- a held picture is saved with the session (message thread)
        std::string save() const
        {
            Snapshot s;
            for (int tries = 0; tries < 50; ++tries)
            {
                const auto a = pubSeq.load (std::memory_order_acquire); if (a & 1u) continue;
                s = pub; std::atomic_thread_fence (std::memory_order_acquire);
                if (pubSeq.load (std::memory_order_relaxed) == a) break;
            }
            if (s.n <= 0) return {};
            char b[96]; std::snprintf (b, sizeof b, "%d,%d", s.n, (int) std::lround (s.power * 1.0e7f)); std::string t = b;
            for (int i = 0; i < s.n; ++i)
            {
                std::snprintf (b, sizeof b, ",%d,%d,%d", (int) std::lround (s.st[(size_t) i] * 1000.0f), (int) std::lround (s.l[(size_t) i] * 1.0e6f), (int) std::lround (s.r[(size_t) i] * 1.0e6f));
                t += b;
            }
            for (auto x : s.noise) { std::snprintf (b, sizeof b, ",%d", (int) std::lround (x * 1.0e6f)); t += b; }
            return t;
        }
        bool loadBusy() const { return stagedPending.load (std::memory_order_acquire); }
        void load (const char* p)
        {
            Snapshot s; char* e = nullptr;
            auto next = [&] () -> double { const long v = std::strtol (p, &e, 10); if (e == p) return 0.0; p = *e == ',' ? e + 1 : e; return (double) v; };
            s.n = std::clamp ((int) next(), 0, kIT); s.power = (float) std::clamp (next() * 1.0e-7, 0.0, 200.0);
            for (int i = 0; i < s.n; ++i)
            {
                s.st[(size_t) i] = (float) std::clamp (next() * 0.001, 0.0, 140.0);
                s.l[(size_t) i] = (float) std::clamp (next() * 1.0e-6, 0.0, 4.0); s.r[(size_t) i] = (float) std::clamp (next() * 1.0e-6, 0.0, 4.0);
            }
            for (auto& x : s.noise) x = (float) std::clamp (next() * 1.0e-6, 0.0, 4.0);
            staged = s; stagedPending.store (true, std::memory_order_release);
        }

        // tests
        const Snapshot& current() const { return cur; }
        long long time() const { return now; }
        int snapCount() const { return snaps; }
        int tonesOf (int layer) const { int n = 0; for (auto& s : lay[(size_t) layer].slot) n += s.tl > 1.0e-6f || s.tr > 1.0e-6f ? 1 : 0; return n; }
        double layerGain (int k) const { return lay[(size_t) k].gain; }

    private:
        struct Slot { float st = 60, stT = 60, dSt = 0, l = 0, r = 0, tl = 0, tr = 0, dl = 0, dr = 0, snap = 0, shown = 60; int nSt = 0, nA = 0; };
        struct Layer { std::array<Slot, kIS> slot {}; std::array<float, kIN> noise {}, noiseT {}, noiseD {}; float ref = 60, refT = 60; double gain = 0; long long read = 0, shownImg = -1; bool any = false; };
        struct Ev { long long at = 0; int note = 60; float vel = 1.0f; bool on = false; };
        struct Env { int stage = 0; double level = 0.0, vel = 1.0, semis = 0.0; int read = 0; };   // stage 0 off, 1 attack, 2 decay / sustain, 3 release
        struct Voice
        {
            bool held = false; int note = 60; long long age = 0;
            std::array<Ev, 32> ev {}; int evN = 0;
            std::array<Env, kIL> env {};
            void push (const Ev& e) { ev[(size_t) (evN & 31)] = e; ++evN; }
        };

        static std::vector<double> hann (int n) { std::vector<double> w ((size_t) n); for (int i = 0; i < n; ++i) w[(size_t) i] = 0.5 - 0.5 * std::cos (kTwoPi * i / n); return w; }
        static double nCentre (int b) { return 220.0 * std::pow (12500.0 / 220.0, b / (double) (kIN - 1)); }
        std::uint32_t hash (std::uint32_t x) const { x += seedV * 0x9e3779b9u; x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
        // a fixed wandering line over pitch, -1..1: every tone has its own place on it, and near tones near places
        double wander (double st, std::uint32_t which) const
        {
            const double x = st / 1.9 + 64.0, f = std::floor (x), t = x - f, s = t * t * (3.0 - 2.0 * t);
            auto at = [&] (double c) { return hash (which * 977u + (std::uint32_t) (std::int64_t) c) / 2147483648.0 - 1.0; };
            return at (f) + (at (f + 1.0) - at (f)) * s;
        }
        static double toHz (double st) { return 440.0 * std::exp2 ((st - 69.0) / 12.0); }

        double sliceSamples() const
        {
            const double s = set.clock >= 2 ? divBeats (set.clock - 2) * 60.0 / bpm : set.sliceMs * 0.001;
            return std::max (0.01 * sr, s * sr);
        }
        double echoSamples() const
        {
            const double s = set.echoClock >= 1 ? divBeats (set.echoClock - 1) * 60.0 / bpm : set.echoMs * 0.001;
            return std::round (std::clamp (s, 0.02, 4.0) * sr);
        }

        // the input's onsets
        inline void watch (double mag)
        {
            envFast = std::max (mag, envFast * cFast);
            envSlow += (envFast - envSlow) * (1.0 - cSlow);
            inLevel = (float) envFast;
            const double excess = envFast > 1.0e-4 ? (envFast / (envSlow + 1.0e-5) - 1.35) * 1.6 : 0.0;
            const double want = std::clamp (excess, 0.0, 1.0);
            gate += (want - gate) * (want > gate ? cGateUp : cGateDn);
            if (gate < 1.0e-6) gate = 0.0;
            if (hitWait > 0) --hitWait;
            else if (envFast > 0.004 && envFast > 1.9 * envSlow + 0.002) { hitWait = (int) (0.07 * sr); hitAt = now + (long long) (0.042 * sr); ++hitsSeen; }
            quiet = envFast < 0.0005 ? quiet + 1 : 0;
        }

        inline void tickClock()
        {
            sinceSnap += 1.0;
            bool go = false;
            if (set.clock == 1)
            {
                if (now == hitAt) go = true;
                else if (quiet == (int) (0.12 * sr) && cur.n > 0) go = true;       // the sound is over: a picture of the silence lets the last one fade
            }
            else if (set.clock >= 2 && playing)
            {
                const double beats = ppq + (double) ppqCount * bpm / (60.0 * sr);
                const long long idx = (long long) std::floor (beats / divBeats (set.clock - 2) + 1.0e-6);
                if (idx != lastIdx) { lastIdx = idx; go = true; }
            }
            else if (sinceSnap >= sliceSamples()) go = true;
            ++ppqCount;
            if (! go || stage != 0) return;
            const bool wasNow = set.clock < 2 || ! playing;
            sinceSnap = wasNow && set.clock == 0 ? sinceSnap - sliceSamples() : 0.0;
            if (sinceSnap > sliceSamples()) sinceSnap = 0.0;
            if (frozen()) return;
            stage = 1; snapAt = now;
        }

        // the snapshot, spread over kLag samples
        void work()
        {
            if (stage == 1 && now == snapAt)          { transform (fftL, winL, nLong, specL); stage = 2; }
            else if (stage == 2 && now == snapAt + 24) { transform (fftS, winS, nShort, specS); stage = 3; }
            else if (stage == 3 && now == snapAt + 48)
            {
                next = {}; pick (next); next.at = snapAt + kLag;
                stage = 4;
            }
            else if (stage == 4 && now == snapAt + kLag)
            {
                stage = 0;
                if (set.freeze) caught = next.n > 0 && next.power < 1.3f * cur.power;
                cur = next; publish(); ++snaps;
                hist[(size_t) (histN % kIHist)] = cur; ++histN;
                launch (0, cur, histN - 1);
            }
        }
        void transform (const Fft& f, const std::vector<double>& w, int n, std::array<std::vector<float>, 2>& spec)
        {
            int p = ringPos - n; if (p < 0) p += ringN;
            // the ring already holds the samples after the snapshot when a later stage runs: step back over them
            p -= (int) (now - snapAt); if (p < 0) p += ringN;
            for (int i = 0; i < n; ++i) { re[(size_t) i] = ringL[(size_t) p] * w[(size_t) i]; im[(size_t) i] = ringR[(size_t) p] * w[(size_t) i]; if (++p >= ringN) p = 0; }
            f.forward (re.data(), im.data());
            const double g = 4.0 / n;   // a sine of level 1 on a bin reads 1
            for (int k = 0; k <= n / 2; ++k)
            {
                const int m = (n - k) & (n - 1);
                const double a = re[(size_t) k], b = im[(size_t) k], c = re[(size_t) m], d = im[(size_t) m];
                const double lr = 0.5 * (a + c), li = 0.5 * (b - d), rr = 0.5 * (b + d), ri = 0.5 * (c - a);
                spec[0][(size_t) k] = (float) (g * std::sqrt (lr * lr + li * li)); spec[1][(size_t) k] = (float) (g * std::sqrt (rr * rr + ri * ri));
            }
        }

        struct Cand { float hz, l, r, w; bool used; };
        void gather (const std::array<std::vector<float>, 2>& spec, int n, double from, double to, int& count)
        {
            const double bin = sr / n;
            const int k0 = std::max (2, (int) (from / bin) - 1), k1 = std::min (n / 2 - 2, (int) (to / bin) + 2);
            auto P = [&] (int k) { const double a = spec[0][(size_t) k], b = spec[1][(size_t) k]; return a * a + b * b; };
            for (int k = k0; k <= k1; ++k)
            {
                const double p = P (k);
                if (p < 1.0e-9 || p < P (k - 1) || p <= P (k + 1)) continue;
                // the place between two bins, from the Hann window's own shape
                const double a = std::sqrt (p), lo = std::sqrt (P (k - 1)), hi = std::sqrt (P (k + 1));
                const double q = (hi > lo ? hi : lo) / a; double d = std::clamp ((2.0 * q - 1.0) / (q + 1.0), 0.0, 0.5); if (hi <= lo) d = -d;
                const double hz = (k + d) * bin;
                if (hz < from || hz >= to) continue;
                // not a side lobe of something louder close by
                bool lobe = false;
                for (int j = 2; j <= 9 && ! lobe; ++j)
                {
                    const double lim = 0.09 * 8.0 / (j * j * j);
                    if (k - j >= 0 && std::sqrt (P (k - j)) * lim > a) lobe = true;
                    if (k + j <= n / 2 && std::sqrt (P (k + j)) * lim > a) lobe = true;
                }
                if (lobe) continue;
                const double x = 3.141592653589793 * d, shape = std::abs (d) < 1.0e-4 ? 1.0 : std::sin (x) / (x * (1.0 - d * d)), g = 1.0 / shape;
                Cand c { (float) hz, (float) (spec[0][(size_t) k] * g), (float) (spec[1][(size_t) k] * g), 0.0f, false };
                c.w = (float) (std::sqrt ((double) c.l * c.l + (double) c.r * c.r) * std::pow (std::max (60.0, hz) / 500.0, 0.22));
                if (count < (int) cand.size()) cand[(size_t) count++] = c;
                else
                {
                    int q0 = 0; for (int i = 1; i < count; ++i) if (cand[(size_t) i].w < cand[(size_t) q0].w) q0 = i;
                    if (c.w > cand[(size_t) q0].w) cand[(size_t) q0] = c;
                }
            }
        }

        void pick (Snapshot& s)
        {
            const double lo = std::min (set.low, set.high * 0.7), hi = std::min (std::max (set.high, set.low * 1.4), 0.45 * sr), xo = 640.0;
            int count = 0;
            if (lo < xo) gather (specL, nLong, lo, std::min (xo, hi), count);
            const int lows = count;
            if (hi > xo) gather (specS, nShort, std::max (lo, xo - 12.0), hi, count);
            // the same tone seen by both windows at the seam
            for (int i = lows; i < count; ++i)
                if (cand[(size_t) i].hz < xo + 30.0f)
                    for (int j = 0; j < lows; ++j) if (std::abs (cand[(size_t) i].hz - cand[(size_t) j].hz) < 14.0f) cand[(size_t) i].w = 0.0f;
            // the sound's power inside the range (from the short window), and its noise
            const double bin = sr / nShort;
            const int k0 = std::max (1, (int) (lo / bin)), k1 = std::min (nShort / 2 - 1, (int) (hi / bin) + 1);
            double pw = 0.0; for (int k = k0; k <= k1; ++k) pw += (double) specS[0][(size_t) k] * specS[0][(size_t) k] + (double) specS[1][(size_t) k] * specS[1][(size_t) k];
            s.power = (float) (pw * 0.5 / 1.5);   // (a Hann sine spreads 1.5 x its power over the bins)
            // the order: the loudest that stands at least 2.6 semitones from those before it, then the rest by level
            int n = 0;
            for (int pass = 0; pass < 2 && n < kIT; ++pass)
                while (n < kIT)
                {
                    int b = -1; float bw = 3.0e-5f;
                    for (int i = 0; i < count; ++i)
                    {
                        const auto& c = cand[(size_t) i];
                        if (c.used || c.w <= bw) continue;
                        if (pass == 0)
                        {
                            const float st = (float) (69.0 + 12.0 * std::log2 (c.hz / 440.0)); bool near = false;
                            for (int j = 0; j < n && ! near; ++j) near = std::abs (st - s.st[(size_t) j]) < 2.6f;
                            if (near) continue;
                        }
                        bw = c.w; b = i;
                    }
                    // a faint tone far from the others does not come before the louder ones of the rest
                    if (b < 0 || (pass == 0 && n > 4 && bw < 0.06f * bestW)) break;
                    auto& c = cand[(size_t) b]; c.used = true; if (n == 0) bestW = c.w;
                    if (bw < 0.0008f * bestW) break;
                    s.st[(size_t) n] = (float) (69.0 + 12.0 * std::log2 (c.hz / 440.0)); s.l[(size_t) n] = c.l; s.r[(size_t) n] = c.r; ++n;
                }
            s.n = n;
            // the noise: what is left in each band beside the tones (three bins either way are theirs)
            for (int i = 0; i < n; ++i)
            {
                const int k = (int) std::lround (toHz (s.st[(size_t) i]) / bin);
                for (int j = std::max (0, k - 3); j <= std::min (nShort / 2, k + 3); ++j) specS[0][(size_t) j] = specS[1][(size_t) j] = 0.0f;
            }
            for (int b = 0; b < kIN; ++b)
            {
                const double c = nCentre (b), w = std::pow (12500.0 / 220.0, 0.5 / (kIN - 1));
                const int a0 = std::max (k0, (int) (c / w / bin)), a1 = std::min (k1, (int) (c * w / bin));
                double e = 0.0; int left = 0;
                for (int k = a0; k <= a1; ++k) { const double x = (double) specS[0][(size_t) k] * specS[0][(size_t) k] + (double) specS[1][(size_t) k] * specS[1][(size_t) k]; if (x > 0.0) { e += x; ++left; } }
                const double fill = left > 0 ? std::min (3.0, (a1 - a0 + 1) / (double) left) : 0.0;
                s.noise[(size_t) b] = (float) std::sqrt (e * fill * 0.25 / 1.5);
            }
        }

        // how many tones a repeat keeps
        int tonesFor (int k) const
        {
            int n = std::clamp (set.tones, 1, kIT);
            const int ghost = std::min (n, 3); const double keep = 1.0 - 0.7 * set.loss; double x = n;
            for (int i = 0; i < k; ++i) { x *= keep; int m = (int) std::lround (x); if (set.loss > 0.001) m = std::min (m, n - 1); n = std::max (ghost, m); }
            return n;
        }

        // give a layer its next picture
        void launch (int k, const Snapshot& s, long long index)
        {
            Layer& L = lay[(size_t) k]; L.shownImg = index;
            const int n = std::min (s.n, tonesFor (k));
            double pt = 0.0; for (int i = 0; i < n; ++i) pt += 0.5 * ((double) s.l[(size_t) i] * s.l[(size_t) i] + (double) s.r[(size_t) i] * s.r[(size_t) i]);
            // fewer tones carry the level of the whole, up to 9 dB
            const float make = pt > 1.0e-12 ? (float) std::clamp (std::sqrt (s.power / pt), 1.0, 2.8) : 1.0f;
            const double smear = set.smearMs * 0.001 * sr;
            const int up = std::max (1, (int) (0.004 * sr + 0.35 * smear)), dn = std::max (1, (int) (0.004 * sr + smear));
            const float reach = (float) (0.6 + 40.0 * set.glide * set.glide);
            const int slide = std::max (1, (int) (0.012 * sr + smear * set.glide));
            std::array<bool, kIS> taken {}; std::array<int, kIT> to; to.fill (-1);
            for (int i = 0; i < n; ++i)
            {
                int b = -1; float bd = reach;
                for (int j = 0; j < kIS; ++j)
                {
                    const auto& q = L.slot[(size_t) j];
                    if (taken[(size_t) j] || (q.l + q.r + q.tl + q.tr) < 1.0e-6f) continue;
                    const float d = std::abs (q.stT - s.st[(size_t) i]); if (d < bd) { bd = d; b = j; }
                }
                if (b >= 0) { taken[(size_t) b] = true; to[(size_t) i] = b; }
            }
            for (int i = 0; i < n; ++i)
            {
                int j = to[(size_t) i]; const bool fresh = j < 0;
                if (fresh)
                {
                    float q0 = 1.0e9f;
                    for (int m = 0; m < kIS; ++m) if (! taken[(size_t) m]) { const auto& q = L.slot[(size_t) m]; const float a = q.l + q.r; if (a < q0) { q0 = a; j = m; } }
                    taken[(size_t) j] = true;
                }
                auto& q = L.slot[(size_t) j]; const float st = s.st[(size_t) i];
                q.stT = st;
                if (fresh) { q.st = st; q.nSt = 0; q.snap = 0.0f; }
                else { q.nSt = std::abs (st - q.st) < 0.6f ? std::max (1, (int) (0.012 * sr)) : slide; q.dSt = (st - q.st) / (float) q.nSt; }
                aim (q, s.l[(size_t) i] * make, s.r[(size_t) i] * make, up, dn);
            }
            for (int j = 0; j < kIS; ++j) if (! taken[(size_t) j]) { auto& q = L.slot[(size_t) j]; if (q.tl > 0.0f || q.tr > 0.0f) aim (q, 0.0f, 0.0f, up, dn); }
            for (int b = 0; b < kIN; ++b) { L.noiseT[(size_t) b] = s.noise[(size_t) b]; L.noiseD[(size_t) b] = (s.noise[(size_t) b] - L.noise[(size_t) b]) / (float) (s.noise[(size_t) b] > L.noise[(size_t) b] ? up : dn); }
            L.refT = n > 0 ? s.st[0] : L.refT; if (! L.any) L.ref = L.refT;
            L.any = true;
        }
        static void aim (Slot& q, float l, float r, int up, int dn)
        {
            const int n = l + r >= q.l + q.r ? up : dn;
            q.tl = l; q.tr = r; q.nA = n; q.dl = (l - q.l) / (float) n; q.dr = (r - q.r) / (float) n;
        }

        double snapTo (double st) const
        {
            // the nearest octave of a held note
            double best = 1.0e9;
            for (int i = 0; i < noteCount; ++i) { double d = heldNote[(size_t) i] - st; d -= 12.0 * std::round (d / 12.0); if (std::abs (d) < std::abs (best)) best = d; }
            return best;
        }

        void renderChunk()
        {
            const double T = echoSamples();
            // the repeats: each reads the same row of pictures, later
            if (relaunch)
            {
                relaunch = false;
                if (histN == 0 || addCur) { cur.at = now; hist[(size_t) (histN % kIHist)] = cur; ++histN; addCur = false; launch (0, cur, histN - 1); }
                else
                {
                    launch (0, cur, lay[0].shownImg);
                    for (int k = 1; k < kIL; ++k) if (const auto s = lay[(size_t) k].shownImg; s >= 0 && s > histN - kIHist) launch (k, hist[(size_t) (s % kIHist)], s);
                }
            }
            long long until = now + kIC;
            if (stage != 0) until = std::min (until, snapAt + kLag);
            for (int k = 1; k < kIL; ++k)
            {
                auto& L = lay[(size_t) k];
                L.read = std::max (L.read, histN - kIHist + 1);
                if (set.echo < 0.001 && L.gain < 1.0e-5) { if (L.any) { L.any = false; for (auto& s : L.slot) s = Slot {}; L.noise.fill (0.0f); L.noiseT.fill (0.0f); L.noiseD.fill (0.0f); } }
                long long due = -1;
                while (L.read < histN && hist[(size_t) (L.read % kIHist)].at + (long long) (k * T) <= now) { due = L.read; ++L.read; }
                if (due < 0 && ! L.any && set.echo >= 0.001 && L.read > 0) due = L.read - 1;   // the echo was just turned up
                if (due >= 0 && set.echo >= 0.001) launch (k, hist[(size_t) (due % kIHist)], due);
                if (L.read < histN) until = std::min (until, hist[(size_t) (L.read % kIHist)].at + (long long) (k * T));
            }
            const int m = (int) std::clamp (until - now, 1LL, (long long) kIC);
            const double inv = 1.0 / m, dt = m / sr;
            bufL.fill (0.0f); bufR.fill (0.0f); bufSL.fill (0.0f); bufSR.fill (0.0f);

            const double k20 = 1.0 - std::exp (-dt / 0.02), k30 = 1.0 - std::exp (-dt / 0.03);
            warp += (set.warp - warp) * k30; shift += (set.shift + moveBend - shift) * k30; noteBend += (bend - noteBend) * k30; spread += (set.spread - spread) * k30; climb += (set.climb - climb) * k30;
            hitGain += (set.hits * 1.5 - hitGain) * k20;
            alive += ((frozen() ? 0.0 : 1.0) - alive) * (1.0 - std::exp (-dt / 0.25)); if (alive < 1.0e-4) alive = 0.0;
            const double drone0 = drone; drone += ((set.notes == 2 ? 0.0 : 1.0) - drone) * k20; if (std::abs (drone - (set.notes == 2 ? 0.0 : 1.0)) < 1.0e-4) drone = set.notes == 2 ? 0.0 : 1.0;
            const float fade = set.fadeMs > 0.0 && ! (frozen()) ? (float) std::exp (-dt * 1000.0 * 2.3 / set.fadeMs) : 1.0f;
            const bool tune = set.notes == 1 && noteCount > 0;
            const double kSnap = 1.0 - std::exp (-dt / 0.025);
            const double nyq = 0.46 * sr;

            // the notes that play the picture: every repeat hears the same keys, later
            bool anyVoice = false;
            std::array<std::array<double, kIL>, kIV> e0 {}, e1 {};
            for (int v = 0; v < kIV; ++v)
            {
                auto& vo = voice[(size_t) v];
                for (int k = 0; k < kIL; ++k)
                {
                    auto& e = vo.env[(size_t) k];
                    if (vo.evN - e.read > 32) e.read = vo.evN - 32;
                    while (e.read < vo.evN && vo.ev[(size_t) (e.read & 31)].at + (long long) (k * T) <= now)
                    {
                        const auto& x = vo.ev[(size_t) (e.read & 31)]; ++e.read;
                        if (x.on) { e.stage = 1; e.semis = x.note - 60; e.vel = x.vel; } else if (e.stage != 0) e.stage = 3;
                    }
                    e0[(size_t) v][(size_t) k] = e.level * e.vel;
                    if (e.stage == 1) { e.level += dt / std::max (0.002, set.attack); if (e.level >= 1.0) { e.level = 1.0; e.stage = 2; } }
                    else if (e.stage == 2) e.level += (set.sustain - e.level) * (1.0 - std::exp (-dt * 3.0 / std::max (0.005, set.decay)));
                    else if (e.stage == 3) { e.level *= std::exp (-dt * 4.6 / std::max (0.005, set.release)); if (e.level < 1.0e-4) { e.level = 0.0; e.stage = 0; } }
                    e1[(size_t) v][(size_t) k] = e.level * e.vel;
                    if (e0[(size_t) v][(size_t) k] + e1[(size_t) v][(size_t) k] > 0.0) anyVoice = true;
                }
            }

            std::array<float, kIN> nz0 {}, nz1 {};
            // the repeats add up: half of what they add is taken off again, so Echo makes it longer more than louder
            double sum = 1.0, held = 1.0;
            if (set.echo >= 0.001) for (int k = 1; k < kIL; ++k) { held *= set.echo * 0.94; sum += held * held * ((kIL - k) / (double) (kIL - 1) * 0.6 + 0.4); }
            const double even = std::pow (sum, -0.25);
            double lg = 1.0;
            for (int k = 0; k < kIL; ++k)
            {
                Layer& L = lay[(size_t) k];
                if (k > 0) lg *= set.echo * 0.94;
                const double want = k == 0 ? even : (set.echo < 0.001 ? 0.0 : even * lg * std::sqrt ((kIL - k) / (double) (kIL - 1) * 0.6 + 0.4));
                const double g0 = L.gain; L.gain += (want - L.gain) * k30; if (std::abs (L.gain - want) < 1.0e-6) L.gain = want;
                if (! L.any) continue;
                // to the sides, one repeat after the other, on a surround track
                const double side = surround && k > 0 ? std::min (1.0, k / 4.0) : 0.0, gF = std::cos (side * 1.5707963), gS = std::sin (side * 1.5707963);
                // the noise of this layer (it goes before the tones do)
                const float keepN = (float) std::pow (1.0 - 0.5 * set.loss, k);
                for (int b = 0; b < kIN; ++b)
                {
                    auto& x = L.noise[(size_t) b]; const float a = x * keepN * (float) g0; nz0[(size_t) b] += a * a;
                    if (x != L.noiseT[(size_t) b])
                    {
                        const float y = x + L.noiseD[(size_t) b] * (float) m;
                        x = (L.noiseD[(size_t) b] >= 0.0f ? y >= L.noiseT[(size_t) b] : y <= L.noiseT[(size_t) b]) ? L.noiseT[(size_t) b] : y;
                    }
                    x *= fade; L.noiseT[(size_t) b] *= fade; L.noiseD[(size_t) b] *= fade;
                    const float c = x * keepN * (float) L.gain; nz1[(size_t) b] += c * c;
                }
                L.ref += (L.refT - L.ref) * (float) k30;
                const double stretch = warp >= 0.0 ? 1.0 + 0.45 * warp : 1.0 + 0.85 * warp;
                const double off = shift + climb * k;
                for (int i = 0; i < kIS; ++i)
                {
                    Slot& q = L.slot[(size_t) i];
                    if (q.l + q.r + q.tl + q.tr < 1.0e-7f) { q.l = q.r = q.tl = q.tr = 0.0f; q.nA = 0; continue; }
                    // where it is and how loud, at both ends of this run
                    const float l0 = q.l, r0 = q.r;
                    if (q.nA > 0)
                    {
                        if (m >= q.nA) { q.l = q.tl; q.r = q.tr; q.nA = 0; }
                        else { q.l += q.dl * (float) m; q.r += q.dr * (float) m; q.nA -= m; }
                    }
                    if (fade < 1.0f) { q.l *= fade; q.r *= fade; q.tl *= fade; q.tr *= fade; q.dl *= fade; q.dr *= fade; }
                    if (q.nSt > 0) { if (m >= q.nSt) { q.st = q.stT; q.nSt = 0; } else { q.st += q.dSt * (float) m; q.nSt -= m; } }
                    double st = q.st;
                    if (std::abs (warp) > 1.0e-4) st = L.ref + (st - L.ref) * stretch + warp * std::abs (warp) * 5.0 * wander (q.st, 1u);
                    if (k > 0) st += 0.02 * k * alive * wander (q.st, 10u + (std::uint32_t) k);   // the repeats drift a few cents apart, so they never cancel; a held picture stands still
                    st += off;
                    const double snap = tune ? snapTo (st - noteBend) : 0.0; q.snap += (float) ((snap - q.snap) * kSnap); st += q.snap;
                    q.shown = (float) st;
                    // its place
                    float gl = 1.0f, gr = 1.0f;
                    if (spread > 1.0e-4)
                    {
                        const double p = std::clamp (spread * (1.25 * wander (q.st, 2u) + (k > 0 ? ((k & 1) ? 0.45 : -0.45) : 0.0)), -0.98, 0.98);
                        const double c = 0.5 * (l0 + r0), wide = spread;   // the tones leave their own places for the new ones
                        gl = (float) std::sqrt (1.0 - p); gr = (float) std::sqrt (1.0 + p);
                        const double lx = l0 > 1.0e-9f ? (l0 + (c - l0) * wide) / l0 : 1.0, rx = r0 > 1.0e-9f ? (r0 + (c - r0) * wide) / r0 : 1.0;
                        gl *= (float) std::min (4.0, lx); gr *= (float) std::min (4.0, rx);
                    }
                    const float A0l = l0 * gl * (float) g0, A0r = r0 * gr * (float) g0, A1l = q.l * gl * (float) L.gain, A1r = q.r * gr * (float) L.gain;
                    // one set of oscillators for the image itself, one for each note that plays it
                    if (drone0 > 0.0 || drone > 0.0) tone (phase[kIV][(size_t) k][(size_t) i], toHz (st), nyq, m, inv, A0l * (float) drone0, A0r * (float) drone0, A1l * (float) drone, A1r * (float) drone, (float) gF, (float) gS);
                    if (anyVoice)
                        for (int v = 0; v < kIV; ++v)
                        {
                            const float a = (float) e0[(size_t) v][(size_t) k], b = (float) e1[(size_t) v][(size_t) k];
                            if (a <= 0.0f && b <= 0.0f) continue;
                            tone (phase[(size_t) v][(size_t) k][(size_t) i], toHz (st + voice[(size_t) v].env[(size_t) k].semis), nyq, m, inv, A0l * a, A0r * a, A1l * b, A1r * b, (float) gF, (float) gS);
                        }
                }
            }

            // the noise
            const double br0 = breath; breath += (set.breath - breath) * k20; if (breath < 1.0e-5 && set.breath == 0.0) breath = 0.0;
            if (br0 > 0.0 || breath > 0.0)
            {
                double ev0 = drone0, ev1 = drone;
                if (anyVoice) for (int v = 0; v < kIV; ++v) { ev0 = std::max (ev0, e0[(size_t) v][0]); ev1 = std::max (ev1, e1[(size_t) v][0]); }
                std::array<std::array<float, kIC>, 2> w; for (int j = 0; j < m; ++j) { w[0][(size_t) j] = (float) rng.bip(); w[1][(size_t) j] = (float) rng.bip(); }
                for (int b = 0; b < kIN; ++b)
                {
                    const float g0 = (float) (std::sqrt (nz0[(size_t) b]) * br0 * ev0 * 1.5) * nNorm[(size_t) b], g1 = (float) (std::sqrt (nz1[(size_t) b]) * breath * ev1 * 1.5) * nNorm[(size_t) b];
                    if (g0 < 1.0e-7f && g1 < 1.0e-7f) { nState[0][(size_t) b] = {}; nState[1][(size_t) b] = {}; continue; }
                    const float d = (g1 - g0) * (float) inv;
                    for (int c = 0; c < 2; ++c)
                    {
                        float* o = c == 0 ? bufL.data() : bufR.data(); float g = g0;
                        for (int j = 0; j < m; ++j) { g += d; o[j] += nState[(size_t) c][(size_t) b].run (nBp[(size_t) b], w[(size_t) c][(size_t) j]) * g; }
                    }
                }
            }
            float pk = 0.0f; for (int j = 0; j < m; ++j) pk = std::max ({ pk, std::abs (bufL[(size_t) j]), std::abs (bufR[(size_t) j]) });
            outLevel = std::max (outLevel * 0.985f, pk);
            chunkAt = 0; chunkLen = m;
        }

        inline void tone (std::uint32_t& ph, double hz, double nyq, int m, double inv, float l0, float r0, float l1, float r1, float gF, float gS)
        {
            if (hz > nyq || hz < 8.0) return;
            if (hz > 0.9 * nyq) { const float f = (float) ((nyq - hz) / (0.1 * nyq)); l0 *= f; r0 *= f; l1 *= f; r1 *= f; }
            const std::uint32_t inc = (std::uint32_t) (hz / sr * 4294967296.0);
            const float dl = (l1 - l0) * (float) inv, dr = (r1 - r0) * (float) inv; float l = l0, r = r0;
            // the richer wave, back to a sine where its harmonics would fold
            float rich = 0.0f; const SineTable* tb = sine;
            if (set.wave > 0) { tb = &table[(size_t) (set.wave - 1)]; rich = (float) std::clamp ((nyq / hz - topHarm[(size_t) (set.wave - 1)]) / 3.0, 0.0, 1.0); }
            std::uint32_t p = ph;
            std::array<float, kIC> y;
            if (rich >= 1.0f)      for (int j = 0; j < m; ++j) { p += inc; y[(size_t) j] = tb->at (p); }
            else if (rich <= 0.0f) for (int j = 0; j < m; ++j) { p += inc; y[(size_t) j] = sine->at (p); }
            else                   for (int j = 0; j < m; ++j) { p += inc; const float a = sine->at (p); y[(size_t) j] = a + (tb->at (p) - a) * rich; }
            ph = p;
            for (int j = 0; j < m; ++j)
            {
                l += dl; r += dr;
                bufL[(size_t) j] += y[(size_t) j] * l * gF; bufR[(size_t) j] += y[(size_t) j] * r * gF;
            }
            if (gS > 0.0f) { l = l0; r = r0; for (int j = 0; j < m; ++j) { l += dl; r += dr; bufSL[(size_t) j] += y[(size_t) j] * l * gS; bufSR[(size_t) j] += y[(size_t) j] * r * gS; } }
        }

        void publish() { pubSeq.fetch_add (1, std::memory_order_acq_rel); pub = cur; pubSeq.fetch_add (1, std::memory_order_release); }

        double sr = 48000.0; const SineTable* sine = nullptr;
        ImageSet set;
        Fft fftL, fftS; int nLong = 4096, nShort = 2048;
        std::vector<double> re, im, winL, winS; std::array<std::vector<float>, 2> specL, specS;
        std::vector<float> ringL, ringR; int ringN = 0, ringPos = 0;
        std::vector<Snapshot> hist; long long histN = 0;
        Snapshot cur, next, pub, staged; std::atomic<std::uint32_t> pubSeq { 0 }; std::atomic<bool> stagedPending { false }; bool relaunch = false, addCur = false, caught = false;
        std::array<Cand, 160> cand {}; float bestW = 1.0f;
        std::array<Layer, kIL> lay {};
        std::array<std::array<std::array<std::uint32_t, kIS>, kIL>, kIV + 1> phase {};
        std::array<Voice, kIV> voice {}; std::array<int, 16> heldNote {}; int noteCount = 0; long long clockNote = 0;
        std::array<SineTable, 3> table; std::array<int, 3> topHarm {};
        std::array<Bp, kIN> nBp {}; std::array<float, kIN> nNorm {}; std::array<std::array<BpState, kIN>, 2> nState {}; sk::Rng rng;
        std::array<float, kIC> bufL {}, bufR {}, bufSL {}, bufSR {}; int chunkAt = 0, chunkLen = 0;
        long long now = 0, snapAt = -1, lastIdx = 0, hitAt = -1, ppqCount = 0; int stage = 0, hitWait = 0, quiet = 0, snaps = 0, hitsSeen = 0;
        double sinceSnap = 0.0, bpm = 120.0, ppq = 0.0; bool playing = false, surround = false;
        double cFast = 0, cSlow = 0, cGateUp = 0, cGateDn = 0, envFast = 0, envSlow = 0, gate = 0, hitGain = 0, breath = 0;
        double warp = 0, shift = 0, spread = 0, climb = 0, drone = 1.0, alive = 1.0, bend = 0, moveBend = 0, noteBend = 0; float inLevel = 0, outLevel = 0;
        unsigned int seedV = 1;
    };
}
