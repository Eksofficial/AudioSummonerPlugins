#pragma once

// Springald's sound model, plain C++ (no JUCE). Up to four strings are drawn back together and let go: each note is a shot. The note
// sounds while its bolt is in the air (Range) and, if there is something to hit (Lands), stops dead with the knock of the bolt going in.
// A copy of reference/engine.js, one sample at a time: tests/reference.sh compares the two.
//  - six strings: Gut and Wire are a waveguide (cubic delay, a loss filter, and for Wire two all-passes that stretch the upper partials),
//    Sinew a saw or pulse, Skein two sines in FM, Throat a saw through three formants, Glass six struck partials
//  - five circuits: Supersaw (seven saws), Sync (a saw restarted by another), and three more kinds of FM (one that hears itself, three in a row,
//    two uneven pairs); and wavetables (SpringaldWaves.h). They go through the same bow, filter and landing
//  - Attack, and one envelope for each shot that can be sent to two of the dials
//  - Buzz and Twist push on the pitch from cycle to cycle; what they would add to it on average is taken off again, so the note stays in tune
//    (Twist past about 70 % on a chord tears the strings loose, which is what it is for)
//  - each side goes through a 4-pole ladder (low, band or high), then a saturation worked out between the samples, which keeps it from aliasing

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include "SpringaldWaves.h"

namespace spr
{
    constexpr double kTau = 6.283185307179586476925, kHeld = 0.985;
    constexpr int kVoices = 4, kStrings = 4, kCtl = 16;
    enum Kind { gut = 0, wire, sinew, skein, throat, glass, supersaw, hardsync, fmSelf, fmRow, fmBell, table, kNumKinds };
    enum Target { toNone = 0, toDraw, toSpot, toBuzz, toTwist, toBright, toBite, toDrive, toPitch, toWidth, toLow, kNumTargets };
    enum Land { never = 0, straw, oak, iron, bell, kNumLands };
    enum Filter { low = 0, band, high };

    struct Chord { const char* name; int n; int note[kStrings]; };
    inline constexpr int kNumChords = 10;
    inline constexpr Chord kChords[kNumChords] = { { "Off", 1, { 0 } }, { "Doubled", 2, { 0, 0 } }, { "Octave", 2, { 0, 12 } }, { "Fifths", 3, { 0, 7, 12 } }, { "Minor", 4, { 0, 3, 7, 12 } }, { "Major", 4, { 0, 4, 7, 12 } },
                                                 { "Minor 7", 4, { 0, 3, 7, 10 } }, { "Hanging", 4, { 0, 5, 7, 12 } }, { "Fourths", 4, { 0, 5, 10, 15 } }, { "Minor 9", 4, { 0, 3, 10, 14 } } };
    inline constexpr double kRatio[9] = { .5, 1, 1.5, 2, 3, 3.53, 5, 7.07, 11 };
    inline constexpr double kOctaves[3] = { 8.3, 6.2, 5.6 }, kSwoops[3] = { 5.5, 4, 3.5 };   // what Bright and Swoop cover in each filter

    inline double rangeSec (double r) { return .06 * std::pow (2.0, r * 7.2); }

    // every control, 0..1 unless it says otherwise
    struct Pars
    {
        int kind = gut, chord = 0, lands = never, filter = low;
        double draw = .6, spot = .3, buzz = 0, twist = 0, range = .55, bright = .6, bite = .15, swoop = .4, drive = .2, yard = 0, yardT = 1 /* s */, drift = .15, glide = 0, knock = .3, wide = .5, sub = 0, vary = .2, hit = .7;
        double bend = 1.0;   // a factor on every pitch
        int wave = 0, envTo[2] = { toNone, toNone }; double envAmt[2] = { 0, 0 }, rise = 0 /* s */, fall = .3 /* s */, attack = 0 /* s */;
        bool thrown = false; double by[6] {};      // what this shot has by chance on Buzz, Twist, Bright, Bite, Swoop, Drive
    };

    struct Rng
    {
        std::uint32_t x = 1;
        void seed (std::uint32_t s) { x = s ? s : 1; }
        double next() { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x / 4294967296.0; }
    };

    // shot n of a seed: the same seed gives the same shots
    inline std::uint32_t seedOf (std::uint32_t seed, std::uint32_t n) { std::uint32_t s = seed * 0x9E3779B1u + (n + 1u) * 0x85EBCA77u; s ^= s >> 15; s *= 0x2C1B3C6Du; s ^= s >> 12; return s | 1u; }

    inline const float* sineTable()
    {
        static const std::vector<float> t = [] { std::vector<float> v (4097); for (int i = 0; i < 4097; ++i) v[(size_t) i] = (float) std::sin (kTau * i / 4096.0); return v; }();
        return t.data();
    }
    inline double frac (double p) { return p - std::floor (p); }
    inline double blep (double t, double d) { if (t < d) { t /= d; return t + t - t * t - 1.0; } if (t > 1.0 - d) { t = (t - 1.0) / d; return t * t + t + t + 1.0; } return 0.0; }
    inline double saw (double p, double d) { p = frac (p); return 2.0 * p - 1.0 - blep (p, d); }

    // the knock of the trigger, or of a bolt going in: a few modes and a breath of noise
    class Hits
    {
    public:
        void prepare (double r) { sr = r; reset(); }
        void reset() { n = 0; nz = lp = 0.0; }
        void go (int k, double v, double f, std::uint32_t seed)
        {
            struct M { double q, g, t; };
            static constexpr M K[5][5] = { { { 238, 1, .035 }, { 571, .7, .026 }, { 1330, .5, .013 }, { 2650, .3, .008 }, { 0, 0, 0 } }, { { 118, 1, .05 }, { 205, .5, .035 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 } },
                                           { { 172, 1, .085 }, { 398, .9, .065 }, { 702, .6, .045 }, { 1240, .45, .028 }, { 2130, .3, .016 } }, { { 322, .55, .30 }, { 768, .6, .24 }, { 1387, .5, .17 }, { 2241, .3, .10 }, { 3390, .16, .06 } },
                                           { { 1, .8, 1.5 }, { 2.0, .5, 1.0 }, { 2.41, .45, .8 }, { 3.01, .3, .55 }, { 4.52, .2, .3 } } };
            static constexpr double NZ[5] = { .25, .8, .35, .3, .12 }, ND[5] = { .0015, .014, .004, .003, .002 }, NC[5] = { .5, .12, .35, .5, .5 };
            rng.seed (seed);
            for (const auto& a : K[k])
            {
                if (a.g <= 0.0) break;
                const double fr = k == 4 ? a.q * f : a.q; if (fr > sr * .4) continue;
                const double w = kTau * fr / sr, r = std::pow (10.0, -3.0 / (a.t * sr)); Mode q;
                q.c = 2.0 * r * std::cos (w); q.r = r * r; q.g = a.g * v * std::sin (w); q.n = (int) std::floor (a.t * sr * 1.3 + 0.5); q.T = std::max (2.0, sr * (k == 1 ? .002 : .0006));
                if (n == kModes) { for (int i = 1; i < n; ++i) m[i - 1] = m[i]; --n; }
                m[n++] = q;
            }
            nz = std::max (nz, v * NZ[k]); nd = std::exp (-1.0 / (sr * ND[k])); nc = 1.0 - std::pow (1.0 - NC[k], 48000.0 / sr);
        }
        inline double run()
        {
            const double u = rng.next() * 2.0 - 1.0; double y = 0.0;
            for (int i = 0; i < n; ++i)
            {
                auto& q = m[i]; const double x = q.i < q.T ? std::sin (kTau * 0.5 * (q.i + .5) / q.T) * kTau * 0.25 / q.T : 0.0, a = q.g * x + q.c * q.y1 - q.r * q.y2;
                q.y2 = q.y1; q.y1 = a; y += a;
                if (++q.i > q.n) { for (int j = i + 1; j < n; ++j) m[j - 1] = m[j]; --n; --i; }
            }
            if (nz > 1.0e-5) { lp += nc * (u * nz - lp); nz *= nd; y += lp; }
            return y;
        }
        bool awake() const { return n > 0 || nz > 1.0e-5; }
    private:
        static constexpr int kModes = 24;
        struct Mode { double c = 0, r = 0, g = 0, y1 = 0, y2 = 0, T = 2; int n = 0, i = 0; };
        Mode m[kModes]; int n = 0; double sr = 48000.0, nz = 0, lp = 0, nd = 0, nc = .5; Rng rng;
    };

    // the yard: eight damped feedback lines, read with four sign patterns so that every speaker hears its own
    class Yard
    {
    public:
        void prepare (double r)
        {
            static constexpr double L[8] = { .0113, .0167, .0211, .0263, .0319, .0397, .0451, .0523 };
            sr = r; for (int i = 0; i < 8; ++i) ln[i].b.assign ((size_t) std::floor (L[i] * sr * 1.25 + 0.5), 0.0f);
            k1 = 1.0 - std::pow (.5, 48000.0 / sr); k2 = 1.0 - std::pow (.45, 48000.0 / sr); len = -1.0; reset();
        }
        void reset() { for (auto& q : ln) { std::fill (q.b.begin(), q.b.end(), 0.0f); q.i = 0; q.lp = 0.0; } pl = wet = 0.0; }
        void setLength (double t60) { if (t60 == len) return; len = t60; for (auto& q : ln) q.g = std::pow (10.0, -3.0 * (double) q.b.size() / (t60 * sr)); }
        inline void process (double in, double* o4)
        {
            static constexpr double sg[4][8] = { { 0, 1, 0, -1, 0, 1, 0, -1 }, { 1, 0, -1, 0, 1, 0, -1, 0 }, { 0, 1, 0, 1, 0, -1, 0, -1 }, { 1, 0, 1, 0, -1, 0, -1, 0 } };
            pl += (in - pl) * k1; double o[8], sum = 0.0; for (int i = 0; i < 8; ++i) { o[i] = ln[i].b[(size_t) ln[i].i]; sum += o[i]; } sum *= 2.0 / 8.0;
            for (int i = 0; i < 8; ++i)
            {
                auto& q = ln[i]; q.lp += ((o[i] - sum) * q.g - q.lp) * k2; if (std::abs (q.lp) < 1.0e-18) q.lp = 0.0;
                q.b[(size_t) q.i] = (float) (pl * (i & 1 ? -.4 : .4) + q.lp); if (++q.i == (int) q.b.size()) q.i = 0;
            }
            for (int c = 0; c < 4; ++c) { double a = 0.0; for (int i = 0; i < 8; ++i) a += o[i] * sg[c][i]; o4[c] = a * .6; }
            wet = wet * .9999 + (o4[0] * o4[0] + o4[1] * o4[1]) * (.0001 / .36);
        }
        bool awake() const { return wet > 1.0e-6; }
        double wetness() const { return wet; }
    private:
        struct Line { std::vector<float> b; int i = 0; double lp = 0.0, g = 0.0; };
        Line ln[8]; double sr = 48000.0, k1 = .5, k2 = .55, len = -1.0, pl = 0.0, wet = 0.0;
    };

    // what the window animates: a shot (kind 0) and a landing (1)
    struct Event { int kind = 0, note = 0, step = -1; double vel = 0, flight = 0; };

    class Machine
    {
    public:
        const WaveSet* own = nullptr;             // the player's own wavetable, or none
        double shown[kStrings] {}, sweep = 0.0;   // how far each string moves, and how far the swoop has opened the filter, for the window
        Event ev[16]; int nEv = 0, resets = 0;

        void prepare (double r)
        {
            sr = r > 0.0 ? r : 48000.0; size = 4096; while (size < (int) (sr / 14.0)) size *= 2; mask = size - 1;
            for (auto& v : voice) for (auto& s : v.s) s.b.assign ((size_t) size, 0.0f);
            tab = sineTable(); builtInWaves (0); knock.prepare (sr); land.prepare (sr); yard.prepare (sr);
            popK = std::pow (.985, 48000.0 / sr); avK = 1.0 - std::pow (.998, 48000.0 / sr); dcK = std::pow (.9975, 48000.0 / sr);
            wm = 1.0 - std::exp (-kTau * 6.0 / sr); dm = 1.0 - std::exp (-kTau * 12.0 / sr);
            reset();
        }
        void reset() { for (auto& v : voice) { rest (v); v.kind = 0; v.note = -1; } knock.reset(); land.reset(); yard.reset(); for (int c = 0; c < 2; ++c) { pop[c] = dx[c] = dF[c] = dc[c] = dy[c] = 0.0; } uid = 0; envDrive = 0.0; nEv = 0; for (auto& q : shown) q = 0.0; sweep = 0.0; dr = -1.0; }

        // one shot. Draws the strings, lets go, and says where the bolts went
        void shoot (const Pars& p, int note, double vel, std::uint32_t seed, int step = -1)
        {
            const auto& ch = kChords[std::clamp (p.chord, 0, kNumChords - 1)]; const bool mono = p.glide > 0.0; Voice& v = mono ? voice[0] : free();
            const bool was = v.on; v.slid = was && mono && v.kind == p.kind; v.rng.seed (seed); v.id = ++uid; auto U = [&v] { return v.rng.next(); };
            if (! mono) for (auto& o : voice) if (o.on && o.note == note && &o != &v) o.cut = true;
            const double vy = p.vary; auto j = [&] (double a) { return 1.0 + (U() * 2.0 - 1.0) * a * vy; };
            if (was && (v.kind != p.kind || ! mono)) { pop[0] += v.out[0]; pop[1] += v.out[1]; rest (v); }
            v.glides = false; v.thrown = p.thrown; for (int i = 0; i < 6; ++i) v.by[i] = p.by[i]; v.note = note; v.kind = p.kind; v.n = ch.n; v.vel = std::min (1.0, vel * j (.25)); v.t = 0; v.on = true; v.cut = v.rel = false;
            v.draw = std::min (1.0, p.draw * j (.35)); v.spot = std::min (1.0, std::max (0.0, p.spot + (U() - .5) * .25 * vy)); v.T = rangeSec (p.range); v.held = p.range > kHeld; v.landed = false; v.act = 1.0;
            if (! was || ! mono) { v.amp = 0.0; v.sb = 0.0; }
            for (int k = 0; k < v.n; ++k)
            {
                static constexpr double sp[4] = { -1, 1, -.45, .6 };
                auto& s = v.s[k]; const double d = (v.n > 1 ? sp[k] : 0.0) * p.drift * p.drift * 45.0 + (U() - .5) * 3.0 * vy, f = 440.0 * std::pow (2.0, (note + ch.note[k] - 69 + d / 100.0) / 12.0); s.ft = f;
                if (! was || ! mono || s.f <= 0.0) { clear (s); s.f = f; if (v.n > 1) { s.p = k * .29 + .11; s.p2 = k * .4; } if (p.kind == supersaw) for (auto& q : s.u) q = U(); }
                s.xi = 0; for (auto& q : s.q) q = 1.0;
            }
            for (int k = v.n; k < kStrings; ++k) v.s[k].f = 0.0;
            v.left = 0; knock.go (0, p.knock * (.25 + .75 * v.draw) * v.vel * .9, 0.0, (std::uint32_t) (std::int64_t) (U() * 4294967296.0) | 1u);
            say ({ 0, note, step, v.vel, v.held ? 0.0 : v.T });
        }
        void release (int note = -1) { for (auto& v : voice) if (v.on && v.held && (note < 0 || v.note == note)) v.rel = true; }
        // a step that slides: the newest shot of `from` goes to another note without being shot again, and flies as long again
        bool slideFrom (int from, int note)
        {
            Voice* v = nullptr; for (auto& o : voice) if (o.on && ! o.cut && ! o.landed && o.note == from && (v == nullptr || o.id > v->id)) v = &o;
            if (v == nullptr) return false;
            for (int k = 0; k < v->n; ++k) v->s[k].ft *= std::pow (2.0, (note - from) / 12.0);
            v->note = note; v->glides = true; v->rel = false; if (! v->held) v->T += v->t / sr; return true;
        }
        // the note that is sounding slides to another (a key let go over one still down)
        void slideTo (const Pars& p, int note) { auto& v = voice[0]; if (! v.on) return; const auto& ch = kChords[std::clamp (p.chord, 0, kNumChords - 1)]; v.note = note; for (int k = 0; k < v.n; ++k) v.s[k].ft = 440.0 * std::pow (2.0, (note + ch.note[k] - 69) / 12.0); }
        void stop() { for (auto& v : voice) if (v.on) v.cut = true; }
        // a string changed for another while it sounds: the old notes end
        void changedKind() { stop(); }

        bool sounding() const { for (const auto& v : voice) if (v.on) return true; return false; }
        bool awake() const { return sounding() || knock.awake() || land.awake() || yard.awake() || std::abs (pop[0]) + std::abs (pop[1]) > 1.0e-6; }
        bool isOn (int note) const { for (const auto& v : voice) if (v.on && ! v.cut && ! v.rel && v.note == note) return true; return false; }
        int count() const { int n = 0; for (const auto& v : voice) n += v.on ? 1 : 0; return n; }
        bool inFlight (bool lands) const { for (const auto& v : voice) if (v.on && ! v.cut && (v.held ? ! v.rel : lands && ! v.landed)) return true; return false; }

        // one sample: the two sides, and the yard for up to four places round the listener (0 and 1 are the front pair)
        inline void process (const Pars& p, double& left, double& right, double* yd)
        {
            double t[2] = { 0.0, 0.0 };
            if (++uiN >= kCtl) { uiN = 0; const double k = std::exp (-kCtl / (sr * .05)); for (auto& q : shown) q *= k; sweep *= .9995; }
            for (auto& v : voice)
            {
                if (! v.on) continue;
                if (v.left == 0) { control (v, p); v.left = kCtl; }
                switch (v.kind) { case gut: run<gut> (v, p, t); break; case wire: run<wire> (v, p, t); break; case sinew: run<sinew> (v, p, t); break; case skein: run<skein> (v, p, t); break; case throat: run<throat> (v, p, t); break; case supersaw: run<supersaw> (v, p, t); break; case hardsync: run<hardsync> (v, p, t); break; case fmSelf: run<fmSelf> (v, p, t); break; case fmRow: run<fmRow> (v, p, t); break; case fmBell: run<fmBell> (v, p, t); break; case table: run<table> (v, p, t); break; default: run<glass> (v, p, t); break; }
                if (--v.left == 0) finish (v, p);
            }
            const double kn = ((knock.awake() ? knock.run() : 0.0) + (land.awake() ? land.run() * p.hit * 1.5 : 0.0)) * .55;
            if (const double dv = envDrive == 0.0 ? p.drive : std::clamp (p.drive + envDrive, 0.0, 1.0); dv != dr) { dr = dv; dG = 1.0 + 11.0 * dr * dr; dN = 1.0 / std::pow (dG, .6); }
            double y[2];
            for (int c = 0; c < 2; ++c)
            {
                const double q = (t[c] + kn + pop[c]) * dG, d = q - dx[c], aq = std::abs (q), F = aq - .6931471805599453 + std::log1p (std::exp (-2.0 * aq)); pop[c] *= popK;
                double x = std::abs (d) < 1.0e-5 ? std::tanh ((q + dx[c]) * .5) : (F - dF[c]) / d; dx[c] = q; dF[c] = F; x *= dN * 1.1;
                y[c] = x - dc[c] + dcK * dy[c]; if (std::abs (y[c]) < 1.0e-15) y[c] = 0.0; dc[c] = x; dy[c] = y[c];
            }
            left = y[0]; right = y[1];
            if (p.yard > 0.0 || yard.awake()) { yard.setLength (p.yardT); yard.process ((left + right) * .5, yd); for (int c = 0; c < 4; ++c) yd[c] *= p.yard; } else yd[0] = yd[1] = yd[2] = yd[3] = 0.0;
            if (! (std::abs (left) < 1.0e6 && std::abs (right) < 1.0e6)) { ++resets; const int e = nEv; reset(); nEv = e; left = right = 0.0; for (int c = 0; c < 4; ++c) yd[c] = 0.0; }
        }

    private:
        struct Str
        {
            std::vector<float> b; int w = 0, xi = 1000000000, P = 0;
            double y1 = 0, yy = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, p = 0, pm = 0, ps = 0, p2 = 0, o = 0, av = 0, xl = 0, xm = 0, jit = 0, m1 = 0, wt = 0, wd = 0, mm = 0, f = 0, ft = 0;
            double inc = 0, gl = 0, gr = 0, lb = 0, lg = 0, ap = 0, D = 0, xc = 0, il = 0; double q[6] {}, r[6] {}, g[6] {}, qd[6] {}, u[7] {}, late = 0; int lv = 0; bool iir = false;
        };
        struct Voice
        {
            bool glides = false, thrown = false; double by[6] {};
            Str s[kStrings]; double l[8] {}, fm[12] {}, out[2] {}; Rng rng; bool on = false, cut = false, rel = false, held = false, landed = false, slid = false;
            int note = -1, kind = 0, n = 0, left = 0, id = 0; double t = 0, amp = 0, vel = 0, draw = 0, spot = 0, T = 1, sb = 0;
            // worked out every 16 samples
            double aim = 0, ak = 0, tw = 0, G = 0, G4 = 0, res = 0, inv = 0, mk = 0, act = 1, peak = 0, lev = 0, td = 0, pw = 0, ps = 0, rq = 1, idx = 0, sub = 0, bz = 0, idx2 = 0, dt[7] {}, sm = 0, sy = 1, pos = 0, sw = 0, fA[12] {}; const WaveSet* set = nullptr; bool uses[6] {};
        };

        static constexpr bool lasts (int k) { return (k >= sinew && k <= throat) || k >= supersaw; }
        inline double sine (double p) const { p = frac (p) * 4096.0; const int i = (int) p; const double a = tab[i]; return a + ((double) tab[i + 1] - a) * (p - i); }
        void say (const Event& e) { if (nEv < 16) ev[nEv++] = e; }
        Voice& free() { Voice* b = &voice[0]; for (auto& o : voice) { if (! o.on) return o; if (o.id < b->id) b = &o; } return *b; }
        void clear (Str& s) { std::fill (s.b.begin(), s.b.end(), 0.0f); s.w = 0; s.y1 = s.yy = s.a1 = s.a2 = s.x1 = s.x2 = s.p = s.pm = s.ps = s.p2 = s.o = s.av = s.xl = s.xm = s.jit = s.m1 = s.wt = s.wd = s.mm = s.f = s.il = s.late = 0.0; for (auto& q : s.u) q = 0.0; s.xi = 1000000000; for (auto& q : s.q) q = 0.0; }
        void rest (Voice& v) { v.on = false; for (auto& s : v.s) clear (s); for (auto& q : v.l) q = 0.0; for (auto& q : v.fm) q = 0.0; v.amp = 0.0; v.out[0] = v.out[1] = 0.0; v.left = 0; v.cut = v.rel = false; }

        // the envelope of this shot, sent to where it goes: the dials as this voice has them now
        static void send (Pars& q, int to, double x) { auto add = [x] (double& d) { d = std::clamp (d + x, 0.0, 1.0); }; switch (to) { case toDraw: add (q.draw); break; case toSpot: add (q.spot); break; case toBuzz: add (q.buzz); break; case toTwist: add (q.twist); break; case toBright: add (q.bright); break; case toBite: add (q.bite); break; case toPitch: q.bend *= std::pow (2.0, x * 2.0); break; case toWidth: add (q.wide); break; case toLow: add (q.sub); break; default: break; } }
        void control (Voice& v, const Pars& dials)
        {
            const bool sent = (dials.envTo[0] != toNone && dials.envAmt[0] != 0.0) || (dials.envTo[1] != toNone && dials.envAmt[1] != 0.0); const double drawn = v.draw, spotted = v.spot; if (v.id == uid) envDrive = 0.0;
            if (! sent && ! v.thrown) { settle (v, dials); return; }
            Pars q = dials; const double at = v.t / sr, e = at < dials.rise ? at / dials.rise : std::exp (-(at - dials.rise) * 4.6 / std::max (.005, dials.fall)); q.draw = v.draw; q.spot = v.spot;
            if (v.thrown) { auto add = [] (double& d, double x) { d = std::clamp (d + x, 0.0, 1.0); }; add (q.buzz, v.by[0]); add (q.twist, v.by[1]); add (q.bright, v.by[2]); add (q.bite, v.by[3]); add (q.swoop, v.by[4]); if (v.id == uid) envDrive += v.by[5]; }
            for (int i = 0; i < 2; ++i) { const double x = e * dials.envAmt[i]; if (dials.envTo[i] == toDrive) { if (v.id == uid) envDrive += x; } else send (q, dials.envTo[i], x); }
            v.draw = q.draw; v.spot = q.spot; settle (v, q); v.draw = drawn; v.spot = spotted;
        }
        void settle (Voice& v, const Pars& p)
        {
            const int kd = v.kind; const double T = v.held ? 1.0e9 : v.T, tm = v.t / sr, Tm = std::min (v.T, 2.2); const bool keeps = lasts (kd);
            if (p.lands != never && ! v.landed && tm >= T)
            {
                v.landed = v.cut = true; land.go (p.lands, v.vel, 440.0 * std::pow (2.0, (v.note + 12 - 69) / 12.0) * (v.note < 48 ? 2 : 1), (std::uint32_t) (std::int64_t) (v.rng.next() * 4294967296.0) | 1u);
                say ({ 1, v.note, -1, v.vel, 0.0 });
            }
            const double tf = p.attack > 0.0 ? std::max (0.0, tm - p.attack) : tm;             // (what falls after the shot waits for the attack)
            const double fe = std::exp (-tf / (.03 + Tm * .22)) * (.35 + .65 * v.vel); sweep = std::max (sweep, fe);
            // how loud: kept up until the landing when there is one, otherwise dying away over the range
            v.aim = v.cut || v.rel ? 0.0 : keeps ? (v.held ? .75 + .25 * std::exp (-tm / .15) : std::pow (10.0, -(p.lands != never ? .5 : 2.6) * tm / T)) : 1.0;
            if (p.attack > 0.0 && ! v.slid && ! v.cut && ! v.rel) v.aim *= std::min (1.0, (tm + kCtl / sr) / p.attack);
            v.bz = p.buzz;
            v.ak = 1.0 - std::exp (-1.0 / (sr * (v.cut ? .0014 : v.rel ? .05 : .0009 + (1.0 - v.draw) * (keeps ? .006 : .001))));
            const double kick = std::pow (2.0, (keeps ? 5.0 : 1.6) * v.draw * v.draw * v.vel * std::exp (-tf / .011) / 12.0), gg = v.glides ? std::max (p.glide, .45) : p.glide, gl = gg > 0.0 ? 1.0 - std::exp (-kCtl / (sr * (.004 + .12 * gg * gg))) : 1.0;
            v.tw = p.twist * p.twist;
            // the filter
            const double track = std::pow (v.s[0].ft / 110.0, .45), fc = std::min (sr * .43, 55.0 * std::pow (2.0, p.bright * kOctaves[p.filter] + p.swoop * kSwoops[p.filter] * fe) * track), g = std::tan (kTau * .5 * fc / sr);
            v.G = g / (1.0 + g); const double G2 = v.G * v.G; v.G4 = G2 * G2; v.res = 3.85 * std::pow (p.bite, .8) * (fc > 9000.0 ? std::max (.2, 1.0 - (fc - 9000.0) / 14000.0) : 1.0); v.inv = 1.0 / (1.0 + v.res * v.G4); v.mk = 1.0 + v.res * .42;
            if (kd == throat)   // the mouth
            {
                static constexpr double V[5][3] = { { 320, 800, 2300 }, { 460, 880, 2500 }, { 760, 1220, 2600 }, { 540, 1780, 2550 }, { 290, 2250, 3000 } }, am[3] = { 1.5, 1.1, .6 };
                const double vp = std::min (3.999, std::max (0.0, (v.spot + p.swoop * .55 * (fe - .3)) * 4.0)); const int i = (int) vp; const double u = vp - i;
                for (int q = 0; q < 3; ++q) { const double f = V[i][q] * std::pow (V[i + 1][q] / V[i][q], u), gg = std::tan (kTau * .5 * std::min (f, sr * .4) / sr), kq = 1.0 / (5.0 + 2.5 * q); v.fA[q * 4] = gg; v.fA[q * 4 + 1] = kq; v.fA[q * 4 + 2] = 1.0 / (1.0 + gg * (gg + kq)); v.fA[q * 4 + 3] = am[q] * kq * 3.2; }
            }
            const int N = v.n; const double bright = .25 + .75 * v.draw; v.lev = (N > 1 ? 1.0 / std::pow ((double) N, .62) : 1.0) * (.3 + .7 * v.vel); v.peak = 0.0;
            for (int k = 0; k < N; ++k)
            {
                static constexpr double pn[4] = { -.75, .75, -.35, .35 };
                auto& s = v.s[k]; s.f += (s.ft - s.f) * gl; const double sf = s.f * p.bend, f = sf * kick; s.inc = f / sr;
                const double pan = N > 1 ? p.wide * pn[k] : 0.0; s.gl = v.lev * std::cos ((pan + 1.0) * kTau / 8.0) * 1.414; s.gr = v.lev * std::sin ((pan + 1.0) * kTau / 8.0) * 1.414;
                if (kd < sinew)
                {
                    const double w = kTau * sf / sr, T60 = std::min (kd ? 14.0 : 7.0, v.held ? 12.0 : (p.lands != never ? 2.5 : 1.15) * v.T) * (v.rel ? .1 : 1.0); const double lb = kd ? .06 + .1 * (1.0 - bright) : .16 + .30 * (1.0 - bright);
                    double a = kd ? -.62 * std::min (1.0, 500.0 / sf) : 0.0, pd;
                    if (std::abs (sr - 48000.0) < 1.0) { s.lb = lb; s.iir = false; pd = std::atan2 (lb * std::sin (w), 1.0 - lb + lb * std::cos (w)) / w; }
                    else
                    {   // the same loss at 3 kHz and the same stretch as at 48 kHz
                        const double X = lb * (1.0 - lb) * (1.0 - std::cos (kTau * 3000.0 / 48000.0)) / (1.0 - std::cos (kTau * 3000.0 / sr));
                        if (X < .24) { s.iir = false; s.lb = .5 * (1.0 - std::sqrt (1.0 - 4.0 * X)); pd = std::atan2 (s.lb * std::sin (w), 1.0 - s.lb + s.lb * std::cos (w)) / w; }
                        else { s.iir = true; s.lb = (2.0 * X + 1.0 - std::sqrt (4.0 * X + 1.0)) / (2.0 * X); pd = std::atan2 (s.lb * std::sin (w), 1.0 - s.lb * std::cos (w)) / w; }
                        if (kd) { const double d = (1.0 - a) / (1.0 + a) * sr / 48000.0; a = (1.0 - d) / (1.0 + d); }
                    }
                    s.ap = a; s.lg = std::pow (10.0, -3.0 / (sf * T60));
                    const double ad = kd ? (w - 2.0 * std::atan2 (a * std::sin (w), 1.0 + a * std::cos (w))) / w : 0.0; s.D = std::clamp (sr / sf / kick - pd - 2.0 * ad, 4.0, size * .8); s.P = (int) std::floor (sr / sf + .5);
                    s.xc = 1.0 - std::exp (-kTau * std::min (.45, (180.0 + 9000.0 * std::pow (v.draw * (.4 + .6 * v.vel), 2.0) + sf * 1.5) / sr));
                }
                if (kd == glass)
                    for (int i = 0; i < 6; ++i)
                    {
                        static constexpr double bar[6] = { 1, 2.756, 5.404, 8.933, 13.34, 18.64 }, chime[6] = { 1, 2, 3, 4, 6, 8 };
                        s.r[i] = chime[i] * std::pow (bar[i] / chime[i], v.spot); s.g[i] = s.r[i] * sf < sr * .45 ? std::pow (.18 + .62 * v.draw * (.5 + .5 * v.vel), (double) i) : 0.0;
                        s.qd[i] = std::exp (-kCtl * 6.9 / (sr * (v.held ? 9.0 : v.T * (p.lands != never ? 2.5 : 1.1)) / (1.0 + .55 * i)));
                    }
            }
            v.td = kd == skein ? (N > 1 ? 2.2 : 5.0) : N > 1 ? 2.0 : 2.4; v.pw = .5 - .44 * v.spot; v.ps = std::min (1.0, v.spot * 4.0); v.rq = kRatio[std::min (8, (int) std::floor (v.spot * 8.0 + .5))];
            v.idx = (.02 + .85 * v.draw * v.draw) * (.12 + .88 * fe) / std::sqrt (std::max (1.0, v.rq)) * std::min (1.0, 2600.0 / (v.s[0].f * p.bend + 700.0));
            if (kd >= supersaw) circuit (v, p, fe);
            v.sub = p.sub > 0.0 ? p.sub * .8 * (keeps ? 1.0 : std::exp (-tm * 3.0 / std::min (T, 9.0))) * (.3 + .7 * v.vel) : 0.0;
        }

        // what the circuits and the tables need, worked out every 16 samples
        void circuit (Voice& v, const Pars& p, double fe)
        {
            const double f = v.s[0].f * p.bend, room = std::min (1.0, 2600.0 / (f + 700.0)), hit = v.draw * v.draw * (.12 + .88 * fe) * (.4 + .6 * v.vel);
            if (v.kind == supersaw)
            {   // Spot spreads them, Draw brings the six outer ones up
                static constexpr double at[7] = { 0, -1, 1.06, -.57, .53, -.19, .22 }; const double wide = .0008 + .032 * v.spot * v.spot + .006 * v.spot; for (int i = 0; i < 7; ++i) v.dt[i] = 1.0 + at[i] * wide; v.sm = .25 + .6 * v.draw;
            }
            else if (v.kind == hardsync) v.sy = std::pow (2.0, 3.2 * v.spot + 1.9 * hit);
            else if (v.kind == fmSelf) { v.idx = .12 * room * (.15 + .85 * v.spot); v.idx2 = .75 * hit * room; }
            else if (v.kind == fmRow) { const double top = std::min (1.0, .11 * sr / (f * (1.0 + v.rq))); v.idx = (.03 + .55 * hit) * room * std::sqrt (top); v.idx2 = (.02 + .5 * hit) * top / std::sqrt (std::max (1.0, v.rq)); }
            else if (v.kind == fmBell) { v.rq = 1.41 + 3.1 * v.spot * v.spot; v.idx = (.02 + .5 * hit) * room; v.idx2 = v.idx * .7; }
            else { v.pos = std::clamp (v.spot + .75 * hit * (1.0 - v.spot), 0.0, 1.0); v.set = p.wave == kOwnWave && own != nullptr && own->ready() ? own : &builtInWaves (p.wave == kOwnWave ? 0 : p.wave); for (int k = 0; k < v.n; ++k) v.s[k].lv = WaveSet::levelFor (v.s[k].inc); }
            v.sw = v.kind == supersaw ? .55 * p.wide : 0.0;
        }

        void finish (Voice& v, const Pars& p)
        {
            if (v.kind == glass) for (int k = 0; k < v.n; ++k) for (int h = 0; h < 6; ++h) v.s[k].q[h] *= v.s[k].qd[h];
            if (v.t > .3 * sr) v.act = std::max (v.peak, v.act * std::exp (-kCtl / (sr * .03)));   // (long enough to see the wave cross zero)
            v.t += kCtl;
            if (((v.cut || v.rel) && v.amp < .0004) || (v.t - kCtl > .3 * sr && v.act < .00003 && ! (p.lands != never && ! v.landed && ! v.held))) rest (v);
        }

        template <int kd> inline void run (Voice& v, const Pars& p, double* t)
        {
            v.amp += (v.aim - v.amp) * v.ak; const int N = v.n; const double bz = v.bz, tw = v.tw; double x2[2] = { 0.0, 0.0 }; const double last = v.s[N - 1].o;
            for (int k = 0; k < N; ++k)
            {
                auto& s = v.s[k]; double o = 0.0, md = 0.0;
                if (tw > 0.0) { if (N > 1) md = k ? v.s[k - 1].o : last; else { s.ps += s.inc; md = sine (s.ps); } md *= tw; }
                if constexpr (kd < sinew)
                {
                    double x = 0.0; if (s.xi < s.P) { const double be = .06 + .44 * v.spot, a = (s.xi < be * s.P ? 1.0 - be : -be) * (1.15 - .3 * v.spot); x = a + (v.rng.next() - .5) * .35 * v.draw; ++s.xi; } else if (s.xi < s.P + 400) ++s.xi;
                    s.xl += s.xc * (x - s.xl); s.xm += s.xc * (s.xl - s.xm);
                    double D = s.D; const double ab = std::abs (s.o); s.av += (ab - s.av) * avK;
                    if (bz > 0.0 || tw > 0.0)
                    {   // (a change of length moves the pitch by its average, weighted by how steep the wave is there: that average is taken off)
                        double dv = 0.0; if (bz > 0.0) dv = bz * bz * std::min (D * .22, 26.0 * sr / 48000.0) * std::clamp ((ab - s.av * (kd == wire ? .72 : 1.0)) * 2.2, -1.0, 1.0); if (tw > 0.0) dv += D * .16 * std::clamp (md, -1.0, 1.0);
                        const double sl = s.y1 - s.yy, w2 = sl * sl; s.wt += (w2 - s.wt) * wm; s.wd += (w2 * dv - s.wd) * wm; D -= dv - (s.wt > 1.0e-9 ? s.wd / s.wt : 0.0);
                    }
                    D = std::clamp (D, 3.0, (double) (size - 8));
                    const double q = s.w - D, fl = std::floor (q), u = q - fl; const int i0 = (int) fl; const float* b = s.b.data();
                    const double y0 = b[(i0 - 1) & mask], y1 = b[i0 & mask], yb = b[(i0 + 1) & mask], y3 = b[(i0 + 2) & mask], tm1 = u - 1.0, tm2 = u - 2.0, tp1 = u + 1.0;
                    const double y = -y0 * u * tm1 * tm2 / 6.0 + y1 * tp1 * tm1 * tm2 / 2.0 - yb * tp1 * u * tm2 / 2.0 + y3 * tp1 * u * tm1 / 6.0;
                    double z; if (s.iir) { s.il += (1.0 - s.lb) * (y - s.il); z = s.lg * s.il; } else z = s.lg * ((1.0 - s.lb) * y + s.lb * s.y1); s.yy = s.y1; s.y1 = y;
                    if constexpr (kd == wire) { const double a = s.ap, r1 = a * z + s.x1 - a * s.a1; s.x1 = z; s.a1 = r1; const double r2 = a * r1 + s.x2 - a * s.a2; s.x2 = r1; s.a2 = r2; z = r2; }
                    z = std::clamp (z + s.xm, -2.0, 2.0); if (std::abs (z) < 1.0e-18) z = 0.0; s.b[(size_t) (s.w & mask)] = (float) z; s.w = (s.w + 1) & mask; o = z * 1.25;
                }
                else if constexpr (kd == glass)
                {
                    s.p += s.inc; const double q = bz * .16 * s.m1; for (int h = 0; h < 6; ++h) if (s.g[h] != 0.0) o += s.g[h] * s.q[h] * sine (s.p * s.r[h] + md * .9 / s.r[h] + q); s.m1 = o; o *= .75;
                }
                else
                {
                    if (tw > 0.0 && N > 1) { s.mm += (md - s.mm) * dm; md -= s.mm; }
                    double d = s.inc * (1.0 + s.jit) * (1.0 + md * v.td); s.p += d; if (d < 0.0) d = -d;
                    if (s.p >= 1.0) { s.p = frac (s.p); if (bz > 0.0) s.jit = (v.rng.next() - .5) * .10 * bz * bz; } else if (s.p < 0.0) s.p = frac (s.p);
                    d = std::min (.45, std::max (1.0e-6, d));
                    if constexpr (kd == supersaw)
                    {   // (the outer saws stand left and right of the middle one, as far apart as Width says)
                        double side = 0.0, mid = saw (s.p, d); for (int i = 1; i < 7; ++i) { const double di = d * v.dt[i]; s.u[i] += di; if (s.u[i] >= 1.0) s.u[i] -= 1.0; const double y = saw (s.u[i], di); mid += y * v.sm; side += i & 1 ? y : -y; }
                        if (bz > 0.0) { s.p2 += d * .5; if (s.p2 >= 1.0) s.p2 -= 1.0; mid = mid * (1.0 - .25 * bz) + bz * 1.3 * saw (s.p2, d * .5); }
                        o = mid * .36; side *= .36 * v.sm * v.sw * v.lev; x2[0] += side; x2[1] -= side;
                    }
                    else if constexpr (kd == hardsync)
                    {   // the second saw runs faster and starts again with the first; each step is rounded over the sample before and the one after
                        const double ds = std::min (.45, d * v.sy); double u = s.u[0] + ds, now = 0.0, before = s.late; const bool again = s.p < d; const double t = again ? s.p / d : 0.0;
                        auto step = [&] (double h, double q) { before += h * q * q * .5; now -= h * (1.0 - q) * (1.0 - q) * .5; };
                        if (again) { double end = u - t * ds; if (end >= 1.0) { step (-2.0, std::min (1.0, t + (end - 1.0) / ds)); end -= 1.0; } step (-2.0 * end, t); u = t * ds; }
                        else if (u >= 1.0) { u -= 1.0; step (-2.0, u / ds); }
                        s.u[0] = u; s.late = now + 2.0 * u - 1.0; o = before; if (bz > 0.0) { s.p2 += d * .5; if (s.p2 >= 1.0) s.p2 -= 1.0; o = o * (1.0 - .25 * bz) + bz * .75 * saw (s.p2, d * .5); } o *= .6;
                    }
                    else if constexpr (kd == fmSelf) { s.pm += s.inc; if (s.pm > 1.0) s.pm -= 1.0; const double y = sine (s.p + v.idx2 * sine (s.pm) + (v.idx + bz * .12) * (s.m1 + s.u[0])); s.u[0] = s.m1; s.m1 = y; o = y * .5; }
                    else if constexpr (kd == fmRow)  { s.pm += s.inc; if (s.pm > 1.0) s.pm -= 1.0; s.u[0] += s.inc * v.rq; if (s.u[0] > 1.0) s.u[0] = frac (s.u[0]); const double a = sine (s.u[0] + bz * .22 * s.m1); s.m1 = a; o = sine (s.p + v.idx * sine (s.pm + v.idx2 * a)) * .52; }
                    else if constexpr (kd == fmBell)
                    {
                        s.pm += s.inc * v.rq; if (s.pm > 1.0) s.pm = frac (s.pm); s.u[0] += s.inc * 2.0; if (s.u[0] > 1.0) s.u[0] = frac (s.u[0]); s.u[1] += s.inc * v.rq * 2.53; if (s.u[1] > 1.0) s.u[1] = frac (s.u[1]);
                        const double a = sine (s.pm + bz * .22 * s.m1); s.m1 = a; o = sine (s.p + v.idx * a) * .39 + sine (s.u[0] + v.idx2 * sine (s.u[1])) * .18;
                    }
                    else if constexpr (kd == table) { o = v.set->read (v.pos, s.p, s.lv); if (bz > 0.0) { s.p2 += d * .5; if (s.p2 >= 1.0) s.p2 -= 1.0; o = o * (1.0 - .25 * bz) + bz * .55 * saw (s.p2, d * .5); } }
                    else if constexpr (kd == skein) { s.pm += s.inc * v.rq; if (s.pm > 1.0) s.pm -= 1.0; const double m = sine (s.pm + bz * .22 * s.m1); s.m1 = m; o = sine (s.p + v.idx * m) * .95; }
                    else
                    {
                        o = saw (s.p, d); if constexpr (kd == sinew) if (v.ps > 0.0) o = (o - v.ps * saw (s.p + v.pw, d)) / (1.0 + v.ps * .25);
                        if (bz > 0.0) { s.p2 += d * .5; if (s.p2 >= 1.0) s.p2 -= 1.0; o = o * (1.0 - .25 * bz) + bz * .75 * saw (s.p2, d * .5); }
                        o *= .62;
                    }
                }
                s.o = o; const double e = std::abs (o) * v.amp * v.lev; if (e > shown[k]) shown[k] = e; if (e > v.peak) v.peak = e; x2[0] += o * s.gl; x2[1] += o * s.gr;
            }
            if constexpr (kd == throat)
                for (int c = 0; c < 2; ++c)
                {
                    double a = x2[c] * .12;
                    for (int q = 0; q < 3; ++q) { const double* f = v.fA + q * 4; double* z = v.fm + q * 4 + c * 2; const double bp = f[2] * (z[0] + f[0] * (x2[c] - z[1])), lp = z[1] + f[0] * bp; z[0] = 2.0 * bp - z[0]; z[1] = 2.0 * lp - z[1]; a += bp * f[3]; }
                    x2[c] = a * 1.5;
                }
            for (int c = 0; c < 2; ++c)
            {
                double* l = v.l + c * 4; const double G = v.G, Q = (((l[0] * G + l[1]) * G + l[2]) * G + l[3]) * (1.0 - G); double u = std::tanh ((x2[c] * v.mk - v.res * Q) * v.inv), Y[4]; const double u0 = u;
                for (int h = 0; h < 4; ++h) { const double w = (u - l[h]) * G, y = w + l[h]; l[h] = y + w; u = Y[h] = y; }
                if (p.filter == band) u = 4.2 * (Y[1] - 2.0 * Y[2] + Y[3]); else if (p.filter == high) u = u0 - 4.0 * Y[0] + 6.0 * Y[1] - 4.0 * Y[2] + Y[3];
                t[c] += v.out[c] = u * v.amp;
            }
            if (v.sub > 0.0) { v.sb += v.s[0].inc; if (v.sb > 1.0) v.sb -= 1.0; const double y = sine (v.sb) * v.sub * v.amp; t[0] += y; t[1] += y; }
        }

        Voice voice[kVoices]; Hits knock, land; Yard yard; const float* tab = sineTable(); double sr = 48000.0; int size = 4096, mask = 4095, uid = 0, uiN = 0;
        double envDrive = 0.0; double pop[2] {}, dx[2] {}, dF[2] {}, dc[2] {}, dy[2] {}, popK = .985, avK = .002, dcK = .9975, wm = 0, dm = 0, dr = -1.0, dG = 1.0, dN = 1.0;
    };
}
