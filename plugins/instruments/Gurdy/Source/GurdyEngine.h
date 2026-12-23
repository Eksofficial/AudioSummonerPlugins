#pragma once

// Gurdy's sound engine: a line-for-line C++ port of reference/dsp.js (the browser prototype, the source of truth
// for the sound). Plain C++, no JUCE. Every class here is the JS class of the same name; comments mark the few places
// the port has to differ:
//  - nothing is allocated while playing: 33 voice slots and every delay line are made in prepare();
//  - Math.random is a seeded mulberry32 stream (Rng), so a render repeats exactly, and the offline test can run the
//    JS engine on the very same numbers (tests/ref_render.js) and compare sample by sample;
//  - Float32Array storage stays float here, so the rounding is the same as the prototype's;
//  - the Consort's line grows above 96 kHz (the prototype's 4096 samples is too short at 192 kHz).
// The engine renders in blocks of up to 32 samples (B), exactly like the prototype: sequencer steps, voice
// removal and the punch-in filter sweep move once a block.
//
// Since 0.2.0 the plugin no longer plays the prototype's sound exactly: `Engine::proto` (false in the plugin, true
// only in tests/reference_render.cpp) keeps the prototype's behaviour so tests/reference.sh still checks the port
// bit-close. With proto off (the plugin), the engine fixes the prototype's faults (docs/GURDY.md "Changes from the
// prototype"):
//  - the lute's string loop uses a first-order Thiran allpass for the fractional delay and compensates its loop
//    filter, so every note decays at its design time and high notes keep sounding;
//  - shawm and bagpipe voices carry no DC (the pulse's mean is taken off, then a 10 Hz blocker per voice);
//  - stolen voices, a retriggered Huzzah or Dragon and a panic fade out over 3 ms instead of stopping dead;
//  - gains and mixes are smoothed per sample, the echo time glides when the tempo changes, Drive crossfades in
//    and is level matched;
//  - punch-ins crossfade in and out over 5 ms, the Cathedral's return and feedback ramp, Sink and Rise start
//    from a clear filter, and Tape stop starts from the newest sample;
//  - the drone always tunes to the key's root at 48 + root (the prototype's "scale" rule);
//  - new: pitch bend, Bells damping on note-off, accents, four patterns with a chain, stems, All Sound Off.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace gdy
{
    constexpr double TAU = 6.283185307179586;
    constexpr double PI  = 3.141592653589793;
    constexpr int B = 32;          // the engine's block
    constexpr int kVoices = 32;    // voices that sound at once
    constexpr int kFadeSlots = 8;  // room for stolen voices fading out (3 ms) beside them
    constexpr int kSlots = kVoices + 1 + kFadeSlots;   // the prototype needs 33: 32 sound, the 33rd is the one being added
    constexpr int kKit = 12, kSteps = 16, kPunch = 8, kInst = 8, kPats = 4, kChain = 16;
    constexpr int kMaxSteps = 64;   // 0.5.0: a pattern is 1 to 64 steps long (kSteps, 16, is the prototype's and the default)
    constexpr int kRates = 4;       // 0.5.0: a pattern's step: 1/8, 1/16, 1/16 triplet, 1/32
    inline int stepsPerBeat (int rate) { static const int k[kRates] = { 2, 4, 6, 8 }; return k[rate < 0 ? 0 : rate >= kRates ? kRates - 1 : rate]; }
    constexpr double kAccent = 1.3;   // an accented step plays this much louder

    // Math.random(), seeded: mulberry32 (the same code is in tests/ref_render.js)
    struct Rng
    {
        std::uint32_t a = 0x9e3779b9u;
        void seed (std::uint32_t s) { a = s; }
        double next()
        {
            a += 0x6D2B79F5u;
            std::uint32_t t = (a ^ (a >> 15)) * (1u | a);
            t = (t + ((t ^ (t >> 7)) * (61u | t))) ^ t;
            return (double) (t ^ (t >> 14)) / 4294967296.0;
        }
    };

    inline double mtof (double m) { return 440.0 * std::pow (2.0, (m - 69.0) / 12.0); }
    inline double T60 (double t, double sr) { return std::exp (-6.9 / (std::max (0.002, t) * sr)); }
    inline double jsRound (double x) { return std::floor (x + 0.5); }   // Math.round (halves go up)

    //==========================================================================
    // primitives
    struct Biq
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        static void w (double sr, double f, double q, double& c, double& a)
        {
            const double ww = TAU * std::min (std::max (f, 10.0), sr * 0.45) / sr;
            c = std::cos (ww); a = std::sin (ww) / (2.0 * q);
        }
        Biq& bp (double sr, double f, double q) { double c, a; w (sr, f, q, c, a); const double n = 1.0 / (1.0 + a); b0 = a * n; b1 = 0; b2 = -a * n; a1 = -2.0 * c * n; a2 = (1.0 - a) * n; return *this; }
        Biq& lp (double sr, double f, double q) { double c, a; w (sr, f, q, c, a); const double n = 1.0 / (1.0 + a); b0 = (1.0 - c) / 2.0 * n; b1 = (1.0 - c) * n; b2 = b0; a1 = -2.0 * c * n; a2 = (1.0 - a) * n; return *this; }
        Biq& hp (double sr, double f, double q) { double c, a; w (sr, f, q, c, a); const double n = 1.0 / (1.0 + a); b0 = (1.0 + c) / 2.0 * n; b1 = -(1.0 + c) * n; b2 = b0; a1 = -2.0 * c * n; a2 = (1.0 - a) * n; return *this; }
        void clear() { b0 = 1; b1 = b2 = a1 = a2 = z1 = z2 = 0; }
        void zero() { z1 = z2 = 0; }   // the state only (the coefficients stay)
        double run (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    };

    inline double blep (double t, double dt)
    {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
        return 0.0;
    }

    struct Env
    {
        double sr = 48000, v = 0, ai = 0, dc = 0, s = 0, rc = 0; int st = 1;
        void init (double rate, double a, double d, double sus, double r) { sr = rate; v = 0; st = 1; set (a, d, sus, r); }
        void set (double a, double d, double sus, double r)
        {
            ai = 1.0 / std::max (1.0, a * sr); dc = std::exp (-1.0 / (std::max (0.001, d) * sr)); s = sus; rc = std::exp (-1.0 / (std::max (0.001, r) * sr));
        }
        void off() { st = 3; }
        double next()
        {
            if (st == 1) { v += ai; if (v >= 1.0) { v = 1.0; st = 2; } }
            else if (st == 2) v = s + (v - s) * dc;
            else v *= rc;
            return v;
        }
        bool done() const { return st == 3 && v < 1e-4; }
    };

    // the chant's vowel table (oo, oh, ah, eh, ee): four formants and their levels
    constexpr double VOW[5][8] = { { 350, 600, 2400, 2675, 0, -20, -32, -28 }, { 400, 750, 2400, 2600, 0, -11, -21, -20 }, { 600, 1040, 2250, 2450, 0, -7, -9, -9 },
                                   { 400, 1620, 2400, 2800, 0, -12, -9, -12 }, { 270, 1850, 2600, 3050, 0, -24, -16, -22 } };
    constexpr double BW[4] = { 80, 90, 120, 130 };

    struct Formants
    {
        double sr = 48000, sc = 1; Biq f[4]; double g[4] = { 1, 1, 1, 1 };
        void init (double rate, double scale = 1.0) { sr = rate; sc = scale != 0.0 ? scale : 1.0; for (auto& b : f) b.clear(); for (auto& x : g) x = 1; }
        void set (double v)
        {
            const double x = std::max (0.0, std::min (0.9999, v)) * 4.0; const int i = (int) std::floor (x); const double fr = x - i;
            double p[8]; for (int k = 0; k < 8; ++k) p[k] = VOW[i][k] + (VOW[i + 1][k] - VOW[i][k]) * fr;
            for (int k = 0; k < 4; ++k) { const double hz = p[k] * sc; f[k].bp (sr, hz, hz / BW[k]); g[k] = std::pow (10.0, p[k + 4] / 20.0); }
        }
        double run (double x) { return f[0].run (x) * g[0] + f[1].run (x) * g[1] + f[2].run (x) * g[2] + f[3].run (x) * g[3]; }
    };

    //==========================================================================
    // the drum kit: modes [f, amp, t60], drop (start pitch ratio), dt (drop time), noise [f, q, amp, t60], hits [sec, gain]
    struct Mode3 { double f, a, t; };
    struct Noise4 { double f, q, a, t; };
    struct Hit2 { double s, g; };
    struct KitSpec
    {
        const char* name; int special;   // 0 modal, 1 shout, 2 dragon
        int nm; Mode3 m[5]; double drop, dt; int nn; Noise4 n[2]; int nh; Hit2 hits[4];
    };
    inline const KitSpec KIT[kKit] =
    {
        { "Frame drum",  0, 4, { { 68, 1, .5 }, { 109, .5, .32 }, { 149, .35, .25 }, { 186, .25, .2 } }, 1.3, .04, 2, { { 120, 1, .35, .04 }, { 1800, .8, .12, .03 } }, 0, {} },
        { "Frame slap",  0, 2, { { 340, .5, .09 }, { 530, .4, .07 } }, 1, .01, 1, { { 2600, 1.2, 1.1, .04 } }, 0, {} },
        { "Battle tom",  0, 3, { { 92, 1, .7 }, { 150, .45, .45 }, { 203, .3, .35 } }, 1.7, .09, 1, { { 420, 1, .3, .06 } }, 0, {} },
        { "Tabor",       0, 2, { { 185, .8, .16 }, { 296, .4, .12 } }, 1.15, .02, 1, { { 3600, .7, .9, .16 } }, 0, {} },
        { "Tambourine",  0, 4, { { 6400, .22, .2 }, { 8100, .18, .18 }, { 9600, .16, .15 }, { 11200, .13, .13 } }, 1, .01, 1, { { 9000, .8, .7, .1 } }, 4, { { 0, 1 }, { .009, .6 }, { .019, .4 }, { .031, .25 } } },
        { "Clapper",     0, 2, { { 1150, .7, .045 }, { 1880, .45, .035 } }, 1, .01, 1, { { 1500, 2, .9, .014 } }, 2, { { 0, 1 }, { .013, .7 } } },
        { "Hooves",      0, 2, { { 620, .8, .055 }, { 1040, .45, .045 } }, 1, .01, 1, { { 900, 1.5, .5, .012 } }, 2, { { 0, 1 }, { .085, .7 } } },
        { "Handbell",    0, 5, { { 1046, 1, 1.8 }, { 2520, .45, 1.1 }, { 2830, .3, .9 }, { 4210, .18, .55 }, { 5420, .1, .35 } }, 1, .01, 1, { { 6000, 1, .4, .004 } }, 0, {} },
        { "Anvil",       0, 4, { { 1520, 1, 1.3 }, { 3870, .6, 1 }, { 4520, .5, .85 }, { 6910, .3, .55 } }, 1, .01, 1, { { 5000, 1, .8, .006 } }, 0, {} },
        { "Sword clash", 0, 5, { { 2350, .6, 1 }, { 3410, .5, .8 }, { 4980, .4, .65 }, { 6220, .35, .55 }, { 8090, .25, .45 } }, 1, .01, 1, { { 6200, .6, .9, .14 } }, 2, { { 0, 1 }, { .055, .55 } } },
        { "Huzzah",      1, 0, {}, 1, .01, 0, {}, 0, {} },
        { "Dragon",      2, 0, {}, 1, .01, 0, {}, 0, {} },
    };

    // bell partials (hum, prime, tierce, quint, nominal...)
    constexpr double BR[10] = { 0.5, 1, 1.19, 1.5, 2, 2.51, 2.66, 3.01, 4.17, 5.43 };
    constexpr double BA[10] = { 0.5, 1, 0.55, 0.35, 0.6, 0.3, 0.22, 0.18, 0.12, 0.08 };
    constexpr double BT[10] = { 1.4, 1, 0.8, 0.7, 0.6, 0.45, 0.4, 0.35, 0.25, 0.18 };

    // modes of the melody: semitones of each degree
    constexpr int kModes = 6;
    inline const char* const kModeNames[kModes] = { "Dorian", "Phrygian", "Lydian", "Mixolydian", "Aeolian", "Ionian" };
    constexpr int MODES[kModes][7] = { { 0, 2, 3, 5, 7, 9, 10 }, { 0, 1, 3, 5, 7, 8, 10 }, { 0, 2, 4, 6, 7, 9, 11 },
                                       { 0, 2, 4, 5, 7, 9, 10 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 4, 5, 7, 9, 11 } };

    //==========================================================================
    // One voice slot. The prototype makes an object per note (Lute, Gurdy (the hurdy-gurdy, tHurdy here), Reed, Flute, Horn, Choir, Bell, Drum,
    // Shout, Dragon); here a slot holds the state of every kind and `type` says which one is playing.
    enum Type { tLute, tHurdy, tReed, tFlute, tHorn, tChoir, tBell, tDrum, tShout, tDragon };

    struct Str   // one Karplus-Strong course of the lute
    {
        float* buf = nullptr; int cap = 0;
        std::int64_t mask = 0, w = 0; double D = 0, s = 0, prev = 0, f = 0, g = 1;
        // the plugin's loop (proto off): integer delay M, a Thiran allpass (eta) for the rest, and the loop gain
        // gc = g / |H(f)| that makes up for the averaging filter's loss at the note
        int M = 1; double eta = 0, apx = 0, apy = 0, hm = 1, gc = 1, f0 = 0;
    };

    // Phase delays (in samples) at w (radians per sample): the lute's averaging filter (1 - s) + s z^-1, and a
    // first-order allpass (eta + z^-1) / (1 + eta z^-1).
    inline double avgDelay (double s, double w) { return std::atan2 (s * std::sin (w), (1.0 - s) + s * std::cos (w)) / w; }
    inline double apDelay (double eta, double w)
    {
        const double num = std::atan2 (-std::sin (w), eta + std::cos (w)), den = std::atan2 (-eta * std::sin (w), 1.0 + eta * std::cos (w));
        return -(num - den) / w;
    }

    struct Voice
    {
        // Voice (the base class)
        Type type = tLute; double sr = 48000, vel = 1; std::int64_t t = 0; bool gate = true, done = false;
        double gl = 1, gr = 0, pk = 0; int id = 0, kind = 0, pad = -1; const double* m = nullptr;
        bool hasEnv = false; Env env;
        // the plugin (proto off): a fade-out when the voice is stolen or cut (kill), the pitch bend (a ratio),
        // a DC blocker (reeds)
        bool proto = false, killing = false; double fg = 1, fstep = 0, bend = 1, dcx = 0, dcy = 0, dcR = 0;
        // Lute
        double ring = 0; Str str[2]; Biq b1, b2, b3;
        // the hurdy-gurdy (the prototype's Gurdy), Reed, Flute, Horn, Choir (shared names as in the prototype)
        double f = 0, ph = 0, j = 0, dog = 0;
        Biq f1, f2, f3, lp, bz, fa, fb, fc, br, bb, bc;
        bool pipe = false; double cf = 0, tf = 0, sub = 0, dr = 0; int grace = 0;
        double vph = 0, ce = 1, cd = 0, sc = 0, scc = 0;
        double cph[4] = {}, vp[3] = {}, vr[3] = { 4.6, 5.1, 5.5 }, tl = 0; Formants fm;
        // Bell
        struct Partial { double re, im, c, s, a, d, w; };
        Partial part[10]; int np = 0; double click = 0, pn = 0;
        // Drum
        struct DMode { double w, a0, a, d, ph; };
        struct DNoise { Biq bq; double a0, a, d; };
        DMode modes[5]; int nmodes = 0; DNoise nz[2]; int nnz = 0;
        double drop = 0, de = 1, dc = 0; std::int64_t hitAt[4] = {}; double hitG[4] = {}; int nhits = 0, hi = 0;
        // Shout, Dragon
        double sf[4] = {}, tune = 1, am = 0;

        void base (double rate, double velocity, double pan)
        {
            sr = rate; vel = velocity; t = 0; gate = true; done = false; pk = 0; hasEnv = false; id = 0; kind = 0; pad = -1;
            gl = std::cos ((pan + 1.0) * PI / 4.0); gr = std::sin ((pan + 1.0) * PI / 4.0);
            killing = false; fg = 1; fstep = 0; bend = 1; dcx = dcy = 0; dcR = std::exp (-TAU * 10.0 / sr);
        }
        // L, R are the engine's float block buffers (Float32Array in the prototype)
        void out (float* L, float* R, int i, double y)
        {
            if (killing) { y *= fg; fg -= fstep; if (fg <= 0.0) { fg = 0.0; done = true; } }
            L[i] = (float) ((double) L[i] + y * gl); R[i] = (float) ((double) R[i] + y * gr);
            const double a = y < 0 ? -y : y; pk = a > pk ? a : pk * 0.9997;
        }
        // stop the voice with a short fade (the prototype cut it dead)
        void kill (double seconds)
        {
            if (! killing) { killing = true; fg = 1.0; }
            fstep = 1.0 / std::max (1.0, seconds * sr); gate = false; id = 0;
        }
        bool quiet() const { return (double) t > sr * 0.05 && pk < 1e-4; }

        //------------------------------------------------------------------
        // 0 Lute: double-course Karplus-Strong with pluck position and body resonances
        void mk (Str& st, double fr, double lvl, Rng& rng, float* raw, double room = 1.0)
        {
            const double N = sr / fr; std::int64_t size = 4; while ((double) size < N * room + 4) size <<= 1;   // (room: pitch bend down)
            size = std::min<std::int64_t> (size, st.cap);   // (the slot's buffer is made for 8 Hz, below MIDI note 0)
            std::fill (st.buf, st.buf + size, 0.0f);
            const int n = (int) std::ceil (N); const double s = 0.5 - m[0] * 0.4;
            const int pos = (int) std::max (1.0, jsRound (N * (0.09 + 0.16 * (1.0 - m[0])))); const double a = 0.12 + 0.85 * m[0];
            double l = 0; for (int i = 0; i < n; ++i) { l += a * ((rng.next() * 2.0 - 1.0) - l); raw[i] = (float) l; }
            const double lv = lvl != 0.0 ? lvl : 1.0;   // (lvl || 1): the first course is mk (f, 0), at level 1
            for (int i = 0; i < n; ++i) st.buf[i] = (float) (((double) raw[i] - (i >= pos ? (double) raw[i - pos] : 0.0)) * lv);
            st.mask = size - 1; st.w = n; st.D = N - s; st.s = s; st.prev = 0; st.f = fr; st.g = 1;
        }
        void luteSetG()
        {
            for (auto& st : str)
            {
                const double T = gate ? ring * std::pow (220.0 / st.f, 0.35) : 0.15; st.g = std::pow (10.0, -3.0 / (T * st.f));
                st.gc = std::min (0.99995, st.g / st.hm);   // (the plugin's loop only)
            }
        }
        // The plugin's string loop (proto off) for a course at st.f: the loop delay is exactly sr / f at the note (M whole
        // samples, a Thiran allpass, the averaging filter), and the loop gain makes up for the averaging filter's loss at
        // the note, so the note decays in its design time (ring * (220 / f)^0.35 seconds to -60 dB) at every pitch and
        // rate. Where that loss is more than the decay allows (the top notes), the filter is opened just enough to keep the
        // loop gain under 1 at every frequency.
        void luteLoop (Str& st)
        {
            const double fr = st.f, N = sr / fr, w = std::min (TAU * fr / sr, PI * 0.95);
            const double T = ring * std::pow (220.0 / fr, 0.35), g = std::pow (10.0, -3.0 / (T * fr));
            double s = 0.5 - m[0] * 0.4;
            const double need = std::min (1.0, g / 0.99995), omc = 1.0 - std::cos (w);
            if (omc > 1.0e-12)
            {
                const double Q = (1.0 - need * need) / (2.0 * omc);
                if (Q < 0.25) s = std::min (s, 0.5 * (1.0 - std::sqrt (1.0 - 4.0 * Q)));
            }
            st.s = s;
            st.hm = std::sqrt ((1.0 - s) * (1.0 - s) + s * s + 2.0 * s * (1.0 - s) * std::cos (w));
            const double want = N - avgDelay (s, w);
            int M = (int) std::floor (want - 0.5); M = std::max (1, std::min (M, (int) st.mask - 2));
            const double target = want - (double) M;
            double d = std::max (0.05, target), eta = (1.0 - d) / (1.0 + d);
            for (int it = 0; it < 4; ++it) { d += target - apDelay (eta, w); d = std::max (0.05, d); eta = std::clamp ((1.0 - d) / (1.0 + d), -0.95, 0.95); }
            st.M = M; st.eta = eta;
        }
        void initLute (double rate, double fr, double velocity, const double* mac, Rng& rng, float* raw)
        {
            const double pan = (rng.next() - .5) * .5; base (rate, velocity, pan); type = tLute; m = mac;
            ring = 0.5 + m[3] * 6.0;
            const double room = proto ? 1.0 : 4.0;   // the plugin: room for two octaves of bend down
            mk (str[0], fr, 0, rng, raw, room); mk (str[1], fr * (1.0 + m[2] * 0.007), 0.7, rng, raw, room);
            for (auto& st : str) { st.f0 = st.f; st.apx = st.apy = 0; st.hm = 1; }
            if (! proto) for (auto& st : str) luteLoop (st);
            luteSetG();
            b1.clear(); b2.clear(); b3.clear(); b1.bp (sr, 116, 3); b2.bp (sr, 247, 3); b3.bp (sr, 530, 2.5);
        }
        void renderLute (float* L, float* R, int n)
        {
            const double body = m[1], g = vel * 0.75;
            if (! proto)
            {
                for (int i = 0; i < n; ++i)
                {
                    double y = 0;
                    for (int k = 0; k < 2; ++k)
                    {
                        Str& st = str[k];
                        const double x = st.buf[(st.w - st.M) & st.mask];
                        const double v = st.eta * x + st.apx - st.eta * st.apy; st.apx = x; st.apy = v;
                        st.buf[st.w & st.mask] = (float) (((1.0 - st.s) * v + st.s * st.prev) * st.gc); st.prev = v; st.w++; y += v;
                    }
                    y = y + body * (b1.run (y) * 2.2 + b2.run (y) * 1.6 + b3.run (y) * 1.1);
                    out (L, R, i, y * g); t++;
                }
                if (quiet()) done = true;
                return;
            }
            for (int i = 0; i < n; ++i)
            {
                double y = 0;
                for (int k = 0; k < 2; ++k)
                {
                    Str& st = str[k];
                    const double r = (double) st.w - st.D; const std::int64_t jj = (std::int64_t) std::floor (r); const double fr = r - (double) jj;
                    const double a = st.buf[jj & st.mask], b = st.buf[(jj + 1) & st.mask], v = a + (b - a) * fr;
                    st.buf[st.w & st.mask] = (float) (((1.0 - st.s) * v + st.s * st.prev) * st.g); st.prev = v; st.w++; y += v;
                }
                y = y + body * (b1.run (y) * 2.2 + b2.run (y) * 1.6 + b3.run (y) * 1.1);
                out (L, R, i, y * g); t++;
            }
            if (quiet()) done = true;
        }

        //------------------------------------------------------------------
        // 1 Hurdy-gurdy: rosined-wheel bowed string, body formants, trompette buzz
        void initHurdy (double rate, double fr, double velocity, const double* mac, Rng& rng)
        {
            const double pan = (rng.next() - .5) * .3; base (rate, velocity, pan); type = tHurdy; m = mac; f = fr; ph = rng.next();
            hasEnv = true; env.init (sr, 0.06, 0.3, 0.85, 0.2);
            f1.clear(); f2.clear(); f3.clear(); lp.clear(); bz.clear();
            f1.bp (sr, 480, 2.2); f2.bp (sr, 1150, 2.5); f3.bp (sr, 2700, 3);
            lp.lp (sr, 900 + m[0] * 7000, 0.7); bz.bp (sr, 2300, 3); j = 0; dog = 0;
        }
        void renderHurdy (float* L, float* R, int n, Rng& rng)
        {
            const double dt = f * bend / sr, g = vel * 0.3;
            for (int i = 0; i < n; ++i)
            {
                const double ev = env.next();
                j += 0.003 * ((rng.next() * 2.0 - 1.0) - j);
                ph += dt * (1.0 + j * m[2] * 0.8); if (ph >= 1) ph -= 1;
                double x = 2 * ph - 1 - blep (ph, dt) + (rng.next() * 2.0 - 1.0) * m[2] * 0.15;
                if (m[3] > 0.01)
                {
                    dog += (6 + m[3] * 8) / sr; if (dog >= 1) dog -= 1;
                    const double gt = dog < 0.3 ? 1 : 0.1;
                    x += m[3] * bz.run (std::tanh (x * 8) * gt) * 2.2;
                }
                const double y = lp.run (x) * 0.5 + (f1.run (x) * 1.3 + f2.run (x) * 1.0 + f3.run (x) * 0.6) * (0.3 + m[1]);
                out (L, R, i, y * ev * g); t++;
            }
            if (env.done()) done = true;
        }

        //------------------------------------------------------------------
        // 2 Shawm / 3 Bagpipe chanter: double-reed pulse source, nasal formants
        void initReed (double rate, double fr, double velocity, const double* mac, bool isPipe, Rng& rng)
        {
            const double pan = isPipe ? 0.0 : (rng.next() - .5) * .3; base (rate, velocity, pan); type = tReed; m = mac; pipe = isPipe;
            cf = fr; tf = fr; ph = 0; sub = 0; dr = 0; grace = 0;
            hasEnv = true; env.init (sr, pipe ? 0.012 : 0.035, 0.2, 0.92, pipe ? 0.06 : 0.09);
            const double q = 2 + m[1] * 9;
            fa.clear(); fb.clear(); fc.clear(); lp.clear(); br.clear();
            fa.bp (sr, pipe ? 950 : 1150, q); fb.bp (sr, pipe ? 1900 : 2500, q * 0.7); fc.bp (sr, 3400, 3);
            lp.lp (sr, 1800 + m[0] * 9000, 0.7); br.bp (sr, 2100, 1.2);
        }
        void legato (double fr, double gf) { tf = fr; if (gf != 0.0) { cf = gf; grace = (int) jsRound (sr * (0.012 + 0.035 * m[2])); } }
        void renderReed (float* L, float* R, int n, Rng& rng)
        {
            const double pw = pipe ? 0.42 : 0.3, g = vel * (pipe ? 0.45 : 0.42);
            for (int i = 0; i < n; ++i)
            {
                const double ev = env.next();
                if (grace > 0) { if (--grace == 0) cf = tf; } else cf += (tf - cf) * 0.004;
                double fr = cf * bend;
                if (pipe) { dr += 0.0004 * ((rng.next() * 2.0 - 1.0) - dr); fr *= 1 + dr * m[3] * 0.6; }
                else fr *= 1 + std::sin (TAU * 5.3 * (double) t / sr) * 0.002 * std::min (1.0, (double) t / sr);
                const double dt = fr / sr;
                ph += dt; if (ph >= 1) ph -= 1;
                const double p2 = std::fmod (ph + 1 - pw, 1.0);
                double x = (ph < pw ? 1 : -1) + blep (ph, dt) - blep (p2, dt);
                if (! pipe && m[3] > 0.01) { sub += dt / 2; if (sub >= 1) sub -= 1; x += (sub < 0.5 ? 1 : -1) * m[3] * 0.35; }
                if (! pipe) x += br.run (rng.next() * 2.0 - 1.0) * m[2] * 1.2;
                if (! proto) x -= 2.0 * pw - 1.0;   // the plugin: the pulse's mean (its DC) taken off
                double y = lp.run (x) * 0.35 + fa.run (x) * (1 + m[1] * 1.5) + fb.run (x) * 0.8 + fc.run (x) * 0.45;
                if (! proto) { const double h = y - dcx + dcR * dcy; dcx = y; dcy = h; y = h; }   // and a 10 Hz DC blocker
                out (L, R, i, y * ev * g); t++;
            }
            if (env.done()) done = true;
        }

        //------------------------------------------------------------------
        // 4 Recorder: near-sine with breath noise, onset chiff, delayed vibrato
        void initFlute (double rate, double fr, double velocity, const double* mac, Rng& rng)
        {
            const double pan = (rng.next() - .5) * .4; base (rate, velocity, pan); type = tFlute; m = mac; f = fr; ph = 0; vph = rng.next() * TAU;
            hasEnv = true; env.init (sr, 0.045, 0.15, 0.9, 0.1);
            bb.clear(); bc.clear(); bb.bp (sr, f, 7); bc.bp (sr, std::min (f * 3.2, 9000.0), 1.5); ce = 1; cd = T60 (0.05, sr);
        }
        void renderFlute (float* L, float* R, int n, Rng& rng)
        {
            const double g = vel * 0.75;
            for (int i = 0; i < n; ++i)
            {
                const double ev = env.next(), ts = (double) t / sr;
                double vib = 0; if (ts > 0.25) { vph += TAU * 5.2 / sr; vib = std::sin (vph) * m[3] * 0.009 * std::min (1.0, (ts - 0.25) / 0.4); }
                ph += f * bend * (1 + vib) / sr; if (ph >= 1) ph -= 1;
                const double p = TAU * ph, x = std::sin (p) + m[0] * (0.35 * std::sin (2 * p) + 0.2 * std::sin (3 * p) + 0.08 * std::sin (4 * p));
                const double nzv = rng.next() * 2.0 - 1.0, brv = bb.run (nzv) * m[1] * 1.6 + nzv * m[1] * 0.025, ch = bc.run (nzv) * ce * m[2] * 3;
                ce *= cd;
                out (L, R, i, ((x * 0.5 + brv) * ev + ch) * g); t++;
            }
            if (env.done()) done = true;
        }

        //------------------------------------------------------------------
        // 5 Herald horn: natural trumpet, brightness follows loudness, lip scoop
        void initHorn (double rate, double fr, double velocity, const double* mac, Rng& rng)
        {
            const double pan = (rng.next() - .5) * .3; base (rate, velocity, pan); type = tHorn; m = mac; f = fr; ph = 0; vph = 0;
            hasEnv = true; env.init (sr, 0.07, 0.3, 0.8, 0.12); lp.clear(); sc = 1 - std::pow (2.0, -m[1] * 3 / 12); scc = T60 (0.12, sr); lp.lp (sr, f * 2, 0.9);
        }
        void renderHorn (float* L, float* R, int n, Rng& rng)
        {
            const double g = vel * 0.42;
            for (int i = 0; i < n; ++i)
            {
                const double ev = env.next(), ts = (double) t / sr;
                if ((t & 15) == 0) lp.lp (sr, std::min (16000.0, f * (1.2 + (2 + 11 * m[0]) * ev * ev)), 0.9);
                sc *= scc;
                double vib = 0; if (ts > 0.3) { vph += TAU * 5 / sr; vib = std::sin (vph) * m[3] * 0.007 * std::min (1.0, (ts - 0.3) / 0.5); }
                const double dt = f * bend * (1 - sc) * (1 + vib) / sr;
                ph += dt; if (ph >= 1) ph -= 1;
                const double x = std::tanh ((2 * ph - 1 - blep (ph, dt)) * 1.8) + (rng.next() * 2.0 - 1.0) * m[2] * 0.25 * ev;
                out (L, R, i, lp.run (x) * ev * g); t++;
            }
            if (env.done()) done = true;
        }

        //------------------------------------------------------------------
        // 6 Chant: three glottal sources through a morphing vowel formant bank
        void initChoir (double rate, double fr, double velocity, const double* mac, Rng& rng)
        {
            const double pan = (rng.next() - .5) * .6; base (rate, velocity, pan); type = tChoir; m = mac; f = fr;
            cph[0] = 0; cph[1] = 0.3; cph[2] = 0.6; for (auto& x : vp) x = rng.next() * TAU; tl = 0;
            hasEnv = true; env.init (sr, 0.22, 0.4, 0.9, 0.45); fm.init (sr); fm.set (m[0]);
        }
        void renderChoir (float* L, float* R, int n, Rng& rng)
        {
            const double g = vel * 1.25, sp = m[1] * 0.012;
            for (int i = 0; i < n; ++i)
            {
                if ((t & 63) == 0) fm.set (m[0]);
                const double ev = env.next(); double s = 0;
                for (int k = 0; k < 3; ++k)
                {
                    vp[k] += TAU * vr[k] / sr;
                    const double dt = f * bend * (1 + (k - 1) * sp + std::sin (vp[k]) * m[3] * 0.012) / sr;
                    double p = cph[k] + dt; if (p >= 1) p -= 1; cph[k] = p;
                    s += 2 * p - 1 - blep (p, dt);
                }
                tl += 0.35 * (s - tl);
                const double x = tl + (rng.next() * 2.0 - 1.0) * m[2] * 0.6;
                out (L, R, i, fm.run (x) * ev * g); t++;
            }
            if (env.done()) done = true;
        }

        //------------------------------------------------------------------
        // 7 Bells: additive inharmonic partials
        void initBell (double rate, double fr, double velocity, const double* mac, Rng& rng)
        {
            const double pan = (rng.next() - .5) * .6; base (rate, velocity, pan); type = tBell; m = mac; np = 0;
            for (int i = 0; i < 10; ++i)
            {
                const double hz = fr * std::pow (BR[i], 1 + 0.05 * m[2]); if (hz > sr * 0.45) continue;
                const double a = BA[i] * (i == 0 ? m[1] * 1.6 : 1) * (i >= 4 ? 0.25 + m[0] * 1.2 : 1);
                const double T = (0.6 + m[3] * 7) * BT[i] * std::pow (440 / fr, 0.4), w = TAU * hz / sr;
                part[np++] = { 1, 0, std::cos (w), std::sin (w), a, T60 (T, sr), w };
            }
            click = 0.2 + m[0] * 0.5; cd = T60 (0.006, sr); pn = 0;
        }
        void renderBell (float* L, float* R, int n, Rng& rng)
        {
            const double g = vel * 0.22;
            for (int i = 0; i < n; ++i)
            {
                double y = 0;
                for (int k = 0; k < np; ++k) { auto& q = part[k]; const double r = q.re * q.c - q.im * q.s; q.im = q.re * q.s + q.im * q.c; q.re = r; y += q.im * q.a; q.a *= q.d; }
                const double nzv = rng.next() * 2.0 - 1.0; y += (nzv - pn) * click; pn = nzv; click *= cd;
                out (L, R, i, y * g); t++;
            }
            if (quiet()) done = true;
        }

        //------------------------------------------------------------------
        // percussion: modal drum
        void initDrum (double rate, const KitSpec& spec, double velocity, double tn, double dec)
        {
            base (rate, velocity, 0.0); type = tDrum;
            nmodes = spec.nm; for (int i = 0; i < nmodes; ++i) modes[i] = { TAU * spec.m[i].f * tn / sr, spec.m[i].a * vel, 0, T60 (spec.m[i].t * dec, sr), 0 };
            nnz = spec.nn; for (int i = 0; i < nnz; ++i) { nz[i].bq.clear(); nz[i].bq.bp (sr, spec.n[i].f * tn, spec.n[i].q); nz[i].a0 = spec.n[i].a * vel; nz[i].a = 0; nz[i].d = T60 (spec.n[i].t * dec, sr); }
            drop = spec.drop - 1; de = 1; dc = T60 (spec.dt, sr);
            if (spec.nh == 0) { nhits = 1; hitAt[0] = 0; hitG[0] = 1; }
            else { nhits = spec.nh; for (int i = 0; i < nhits; ++i) { hitAt[i] = (std::int64_t) jsRound (spec.hits[i].s * sr); hitG[i] = spec.hits[i].g; } }
            hi = 0;
        }
        void renderDrum (float* L, float* R, int n, Rng& rng)
        {
            for (int i = 0; i < n; ++i)
            {
                if (hi < nhits && t == hitAt[hi])
                {
                    const double g = hitG[hi++]; for (int k = 0; k < nmodes; ++k) modes[k].a = modes[k].a0 * g; for (int k = 0; k < nnz; ++k) nz[k].a = nz[k].a0 * g; de = 1;
                }
                const double r = 1 + drop * de; de *= dc;
                double y = 0; for (int k = 0; k < nmodes; ++k) { auto& md = modes[k]; md.ph += md.w * r; y += std::sin (md.ph) * md.a; md.a *= md.d; }
                const double w = rng.next() * 2.0 - 1.0; for (int k = 0; k < nnz; ++k) { y += nz[k].bq.run (w) * nz[k].a; nz[k].a *= nz[k].d; }
                out (L, R, i, y * 0.6); t++;
            }
            if (hi >= nhits && quiet()) done = true;
        }

        // Huzzah: a formant crowd shout
        void initShout (double rate, double velocity, double tn, Rng& rng)
        {
            base (rate, velocity, 0.0); type = tShout;
            for (auto& x : sf) x = 190 * tn * (1 + (rng.next() * 2.0 - 1.0) * 0.07);
            cph[0] = 0; cph[1] = .2; cph[2] = .5; cph[3] = .7;
            fm.init (sr); fm.set (0.5); hasEnv = true; env.init (sr, 0.02, 0.32, 0, 0.1); tl = 0;
        }
        void renderShout (float* L, float* R, int n, Rng& rng)
        {
            for (int i = 0; i < n; ++i)
            {
                const double ev = env.next(), ts = (double) t / sr, sag = 1 - 0.22 * std::min (1.0, ts / 0.4);
                if ((t & 63) == 0) fm.set (0.5 - 0.22 * std::min (1.0, ts / 0.35));
                double s = 0; for (int k = 0; k < 4; ++k) { const double dt = sf[k] * sag / sr; double p = cph[k] + dt; if (p >= 1) p -= 1; cph[k] = p; s += 2 * p - 1 - blep (p, dt); }
                tl += 0.4 * (s - tl);
                out (L, R, i, fm.run (tl + (rng.next() * 2.0 - 1.0) * 0.8) * ev * vel * 1.1); t++;
            }
            if (env.done() || (double) t > sr * 1.2) done = true;
        }

        // Dragon: a growl through a giant vowel tract
        void initDragon (double rate, double velocity, double tn)
        {
            base (rate, velocity, 0.0); type = tDragon; tune = tn; ph = 0; am = 0; j = 0;
            fm.init (sr, 0.55); fm.set (0.22); lp.clear(); lp.lp (sr, 1400, 0.8);
        }
        void renderDragon (float* L, float* R, int n, Rng& rng)
        {
            const double dur = 1.9;
            for (int i = 0; i < n; ++i)
            {
                const double ts = (double) t / sr, ev = ts < 0.22 ? ts / 0.22 : ts < 0.8 ? 1 : std::max (0.0, 1 - (ts - 0.8) / (dur - 0.8));
                if ((t & 31) == 0) lp.lp (sr, 250 + 1300 * std::max (0.0, 1 - ts / 1.4), 0.8);
                j += 0.02 * ((rng.next() * 2.0 - 1.0) - j);
                const double fr = 52 * tune * (1 + j * 1.5) * (ts < 0.25 ? 0.85 + 0.6 * ts : 1);
                const double dt = fr / sr; ph += dt; if (ph >= 1) ph -= 1;
                am += TAU * 27 / sr;
                const double rough = 0.6 + 0.4 * std::sin (am + j * 6);
                const double nzv = rng.next() * 2.0 - 1.0, src = (2 * ph - 1) * 0.8 + nzv * 0.5;
                const double y = fm.run (src) * rough * 1.6 + lp.run (nzv) * 0.35;
                out (L, R, i, std::tanh (y * 1.5) * ev * vel * 0.7); t++;
            }
            if ((double) t > sr * dur) done = true;
        }

        //------------------------------------------------------------------
        void off (double bellDamp = 0.0)
        {
            switch (type)
            {
                case tLute:  gate = false; luteSetG(); break;
                case tBell:
                    gate = false;
                    // the plugin's Bells damping: on note-off every partial dies up to 31 times faster (0: the prototype's ring)
                    if (! proto && bellDamp > 0.0) for (int k = 0; k < np; ++k) part[k].d = std::pow (part[k].d, 1.0 + 30.0 * bellDamp);
                    break;
                case tDrum: case tShout: case tDragon: break;   // one-shots: off() does nothing (gate stays true)
                default:     gate = false; if (hasEnv) env.off(); break;
            }
        }
        // pitch bend (a frequency ratio; melodic voices only). The oscillators read `bend` every sample; the lute's loop
        // and the bells' partials are retuned here.
        void setBend (double b)
        {
            if (b == bend) return;
            bend = b;
            if (type == tLute) { for (auto& st : str) { st.f = st.f0 * b; luteLoop (st); } luteSetG(); }
            else if (type == tBell) for (int k = 0; k < np; ++k) { const double w = std::min (PI * 0.98, part[k].w * b); part[k].c = std::cos (w); part[k].s = std::sin (w); }
        }
        void render (float* L, float* R, int n, Rng& rng)
        {
            switch (type)
            {
                case tLute:   renderLute (L, R, n); break;
                case tHurdy:  renderHurdy (L, R, n, rng); break;
                case tReed:   renderReed (L, R, n, rng); break;
                case tFlute:  renderFlute (L, R, n, rng); break;
                case tHorn:   renderHorn (L, R, n, rng); break;
                case tChoir:  renderChoir (L, R, n, rng); break;
                case tBell:   renderBell (L, R, n, rng); break;
                case tDrum:   renderDrum (L, R, n, rng); break;
                case tShout:  renderShout (L, R, n, rng); break;
                case tDragon: renderDragon (L, R, n, rng); break;
            }
        }
    };

    //==========================================================================
    // Bourdon: open-fifth drone strings
    struct Drone
    {
        double sr = 48000, a = 0, ph[3] = { 0, 0.33, 0.66 }, f[3] = { 73, 110, 146 }, tf[3] = { 73, 110, 146 }, j = 0; Biq lp[2], bp;
        void init (double rate)
        {
            sr = rate; a = 0; ph[0] = 0; ph[1] = 0.33; ph[2] = 0.66; f[0] = tf[0] = 73; f[1] = tf[1] = 110; f[2] = tf[2] = 146; j = 0;
            lp[0].clear(); lp[1].clear(); bp.clear(); lp[0].lp (sr, 1600, .7); lp[1].lp (sr, 1600, .7); bp.bp (sr, 520, 2);
        }
        void tune (double midi) { tf[0] = mtof (midi - 12); tf[1] = mtof (midi - 5); tf[2] = mtof (midi); }
        void render (float* L, float* R, int n, bool on, double lvl, Rng& rng)
        {
            const double tgt = on ? lvl : 0; if (! on && a < 1e-5) { a = 0; return; }
            for (int i = 0; i < n; ++i)
            {
                a += (tgt - a) * 0.00025; j += 0.002 * ((rng.next() * 2.0 - 1.0) - j);
                double l = 0, r = 0;
                for (int k = 0; k < 3; ++k)
                {
                    f[k] += (tf[k] - f[k]) * 0.001;
                    const double dt = f[k] * (1 + j * 0.15) / sr; double p = ph[k] + dt; if (p >= 1) p -= 1; ph[k] = p;
                    const double s = (2 * p - 1 - blep (p, dt)) * (k == 2 ? 0.35 : 1);
                    if (k == 0) l += s; else if (k == 1) r += s; else { l += s * .5; r += s * .5; }
                }
                const double b = bp.run (l + r) * 0.6;
                L[i] = (float) ((double) L[i] + (lp[0].run (l) + b) * a * 0.22); R[i] = (float) ((double) R[i] + (lp[1].run (r) + b) * a * 0.22);
            }
        }
    };

    //==========================================================================
    // effects
    struct Comb
    {
        std::vector<float> b; size_t i = 0; double s = 0;
        void init (int n) { b.assign ((size_t) std::max (1, n), 0.0f); i = 0; s = 0; }
        double run (double x, double fb, double d) { const double y = b[i]; s = y * (1 - d) + s * d; b[i] = (float) (x + s * fb); if (++i >= b.size()) i = 0; return y; }
        void zero() { std::fill (b.begin(), b.end(), 0.0f); s = 0; }
    };
    struct AP
    {
        std::vector<float> b; size_t i = 0;
        void init (int n) { b.assign ((size_t) std::max (1, n), 0.0f); i = 0; }
        double run (double x) { const double bb = b[i], y = bb - x; b[i] = (float) (x + bb * 0.5); if (++i >= b.size()) i = 0; return y; }
        void zero() { std::fill (b.begin(), b.end(), 0.0f); }
    };

    // Crypt: the comb and allpass reverb
    struct Crypt
    {
        Comb cl[8], cr[8]; AP al[4], ar[4]; double l = 0, r = 0;
        void init (double sr)
        {
            const double k = sr / 44100; const int C[8] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 }, A[4] = { 556, 441, 341, 225 };
            for (int i = 0; i < 8; ++i) { cl[i].init ((int) jsRound (C[i] * k)); cr[i].init ((int) jsRound ((C[i] + 23) * k)); }
            for (int i = 0; i < 4; ++i) { al[i].init ((int) jsRound (A[i] * k)); ar[i].init ((int) jsRound ((A[i] + 23) * k)); }
            l = r = 0;
        }
        void run (double xl, double xr, double fb, double d)
        {
            const double x = (xl + xr) * 0.015; double L = 0, R = 0;
            for (int i = 0; i < 8; ++i) { L += cl[i].run (x, fb, d); R += cr[i].run (x, fb, d); }
            for (int i = 0; i < 4; ++i) { L = al[i].run (L); R = ar[i].run (R); }
            l = L * 3; r = R * 3;
        }
        void zero() { for (auto& c : cl) c.zero(); for (auto& c : cr) c.zero(); for (auto& a : al) a.zero(); for (auto& a : ar) a.zero(); l = r = 0; }
    };

    // Well: the ping-pong dotted-eighth echo with darkening repeats
    struct Well
    {
        double sr = 48000; std::int64_t n = 1; std::vector<float> bl, br; std::int64_t w = 0; double lo = 0, fl = 0, fr = 0, l = 0, r = 0;
        void init (double rate)
        {
            sr = rate; n = (std::int64_t) 1 << (int) std::ceil (std::log2 (sr * 3)); bl.assign ((size_t) n, 0.0f); br.assign ((size_t) n, 0.0f);
            w = 0; lo = fl = fr = l = r = 0;
        }
        double rd (const std::vector<float>& b, double D) const
        {
            const double p = (double) w - D; const std::int64_t i = (std::int64_t) std::floor (p); const double f = p - (double) i; const std::int64_t m = n - 1;
            const double a = b[(size_t) (i & m)]; return a + ((double) b[(size_t) ((i + 1) & m)] - a) * f;
        }
        void run (double xl, double xr, double D, double fb)
        {
            lo += TAU * 0.35 / sr; const double d = std::min ((double) (n - 4), D * (1 + 0.002 * std::sin (lo)));
            const double yl = rd (bl, d), yr = rd (br, d);
            fl += 0.35 * (yl - fl); fr += 0.35 * (yr - fr);
            const std::int64_t m = n - 1; bl[(size_t) (w & m)] = (float) ((xl + xr) * 0.5 + fr * fb); br[(size_t) (w & m)] = (float) (fl * fb); w++;
            l = yl; r = yr;
        }
        void zero() { std::fill (bl.begin(), bl.end(), 0.0f); std::fill (br.begin(), br.end(), 0.0f); fl = fr = l = r = 0; }
    };

    // Consort: the three-voice ensemble on the melodic parts
    struct Consort
    {
        double sr = 48000; std::int64_t n = 4096; std::vector<float> b; std::int64_t w = 0; double p[3] = { 0, 2, 4 }, l = 0, r = 0;
        void init (double rate)
        {
            sr = rate; n = 4096; while ((double) n < sr * 0.03) n <<= 1;   // (port: the prototype's 4096 is too short above 96 kHz)
            b.assign ((size_t) n, 0.0f); w = 0; p[0] = 0; p[1] = 2; p[2] = 4; l = r = 0;
        }
        void run (double x)
        {
            const std::int64_t m = n - 1; b[(size_t) (w & m)] = (float) x; double t[3];
            constexpr double rates[3] = { 0.53, 0.79, 1.13 };
            for (int k = 0; k < 3; ++k)
            {
                p[k] += TAU * rates[k] / sr;
                const double D = sr * (0.014 + k * 0.004 + 0.0022 * std::sin (p[k])), q = (double) w - D; const std::int64_t i = (std::int64_t) std::floor (q); const double f = q - (double) i;
                const double a = b[(size_t) (i & m)];
                t[k] = a + ((double) b[(size_t) ((i + 1) & m)] - a) * f;
            }
            w++; l = (t[0] + t[1]) * 0.5; r = (t[1] + t[2]) * 0.5;
        }
        void zero() { std::fill (b.begin(), b.end(), 0.0f); l = r = 0; }
    };


    //==========================================================================
    // the engine
    struct Params
    {
        double bpm = 120, swing = 0, rv = 0.3, size = 0.6, ec = 0.15, fb = 0.35, cons = 0.25, drive = 0.15,
               kpitch = 0.5, kdec = 0.5, klvl = 0.8, vol = 0.8, drone = 0, dlvl = 0.5;
    };

    // A step's extras (0.5.0), one byte: bits 0-1 the chance (0: always, 1: 75 %, 2: 50 %, 3: 25 %), bits 2-3 the repeats
    // minus one (a step plays 1 to 4 times, evenly through its length), bits 4-5 the melody's octave (0: as written, 1: up,
    // 2: down; drums ignore it).
    namespace sx
    {
        inline int chance (std::uint8_t x)  { return x & 3; }
        inline int repeats (std::uint8_t x) { return ((x >> 2) & 3) + 1; }
        inline int octave (std::uint8_t x)  { const int o = (x >> 4) & 3; return o == 1 ? 1 : o == 2 ? -1 : 0; }
        inline double chanceOf (std::uint8_t x) { static const double c[4] = { 1.0, 0.75, 0.5, 0.25 }; return c[x & 3]; }
        inline std::uint8_t make (int chance, int repeats, int octave)
        {
            const int o = octave > 0 ? 1 : octave < 0 ? 2 : 0;
            return (std::uint8_t) ((std::clamp (chance, 0, 3)) | ((std::clamp (repeats, 1, 4) - 1) << 2) | (o << 4));
        }
    }

    struct Pattern
    {
        std::uint8_t drums[kKit][kMaxSteps] {};   // 0 off, 1 on, 2 on and accented
        std::int8_t mel[kMaxSteps] {};            // 0 rest, 1..10 a degree, -1 hold
        std::uint8_t macc[kMaxSteps] {};          // 1: the melody step is accented
        std::uint8_t dx[kKit][kMaxSteps] {};      // 0.5.0: each drum step's extras (sx)
        std::uint8_t mx[kMaxSteps] {};            // 0.5.0: each melody step's extras (sx)
        std::uint8_t len = kSteps, rate = 1;      // 0.5.0: 1 to 64 steps; the step, 0 to 3 (stepsPerBeat)
        int length() const { return std::clamp ((int) len, 1, kMaxSteps); }
        int stepRate() const { return std::clamp ((int) rate, 0, kRates - 1); }
    };

    // The four patterns (A to D), the chain and the pattern playing.
    struct Bank
    {
        Pattern p[kPats];
        std::int8_t chain[kChain] { 0, 1, 2, 3, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };   // -1: an empty slot
        bool chainOn = false;
        int cur = 0;
        int chainLen() const { int n = 0; for (auto c : chain) n += c >= 0 ? 1 : 0; return n; }
        int chainAt (int k) const { for (auto c : chain) if (c >= 0 && k-- == 0) return c; return 0; }
    };

    // An offline render's stems (Engine::stems): the mix, then drums, melody (with the Consort), drone and the effect
    // returns (Crypt and Well), each through Drive and Volume on its own.
    enum Stem { stMix, stDrums, stMelody, stDrone, stFx, kStems };
    struct StemOut { double* L[kStems] {}; double* R[kStems] {}; };

    constexpr double kDefaultMacros[kInst][4] = { { .5, .6, .5, .5 }, { .5, .5, .3, .3 }, { .6, .5, .3, .2 }, { .6, .5, .5, .3 },
                                                  { .4, .4, .5, .5 }, { .6, .5, .3, .3 }, { .4, .5, .2, .4 }, { .5, .5, .3, .5 } };

    class Engine
    {
    public:
        static constexpr int kSeqId = 1;   // the sequencer's note id ("seq" in the prototype)

        bool proto = false;   // true: the prototype's behaviour exactly (tests/reference_render.cpp only)
        double sr = 48000;
        Rng rng;
        double macros[kInst][4] {};
        int inst = 0, root = 2, mode = 0, oct = 0;
        Params p;
        Bank bk;
        int queued = -1, chainPos = -1;   // a pattern waiting for the next bar; the chain's place
        bool playing = false; int step = -1; double ctr = 0;
        int lastStep = -1;   // the step most recently played (for the window)
        // 0.5.0: the repeats of the step playing, and where the host's steps stand in the pattern
        struct Rep { double at; int pad; double vel; int midi; };
        static constexpr int kMaxRep = kKit * 3 + 3;
        Rep rep[kMaxRep] {}; int nRep = 0;
        long long lastAbs = 0, patStart = 0; bool hasAbs = false;
        double bellDamp = 0.0, bendTarget = 1.0;   // Bells damping 0..1; pitch bend as a frequency ratio
        StemOut* stems = nullptr;                    // offline renders only

        Pattern& pat() { return bk.p[bk.cur]; }
        const Pattern& pat() const { return bk.p[bk.cur]; }

        void prepare (double rate)
        {
            sr = rate > 0 ? rate : 48000;
            // lute courses: room for the lowest note (8 Hz, below MIDI note 0), and one scratch line for the pluck
            strCap = 4; while ((double) strCap < sr / 8.0 + 4) strCap <<= 1;
            strMem.assign ((size_t) (strCap * 2 * kSlots), 0.0f);
            raw.assign ((size_t) strCap, 0.0f);
            for (int v = 0; v < kSlots; ++v)
                for (int k = 0; k < 2; ++k) { slot[v].str[k].buf = strMem.data() + (size_t) ((v * 2 + k) * strCap); slot[v].str[k].cap = (int) strCap; }
            rn = (std::int64_t) 1 << (int) std::ceil (std::log2 (sr * 8));
            rl.assign ((size_t) rn, 0.0f); rr.assign ((size_t) rn, 0.0f);
            crypt.init (sr); well.init (sr); cons.init (sr);
            aGain = 1.0 - std::exp (-1.0 / (0.010 * sr)); aSlow = 1.0 - std::exp (-1.0 / (0.050 * sr)); aEcho = 1.0 - std::exp (-1.0 / (0.120 * sr));
            xStep = 1.0 / (0.005 * sr); aBend = 1.0 - std::exp (-(double) B / (0.004 * sr));
            reset();
        }

        // everything back to the prototype's constructor state (the voices, effects, tape and punch-ins; not the settings)
        void reset()
        {
            nv = 0; playing = false; step = -1; ctr = 0; lastStep = -1; queued = -1; chainPos = -1;
            drone.init (sr); drone.tune (proto ? base() : 48 + root);   // the plugin: the drone's one rule, 48 + root (see setScale)
            crypt.init (sr); well.init (sr); cons.init (sr);
            std::fill (rl.begin(), rl.end(), 0.0f); std::fill (rr.begin(), rr.end(), 0.0f); rw = 0;
            std::memset (pk, 0, sizeof (pk)); st = -1; stS = 0; stL = 1; stP = 0; ts = 0; tsR = 1; tsOn = false;
            lpC = 20000; hpC = 15; for (auto& f : flp) f.clear(); for (auto& f : fhp) f.clear(); cr[0] = cr[1] = 0; crc = 0;
            stX = tsX = crX = lpX = hpX = 0; smInit = false; muteState = 0; muteG = 1; bendNow = bendTarget;
            for (auto& stem : dcOut) for (auto& d : stem) d = DcOut {};
        }

        void defaults()
        {
            std::memcpy (macros, kDefaultMacros, sizeof (macros));
            inst = 0; root = 2; mode = 0; oct = 0; p = Params(); bk = Bank();
        }

        Engine() { defaults(); }

        int base() const { return 48 + root + 12 * oct; }
        int deg2midi (int d) const
        {
            const int i = d - 1, o = (int) std::floor (i / 7.0), k = ((i % 7) + 7) % 7;
            return base() + 12 * o + MODES[mode][k];
        }
        double stepLen() const { return sr * 60 / p.bpm / 4; }   // a sixteenth (the punch-in repeats, the Well)
        // the playing pattern's step (0.5.0; the prototype's is always a sixteenth)
        double patStepLen() const { return proto ? stepLen() : sr * 60 / p.bpm / stepsPerBeat (pat().stepRate()); }
        int patLen() const { return proto ? kSteps : pat().length(); }

        // ("scale" message)
        void setScale (int r, int m, int o) { root = r; mode = std::clamp (m, 0, kModes - 1); oct = o; drone.tune (48 + root); }
        void setPlaying (bool on)
        {
            if (on && ! playing) { playing = true; step = -1; ctr = 0; chainPos = -1; }
            else if (! on) { playing = false; noteOff (kSeqId); lastStep = -1; nRep = 0; }
        }
        // panic: the prototype drops every voice at once; the plugin fades them out over 3 ms
        void panic()
        {
            if (proto) { nv = 0; return; }
            for (int k = 0; k < nv; ++k) slot[ord[k]].kill (0.003);
        }
        // All Sound Off (MIDI CC 120, the plugin only): every voice fades out over 3 ms, the output over 5 ms, and the
        // effect tails are cleared while it is silent
        void soundOff()
        {
            if (proto) { nv = 0; return; }
            for (int k = 0; k < nv; ++k) slot[ord[k]].kill (0.003);
            muteState = 1;
        }

        void noteOn (int id, int midi, double vel, int in = -1)
        {
            if (in < 0) in = inst;
            const double f = mtof (midi); const double* m = macros[in];
            if (in == 3)
                for (int k = 0; k < nv; ++k)
                {
                    Voice& v = slot[ord[k]];
                    if (v.type == tReed && v.pipe && v.gate) { v.legato (f, mtof (midi + 2)); v.id = id; return; }
                }
            const int s = freeSlot(); Voice& v = slot[s];
            v.proto = proto;
            switch (in)
            {
                case 0: v.initLute (sr, f, vel, m, rng, raw.data()); break;
                case 1: v.initHurdy (sr, f, vel, m, rng); break;
                case 2: v.initReed (sr, f, vel, m, false, rng); break;
                case 3: v.initReed (sr, f, vel, m, true, rng); v.legato (f, mtof (midi + 2)); break;
                case 4: v.initFlute (sr, f, vel, m, rng); break;
                case 5: v.initHorn (sr, f, vel, m, rng); break;
                case 6: v.initChoir (sr, f, vel, m, rng); break;
                default: v.initBell (sr, f, vel, m, rng); break;
            }
            v.id = id; v.kind = 0; add (s);
            if (! proto) v.setBend (bendNow);
        }
        void noteOff (int id)
        {
            if (id == 0) return;
            for (int k = 0; k < nv; ++k) { Voice& v = slot[ord[k]]; if (v.id == id && v.gate) { v.off (bellDamp); v.id = 0; } }
        }
        void releaseAll() { for (int k = 0; k < nv; ++k) { Voice& v = slot[ord[k]]; if (v.gate && v.kind == 0) { v.off (bellDamp); v.id = 0; } } }

        void drum (int pad, double vel)
        {
            if (pad < 0 || pad >= kKit) return;
            const KitSpec& s = KIT[pad]; const double tune = std::pow (2.0, (p.kpitch - 0.5) * 14 / 12), dec = 0.4 + p.kdec * 1.2;
            for (int k = 0; k < nv; ++k)
            {
                Voice& v = slot[ord[k]];
                if (v.pad == pad && (double) v.t > sr * 0.03 && (pad == 10 || pad == 11) && ! v.killing) { if (proto) v.done = true; else v.kill (0.003); }
            }
            const int sl = freeSlot(); Voice& v = slot[sl];
            v.proto = proto;
            if (s.special == 1) v.initShout (sr, vel, tune, rng);
            else if (s.special == 2) v.initDragon (sr, vel, tune);
            else v.initDrum (sr, s, vel, tune, dec);
            v.kind = 1; v.pad = pad; add (sl);
        }

        void punch (int i, bool on)
        {
            if (i < 0 || i >= kPunch) return;
            pk[i] = on ? 1 : 0;
            if (i <= 2)
            {
                if (on) { const double mul[3] = { 2, 1, 0.5 }; stL = (std::int64_t) std::max (64.0, jsRound (stepLen() * mul[i])); stS = (rw - stL + rn) % rn; stP = 0; st = i; }
                else if (st == i) st = -1;
            }
            // tape stop: the prototype starts at the slot about to be written (audio from 8 s ago); the plugin at the newest sample
            if (i == 5) { if (on) { tsOn = true; ts = proto ? (double) rw : (double) rw - 1.0; tsR = 1; } else tsOn = false; }
            if (i == 7 && on && ! proto) crc = 5;   // the crush holds a fresh sample at once
        }
        bool punchOn (int i) const { return i >= 0 && i < kPunch && pk[i] != 0; }

        // A step of the pattern. At the bar (step 0) the plugin switches to a waiting pattern, or follows the chain:
        // `bar` is the host's bar number when the host clock gives it (the chain then follows the song position), -1
        // in free run (the chain moves on one pattern a bar).
        void doStep (int s, long long bar = -1)
        {
            if (proto)
            {
                const Pattern& pt = bk.p[bk.cur];
                for (int pd = 0; pd < kKit; ++pd) if (pt.drums[pd][s]) drum (pd, (s % 4 == 0 ? 0.95 : 0.8) * (pt.drums[pd][s] == 2 ? kAccent : 1.0));
                const int v = pt.mel[s];
                if (v != -1) { if (! (v > 0 && inst == 3)) noteOff (kSeqId); if (v > 0) noteOn (kSeqId, deg2midi (v), 0.85 * (pt.macc[s] ? kAccent : 1.0)); }
                lastStep = s;
                return;
            }
            if (s == 0)
            {
                if (queued >= 0) { bk.cur = queued; queued = -1; }
                else if (bk.chainOn)
                {
                    const int len = bk.chainLen();
                    if (len > 0)
                    {
                        chainPos = bar >= 0 ? (int) (((bar % len) + len) % len) : (chainPos + 1) % len;
                        bk.cur = bk.chainAt (chainPos);
                    }
                }
            }
            playStep (s);
        }

        // One step of the playing pattern (0.5.0): its chance, its repeats spread through the step, the melody's octave.
        // The chance draws from the engine's random numbers only for a step that has one, so a pattern without chances
        // plays exactly as before.
        void playStep (int s)
        {
            const Pattern& pt = bk.p[bk.cur];
            s = std::clamp (s, 0, kMaxSteps - 1);
            nRep = 0;
            const double sl = patStepLen();
            const double beatVel = (s % std::max (1, stepsPerBeat (pt.stepRate())) == 0 ? 0.95 : 0.8);
            for (int pd = 0; pd < kKit; ++pd)
            {
                if (! pt.drums[pd][s]) continue;
                const std::uint8_t x = pt.dx[pd][s];
                if (sx::chance (x) != 0 && rng.next() >= sx::chanceOf (x)) continue;
                const double vel = beatVel * (pt.drums[pd][s] == 2 ? kAccent : 1.0);
                drum (pd, vel);
                const int r = sx::repeats (x);
                for (int k = 1; k < r && nRep < kMaxRep; ++k) rep[nRep++] = { sl * k / r, pd, vel * (0.82 + 0.06 * k), -1 };
            }
            const int v = pt.mel[s];
            if (v != -1)
            {
                const std::uint8_t x = pt.mx[s];
                const bool skip = v > 0 && sx::chance (x) != 0 && rng.next() >= sx::chanceOf (x);
                if (! skip)
                {
                    if (! (v > 0 && inst == 3)) noteOff (kSeqId);
                    if (v > 0)
                    {
                        const int midi = deg2midi (v) + 12 * sx::octave (x);
                        const double vel = 0.85 * (pt.macc[s] ? kAccent : 1.0);
                        noteOn (kSeqId, midi, vel);
                        const int r = sx::repeats (x);
                        for (int k = 1; k < r && nRep < kMaxRep; ++k) rep[nRep++] = { sl * k / r, -1, vel * 0.9, midi };
                    }
                }
            }
            lastStep = s;
        }

        // A step from the host's clock (0.5.0): `abs` counts the pattern's steps from the song's start. Steps one after
        // another walk through the pattern and on to the next at its end (the chain moves one slot); a jump (a start, a
        // loop, a locate) places every pattern as if they all had the playing one's length, so a loop plays the right
        // pattern at the right step.
        void hostStep (long long abs)
        {
            if (proto) { doStep ((int) (((abs % kSteps) + kSteps) % kSteps), floorDiv (abs, kSteps)); return; }
            const bool next = hasAbs && abs == lastAbs + 1;
            lastAbs = abs; hasAbs = true;
            if (next)
            {
                const int pos = (int) (abs - patStart);
                if (pos >= patLen() || pos < 0) { patStart = abs; doStep (0, -1); }
                else playStep (pos);
                return;
            }
            // a jump
            nRep = 0;
            int len = patLen();
            long long cyc = floorDiv (abs, len);
            if (queued >= 0) { bk.cur = queued; queued = -1; len = patLen(); cyc = floorDiv (abs, len); }
            else if (bk.chainOn && bk.chainLen() > 0)
            {
                const int cl = bk.chainLen();
                chainPos = (int) (((cyc % cl) + cl) % cl);
                bk.cur = bk.chainAt (chainPos);
                len = patLen(); cyc = floorDiv (abs, len);
            }
            const int pos = (int) (abs - cyc * len);
            patStart = abs - pos;
            playStep (pos);
        }
        // the host's grid changed under a new pattern's step (its rate): the step just played is its first
        void rebaseHost (long long abs) { lastAbs = abs; patStart = abs; hasAbs = true; }
        void forgetHost() { hasAbs = false; nRep = 0; }
        static long long floorDiv (long long a, long long b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

        // Steps from outside (the host's clock): the plugin fires them itself and leaves `playing` off.
        void externalStep (int s, long long bar = -1) { doStep (((s % kSteps) + kSteps) % kSteps, bar); }

        // samples until the next repeat of a step (0.5.0), or a large number if none waits
        double nextRepIn() const { double m = 1.0e30; for (int k = 0; k < nRep; ++k) m = std::min (m, rep[k].at); return m; }

        // Render n (<= B) samples at L + off, R + off.
        void block (double* L, double* R, int off, int n)
        {
            if (playing)
            {
                ctr -= n;
                while (ctr <= 0) { step = (step + 1) % patLen(); doStep (step); const double sw = p.swing * 0.6; ctr += patStepLen() * (step % 2 == 0 ? 1 + sw : 1 - sw); }
            }
            if (proto) { blockProto (L, R, off, n); return; }
            // the repeats of a step (0.5.0): the block is cut where one falls due, so it lands on its sample
            for (int done = 0; done < n;)
            {
                for (int k = 0; k < nRep;)
                {
                    if (rep[k].at <= 0.0)
                    {
                        const Rep r = rep[k]; rep[k] = rep[--nRep];
                        if (r.pad >= 0) drum (r.pad, r.vel);
                        else { if (inst != 3) noteOff (kSeqId); noteOn (kSeqId, r.midi, r.vel); }
                    }
                    else ++k;
                }
                int m = n - done;
                const double nr = nextRepIn();
                if (nr < (double) m) m = std::clamp ((int) std::ceil (nr - 1.0e-9), 1, m);
                for (int k = 0; k < nRep; ++k) rep[k].at -= m;
                blockPlugin (L, R, off + done, m);
                done += m;
            }
        }

        // voices that sound (the plugin does not count voices fading out after a steal)
        int voiceCount() const
        {
            if (proto) return nv;
            int c = 0; for (int k = 0; k < nv; ++k) c += slot[ord[k]].killing ? 0 : 1;
            return c;
        }
        double tapeStopRate() const { return tsOn ? tsR : 1.0; }
        double bendNowRatio() const { return bendNow; }
        double droneTune (int k) const { return drone.tf[std::clamp (k, 0, 2)]; }   // a drone string's target frequency (tests)

    private:
        Voice slot[kSlots];
        int ord[kSlots] {}; int nv = 0;   // the playing voices, in the prototype's array order
        std::int64_t strCap = 4; std::vector<float> strMem, raw;
        float mL[B] {}, mR[B] {}, dL[B] {}, dR[B] {}, nL[B] {}, nR[B] {};
        Drone drone; Crypt crypt; Well well; Consort cons;
        std::int64_t rn = 1; std::vector<float> rl, rr; std::int64_t rw = 0;
        std::uint8_t pk[kPunch] {}; int st = -1; std::int64_t stS = 0, stL = 1, stP = 0; double ts = 0, tsR = 1; bool tsOn = false;
        double lpC = 20000, hpC = 15; Biq flp[2], fhp[2]; double cr[2] {}; int crc = 0;
        // the plugin: smoothed gains and mixes, the echo time, crossfades of the punch-ins, the All Sound Off ramp, the bend
        struct Smooth { double vol = 0.8, rv = 0.3, ec = 0.15, cons = 0.25, klvl = 0.8, wfb = 0.35, cfb = 0.86, damp = 0.32, drive = 0.15, D = 1; } sm;
        bool smInit = false;
        double aGain = 0.002, aSlow = 0.0004, aEcho = 0.0002, xStep = 0.004, aBend = 0.15;
        double stX = 0, tsX = 0, crX = 0, lpX = 0, hpX = 0;
        int muteState = 0; double muteG = 1;
        double bendNow = 1.0;

        int freeSlot()
        {
            bool used[kSlots] {};
            for (int k = 0; k < nv; ++k) used[ord[k]] = true;
            for (int s = 0; s < kSlots; ++s) if (! used[s]) return s;
            // every slot taken (only while many stolen voices fade at once): drop the fade nearest its end
            int best = 0; double g = 2.0;
            for (int k = 0; k < nv; ++k) { const Voice& x = slot[ord[k]]; if (x.killing && x.fg < g) { g = x.fg; best = k; } }
            const int s = ord[best];
            for (int k = best; k < nv - 1; ++k) ord[k] = ord[k + 1];
            --nv;
            return s;
        }
        // voices.push, then if over 32, drop the first released or percussion voice (else the oldest). The plugin fades
        // that voice out over 3 ms instead of dropping it.
        void add (int s)
        {
            ord[nv++] = s;
            if (proto)
            {
                if (nv > kVoices)
                {
                    int idx = -1;
                    for (int k = 0; k < nv; ++k) { const Voice& x = slot[ord[k]]; if (! x.gate || x.kind == 1) { idx = k; break; } }
                    if (idx < 0) idx = 0;
                    for (int k = idx; k < nv - 1; ++k) ord[k] = ord[k + 1];
                    --nv;
                }
                return;
            }
            int live = 0; for (int k = 0; k < nv; ++k) live += slot[ord[k]].killing ? 0 : 1;
            if (live <= kVoices) return;
            int idx = -1;
            for (int k = 0; k < nv && idx < 0; ++k) { const Voice& x = slot[ord[k]]; if (! x.killing && (! x.gate || x.kind == 1)) idx = k; }
            for (int k = 0; k < nv && idx < 0; ++k) if (! slot[ord[k]].killing) idx = k;
            if (idx >= 0) slot[ord[idx]].kill (0.003);
        }

        // the prototype's block, unchanged (proto)
        void blockProto (double* L, double* R, int off, int n)
        {
            std::memset (mL, 0, sizeof (mL)); std::memset (mR, 0, sizeof (mR)); std::memset (dL, 0, sizeof (dL)); std::memset (dR, 0, sizeof (dR));
            for (int k = 0; k < nv; ++k) { Voice& v = slot[ord[k]]; if (v.kind) v.render (dL, dR, n, rng); else v.render (mL, mR, n, rng); }
            { int w = 0; for (int k = 0; k < nv; ++k) if (! slot[ord[k]].done) ord[w++] = ord[k]; nv = w; }
            drone.render (mL, mR, n, p.drone > 0, p.dlvl, rng);
            // punch-in filter targets
            lpC = pk[3] ? std::max (260.0, lpC * std::pow (0.996, n)) : std::min (20000.0, lpC * std::pow (1.02, n));
            hpC = pk[4] ? std::min (2600.0, hpC * std::pow (1.004, n)) : std::max (15.0, hpC * std::pow (0.97, n));
            if (lpC < 19000) for (auto& f : flp) f.lp (sr, lpC, 1.4);
            if (hpC > 20) for (auto& f : fhp) f.hp (sr, hpC, 1.2);
            const bool cath = pk[6] != 0; const double fb = cath ? 0.985 : 0.7 + p.size * 0.27, damp = cath ? 0.1 : 0.2 + (1 - p.size) * 0.3, rv = cath ? 1 : p.rv;
            const double D = stepLen() * 3, kl = p.klvl, drv = 1 + p.drive * 6, dn = std::tanh (drv);
            const std::int64_t m = rn - 1;
            for (int i = 0; i < n; ++i)
            {
                cons.run (((double) mL[i] + (double) mR[i]) * 0.5);
                const double ml = mL[i] + cons.l * p.cons * 1.4, mr = mR[i] + cons.r * p.cons * 1.4;
                const double dl = dL[i] * kl, dr = dR[i] * kl;
                crypt.run (ml + dl * 0.5, mr + dr * 0.5, fb, damp);
                well.run (ml + dl * 0.3, mr + dr * 0.3, D, p.fb);
                double l = ml + dl + crypt.l * rv + well.l * p.ec * 1.3, r = mr + dr + crypt.r * rv + well.r * p.ec * 1.3;
                if (p.drive > 0.01) { l = std::tanh (l * drv) / dn; r = std::tanh (r * drv) / dn; }
                // capture ring for stutter and tape stop
                const std::int64_t w = rw & m; rl[(size_t) w] = (float) l; rr[(size_t) w] = (float) r; rw = (rw + 1) & m;
                if (st >= 0)
                {
                    const std::int64_t jj = (stS + stP) & m; const double e = std::min (1.0, (double) std::min (stP, stL - stP) / 48);
                    l = rl[(size_t) jj] * e; r = rr[(size_t) jj] * e; stP = (stP + 1) % stL;
                }
                else if (tsOn)
                {
                    tsR = std::max (0.0, tsR - 1 / (sr * 1.1)); ts += tsR;
                    const double q = ts; const std::int64_t k = (std::int64_t) std::floor (q); const double f = q - (double) k; const std::int64_t a = k & m, b = (k + 1) & m; const double g = std::sqrt (tsR);
                    l = ((double) rl[(size_t) a] + ((double) rl[(size_t) b] - (double) rl[(size_t) a]) * f) * g; r = ((double) rr[(size_t) a] + ((double) rr[(size_t) b] - (double) rr[(size_t) a]) * f) * g;
                }
                if (lpC < 19000) { l = flp[0].run (l); r = flp[1].run (r); }
                if (hpC > 20) { l = fhp[0].run (l); r = fhp[1].run (r); }
                if (pk[7]) { if (++crc >= 6) { crc = 0; cr[0] = jsRound (l * 16) / 16; cr[1] = jsRound (r * 16) / 16; } l = cr[0]; r = cr[1]; }
                L[off + i] = std::tanh (l * p.vol); R[off + i] = std::tanh (r * p.vol);
            }
        }

        // Hearth drive, the plugin's: level matched (a signal at 0.35 comes out at 0.35; louder is squashed, quieter
        // lifted), crossfaded in from dry over the first 5 % so it has no step at the bottom of its range.
        static double driveOf (double x, double amt, double k, double kn)
        {
            if (amt < 1.0e-6) return x;
            const double wet = 0.35 * std::tanh (k * x) / kn, mw = std::min (1.0, amt / 0.05);
            return x + (wet - x) * mw;
        }

        // the plugin's block (proto off)
        void blockPlugin (double* L, double* R, int off, int n)
        {
            std::memset (mL, 0, sizeof (mL)); std::memset (mR, 0, sizeof (mR)); std::memset (dL, 0, sizeof (dL)); std::memset (dR, 0, sizeof (dR));
            std::memset (nL, 0, sizeof (nL)); std::memset (nR, 0, sizeof (nR));
            // the pitch bend glides (about 4 ms) and reaches the melodic voices once a block
            bendNow += (bendTarget - bendNow) * aBend; if (std::abs (bendTarget - bendNow) < 1.0e-9) bendNow = bendTarget;
            for (int k = 0; k < nv; ++k)
            {
                Voice& v = slot[ord[k]];
                if (v.kind) v.render (dL, dR, n, rng);
                else { v.setBend (bendNow); v.render (mL, mR, n, rng); }
            }
            { int w = 0; for (int k = 0; k < nv; ++k) if (! slot[ord[k]].done) ord[w++] = ord[k]; nv = w; }
            drone.render (nL, nR, n, p.drone > 0, p.dlvl, rng);
            // punch-in filter targets (as the prototype); the filters crossfade in and out below
            lpC = pk[3] ? std::max (260.0, lpC * std::pow (0.996, n)) : lpX > 0.0 ? lpC : std::min (20000.0, lpC * std::pow (1.02, n));
            hpC = pk[4] ? std::min (2600.0, hpC * std::pow (1.004, n)) : hpX > 0.0 ? hpC : std::max (15.0, hpC * std::pow (0.97, n));   // (held while they fade out)
            const bool lpOn = lpC < 19000, hpOn = hpC > 20;
            if (lpOn) for (auto& f : flp) f.lp (sr, lpC, 1.4);
            if (hpOn) for (auto& f : fhp) f.hp (sr, hpC, 1.2);
            const bool cath = pk[6] != 0;
            const double tFb = cath ? 0.985 : 0.7 + p.size * 0.27, tDamp = cath ? 0.1 : 0.2 + (1 - p.size) * 0.3, tRv = cath ? 1 : p.rv;
            const double tD = stepLen() * 3;
            if (! smInit)
            {
                sm.vol = p.vol; sm.rv = tRv; sm.ec = p.ec; sm.cons = p.cons; sm.klvl = p.klvl; sm.wfb = p.fb; sm.cfb = tFb; sm.damp = tDamp; sm.drive = p.drive; sm.D = tD;
                smInit = true;
            }
            const std::int64_t m = rn - 1;
            const bool stOn = st >= 0;
            const double dcK = std::exp (-TAU * 5.0 / sr);
            for (int i = 0; i < n; ++i)
            {
                sm.vol += (p.vol - sm.vol) * aGain; sm.rv += (tRv - sm.rv) * aGain; sm.ec += (p.ec - sm.ec) * aGain; sm.cons += (p.cons - sm.cons) * aGain;
                sm.klvl += (p.klvl - sm.klvl) * aGain; sm.drive += (p.drive - sm.drive) * aGain;
                sm.wfb += (p.fb - sm.wfb) * aSlow; sm.cfb += (tFb - sm.cfb) * aSlow; sm.damp += (tDamp - sm.damp) * aSlow;
                sm.D += (tD - sm.D) * aEcho;
                const double k = 1.0 + sm.drive * 6.0, kn = std::tanh (k * 0.35);

                const double nl = nL[i], nr = nR[i];
                const double al = (double) mL[i] + nl, ar = (double) mR[i] + nr;
                cons.run ((al + ar) * 0.5);
                const double ml = al + cons.l * sm.cons * 1.4, mr = ar + cons.r * sm.cons * 1.4;
                const double dl = dL[i] * sm.klvl, dr = dR[i] * sm.klvl;
                crypt.run (ml + dl * 0.5, mr + dr * 0.5, sm.cfb, sm.damp);
                well.run (ml + dl * 0.3, mr + dr * 0.3, sm.D, sm.wfb);
                const double fxl = crypt.l * sm.rv + well.l * sm.ec * 1.3, fxr = crypt.r * sm.rv + well.r * sm.ec * 1.3;
                double l = driveOf (ml + dl + fxl, sm.drive, k, kn), r = driveOf (mr + dr + fxr, sm.drive, k, kn);
                // capture ring for stutter and tape stop
                const std::int64_t w = rw & m; rl[(size_t) w] = (float) l; rr[(size_t) w] = (float) r; rw = (rw + 1) & m;
                // tape stop, then the repeats over it (a repeat wins, as in the prototype); each crossfades in and out over 5 ms
                if (tsOn || tsX > 0.0)
                {
                    tsX = tsOn ? std::min (1.0, tsX + xStep) : std::max (0.0, tsX - xStep);
                    tsR = std::max (0.0, tsR - 1 / (sr * 1.1)); ts += tsR;
                    const double q = ts; const std::int64_t kk = (std::int64_t) std::floor (q); const double f = q - (double) kk; const std::int64_t a = kk & m, b = (kk + 1) & m; const double g = std::sqrt (tsR);
                    const double tl = ((double) rl[(size_t) a] + ((double) rl[(size_t) b] - (double) rl[(size_t) a]) * f) * g, tr = ((double) rr[(size_t) a] + ((double) rr[(size_t) b] - (double) rr[(size_t) a]) * f) * g;
                    l += (tl - l) * tsX; r += (tr - r) * tsX;
                }
                if (stOn || stX > 0.0)
                {
                    stX = stOn ? std::min (1.0, stX + xStep) : std::max (0.0, stX - xStep);
                    const std::int64_t jj = (stS + stP) & m; const double e = std::min (1.0, (double) std::min (stP, stL - stP) / 48);
                    const double sl = rl[(size_t) jj] * e, sr2 = rr[(size_t) jj] * e; stP = (stP + 1) % stL;
                    l += (sl - l) * stX; r += (sr2 - r) * stX;
                }
                // Sink and Rise: in over 5 ms as the sweep starts; on release, out over 5 ms while the filter is still
                // closed (its fast reopening sweep jumped the coefficients every block: a 3.5x click)
                if (pk[3] || lpX > 0.0)
                {
                    lpX = pk[3] ? std::min (1.0, lpX + xStep) : std::max (0.0, lpX - xStep);
                    const double fl = flp[0].run (l), fr = flp[1].run (r); l += (fl - l) * lpX; r += (fr - r) * lpX;
                    if (lpX <= 0.0) { flp[0].zero(); flp[1].zero(); }   // bypassed: no stale state for the next time
                }
                if (pk[4] || hpX > 0.0)
                {
                    hpX = pk[4] ? std::min (1.0, hpX + xStep) : std::max (0.0, hpX - xStep);
                    const double fl = fhp[0].run (l), fr = fhp[1].run (r); l += (fl - l) * hpX; r += (fr - r) * hpX;
                    if (hpX <= 0.0) { fhp[0].zero(); fhp[1].zero(); }
                }
                if (pk[7] || crX > 0.0)
                {
                    crX = pk[7] ? std::min (1.0, crX + xStep) : std::max (0.0, crX - xStep);
                    if (++crc >= 6) { crc = 0; cr[0] = jsRound (l * 16) / 16; cr[1] = jsRound (r * 16) / 16; }
                    l += (cr[0] - l) * crX; r += (cr[1] - r) * crX;
                }
                // All Sound Off: down over 5 ms, the tails cleared at silence, then up again
                if (muteState == 1) { muteG -= 1.0 / (0.005 * sr); if (muteG <= 0.0) { muteG = 0.0; muteState = 2; clearTails(); } }
                else if (muteState == 2) { muteG += 1.0 / (0.005 * sr); if (muteG >= 1.0) { muteG = 1.0; muteState = 0; } }
                if (! proto) { l = dcOut[stMix][0].run (l, dcK); r = dcOut[stMix][1].run (r, dcK); }   // the drive leaves a small constant offset: taken off (below 5 Hz)
                L[off + i] = std::tanh (l * sm.vol) * muteG; R[off + i] = std::tanh (r * sm.vol) * muteG;
                if (stems != nullptr)
                {
                    const double sx[kStems][2] = { { 0, 0 }, { dl, dr }, { ml - nl, mr - nr }, { nl, nr }, { fxl, fxr } };
                    stems->L[stMix][off + i] = L[off + i]; stems->R[stMix][off + i] = R[off + i];
                    for (int c = 1; c < kStems; ++c)
                    {
                        stems->L[c][off + i] = std::tanh (noDc (c, 0, driveOf (sx[c][0], sm.drive, k, kn), dcK) * sm.vol);
                        stems->R[c][off + i] = std::tanh (noDc (c, 1, driveOf (sx[c][1], sm.drive, k, kn), dcK) * sm.vol);
                    }
                }
            }
        }

        // a one-pole DC blocker per stem and side
        struct DcOut { double x = 0.0, y = 0.0; double run (double v, double c) { y = v - x + c * y; x = v; return y; } };
        DcOut dcOut[kStems][2];
        double noDc (int stem, int side, double v, double c) { return proto ? v : dcOut[stem][side].run (v, c); }

        void clearTails()
        {
            crypt.zero(); well.zero(); cons.zero();
            for (auto& stem : dcOut) for (auto& d : stem) d = DcOut {};
            for (auto& f : flp) f.zero();
            for (auto& f : fhp) f.zero();
            std::memset (pk, 0, sizeof (pk)); st = -1; tsOn = false; stX = tsX = crX = 0;
        }
    };
}
