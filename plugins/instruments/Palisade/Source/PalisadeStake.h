#pragma once
// Palisade's stake: one object that rings, and the hand on it (plain C++, no JUCE). Stages 1 and 2 of docs/PALISADE.md.
// A stake is a set of ringing modes, each a turning arrow (re, im): turning it faster bends the note and never makes it louder.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace pal
{
    constexpr double kPi = 3.14159265358979323846, kTau = 2.0 * kPi;
    enum Material { hide = 0, wood, iron, bamboo, tongue, circuit, kNumMaterials };
    enum Stroke { open = 0, slap, mute, bass, kNumStrokes };

    struct Rng
    {
        std::uint32_t s = 1;
        double u() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s * (1.0 / 4294967296.0); }
        double b() { return u() * 2.0 - 1.0; }
        void seed (std::uint32_t a, std::uint32_t b) { s = (a * 2654435761u) ^ (b * 40503u + 0x9e3779b9u); if (s == 0) s = 1; for (int i = 0; i < 4; ++i) u(); }
    };

    // the stake's own shape
    struct Skin
    {
        int material = hide;
        double shape = 0;       // wood: a plain bar to a tuned one. Iron: a cowbell to a bell. Bamboo: a tube to a jar. Tongue: a kalimba to a tongue drum. Circuit: a conga, a cowbell, a zap
        double buzz = 0;        // something loose that rattles on it
        double hz = 220;        // the note of an open stroke
        double ring = 0.6;      // seconds until the note has fallen by 60 dB
        double loaded = 0;      // 0 a plain skin, 1 a skin with a loaded middle: its partials stand at 1 2 3 4 5 (tabla)
        double body = 0.5;      // how much the air in the body answers
        double dark = 0.72;      // how much faster the high modes die
        double sag = 0.35;      // semitones a hard blow stretches the skin upwards
        double lean = 0;        // -1 the hand moves towards the middle, 1 towards the edge
        double range = 7;       // semitones a full press bends
        double pressLoss = 1;   // how much a full press also damps
        bool sameShape (const Skin& o) const { return material == o.material && shape == o.shape && loaded == o.loaded; }
        bool operator== (const Skin& o) const { return sameShape (o) && buzz == o.buzz && hz == o.hz && ring == o.ring && body == o.body && dark == o.dark && sag == o.sag && lean == o.lean && range == o.range && pressLoss == o.pressLoss; }
    };

    // the blow. Everything that is negative is taken from the stroke
    struct Blow
    {
        int stroke = open;
        double vel = 0.8;       // 0..1
        double stick = 0;       // 0 a hand, 1 a stick
        double soft = 1;        // how much longer than usual it stays: 3 is a felt mallet
        double place = -1;      // 0 the middle, 1 the edge
        double choke = 0;       // a finger that rests on the skin and takes the lowest mode away (tabla's "na")
        std::uint32_t take = 1;
    };

    class Stake
    {
    public:
        static constexpr int kTrue = 26, kModes = 72, kFingers = 4, kStep = 16;

        void prepare (double rate) { sr = rate; h = 1.0 / sr; reset(); }
        void reset() { re.fill (0); im.fill (0); for (auto& a : air) a = {}; for (auto& f : finger) f = {}; rest = {}; press = pressTo = 0; energy = 0; k = 0; live = 0; hiss1 = hiss2 = buzz1 = buzz2 = 0; fmAmp = 0; ph1 = ph2 = 0; last = resid = 0; mend = false; rattle.seed (5, 5); build(); constants(); control(); }
        void setSkin (const Skin& s) { if (s == skin) return; const bool same = s.sameShape (skin); skin = s; if (! same) build(); constants(); refresh(); }
        const Skin& skinNow() const { return skin; }
        double loudness() const { double e = 0; for (size_t i = 0; i < 16; ++i) e += (double) ((re[i] * re[i] + im[i] * im[i]) * out[i] * out[i]); return std::sqrt (e + fmAmp * fmAmp) * kLevel; }
        void setPress (double p) { pressTo = std::clamp (p, 0.0, 1.0); }
        bool asleep() const { return live == 0 && ! busy && fmAmp <= 1.0e-4; }

        void strike (const Blow& b)
        {
            static constexpr Touch kTouch[kNumStrokes] = {
                //  place  ms    spread rub   restLow restAll restMs level  patch
                { 0.70, 1.35, 0.9,  0.45,   0.0,    0.0,    0.0, 1.00,  0.085 },     // open: fingers near the edge, off again at once
                { 0.80, 0.18, 0.35, 1.60, 110.0,    0.0,  160.0, 0.50,  0.014 },    // slap: hard and quick, the heel of the hand holds the low modes
                { 0.62, 1.5,  1.2,  0.60,  60.0,   55.0,  220.0, 0.75,  0.09 },     // mute: the hand stays where it fell
                { 0.10, 3.6,  1.6,  0.35,   0.0,    0.0,    0.0, 1.55,  0.30 } };   // bass: the palm in the middle
            static constexpr Touch kHard[kNumStrokes] = {
                { 0.30, 1.00, 0.5,  0.30,   0.0,    0.0,    0.0, 1.00,  0.05 },     // open
                { 0.50, 0.50, 0.3,  0.90,   0.0,    6.0,   60.0, 0.85,  0.02 },     // on the edge
                { 0.30, 1.20, 0.6,  0.45,   0.0,   75.0,  260.0, 0.85,  0.06 },     // held
                { 0.06, 2.20, 0.8,  0.20,   0.0,    0.0,    0.0, 1.15,  0.12 } };   // flat, in the middle
            static constexpr double kTilt[kNumStrokes] = { 0.0, 0.7, 0.0, -0.5 };                                      // the edge wakes the small modes, the middle the large ones
            static constexpr double kGives[kNumMaterials] = { 1.0, 0.42, 0.30, 0.80, 0.70, 1.0 };                       // a hard thing throws the hand back sooner
            dice.seed (b.take, (std::uint32_t) b.stroke + 17u); const int mat = std::clamp (skin.material, 0, kNumMaterials - 1), stroke = std::clamp (b.stroke, 0, kNumStrokes - 1);
            const Touch& t = (mat == hide ? kTouch : kHard)[stroke];
            const double v = std::clamp (b.vel, 0.02, 1.0), st = std::clamp (b.stick, 0.0, 1.0), at = std::clamp ((b.place >= 0 ? b.place : t.place) + 0.3 * skin.lean, 0.02, 0.97);
            // what the hand finds ringing: the touch itself takes some of it away. That happens at once, so the step it makes in the sound is faded out (mend)
            if (! asleep()) mend = true;
            { const float q = (float) std::exp (-0.9 * (1 - 0.6 * st)); for (size_t i = 0; i < kModes; ++i) { re[i] *= q; im[i] *= q; } }
            const int n = st > 0.5 ? 1 : kFingers;
            const double ms = (t.ms * (1 - st) + 0.55 * st) * kGives[mat] * std::clamp (b.soft, 0.3, 8.0) * std::pow (v, -0.28), patch = t.patch * (1 - st) + 0.05 * st;
            for (int f = 0; f < kFingers; ++f)
            {
                auto& g = finger[f]; g = {}; if (f >= n) continue;
                g.wait = f == 0 ? 0.0 : dice.u() * t.spread * 0.001 * (1.3 - 0.6 * v);
                g.len = ms * 0.001 * (0.9 + 0.2 * dice.u()); g.level = v * v * t.level * (n == 1 ? 1.25 : 1.0 / n * (0.8 + 0.4 * dice.u()) * 1.12); g.rub = t.rub * (1 - st) + 0.12 * st; g.t = 0; g.on = true;
                const double r = std::clamp (at + dice.b() * 0.05, 0.02, 0.97), a = (f - 1.5) * 0.16 / std::max (0.25, at) + dice.b() * 0.05;
                if (mat != hide) for (int i = 0; i < kModes; ++i)
                {
                    const auto& s = shape[i]; double w = i >= count ? 0.0 : s.m == 0 ? std::cos (s.j * r * 0.5 + s.turn) : s.m == 1 ? std::sin (s.j * r * 0.5 + s.turn) : s.m == 2 ? (0.55 + 0.45 * r * r) * (0.85 + 0.15 * std::cos (s.j * (1 - r))) : 0.8 + 0.2 * std::cos (s.j * r + s.turn);
                    if (i < count) w *= std::pow (ratio[i], kTilt[stroke] + 0.6 * skin.lean) * (i == 0 && stroke == slap ? 0.5 : 1.0) * (mat == tongue && stroke == slap ? 0.4 : 1.0);
                    g.w[i] = (float) (w * s.norm * std::exp (-(s.j * patch) * (s.j * patch) * 0.12));
                }
                else for (int i = 0; i < kModes; ++i)
                {
                    const auto& s = shape[i];
                    double w = i < kTrue ? bessel (s.m, s.j * r) * std::cos (s.m * a) * s.norm : 0.55 * std::sin (s.j * r + s.turn) * std::cos (s.m * a + s.turn);
                    w *= std::exp (-(s.j * patch) * (s.j * patch) * 0.5);                               // a wide hand cannot move what is smaller than itself
                    g.w[i] = (float) w;
                }
            }
            rest.low = t.restLow * (1 - st); rest.all = t.restAll * (1 - st) + (b.stroke == mute ? 40 * st : 0); rest.left = t.restMs * 0.001; if (st > 0 && b.stroke == mute) rest.left = 0.2;
            choke = std::clamp (b.choke, 0.0, 1.0); busy = dirty = true; live = kModes; if (mat == circuit) wire (stroke, v); refresh();
        }

        double process() { float y; render (&y, nullptr, 1); return (double) y * kLevel; }
        static constexpr double kLevel = 0.03;

        // adds nothing, writes n samples (before kLevel). rail: what the other stakes send through the wood they stand in. Any split into blocks gives the same
        void render (float* y, const float* rail, int n)
        {
            while (n > 0)
            {
                if (k == 0) { hears = rail != nullptr; control(); }
                const int c1 = std::min (n, kStep - k); piece (y, hears ? rail : nullptr, c1); k = (k + c1) % kStep; y += c1; n -= c1; if (rail != nullptr) rail += c1;
            }
        }

        double noteNow() const { return skin.hz * std::exp2 (bend / 12.0); }

    private:
        void piece (float* y, const float* rail, int n)
        {
            if (asleep() && rail == nullptr) { for (int t = 0; t < n; ++t) y[t] = 0; last = resid = 0; return; }
            float in[kFingers][kStep], air0[kStep]; const bool any = busy;
            if (any)
            {
                for (int t = 0; t < n; ++t)
                {
                    double a = 0.0;
                    for (int f = 0; f < kFingers; ++f)
                    {
                        auto& g = finger[f]; in[f][t] = 0; if (! g.on) continue;
                        if (g.wait > 0) { g.wait -= h; continue; }
                        const double u = g.t / g.len, longer = g.len * 1.5 + 0.0018, uu = g.t / longer; g.t += h;
                        if (uu >= 1.0) { g.on = false; continue; }
                        const double push = u < 1.0 ? std::sin (kPi * u) * std::sin (kPi * std::sqrt (u)) * 1.45 / (g.len * 1000.0) : 0.0;
                        const double nz = dice.b() * scaleNoise, env = uu < 0.12 ? uu / 0.12 : (1 - uu) * (1 - uu) * 1.29;
                        in[f][t] = (float) (g.level * (push + g.rub * env * nz * 0.42) * msScale); a += g.level * g.rub * env * nz;
                    }
                    air0[t] = (float) a;
                }
                busy = false; for (const auto& g : finger) busy = busy || g.on;
            }
            // the modes, eight side by side and up to sixteen samples at a time. c is kept as the small distance from 1: a float is exact enough that way
            float acc[kStep][8]; for (int t = 0; t < n; ++t) for (float& x : acc[t]) x = 0;
            for (size_t b = 0; b < (size_t) live; b += 8)
            {
                float x[8], z[8], cc[8], ss[8], o[8]; for (size_t i = 0; i < 8; ++i) { x[i] = re[b + i]; z[i] = im[b + i]; cc[i] = c[b + i]; ss[i] = sn[b + i]; o[i] = out[b + i]; }
                for (int t = 0; t < n; ++t)
                {
                    float nx[8], nz[8]; for (int i = 0; i < 8; ++i) { nx[i] = x[i] + (x[i] * cc[i] - z[i] * ss[i]); nz[i] = z[i] + (x[i] * ss[i] + z[i] * cc[i]); }
                    if (any) for (int q = 0; q < kFingers; ++q) if (in[q][t] != 0.0f) { const float a = in[q][t]; const float* w = &finger[q].w[b]; for (int i = 0; i < 8; ++i) nx[i] += a * w[i]; }
                    if (b == 0 && rail != nullptr) for (int i = 0; i < 8; ++i) nx[i] += rail[t] * hear[(size_t) i];
                    for (int i = 0; i < 8; ++i) { x[i] = nx[i]; z[i] = nz[i]; acc[t][i] += nx[i] * o[i]; }
                }
                for (size_t i = 0; i < 8; ++i) { re[b + i] = x[i]; im[b + i] = z[i]; }
            }
            for (int t = 0; t < n; ++t)
            {
                const float* a = acc[t]; double v = (double) ((a[0] + a[1]) + (a[2] + a[3])) + (double) ((a[4] + a[5]) + (a[6] + a[7]));
                if (fmAmp > 1.0e-4) v += fm();
                // the air and the walls of the body: three broad resonances
                double bd = 0.0; if (skin.body > 0) for (auto& r : air) { const double p = r.re * r.c - r.im * r.s + v * r.g, q = r.re * r.s + r.im * r.c; r.re = p; r.im = q; bd += p; }
                // the sound of skin on skin, in the air
                hiss1 += ((any ? (double) air0[t] : 0.0) - hiss1) * hissHi; hiss2 += (hiss1 - hiss2) * hissLo;
                double all = v + bd * skin.body + (hiss1 - hiss2) * 0.6;
                if (skin.buzz > 0)   // it lifts off when the stake moves enough, and rattles at every swing
                { const double lift = std::max (0.0, std::abs (v) - 1.2), nz = rattle.b() * scaleNoise * std::min (lift, 9.0); buzz1 += (nz - buzz1) * buzzHi; buzz2 += (buzz1 - buzz2) * buzzLo; all += (buzz1 - buzz2) * skin.buzz * 0.9; }
                if (mend) { resid = last - all; mend = false; }
                all += resid; resid *= residKeep; last = all;
                y[t] = (float) all;
            }
            if (! std::isfinite (y[n - 1])) { const int was = k; reset(); k = was; for (int t = 0; t < n; ++t) y[t] = 0; }
        }

        // the circuit: one oscillator bends another, and both the bending and the pitch fall after the blow
        void wire (int stroke, double v)
        {
            const double s = std::clamp (skin.shape, 0.0, 1.0) * 2.0; auto mix = [s] (double a, double b, double c0) { return s < 1 ? a + (b - a) * s : b + (c0 - b) * (s - 1); };
            static constexpr double lasts[4] = { 1.0, 0.4, 0.16, 1.2 }, sharper[4] = { 1.0, 2.2, 0.8, 0.5 };
            fmRatio = mix (1.41, 1.483, 2.0); fmIndex = mix (1.1, 1.7, 3.6) * sharper[stroke] * (0.5 + 0.7 * v); fmSweep = mix (0.45, 0.0, 3.4); fmFall = std::exp (-h / mix (0.016, 0.01, 0.045));
            fmGoal = v * v * 56.0 * (stroke == slap ? 0.8 : 1.0); fmDown = stroke == bass ? 0.5 : 1.0; fmAmp = std::max (fmAmp, 0.001); const double secs = std::max (0.02, skin.ring * lasts[stroke]); fmLose = 6.91 / secs; fmIdxFall = std::exp (-h * 6.91 / (secs * 0.45)); fmRise = true;
        }
        double fm()
        {
            if (fmRise) { fmAmp += (fmGoal * 1.05 - fmAmp) * fmAtt; if (fmAmp >= fmGoal) fmRise = false; } else fmAmp *= fmKeep;
            const double f = noteHz * fmDown * std::exp2 (fmSweep), room = std::max (0.0, (sr * 0.42 - f) / (f * fmRatio) - 1.0);        // (never so bent that it folds back)
            ph1 += f * h; ph2 += f * fmRatio * h; ph1 -= std::floor (ph1); ph2 -= std::floor (ph2); fmSweep *= fmFall; fmIndex *= fmIdxFall;
            return fmAmp * std::sin (kTau * ph1 + std::min (fmIndex, room) * std::sin (kTau * ph2));
        }

        struct Touch { double place, ms, spread, rub, restLow, restAll, restMs, level, patch; };
        struct Shape { int m = 0; double j = 1, norm = 1, turn = 0; };
        struct Air { double re = 0, im = 0, c = 1, s = 0, g = 0; };
        struct Finger { bool on = false; double t = 0, len = 0.001, wait = 0, level = 0, rub = 0; std::array<float, kModes> w {}; };
        struct Rest { double low = 0, all = 0, left = 0; };

        static double bessel (int m, double x)   // (std::cyl_bessel_j is missing on macOS)
        { double s = 0; constexpr int n = 40; for (int i = 0; i < n; ++i) { const double t = kPi * (i + 0.5) / n; s += std::cos (m * t - x * std::sin (t)); } return s / n; }

        void buildHard()
        {
            struct Z { double plain, other, level; int m; };
            // wood: a free bar (1 2.76 5.40 8.93), or one cut under the middle until its modes agree (1 4 10); then its twisting
            static constexpr Z kWood[10] = { { 1, 1, 1, 0 }, { 2.756, 4, 0.75, 1 }, { 5.404, 9.9, 0.5, 0 }, { 8.933, 16.4, 0.35, 1 }, { 1.87, 2.63, 0.22, 1 }, { 3.72, 5.4, 0.18, 0 }, { 5.95, 7.7, 0.14, 1 }, { 13.34, 23, 0.25, 0 }, { 18.64, 30, 0.18, 1 }, { 7.6, 12.5, 0.12, 0 } };
            // iron: two strong uneven ones and a clang; or a bell with its hum, minor third, fifth and octave
            static constexpr Z kIron[16] = { { 1, 1, 1, 3 }, { 1.504, 0.5, 0.85, 3 }, { 2.36, 1.2, 0.45, 3 }, { 2.98, 1.503, 0.42, 3 }, { 3.71, 2.0, 0.40, 3 }, { 4.55, 2.61, 0.30, 0 }, { 5.62, 3.01, 0.34, 1 }, { 6.27, 4.1, 0.22, 0 },
                { 7.4, 5.35, 0.26, 1 }, { 8.5, 6.6, 0.2, 0 }, { 9.7, 8.2, 0.22, 1 }, { 11.2, 9.7, 0.16, 0 }, { 12.9, 11.5, 0.16, 1 }, { 14.6, 13.2, 0.12, 0 }, { 16.8, 15.4, 0.12, 1 }, { 19.3, 17.7, 0.1, 0 } };
            // bamboo: the air in a tube shut at one end (1 3 5) and the wall; or a jar, whose air has one note
            static constexpr Z kBamboo[10] = { { 1, 1, 1, 3 }, { 3.02, 5.1, 0.32, 3 }, { 5.06, 9.4, 0.16, 3 }, { 2.31, 2.7, 0.24, 0 }, { 4.21, 6.3, 0.22, 1 }, { 6.73, 7.6, 0.2, 0 }, { 8.9, 11.2, 0.15, 1 }, { 11.4, 13.9, 0.12, 0 }, { 14.9, 17, 0.09, 1 }, { 1.52, 1.61, 0.12, 1 } };
            // tongue: a bar held at one end (1 6.27 17.5), or a steel tongue cut until it has an octave and a twelfth
            static constexpr Z kTongue[8] = { { 1, 1, 1, 2 }, { 6.27, 2.0, 0.95, 2 }, { 17.55, 3.0, 0.50, 2 }, { 34.4, 5.4, 0.2, 2 }, { 9.8, 6.9, 0.10, 0 }, { 2.92, 4.2, 0.05, 1 }, { 13.1, 9.3, 0.08, 0 }, { 22.6, 12.6, 0.06, 1 } };
            const Z* z = skin.material == wood ? kWood : skin.material == iron ? kIron : skin.material == bamboo ? kBamboo : kTongue; const int n = skin.material == wood ? 10 : skin.material == iron ? 16 : skin.material == bamboo ? 10 : 8;
            static constexpr double kLoud[kNumMaterials] = { 1, 1.0, 0.8, 1.9, 2.9, 0 }; count = skin.material == circuit ? 0 : skin.material == iron ? 32 : 24; const double S = std::clamp (skin.shape, 0.0, 1.0), loud = kLoud[skin.material]; Rng r; r.seed (31, (std::uint32_t) skin.material);
            for (int i = 0; i < kModes; ++i)
            {
                auto& s = shape[i]; s = {}; if (i >= count) { ratio[i] = 1000; s.norm = 0; continue; }
                if (i < n) { ratio[i] = std::exp (std::log (z[i].plain) * (1 - S) + std::log (z[i].other) * S); s.m = z[i].m; s.norm = z[i].level; s.turn = 0; }
                else { const double u = (i - n + r.u()) / (count - n); ratio[i] = 6.0 * std::pow (7.0, u); s.m = r.u() < 0.5 ? 0 : 1; s.turn = r.u() * kTau; s.norm = (skin.material == iron ? 0.13 : 0.10) * (1 - 0.5 * u); }
                s.j = kPi * 1.5 * std::sqrt (ratio[i]); s.norm *= loud;
            }
        }
        void build()
        {
            if (skin.material != hide) { buildHard(); return; }
            count = kModes;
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

        void control()
        {
            const double H = kStep * h; press += (pressTo - press) * (1.0 - std::exp (-H / 0.012)); if (rest.left > 0) { rest.left -= H; if (rest.left <= 0) rest = {}; }
            { double e = 0; for (size_t i = 0; i < 2; ++i) e += 0.5 * (double) ((re[i] * re[i] + im[i] * im[i]) * out[i] * out[i]); energy += (e - energy) * eCoef; }
            if (std::abs (pressTo - press) < 1.0e-5) press = pressTo;
            refresh();
        }
        void refresh()
        {
            bend = press * skin.range + (skin.material == hide ? skin.sag * std::min (1.0, energy * 0.02) : 0.0); noteHz = skin.hz * std::exp2 (bend / 12.0);
            if (fmAmp > 1.0e-4) fmKeep = std::exp (-h * (fmLose + press * skin.pressLoss * 3.5)); else fmAmp = 0;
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
            const int was = live; live = std::max ((last + 7) / 8 * 8, hears && count > 0 ? 8 : 0); if (live > was) { dirty = true; refresh(); }
        }
        void constants()   // what neither the note nor the hand changes
        {
            const double L = std::clamp (skin.loaded, 0.0, 1.0); dirty = true;
            for (int i = 0; i < kModes; ++i)
            {
                static constexpr double kTires[kNumMaterials] = { 0, 1.30, 0.80, 1.15, 0.85, 1 }; const double q = ratio[i]; double t60 = skin.ring * std::pow (std::max (q, 0.6), -(skin.material != hide ? kTires[skin.material] : 1.15 - 0.35 * L) * skin.dark); if (skin.material == hide && shape[i].m == 0 && i < kTrue) t60 *= 0.62 + 0.38 * L;     // round modes push the most air, and tire first
                lose[i] = 6.91 / std::max (0.004, t60);
                out[i] = (float) (skin.material != hide ? (i >= count ? 0.0 : std::pow (q, 0.25) * (i > 2 && (i * 7 % 5) < 2 ? -1.0 : 1.0)) : i == 0 ? 0.75 + 0.9 * skin.body : std::pow (q, 0.5) * (i > 3 && (i * 7 % 5) < 2 ? -1.0 : 1.0));   // (small things radiate better; where one listens turns some of them round)
            }
            residKeep = std::exp (-h / 0.0015); msScale = 48000.0 * h; scaleNoise = std::sqrt (sr / 48000.0); eCoef = 1.0 - std::exp (-kStep * h / 0.004); fmAtt = 1.0 - std::exp (-h / 0.0007); buzzHi = 1.0 - std::exp (-kTau * std::min (7000.0, sr * 0.4) * h); buzzLo = 1.0 - std::exp (-kTau * 1900.0 * h);
            for (size_t i = 0; i < 8; ++i) hear[i] = out[i] != 0.0f ? (float) (lose[i] * h / std::abs (out[i])) : 0.0f;     // (so that a mode which agrees ends up as loud as what it hears, times the rail) hissHi = 1.0 - std::exp (-kTau * std::min (5200.0, sr * 0.4) * h); hissLo = 1.0 - std::exp (-kTau * 1300.0 * h);
            // hide and tongue have a box with places of its own; wood a hollow near its note; a jar and iron have little
            static constexpr double hz[3] = { 175, 430, 1080 }, box[3] = { 230, 510, 1240 }, hollow[3] = { 0.98, 1.62, 3.3 }, wide[3] = { 60, 130, 420 }, much[3] = { 0.55, 0.40, 0.28 };
            for (int i = 0; i < 3; ++i) { auto& a = air[(size_t) i]; const bool own = skin.material == wood || skin.material == bamboo || skin.material == iron; const double f = std::min (sr * 0.4, own ? skin.hz * hollow[i] : skin.material == tongue ? box[i] : hz[i]), g = std::exp (-kPi * (own ? f * 0.16 : wide[i]) * h), w = kTau * f * h; a.c = g * std::cos (w); a.s = g * std::sin (w); a.g = (1 - g) * much[i] * 2.0; }
        }

        double sr = 48000, h = 1.0 / 48000; Skin skin; alignas (32) std::array<float, kModes> re {}, im {}, c {}, sn {}, out {}; std::array<Shape, kModes> shape; std::array<double, kModes> ratio {}; std::array<Air, 3> air; std::array<Finger, kFingers> finger;
        std::array<double, kModes> lose {}; double bendWas = 0, pressWas = 0, restWas = 0; bool dirty = true; Rest rest; Rng dice; double press = 0, pressTo = 0, energy = 0, bend = 0, choke = 0, noteHz = 220, msScale = 1, scaleNoise = 1, eCoef = 0, hissHi = 0, hissLo = 0, hiss1 = 0, hiss2 = 0; int k = 0, live = 0, count = kModes; bool busy = false, hears = false, fmRise = false;
        double fmAmp = 0, fmGoal = 0, fmKeep = 1, fmLose = 10, fmRatio = 1, fmIndex = 0, fmIdxFall = 1, fmSweep = 0, fmFall = 1, fmDown = 1, fmAtt = 0, ph1 = 0, ph2 = 0, buzz1 = 0, buzz2 = 0, buzzHi = 0, buzzLo = 0; std::array<float, 8> hear {}; Rng rattle;
        double last = 0, resid = 0, residKeep = 0; bool mend = false;   // the fade over a hit's step (see strike)
    };
}
