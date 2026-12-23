#pragma once

// Forsaken's ending (plain C++, no JUCE): everything after the cut, made from the moment just before it. One Voice carries every
// channel of the track (stereo, or up to 7.1): the place that is held, its pieces, the flickers, grains and slams are decided once
// for all of them, so the sounds between the speakers stay where they were; level, join and filters are each channel's own.
//
//   history  the last 1.5 s before the cut of every channel, and two sums of them (left + right, left - right) to compare places by.
//            Live, the voice starts on the engine's own ring and takes its copy a little at a time while it plays.
//   Hold     a 1 s loop that goes on where the history stops: pieces of the last moment (Grab), each laid over the end of the
//            one before where the two waveforms agree best, at equal power whatever their likeness. The region is shortened when
//            its level is far from the level at the cut (an attack just before it is not repeated), and a rising or falling level
//            in it is evened out. The join itself is exact: the difference between the held piece and the real end of each channel is
//            carried on by linear prediction (Burg) and fades within 8 ms (sooner when the prediction stops making sense), so sample, slope and tone run through the cut.
//   ending   ten ways to collapse: the Hold is read like a tape at a moving speed, through a moving filter, a drive that works
//            on the sound's own level, and a gain, with grains, shards, a backward read or slams beside it. Every ending starts as
//            the untouched Hold and moves away from it in the first milliseconds. The LFE only follows the tape, the filters and the gain.
//   Space    a reverb of the ending only: one room, heard in each pair of speakers as loud as that pair was.
//
// An ending depends only on its history, settings, seed and variation number, never on the host's blocks: live, in the window
// and in the exported files it is the same. No allocation after prepare() / allocate(). The work is spread by the ending's own
// clock: the Hold grows by 5 samples a sample (0.2 s in all), and its loop is closed over the hundred samples after that.

#include "SkDsp.h"
#include "ForsakenParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>
#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
 #include <emmintrin.h>
 #define FSK_SSE 1
#elif defined(__ARM_NEON) || defined(_M_ARM64)
 #include <arm_neon.h>
 #define FSK_NEON 1
#endif

namespace fsk
{
    // Four floats at a time (n a multiple of 4).
    namespace v4
    {
       #if FSK_SSE
        using F = __m128;
        inline F load (const float* p) { return _mm_loadu_ps (p); }
        inline void store (float* p, F a) { _mm_storeu_ps (p, a); }
        inline F all (float x) { return _mm_set1_ps (x); }
        inline F mul (F a, F b) { return _mm_mul_ps (a, b); }
        inline F add (F a, F b) { return _mm_add_ps (a, b); }
        inline F top (F a, F b) { return _mm_max_ps (a, b); }
        inline F mag (F a) { return _mm_andnot_ps (_mm_set1_ps (-0.0f), a); }
       #elif FSK_NEON
        using F = float32x4_t;
        inline F load (const float* p) { return vld1q_f32 (p); }
        inline void store (float* p, F a) { vst1q_f32 (p, a); }
        inline F all (float x) { return vdupq_n_f32 (x); }
        inline F mul (F a, F b) { return vmulq_f32 (a, b); }
        inline F add (F a, F b) { return vaddq_f32 (a, b); }
        inline F top (F a, F b) { return vmaxq_f32 (a, b); }
        inline F mag (F a) { return vabsq_f32 (a); }
       #else
        struct F { float v[4]; };
        inline F load (const float* p) { F r; for (int i = 0; i < 4; ++i) r.v[i] = p[i]; return r; }
        inline void store (float* p, F a) { for (int i = 0; i < 4; ++i) p[i] = a.v[i]; }
        inline F all (float x) { return { { x, x, x, x } }; }
        inline F mul (F a, F b) { for (int i = 0; i < 4; ++i) a.v[i] *= b.v[i]; return a; }
        inline F add (F a, F b) { for (int i = 0; i < 4; ++i) a.v[i] += b.v[i]; return a; }
        inline F top (F a, F b) { for (int i = 0; i < 4; ++i) a.v[i] = std::max (a.v[i], b.v[i]); return a; }
        inline F mag (F a) { for (int i = 0; i < 4; ++i) a.v[i] = std::abs (a.v[i]); return a; }
       #endif
        inline float sum (F a) { float t[4]; store (t, a); return (t[0] + t[1]) + (t[2] + t[3]); }
        inline float most (F a) { float t[4]; store (t, a); return std::max (std::max (t[0], t[1]), std::max (t[2], t[3])); }
        inline float dot (const float* a, const float* b, int n)
        {
            F s = all (0.0f), z = all (0.0f); int i = 0;
            for (; i + 7 < n; i += 8) { s = add (s, mul (load (a + i), load (b + i))); z = add (z, mul (load (a + i + 4), load (b + i + 4))); }
            for (; i + 3 < n; i += 4) s = add (s, mul (load (a + i), load (b + i)));
            return sum (add (s, z));
        }
        // the dot product with b, and b with itself
        inline void dot2 (const float* a, const float* b, int n, float& ab, float& bb)
        {
            F s = all (0.0f), z = all (0.0f);
            for (int i = 0; i + 3 < n; i += 4) { const F y = load (b + i); s = add (s, mul (load (a + i), y)); z = add (z, mul (y, y)); }
            ab = sum (s); bb = sum (z);
        }
        inline float peak (const float* a, int n, int step = 4) { F m = all (0.0f); for (int i = 0; i + 3 < n; i += step) m = top (m, mag (load (a + i))); return most (m); }
    }

    using sk::clampd;
    constexpr int kMaxCh = 8;   // L R C LFE Ls Rs Lsr Rsr
    inline double smooth (double x) { x = clampd (x, 0.0, 1.0); return x * x * (3.0 - 2.0 * x); }
    inline double st2r (double st) { return std::exp2 (st / 12.0); }

    // Exit points fall on whole milliseconds, so the time in a file's name is the exact place to stop the source at.
    inline int cutSample (double where, int len, double sr)
    {
        const double ms = std::round (clampd (where, 0.0, 1.0) * len / sr * 1000.0);
        return std::max (std::min (len, (int) std::ceil (0.002 * sr)), std::min (len, (int) std::lround (ms * sr / 1000.0)));
    }

    struct Settings
    {
        int ending = eFizzle;
        double T = 0.7, force = 0.5, space = 0.2, pitch = 0, tone = 0, scatter = 0.25, layer = 0, grab = 0.12, vary = 0.4;

        static Settings from (const float* p)
        {
            Settings s;
            s.ending = (int) clampd (std::lround (p[pEnding]), 0, kNumEndings - 1);
            s.T = clampd (p[pLength], 0.05, 4.0);
            s.force = clampd (p[pForce] * 0.01, 0.0, 1.0);
            s.space = clampd (p[pSpace] * 0.01, 0.0, 1.0);
            s.pitch = clampd (p[pPitch], -24.0, 24.0);
            s.tone = clampd (p[pTone] * 0.01, -1.0, 1.0);
            s.scatter = clampd (p[pScatter] * 0.01, 0.0, 1.0);
            s.layer = clampd (p[pLayer] * 0.01, -1.0, 1.0);
            s.grab = clampd (p[pGrab] * 0.001, 0.02, 0.4);
            s.vary = clampd (p[pVary] * 0.01, 0.0, 1.0);
            return s;
        }
        // variation k: 0 is exactly as set, the others move by Vary
        void varied (unsigned seed, int k)
        {
            if (k <= 0) return;
            sk::Rng r; r.seed (seed * 7919u + (unsigned) k * 104729u + 3u);
            T = clampd (T * std::exp2 (0.6 * vary * r.bip()), 0.05, 5.0);
            pitch += 5.0 * vary * r.bip();
            force = clampd (force + 0.3 * vary * r.bip(), 0.0, 1.0);
            tone = clampd (tone + 0.3 * vary * r.bip(), -1.0, 1.0);
            scatter = clampd (scatter + 0.3 * vary * r.bip(), 0.0, 1.0);
        }
        double effSpace() const { return ending == eSmother ? std::max (space, 0.0) * 0.85 + 0.15 : space; }
        double rt60() const { const double s = effSpace(); return 0.25 + 3.0 * std::pow (s, 1.4); }
        double tail() const { return std::max (effSpace() > 0.004 ? rt60() : 0.0, layer != 0.0 ? 0.35 : 0.0); }
        double total() const { return T + tail(); }
    };

    // State-variable filter (trapezoidal), safe to move; one set of numbers for all channels.
    struct Svf
    {
        double g = 1, k = 1, a1 = 0, a2 = 0, a3 = 0;
        double s1[kMaxCh] = {}, s2[kMaxCh] = {};
        void reset() { for (int c = 0; c < kMaxCh; ++c) s1[c] = s2[c] = 0.0; }
        void set (double sr, double f, double q)
        {
            g = std::tan (sk::pi * clampd (f, 8.0, sr * 0.45) / sr); k = 1.0 / q;
            a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
        }
        inline void tick (int c, double x, double& bp, double& lp)
        {
            const double v3 = x - s2[c], v1 = a1 * s1[c] + a2 * v3, v2 = s2[c] + a2 * s1[c] + a3 * v3;
            s1[c] = 2.0 * v1 - s1[c]; s2[c] = 2.0 * v2 - s2[c];
            bp = v1; lp = v2;
        }
        inline double lowpass (int c, double x) { double b, l; tick (c, x, b, l); return l; }
        inline double highpass (int c, double x) { double b, l; tick (c, x, b, l); return x - k * b - l; }
        inline double bandpass (int c, double x) { double b, l; tick (c, x, b, l); return b * k; }
    };

    // Where a channel stands: which pair it belongs to and which side of it (a centre or LFE is a pair of one).
    struct Group { int a, b; bool lfe; };
    inline constexpr Group kGroups[5] = { { 0, 1, false }, { 2, -1, false }, { 3, -1, true }, { 4, 5, false }, { 6, 7, false } };
    inline constexpr int kGroupOf[kMaxCh] = { 0, 0, 1, 2, 3, 3, 4, 4 };
    inline constexpr int kSideOf[kMaxCh] = { 0, 1, 2, 2, 0, 1, 0, 1 };   // left, right, in the middle

    // The two sums places are compared by (the LFE takes no part).
    inline void sums (const float* x, int n, float& plus, float& minus)
    {
        plus = x[0] + x[1]; minus = x[0] - x[1];
        if (n > 2) { plus += x[2]; minus += x[2]; plus += x[4] + x[5]; minus += x[4] - x[5]; }
        if (n > 6) { plus += x[6] + x[7]; minus += x[6] - x[7]; }
    }

    // The last kHistory of every channel, oldest first, and the two sums.
    struct Past { const float* ch[kMaxCh] = {}; const float* sum[2] = {}; };

    class Voice
    {
    public:
        static constexpr double kHistory = 1.5, kHoldSeconds = 1.0;
        static constexpr int kGrains = 24, kShards = 12, kTick = 16, kFill = 5, kOrder = 16, kPad = 8, kLeast = 24;
        static constexpr int kCopy = 32;                 // history samples taken over per sample
        static constexpr int kLater = 128;               // what can wait does until here
        static constexpr int kFirst = 288;               // how much of the Hold is there at the cut
        static constexpr int kAhead = 32;                // the join's prediction runs this far ahead
        static constexpr double kGrow = 1.6;

        void prepare (double sampleRate, int channels = 2)
        {
            sr = sampleRate;
            H = (int) (kHistory * sr); HL = (int) (kHoldSeconds * sr);
            have = 0; for (int c = 0; c < kMaxCh; ++c) for (auto* v : { &hist[c], &hold[c], &ahead[c] }) v->clear();
            allocate (channels);
            for (auto& m : sum) m.assign ((size_t) H, 0.0f);
            holdSum.assign ((size_t) (HL + 16), 0.0f);
            corrN = (int) (0.008 * sr);
            leap = sr > 60000.0 ? 16 : 8;                // (a level is found from some of the samples: reading the whole past would cost more than all the rest of the cut)
            lpcN = std::min (H, (int) (std::min (0.022, 1100.0 / sr) * sr)) & ~3;
            bf.assign ((size_t) lpcN + 8, 0.0f); bb.assign ((size_t) lpcN + 8, 0.0f); trace.assign ((size_t) lpcN, 0.0f);
            sk::Rng q; q.seed (12345u); for (auto& x : trace) x = (float) (0.001 * q.bip());
            for (auto& d : dec) d.assign ((size_t) (0.16 * sr) + 64, 0.0f);
            ref.assign ((size_t) (0.02 * sr) + 16, 0.0f);
            rev.prepare (sr, 2.0); rev.restart(); empty = true;
            (void) sinc();   // (made here, not on the audio thread)
            active = false; copyLeft = 0;
        }
        // room for this many channels (not on the audio thread)
        void allocate (int channels)
        {
            for (; have < std::min (channels, kMaxCh); ++have)
            {
                hist[have].assign ((size_t) H, 0.0f); hold[have].assign ((size_t) (kPad + HL + 16), 0.0f); ahead[have].assign ((size_t) (kOrder + (int) (0.008 * sr) + 8), 0.0f);
            }
        }

        // how much of the history an ending looks at (the rest of it need not be filled)
        int historyNeeded (const Settings& set) const { return set.ending == eSnapBack || set.ending == eJam ? H : std::min (H, (int) ((set.grab + 0.03) * sr) + 256); }
        int historyLength() const { return H; }
        float* history (int c) { return hist[c].data(); }   // oldest first; fill the last historyNeeded() of it, silence where there is nothing, then start()
        float* historySum (int k) { return sum[k].data(); }
        bool isActive() const { return active; }
        bool inSpace() const { return active && t >= Tn; }  // the ending itself is over
        double progress() const { return active ? std::min (1.0, (double) t / std::max (1, Tn)) : 0.0; }
        double level() const { return loudest; }
        int elapsed() const { return t; }
        const Settings& settings() const { return s; }
        void stop() { if (active) over(); }
        void fadeOut() { if (active && kill >= 1.0) { kill = 1.0 - 1.0e-9; killStep = 1.0 / (0.004 * sr); } }

        // The cut, from the voice's own history (stereo). gain: how loud the sound was being passed at this instant.
        void start (const Settings& set, unsigned seed, int variation, double gain)
        {
            copyLeft = 0; nch = 2;
            for (int c = 0; c < 2; ++c) from.ch[c] = hist[c].data();
            for (int k = 0; k < 2; ++k) from.sum[k] = sum[k].data();
            begin (set, seed, variation, gain);
        }
        // The cut, from a history that belongs to someone else and stays as it is for at least historyLength() / kCopy samples more
        void start (const Settings& set, unsigned seed, int variation, double gain, const Past& past, int channels)
        {
            nch = std::min (channels, have); from = past;
            begin (set, seed, variation, gain);
            copyLeft = active ? historyNeeded (set) : 0;
        }

        // one sample of the ending, added to the channels it has
        void process (double* out)
        {
            if (! active) return;
            if (copyLeft > 0 && t >= kLater) takeOver();
            if (avail < HL) for (int i = 0; i < kFill && avail < HL; ++i) fill();
            else if (closing >= 0) closeLoop();
            if (seek > 0 && t >= kLater) findSlam();
            const double u = (double) t / Tn;
            if (tick == 0) control (u);
            ++tick;
            const double fr = (double) tick / kTick;
            if (tick >= kTick) tick = 0;

            double y[kMaxCh] = {};
            if (t < Tn)
            {
                const double gm = m0.main + (m1.main - m0.main) * fr;
                double dry[kMaxCh], x[kMaxCh];
                const Place p0 (pos);
                for (int i = 0; i < lanes; ++i) { const int c = lane[i]; dry[c] = readTape (c, p0) + (t < corrN ? carriedOn (c) : 0.0); x[c] = dry[c] * gm; }
                pos = wrap (pos + m0.rate + (m1.rate - m0.rate) * fr);

                // Scatter: two copies that drift away, one to each side
                const double sg = (m0.side + (m1.side - m0.side) * fr);
                if (sg > 1.0e-5)
                {
                    const Place pa (sidePos[0]), pb (sidePos[1]); const double keep = 1.0 - 0.35 * m1.sideDuck, add = sg * gm;
                    for (int i = 0; i < groups; ++i)
                    {
                        const Group& q = kGroups[group[i]]; if (q.lfe) continue;
                        if (q.b < 0) { x[q.a] = x[q.a] * keep + 0.7071 * (readTape (q.a, pa) + readTape (q.a, pb)) * add; continue; }
                        const double a = readTape (q.a, pa) * 0.8 + readTape (q.b, pa) * 0.2, b = readTape (q.b, pb) * 0.8 + readTape (q.a, pb) * 0.2;
                        x[q.a] = x[q.a] * keep + a * add; x[q.b] = x[q.b] * keep + b * add;
                    }
                }
                for (int k = 0; k < 2; ++k) sidePos[k] = wrap (sidePos[k] + sideRate[k]);

                extras (u, x);

                // the strip: high-pass, low-pass (24 dB), drive on the sound's own level
                const double g = m0.gain + (m1.gain - m0.gain) * fr, shut = shut0 + (shut1 - shut0) * fr;
                const bool open = shut0 <= 0.0 && shut1 <= 0.0;            // wide open: nothing to do
                const bool driven = m1.drive > 1.001 || m0.drive > 1.001;
                const double k = m0.drive + (m1.drive - m0.drive) * fr;
                const int left = Tn - t;
                const double end = left < endN ? smooth ((double) left / endN) : 1.0, a = t < joinN ? smooth ((double) t / joinN) : 1.0;
                for (int i = 0; i < lanes; ++i)
                {
                    const int c = lane[i];
                    double v = hp.highpass (c, x[c]);
                    if (! open) v += (lp2.lowpass (c, lp1.lowpass (c, v)) - v) * shut;
                    if (driven && c != kLfe)
                    {
                        const double lvl = rmsG[kGroupOf[c]], sh = shape (v, k, lvl), w = 0.5 * (sh + shape (0.5 * (v + driveX[c]), k, lvl));
                        driveX[c] = v; v = w;
                    }
                    else driveX[c] = v;
                    y[c] = (dry[c] * (1.0 - a) + v * a) * g * end;
                    if (toned && c != kLfe) y[c] = shHi[c].process (shLo[c].process (y[c]));
                }
            }
            if (s.layer != 0.0 && first >= 0) addLayer (y);
            if (spacious)
            {
                double in = 0.0;
                for (int i = 0; i < groups; ++i) { const Group& q = kGroups[group[i]]; if (! q.lfe) in += q.b < 0 ? y[q.a] : 0.5 * (y[q.a] + y[q.b]); }
                double o[8], wl, wr; rev.processMulti (in * revIn * smooth ((double) t / (0.004 * sr)), o, wl, wr);
                for (int i = 0; i < groups; ++i)
                {   // each pair hears its own mixture of the room's eight echoes
                    const int n = group[i]; const double w = revOut[n];
                    if (n == 0) { y[0] += wl * w; y[1] += wr * w; }
                    else if (n == 1) y[2] += (o[0] + o[3] - o[4] - o[7]) * 0.55 * w;
                    else if (n == 3) { y[4] += (o[0] + o[2] - o[4] - o[6] + 0.5 * (o[3] - o[5])) * 0.55 * w; y[5] += (o[1] + o[3] - o[5] - o[7] + 0.5 * (o[4] - o[6])) * 0.55 * w; }
                    else if (n == 4) { y[6] += (o[0] - o[2] - o[4] + o[6] + 0.5 * (o[5] - o[1])) * 0.55 * w; y[7] += (o[1] - o[3] - o[5] + o[7] + 0.5 * (o[2] - o[6])) * 0.55 * w; }
                }
            }
            // the last quarter of the tail closes to nothing
            const int tl = total - Tn, left = total - t;
            const double close = tl > 0 ? smooth ((double) left / std::max (1.0, 0.3 * tl)) : 1.0;
            double g = outGain * (t >= Tn ? close : 1.0);
            if (kill < 1.0) { kill -= killStep; if (kill <= 0.0) { over(); return; } g *= kill; }
            for (int i = 0; i < lanes; ++i) out[lane[i]] += y[lane[i]] * g;
            if (++t >= total) over();
        }
        void process (double& outL, double& outR) { double o[kMaxCh] = {}; process (o); outL = o[0]; outR = o[1]; }   // (stereo)

    private:
        static constexpr int kLfe = 3;

        // (the room is emptied when an ending is over, not when the next one is wanted)
        void over() { active = false; if (! empty) { rev.restart(); empty = true; } }

        void begin (const Settings& set, unsigned seed, int variation, double gain)
        {
            s = set; s.varied (seed, variation);
            rng.seed (seed * 2654435761u + (unsigned) variation * 40503u + 11u);
            outGain = gain; kill = 1.0; killStep = 0.0;
            t = 0; Tn = std::max (64, (int) (s.T * sr)); total = std::max (Tn + 1, (int) (s.total() * sr));
            copyLeft = 0;
            measure();
            if (groups == 0) { active = false; return; }
            active = true;
            region();
            beginHold();
            while (avail < kFirst) fill();
            setUpEnding();
        }

        // the history becomes the voice's own, newest first
        void takeOver()
        {
            const int n = std::min (kCopy, copyLeft), at = H - historyNeeded (s) + copyLeft - n;
            for (int i = 0; i < lanes; ++i) std::memcpy (hist[lane[i]].data() + at, from.ch[lane[i]] + at, sizeof (float) * (size_t) n);
            for (int k = 0; k < 2; ++k) std::memcpy (sum[k].data() + at, from.sum[k] + at, sizeof (float) * (size_t) n);
            copyLeft -= n;
            if (copyLeft == 0)
            {
                for (int i = 0; i < lanes; ++i) from.ch[lane[i]] = hist[lane[i]].data();
                for (int k = 0; k < 2; ++k) from.sum[k] = sum[k].data();
                match = from.sum[matchK];
            }
        }

        //======================================================================
        // What each channel was at the cut; a pair that was silent stays silent
        void measure()
        {
            const int n20 = std::min (H, (int) (0.02 * sr)) & ~3;
            groups = lanes = 0; first = -1; peak = loudest = 0.0; double all = 0.0;
            for (int n = 0; n < 5; ++n)
            {
                const Group& q = kGroups[n]; if (q.a >= nch) break;
                double e[2] = {}, p = 0.0;
                for (int k = 0; k < (q.b < 0 ? 1 : 2); ++k)
                {
                    const float* x = from.ch[k == 0 ? q.a : q.b] + H;
                    p = std::max (p, (double) v4::peak (x - n20, n20, leap / 2)); e[k] = v4::dot (x - n20, x - n20, n20);
                }
                if (q.b < 0) e[1] = e[0];
                rmsG[n] = std::sqrt ((e[0] + e[1]) / (2.0 * n20)) + 1.0e-7; peakG[n] = p;
                const double m = std::sqrt (0.5 * (e[0] + e[1])) + 1.0e-12;
                bal[n][0] = std::sqrt (e[0]) / m; bal[n][1] = std::sqrt (e[1]) / m;
                if (p < 1.0e-5) continue;
                group[groups++] = n; lane[lanes++] = q.a; if (q.b >= 0) lane[lanes++] = q.b;
                peak = std::max (peak, p); loudest = std::max (loudest, rmsG[n]);
                if (! q.lfe) { if (first < 0) first = n; all += rmsG[n] * rmsG[n]; }
            }
            // the room: every pair hears it by its share of the sound
            double w = 0.0; for (int i = 0; i < groups; ++i) if (! kGroups[group[i]].lfe) w = std::max (w, rmsG[group[i]]);
            revIn = w > 0.0 ? w / std::sqrt (all) : 0.0;
            for (int i = 0; i < groups; ++i) revOut[group[i]] = kGroups[group[i]].lfe || w <= 0.0 ? 0.0 : rmsG[group[i]] / w;
            // a sound that cancels in mono is matched on its sides; only an LFE sounding: on that
            const int n = std::min (H, (int) (0.05 * sr)) & ~3;
            matchK = v4::dot (from.sum[0] + H - n, from.sum[0] + H - n, n) >= 0.02f * v4::dot (from.sum[1] + H - n, from.sum[1] + H - n, n) ? 0 : 1;
            match = first >= 0 ? from.sum[matchK] : from.ch[kLfe];
        }

        // how far back the last moment reaches: not over a big change of level
        void region()
        {
            const int fr = std::max (8, (int) (0.01 * sr)), want = std::min (H, (int) (s.grab * sr)), least = std::min (want, (int) (0.03 * sr));
            double lvl[64]; int n = 0;
            auto frame = [&] (int k)
            {
                const int at = H - (k + 1) * fr, m = fr & ~3;
                return 1.0e-9 + (first >= 0 ? std::max (v4::peak (from.sum[0] + at, m, 2 * leap), v4::peak (from.sum[1] + at, m, 2 * leap)) : v4::peak (match + at, m, 2 * leap));
            };
            for (int k = 0; k < std::min (64, want / fr); ++k)
            {
                const double p = std::log2 (frame (k));
                if (k > 0 && (k * fr >= least) && std::abs (p - lvl[0]) > 1.5) break;
                lvl[n++] = p;
            }
            G = clampi (n * fr, std::min (want, least), want);
            // the slope of the level, evened out (at most 12 dB over the region)
            slope = 0.0;
            if (n >= 3)
            {
                double sx = 0, sy = 0, sxx = 0, sxy = 0;
                for (int k = 0; k < n; ++k) { const double x = -(k + 0.5) * fr; sx += x; sy += lvl[k]; sxx += x * x; sxy += x * lvl[k]; }
                const double d = n * sxx - sx * sx;
                if (d > 0) slope = clampd ((n * sxy - sx * sy) / d, -2.0 / G, 2.0 / G) * std::log (2.0);
            }
            stepE = std::exp (-slope);
            R0 = H - G;
            V = std::max (16, std::min ((int) (0.010 * sr), G / 4));
        }
        static int clampi (int x, int lo, int hi) { return x < lo ? lo : (x > hi ? hi : x); }
        double evenAt (int i) const { return std::exp (-slope * (double) (i - H)); }

        // the start in [lo, hi] whose waveform is most like the one that ends / goes on at `at` (both are compared over len samples);
        // ends: they should also stand at the same height at their ends, which leaves the join less to correct
        int bestMatch (int at, int len, int lo, int hi, bool ends = false)
        {
            lo = std::max (lo, 0); hi = std::min (hi, H - len);
            if (hi <= lo) return clampi (lo, 0, std::max (0, H - len));
            // coarse: every `stride`-th place, over every second one of `sub` samples; the two interleaved copies lie flat in memory
            const int sub = std::max (1, (int) (sr / 24000.0)), st = sub * 2, stride = sub * std::max (1, (hi - lo) / (360 * sub));
            const int taps = std::min ((int) ref.size(), len / st) & ~3, room = (int) dec[0].size();
            for (int j = 0; j < taps; ++j) ref[(size_t) j] = match[at + j * st];
            for (int k = 0; k < 2; ++k) for (int i = lo + k * sub, j = 0; i < std::min (H, hi + len) && j < room; i += st, ++j) dec[k][(size_t) j] = match[i];
            const double lastV = match[at + len - 1], aa = v4::dot (ref.data(), ref.data(), taps) + 1.0e-12, per = ends ? 0.5 * taps / aa : 0.0;
            auto apart = [&] (int p) { const double d = lastV - match[p + len - 1]; return std::min (0.6, d * d * per); };
            int best = lo; double bs = -1.0e30;
            for (int p = lo; p <= hi; p += stride)
            {
                const int q = (p - lo) / sub; if (q / 2 + taps > room) break;
                float ab, bb2; v4::dot2 (ref.data(), dec[q & 1].data() + q / 2, taps, ab, bb2);
                const double v = ab / std::sqrt (((double) bb2 + 1.0e-12) * aa) - apart (p); if (v > bs) { bs = v; best = p; }
            }
            // fine: around it, over every `sub`-th sample
            auto score = [&] (int p)
            {
                const float* a = match + at; const float* b = match + p; float x0 = 0, x1 = 0, y0 = 0, y1 = 0;
                for (int i = 0; i + 2 * sub <= len; i += 2 * sub) { const float b0 = b[i], b1 = b[i + sub]; x0 += a[i] * b0; x1 += a[i + sub] * b1; y0 += b0 * b0; y1 += b1 * b1; }
                return (double) (x0 + x1) / std::sqrt (((double) (y0 + y1) + 1.0e-12) * aa * st / sub) - apart (p);
            };
            const int a = std::max (lo, best - stride), b = std::min (hi, best + stride), step = std::max (1, sub / 2);
            bs = -1.0e30; for (int p = a; p <= b; p += step) { const double v = score (p); if (v > bs) { bs = v; best = p; } }
            return best;
        }
        // how loud each pair must be played from here to be as loud as it was at the cut
        void pieceGain (int p, int len, double* g) const
        {
            const int step = std::max (3, (int) (sr / 12000.0)); const double es = std::exp (-slope * step), e0 = evenAt (p);
            for (int i = 0; i < groups; ++i)
            {
                const Group& q = kGroups[group[i]]; const float* a = from.ch[q.a]; const float* b = from.ch[q.b < 0 ? q.a : q.b];
                double e = 1.0e-14, v = e0; int n = 0;
                for (int k = p; k < std::min (H, p + len); k += step, ++n) { e += ((double) a[k] * a[k] + (double) b[k] * b[k]) * v * v; v *= es; }
                g[group[i]] = clampd (rmsG[group[i]] / std::sqrt (e / (2.0 * std::max (1, n))), 0.35, 2.8);
            }
        }

        //======================================================================
        // The Hold
        void beginHold()
        {
            avail = 0; closing = -1; closeAt = 0;
            const int tpl = std::min (V, G / 3);
            cur = bestMatch (H - tpl, tpl, std::max (R0, H - 2 * V - tpl - (int) (0.12 * sr)), H - 2 * V - tpl, true) + tpl;      // a place that goes on as the end would have
            pieceGain (cur, std::min (H - cur, (int) (0.02 * sr)), curG); curE = evenAt (cur);
            choosePiece();
            next = -1;
            // the difference to the real end of the sound, carried on by prediction and faded
            const int nLim = (int) (0.005 * sr), skip = std::max (1, (int) (sr / 16000.0)); const double back1 = 1.0 / stepE, backN = std::pow (back1, skip);
            for (int i = 0; i < lanes; ++i)
            {
                const int c = lane[i]; const float* h = from.ch[c]; const double cg = curG[kGroupOf[c]]; Join& q = join[c];
                float* d = ahead[c].data(); double lim = 1.0e-9, v = curE / stepE;       // d: the last kOrder of the difference, then what is predicted
                auto apart = [&] (int k) { return h[H - k] - (cur - k >= 0 ? h[cur - k] * v * cg : 0.0); };
                for (int k = 1; k <= kOrder; ++k, v *= back1) { const double e = apart (k); d[kOrder - k] = (float) e; lim = std::max (lim, std::abs (e)); }
                for (int k = kOrder + 1; k < nLim; k += skip, v *= backN) lim = std::max (lim, std::abs (apart (k)));    // how large the difference has been lately: a prediction that outgrows it is not worth following, and is gone by then
                q.most = (float) (kGrow * lim); q.done = 0; q.reach = corrN; q.from = -1;
                // a slow wave (the LFE, a bass far under the sampling rate) has no use for prediction: its difference goes on as the curve it is on
                const double d0 = d[kOrder - 1], s1 = (d0 - d[kOrder - 8]) / 7.0, s2 = (d[kOrder - 8] - d[kOrder - 15]) / 7.0;
                q.bend = (s1 - s2) / 7.0; q.lean = s1 + 3.5 * q.bend; q.last = d0;
                q.curve = c == kLfe || std::abs (q.bend) < 1.5e-4 * (48000.0 / sr) * (48000.0 / sr) * lim;
                if (q.curve) q.reach = (int) clampd (std::min (2.0 * lim / (std::abs (q.lean) + 1.0e-12), 1.4 * std::sqrt (2.0 * lim / (std::abs (q.bend) + 1.0e-15))), 0.001 * sr, corrN);
                else
                {
                    const int n = c < 2 ? lpcN : (lpcN / 2) & ~3;       // (half as much is looked at beside the front pair)
                    burg (h + H - n, n, q.a, rmsG[kGroupOf[c]]);
                    while (q.done < kAhead) predict (c);
                }
                v = curE / stepE; for (int k = 1; k <= kPad; ++k, v /= stepE) at (c)[-k] = (float) (h[std::max (0, cur - k)] * v * cg);
            }
            loopTo = V;
        }
        // One more sample of the difference; when it grows past what it was, it is to be gone by then.
        void predict (int c)
        {
            Join& q = join[c]; if (q.done >= q.reach) { ++q.done; return; }
            float* d = ahead[c].data() + q.done; const float p = -v4::dot (q.a, d, kOrder);
            if (std::abs (p) > q.most) { q.reach = std::max (kLeast, q.done); q.from = std::max (0, q.reach - kAhead); }
            d[kOrder] = std::max (-1.25f * q.most, std::min (1.25f * q.most, p)); ++q.done;
        }
        // what is left at t of the difference between the Hold and the real end of the sound
        double carriedOn (int c)
        {
            Join& q = join[c]; if (t >= q.reach) return 0.0;
            if (q.curve) { const double x = t + 1.0; return (q.last + q.lean * x + 0.5 * q.bend * x * x) * (1.0 - smooth ((double) t / q.reach)); }
            const double v = ahead[c][(size_t) (kOrder + t)] * (1.0 - smooth ((double) t / corrN)) * (q.from >= 0 ? 1.0 - smooth ((double) (t - q.from) / (q.reach - q.from)) : 1.0);
            predict (c);
            return v;
        }
        void choosePiece()
        {
            const int room = H - V - cur, len = (int) (sr * rng.range (0.025, 0.06));
            pieceEnd = cur + std::max (1, std::min (room, len));
        }
        void startNext()
        {
            const int hi = H - 2 * V - 1, lo = R0, w = (int) (0.006 * sr);
            const int target = lo + (int) (rng.uni() * std::max (1, hi - lo));
            next = bestMatch (cur, V, std::max (lo, target - w), std::min (hi, target + w));
            pieceGain (next, std::min (H - next, (int) (0.02 * sr)), nextG); nextE = evenAt (next);
            float xy, yy; const int n = V & ~3; v4::dot2 (match + cur, match + next, n, xy, yy); const float xx = v4::dot (match + cur, match + cur, n);
            like = clampd (xy / std::sqrt ((double) xx * yy + 1.0e-24), 0.0, 1.0); ov = 0;
        }
        inline void blend (double x, double& a, double& b) const { a = 1.0 - x; b = x; const double n = 1.0 / std::sqrt (a * a + b * b + 2.0 * like * a * b); a *= n; b *= n; }
        float* at (int c) { return hold[c].data() + kPad; }   // (kPad samples from before the cut lie in front)
        void fill()
        {
            if (next < 0 && cur >= pieceEnd) startNext();
            float v[kMaxCh] = {};
            if (next < 0) { for (int i = 0; i < lanes; ++i) { const int c = lane[i]; v[c] = (float) (from.ch[c][cur] * curE * curG[kGroupOf[c]]); } ++cur; curE *= stepE; }
            else
            {
                double a, b; blend (smooth ((ov + 1.0) / (V + 1.0)), a, b); a *= curE; b *= nextE;
                for (int i = 0; i < lanes; ++i) { const int c = lane[i], n = kGroupOf[c]; v[c] = (float) (from.ch[c][cur] * a * curG[n] + from.ch[c][next] * b * nextG[n]); }
                ++cur; ++next; curE *= stepE; nextE *= stepE;
                if (++ov >= V) { cur = next; curE = nextE; for (int n = 0; n < 5; ++n) curG[n] = nextG[n]; next = -1; choosePiece(); }
            }
            for (int i = 0; i < lanes; ++i) at (lane[i])[avail] = v[lane[i]];
            float m[2]; sums (v, nch, m[0], m[1]); holdSum[(size_t) avail] = first >= 0 ? m[matchK] : v[kLfe];
            if (++avail >= HL) { closing = 0; closeAt = V; closeBest = -1.0e30; }
        }
        // The Hold is full: its end melts into the samples before the point it returns to. A few steps a sample; nothing reads this far yet (see usable()).
        void closeLoop()
        {
            const int L = V, n = L & ~3, stepQ = std::max (1, (int) (sr / 16000.0));
            const float* end = holdSum.data() + HL - L;
            if (closing == 0)
            {
                for (int k = 0; k < 5; ++k)
                {
                    if (closeAt >= L + (int) (0.02 * sr))
                    {
                        float xy, yy; v4::dot2 (end, holdSum.data() + loopTo - L, n, xy, yy);
                        like = clampd (xy / std::sqrt ((double) v4::dot (end, end, n) * yy + 1.0e-24), 0.0, 1.0); closing = 1; closeAt = 0;
                        return;
                    }
                    float xy, yy; v4::dot2 (end, holdSum.data() + closeAt - L, n, xy, yy);
                    const double v = xy / std::sqrt ((double) yy + 1.0e-12); if (v > closeBest) { closeBest = v; loopTo = closeAt; }
                    closeAt += stepQ;
                }
                return;
            }
            for (int k = 0; k < 16 && closeAt < L; ++k, ++closeAt)
            {
                double a, b; blend (smooth ((closeAt + 1.0) / (L + 1.0)), a, b);
                for (int i = 0; i < lanes; ++i) { float* h = at (lane[i]); h[HL - L + closeAt] = (float) (h[HL - L + closeAt] * a + h[loopTo - L + closeAt] * b); }
            }
            if (closeAt >= L) { for (int i = 0; i < lanes; ++i) { float* h = at (lane[i]); for (int k = 0; k < 16; ++k) h[HL + k] = h[loopTo + k]; } closing = -1; }
        }
        // how much of the Hold a grain may start in: well clear of the end until the loop is closed
        double usable() const { return std::max (0, avail >= HL && closing < 0 ? HL - 64 : std::min (avail - 64, HL - 2 * V - 2048)); }
        inline double wrap (double p) const { return p >= HL ? p - (HL - loopTo) : p; }
        inline double readHold (int c, double p) const
        {
            const int i = (int) p; const double f = p - i;
            const float* h = hold[c].data() + kPad + i;
            if (f == 0.0) return h[0];
            return hermite (h[-1], h[0], h[1], h[2], f);
        }
        // the cubic's four numbers of one place, for every channel
        struct Spot
        {
            int i; float w[4];
            explicit Spot (double p) : i ((int) p)
            {
                const float f = (float) (p - i), f2 = f * f, f3 = f2 * f;
                w[0] = 0.5f * (-f3 + 2.0f * f2 - f); w[1] = 0.5f * (3.0f * f3 - 5.0f * f2) + 1.0f; w[2] = 0.5f * (-3.0f * f3 + 4.0f * f2 + f); w[3] = 0.5f * (f3 - f2);
            }
        };
        inline double readHold (int c, const Spot& p) const { const float* h = hold[c].data() + kPad + p.i; return v4::sum (v4::mul (v4::load (h - 1), v4::load (p.w))); }

        // the tape itself reads through 16 points, so the highs stay when its speed moves: the numbers of one place, for every channel
        struct Place
        {
            int i; bool whole; float w[16];
            explicit Place (double p) : i ((int) p), whole (p == (double) (int) p)
            {
                if (whole) return;
                const double x = (p - i) * kPhases; const int k = (int) x; const v4::F m = v4::all ((float) (x - k)), n = v4::all ((float) (1.0 - (x - k)));
                const float* a = sinc()[(size_t) k].data(); const float* b = sinc()[(size_t) (k + 1)].data();
                for (int j = 0; j < 16; j += 4) v4::store (w + j, v4::add (v4::mul (v4::load (a + j), n), v4::mul (v4::load (b + j), m)));
            }
        };
        inline double readTape (int c, const Place& p) const
        {
            const float* h = hold[c].data() + kPad + p.i;
            return p.whole ? h[0] : v4::dot (h - 7, p.w, 16);
        }
        static constexpr int kPhases = 256;
        static const std::array<std::array<float, 16>, kPhases + 1>& sinc()
        {
            static const auto t = []
            {
                std::array<std::array<float, 16>, kPhases + 1> w {};
                for (int k = 0; k <= kPhases; ++k)
                {
                    double sum = 0.0; double v[16];
                    for (int j = 0; j < 16; ++j)
                    {
                        const double d = (j - 7) - (double) k / kPhases, u = d / 8.0;
                        const double win = std::abs (u) >= 1.0 ? 0.0 : 0.42 + 0.5 * std::cos (sk::pi * u) + 0.08 * std::cos (sk::twoPi * u);
                        v[j] = (std::abs (d) < 1.0e-9 ? 1.0 : std::sin (sk::pi * d) / (sk::pi * d)) * win; sum += v[j];
                    }
                    for (int j = 0; j < 16; ++j) w[(size_t) k][(size_t) j] = (float) (v[j] / sum);
                }
                return w;
            }();
            return t;
        }
        static inline double hermite (double y0, double y1, double y2, double y3, double f)
        {
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }
        // the history itself, at a (fractional) place in it
        inline double readPast (int c, double p) const
        {
            p = clampd (p, 1.0, (double) (H - 3)); const int i = (int) p; const float* h = from.ch[c] + i;
            return hermite (h[-1], h[0], h[1], h[2], p - i);
        }
        // Linear prediction (Burg) from len samples x; a: the oldest sample's number first
        void burg (const float* x, int len, float* out, double level)
        {
            // (a trace of noise, 60 dB down: without it a very smooth sound gives huge coefficients that blow up what they predict)
            float* f = bf.data(); float* b = bb.data(); const float lv = (float) level;
            for (int i = 0; i < len; ++i) f[i] = b[i] = x[i] + lv * trace[(size_t) i];
            double a[kOrder + 1] = { 1.0 }, den = 2.0 * v4::dot (f, f, len) + 1.0e-15;
            int n = len;
            for (int m = 1; m <= kOrder; ++m)
            {   // f[i] and b[i]: the forward error, and the backward error one sample earlier
                ++f; --n;
                den = std::max (1.0e-15, den - (double) f[-1] * f[-1] - (double) b[n] * b[n]);
                const int n4 = n & ~3; double num = v4::dot (f, b, n4); for (int i = n4; i < n; ++i) num += (double) f[i] * b[i];
                const double k = clampd (-2.0 * num / den, -1.0, 1.0) * 0.9995;
                double t2[kOrder + 1]; for (int i = 0; i <= m; ++i) t2[i] = a[i] + k * a[m - i];
                for (int i = 0; i <= m; ++i) a[i] = t2[i];
                if (m == kOrder) break;
                const v4::F kk = v4::all ((float) k);
                for (int i = 0; i < n4; i += 4) { const v4::F p = v4::load (f + i), q = v4::load (b + i); v4::store (f + i, v4::add (p, v4::mul (kk, q))); v4::store (b + i, v4::add (q, v4::mul (kk, p))); }
                for (int i = n4; i < n; ++i) { const float p = f[i], q = b[i]; f[i] = p + (float) k * q; b[i] = q + (float) k * p; }
                den *= 1.0 - k * k;
            }
            for (int k = 1; k <= kOrder; ++k) out[kOrder - k] = (float) a[k];
        }

        //======================================================================
        // The endings
        struct Move { double main = 1, gain = 1, rate = 1, side = 0, sideDuck = 0, drive = 1; };
        struct Grain { bool on = false, soft = false; double pos = 0, rate = 1, gl = 0, gr = 0; int age = 0, len = 1; };
        struct Shard { Svf bp; double fc = 1000, pos = 0, drift = 0, env = 0, dec = 0.999, pl = 1, pr = 1, fol[5] = {}, rate = 1, gap = 0, gapT = 0, amp = 0; int wait = 0, hits = 0, att = 0; };

        void setUpEnding()
        {
            pos = 0.0; sidePos[0] = sidePos[1] = 0.0; sideRate[0] = sideRate[1] = 1.0; tick = 0;
            lp1.reset(); lp2.reset(); hp.reset(); for (auto& d : driveX) d = 0.0;
            for (int c = 0; c < kMaxCh; ++c) { shLo[c].reset(); shHi[c].reset(); shLo[c].bypass(); shHi[c].bypass(); }
            toned = s.tone != 0.0;
            toneSet = -1.0; shut0 = shut1 = 0.0;
            joinN = std::max (16, (int) (std::min (0.006, 0.12 * s.T) * sr));
            endN = std::max (32, (int) (std::min (0.03, 0.12 * s.T) * sr));
            for (auto& g : grains) g.on = false;
            grainWait = 0; back[0] = back[1] = back[2] = 0.0;
            m0 = m1 = Move();
            wob = rng.uni(); burst = 0.0; gate = 1.0; gateTo = 1.0; gateLeft = (int) (std::min (0.03, 0.06 * s.T) * sr); gateN = 0; growl = 0.0; flap = 0.0; knock = 0.0; bendNow = 0.0; sideWalk[0] = sideWalk[1] = 0.0;
            slam = 0; seek = 0; slamLeft = 0; slamAge = 1 << 28; slamStart = H - 1; slamG = 0.0;
            const double f = s.force, sc = s.scatter;
            if (s.ending == eShatter)
                for (int i = 0; i < kShards; ++i)
                {
                    auto& h = shards[(size_t) i]; h = Shard();
                    const double fc = 220.0 * std::pow (46.0, (i + 0.6 * rng.uni()) / (double) kShards);
                    h.fc = fc; h.bp.set (sr, std::min (fc, sr * 0.4), 3.0 + 4.0 * f);
                    h.drift = rng.bip() * (3.0 + 16.0 * sc) + 2.0 + 5.0 * f;
                    h.wait = i % 3 == 0 ? 0 : (int) (rng.uni() * (0.06 + 0.22 * sc) * Tn);
                    h.hits = 1 + rng.below (2 + (int) (4 * f));
                    h.gap = Tn * rng.range (0.10, 0.24);
                    h.amp = 1.0;
                    h.dec = std::exp (-1.0 / (sr * s.T * rng.range (0.05, 0.16)));
                    const double p = rng.bip() * (0.25 + 0.75 * sc), a = (p + 1.0) * sk::pi * 0.25;
                    h.pl = std::cos (a) * 1.414; h.pr = std::sin (a) * 1.414;
                    for (int n = 0; n < 5; ++n) h.fol[n] = rmsG[n] * 0.35;
                    h.pos = rng.uni() * 200.0;
                }
            if (s.ending == eJam) beginSlams();
            // the layer
            layerT = 0; thumpPh = 0.0; spark1.reset(); spark2.reset(); sparkE = 0.0;
            spark1.set (sr, 3300.0 + 900.0 * rng.uni(), 2.5); spark2.set (sr, 7000.0 + 1800.0 * rng.uni(), 3.0);
            layerAt = s.ending == eBackfire ? (int) (kBlast * Tn) : (s.ending == eSnapBack ? (int) (kStop * Tn) : 0);
            // the space
            const double sp = s.effSpace(); spacious = sp > 0.004;
            if (spacious)
            {
                if (! empty) rev.restart();
                empty = false;
                const double damp = (s.ending == eSmother ? 1100.0 : (s.ending == eDispel ? 9500.0 : 5200.0)) * std::exp2 (1.6 * s.tone);
                rev.set (0.45 + 1.1 * sp, s.rt60(), clampd (damp, 500.0, 16000.0), 1.0);
                for (auto& w : revOut) w *= 0.10 + 1.15 * sp;
            }
        }

        static constexpr double kBlast = 0.52, kStop = 0.86;

        // every 16 samples: where the ending is going
        void control (double u)
        {
            m0 = m1;
            const double f = s.force, sc = s.scatter;
            Move m; double st = 0.0, lo = 20000.0, hiP = 10.0, q = 0.62;
            wob += kTick / sr;
            switch (s.ending)
            {
                case eFizzle:
                    m.main = 1.0 - smooth (u / 0.24);
                    st = 3.0 * f * u;
                    lo = 20000.0 * std::exp2 (-(3.4 + 0.8 * f) * u);
                    hiP = 20.0 + 420.0 * smooth (u / 0.4);
                    m.drive = 1.0 + 1.5 * f * smooth (u / 0.1);
                    m.gain = 1.0;
                    break;
                case eChoke:
                {   // the throat closes, a swallowed bump, shut
                    const double a = smooth (u / (0.42 - 0.18 * f)), b = smooth ((u - 0.50) / 0.10) * (1.0 - smooth ((u - 0.62) / 0.30));
                    st = -(3.0 + 6.0 * f) * a - (4.0 + 7.0 * f) * smooth ((u - 0.5) / 0.45);
                    lo = 20000.0 * std::exp2 (-5.6 * a) * std::exp2 (1.5 * b);
                    q = 0.62 + (1.4 + 2.2 * f) * a;
                    hiP = 15.0 + 190.0 * a;
                    m.gain = (1.0 - 0.9 * a) * (1.0 - smooth ((u - 0.5) / 0.1)) + (0.75 + 0.55 * f) * b;
                    m.drive = 1.0 + (1.0 + 3.0 * f) * a;
                    break;
                }
                case eDrop:
                {   // the power goes: a tape and a motor slowing down
                    const double c = std::pow (u, 1.35 - 0.75 * f);
                    st = -(18.0 + 34.0 * f) * c + (0.25 + 0.9 * f) * std::sin (sk::twoPi * 6.5 * wob * (1.0 - 0.6 * u)) * smooth (u * 3.0);
                    lo = 20000.0 * std::exp2 (-(2.6 + 1.6 * f) * c);
                    m.gain = 1.0 - smooth ((u - 0.45) / 0.55);
                    m.drive = 1.0 + 0.8 * f * u;
                    break;
                }
                case eSnapBack:
                    m.main = 1.0 - smooth (u / 0.10);
                    hiP = u < kStop ? 20.0 + (150.0 + 500.0 * f) * u * u : 25.0;
                    m.gain = u < kStop ? 1.0 - 0.55 * smooth (u / 0.22) + (0.85 + 0.75 * f) * std::pow (u / kStop, 2.4) : 1.0;
                    m.drive = 1.0 + 2.0 * f * u;
                    if (u >= kStop) lo = 900.0;
                    break;
                case eShatter:
                    m.main = 1.0 - smooth (u * s.T / 0.03);
                    lo = 20000.0; m.gain = 1.0;
                    m.drive = 1.0 + 1.5 * f * (1.0 - smooth (u / 0.2));
                    break;
                case eGutter:
                {
                    gateLeft -= kTick;
                    if (gateLeft <= 0)
                    {   // the next flicker: gaps grow, the flame comes back weaker and lower
                        ++gateN;
                        const bool lit = (gateN & 1) == 0;
                        const double span = Tn * (lit ? rng.range (0.045, 0.11) : rng.range (0.03, 0.07) * (1.0 + 2.4 * u));
                        gateLeft = (int) clampd (span, 0.012 * sr, 0.22 * sr);
                        gateTo = lit ? rng.range (0.7, 1.15) : (0.5 - 0.5 * std::min (1.0, f * 1.25)) * rng.range (0.4, 1.0);
                        if (lit) burst = 1.0;
                    }
                    burst *= std::exp (-kTick / (0.03 * sr));
                    const double c = gateTo > gate ? 0.0035 : 0.022;
                    gate += (gateTo - gate) * (1.0 - std::exp (-kTick / (c * sr)));
                    flap += (rng.bip() - flap) * 0.02;
                    st = -(1.0 + 5.0 * f) * (1.0 - gate) - (2.0 + 4.0 * f) * u;
                    lo = clampd (260.0 * std::pow (70.0, clampd (gate, 0.0, 1.1)) * std::exp2 (-1.6 * u), 150.0, 20000.0);
                    q = 0.62 + 1.2 * f * (1.0 - clampd (gate, 0.0, 1.0));
                    m.gain = (0.12 + 0.95 * gate) * (1.0 + 2.5 * flap) * std::pow (1.0 - u, 0.65);
                    m.drive = 1.0 + (0.6 + 5.0 * f) * burst;
                    break;
                }
                case eSmother:
                {   // a hand, a blanket, water
                    const double a = smooth (u * s.T / (0.09 - 0.06 * f));
                    st = -(1.0 + 2.5 * f) * smooth (u * 1.5);
                    lo = 20000.0 * std::exp2 (-(4.6 + 1.4 * f) * a) * std::exp2 (-0.8 * u);
                    q = 0.62 + 0.5 * f * a;
                    m.gain = (1.0 + (0.35 + 0.45 * f) * a) * std::pow (1.0 - u, 1.4);
                    m.drive = 1.0 + 0.8 * a;
                    break;
                }
                case eBackfire:
                {
                    const double e = std::pow (std::min (1.0, u / kBlast), 1.8);
                    if (u < kBlast)
                    {
                        growl += (16.0 + 34.0 * e) * kTick / sr;
                        st = (1.5 + 14.0 * f) * e;
                        m.gain = (1.0 + (0.35 + 0.95 * f) * e) * (1.0 - (0.10 + 0.70 * f) * e * (0.5 + 0.5 * std::sin (sk::twoPi * growl)));
                        m.gain *= 1.0 - smooth ((u - kBlast + 0.012 / s.T) / (0.008 / s.T));   // a held breath before the blast
                        m.drive = 1.0 + (0.8 + 13.0 * f) * e;
                    }
                    else
                    {
                        const double w = (u - kBlast) / (1.0 - kBlast);
                        st = -(3.0 + 13.0 * f) - (8.0 + 22.0 * f) * std::pow (w, 0.6);
                        lo = (9000.0 + 11000.0 * f) * std::exp2 (-5.0 * std::pow (w, 0.7));
                        m.gain = (1.3 + 1.0 * f) * std::exp (-4.2 * w);
                        m.drive = 1.0 + (1.5 + 18.0 * f) * std::exp (-3.0 * w);
                    }
                    break;
                }
                case eDispel:
                    st = (5.0 + 14.0 * f) * std::pow (u, 1.3);
                    m.main = 1.0 - smooth (u / (0.75 - 0.3 * f));
                    hiP = 20.0 * std::exp2 ((5.2 + 1.6 * f) * std::pow (u, 0.7));
                    m.gain = 1.0 - smooth ((u - 0.35) / 0.65) * 0.85;
                    break;
                default: // Jam
                    m.main = 1.0 - smooth (u * s.T / 0.022);
                    m.drive = 1.0 + (1.0 + 6.0 * f) * smooth (u * s.T / 0.01);
                    lo = 20000.0 * std::exp2 (-2.6 * u);
                    m.gain = 1.0 + 0.1 * f;
                    if (slamLeft > 0) slamLeft -= kTick;
                    if (slamLeft <= 0 && slam < slams) nextSlam();
                    break;
            }
            const double bend = s.pitch * std::pow (std::min (1.0, u * 1.15), 0.8);
            bendNow = bend;
            if (s.ending == eShatter) for (auto& h : shards) h.rate = shardRate (h, u);
            if (s.ending == eShatter && s.pitch != 0.0)
                for (auto& h : shards) h.bp.set (sr, clampd (h.fc * st2r (bend), 60.0, std::min (15000.0, sr * 0.4)), 3.0 + 4.0 * f);
            m.rate = clampd (st2r (st + bend), 0.03, 4.0);
            // Scatter's two copies
            sideWalk[0] += (rng.bip() - sideWalk[0]) * 0.03; sideWalk[1] += (rng.bip() - sideWalk[1]) * 0.03;
            for (int k = 0; k < 2; ++k)
                sideRate[k] = clampd (m.rate * st2r (sc * ((k ? 1.0 : -1.0) * (0.5 + 8.5 * u) + 12.0 * sideWalk[k])), 0.03, 4.0);
            const double in = smooth (u / 0.18);
            m.side = 0.95 * sc * std::max (0.0, in - 0.002);   // (not before it can be heard)
             m.sideDuck = sc * in;
            m.gain = 1.0 + (m.gain - 1.0) * smooth (t / (0.012 * sr));   // (every ending leaves from the sound's own level)
            m1 = m;
            // filters and the tilt
            lo = std::min (lo, 20000.0) * (s.tone < 0 ? std::exp2 (2.4 * s.tone * smooth (u / 0.1)) : 1.0);
            lo = std::max (lo, 110.0);
            shut0 = shut1; shut1 = smooth ((20000.0 - lo) / 6000.0);      // wide open is no filter at all
            lp1.set (sr, lo, q); lp2.set (sr, std::min (lo * 1.15, 20500.0), 0.62);
            hp.set (sr, hiP, 0.7);
            const double tn = s.tone * smooth (t / (0.05 * sr));
            if (toned && tn != toneSet)
            {
                toneSet = tn; sk::Biquad hi, low; hi.highShelf (sr, 2600.0, 13.0 * tn); low.lowShelf (sr, 260.0, -7.0 * tn);
                auto take = [] (sk::Biquad& to, const sk::Biquad& n) { to.b0 = n.b0; to.b1 = n.b1; to.b2 = n.b2; to.a1 = n.a1; to.a2 = n.a2; };
                for (int i = 0; i < lanes; ++i) { take (shHi[lane[i]], hi); take (shLo[lane[i]], low); }
            }
        }

        inline double shape (double x, double k, double level) const
        {   // level-independent: works on the sound's own loudness, and gives it back
            const double A = 3.2 * level;
            return A * std::tanh (k * x / A) * (1.0 + (k - 1.0) / 2.6) / k;
        }

        void throwGrain (double p, double rate, int len, double gain, double pan, bool soft)
        {
            for (auto& g : grains)
                if (! g.on)
                {
                    g.on = true; g.soft = soft; g.pos = p; g.rate = clampd (rate, 0.1, 4.0); g.len = std::max (32, len); g.age = 0;
                    const double a = (clampd (pan, -1.0, 1.0) + 1.0) * sk::pi * 0.25;
                    g.gl = gain * std::cos (a) * 1.414; g.gr = gain * std::sin (a) * 1.414;
                    return;
                }
        }
        // a place between left and right, on channel c (a centre hears the middle of it)
        static inline double panned (int c, double l, double r) { return kSideOf[c] == 0 ? l : kSideOf[c] == 1 ? r : 0.5 * (l + r); }

        void grainsInto (double* x)
        {
            const double at = 0.0012 * sr;
            for (auto& g : grains)
            {
                if (! g.on) continue;
                const double a = (double) g.age / g.len;
                const double w = g.soft ? 0.5 - 0.5 * std::cos (sk::twoPi * a) : (g.age < at ? smooth (g.age / at) : 1.0) * std::exp (-3.2 * a) * (1.0 - a);
                const Spot at4 (g.pos);
                for (int i = 0; i < lanes; ++i) { const int c = lane[i]; if (c != kLfe) x[c] += readHold (c, at4) * w * panned (c, g.gl, g.gr); }
                g.pos = wrap (g.pos + g.rate);
                if (++g.age >= g.len) g.on = false;
            }
        }

        double shardRate (const Shard& h, double u) const { return clampd (st2r (bendNow + h.drift * (0.4 + 0.9 * u)), 0.1, 4.0); }

        // what plays beside the tape
        void extras (double u, double* x)
        {
            const double f = s.force, sc = s.scatter;
            switch (s.ending)
            {
                case eFizzle:
                    if (--grainWait <= 0 && u < 0.97)
                    {
                        const double e = 1.0 - u, dens = (18.0 + (170.0 + 90.0 * f) * e * e) / std::pow (std::max (0.3, s.T), 0.35);
                        grainWait = (int) (sr * (0.25 + 1.5 * rng.uni()) / dens);
                        const double len = (0.012 + 0.05 * e * (1.0 - 0.4 * f)) * rng.range (0.6, 1.3);
                        const double st = bendNow + rng.bip() * (1.5 + 14.0 * sc) + (rng.chance (0.12 + 0.2 * f) ? 12.0 : 0.0);
                        const double lvl = std::pow (e, 0.75) * rng.range (0.45, 1.0) * (1.35 + 0.5 * f) * (1.0 + (rng.chance (0.10) ? f : 0.0));
                        throwGrain (rng.uni() * usable(), st2r (st), (int) (len * sr), lvl * smooth (u / 0.05), rng.bip() * (0.15 + 0.85 * sc), false);
                    }
                    grainsInto (x);
                    break;
                case eDispel:
                    if (--grainWait <= 0 && u < 0.88)
                    {
                        static const double steps[4] = { 7.0, 12.0, 19.0, 24.0 };
                        const double dens = 16.0 + 20.0 * f;
                        grainWait = (int) (sr * (0.5 + rng.uni()) / dens);
                        const double st = bendNow + steps[clampi ((int) (u * 3.2 + 1.4 * rng.uni()), 0, 3)] + rng.bip() * (0.1 + 3.0 * sc);
                        throwGrain (rng.uni() * usable(), st2r (st), (int) (sr * rng.range (0.07, 0.15)), 0.75 * smooth (u / 0.25) * (1.0 - 0.6 * u) * rng.range (0.6, 1.0),
                                    rng.bip() * (0.3 + 0.7 * sc), true);
                    }
                    grainsInto (x);
                    break;
                case eSnapBack:
                {   // the last moment, backwards and faster and faster, into a stop
                    if (u < kStop)
                    {
                        const double v = u / kStop, g = smooth (u / 0.10) * smooth ((kStop - u) * s.T / 0.0025);
                        const double speed = (0.85 + (0.9 + 2.2 * f) * v * v) * st2r (bendNow);
                        for (int k = 0; k < 3; ++k)
                        {   // (the middle one and Scatter's two, one to each side)
                            back[k] += k == 0 ? speed : speed * st2r (sc * ((k == 1 ? -1.0 : 1.0) * (1.0 + 7.0 * v)));
                            if (back[k] > H - 8) back[k] -= 0.5 * H;
                        }
                        // a short Grab winds up the held instant instead of the real past
                        const double real = smooth ((s.grab - 0.015) / 0.16), wide = std::sqrt (real), hw = std::sqrt (1.0 - real);
                        double fol[5]; for (int i = 0; i < groups; ++i) if (! kGroups[group[i]].lfe) fol[group[i]] = follow (group[i], H - 1 - back[0]) * wide;
                        knock = wrap (knock + std::min (4.0, speed));
                        for (int i = 0; i < lanes; ++i)
                        {
                            const int c = lane[i], side = kSideOf[c]; if (c == kLfe) continue;
                            double past = readPast (c, H - 1 - back[0]) * (1.0 - 0.4 * sc);
                            if (sc > 0.0) past += (side < 2 ? readPast (c, H - 1 - back[side + 1]) : 0.7071 * (readPast (c, H - 1 - back[1]) + readPast (c, H - 1 - back[2]))) * 0.9 * sc;
                            x[c] += (past * fol[kGroupOf[c]] + (hw > 0.0 ? readHold (c, knock) * hw : 0.0)) * g;
                        }
                    }
                    else
                    {   // the stop: one low knock of the held sound
                        const double d = (u - kStop) * s.T;
                        const double k = std::exp (-d / (0.018 + 0.03 * f)) * smooth (d / 0.0015) * (0.8 + 1.2 * f);
                        knock = wrap (knock + 0.42);
                        for (int i = 0; i < lanes; ++i) if (lane[i] != kLfe) x[lane[i]] += readHold (lane[i], knock) * k;
                    }
                    break;
                }
                case eShatter:
                    for (auto& h : shards)
                    {
                        if (h.wait > 0) { --h.wait; h.pos = wrap (h.pos + 1.0); continue; }
                        if (h.env == 0.0 && h.hits > 0) { h.env = h.amp; h.att = 0; }
                        h.gapT += 1.0;
                        if (h.hits > 1 && h.gapT >= h.gap) { h.gapT = 0; --h.hits; h.gap *= 0.72; h.amp *= 0.78; h.env = h.amp; h.att = 0; h.drift += 1.5; h.rate = shardRate (h, u); }
                        const double at = h.att < 48 ? smooth ((double) h.att / 48.0) : 1.0; ++h.att;
                        h.env *= h.dec;
                        const double ff = 0.0007 * (48000.0 / sr); const Spot sp (h.pos);
                        for (int i = 0; i < groups; ++i)
                        {
                            const int n = group[i]; const Group& q = kGroups[n]; if (q.lfe) continue;
                            const double in = q.b < 0 ? readHold (q.a, sp) : 0.5 * (readHold (q.a, sp) + readHold (q.b, sp)), b = h.bp.bandpass (n, in);
                            h.fol[n] += (std::abs (b) - h.fol[n]) * ff;
                            const double want = rmsG[n] * (0.42 + 0.25 * f), k = std::min (want / (h.fol[n] + 0.02 * rmsG[n]), 9.0), v = b * k * h.env * at;
                            if (q.b < 0) x[q.a] += v * 0.5 * (h.pl + h.pr); else { x[q.a] += v * h.pl * bal[n][0]; x[q.b] += v * h.pr * bal[n][1]; }
                        }
                        h.pos = wrap (h.pos + h.rate);
                    }
                    break;
                case eJam:
                    if (slamAge < (int) (0.3 * sr))
                    {
                        const double e = std::exp (-slamAge / (slamD * sr)) * smooth (slamAge / (0.0008 * sr)) * slamG;
                        const double p = slamStart + slamAge * slamR; const bool past = p < H - 4; const double o = past ? p : std::min (wrap (p - (H - 4)), (double) HL - 1);
                        for (int i = 0; i < lanes; ++i) { const int c = lane[i]; if (c != kLfe) x[c] += (past ? readPast (c, o) : readHold (c, o)) * e * slamBase[kGroupOf[c]] * panned (c, slamPl, slamPr); }
                        ++slamAge;
                    }
                    break;
                default: break;
            }
        }

        // Snap Back reads real past sound, whose level can be anything: bring it near the level at the cut
        double follow (int n, double p)
        {
            const Group& q = kGroups[n]; const double is = 1.6 * rmsG[n], a = std::abs (readPast (q.a, p)) + std::abs (readPast (q.b < 0 ? q.a : q.b, p));
            if (t == 0) pastE[n] = is;
            pastE[n] += (a - pastE[n]) * (1.0 / (0.02 * sr));
            return clampd (is / (pastE[n] + 1.0e-9), 0.25, 5.0);
        }

        // Jam: the sharpest moment of the last 0.6 s is what slams
        // (looked for a frame a sample, from kLater on; the first slam is 12 ms after the cut)
        void beginSlams()
        {
            seekFr = std::max (8, (int) (0.004 * sr)); seek = std::min (150, (H - seekFr * 14) / seekFr); seekPrev = 1.0e-6; seekBest = -1.0; seekAt = H - (int) (0.05 * sr);
            slams = 3 + (int) std::lround (3.0 * s.force);
            double w = 0, g = 1; for (int i = 0; i < slams; ++i) { w += g; g *= 1.38; }
            slamGap = 0.80 * Tn / w; slamLeft = std::max ((int) (0.012 * sr), kLater + seek + kTick);
        }
        void findSlam()
        {
            if (seek >= 12)
            {
                const int a = H - seek * seekFr, step = std::max (1, (int) (sr / 12000.0));
                float e = 0; for (int i = 0; i < seekFr; i += step) e += std::max (std::abs (from.sum[0][a + i]), std::abs (from.sum[1][a + i]));
                const double rise = e / (seekPrev + 0.1 * loudest * seekFr / step) * std::sqrt (e);
                if (rise > seekBest) { seekBest = rise; seekAt = a; }
                seekPrev = 0.6 * seekPrev + 0.4 * e;
                if (--seek >= 12) return;
            }
            seek = 0; const int at = seekAt;
            slamStart = std::max (2, at - (int) (0.0015 * sr));
            const int len = std::min (H - slamStart, (int) (0.05 * sr)) & ~3;
            for (int i = 0; i < groups; ++i)
            {
                const int m = group[i]; const Group& q = kGroups[m];
                const double p = 1.0e-9 + std::max (v4::peak (from.ch[q.a] + slamStart, len), v4::peak (from.ch[q.b < 0 ? q.a : q.b] + slamStart, len));
                slamBase[m] = clampd (std::max (peakG[m], 2.0 * rmsG[m]) / p, 0.2, 6.0);
            }
        }
        void nextSlam()
        {
            const double k = slams > 1 ? (double) slam / (slams - 1) : 1.0;
            slamAge = 0; slamLeft = (int) (slamGap * std::pow (1.38, slam) * (1.0 + 0.3 * s.scatter * rng.bip()));
            const bool last = slam == slams - 1;
            slamR = clampd (st2r (bendNow - (1.0 + 5.0 * s.force) * k + (last ? -5.0 : 0.0) + 2.0 * s.scatter * rng.bip()), 0.2, 4.0);
            slamD = last ? 0.045 + 0.05 * s.force : 0.016 + 0.014 * (1.0 - s.force);
            slamG = (last ? 2.6 : 2.2 - 0.5 * k) * rng.range (0.85, 1.05);
            const double p = 0.7 * s.scatter * rng.bip(), a = (p + 1.0) * sk::pi * 0.25;
            slamPl = std::cos (a) * 1.414; slamPr = std::sin (a) * 1.414;
            ++slam;
        }

        void layerInto (double* y, double v) const { const Group& q = kGroups[first]; y[q.a] += v; if (q.b >= 0) y[q.b] += v; }

        // the synthesised part, only when asked for (in the front pair, or the first pair that sounded)
        void addLayer (double* y)
        {
            if (t < layerAt) return;
            const double lt = layerT / sr; ++layerT;
            const double amp = std::abs (s.layer) * std::min (1.0, peakG[first]) * (s.ending == eBackfire ? 1.7 : 1.0);
            if (s.layer < 0.0)
            {
                thumpPh += (36.0 + 95.0 * std::exp (-lt / 0.028)) / sr;
                const double v = std::sin (sk::twoPi * thumpPh) * smooth (lt / 0.002) * std::exp (-lt / 0.085) * amp * 1.5;
                layerInto (y, v);
            }
            else
            {
                if (rng.chance ((900.0 * std::exp (-lt / 0.02) + 90.0 * std::exp (-lt / 0.12)) / sr)) sparkE = rng.range (0.4, 1.0);
                sparkE *= std::exp (-1.0 / (0.0016 * sr));
                const double n = rng.bip() * sparkE;
                const double v = (spark1.bandpass (0, n) * 1.4 + spark2.bandpass (0, n) * 1.8) * amp * 2.6 * std::exp (-lt / 0.16);
                layerInto (y, v);
            }
        }

        double sr = 48000.0;
        Settings s;
        sk::Rng rng;
        bool active = false;
        int H = 0, HL = 0, G = 0, R0 = 0, V = 16, t = 0, Tn = 1, total = 1, tick = 0, joinN = 16, endN = 32;
        int nch = 2, have = 0, groups = 0, lanes = 0, first = -1, copyLeft = 0;
        int group[5] = {}, lane[kMaxCh] = {};             // the pairs and channels that sounded at the cut
        double peak = 0, loudest = 0, outGain = 1, kill = 1, killStep = 0, slope = 0, stepE = 1;
        double rmsG[5] = {}, peakG[5] = {}, bal[5][2] = {}, revIn = 0, revOut[5] = {};
        std::vector<float> hist[kMaxCh], hold[kMaxCh], sum[2], holdSum;
        Past from; const float* match = nullptr; int matchK = 0;
        // hold
        int avail = 0, cur = 0, next = -1, pieceEnd = 0, ov = 0, loopTo = 0, corrN = 1, lpcN = 1, closing = -1, closeAt = 0, leap = 4;
        double curG[5] = {}, nextG[5] = {}, curE = 1, nextE = 1, like = 0, closeBest = 0;
        struct Join { float a[kOrder] = {}, most = 0; int done = 0, reach = 0, from = -1; bool curve = false; double last = 0, lean = 0, bend = 0; };
        Join join[kMaxCh];
        std::vector<float> ahead[kMaxCh], bf, bb, trace, dec[2], ref;
        // ending
        Move m0, m1;
        double pos = 0, sidePos[2] = {}, sideRate[2] = { 1, 1 }, sideWalk[2] = {}, driveX[kMaxCh] = {}, bendNow = 0, toneSet = -1, shut0 = 0, shut1 = 0;
        Svf lp1, lp2, hp, spark1, spark2;
        sk::Biquad shLo[kMaxCh], shHi[kMaxCh];
        std::array<Grain, kGrains> grains {};
        std::array<Shard, kShards> shards {};
        int grainWait = 0;
        double back[3] = {}, knock = 0, pastE[5] = {}, wob = 0, burst = 0, gate = 1, gateTo = 1, flap = 0, growl = 0;
        int gateLeft = 0, gateN = 0;
        int slam = 0, slams = 3, slamLeft = 0, slamAge = 1 << 28, slamStart = 0, seek = 0, seekFr = 1, seekAt = 0;
        double seekPrev = 0, seekBest = 0;
        double slamG = 0, slamR = 1, slamD = 0.02, slamBase[5] = {}, slamGap = 1, slamPl = 1, slamPr = 1;
        int layerT = 0, layerAt = 0;
        double thumpPh = 0, sparkE = 0;
        sk::Fdn8 rev;
        bool spacious = false, toned = false, empty = true;
    };
}
