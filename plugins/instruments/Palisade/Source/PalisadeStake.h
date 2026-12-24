#pragma once
// Palisade's stake: one object that rings, and the hand on it (plain C++, no JUCE). Stage 1 of docs/PALISADE.md: hide only.
// A stake is a set of ringing modes, each a turning arrow (re, im): turning it faster bends the note and never makes it louder.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace pal
{
    constexpr double kPi = 3.14159265358979323846, kTau = 2.0 * kPi;
    enum Stroke { open = 0, slap, mute, bass, kNumStrokes };

    struct Rng
    {
        std::uint32_t s = 1;
        double u() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s * (1.0 / 4294967296.0); }
        double b() { return u() * 2.0 - 1.0; }
        void seed (std::uint32_t a, std::uint32_t b) { s = (a * 2654435761u) ^ (b * 40503u + 0x9e3779b9u); if (s == 0) s = 1; for (int i = 0; i < 4; ++i) u(); }
    };

    // the drum's own shape
    struct Skin
    {
        double hz = 220;        // the note of an open stroke
        double ring = 0.6;      // seconds until the note has fallen by 60 dB
        double loaded = 0;      // 0 a plain skin, 1 a skin with a loaded middle: its partials stand at 1 2 3 4 5 (tabla)
        double body = 0.5;      // how much the air in the body answers
        double dark = 0.72;      // how much faster the high modes die
        double sag = 0.35;      // semitones a hard blow stretches the skin upwards
        double range = 7;       // semitones a full press bends
        double pressLoss = 1;   // how much a full press also damps
    };

    // the blow. Everything that is negative is taken from the stroke
    struct Blow
    {
        int stroke = open;
        double vel = 0.8;       // 0..1
        double stick = 0;       // 0 a hand, 1 a stick
        double place = -1;      // 0 the middle, 1 the edge
        double choke = 0;       // a finger that rests on the skin and takes the lowest mode away (tabla's "na")
        std::uint32_t take = 1;
    };

    class Stake
    {
    public:
        static constexpr int kTrue = 26, kModes = 72, kFingers = 4, kStep = 16;

        void prepare (double rate) { sr = rate; h = 1.0 / sr; reset(); }
        void reset() { re.fill (0); im.fill (0); for (auto& a : air) a = {}; for (auto& f : finger) f = {}; rest = {}; press = pressTo = 0; energy = 0; k = 0; live = 0; hiss1 = hiss2 = 0; build(); constants(); control(); }
        void setSkin (const Skin& s) { skin = s; build(); constants(); control(); }
        void setPress (double p) { pressTo = std::clamp (p, 0.0, 1.0); }
        bool asleep() const { return live == 0 && ! busy; }

        void strike (const Blow& b)
        {
            static constexpr Touch kTouch[kNumStrokes] = {
                //  place  ms    spread rub   restLow restAll restMs level  patch
                { 0.70, 1.35, 0.9,  0.45,   0.0,    0.0,    0.0, 1.00,  0.085 },     // open: fingers near the edge, off again at once
                { 0.80, 0.18, 0.35, 1.60, 110.0,    0.0,  160.0, 0.50,  0.014 },    // slap: hard and quick, the heel of the hand holds the low modes
                { 0.62, 1.5,  1.2,  0.60,  60.0,   55.0,  220.0, 0.75,  0.09 },     // mute: the hand stays where it fell
                { 0.10, 3.6,  1.6,  0.35,   0.0,    0.0,    0.0, 1.55,  0.30 } };   // bass: the palm in the middle
            dice.seed (b.take, (std::uint32_t) b.stroke + 17u);
            const Touch& t = kTouch[std::clamp (b.stroke, 0, kNumStrokes - 1)];
            const double v = std::clamp (b.vel, 0.02, 1.0), st = std::clamp (b.stick, 0.0, 1.0), at = b.place >= 0 ? b.place : t.place;
            // what the hand finds ringing: the touch itself takes some of it away
            { const float q = (float) std::exp (-0.9 * (1 - 0.6 * st)); for (int i = 0; i < kModes; ++i) { re[i] *= q; im[i] *= q; } }
            const int n = st > 0.5 ? 1 : kFingers;
            const double ms = (t.ms * (1 - st) + 0.55 * st) * std::pow (v, -0.28), patch = t.patch * (1 - st) + 0.05 * st;
            for (int f = 0; f < kFingers; ++f)
            {
                auto& g = finger[f]; g = {}; if (f >= n) continue;
                g.wait = f == 0 ? 0.0 : dice.u() * t.spread * 0.001 * (1.3 - 0.6 * v);
                g.len = ms * 0.001 * (0.9 + 0.2 * dice.u()); g.level = v * v * t.level * (n == 1 ? 1.25 : 1.0 / n * (0.8 + 0.4 * dice.u()) * 1.12); g.rub = t.rub * (1 - st) + 0.12 * st; g.t = 0; g.on = true;
                const double r = std::clamp (at + dice.b() * 0.05, 0.02, 0.97), a = (f - 1.5) * 0.16 / std::max (0.25, at) + dice.b() * 0.05;
                for (int i = 0; i < kModes; ++i)
                {
                    const auto& s = shape[i];
                    double w = i < kTrue ? bessel (s.m, s.j * r) * std::cos (s.m * a) * s.norm : 0.55 * std::sin (s.j * r + s.turn) * std::cos (s.m * a + s.turn);
                    w *= std::exp (-(s.j * patch) * (s.j * patch) * 0.5);                               // a wide hand cannot move what is smaller than itself
                    g.w[i] = (float) w;
                }
            }
            rest.low = t.restLow * (1 - st); rest.all = t.restAll * (1 - st) + (b.stroke == mute ? 40 * st : 0); rest.left = t.restMs * 0.001; if (st > 0 && b.stroke == mute) rest.left = 0.2;
            choke = std::clamp (b.choke, 0.0, 1.0); hitV = v; busy = dirty = true; live = kModes; control();
        }

        double process()
        {
            if (asleep()) { slide(); return 0.0; }
            if (++k >= kStep) { k = 0; control(); }
            // the hand
            double in[kFingers] {}; bool any = false; double air0 = 0.0;
            for (int f = 0; f < kFingers; ++f)
            {
                auto& g = finger[f]; if (! g.on) continue; any = true;
                if (g.wait > 0) { g.wait -= h; continue; }
                const double u = g.t / g.len, longer = g.len * 1.5 + 0.0018, uu = g.t / longer; g.t += h;
                if (uu >= 1.0) { g.on = false; continue; }
                const double push = u < 1.0 ? std::sin (kPi * u) * std::sin (kPi * std::sqrt (u)) * 1.45 / (g.len * 1000.0) : 0.0;
                const double nz = dice.b() * scaleNoise, env = uu < 0.12 ? uu / 0.12 : (1 - uu) * (1 - uu) * 1.29;
                in[f] = g.level * (push + g.rub * env * nz * 0.42); air0 += g.level * g.rub * env * nz;
            }
            busy = any;
            float push[kModes]; if (any) { for (int i = 0; i < live; ++i) push[i] = 0; for (int q = 0; q < kFingers; ++q) if (in[q] != 0.0) { const float a = (float) (in[q] * msScale); const float* w = finger[q].w.data(); for (int i = 0; i < live; ++i) push[i] += a * w[i]; } }
            // eight at a time, so that the compiler can work on them side by side. c is kept as the small distance from 1: a float is exact enough that way
            float sum[8] {}; const float low0 = re[0] * out[0] + re[1] * out[1];
            for (int b = 0; b < live; b += 8)
            {
                float *x = &re[(size_t) b], *z = &im[(size_t) b]; const float *cc = &c[(size_t) b], *ss = &sn[(size_t) b], *o = &out[(size_t) b]; float nx[8], nz[8];
                for (int i = 0; i < 8; ++i) { nx[i] = x[i] + (x[i] * cc[i] - z[i] * ss[i]); nz[i] = z[i] + (x[i] * ss[i] + z[i] * cc[i]); }
                if (any) for (int i = 0; i < 8; ++i) nx[i] += push[b + i];
                for (int i = 0; i < 8; ++i) { x[i] = nx[i]; z[i] = nz[i]; sum[i] += nx[i] * o[i]; }
            }
            const double y = (double) ((sum[0] + sum[1]) + (sum[2] + sum[3])) + (double) ((sum[4] + sum[5]) + (sum[6] + sum[7])), low = low0;
            // the air and the wood of the body: three broad, fixed resonances that do not follow the note
            double bd = 0.0; for (auto& a : air) { const double re = a.re * a.c - a.im * a.s + y * a.g, im = a.re * a.s + a.im * a.c; a.re = re; a.im = im; bd += re; }
            // the sound of skin on skin, in the air
            hiss1 += (air0 - hiss1) * hissHi; hiss2 += (hiss1 - hiss2) * hissLo; const double hs = hiss1 - hiss2;
            energy += (low * low - energy) * eCoef;
            const double all = y + bd * skin.body + hs * 0.6; return std::isfinite (all) ? all * kLevel : (reset(), 0.0);
        }

        double noteNow() const { return skin.hz * std::exp2 (bend / 12.0); }

    private:
        struct Touch { double place, ms, spread, rub, restLow, restAll, restMs, level, patch; };
        struct Shape { int m = 0; double j = 1, norm = 1, turn = 0; };
        static constexpr double kLevel = 0.03;
        struct Air { double re = 0, im = 0, c = 1, s = 0, g = 0; };
        struct Finger { bool on = false; double t = 0, len = 0.001, wait = 0, level = 0, rub = 0; std::array<float, kModes> w {}; };
        struct Rest { double low = 0, all = 0, left = 0; };

        static double bessel (int m, double x)   // (std::cyl_bessel_j is missing on macOS)
        { double s = 0; constexpr int n = 40; for (int i = 0; i < n; ++i) { const double t = kPi * (i + 0.5) / n; s += std::cos (m * t - x * std::sin (t)); } return s / n; }

        void build()
        {
            // the modes of a round skin: circles, and the zeros of the Bessel functions; and where a loaded middle moves them to
            struct Z { int m; double j, load; };
            static constexpr Z z[kTrue] = { { 0, 2.405, 1.0 }, { 1, 3.832, 2.0 }, { 2, 5.136, 3.0 }, { 0, 5.520, 3.01 }, { 3, 6.380, 4.0 }, { 1, 7.016, 4.02 }, { 4, 7.588, 5.0 }, { 2, 8.417, 5.03 }, { 0, 8.654, 5.06 }, { 5, 8.771, 6.02 },
                { 3, 9.761, 6.09 }, { 6, 9.936, 7.05 }, { 1, 10.173, 7.0 }, { 4, 11.065, 7.2 }, { 7, 11.086, 8.1 }, { 2, 11.620, 8.0 }, { 0, 11.792, 8.2 }, { 8, 12.225, 9.2 }, { 5, 12.339, 8.6 }, { 3, 13.015, 9.1 }, { 1, 13.324, 9.4 },
                { 9, 13.354, 10.2 }, { 6, 13.589, 9.8 }, { 4, 14.373, 10.5 }, { 2, 14.796, 10.8 }, { 0, 14.931, 11.0 } };
            Rng r; r.seed (77, 5); const double L = std::clamp (skin.loaded, 0.0, 1.0);
            for (int i = 0; i < kModes; ++i)
            {
                double plain, load; auto& s = shape[i];
                if (i < kTrue) { s.m = z[i].m; s.j = z[i].j; s.turn = 0; plain = i == 0 ? 0.52 : s.j / 3.832; load = z[i].load; s.norm = 1.0 / std::abs (bessel (s.m + 1, s.j)) * (s.m == 0 ? 0.40 : 0.56); }
                else { const double u = (i - kTrue + 0.5 * r.u()) / (kModes - kTrue); s.j = 15.2 * std::pow (5.2, u); s.m = (int) (r.u() * 12); s.turn = r.u() * kTau; plain = s.j / 3.832; load = 11.2 * std::pow (4.6, u); }
                ratio[i] = std::exp (std::log (plain) * (1 - L) + std::log (load) * L);
            }
        }
        void slide() { press += (pressTo - press) * (1.0 - std::exp (-h / 0.012)); }

        void control()
        {
            const double H = kStep * h; press += (pressTo - press) * (1.0 - std::exp (-H / 0.012)); if (rest.left > 0) { rest.left -= H; if (rest.left <= 0) rest = {}; }
            bend = press * skin.range + skin.sag * std::min (1.0, energy * 0.02);
            // the modes are only worked out again when the note, the hand or a new blow has changed them, and only those that still ring
            const bool moved = std::abs (bend - bendWas) > 0.002 || std::abs (press - pressWas) > 0.0005 || rest.all != restWas || dirty;
            if (moved)
            {
                bendWas = bend; pressWas = press; restWas = rest.all; dirty = false; const double f0 = skin.hz * std::exp2 (bend / 12.0), top = std::min (sr * 0.45, 17000.0);
                for (int i = 0; i < std::max (live, busy ? kModes : 0); ++i)
                {
                    const double q = ratio[i], f = f0 * q; const bool fits = f < top; if (! fits) { re[i] = im[i] = c[i] = sn[i] = 0; c[i] = -1; continue; }
                    const double lf = f / 620.0, lowly = 1.0 / (1.0 + lf * lf * lf * lf);
                    double loss = lose[i] + rest.all + rest.low * lowly + press * skin.pressLoss * (1.5 + 2.0 * std::min (q, 6.0)); if (i == 0) loss += choke * 90.0;
                    const double g = std::exp (-loss * h), w = kTau * f * h, hs = std::sin (0.5 * w); sn[i] = (float) (g * std::sin (w)); c[i] = (float) ((g - 1.0) - 2.0 * g * hs * hs);
                }
            }
            int last = busy ? kModes : live; if (! busy) while (last > 0 && re[last - 1] * re[last - 1] + im[last - 1] * im[last - 1] < 1.0e-7f) { --last; re[last] = im[last] = 0; }
            live = (last + 7) / 8 * 8;
        }
        void constants()   // what neither the note nor the hand changes
        {
            const double L = std::clamp (skin.loaded, 0.0, 1.0); dirty = true;
            for (int i = 0; i < kModes; ++i)
            {
                const double q = ratio[i]; double t60 = skin.ring * std::pow (std::max (q, 0.6), -(1.15 - 0.35 * L) * skin.dark); if (shape[i].m == 0 && i < kTrue) t60 *= 0.62 + 0.38 * L;     // round modes push the most air, and tire first
                lose[i] = 6.91 / std::max (0.004, t60);
                out[i] = (float) (i == 0 ? 0.75 + 0.9 * skin.body : std::pow (q, 0.5) * (i > 3 && (i * 7 % 5) < 2 ? -1.0 : 1.0));   // (small things radiate better; where one listens turns some of them round)
            }
            msScale = 48000.0 * h; scaleNoise = std::sqrt (sr / 48000.0); eCoef = 1.0 - std::exp (-h / 0.004); hissHi = 1.0 - std::exp (-kTau * std::min (5200.0, sr * 0.4) * h); hissLo = 1.0 - std::exp (-kTau * 1300.0 * h);
            static constexpr double hz[3] = { 175, 430, 1080 }, wide[3] = { 60, 130, 420 }, much[3] = { 0.55, 0.40, 0.28 };
            for (int i = 0; i < 3; ++i) { auto& a = air[i]; const double g = std::exp (-kPi * wide[i] * h), w = kTau * hz[i] * h; a.c = g * std::cos (w); a.s = g * std::sin (w); a.g = (1 - g) * much[i] * 2.0; }
        }

        double sr = 48000, h = 1.0 / 48000; Skin skin; alignas (32) std::array<float, kModes> re {}, im {}, c {}, sn {}, out {}; std::array<Shape, kModes> shape; std::array<double, kModes> ratio {}; std::array<Air, 3> air; std::array<Finger, kFingers> finger;
        std::array<double, kModes> lose {}; double bendWas = 0, pressWas = 0, restWas = 0; bool dirty = true; Rest rest; Rng dice; double press = 0, pressTo = 0, energy = 0, bend = 0, choke = 0, hitV = 0, msScale = 1, scaleNoise = 1, eCoef = 0, hissHi = 0, hissLo = 0, hiss1 = 0, hiss2 = 0; int k = 0, live = 0; bool busy = false;
    };
}
