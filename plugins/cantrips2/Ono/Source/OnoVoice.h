#pragma once

// ONO voice engine (plain C++17, no JUCE).
//
// Creature grunts and roars by source-filter resynthesis (the WORLD idea):
//   * a pitch track, a smooth spectral envelope and a voiced/noise balance
//     describe a "performance" (your own sound analysed, or one the engine
//     writes itself from a sound-type template: Auto Voice);
//   * the creature re-speaks it: a new pitch contour (own range, jitter,
//     period-doubling, fry), a warped envelope (a longer throat = lower formants,
//     with no slowed-down sound), minimum-phase glottal pulses placed pitch-
//     synchronously with fractional timing, and aperiodic noise shaped by the
//     same envelope;
//   * big creatures get a second, lower voice with its own throat.
// Nothing here is real-time: renderTakes() renders a whole set of takes.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <memory>
#include <vector>

namespace ono
{
    inline constexpr int kCreatures = 13, kSounds = 6, kMaxTakes = 8;
    inline constexpr double kPiOno = 3.14159265358979323846;

    //==========================================================================
    struct Rng
    {
        uint64_t s = 88172645463325252ull;
        explicit Rng (uint64_t seed = 1) { reseed (seed); }
        void reseed (uint64_t seed)
        {
            s = seed * 0x9E3779B97F4A7C15ull + 0x1234567ull;
            for (int i = 0; i < 4; ++i) next();
        }
        uint64_t next() { s ^= s >> 12; s ^= s << 25; s ^= s >> 27; return s * 2685821657736338717ull; }
        double uni() { return (double) (next() >> 11) * (1.0 / 9007199254740992.0); }
        double bip() { return uni() * 2.0 - 1.0; }
        double range (double a, double b) { return a + (b - a) * uni(); }
        double gauss()
        {
            const double u1 = std::max (1.0e-12, uni()), u2 = uni();
            return std::sqrt (-2.0 * std::log (u1)) * std::cos (2.0 * kPiOno * u2);
        }
    };

    inline double clampd (double x, double a, double b) { return x < a ? a : (x > b ? b : x); }
    inline double smooth (double s) { s = clampd (s, 0.0, 1.0); return s * s * (3.0 - 2.0 * s); }

    //==========================================================================
    struct Fft
    {
        using C = std::complex<double>;
        int n = 0;
        std::vector<C> tw;
        std::vector<int> rev;

        void init (int N)
        {
            n = N;
            tw.resize ((size_t) N / 2);
            for (int i = 0; i < N / 2; ++i) tw[(size_t) i] = std::polar (1.0, -2.0 * kPiOno * i / N);
            rev.assign ((size_t) N, 0);
            int lg = 0;
            while ((1 << lg) < N) ++lg;
            for (int i = 0; i < N; ++i)
            {
                int r = 0;
                for (int b = 0; b < lg; ++b) if (i & (1 << b)) r |= 1 << (lg - 1 - b);
                rev[(size_t) i] = r;
            }
        }

        void run (C* a, bool inverse) const
        {
            for (int i = 0; i < n; ++i) { const int j = rev[(size_t) i]; if (j > i) std::swap (a[i], a[j]); }
            for (int len = 2; len <= n; len <<= 1)
            {
                const int half = len / 2, step = n / len;
                for (int i = 0; i < n; i += len)
                    for (int j = 0; j < half; ++j)
                    {
                        C w = tw[(size_t) (j * step)];
                        if (inverse) w = std::conj (w);
                        const C u = a[i + j], v = a[i + j + half] * w;
                        a[i + j] = u + v;
                        a[i + j + half] = u - v;
                    }
            }
            if (inverse) { const double g = 1.0 / n; for (int i = 0; i < n; ++i) a[i] *= g; }
        }
    };

    //==========================================================================
    // A creature: its throat and the way it uses it.
    struct Creature
    {
        const char* name;
        double f0;          // Hz, centre of its voice
        double tract;       // formant multiplier (< 1: a longer throat)
        double nasal;       // 0..1
        double tilt;        // dB per octave brighter (+) or duller (-)
        double rasp;        // 0..1 grit (jitter, shimmer, saturation)
        double breath;      // 0..1 air in the voice
        double sub;         // 0..1 how readily the voice doubles its period (roar biphonation)
        double fry;         // 0..1 vocal fry (creaky, irregular)
        double jitter;      // pitch irregularity
        double growl;       // Hz of the growl's amplitude flutter
        double growlDepth;  // 0..1
        double sat;         // 0..1 saturation
        double bodyHz;      // chest resonance (0 = none)
        double bodyDb;
        double layer;       // 0..1 second voice level
        double layerPitch;  // second voice pitch ratio
        double layerTract;  // second voice throat ratio
        double drift;       // slow formant and pitch wander
    };

    inline const Creature kCreature[kCreatures] =
    {
        // name       f0   tract nas  tilt  rasp brth sub  fry  jit    grl  gD    sat  bodyHz dB   lay  lPit lTr  drift
        { "Undead",    96, 0.92, 0.35, -2.5, 0.55, 0.55, 0.20, 0.55, 0.020, 19, 0.20, 0.25,  0,   0,  0.00, 1.0, 1.0, 0.060 },
        { "Troll",     64, 0.62, 0.00,  0.0, 0.50, 0.15, 0.40, 0.25, 0.012, 24, 0.30, 0.35, 85,   7,  0.40, 0.5, 0.80, 0.030 },
        { "Goblin",   235, 1.20, 0.70,  2.0, 0.35, 0.20, 0.10, 0.10, 0.018,  0, 0.00, 0.20,  0,   0,  0.00, 1.0, 1.0, 0.050 },
        { "Orc",       82, 0.72, 0.15,  0.5, 0.60, 0.20, 0.30, 0.20, 0.014, 30, 0.25, 0.40, 110,  5,  0.25, 0.5, 0.85, 0.035 },
        { "Ogre",      55, 0.56, 0.00, -0.5, 0.40, 0.30, 0.35, 0.35, 0.012, 21, 0.28, 0.30, 70,   8,  0.40, 0.5, 0.75, 0.030 },
        { "Demon",     72, 0.66, 0.10,  3.0, 0.70, 0.30, 0.50, 0.15, 0.016, 33, 0.30, 0.45, 100,  4,  0.55, 0.5, 1.18, 0.040 },
        { "Wraith",   132, 1.00, 0.20,  3.0, 0.25, 0.85, 0.15, 0.20, 0.022,  0, 0.00, 0.10,  0,   0,  0.30, 2.0, 1.30, 0.090 },
        { "Beast",     92, 0.80, 0.10,  0.5, 0.55, 0.25, 0.35, 0.30, 0.025, 28, 0.35, 0.30, 120,  4,  0.15, 0.5, 0.90, 0.045 },
        { "Dragon",    52, 0.50, 0.00,  1.0, 0.50, 0.35, 0.45, 0.30, 0.012, 23, 0.25, 0.30, 60,   9,  0.50, 0.5, 0.70, 0.030 },
        { "Gargoyle", 102, 0.78, 0.20,  2.5, 0.75, 0.25, 0.30, 0.20, 0.030, 17, 0.20, 0.55, 140,  3,  0.20, 0.5, 0.92, 0.040 },
        { "Elf",      165, 1.04, 0.00,  2.0, 0.12, 0.25, 0.05, 0.05, 0.010,  0, 0.00, 0.08,  0,   0,  0.00, 1.0, 1.0, 0.040 },
        { "Dwarf",     98, 0.86, 0.05, -0.5, 0.40, 0.20, 0.15, 0.20, 0.014, 26, 0.12, 0.25, 140,  4,  0.10, 0.5, 0.90, 0.035 },
        { "Critter",  330, 1.28, 0.15,  3.0, 0.08, 0.10, 0.00, 0.00, 0.008,  0, 0.00, 0.05,  0,   0,  0.00, 1.0, 1.0, 0.030 },
    };

    //==========================================================================
    // Sound types: a gesture drawn as keyframes (semitones, loudness, effort, voicing, vowel).
    struct Key { float u, st, amp, eff, voice, vow; };
    struct Sound
    {
        const char* name;
        double dMin, dMax;      // seconds
        double att;             // seconds of the opening gesture, kept whatever the length
        double level;           // peak level of the take (linear)
        int n;
        Key k[9];
    };

    // vowel colours: 0 schwa, 1 a, 2 o, 3 u, 4 ae, 5 open o
    inline const double kVowel[6][4] =
    {
        { 500, 1500, 2500, 3500 }, { 760, 1150, 2500, 3400 }, { 500, 850, 2500, 3400 },
        { 330, 800, 2300, 3300 },  { 690, 1750, 2450, 3400 }, { 610, 950, 2500, 3400 },
    };

    inline const Sound kSound[kSounds] =
    {
        { "Spawn", 1.3, 3.2, 0.30, 0.85, 7,
          { { 0.00f,  -3, 0.00f, 0.10f, 0.15f, 0 }, { 0.12f, -2, 0.30f, 0.20f, 0.45f, 3 }, { 0.40f, 0, 0.60f, 0.45f, 0.90f, 2 },
            { 0.68f,  2, 0.90f, 0.75f, 1.00f, 5 }, { 0.84f, 3, 1.00f, 0.95f, 1.00f, 1 }, { 0.95f, 0, 0.45f, 0.60f, 0.85f, 2 },
            { 1.00f, -2, 0.00f, 0.30f, 0.50f, 2 } } },
        { "Hit", 0.20, 0.55, 0.035, 0.78, 6,
          { { 0.00f, -1, 0.00f, 0.70f, 0.40f, 1 }, { 0.10f, 4, 1.00f, 0.90f, 0.85f, 4 }, { 0.35f, 1, 0.80f, 0.70f, 0.90f, 1 },
            { 0.70f, -3, 0.35f, 0.40f, 0.70f, 0 }, { 0.90f, -5, 0.12f, 0.25f, 0.30f, 0 }, { 1.00f, -6, 0.00f, 0.20f, 0.10f, 0 } } },
        { "Death", 1.3, 3.6, 0.06, 0.82, 7,
          { { 0.00f,  0, 0.00f, 0.80f, 0.50f, 1 }, { 0.06f, 3, 0.95f, 0.95f, 0.95f, 4 }, { 0.30f, -2, 0.85f, 0.75f, 0.95f, 1 },
            { 0.55f, -6, 0.60f, 0.50f, 0.85f, 2 }, { 0.78f, -10, 0.35f, 0.30f, 0.55f, 3 }, { 0.92f, -13, 0.16f, 0.15f, 0.25f, 3 },
            { 1.00f, -14, 0.00f, 0.10f, 0.10f, 3 } } },
        { "Attack Light", 0.22, 0.55, 0.04, 0.85, 6,
          { { 0.00f, -2, 0.00f, 0.70f, 0.30f, 1 }, { 0.09f, 0, 0.95f, 0.85f, 0.85f, 1 }, { 0.35f, 3, 1.00f, 0.90f, 0.95f, 4 },
            { 0.70f, 1, 0.50f, 0.60f, 0.85f, 5 }, { 0.90f, -1, 0.15f, 0.30f, 0.50f, 0 }, { 1.00f, -2, 0.00f, 0.20f, 0.30f, 0 } } },
        { "Attack Strong", 1.0, 2.2, 0.22, 0.92, 8,
          { { 0.00f, 0, 0.00f, 0.20f, 0.00f, 0 }, { 0.10f, 0, 0.22f, 0.40f, 0.00f, 1 }, { 0.17f, 0, 0.05f, 0.30f, 0.05f, 1 },
            { 0.22f, -2, 0.75f, 0.85f, 0.95f, 5 }, { 0.40f, 3, 1.00f, 1.00f, 1.00f, 1 }, { 0.62f, 5, 1.00f, 1.00f, 1.00f, 1 },
            { 0.82f, 2, 0.75f, 0.85f, 0.95f, 2 }, { 1.00f, -2, 0.00f, 0.40f, 0.60f, 2 } } },
        { "Idle", 1.3, 3.4, 0.30, 0.50, 8,
          { { 0.00f, 0, 0.00f, 0.05f, 0.30f, 0 }, { 0.12f, 0, 0.35f, 0.10f, 0.70f, 0 }, { 0.30f, -1, 0.55f, 0.20f, 0.95f, 2 },
            { 0.48f, -2, 0.30f, 0.10f, 0.40f, 0 }, { 0.58f, 0, 0.30f, 0.05f, 0.00f, 0 }, { 0.70f, 0, 0.20f, 0.05f, 0.00f, 0 },
            { 0.82f, -2, 0.50f, 0.15f, 0.85f, 3 }, { 1.00f, -3, 0.00f, 0.05f, 0.40f, 2 } } },
    };

    //==========================================================================
    struct Params
    {
        int creature = 1, sound = 0, source = 0;
        double size = 50, pitch = 0, spread = 50, length = 50, rasp = 50, breath = 50, body = 50, variation = 60;
        int takes = 8;
    };

    struct Take
    {
        std::vector<float> audio;
        double seconds = 0.0, f0 = 0.0, gain = 1.0;
    };

    // one frame of a performance
    struct Frame { double f0 = 100.0, voice = 1.0, amp = 0.0, eff = 0.3, breath = 0.2; };

    //==========================================================================
    struct Engine
    {
        double sr = 48000.0;
        int N = 2048, nb = 1025, Lh = 1024;
        Fft fft;

        void init (double rate)
        {
            sr = rate;
            N = 1024;
            while (N < sr * 0.04) N <<= 1;
            nb = N / 2 + 1;
            Lh = N / 2;
            fft.init (N);
        }
    };

    //==========================================================================
    // A performance: what the creature re-speaks.
    struct Perf
    {
        virtual ~Perf() = default;
        virtual double duration() const = 0;
        virtual void frame (double t, Frame& f) const = 0;
        virtual void env (double t, double* ln) const = 0;   // natural log magnitude on nb bins, human throat
    };

    inline Frame lerpFrame (const std::vector<Frame>& v, double pos)
    {
        if (v.empty()) return {};
        pos = clampd (pos, 0.0, (double) v.size() - 1.0001);
        const int i = (int) pos;
        const double a = pos - i;
        const Frame& p = v[(size_t) i];
        const Frame& q = v[(size_t) std::min ((int) v.size() - 1, i + 1)];
        Frame r;
        r.f0 = p.f0 * (1.0 - a) + q.f0 * a;
        r.voice = p.voice * (1.0 - a) + q.voice * a;
        r.amp = p.amp * (1.0 - a) + q.amp * a;
        r.eff = p.eff * (1.0 - a) + q.eff * a;
        r.breath = p.breath * (1.0 - a) + q.breath * a;
        return r;
    }

    inline void evalSound (const Sound& s, double t, double D, Key& out)
    {
        // the opening gesture keeps its speed whatever the length
        const double uA = s.k[1].u;
        double u;
        if (D <= s.att * 1.2) u = t / D;
        else if (t < s.att) u = (t / s.att) * uA;
        else u = uA + (t - s.att) / (D - s.att) * (1.0 - uA);
        u = clampd (u, 0.0, 1.0);
        int j = 0;
        while (j < s.n - 2 && u >= s.k[j + 1].u) ++j;
        const Key& a = s.k[j];
        const Key& b = s.k[j + 1];
        const double w = smooth ((u - a.u) / std::max (1.0e-6f, b.u - a.u));
        out.u = (float) u;
        out.st = (float) (a.st + (b.st - a.st) * w);
        out.amp = (float) (a.amp + (b.amp - a.amp) * w);
        out.eff = (float) (a.eff + (b.eff - a.eff) * w);
        out.voice = (float) (a.voice + (b.voice - a.voice) * w);
        out.vow = (float) (a.vow + (b.vow - a.vow) * w);
    }

    // slow smooth random line (one value per frame)
    inline std::vector<double> wanderLine (Rng& rng, int n, double fps, double hz, double depth)
    {
        std::vector<double> v ((size_t) n, 0.0);
        const double k = clampd (1.0 - std::exp (-2.0 * kPiOno * hz / fps), 1.0e-4, 0.9);
        const double norm = depth / std::sqrt (k / (2.0 - k));   // unit spread
        double y = 0.0;
        for (int i = 0; i < n; ++i) { y += k * (rng.gauss() - y); v[(size_t) i] = y * norm; }
        return v;
    }

    inline void humanEnv (const Engine& E, const double F[4], double* ln)
    {
        // a vowel as humps over a falling baseline, in dB, then natural log
        static const double gain[4] = { 21.0, 15.5, 11.0, 7.5 };
        static const double bw[4] = { 160.0, 220.0, 320.0, 450.0 };
        for (int k = 0; k < E.nb; ++k)
        {
            const double f = k * E.sr / E.N;
            double db = -7.0 * std::log2 (std::max (f, 250.0) / 250.0);
            if (f < 250.0) db -= 0.0;
            for (int i = 0; i < 4; ++i)
            {
                const double x = (f - F[i]) / bw[i];
                db += gain[i] / (1.0 + x * x);
            }
            ln[k] = db * 0.11512925;
        }
    }

    //--------------------------------------------------------------------------
    // The engine writes the performance itself, from the sound type.
    struct AutoPerf : Perf
    {
        const Engine& E;
        double D = 1.0, fps = 200.0;
        std::vector<Frame> fr;
        std::vector<float> vow;

        double duration() const override { return D; }
        void frame (double t, Frame& f) const override { f = lerpFrame (fr, t * fps); }
        void env (double t, double* ln) const override
        {
            const double pos = clampd (t * fps, 0.0, (double) vow.size() - 1.0001);
            const int i = (int) pos;
            const double a = pos - i;
            const double v = vow[(size_t) i] * (1.0 - a) + vow[(size_t) std::min ((int) vow.size() - 1, i + 1)] * a;
            const int v0 = std::min (4, (int) v);
            const double w = clampd (v - v0, 0.0, 1.0);
            double F[4];
            for (int j = 0; j < 4; ++j) F[j] = kVowel[v0][j] * (1.0 - w) + kVowel[v0 + 1][j] * w;
            humanEnv (E, F, ln);
        }

        AutoPerf (const Engine& e, const Sound& s, double duration, double f0Base, double stOffset,
                  double eff0, double breath, double driftSt, double var, Rng& rng)
            : E (e), D (duration)
        {
            const int n = (int) std::ceil (D * fps) + 2;
            fr.resize ((size_t) n);
            vow.resize ((size_t) n);
            const auto w1 = wanderLine (rng, n, fps, 1.3, 1.0);
            const auto w2 = wanderLine (rng, n, fps, 4.5, 1.0);
            const auto wa = wanderLine (rng, n, fps, 3.0, 1.0);
            const auto wv = wanderLine (rng, n, fps, 2.0, 1.0);
            for (int i = 0; i < n; ++i)
            {
                const double t = std::min (D, i / fps);
                Key k;
                evalSound (s, t, D, k);
                Frame& f = fr[(size_t) i];
                const double st = k.st + stOffset + (w1[(size_t) i] * 0.8 + w2[(size_t) i] * 0.25) * driftSt * (0.5 + var);
                f.f0 = f0Base * std::pow (2.0, st / 12.0);
                f.voice = clampd (k.voice + 0.03 * wv[(size_t) i] * var, 0.0, 1.0);
                f.eff = clampd (k.eff + eff0, 0.0, 1.0);
                f.amp = std::max (0.0, k.amp * (1.0 + 0.10 * wa[(size_t) i] * (0.4 + var)));
                f.breath = clampd (breath * (0.5 + 0.6 * (1.0 - f.eff)), 0.0, 1.0);
                vow[(size_t) i] = (float) clampd (k.vow + 0.25 * wv[(size_t) i] * var, 0.0, 5.0);
            }
            // never start or end with a click
            const int fi = std::min (n, (int) (0.004 * fps) + 1), fo = std::min (n, (int) (0.03 * fps) + 1);
            for (int i = 0; i < fi; ++i) fr[(size_t) i].amp *= (double) i / fi;
            for (int i = 0; i < fo; ++i) fr[(size_t) (n - 1 - i)].amp *= (double) i / fo;
        }
    };

    //--------------------------------------------------------------------------
    // Your own sound, analysed: pitch (YIN), spectral envelope (LPC), loudness.
    struct Analysis
    {
        double hop = 0.005, dur = 0.0, f0med = 0.0, voicedFrac = 0.0;
        int nf = 0, nb = 0;
        std::vector<float> f0, voice, amp, ln;   // ln: nf x nb
        std::vector<float> f0fill;
    };

    inline bool analyse (const Engine& E, const float* src, int len, Analysis& A)
    {
        if (len < (int) (0.06 * E.sr)) return false;
        const double sr = E.sr;
        // trim silence (10 ms blocks, 42 dB under the loudest)
        const int blk = std::max (8, (int) (0.01 * sr));
        std::vector<double> rmsb;
        for (int i = 0; i + blk <= len; i += blk)
        {
            double s = 0.0;
            for (int j = 0; j < blk; ++j) s += (double) src[i + j] * src[i + j];
            rmsb.push_back (std::sqrt (s / blk));
        }
        if (rmsb.empty()) return false;
        const double mx = *std::max_element (rmsb.begin(), rmsb.end());
        if (mx < 1.0e-4) return false;
        int b0 = 0, b1 = (int) rmsb.size() - 1;
        while (b0 < b1 && rmsb[(size_t) b0] < mx * 0.008) ++b0;
        while (b1 > b0 && rmsb[(size_t) b1] < mx * 0.008) --b1;
        const int s0 = std::max (0, (b0 - 1) * blk), s1 = std::min (len, (b1 + 2) * blk);
        const int n = s1 - s0;
        if (n < (int) (0.06 * sr)) return false;
        std::vector<double> x ((size_t) n);
        double pk = 1.0e-9;
        for (int i = 0; i < n; ++i) { x[(size_t) i] = src[s0 + i]; pk = std::max (pk, std::abs (x[(size_t) i])); }
        for (auto& v : x) v /= pk;

        A.hop = 0.005;
        A.dur = n / sr;
        A.nb = E.nb;
        const int hop = std::max (1, (int) std::round (A.hop * sr));
        A.nf = n / hop + 1;
        A.f0.assign ((size_t) A.nf, 0.0f);
        A.voice.assign ((size_t) A.nf, 0.0f);
        A.amp.assign ((size_t) A.nf, 0.0f);
        A.ln.assign ((size_t) A.nf * (size_t) A.nb, 0.0f);

        // loudness: 20 ms rms
        {
            const int w = std::max (4, (int) (0.02 * sr));
            std::vector<double> cs ((size_t) n + 1, 0.0);
            for (int i = 0; i < n; ++i) cs[(size_t) i + 1] = cs[(size_t) i] + x[(size_t) i] * x[(size_t) i];
            for (int t = 0; t < A.nf; ++t)
            {
                const int c = t * hop, a = std::max (0, c - w / 2), b = std::min (n, c + w / 2);
                A.amp[(size_t) t] = (float) std::sqrt ((cs[(size_t) b] - cs[(size_t) a]) / std::max (1, b - a));
            }
        }

        // pitch: YIN on a ~16 kHz copy
        {
            const int df = std::max (1, (int) (sr / 16000.0));
            const double fsd = sr / df;
            std::vector<double> d;
            d.reserve ((size_t) (n / df + 2));
            for (int i = 0; i + df <= n; i += df)
            {
                double s = 0.0;
                for (int j = 0; j < df; ++j) s += x[(size_t) (i + j)];
                d.push_back (s / df);
            }
            const int tauMin = std::max (2, (int) (fsd / 520.0)), tauMax = (int) (fsd / 48.0);
            const int W = (int) (0.034 * fsd);
            const int pad = tauMax + W;
            std::vector<double> xs ((size_t) d.size() + (size_t) pad * 2, 0.0);
            for (size_t i = 0; i < d.size(); ++i) xs[i + (size_t) pad] = d[i];
            std::vector<double> diff ((size_t) tauMax + 2), cm ((size_t) tauMax + 2);
            for (int t = 0; t < A.nf; ++t)
            {
                const int c = (int) std::round ((double) t * hop / df);
                const int a0 = c - W / 2 + pad;
                if (A.amp[(size_t) t] < 0.012) continue;
                diff[0] = 0.0;
                for (int tau = 1; tau <= tauMax; ++tau)
                {
                    double s = 0.0;
                    const double* p = &xs[(size_t) a0];
                    const double* q = &xs[(size_t) (a0 + tau)];
                    for (int j = 0; j < W; ++j) { const double e = p[j] - q[j]; s += e * e; }
                    diff[(size_t) tau] = s;
                }
                double run = 0.0;
                cm[0] = 1.0;
                for (int tau = 1; tau <= tauMax; ++tau)
                {
                    run += diff[(size_t) tau];
                    cm[(size_t) tau] = run > 1.0e-12 ? diff[(size_t) tau] * tau / run : 1.0;
                }
                int best = -1;
                for (int tau = tauMin; tau < tauMax; ++tau)
                    if (cm[(size_t) tau] < 0.16)
                    {
                        while (tau + 1 < tauMax && cm[(size_t) tau + 1] < cm[(size_t) tau]) ++tau;
                        best = tau;
                        break;
                    }
                double dmin;
                if (best < 0)
                {
                    best = tauMin;
                    for (int tau = tauMin; tau < tauMax; ++tau) if (cm[(size_t) tau] < cm[(size_t) best]) best = tau;
                }
                dmin = cm[(size_t) best];
                double tauF = best;
                if (best > 1 && best < tauMax)
                {
                    const double y0 = cm[(size_t) best - 1], y1 = cm[(size_t) best], y2 = cm[(size_t) best + 1];
                    const double den = y0 - 2.0 * y1 + y2;
                    if (std::abs (den) > 1.0e-9) tauF += clampd (0.5 * (y0 - y2) / den, -1.0, 1.0);
                }
                A.voice[(size_t) t] = (float) clampd ((0.5 - dmin) / 0.38, 0.0, 1.0);
                if (dmin < 0.34) A.f0[(size_t) t] = (float) (fsd / tauF);
            }
            // octave jumps and lone frames
            for (int pass = 0; pass < 2; ++pass)
                for (int t = 2; t < A.nf - 2; ++t)
                {
                    float nb[4] = { A.f0[(size_t) t - 2], A.f0[(size_t) t - 1], A.f0[(size_t) t + 1], A.f0[(size_t) t + 2] };
                    std::vector<float> v;
                    for (float q : nb) if (q > 0.0f) v.push_back (q);
                    if (A.f0[(size_t) t] > 0.0f && v.size() >= 2)
                    {
                        std::sort (v.begin(), v.end());
                        const float med = v[v.size() / 2];
                        const float r = A.f0[(size_t) t] / med;
                        if (r > 1.8f && r < 2.3f) A.f0[(size_t) t] *= 0.5f;
                        else if (r > 0.43f && r < 0.56f) A.f0[(size_t) t] *= 2.0f;
                        else if (r > 1.35f || r < 0.7f) { A.f0[(size_t) t] = 0.0f; A.voice[(size_t) t] *= 0.3f; }
                    }
                    else if (A.f0[(size_t) t] > 0.0f && v.empty()) { A.f0[(size_t) t] = 0.0f; A.voice[(size_t) t] *= 0.3f; }
                }
        }

        // spectral envelope: LPC on pre-emphasised 30 ms windows
        {
            const int order = std::min (40, 12 + (int) (sr / 2000.0));
            const int w = std::max (32, (int) (0.03 * sr));
            std::vector<double> win ((size_t) w), seg ((size_t) w);
            for (int i = 0; i < w; ++i) win[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * kPiOno * (i + 0.5) / w);
            std::vector<double> r ((size_t) order + 1), a ((size_t) order + 1), tmp ((size_t) order + 1);
            std::vector<Fft::C> buf ((size_t) E.N);
            std::vector<float> last ((size_t) E.nb, 0.0f);
            const double pre = 0.95;
            for (int t = 0; t < A.nf; ++t)
            {
                const int c = t * hop;
                for (int i = 0; i < w; ++i)
                {
                    const int k = c - w / 2 + i;
                    const double v0 = (k >= 0 && k < n) ? x[(size_t) k] : 0.0;
                    const double v1 = (k - 1 >= 0 && k - 1 < n) ? x[(size_t) k - 1] : 0.0;
                    seg[(size_t) i] = (v0 - pre * v1) * win[(size_t) i];
                }
                for (int lag = 0; lag <= order; ++lag)
                {
                    double s = 0.0;
                    for (int i = lag; i < w; ++i) s += seg[(size_t) i] * seg[(size_t) i - (size_t) lag];
                    const double lw = std::exp (-0.5 * std::pow (2.0 * kPiOno * 70.0 * lag / sr, 2.0));
                    r[(size_t) lag] = s * lw;
                }
                float* dst = &A.ln[(size_t) t * (size_t) A.nb];
                if (r[0] < 1.0e-10)
                {
                    for (int k = 0; k < A.nb; ++k) dst[k] = last[(size_t) k];
                    continue;
                }
                r[0] = r[0] * 1.0003 + 1.0e-9;
                std::fill (a.begin(), a.end(), 0.0);
                a[0] = 1.0;
                double err = r[0];
                for (int i = 1; i <= order; ++i)
                {
                    double acc = r[(size_t) i];
                    for (int j = 1; j < i; ++j) acc += a[(size_t) j] * r[(size_t) (i - j)];
                    const double kk = -acc / err;
                    tmp = a;
                    for (int j = 1; j < i; ++j) a[(size_t) j] = tmp[(size_t) j] + kk * tmp[(size_t) (i - j)];
                    a[(size_t) i] = kk;
                    err *= (1.0 - kk * kk);
                    if (err < 1.0e-14) break;
                }
                std::fill (buf.begin(), buf.end(), Fft::C (0.0, 0.0));
                for (int i = 0; i <= order; ++i) buf[(size_t) i] = a[(size_t) i];
                E.fft.run (buf.data(), false);
                for (int k = 0; k < A.nb; ++k)
                {
                    const double w2 = 2.0 * kPiOno * k / E.N;
                    const double pe = std::abs (Fft::C (1.0 - pre * std::cos (w2), pre * std::sin (w2)));
                    double v = -std::log (std::max (1.0e-6, std::abs (buf[(size_t) k]))) - std::log (std::max (1.0e-3, pe));
                    dst[k] = (float) v;
                }
                // smooth across frequency
                std::vector<float> sm ((size_t) A.nb);
                for (int k = 0; k < A.nb; ++k)
                {
                    const int k0 = std::max (0, k - 2), k1 = std::min (A.nb - 1, k + 2);
                    float s = 0.0f;
                    for (int j = k0; j <= k1; ++j) s += dst[j];
                    sm[(size_t) k] = s / (float) (k1 - k0 + 1);
                }
                for (int k = 0; k < A.nb; ++k) { dst[k] = sm[(size_t) k]; last[(size_t) k] = sm[(size_t) k]; }
            }
        }

        // summary
        std::vector<float> vf;
        int voiced = 0;
        for (int t = 0; t < A.nf; ++t) if (A.f0[(size_t) t] > 0.0f && A.voice[(size_t) t] > 0.4f) { vf.push_back (A.f0[(size_t) t]); ++voiced; }
        A.voicedFrac = (double) voiced / A.nf;
        if (! vf.empty()) { std::sort (vf.begin(), vf.end()); A.f0med = vf[vf.size() / 2]; }
        A.f0fill.assign ((size_t) A.nf, (float) std::max (60.0, A.f0med));
        {
            int prev = -1;
            for (int t = 0; t < A.nf; ++t)
                if (A.f0[(size_t) t] > 0.0f)
                {
                    if (prev < 0) for (int j = 0; j < t; ++j) A.f0fill[(size_t) j] = A.f0[(size_t) t];
                    else for (int j = prev + 1; j < t; ++j) A.f0fill[(size_t) j] = A.f0[(size_t) prev] + (A.f0[(size_t) t] - A.f0[(size_t) prev]) * (float) (j - prev) / (float) (t - prev);
                    A.f0fill[(size_t) t] = A.f0[(size_t) t];
                    prev = t;
                }
            if (prev >= 0) for (int j = prev + 1; j < A.nf; ++j) A.f0fill[(size_t) j] = A.f0[(size_t) prev];
        }
        return true;
    }

    //--------------------------------------------------------------------------
    // Your analysed sound as a performance (re-timed, pitch moved by the take).
    struct UserPerf : Perf
    {
        const Engine& E;
        const Analysis& A;
        double D = 1.0, fps = 200.0, ampPeak = 1.0;
        double f0Mul = 1.0;
        bool fallbackPitch = false;
        std::vector<Frame> fr;     // already on the output timeline
        std::vector<double> mapS;  // source time (frames) per output frame
        std::vector<float> vow;    // the sound type's own vowel per output frame

        double duration() const override { return D; }
        void frame (double t, Frame& f) const override { f = lerpFrame (fr, t * fps); }
        void env (double t, double* ln) const override
        {
            const double pos = clampd (mapS[(size_t) clampd (std::round (t * fps), 0.0, (double) mapS.size() - 1.0)], 0.0, (double) A.nf - 1.0001);
            const int i = (int) pos;
            const double a = pos - i;
            const float* p = &A.ln[(size_t) i * (size_t) A.nb];
            const float* q = &A.ln[(size_t) std::min (A.nf - 1, i + 1) * (size_t) A.nb];
            for (int k = 0; k < A.nb; ++k) ln[k] = p[k] * (1.0 - a) + q[k] * a;
            // the sound type colours your vowel: a Hit opens to "ae", a Death closes to "u"
            static thread_local std::vector<double> tmp;
            tmp.resize ((size_t) A.nb);
            const double vv = clampd (vow[(size_t) clampd (std::round (t * fps), 0.0, (double) vow.size() - 1.0)], 0.0, 5.0);
            const int v0 = std::min (4, (int) vv);
            const double w = clampd (vv - v0, 0.0, 1.0);
            double F[4];
            for (int j = 0; j < 4; ++j) F[j] = kVowel[v0][j] * (1.0 - w) + kVowel[v0 + 1][j] * w;
            humanEnv (E, F, tmp.data());
            for (int k = 0; k < A.nb; ++k) ln[k] = ln[k] * 0.7 + tmp[(size_t) k] * 0.3;
        }

        UserPerf (const Engine& e, const Analysis& an, const Sound& s, double duration, double f0Base, double stOffset,
                  double eff0, double breath, double var, Rng& rng)
            : E (e), A (an), D (duration)
        {
            const double S = A.dur;
            const double head = std::min (0.06, 0.25 * std::min (D, S)), tail = std::min (0.12, 0.3 * std::min (D, S));
            const int n = (int) std::ceil (D * fps) + 2;
            fr.resize ((size_t) n);
            mapS.resize ((size_t) n);
            vow.resize ((size_t) n);
            fallbackPitch = A.voicedFrac < 0.10;
            for (int t = 0; t < A.nf; ++t) ampPeak = std::max (ampPeak, (double) A.amp[(size_t) t]);
            ampPeak = 0.0;
            for (int t = 0; t < A.nf; ++t) ampPeak = std::max (ampPeak, (double) A.amp[(size_t) t]);
            ampPeak = std::max (1.0e-6, ampPeak);
            const auto wp = wanderLine (rng, n, fps, 1.5, 1.0);
            const auto wa = wanderLine (rng, n, fps, 3.0, 1.0);
            const double base = f0Base * std::pow (2.0, stOffset / 12.0);
            const double med = std::max (60.0, A.f0med);
            for (int i = 0; i < n; ++i)
            {
                const double t = std::min (D, i / fps);
                double st;
                if (t < head) st = t;
                else if (t > D - tail) st = S - (D - t);
                else st = head + (t - head) * (S - head - tail) / std::max (1.0e-6, D - head - tail);
                const double pos = clampd (st / A.hop, 0.0, (double) A.nf - 1.0001);
                mapS[(size_t) i] = pos;
                const int k = (int) pos;
                const double a = pos - k;
                const int k2 = std::min (A.nf - 1, k + 1);
                Key key;
                evalSound (s, t, D, key);
                Frame& f = fr[(size_t) i];
                vow[(size_t) i] = key.vow;
                const double ampU = std::pow (std::max (0.0, (A.amp[(size_t) k] * (1.0 - a) + A.amp[(size_t) k2] * a) / ampPeak), 0.85);
                // the sound type draws the loudness (its own attack, sustain and release);
                // your sound only rides on it as texture
                f.amp = std::max (0.0, (double) key.amp * (0.30 + 0.70 * std::min (1.0, ampU * 1.25)));
                // a short, hard sound starts with a punch and a burst of noise; a slow one rises
                const double punch = std::exp (-t / 0.022);
                if (s.att < 0.1) { f.amp *= 1.0 + 0.9 * punch; }
                if (fallbackPitch)
                {
                    f.f0 = base * std::pow (2.0, (key.st * 1.25 + wp[(size_t) i] * 0.4) / 12.0);
                    f.voice = clampd ((double) key.voice * (ampU > 0.04 ? 1.0 : 0.0), 0.0, 1.0);
                }
                else
                {
                    const double f0s = A.f0fill[(size_t) k] * (1.0 - a) + A.f0fill[(size_t) k2] * a;
                    const double contour = std::pow (f0s / med, 0.45);   // a little of your intonation: the gesture draws the pitch
                    f.f0 = base * contour * std::pow (2.0, (key.st * 1.25 + wp[(size_t) i] * 0.25 * var) / 12.0);
                    const double uv = A.voice[(size_t) k] * (1.0 - a) + A.voice[(size_t) k2] * a;
                    f.voice = clampd (0.4 * uv + 0.6 * (double) key.voice, 0.0, 1.0);
                }
                if (s.att < 0.1) f.voice *= 1.0 - 0.45 * punch;
                f.eff = clampd (0.72 * (double) key.eff + 0.25 * ampU + eff0, 0.0, 1.0);
                f.breath = clampd (breath * (0.5 + 0.6 * (1.0 - f.eff)), 0.0, 1.0);
                f.amp *= 1.0 + 0.06 * wa[(size_t) i] * var;
            }
            const int fi = std::min (n, (int) (0.004 * fps) + 1), fo = std::min (n, (int) (0.03 * fps) + 1);
            for (int i = 0; i < fi; ++i) fr[(size_t) i].amp *= (double) i / fi;
            for (int i = 0; i < fo; ++i) fr[(size_t) (n - 1 - i)].amp *= (double) i / fo;
        }
    };

    //==========================================================================
    // How one voice is coloured.
    struct VoiceCfg
    {
        double tract = 1.0, tilt = 0.0, nasal = 0.0, rasp = 1.0, sub = 0.3, fry = 0.2, jitter = 0.015, growl = 0.0, growlDepth = 0.0;
        double bodyHz = 0.0, bodyDb = 0.0, drift = 0.04, sat = 0.2, breathHi = 0.35;
        double f0Mul = 1.0, level = 1.0;
    };

    // warp the natural-log envelope (formants x ratio), colour it, make its mean power 1
    inline void shapeEnv (const Engine& E, const double* in, double* out, double ratio, double tiltDb, const VoiceCfg& c)
    {
        const double ln10 = 0.11512925;
        double pw = 0.0;
        for (int k = 0; k < E.nb; ++k)
        {
            const double f = k * E.sr / E.N;
            const double sp = k / ratio;
            double v;
            if (sp >= E.nb - 1) v = in[E.nb - 1] - 0.0004 * (sp - (E.nb - 1));
            else { const int i = (int) sp; const double a = sp - i; v = in[i] * (1.0 - a) + in[i + 1] * a; }
            double db = tiltDb * std::log2 (std::max (f, 90.0) / 1000.0);
            if (c.nasal > 0.0)
            {
                const double x1 = (f - 270.0) / 90.0, x2 = (f - 950.0) / 280.0;
                db += c.nasal * (7.0 / (1.0 + x1 * x1) - 11.0 / (1.0 + x2 * x2));
            }
            if (c.bodyHz > 0.0)
            {
                const double x = std::log2 (std::max (f, 20.0) / c.bodyHz) / 0.45;
                db += c.bodyDb * std::exp (-0.5 * x * x);
            }
            if (f < 40.0) db -= 12.0 * std::log2 (40.0 / std::max (f, 5.0));
            if (f > 9000.0) db -= 24.0 * std::log2 (f / 9000.0);
            v += db * ln10;
            v = std::max (v, -11.0 + 0.0);   // floor relative to nothing: keeps the dynamic range sane after the mean
            out[k] = v;
            pw += std::exp (2.0 * v);
        }
        const double g = -0.5 * std::log (std::max (1.0e-30, pw / E.nb));
        for (int k = 0; k < E.nb; ++k) out[k] += g;
        // dynamic range: nothing more than 80 dB under the peak
        double mx = -1.0e9;
        for (int k = 0; k < E.nb; ++k) mx = std::max (mx, out[k]);
        for (int k = 0; k < E.nb; ++k) out[k] = std::max (out[k], mx - 9.2);
    }

    // minimum-phase glottal pulse (unit energy) with a fractional delay
    inline void minPhasePulse (const Engine& E, const double* ln, double frac, std::vector<Fft::C>& buf, std::vector<double>& h)
    {
        const int N = E.N;
        for (int k = 0; k < E.nb; ++k) buf[(size_t) k] = Fft::C (ln[k], 0.0);
        for (int k = 1; k < N / 2; ++k) buf[(size_t) (N - k)] = buf[(size_t) k];
        E.fft.run (buf.data(), true);   // real cepstrum
        std::vector<Fft::C>& c = buf;
        for (int n = 1; n < N / 2; ++n) c[(size_t) n] = Fft::C (2.0 * c[(size_t) n].real(), 0.0);
        c[0] = Fft::C (c[0].real(), 0.0);
        c[(size_t) N / 2] = Fft::C (c[(size_t) N / 2].real(), 0.0);
        for (int n = N / 2 + 1; n < N; ++n) c[(size_t) n] = Fft::C (0.0, 0.0);
        E.fft.run (c.data(), false);
        for (int k = 0; k < N; ++k)
        {
            const int kk = k <= N / 2 ? k : k - N;
            c[(size_t) k] = std::exp (c[(size_t) k]) * std::polar (1.0, -2.0 * kPiOno * kk * frac / N);
        }
        E.fft.run (c.data(), true);
        double en = 0.0;
        const int L = E.Lh;
        h.assign ((size_t) L, 0.0);
        for (int i = 0; i < L; ++i)
        {
            double w = 1.0;
            if (i > L * 6 / 10) { const double x = (double) (i - L * 6 / 10) / (L - L * 6 / 10); w = 0.5 + 0.5 * std::cos (kPiOno * x); }
            h[(size_t) i] = c[(size_t) i].real() * w;
            en += h[(size_t) i] * h[(size_t) i];
        }
        const double g = 1.0 / std::sqrt (std::max (1.0e-20, en));
        for (auto& v : h) v *= g;
    }

    //==========================================================================
    inline std::vector<double> renderVoice (const Engine& E, const Perf& P, const VoiceCfg& c, uint64_t seed, const std::atomic<bool>* cancel)
    {
        Rng rng (seed);
        const double sr = E.sr;
        const double D = P.duration();
        const int n = (int) (D * sr) + (int) (0.05 * sr);
        std::vector<double> out ((size_t) n + (size_t) E.Lh + 8, 0.0);
        std::vector<double> ln ((size_t) E.nb), lw ((size_t) E.nb), h;
        std::vector<Fft::C> buf ((size_t) E.N);
        Frame f;

        // ---- voiced: pitch-synchronous minimum-phase pulses ----
        double t = 0.0, drift = 0.0, gph = rng.uni(), glp = 0.0;
        bool alt = false;
        int count = 0;
        while (t < D)
        {
            if ((++count & 63) == 0 && cancel != nullptr && cancel->load()) return {};
            P.frame (t, f);
            const double f0 = clampd (f.f0 * c.f0Mul, 38.0, 1500.0);
            double T = 1.0 / f0;
            const double e = f.eff;
            const double jit = c.jitter * (0.5 + e) * (0.35 + 0.65 * c.rasp);
            T *= 1.0 + jit * rng.gauss();
            const double sub = clampd (c.sub * (0.1 + 1.15 * e) * c.rasp, 0.0, 1.0);
            double am = 1.0;
            alt = ! alt;
            if (sub > 0.05) { T *= 1.0 + (alt ? 0.09 : -0.09) * sub; am *= 1.0 + (alt ? -0.40 : 0.40) * sub; }
            if (rng.uni() < c.fry * (1.0 - 0.8 * e) * 0.22) { T *= 1.35 + 0.7 * rng.uni(); am *= 0.5; }
            if (c.growl > 0.0 && c.growlDepth > 0.0)
            {
                glp += (rng.gauss() - glp) * 0.15;
                gph += T * c.growl * (1.0 + 0.25 * glp);
                gph -= std::floor (gph);
                const double ph = 0.5 - 0.5 * std::cos (2.0 * kPiOno * gph);
                am *= 1.0 - c.growlDepth * (0.3 + 0.7 * e) * ph;
            }
            am *= 1.0 + 0.05 * c.rasp * rng.gauss();
            const double voice = clampd (f.voice, 0.0, 1.0);
            const double a = f.amp * std::sqrt (voice) * std::sqrt (T * sr) * am;
            if (a > 1.0e-7)
            {
                P.env (t, ln.data());
                drift += (rng.gauss() * 0.02 - drift) * 0.08;
                const double ratio = c.tract * (1.0 + c.drift * 3.0 * drift);
                shapeEnv (E, ln.data(), lw.data(), ratio, c.tilt + 3.5 * (e - 0.4), c);
                const double pos = t * sr;
                const long ip = (long) std::floor (pos);
                minPhasePulse (E, lw.data(), pos - ip, buf, h);
                const long room = (long) out.size() - ip;
                for (long i = 0; i < (long) h.size() && i < room; ++i) if (ip + i >= 0) out[(size_t) (ip + i)] += h[(size_t) i] * a;
            }
            t += T;
        }

        // ---- aperiodic: shaped noise (full band for unvoiced, high band for breath) ----
        {
            const int Hn = E.N / 2;
            std::vector<double> nFull ((size_t) n + (size_t) E.N * 2, 0.0), nHi ((size_t) n + (size_t) E.N * 2, 0.0);
            std::vector<Fft::C> X ((size_t) E.N), Y1 ((size_t) E.N), Y2 ((size_t) E.N);
            std::vector<double> g1 ((size_t) E.nb), g2 ((size_t) E.nb);
            std::vector<double> win ((size_t) E.N);
            for (int i = 0; i < E.N; ++i) win[(size_t) i] = std::sin (kPiOno * (i + 0.5) / E.N);
            const int M = n / Hn + 2;
            double dr = 0.0;
            for (int m = 0; m < M; ++m)
            {
                if (cancel != nullptr && cancel->load()) return {};
                const double tc = std::min (D, (double) m * Hn / sr);
                P.env (tc, ln.data());
                dr += (rng.gauss() * 0.02 - dr) * 0.08;
                shapeEnv (E, ln.data(), lw.data(), c.tract * (1.0 + c.drift * 3.0 * dr), c.tilt, c);
                double p1 = 0.0, p2 = 0.0;
                for (int k = 0; k < E.nb; ++k)
                {
                    const double f2 = k * sr / E.N;
                    const double ramp = smooth ((f2 - 1500.0) / 4500.0);
                    g1[(size_t) k] = std::exp (lw[(size_t) k]);
                    g2[(size_t) k] = g1[(size_t) k] * ramp;
                    p1 += g1[(size_t) k] * g1[(size_t) k];
                    p2 += g2[(size_t) k] * g2[(size_t) k];
                }
                const double s1 = 1.0 / std::sqrt (std::max (1.0e-20, p1 / E.nb)), s2 = 1.0 / std::sqrt (std::max (1.0e-20, p2 / E.nb));
                for (int i = 0; i < E.N; ++i) X[(size_t) i] = Fft::C (rng.gauss(), 0.0);
                E.fft.run (X.data(), false);
                for (int k = 0; k < E.nb; ++k) { Y1[(size_t) k] = X[(size_t) k] * g1[(size_t) k] * s1; Y2[(size_t) k] = X[(size_t) k] * g2[(size_t) k] * s2; }
                for (int k = 1; k < E.N / 2; ++k) { Y1[(size_t) (E.N - k)] = std::conj (Y1[(size_t) k]); Y2[(size_t) (E.N - k)] = std::conj (Y2[(size_t) k]); }
                E.fft.run (Y1.data(), true);
                E.fft.run (Y2.data(), true);
                const long start = (long) m * Hn - Hn;
                for (int i = 0; i < E.N; ++i)
                {
                    const long idx = start + i;
                    if (idx < 0 || idx >= (long) nFull.size()) continue;
                    nFull[(size_t) idx] += Y1[(size_t) i].real() * win[(size_t) i];
                    nHi[(size_t) idx] += Y2[(size_t) i].real() * win[(size_t) i];
                }
            }
            for (int i = 0; i < n; ++i)
            {
                P.frame (std::min (D, i / sr), f);
                const double v = clampd (f.voice, 0.0, 1.0);
                const double amp = f.amp;
                out[(size_t) i] += amp * (std::sqrt (1.0 - v) * nFull[(size_t) i] + std::sqrt (v) * f.breath * c.breathHi * 1.0 * nHi[(size_t) i]);
            }
        }
        out.resize ((size_t) n);
        return out;
    }

    //==========================================================================
    inline double rmsOf (const std::vector<double>& v)
    {
        double s = 0.0;
        for (double x : v) s += x * x;
        return std::sqrt (s / std::max<size_t> (1, v.size()));
    }

    // estimate of a take's pitch (median of voiced frames), for the labels
    inline double medianF0 (const Engine& E, const std::vector<float>& a)
    {
        Analysis A;
        if (! analyse (E, a.data(), (int) a.size(), A)) return 0.0;
        return A.f0med;
    }

    // Renders the whole set. src may be null (Auto Voice). Returns false if cancelled.
    inline bool renderTakes (const Params& p, const float* src, int srcLen, double sr, unsigned int seed,
                             std::vector<Take>& takes, const std::atomic<bool>* cancel)
    {
        Engine E;
        E.init (sr);
        const Creature& cr = kCreature[std::clamp (p.creature, 0, kCreatures - 1)];
        const Sound& so = kSound[std::clamp (p.sound, 0, kSounds - 1)];
        const int nT = std::clamp (p.takes, 1, kMaxTakes);
        Analysis A;
        const bool haveUser = p.source == 1 && src != nullptr && srcLen > 0 && analyse (E, src, srcLen, A);
        Rng rng ((uint64_t) seed * 7919ull + (uint64_t) p.creature * 131ull + (uint64_t) p.sound * 17ull + 5ull);

        // stratified, shuffled length and pitch positions so a set always spans its range
        auto shuffled = [&rng] (int n)
        {
            std::vector<int> v ((size_t) n);
            for (int i = 0; i < n; ++i) v[(size_t) i] = i;
            for (int i = n - 1; i > 0; --i) std::swap (v[(size_t) i], v[(size_t) rng.next() % (uint64_t) (i + 1)]);
            return v;
        };
        const auto orderLen = shuffled (nT), orderPit = shuffled (nT);

        const double sizeK = (p.size - 50.0) / 50.0;                       // -1..1
        const double sizeMul = std::pow (2.0, -sizeK * 0.9);              // f0
        const double tractMul = std::pow (2.0, -sizeK * 0.45);             // formants
        const double raspK = clampd (p.rasp / 50.0, 0.0, 2.0);
        const double breathK = clampd (p.breath / 50.0, 0.0, 2.0);
        const double bodyK = clampd (p.body / 50.0, 0.0, 2.0);
        const double var = clampd (p.variation / 100.0, 0.0, 1.0);
        const bool U = haveUser;
        const double spreadSt = p.spread / 100.0 * (U ? 12.0 : 4.5);
        const double lenScale = std::pow (2.0, (p.length - 50.0) / 50.0 * 0.6);

        takes.assign ((size_t) nT, Take());
        for (int i = 0; i < nT; ++i)
        {
            if (cancel != nullptr && cancel->load()) return false;
            Rng tr ((uint64_t) seed * 1000003ull + (uint64_t) i * 7919ull + (uint64_t) p.creature * 31ull + (uint64_t) p.sound * 977ull + 11ull);
            const double lf = nT == 1 ? 0.5 : (orderLen[(size_t) i] + 0.5 + 0.5 * tr.bip() * var) / nT;
            const double pf = nT == 1 ? 0.0 : ((orderPit[(size_t) i] + 0.5) / nT) * 2.0 - 1.0;
            double D;
            D = so.dMin * std::pow (so.dMax / so.dMin, clampd (lf, 0.0, 1.0)) * lenScale;
            // your sound is re-timed to the sound type (a Hit is short, a Spawn is long), leaning a little on its own length
            if (haveUser) D *= clampd (std::pow (A.dur / std::sqrt (so.dMin * so.dMax), 0.3), 0.6, 1.7);
            D = clampd (D, 0.12, 9.5);
            const double st = p.pitch + pf * spreadSt + tr.bip() * 0.5 * var;
            const double eff0 = tr.bip() * 0.12 * var;
            const double f0Base = cr.f0 * sizeMul;
            const double breath = clampd (cr.breath * breathK, 0.0, 1.0);
            const double driftSt = cr.drift * 12.0;
            const uint64_t vseed = tr.next();

            std::unique_ptr<Perf> perf;
            if (haveUser) perf = std::make_unique<UserPerf> (E, A, so, D, f0Base, st, eff0, breath, var, tr);
            else perf = std::make_unique<AutoPerf> (E, so, D, f0Base, st, eff0, breath, driftSt, var, tr);

            VoiceCfg c;
            c.tract = cr.tract * tractMul * (1.0 + 0.03 * tr.bip() * var);
            if (U) c.tract *= std::pow (2.0, -st / 12.0 * 0.30);   // a higher take is a smaller throat, a lower one a bigger
            c.tilt = cr.tilt;
            c.nasal = cr.nasal;
            c.rasp = clampd (cr.rasp * 2.0 * raspK * 0.5 + 0.0, 0.0, 1.6);
            c.sub = cr.sub;
            c.fry = cr.fry;
            c.jitter = cr.jitter;
            c.growl = cr.growl; c.growlDepth = cr.growlDepth;
            c.bodyHz = cr.bodyHz; c.bodyDb = cr.bodyDb * bodyK;
            const bool noBody = U && cr.bodyHz <= 0.0;
            if (U) { if (noBody) { c.bodyHz = 130.0; c.bodyDb = 5.0 * bodyK; } c.bodyDb *= 1.7; }
            c.drift = cr.drift;
            c.breathHi = 0.35 * (0.4 + 0.6 * breathK);

            auto v1 = renderVoice (E, *perf, c, vseed, cancel);
            if (v1.empty() && cancel != nullptr && cancel->load()) return false;
            const bool noLayer = U && cr.layer <= 0.0;
            const double layerG = (noLayer ? 0.22 : cr.layer) * bodyK * (U ? 1.6 : 1.0);
            if (layerG > 0.03)
            {
                VoiceCfg c2 = c;
                c2.f0Mul = noLayer ? 0.5 : cr.layerPitch;
                c2.tract = c.tract * (noLayer ? 0.85 : cr.layerTract);
                c2.rasp = c.rasp * 0.8;
                c2.growlDepth *= 0.6;
                c2.bodyHz = 0.0;
                auto v2 = renderVoice (E, *perf, c2, vseed ^ 0xABCDEF1234ull, cancel);
                if (v2.empty() && cancel != nullptr && cancel->load()) return false;
                const double r1 = rmsOf (v1), r2 = rmsOf (v2);
                const double g = r2 > 1.0e-9 ? layerG * 0.7 * r1 / r2 : 0.0;
                const int dl = (int) (tr.range (0.002, 0.008) * sr);
                for (size_t k = 0; k < v1.size(); ++k) if (k >= (size_t) dl && k - (size_t) dl < v2.size()) v1[k] += v2[k - (size_t) dl] * g;
            }

            // saturation (more with rasp), DC and rumble out, then the level
            const double drive = 1.0 + 2.2 * cr.sat * raspK;
            double pk0 = 1.0e-9;
            for (double v : v1) pk0 = std::max (pk0, std::abs (v));
            for (auto& v : v1) v = std::tanh (v / pk0 * drive) / std::tanh (drive);
            {
                // 2nd-order high-pass at 28 Hz
                const double w0 = 2.0 * kPiOno * 28.0 / sr, cs = std::cos (w0), al = std::sin (w0) / 1.4142;
                const double b0 = (1 + cs) / 2, b1 = -(1 + cs), b2 = b0, a0 = 1 + al, a1 = -2 * cs, a2 = 1 - al;
                double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
                for (auto& v : v1)
                {
                    const double y = (b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2) / a0;
                    x2 = x1; x1 = v; y2 = y1; y1 = y; v = y;
                }
            }
            const int fo = std::min ((int) v1.size(), (int) (0.02 * sr));
            for (int k = 0; k < fo; ++k) v1[v1.size() - 1 - (size_t) k] *= (double) k / fo;
            double pk = 1.0e-9;
            for (double v : v1) pk = std::max (pk, std::abs (v));
            const double g = so.level / pk;
            Take& T = takes[(size_t) i];
            T.audio.resize (v1.size());
            for (size_t k = 0; k < v1.size(); ++k) T.audio[k] = (float) (v1[k] * g);
            T.gain = g;
            T.seconds = (double) T.audio.size() / sr;
            T.f0 = f0Base * std::pow (2.0, st / 12.0);
        }
        return true;
    }
}
