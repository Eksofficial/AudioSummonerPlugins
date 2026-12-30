#pragma once

// Tank's engine (plain C++, no JUCE). A pan with one to six springs in it.
//
// Each spring is a loop: a delay line (the spring's length), a long chain of stretched all-pass filters (dispersion: every trip along
// the spring spreads the frequencies out in time, which is the chirp), a steep low-pass at the transition frequency, damping, and a
// valve-like saturator with an extra resonant band in the feedback (Heat, Howl Tone). Above the transition frequency a second, shorter
// and quieter loop carries the sizzle. The chirp's direction is the sign of the all-pass coefficient: negative delays the lows (the
// highs arrive first: it falls, a laser), positive delays the frequencies near the transition (it rises, a drip).
//
// Each spring also swings in the pan (a mass on a spring between two walls). KICK, a MIDI note or a loud hit (Rattle) shoves it; when
// it reaches the wall it slaps: a short contact pulse into the spring and into the pan's own modes. That collision is the only sound
// the plugin makes by itself. A broken spring hangs near the wall, so it rattles and buzzes, and its loop is short and dull.
//
// The springs run at 44.1 to 50 kHz whatever the host's rate (2:1 or 4:1 above), so they sound the same and cost the same at 96 kHz.

#include "TankParams.h"
#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkCapture.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#if defined (__SSE2__) || defined (_M_X64) || (defined (_M_IX86_FP) && _M_IX86_FP >= 2)
 #include <emmintrin.h>
 #define TNK_SSE 1
#endif

namespace tnk
{
    constexpr int kLanes = 8;   // the filters run eight springs wide (six are used)

    //==========================================================================
    // The dispersion: N first-order all-passes in z^-K, for four or eight springs at once. One sample of delay sits between two stages
    // (taken off the spring's delay line), so every stage of a sample can be worked out side by side.
    //   H (z) = (a + z^-K) / (1 + a z^-K)
    struct Chain
    {
        static constexpr int kMaxN = 256, kMaxK = 20;
        std::vector<float> w, p;   // [K][N][8] the stages' memory, [N][8] each stage's last output
        int N = 64, K = 1, pos = 0;

        void init() { w.assign ((size_t) (kMaxK * kMaxN * kLanes), 0.0f); p.assign ((size_t) (kMaxN * kLanes), 0.0f); }
        void set (int stages, int stretch) { N = std::clamp (stages, 2, kMaxN); K = std::clamp (stretch, 1, kMaxK); clear(); }
        void clear()
        {
            std::fill (w.begin(), w.begin() + K * N * kLanes, 0.0f);
            std::fill (p.begin(), p.begin() + N * kLanes, 0.0f);
            pos = 0;
        }
        // the constant part: one sample between stages; and the all-passes' own mean, N K whatever a is
        double pipeline() const { return N - 1; }
        double meanDelay() const { return (double) N * K + pipeline(); }
        // samples of group delay at w0 (radians a sample) for a coefficient
        double groupDelay (double w0, double a) const
        {
            return N * K * (1.0 - a * a) / (1.0 + 2.0 * a * std::cos (K * w0) + a * a) + pipeline();
        }

        inline void process (const float* x, const float* a, float* y, bool eight)
        {
            float* W = w.data() + (size_t) pos * (size_t) (N * kLanes);
            float* P = p.data();
           #if TNK_SSE
            const __m128 a0 = _mm_loadu_ps (a), a1 = _mm_loadu_ps (a + 4);
            if (eight)
                for (int s = (N - 1) * kLanes; s >= 0; s -= kLanes)
                {
                    const float* in = s > 0 ? P + s - kLanes : x;
                    const __m128 d0 = _mm_loadu_ps (W + s), d1 = _mm_loadu_ps (W + s + 4);
                    const __m128 v0 = _mm_sub_ps (_mm_loadu_ps (in), _mm_mul_ps (a0, d0)), v1 = _mm_sub_ps (_mm_loadu_ps (in + 4), _mm_mul_ps (a1, d1));
                    _mm_storeu_ps (P + s, _mm_add_ps (_mm_mul_ps (a0, v0), d0)); _mm_storeu_ps (P + s + 4, _mm_add_ps (_mm_mul_ps (a1, v1), d1));
                    _mm_storeu_ps (W + s, v0); _mm_storeu_ps (W + s + 4, v1);
                }
            else
                for (int s = (N - 1) * kLanes; s >= 0; s -= kLanes)
                {
                    const float* in = s > 0 ? P + s - kLanes : x;
                    const __m128 d0 = _mm_loadu_ps (W + s), v0 = _mm_sub_ps (_mm_loadu_ps (in), _mm_mul_ps (a0, d0));
                    _mm_storeu_ps (P + s, _mm_add_ps (_mm_mul_ps (a0, v0), d0));
                    _mm_storeu_ps (W + s, v0);
                }
           #else
            const int n = eight ? 8 : 4;
            for (int s = (N - 1) * kLanes; s >= 0; s -= kLanes)
            {
                float in[8], v[8];
                const float* src = s > 0 ? P + s - kLanes : x;
                for (int i = 0; i < n; ++i) in[i] = src[i];
                for (int i = 0; i < n; ++i) v[i] = in[i] - a[i] * W[s + i];
                for (int i = 0; i < n; ++i) P[s + i] = a[i] * v[i] + W[s + i];
                for (int i = 0; i < n; ++i) W[s + i] = v[i];
            }
           #endif
            if (++pos >= K) pos = 0;
            for (int i = 0; i < kLanes; ++i) y[i] = P[(N - 1) * kLanes + i];
        }
    };

    //==========================================================================
    // What each set of springs is made of
    struct Spec
    {
        double trip;          // seconds along the spring, there and back
        double spread[kSprings];   // each spring's own length
        double fc;            // the transition frequency (K = rate / 2 fc)
        int stages;
        double maxA;          // the all-pass coefficient at Chirp 100
        double hf;            // how loud the loop above the transition is
        double damp;          // how long 4 kHz rings, as a share of Decay
        double lowCut;        // Hz
        double swing, bounce; // the spring's swing in the pan (Hz), and what is left of its speed after a slap
        double contact;       // ms at a gentle slap
        double pan;           // the pan's lowest mode, Hz
        double drift;         // how unsteady it is
        double level, slap;   // loudness: of the springs, of a slap
        double toneHz, toneQ, toneDb;   // the set's own colour
    };
    inline const Spec& specOf (int m)
    {
        static const Spec s[kNumMaterials] =
        {   // trip    each spring's length                       fc    N    maxA  hf    damp  cut   swing bounce ms    pan  drift level slap, colour
            { 0.037, { 1.0, 1.123, 0.891, 1.217, 0.837, 1.061 }, 4300,  88, 0.66, 0.50, 0.55, 110.0, 14.0, 0.66, 0.35, 185.0, 0.6, 0.90, 1.45, 1150.0, 0.8, 6.0 },   // Amp Tank
            { 0.064, { 1.0, 1.093, 0.911, 1.187, 0.853, 1.043 }, 5600, 120, 0.55, 0.24, 0.70,  60.0,  9.0, 0.62, 0.45, 140.0, 0.4, 1.00, 1.25, 330.0, 0.6, 3.5 },   // Studio Tank
            { 0.104, { 1.0, 1.171, 0.873, 1.303, 0.797, 1.087 }, 1900,  64, 0.70, 0.16, 0.40,  35.0,  5.0, 0.74, 1.10,  62.0, 0.8, 0.72, 0.75, 210.0, 1.0, 7.0 },   // Garage Door
            { 0.150, { 1.0, 1.137, 0.883, 1.271, 0.811, 1.069 }, 6000, 256, 0.70, 0.45, 0.75, 340.0,  3.2, 0.80, 0.25, 230.0, 2.4, 0.80, 1.75, 2500.0, 0.7, 9.0 },   // Slinky
            { 0.092, { 1.0, 1.111, 0.907, 1.229, 0.829, 1.051 }, 8000, 256, 0.84, 0.45, 0.90,  42.0,  4.2, 0.72, 0.18,  48.0, 0.3, 0.95, 0.85, 105.0, 0.8, 5.0 },   // Bridge Cable
            { 0.0185, { 1.0, 1.189, 0.841, 1.335, 0.749, 1.091 }, 12000, 88, 0.80, 0.70, 0.75, 160.0, 17.0, 0.70, 0.10, 270.0, 1.6, 0.80, 1.85, 3900.0, 0.9, 8.0 },   // Wire Fence
        };
        return s[std::clamp (m, 0, (int) kNumMaterials - 1)];
    }

    // The order the springs break in (seeded), and how many are broken: Break 100 is all of them.
    inline std::array<int, kSprings> breakOrder (unsigned int seed)
    {
        std::array<int, kSprings> o {}; for (int i = 0; i < kSprings; ++i) o[(size_t) i] = i;
        sk::Rng r; r.seed (seed * 2654435761u ^ 0x5b1e4u);
        for (int i = kSprings - 1; i > 0; --i) std::swap (o[(size_t) i], o[(size_t) r.below (i + 1)]);
        return o;
    }
    inline int brokenCount (double brk, int springs) { return std::clamp ((int) std::floor (brk * 0.01 * springs + 0.004), 0, springs); }
    // the Break value with exactly n of them broken (what SNAP and REPAIR set)
    inline double breakFor (int n, int springs) { return n <= 0 ? 0.0 : std::min (100.0, std::ceil (1000.0 * n / std::max (1, springs)) / 10.0); }

    //==========================================================================
    class Dsp
    {
    public:
        static constexpr int SLOTS = 1;
        static constexpr double kMaxSeconds = 10.0;
        static constexpr int kWave = 32;

        struct Spring
        {
            float level = 0, swing = 0, pull = 0, wear = 0, slap = 0, length = 1;
            bool active = false, broken = false;
            std::array<float, kWave> wave {};   // what is travelling along it now, from the driven end to the far end
        };
        struct View
        {
            std::array<Spring, kSprings> s {};
            int kicks = 0, snaps = 0, broken = 0, springs = 3, captures = 0, memVersion = 0;
            float glow = 0, kickForce = 0, reduction = 1;
            bool armed = false, recording = false, asleep = true;
        };

        //---------------------------------------------------------------- setup
        void prepare (double sampleRate)
        {
            hostRate = std::max (8000.0, sampleRate);
            over = hostRate > 100000.0 ? 4 : (hostRate > 50000.0 ? 2 : 1);
            sr = hostRate / over;
            dt = kTick / sr;
            low.init(); high.init();
            ringSize = sk::nextPow2 ((int) (kMaxTrip * sr) + 64); ringMask = ringSize - 1;
            line.assign ((size_t) (ringSize * kLanes), 0.0f);
            lineHf.assign ((size_t) (ringSize / 2 * kLanes), 0.0f);
            for (auto& c : aaIn) for (auto& b : c) b.lowpass (hostRate, 0.40 * sr, &b == &c[0] ? 0.5412 : 1.3066);
            for (auto& c : aaOut) for (auto& b : c) b.lowpass (hostRate, 0.40 * sr, &b == &c[0] ? 0.5412 : 1.3066);
            spatial.prepare (hostRate);
            lim.prepare (hostRate); lim.setCeiling (sk::dbToLin (-1.0));
            capture.prepare (hostRate, kMaxSeconds); capture.setTidy (true);
            cap = (int) (kMaxSeconds * hostRate) + 1;
            mAudio.assign ((size_t) cap, 0.0f); mMeta.assign (3, 0.0f);
            hostK = 1.0 - sk::timeCoef (0.012, hostRate);
            envFast.set (sr, 0.0008, 0.035); envSlow.set (sr, 0.03, 0.30);
            envC = sk::timeCoef (0.045, sr);
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            fresh = true;
            reset();
        }

        void reset()
        {
            if (pendingSeed != 0u) { seed = pendingSeed; pendingSeed = 0u; }
            capture.reset();
            restart();
            widthWas = -1.0f;   // (the places and drives are set afresh)
            for (auto& c : aaIn) for (auto& b : c) b.reset();
            for (auto& c : aaOut) for (auto& b : c) b.reset();
            spatial.reset(); lim.reset();
            coreOut.fill (0.0); phase = 0;
            fresh = true; duck = 1.0; ducking = false;
            if (haveParams) { derive(); snap(); }
        }

        void regenerate (unsigned int newSeed)
        {
            newSeed = newSeed ? newSeed : 1u;
            if (asleep || ! ran) { seed = newSeed; reset(); return; }
            pendingSeed = newSeed; ducking = true;   // while it rings: a short dip hides the change
        }

        void setOutput (sk::OutMode m, double lfe)
        {
            if (m != outMode || ! placed) { outMode = m; spatial.setMode (m); placeSprings (true); }
            spatial.setLfe (lfe);
        }
        int getLatencySamples() const { return lim.latency(); }

        //---------------------------------------------------------------- memory (the armed or dropped sound the takes are made from)
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped() { ++memVersion; }

        //---------------------------------------------------------------- controls
        void setParams (const float* v)
        {
            if (haveParams && ! fresh && std::equal (v, v + kNumParams, prm.begin())) return;
            int changed = 0;
            for (int i = 0; i < kNumParams; ++i) if (v[i] != prm[(size_t) i]) ++changed;
            const bool preset = changed >= 5;            // many at once: a preset, or a lot of automation
            const float breakWas = prm[pBreak];
            const bool kickWas = prm[pKick] > 0.5f, pullWas = prm[pPull] > 0.5f, first = fresh || ! haveParams;
            int jumped = 0;                              // (automation creeps, a preset jumps)
            for (int i = 0; i < kNumParams; ++i) if (std::abs (v[i] - prm[(size_t) i]) > 0.05f * (kParams[i].hi - kParams[i].lo)) ++jumped;
            std::copy (v, v + kNumParams, prm.begin());
            haveParams = true;
            derive();
            if (first) { snap(); return; }
            // no preset turns Kick on, so off to on always kicks; only a preset jumps Break (automation creeps), and that snaps without a sound
            if (prm[pKick] > 0.5f && ! kickWas) kick (prm[pForce] * 0.01);
            // the springs pulled (softly heard) or let go; a preset that ends a pull says nothing
            if (const bool pullNow = prm[pPull] > 0.5f; pullNow != pullWas && (pullNow || ! (preset && jumped >= 4))) twang (pullNow ? 0.6 : 1.0);
            if (! (preset && std::abs (prm[pBreak] - breakWas) > 8.0f))
            {
                if (brokenNow > brokenWas)
                    for (int k = brokenWas; k < brokenNow; ++k) snapSpring (orderOf (k));
            }
            else for (int i = 0; i < kSprings; ++i) if (tBroken[(size_t) i] && ! broken[(size_t) i]) { broken[(size_t) i] = true; swP[(size_t) i] = restOf (i); swV[(size_t) i] = 0.0; }
            brokenWas = brokenNow;
        }

        void command (int c)
        {
            if (c == cmdArm) capture.toggle();
            else if (c == cmdKick) kick (prm[pForce] * 0.01);
        }

        void event (int type, float a, float b, float)
        {
            const int i = std::clamp ((int) std::lround (a), 0, kSprings - 1);
            if (type == evKick) kick (sk::clampd (a, 0.0, 1.0));
            else if (type == evPluck) pluck (i, sk::clampd (b, -1.0, 1.0));
            else if (type == evPull) { held = i; heldBy = sk::clampd (b, -1.0, 1.0); }
            else if (type == evLetGo && held >= 0) { held = -1; twang (1.0); }
        }

        void midiEvent (int type, int, int d1, int d2)
        {
            if (type == 1 && d2 > 0) { if (prm[pKeys] > 0.5f) noteOct = sk::clampd ((d1 - 60) / 12.0, -1.5, 1.5); kick (d2 / 127.0); }
            else if (type == 5) wheel = sk::clampd ((d1 - 8192) / 8192.0, -1.0, 1.0);
        }

        // Shoves the whole pan. force 0..1.
        void kick (double force)
        {
            force = sk::clampd (force, 0.0, 1.0);
            if (force <= 0.0) return;
            ++kicks; kickForce = (float) force;
            shake (force, 1.0);
            // the pan itself: a push, longer when softer
            shoveA = 0.22 * std::pow (force, 1.3); shoveT = 0.0; shoveLen = std::max (8.0, (0.0085 - 0.0055 * force) * sr);
        }

        // The springs' length is about to jump (pulled, or let go): the coils ring from the jerk, the further the louder, and the boing bends
        // that. Without it a pull of springs at rest moved them in silence. Springs that already ring loudly only bend, with nothing added.
        void twang (double amount)
        {
            double most = 0.0;
            for (int i = 0; i < springs; ++i)
            {
                const size_t k = (size_t) i;
                const double d = std::abs (pullTarget (i) - pullP[k]);
                if (d < 0.01) continue;
                const double q = sk::clampd ((env[k] - 0.02) / 0.18, 0.0, 1.0), room = 1.0 - q * q * (3.0 - 2.0 * q);
                const double f = amount * room * std::sqrt (std::min (1.0, d / 0.85));
                if (f < 0.02) continue;
                strike (i, 0.95 * f, (i & 1) ? -1.0 : 1.0);
                most = std::max (most, f);
            }
            if (most > 0.0 && shoveT >= shoveLen) { shoveA = 0.08 * std::pow (most, 1.3); shoveT = 0.0; shoveLen = std::max (8.0, 0.006 * sr); }
        }

        void pluck (int i, double b)
        {
            const double f = std::abs (b);
            strike (i, 0.25 + 0.75 * f, b < 0 ? -1.0 : 1.0);
            swV[(size_t) i] += spec->swing * sk::twoPi * 1.6 * b;
            pullV[(size_t) i] += 2.4 * b;
        }

        //---------------------------------------------------------------- audio
        void process (double inL, double inR, double* out) { const double in[2] = { inL, inR }; processMulti (in, 2, out); }

        void processMulti (const double* in, int numIn, double* out)
        {
            ran = true;
            double x[8] = {};
            const int nIn = std::min (numIn, 8);
            for (int c = 0; c < nIn; ++c) x[c] = in[c];
            if (numIn == 1) x[1] = x[0];
            if (nIn != inCount) { inCount = nIn; buildDrives(); }
            const int nx = std::max (2, nIn);
            // (every sample, armed or not: the recorder learns the noise of the track)
            {
                double m = 0.0; for (int c = 0; c < nx; ++c) if (c != 3) m += x[c];
                if (capture.process (nx > 2 ? 0.5 * m : 0.5 * (x[0] + x[1]), captureAllowed, mAudio.data(), mMeta.data(), cap)) ++memVersion;
            }

            // down to the springs' rate, through them, and up again
            const int nv = spatial.channels();
            if (over == 1) { double o[sk::MaxV]; core (x, nx, o); for (int c = 0; c < nv; ++c) bus.v[c] = o[c]; bus.n = nv; bus.dryL = bus.dryR = bus.earL = bus.earR = 0.0; }
            else
            {
                double f[8] = {};
                for (int c = 0; c < nx; ++c) if (c != 3) f[c] = aaIn[(size_t) c][1].process (aaIn[(size_t) c][0].process (x[c]));
                const bool run = phase == 0;
                if (run) core (f, nx, coreOut.data());
                spatial.begin (bus);
                for (int c = 0; c < nv; ++c) bus.v[c] = aaOut[(size_t) c][1].process (aaOut[(size_t) c][0].process (run ? coreOut[(size_t) c] * over : 0.0));
                if (++phase >= over) phase = 0;
            }
            double wet[8]; spatial.render (bus, wet);

            mixDry += (tDry - mixDry) * hostK; mixWet += (tWet - mixWet) * hostK; gOut += (tOut - gOut) * hostK;
            const double dg = mixDry * gOut, wg = mixWet * gOut;
            for (int c = 0; c < 8; ++c) out[c] = wet[c] * wg;
            const int nOut = spatial.outputs();
            if (nx <= nOut) for (int c = 0; c < nx; ++c) out[c] += x[c] * dg;
            else   // a surround track on a stereo output or in headphones
            {
                out[0] += dg * (0.7 * x[0] + 0.5 * x[2] + 0.5 * x[4] + 0.4 * x[6]);
                out[1] += dg * (0.7 * x[1] + 0.5 * x[2] + 0.5 * x[5] + 0.4 * x[7]);
            }
            lim.process (out, 8);
        }

        void fillView (View& v) const
        {
            v.kicks = kicks; v.snaps = snaps; v.broken = brokenNow; v.springs = springs; v.kickForce = kickForce;
            v.glow = (float) glow; v.reduction = (float) lim.gainReduction(); v.asleep = asleep;
            v.armed = capture.armed; v.recording = capture.recording; v.captures = capture.captures; v.memVersion = memVersion;
            for (int i = 0; i < kSprings; ++i)
            {
                auto& s = v.s[(size_t) i];
                s.active = i < springs; s.broken = broken[(size_t) i]; s.wear = (float) wear[(size_t) i];
                s.level = (float) env[(size_t) i]; s.swing = (float) sk::clampd (swP[(size_t) i], -1.0, 1.0);
                s.pull = (float) pullP[(size_t) i]; s.slap = (float) slapShow[(size_t) i];
                s.length = (float) std::pow (2.0, -octaves (i));
                const double len = std::max (8.0, dly[(size_t) i]);
                for (int k = 0; k < kWave; ++k)
                {
                    float pk = 0.0f;
                    for (int q = 0; q < 6; ++q)
                    {
                        const int d = (int) (len * (k + q / 6.0) / kWave);
                        const float x = line[(size_t) ((((wpos - 1 - d) & ringMask) * kLanes) + i)];
                        if (std::abs (x) > std::abs (pk)) pk = x;
                    }
                    s.wave[(size_t) k] = asleep ? 0.0f : pk;
                }
            }
        }

        //---------------------------------------------------------------- for the tests
        const Chain& chain() const { return low; }
        double coreRate() const { return sr; }
        double coefficient (int i) const { return aLow[i]; }
        double loopSamples (int i, double hz) const { return dly[(size_t) i] + low.groupDelay (sk::twoPi * hz / sr, aLow[i]); }
        bool isBroken (int i) const { return broken[(size_t) i]; }
        int brokenSprings() const { return brokenNow; }
        double springEnergy (int i) const { return env[(size_t) i]; }

    private:
        static constexpr int kTick = 16;             // control steps, in core samples
        static constexpr double kMaxTrip = 0.66;     // seconds

        double octaves (int i) const { return sk::clampd (stretchS + wheel * 0.5 + noteS + pullP[(size_t) i], -1.7, 1.7); }

        //---------------------------------------------------------------- the settings
        void derive()
        {
            wantMaterial = std::clamp ((int) std::lround (prm[pMaterial]), 0, (int) kNumMaterials - 1);
            if (fresh) applyMaterial();
            else if (wantMaterial != material) ducking = true;   // a short dip, then the other springs
            springs = std::clamp ((int) std::lround (prm[pSprings]), 1, kSprings);
            const double h = sk::clampd (prm[pHeat] * 0.01, 0.0, 1.0);
            heat = h;
            tDrive = std::pow (10.0, 0.95 * h);
            brokenNow = brokenCount (prm[pBreak], springs);
            const double into = sk::clampd (prm[pBreak] * 0.01 * springs, 0.0, (double) springs);
            for (int i = 0; i < kSprings; ++i) { tBroken[(size_t) i] = false; tWear[(size_t) i] = 0.0; }
            int k = 0;
            for (int o : order)
            {
                if (o >= springs) continue;
                if (k < brokenNow) { tBroken[(size_t) o] = true; tWear[(size_t) o] = 1.0; }
                else tWear[(size_t) o] = sk::clampd (into - k + 0.35 * (into / springs), 0.0, 0.98);   // the next to go is nearly through; the rest are tired too
                ++k;
            }
            const double m = prm[pMix] * 0.01;
            tDry = std::min (1.0, 2.0 - 2.0 * m); tWet = std::min (1.0, 2.0 * m); tOut = sk::dbToLin (prm[pOutput]);
            lim.setCeiling (sk::dbToLin (prm[pCeiling]));
            const double t = prm[pTone] * 0.01;
            tToneLo = sk::dbToLin (-9.0 * std::max (0.0, t) + 3.0 * std::max (0.0, -t)); tToneHi = sk::dbToLin (t > 0 ? 8.0 * t : 20.0 * t);
            hot.bandpass (sr, prm[pHowl], 1.6);
            if (prm[pWidth] != widthWas || springs != springsWas) { widthWas = prm[pWidth]; springsWas = springs; placeSprings (fresh); buildDrives(); }
        }

        int orderOf (int k) const { int n = 0; for (int o : order) if (o < springs && n++ == k) return o; return 0; }

        void applyMaterial()
        {
            material = wantMaterial; spec = &specOf (material);
            const int K = std::max (1, (int) std::lround (sr / (2.0 * spec->fc)));
            low.set (spec->stages, K);
            high.set (24, 1);
            const double fc = std::min (sr * 0.45, sr / (2.0 * K) * 0.96);
            lpA.lowpass (sr, fc, 0.5412); lpB.lowpass (sr, fc, 1.3066);
            hpHf.highpass (sr, std::min (fc * 1.15, 9000.0), 0.7); lpHf.lowpass (sr, 15000.0, 0.7);
            hpC = std::exp (-sk::twoPi * 22.0 / sr); cutC = 1.0 - std::exp (-sk::twoPi * spec->lowCut / sr);   // the loop only loses rumble; the spring's own thin low end is on the way in
            for (int i = 0; i < kModes; ++i)
            {
                static const double ratio[kModes] = { 1.0, 1.59, 2.31, 3.47, 5.12, 8.30, 13.1, 20.7 }, secs[kModes] = { 0.065, 0.055, 0.045, 0.038, 0.032, 0.028, 0.022, 0.017 };
                const double f = std::min (spec->pan * ratio[i], sr * 0.4), r = std::exp (-1.0 / (secs[i] * sr * std::sqrt (185.0 / std::max (45.0, spec->pan)) * 0.9));
                mdA[i] = 2.0 * r * std::cos (sk::twoPi * f / sr); mdB[i] = -r * r; mdG[i] = std::sin (sk::twoPi * f / sr) * (i == 0 ? 1.0 : 0.75 / (1.0 + 0.22 * i));
            }
            colour.peaking (sr, spec->toneHz, spec->toneQ, spec->toneDb);
            clearAudio();
        }

        // everything that rings goes quiet (the settings and the swing stay)
        void clearAudio()
        {
            std::fill (line.begin(), line.end(), 0.0f); std::fill (lineHf.begin(), lineHf.end(), 0.0f);
            low.clear(); high.clear(); wpos = 0;
            for (int i = 0; i < kLanes; ++i)
            {
                cutS[i] = fb[i] = fbHf[i] = dampS[i] = hpX[i] = hpY[i] = toneS[i] = 0.0; env[(size_t) i] = 0.0; envIn[(size_t) i] = 0.0; dcX[i] = dcY[i] = 0.0;
                impA[i] = impN[i] = nLp[i] = 0.0; impT[i] = 1.0e9;
                for (auto* z : { &zA, &zB, &zHp, &zLp, &zHot, &zCol, &zHp2 }) (*z)[i] = { 0.0, 0.0 };
            }
            for (int i = 0; i < kModes; ++i) md1[i] = md2[i] = 0.0;
            shoveT = 1.0e9; shoveA = 0.0;
        }

        void restart()
        {
            order = breakOrder (seed);
            sk::Rng r; r.seed (seed * 747796405u + 11u);
            for (int i = 0; i < kSprings; ++i)
            {
                tune[(size_t) i] = 1.0 + 0.022 * r.bip();
                for (int q = 0; q < 3; ++q) { drPh[(size_t) i][(size_t) q] = r.uni(); drHz[(size_t) i][(size_t) q] = r.range (0.17, 0.6) * (1.0 + 2.1 * q); }
            }
            rng.seed (seed * 1664525u + 1013904223u);
            for (int i = 0; i < kSprings; ++i) { swP[(size_t) i] = swV[(size_t) i] = dlyStep[(size_t) i] = dlyHfStep[(size_t) i] = pullP[(size_t) i] = pullV[(size_t) i] = slapShow[(size_t) i] = 0.0; }
            kicks = snaps = 0; kickForce = 0; held = -1; wheel = 0.0; noteOct = noteS = 0.0;
            tick = tickPos = rattlePend = 0; laneTurn = 0; quiet = 0; asleep = true; onsetHold = 0; envFast.v = envSlow.v = 0.0; glow = 0.0; eightLanes = false;
            clearAudio();
        }

        // the smoothed values at their targets (a fresh start)
        void snap()
        {
            fresh = false;
            stretchS = prm[pStretch] * 0.01; noteS = noteOct; chirpS = prm[pChirp] * 0.01;
            drive = tDrive; heatS = heat; mixDry = tDry; mixWet = tWet; gOut = tOut; toneLo = tToneLo; toneHi = tToneHi;
            brokenWas = brokenNow;
            for (int i = 0; i < kSprings; ++i)
            {
                wear[(size_t) i] = tWear[(size_t) i]; broken[(size_t) i] = tBroken[(size_t) i];
                on[(size_t) i] = i < springs ? 1.0 : 0.0;
                swP[(size_t) i] = restOf (i);
                pullP[(size_t) i] = prm[pPull] > 0.5f ? pullTarget (i) : 0.0;
                setDelayTarget (i); dly[(size_t) i] = dlyT[(size_t) i]; dlyHf[(size_t) i] = dlyHfT[(size_t) i];
            }
            eightLanes = springs > 4;
            shapeHeat(); shareS = 1.0 / std::sqrt ((double) springs);
            for (int i = 0; i < kLanes; ++i) { aLow[i] = (float) (coefNow() * (i < kSprings && broken[(size_t) i] ? 0.6 : 1.0)); aHigh[i] = (float) (-0.62 * chirpS); aStep[i] = 0.0f; inG[i] = outG[i] = inStep[i] = outStep[i] = 0.0; }
            for (int i = 0; i < kSprings; ++i) { setLoss (i); loss[i] = lossS[i] = lossT[i]; lossStep[i] = 0.0; norm[i] = normT[i]; dampP[i] = dampT[i]; inG[i] = on[(size_t) i]; outG[i] = outGain (i); }
            driveNow = drive; driveStep = 0.0; bodyS = 1.0 / springs;
        }

        //---------------------------------------------------------------- where the springs stand
        void placeSprings (bool now)
        {
            static const double az51[kSprings] = { -30.0, 30.0, -110.0, 110.0, -70.0, 70.0 };
            static const double az71[kSprings] = { -30.0, 30.0, -110.0, 110.0, -150.0, 150.0 };
            const double w = prm[pWidth] * 0.01;
            for (int i = 0; i < kSprings; ++i)
            {
                // stereo: evenly from left to right, neighbours in number on opposite sides
                static const int seat[kSprings][kSprings] = { { 0 }, { 0, 1 }, { 0, 2, 1 }, { 0, 3, 1, 2 }, { 0, 4, 1, 3, 2 }, { 0, 5, 1, 4, 2, 3 } };
                const double pos = springs <= 1 || i >= springs ? 0.0 : (2.0 * seat[springs - 1][i] / (springs - 1) - 1.0) * w;
                lanePan[(size_t) i] = pos;
                double az;
                if (springs == 1) az = 0.0;
                else if (springs == 3) { static const double a3[3] = { -60.0, 60.0, 180.0 }; az = i < 3 ? a3[i] * (i < 2 ? std::max (0.0, w) : 1.0) : 0.0; if (i == 2) az = w > 0.4 ? 180.0 : 0.0; }
                else az = (outMode == sk::OutMode::surround71 || outMode == sk::OutMode::binaural ? az71[i] : az51[i]) * w;
                laneAz[(size_t) i] = az * sk::pi / 180.0;
                double gl, gr; sk::panGains (pos, gl, gr);
                spatial.place (panT[(size_t) i], laneAz[(size_t) i], 0.0, gl * 0.7071, gr * 0.7071);
                if (now) pan[(size_t) i] = panT[(size_t) i];
            }
            placed = true;
        }

        // how much of each input channel drives each spring: a little of everything, more of what is near it
        void buildDrives()
        {
            static const double chAz[8] = { -30.0, 30.0, 0.0, 0.0, -110.0, 110.0, -150.0, 150.0 };
            for (int i = 0; i < kSprings; ++i)
                for (int c = 0; c < 8; ++c)
                {
                    double g = 0.0;
                    if (inCount <= 2) { if (c < 2) g = 0.5 * (1.0 + 0.6 * lanePan[(size_t) i] * (c == 0 ? -1.0 : 1.0)); }
                    else if (c != 3 && c < inCount)
                    {
                        const double d = std::cos (laneAz[(size_t) i] - chAz[c] * sk::pi / 180.0);
                        g = 0.28 + 0.42 * std::max (0.0, d) * std::max (0.0, d);
                    }
                    driveT[i][c] = g;
                    if (fresh) driveM[i][c] = g;
                }
        }

        //---------------------------------------------------------------- the swing in the pan
        double restOf (int i) const { return broken[(size_t) i] ? 0.72 : 0.0; }

        // a slap or a pluck: a contact pulse (shorter when harder) and a scrape of metal
        void strike (int i, double force, double sign)
        {
            force = sk::clampd (force, 0.0, 1.4); const double g = spec->slap;
            impA[i] = (impT[i] < impLen[i] ? 0.4 * impA[i] : 0.0) + sign * 1.05 * g * std::pow (force, 1.6);
            impT[i] = 0.0; impLen[i] = std::max (3.0, spec->contact * 0.001 * sr * (1.9 - 1.35 * std::min (1.0, force)));
            impN[i] = std::max (impN[i], (broken[(size_t) i] ? 1.5 : 0.55) * g * std::pow (force, 1.9));
            if (broken[(size_t) i]) impLen[i] = std::max (3.0, 0.4 * impLen[i]);   // a loose end clatters
            slapShow[(size_t) i] = std::max (slapShow[(size_t) i], std::min (1.0, force));
        }

        void shake (double force, double pitchJolt)
        {
            const double w = spec->swing * sk::twoPi, v = 0.55 + 5.2 * std::pow (force, 1.4);
            for (int i = 0; i < springs; ++i)
            {
                const double r = rng.range (0.72, 1.18), sg = (i & 1) ? -1.0 : 1.0;
                swV[(size_t) i] += sg * w * v * r;
                pullV[(size_t) i] += pitchJolt * 1.5 * force * force * rng.bip();
            }
        }

        void snapSpring (int i)
        {
            ++snaps;
            broken[(size_t) i] = true;
            strike (i, 1.35, 1.0);
            impLen[i] = std::max (3.0, 0.00008 * sr); impN[i] = 1.1;
            pullV[(size_t) i] += 9.0;
            for (int k = 0; k < springs; ++k) if (k != i) swV[(size_t) k] += (rng.uni() < 0.5 ? -1.0 : 1.0) * spec->swing * sk::twoPi * rng.range (0.9, 2.0);
            swV[(size_t) i] += spec->swing * sk::twoPi * 4.0;
            shoveA = 0.14; shoveT = 0.0; shoveLen = 0.003 * sr;
        }

        double pullTarget (int i) const
        {
            double t = prm[pPull] > 0.5f ? prm[pBoing] * 0.0085 : 0.0;
            if (held >= 0) t += heldBy * (i == held ? 0.95 : 0.30);
            return t;
        }

        //---------------------------------------------------------------- the control step (every 16 core samples)
        double coefNow() const { return -chirpS * spec->maxA; }   // to the right the highs come first (a < 0)

        void setDelayTarget (int i)
        {
            const size_t k = (size_t) i;
            double t = spec->trip * spec->spread[k] * tune[k] * std::pow (2.0, -octaves (i)) * sr;
            t *= 1.0 + 0.16 * wear[k];                               // worn springs sag
            if (broken[k]) t *= 0.42;                                // what is left of a broken one
            double dr = 0.0; for (int q = 0; q < 3; ++q) dr += sk::sin01 (drPh[k][(size_t) q]) / (1.0 + q);
            t *= 1.0 + 0.0011 * (spec->drift + 2.0 * wear[k]) * dr;
            dlyT[k] = sk::clampd (t - low.meanDelay(), 6.0, ringSize - 16.0);
            dlyHfT[k] = sk::clampd (0.47 * t - high.meanDelay(), 6.0, ringSize / 2 - 16.0);
        }

        // the loss of each trip, from Decay: 60 dB in that time at 500 Hz, the highs sooner
        void setLoss (int i)
        {
            const size_t k = (size_t) i;
            const double w5 = sk::twoPi * 500.0 / sr, w4 = sk::twoPi * std::min (4000.0, sr * 0.4) / sr;
            double rt = std::max (0.05, (double) prm[pDecay]) * (1.0 - 0.45 * wear[k]);
            if (broken[k]) rt = std::min (0.45, 0.35 * rt);
            const double T = (dly[k] + low.groupDelay (w5, aLow[i]) + 2.0) / sr;
            const double g = std::pow (10.0, -3.0 * T / rt);
            const double share = spec->damp * (broken[k] ? 0.5 : 1.0);
            const double m = std::max (0.03, std::pow (10.0, -3.0 * T / rt * (1.0 / share - 1.0))), m2 = std::min (0.999999, m * m);
            const double B = (1.0 - m2 * std::cos (w4)) / (1.0 - m2), p = B - std::sqrt (std::max (0.0, B * B - 1.0));
            dampT[i] = p;
            // what the damping and the low cut take at 500 Hz is given back, as far as the loop stays below 1
            const double h5 = (1.0 - p) / std::sqrt (1.0 - 2.0 * p * std::cos (w5) + p * p);
            const double c5 = std::sqrt ((2.0 - 2.0 * std::cos (w5)) / (1.0 - 2.0 * hpC * std::cos (w5) + hpC * hpC)) * 0.5 * (1.0 + hpC);
            lossT[i] = std::min (0.9995, g / std::max (0.2, h5 * c5));
            lossHf[i] = std::min (0.98, std::pow (10.0, -3.0 * (dlyHf[k] + high.meanDelay()) / sr / (rt * 0.45 * share)));
            // louder when it dies fast, quieter when it piles up, so Decay does not change the loudness much
            normT[i] = std::pow (1.0 - std::min (0.999, lossT[i] * lossT[i]), 0.30);
        }

        void shapeHeat()
        {
            satD = 0.55 + 2.2 * heatS; satB = 0.30 * heatS;
            const double b2 = satB * satB, n = 27.0 + 9.0 * b2;
            satB0 = sk::sat (satB); satG = 1.0 / (satD * (((27.0 + 3.0 * b2) * n - satB * (27.0 + b2) * 18.0 * satB) / (n * n)));
            const double u = sk::clampd ((heatS - 0.30) / 0.70, 0.0, 1.0);
            hotAmt = std::pow (u, 1.4);
            makeup = std::pow (drive, -0.62) * (1.0 + 2.4 * hotAmt);
        }

        double outGain (int i) const { return norm[i] * makeup * shareS * on[(size_t) i] * 1.55 * spec->level; }

        // the dip that hides a change of springs or of seed: down in 12 ms, the change once it is silent, up in 25 ms
        double nextDuck()
        {
            if (ducking && duck <= 0.0)
            {
                ducking = false;
                if (pendingSeed != 0u) { seed = pendingSeed; pendingSeed = 0u; fresh = true; restart(); widthWas = -1.0f; derive(); snap(); duck = 0.0; }
                else
                {
                    applyMaterial();
                    for (int i = 0; i < kSprings; ++i) { setDelayTarget (i); dly[(size_t) i] = dlyT[(size_t) i]; dlyHf[(size_t) i] = dlyHfT[(size_t) i]; dlyStep[(size_t) i] = dlyHfStep[(size_t) i] = 0.0; aLow[i] = (float) coefNow(); aStep[i] = 0.0f; setLoss (i); loss[i] = lossS[i] = lossT[i]; lossStep[i] = 0.0; norm[i] = normT[i]; dampP[i] = dampT[i]; }
                }
                for (int i = 0; i < kLanes; ++i) inG[i] = outG[i] = 0.0;
                asleep = false; quiet = 0;
            }
            else if (ducking) duck = std::max (0.0, duck - dt / 0.012);
            else if (duck < 1.0) duck = std::min (1.0, duck + dt / 0.025);
            return duck * duck * (3.0 - 2.0 * duck);
        }

        void control()
        {
            const double kS = kGlide, kF = kFast;
            stretchS += (prm[pStretch] * 0.01 - stretchS) * kS; noteS += (noteOct - noteS) * kS; chirpS += (prm[pChirp] * 0.01 - chirpS) * kF;
            drive += (tDrive - drive) * kF; heatS += (heat - heatS) * kF;
            toneLo += (tToneLo - toneLo) * kF; toneHi += (tToneHi - toneHi) * kF;
            shapeHeat();
            const double w = spec->swing * sk::twoPi;
            const float aNow = (float) coefNow();
            bool any5 = false;
            for (int i = 0; i < kSprings; ++i)
            {
                const size_t k = (size_t) i;
                const bool act = i < springs;
                on[k] += ((act ? 1.0 : 0.0) - on[k]) * kF; if (! act && on[k] < 1.0e-4) on[k] = 0.0;
                if (i >= 4 && (act || on[k] > 0.0)) any5 = true;
                aStep[i] = ((broken[k] ? aNow * 0.6f : aNow) - aLow[i]) / kTick; aHigh[i] = (float) (-0.62 * chirpS);
                lossS[i] += (lossT[i] - lossS[i]) * kF; lossStep[i] = (lossS[i] - loss[i]) / kTick; norm[i] += (normT[i] - norm[i]) * kF; dampP[i] += (dampT[i] - dampP[i]) * kF;
                if (broken[k] != tBroken[k]) { broken[k] = tBroken[k]; }
                wear[k] += (tWear[k] - wear[k]) * kS;

                // the pull along its length: held, or let go and boinging back
                const double tgt = pullTarget (i);
                if (held >= 0 || prm[pPull] > 0.5f) { const double was = pullP[k]; pullP[k] += (tgt - pullP[k]) * kPull; pullV[k] = 0.2 * (pullP[k] - was) / dt; }
                else
                {
                    const double wb = sk::twoPi * (3.2 + 0.32 * spec->swing);
                    pullV[k] += (-wb * wb * pullP[k] - 0.17 * wb * pullV[k]) * dt; pullP[k] = sk::clampd (pullP[k] + pullV[k] * dt, -1.2, 1.2);
                }

                // the swing across the pan, between its walls
                const double ww = broken[k] ? 2.1 * w : w, rest = restOf (i);
                if (broken[k] && envIn[k] > 1.0e-4) swV[k] += ww * std::min (1.0, envIn[k] * 3.0) * rng.bip() * 0.22;   // sound rattles a loose end
                swV[k] += (-ww * ww * (swP[k] - rest) - 0.11 * ww * swV[k]) * dt; swP[k] += swV[k] * dt;
                if (std::abs (swP[k]) > 1.0)
                {
                    const double sg = swP[k] > 0 ? 1.0 : -1.0, f = std::abs (swV[k]) / (w * 5.6);
                    if (swV[k] * sg > 0.0)
                    {
                        if (act && f > 0.02) strike (i, broken[k] ? std::min (1.2, 1.2 * f + 0.03) : f, sg);
                        swV[k] *= -spec->bounce * rng.range (0.85, 1.1);
                    }
                    swP[k] = sg;
                }
                slapShow[k] *= 0.985;
                for (int q = 0; q < 3; ++q) { drPh[k][(size_t) q] += drHz[k][(size_t) q] * dt; drPh[k][(size_t) q] -= std::floor (drPh[k][(size_t) q]); }
                setDelayTarget (i);
                dlyStep[k] = sk::clampd ((dlyT[k] - dly[k]) / kTick, -0.62, 0.62);
                dlyHfStep[k] = sk::clampd ((dlyHfT[k] - dlyHf[k]) / kTick, -0.62, 0.62);
                for (int v = 0; v < spatial.channels(); ++v) pan[k].g[v] += (panT[k].g[v] - pan[k].g[v]) * 0.3 * kF;
                for (int c = 0; c < 8; ++c) driveM[i][c] += (driveT[i][c] - driveM[i][c]) * kF;
            }
            if (laneTurn < kSprings) setLoss (laneTurn);
            if (++laneTurn >= kSprings) laneTurn = 0;
            if (any5 && ! eightLanes) eightLanes = true;
            else if (! any5 && eightLanes)
            {
                eightLanes = false;
                for (int i = 4; i < kLanes; ++i) { fb[i] = fbHf[i] = 0.0; env[(size_t) i] = 0.0; }
            }
            shareS += (1.0 / std::sqrt ((double) springs) - shareS) * kF;
            // what goes into each spring and what comes out, as ramps to the next step
            const double duckTo = nextDuck();
            for (int i = 0; i < kSprings; ++i) { inStep[i] = (on[(size_t) i] * duckTo - inG[i]) / kTick; outStep[i] = (outGain (i) * duckTo - outG[i]) / kTick; }
            driveStep = (drive - driveNow) / kTick; bodyS += (1.0 / springs - bodyS) * kF;
            glow += (sk::clampd (heatS * (0.35 + 2.0 * loudest), 0.0, 1.0) - glow) * 0.02;

            ++tick;
        }

        //---------------------------------------------------------------- the springs, one core sample
        struct Z { double a = 0, b = 0; };
        static inline double run (const sk::Biquad& f, Z& z, double x)
        {
            const double y = f.b0 * x + z.a;
            z.a = f.b1 * x - f.a1 * y + z.b;
            z.b = f.b2 * x - f.a2 * y;
            return y;
        }
        inline double readLine (const std::vector<float>& buf, int mask, int i, double d) const
        {
            const double rp = (double) wpos - 1.0 - d; const double fl = std::floor (rp); const int n = (int) fl; const double f = rp - fl;
            const double y0 = buf[(size_t) (((n - 1) & mask) * kLanes + i)], y1 = buf[(size_t) ((n & mask) * kLanes + i)],
                         y2 = buf[(size_t) (((n + 1) & mask) * kLanes + i)], y3 = buf[(size_t) (((n + 2) & mask) * kLanes + i)];
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }

        void core (const double* in, int nx, double* out)
        {
            const int nv = spatial.channels();
            for (int v = 0; v < nv; ++v) out[v] = 0.0;
            double pk = 0.0, sum = 0.0;
            for (int c = 0; c < nx; ++c) if (c != 3 || nx <= 2) { pk = std::max (pk, std::abs (in[c])); sum += in[c]; }

            // loud hits shake the pan (Rattle)
            const double fast = envFast.process (nx <= 2 ? 0.5 * sum : 0.4 * sum), slow = envSlow.process (nx <= 2 ? 0.5 * sum : 0.4 * sum);
            if (onsetHold > 0) --onsetHold;
            else if (prm[pRattle] > 0.0f && fast > 0.045 && fast > 1.7 * slow)
            {
                onsetHold = (int) (0.10 * sr); rattlePend = (int) (0.004 * sr);   // wait for the hit's peak
            }
            if (rattlePend > 0 && --rattlePend == 0) shake (prm[pRattle] * 0.01 * std::min (1.0, 0.25 + 1.5 * fast), 0.5);

            if (++tickPos >= kTick) { tickPos = 0; control(); }

            bool struck = shoveT < shoveLen;
            for (int i = 0; i < springs; ++i) struck = struck || impT[i] < impLen[i] || impN[i] > 1.0e-6;
            if (asleep)
            {
                if (pk < 1.0e-7 && ! struck) return;
                asleep = false; quiet = 0;
            }

            // the pan's modes, pushed by the kick and by every slap
            double push = 0.0;
            if (shoveT < shoveLen) { push = shoveA * std::sin (sk::pi * shoveT / shoveLen); shoveT += 1.0; }

            const int n = eightLanes ? kSprings : 4;
            float toLow[kLanes] = {}, toHigh[kLanes] = {}, fromLow[kLanes], fromHigh[kLanes];
            double slaps = 0.0, hitNow[kLanes] = {};
            for (int i = 0; i < n; ++i)
            {
                const size_t k = (size_t) i;
                double x = 0.0; for (int c = 0; c < nx; ++c) x += in[c] * driveM[i][c];
                x *= inG[i]; inG[i] += inStep[i]; aLow[i] += aStep[i];
                envIn[k] = std::max (std::abs (x), envIn[k] * envC);

                cutS[i] += cutC * (x - cutS[i]); x -= cutS[i];

                double hit = 0.0;
                if (impT[i] < impLen[i]) { hit = impA[i] * std::sin (sk::pi * impT[i] / impLen[i]); impT[i] += 1.0; }
                if (impN[i] > 1.0e-6) { const double nz = rng.bip(); nLp[i] += 0.35 * (nz - nLp[i]); hit += impN[i] * (nz - 0.7 * nLp[i]) * 0.55; impN[i] *= impDec; }
                slaps += hit; hitNow[i] = hit;

                // into the spring through the valve; the feedback comes back with it
                const double exc = driveNow * (x + 1.25 * hit + 0.30 * push);
                const double s = (sk::sat (satD * (exc + fb[i]) + satB) - satB0) * satG;
                dcY[i] = s - dcX[i] + 0.9985 * dcY[i]; dcX[i] = s;
                line[(size_t) (wpos * kLanes + i)] = (float) dcY[i];
                toLow[i] = (float) (readLine (line, ringMask, i, dly[k]) + driveNow * 1.6 * hit);   // a slap is heard at once
                dly[k] += dlyStep[k];

                // above the transition: shorter, quieter
                const double h = run (hpHf, zHp2[i], run (hpHf, zHp[i], x * driveNow + 1.1 * driveNow * hit));
                lineHf[(size_t) ((wpos & (ringSize / 2 - 1)) * kLanes + i)] = (float) (sk::sat (0.6 * (h + fbHf[i])) / 0.6);
                toHigh[i] = (float) (readLine (lineHf, ringSize / 2 - 1, i, dlyHf[k]) + 1.0 * driveNow * hit);
                dlyHf[k] += dlyHfStep[k];
            }
            driveNow += driveStep;
            wpos = (wpos + 1) & ringMask;
            low.process (toLow, aLow, fromLow, eightLanes);
            high.process (toHigh, aHigh, fromHigh, eightLanes);

            double body = 0.0;
            const double strikeIn = 0.085 * push + 0.045 * slaps;
            for (int m = 0; m < kModes; ++m) { const double y = mdG[m] * strikeIn + mdA[m] * md1[m] + mdB[m] * md2[m]; md2[m] = md1[m]; md1[m] = y; body += y; }

            const double hfG = spec->hf, bodyG = 0.9 * duck * bodyS;
            loudest = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const size_t k = (size_t) i;
                double y = run (lpB, zB[i], run (lpA, zA[i], fromLow[i]));
                dampS[i] = dampP[i] * dampS[i] + (1.0 - dampP[i]) * y; y = dampS[i];
                const double hp = 0.5 * (1.0 + hpC) * (y - hpX[i]) + hpC * hpY[i]; hpX[i] = y; hpY[i] = hp; y = hp;
                const double hotY = run (hot, zHot[i], y);
                // Heat: the favoured band is fed back a little harder than it dies, so it grows until the valve stops it
                loss[i] += lossStep[i];
                fb[i] = y * loss[i] + (broken[k] ? 0.35 : 1.0) * hotY * hotAmt * std::max (0.0, 1.30 - loss[i]);
                const double yh = run (lpHf, zLp[i], fromHigh[i]);
                fbHf[i] = yh * lossHf[i];

                double o = y + hfG * yh;
                env[k] = std::max (std::abs (o), env[k] * envC);
                loudest = std::max (loudest, env[k]);
                o += (broken[k] ? 1.1 : 0.25) * hitNow[i];   // metal on metal
                if (wear[k] > 0.01)
                {
                    // it buzzes where it touches the pan
                    const double b = broken[k] ? 1.0 : 0.4 * wear[k] * wear[k];
                    const double near = broken[k] ? sk::clampd (1.15 - std::abs (std::abs (swP[k]) - 1.0) / 0.32, 0.12, 1.0) : 0.5 + 0.5 * std::abs (swP[k]);
                    const double e = env[k] + 1.0e-6, bz = sk::sat (5.0 * o / e) * e;
                    o += b * (0.28 * near * bz - 0.72 * o);
                }
                o = run (colour, zCol[i], o);
                toneS[i] += toneC * (o - toneS[i]);
                o = toneS[i] * toneLo + (o - toneS[i]) * toneHi;
                const double lane = o * outG[i] + body * bodyG * on[k];
                outG[i] += outStep[i];
                for (int v = 0; v < nv; ++v) out[v] += lane * pan[k].g[v];
            }

            if (pk < 1.0e-6 && loudest < 1.0e-6 && ! struck && std::abs (body) < 1.0e-6) { if (++quiet > (int) (0.7 * sr)) { asleep = true; clearAudio(); } }
            else quiet = 0;
        }

        //---------------------------------------------------------------- state
        static constexpr int kModes = 8;
        static constexpr double kGlide = 0.0095, kFast = 0.012, kPull = 0.02;   // a control step (0.33 ms): 35, 28 and 17 ms
        double hostRate = 48000.0, sr = 48000.0, dt = 16.0 / 48000.0, hostK = 0.002;
        int over = 1, phase = 0;
        std::array<float, kNumParams> prm {};
        bool haveParams = false, fresh = true, ran = false, placed = false;
        unsigned int seed = 1, pendingSeed = 0;
        const Spec* spec = &specOf (0);
        int material = 0, wantMaterial = 0, springs = 3, springsWas = -1; float widthWas = -1.0f;

        Chain low, high;
        std::vector<float> line, lineHf; int ringSize = 0, ringMask = 0, wpos = 0;
        float aLow[kLanes] = {}, aHigh[kLanes] = {}, aStep[kLanes] = {};
        double lossT[kLanes] = {}, lossS[kLanes] = {}, lossStep[kLanes] = {}, bodyS = 0.3, shareS = 0.6, dampT[kLanes] = {}, normT[kLanes] = {}, inG[kLanes] = {}, inStep[kLanes] = {}, outG[kLanes] = {}, outStep[kLanes] = {}, driveNow = 1.0, driveStep = 0.0;
        std::array<double, kSprings> dly {}, dlyT {}, dlyStep {}, dlyHf {}, dlyHfT {}, dlyHfStep {}, tune {}, on {}, wear {}, tWear {};
        std::array<bool, kSprings> broken {}, tBroken {};
        std::array<int, kSprings> order = breakOrder (1);
        double fb[kLanes] = {}, fbHf[kLanes] = {}, loss[kLanes] = {}, lossHf[kLanes] = {}, norm[kLanes] = {}, dampS[kLanes] = {}, dampP[kLanes] = {}, hpX[kLanes] = {}, hpY[kLanes] = {}, toneS[kLanes] = {}, dcX[kLanes] = {}, dcY[kLanes] = {};
        std::array<double, kLanes> env {}, envIn {};
        std::array<Z, kLanes> zA {}, zB {}, zHp {}, zLp {}, zHot {}, zCol {}, zHp2 {};
        sk::Biquad lpA, lpB, hpHf, lpHf, hot, colour;
        double hpC = 0.99, toneC = 0.11, cutC = 0.01, cutS[kLanes] = {};
        double drive = 1.0, tDrive = 1.0, heat = 0.0, heatS = 0.0, satD = 0.55, satB = 0.0, satB0 = 0.0, satG = 1.8, hotAmt = 0.0, makeup = 1.0;
        double toneLo = 1.0, toneHi = 1.0, tToneLo = 1.0, tToneHi = 1.0, stretchS = 0.0, chirpS = 0.0;
        // the swing, the pull, the slaps, the pan
        std::array<double, kSprings> swP {}, swV {}, pullP {}, pullV {}, slapShow {};
        std::array<std::array<double, 3>, kSprings> drPh {}, drHz {};
        double impA[kLanes] = {}, impT[kLanes] = {}, impLen[kLanes] = {}, impN[kLanes] = {}, nLp[kLanes] = {};
        double impDec = 0.994, shoveA = 0.0, shoveT = 1.0e9, shoveLen = 1.0;
        double mdA[kModes] = {}, mdB[kModes] = {}, mdG[kModes] = {}, md1[kModes] = {}, md2[kModes] = {};
        int held = -1; double heldBy = 0.0, wheel = 0.0, noteOct = 0.0, noteS = 0.0;
        int kicks = 0, snaps = 0, brokenNow = 0, brokenWas = 0; float kickForce = 0.0f;
        sk::Rng rng;
        sk::Env envFast, envSlow; double envC = 0.999, loudest = 0.0, glow = 0.0;
        int onsetHold = 0, rattlePend = 0, tick = 0, tickPos = 0, laneTurn = 0, quiet = 0;
        bool asleep = true, eightLanes = false, ducking = false; double duck = 1.0;
        // the room and the way out
        sk::Spatial spatial; sk::Bus bus; std::array<sk::Pan, kSprings> pan {}, panT {};
        std::array<double, kSprings> lanePan {}, laneAz {};
        double driveM[kSprings][8] = {}, driveT[kSprings][8] = {}; int inCount = 2;
        std::array<std::array<sk::Biquad, 2>, 8> aaIn; std::array<std::array<sk::Biquad, 2>, sk::MaxV> aaOut; std::array<double, sk::MaxV> coreOut {};
        sk::OutMode outMode = sk::OutMode::stereo;
        double mixDry = 1.0, mixWet = 0.8, gOut = 1.0, tDry = 1.0, tWet = 0.8, tOut = 1.0;
        sk::Limiter lim;
        sk::Capture capture; std::vector<float> mAudio, mMeta; int cap = 0, memVersion = 0; bool captureAllowed = true;
    };
}
