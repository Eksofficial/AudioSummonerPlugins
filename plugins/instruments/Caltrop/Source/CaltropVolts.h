#pragma once

// Caltrop's electronic side (plain C++, no JUCE), made on the spot, nothing sampled:
//  - Volts: seven circuits that can stand under the sticks instead of a skin or a plate (Analog, Slap, FM, Noise, Nine, XOR, Grains).
//    They live in the same machine: the lid chokes them, the loose things jump on them, rolls strike them. Tip is their brightness,
//    Spot their character, Ring their length, Bend their fall in pitch, Body the level of what lies low.
//  - Hex: one effect with one dial after the machine (Ring, Comb, Shards, Rust), and a resonant low cut. Both are left out of the way, bit for
//    bit, at 0 and at the bottom of the dial.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace clt
{
    enum Volt { vAnalog = 0, vSlap, vFm, vNoise, vNine, vXor, vGrains, kNumVolts };

    // a state-variable filter that stays put when it is turned while it rings
    struct Svf
    {
        double a = 0, b = 0, g = 0, k = 1, h = 1, low = 0, band = 0, high = 0;
        void set (double f, double q, double sr) { g = std::tan (3.14159265358979323846 * std::clamp (f, 5.0, sr * .46) / sr); k = 1.0 / q; h = 1.0 / (1.0 + g * (g + k)); }
        inline void tick (double x) { const double v3 = x - b, v1 = h * (a + g * v3), v2 = b + g * v1; a = 2.0 * v1 - a; b = 2.0 * v2 - b; low = v2; band = v1; high = x - k * v1 - v2; }
        void clear() { a = b = low = band = high = 0; }
    };

    class Volts
    {
    public:
        struct Out { double low = 0, hi = 0, side = 0, rear = 0; };

        void prepare (double sampleRate) { sr = sampleRate; cz = std::sqrt (sr / 48000.0); up = 1.0 - std::exp (-1.0 / (.00025 * sr)); dcR = std::exp (-1.0 / (.012 * sr)); clear(); }
        void clear() { amp = level = e1 = e2 = 0; ch = 1; age = 0; for (auto& p : ph) p = 0; for (auto& f : f_) f.clear(); for (auto& g : gr) g = {}; held = heldS = 0; lfsr = 1; hold = 0; dc = 0; mult = 1; spawn = 0; ended = true; }
        void reseed (std::uint32_t s) { x = s * 2654435761u ^ 0x5bd1e995u; if (x == 0) x = 1; xs = x * 48271u | 1u; }
        // the same clocks for every take that has to be alike
        void settle() { if (amp < .01) { for (auto& p : ph) p = 0; for (auto& f : f_) f.clear(); lfsr = 1; hold = 0; dc = 0; } }

        void set (int kind, double tune, double ringScale)
        {
            if (kind != k) { k = kind; clear(); }
            tn = tune; rg = ringScale; static constexpr double T[kNumVolts] = { .42, .42, .7, .55, .62, .55, .8 };
            r1 = std::pow (10.0, -3.0 / (T[k] * rg * sr)); r2 = std::pow (10.0, -3.0 / (T[k] * rg * .3 * sr)); tone();
        }
        void strike (double vel, double tip_, double spot_)
        {
            tip = tip_; spot = spot_; amp *= e1 * ch; e1 = e2 = ch = 1; age = 0; level = std::max (vel, amp);      // (what still rings is carried over, so nothing jumps)
            for (int i = 0; i < 4; ++i) late[i] = i == 0 ? 0.0 : late[i - 1] + (.0055 + .016 * spot) * (.85 + .3 * R()) * sr;
            ended = false; tone();
        }
        // D: what the lid takes away on this sample; bend: how far the pitch stands above its note now; wide: sides and rear wanted
        inline Out tick (double D, double bend, int wide)
        {
            Out o; if (ended) return o;
            e1 *= r1; e2 *= r2; ch *= D; amp += (level - amp) * up; age += 1.0; if ((++turn & 15) == 0 && bend != mult) { mult = bend; tone(); }
            const double a = amp * e1 * ch, n = (R() * 2.0 - 1.0) * cz; double m = 0, s = 0;
            if (wide > 0) { xs ^= xs << 13; xs ^= xs >> 17; xs ^= xs << 5; m = (xs / 2147483648.0 - 1.0) * cz; }                                                          // (its own numbers: the middle is the same in every format)
            switch (k)
            {
                case vAnalog:
                {   // two bodies tuned apart and a band of noise that outlives them
                    const double b = amp * ch * e2; const double t = osc (0, 184.0) * .8 + osc (1, 331.0) * .42 * (1.0 - .4 * spot);
                    f_[0].tick (n); f_[1].tick (f_[0].high); const double w = f_[1].low * a * (.16 + .85 * spot); o.low = t * (.35 * a + .65 * b) * (1.25 - .75 * spot); o.hi = w;
                    if (wide) { f_[2].tick (m); f_[3].tick (f_[2].high); s = f_[3].low * a * (.16 + .85 * spot); } break;
                }
                case vSlap:
                {   // four hands, one after another, and the room behind the last
                    int i = 3; while (i > 0 && age < late[i]) --i; const double u = (age - late[i]) / sr, gap = i < 3 ? (late[i + 1] - late[i]) / sr : 1.0;
                    const double e = (i < 3 ? std::exp (-u / (gap * .3)) * (.6 + .13 * i) : .72 * std::exp (-u / .006) + .28 * e1 / std::max (1e-9, std::pow (r1, late[3]))) * amp * ch;
                    f_[0].tick (n); f_[1].tick (n); o.hi = (f_[0].band * 1.25 + f_[1].high * (.08 + .3 * tip)) * e; if (wide) { f_[2].tick (m); s = f_[2].band * 1.25 * e; } break;
                }
                case vFm:
                {   // two pairs; the brightness falls faster than the note
                    const double I = (.25 + 6.5 * tip * tip) * (.12 + .88 * e2), ratio = 1.41 + 5.9 * spot * spot;
                    const double x1 = pair (0, 214.0, ratio, I), x2 = pair (2, 214.0 * 1.527, ratio * 1.23, I * .8); o.low = x1 * a * .75; o.hi = x2 * a * .5; s = (x1 * .25 - x2 * .5) * a; break;
                }
                case vNoise:
                {   // a hiss through a filter that can sing
                    f_[0].tick (n); const double g = .55 + 1.1 * spot; o.hi = (f_[0].band * g + f_[0].low * (1.0 - spot) * .35) * a; if (wide) { f_[1].tick (m); s = (f_[1].band * g + f_[1].low * (1.0 - spot) * .35) * a; } break;
                }
                case vNine:
                {   // a coarse, bright metal: a counter's noise and six squares against each other, in 6 bits
                    hold += 29760.0 / sr; if (hold >= 1.0) { hold -= 1.0; auto z = [this] (int i) { return ph[i] < .5 ? 1.0 : -1.0; }; const double q = z (0) * z (3) + z (1) * z (4) + z (2) * z (5);
                        const std::uint32_t bit = (lfsr ^ (lfsr >> 1)) & 1u; lfsr = (lfsr >> 1) | (bit << 16); const double w = (double) (lfsr & 63u) / 31.5 - 1.0; held = std::round ((q * .33 * (1.0 - spot) + w * (.35 + .65 * spot)) * 31.0) / 31.0; heldS = (double) ((lfsr >> 7) & 63u) / 31.5 - 1.0; }
                    static constexpr double F6[6] = { 1, 1.483, 1.8, 2.546, 2.63, 3.897 }; for (int i = 0; i < 6; ++i) step (i, 1870.0 * F6[i]);
                    const double e = (.55 * amp * ch * e2 + .45 * a); f_[0].tick (held); f_[1].tick (f_[0].high); o.hi = (f_[1].high + .5 * f_[0].band) * e; if (wide) { f_[2].tick (heldS); s = f_[2].high * e * .8; } break;
                }
                case vXor:
                {   // squares through a gate that is open when exactly one of them is up
                    const double q0 = sq (0, 236.0), q1 = sq (1, 236.0 * (1.19 + 3.4 * spot)), q2 = sq (2, 236.0 * 7.13 * (1.0 + .3 * spot)); const double w = q0 * q1, z = w * q2; dc += (w - dc) * (1.0 - dcR);
                    f_[0].tick (w * .7 + z * .4 * (.3 + tip) - dc * .7); o.low = f_[0].low * a * .62; o.hi = z * .1 * tip * amp * ch * e2; s = f_[0].band * a * .35; break;
                }
                default:
                {   // a crowd of short tones, thinning out
                    spawn += (55.0 + 900.0 * spot * spot) * (.35 + .65 * e1) / sr; if (spawn >= 1.0) { spawn -= 1.0 + R() * .7; Grain* q = &gr[0]; for (auto& g : gr) if (g.left <= 0) { q = &g; break; } else if (g.left < q->left) q = &g;
                        q->len = q->left = (.0035 + .014 * R() * (1.1 - tip)) * sr; q->d = std::min (.45, 430.0 * tn * mult * std::pow (36.0, tip * R() + .12 * (R() - .5)) / sr); q->p = 0; q->v = .5 + .5 * R(); q->pan = 2.0 * R() - 1.0; }
                    double w = 0; for (auto& g : gr) if (g.left > 0) { const double u = g.left / g.len, c = u * (1.0 - u) * 4.0, y = std::sin (kT * g.p) * c * c * g.v; g.p += g.d; if (g.p >= 1.0) g.p -= 1.0; g.left -= 1.0; w += y; s += y * g.pan; }
                    o.low = w * a * .55; s *= a * .5; break;
                }
            }
            if (wide) { o.side = s; o.rear = (wide > 1 ? s : 0); }
            if (a < 1e-6 && amp * ch * e2 < 1e-6) { ended = true; amp = level = 0; }
            return o;
        }
        bool sounding() const { return ! ended; }
        double motion() const { return ended ? 0.0 : amp * ch * (.4 * e1 + .6 * e2); }        // how hard it shakes what lies on it

    private:
        struct Grain { double left = 0, len = 1, p = 0, d = 0, v = 0, pan = 0; };
        static constexpr double kT = 6.283185307179586;
        double R() { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x / 4294967296.0; }
        double step (int i, double hz) { const double d = std::min (.45, hz * tn * mult / sr); ph[i] += d; if (ph[i] >= 1.0) ph[i] -= 1.0; return d; }
        double osc (int i, double hz) { const double y = std::sin (kT * ph[i]); step (i, hz); return y; }
        // a square whose edges are rounded over two samples, so that it does not fold back
        double sq (int i, double hz)
        {
            const double d = step (i, hz), f = ph[i]; auto bl = [d] (double t) { if (t < d) { t /= d; return t + t - t * t - 1.0; } if (t > 1.0 - d) { t = (t - 1.0) / d; return t * t + t + t + 1.0; } return 0.0; };
            double g = f + .5; if (g >= 1.0) g -= 1.0; return (f < .5 ? 1.0 : -1.0) + bl (f) - bl (g);
        }
        double pair (int i, double hz, double ratio, double index)
        {
            const double fm = std::min (sr * .2, hz * tn * mult * ratio), I = std::min (index, (.42 * sr - hz * tn * mult) / fm), y = std::sin (kT * ph[i] + I * std::sin (kT * ph[i + 1]));
            step (i, hz); ph[i + 1] += fm / sr; if (ph[i + 1] >= 1.0) ph[i + 1] -= 1.0; return y;
        }
        void tone()
        {
            const double t = tn * mult, h = std::pow (std::max (.05, t), .6);
            if (k == vAnalog) { f_[0].set (900.0 * h, .7, sr); f_[1].set (2200.0 * h * std::pow (7.0, tip), .7, sr); f_[2] = like (f_[2], f_[0]); f_[3] = like (f_[3], f_[1]); }
            else if (k == vSlap) { f_[0].set (900.0 * t * std::pow (2.4, tip), 1.7, sr); f_[1].set (3000.0 * h, .7, sr); f_[2] = like (f_[2], f_[0]); }
            else if (k == vNoise) { f_[0].set (260.0 * t * std::pow (46.0, tip), .7 * std::pow (22.0, spot), sr); f_[1] = like (f_[1], f_[0]); }
            else if (k == vNine) { f_[0].set ((2300.0 + 6400.0 * tip) * h, 1.3, sr); f_[1].set ((1500.0 + 6400.0 * tip) * h, .8, sr); f_[2] = like (f_[2], f_[0]); }
            else if (k == vXor) f_[0].set (500.0 * h * std::pow (30.0, tip), 1.1, sr);
        }
        static Svf like (Svf keep, const Svf& o) { keep.g = o.g; keep.k = o.k; keep.h = o.h; return keep; }

        double sr = 48000, cz = 1, up = .1, dcR = .99, tn = 1, rg = 1, r1 = 1, r2 = 1, tip = .5, spot = .4, mult = 1; int k = 0; bool ended = true; unsigned turn = 0;
        double amp = 0, level = 0, e1 = 0, e2 = 0, ch = 1, age = 0, late[4] {}, ph[6] {}, held = 0, heldS = 0, hold = 0, dc = 0, spawn = 0; std::uint32_t lfsr = 1, x = 1, xs = 1; Svf f_[4]; Grain gr[14];
    };

    // One effect with one dial, for up to three signals (middle, sides, rear) that must be treated alike
    enum Hexes { hexOff = 0, hexRing, hexComb, hexShards, hexRust, kNumHexes };
    class Hex
    {
    public:
        void prepare (double rate) { sr = rate; n = (int) (sr / 60.0) + 8; for (auto& c : ch) { c.d.assign ((size_t) n, 0.0); for (auto& e : c.s) e.assign ((size_t) (sr * .012) + 8, 0.0); } ease = 1.0 - std::exp (-1.0 / (.015 * sr)); reset(); }
        void reset() { for (auto& c : ch) { std::fill (c.d.begin(), c.d.end(), 0.0); for (auto& e : c.s) std::fill (e.begin(), e.end(), 0.0); c.lp = c.held = 0; for (auto& q : c.sl) q = 0; c.f.clear(); } w = 0; ph = 0; tick = 1; energy = 0; amt = want; k = next; on = amt > 0; fade = on ? 1 : 0; cut = wantCut; cf = cut > 0 ? 1 : 0; snap(); }
        void set (int kind, double amount, double lowCutHz, double reso)
        {
            if (kind <= hexOff || kind >= kNumHexes || amount <= 0) want = 0; else { next = kind; want = amount; if (! on) k = kind; }
            wantCut = lowCutHz <= 20.5 ? 0.0 : std::log2 (lowCutHz); q = .7 * std::pow (20.0, reso);
        }
        bool idle() const { return ! on && cut <= 0 && want <= 0 && wantCut <= 0; }
        bool ringing() const { return ! idle() && energy > 1.0e-10; }
        // x: middle, side, rear, in place
        inline void process (double* x, int count)
        {
            if (idle()) return;
            if (want > 0 && ! on) { on = true; amt = want; fade = 0; }
            if (on)
            {
const double to = next == k && want > 0 ? 1.0 : 0.0; fade += (to - fade) * ease; amt += ((next == k && want > 0 ? want : amt) - amt) * ease;
                if (to <= 0 && fade < 4e-4)        // (off, or another kind: this one fades out first, then the next wakes with its dial where it stands)
                { fade = 0; on = false; amt = want; for (auto& c : ch) { std::fill (c.d.begin(), c.d.end(), 0.0); for (auto& e : c.s) std::fill (e.begin(), e.end(), 0.0); c.lp = 0; for (auto& q : c.sl) q = 0; } k = next; if (want > 0) on = true; }
                if (on)
                {
                    const double mix = std::min (1.0, amt * 5.0) * fade;
                    if (k == hexRing) { ph += 45.0 * std::pow (90.0, amt) / sr; if (ph >= 1.0) ph -= 1.0; const double m = 1.0 - mix + mix * 1.25 * std::sin (6.283185307179586 * ph); for (int c = 0; c < count; ++c) x[c] *= m; }
                    else if (k == hexComb)
                    {
                        const double len = std::clamp (sr / (75.0 * std::pow (38.0, amt)), 2.0, (double) n - 3), fb = .87; int i = 0; double t = (double) w - len; if (t < 0) t += n; i = (int) t; const double f = t - i; const int j = i + 1 >= n ? 0 : i + 1;
                        for (int c = 0; c < count; ++c) { auto& z = ch[c]; const double y = z.d[(size_t) i] + f * (z.d[(size_t) j] - z.d[(size_t) i]); z.lp += (y - z.lp) * .7; z.d[(size_t) w] = tame (x[c] * fade + fb * z.lp); x[c] = x[c] * (1.0 - .5 * mix) + .62 * mix * y; }
                        if (++w >= n) w = 0;
                    }
                    else if (k == hexShards)
                    {   // the sound is folded into itself and rung in five short, unrelated spaces
                        static constexpr double L[5] = { .00113, .00171, .00237, .00319, .00431 };
                        for (int c = 0; c < count; ++c)
                        {
                            auto& z = ch[c]; const double in = std::sin (x[c] * (1.0 + 5.0 * amt)) * fade; double y = 0;
                            for (int i = 0; i < 5; ++i) { auto& b = z.s[i]; const int m = std::max (2, (int) (L[i] * sr)); auto& at = z.at[i]; if (at >= m) at = 0; const double o = b[(size_t) at]; z.sl[i] += (o - z.sl[i]) * .75; b[(size_t) at] = tame (in + (.5 + .42 * amt) * z.sl[i] * (i & 1 ? -1.0 : 1.0)); ++at; y += i & 1 ? -o : o; }
                            x[c] = x[c] * (1.0 - .8 * mix * amt) + mix * .38 * y;
                        }
                    }
                    else
                    {   // fewer and fewer samples, in fewer and fewer steps
                        tick += std::min (1.0, 30000.0 * std::pow (.035, amt) / sr); const bool take = tick >= 1.0; if (take) tick -= 1.0; const double st = std::pow (2.0, 11.0 - 8.0 * amt);
                        for (int c = 0; c < count; ++c) { auto& z = ch[c]; if (take) z.held = std::round (x[c] * st) / st; x[c] += (z.held - x[c]) * mix; }
                    }
                }
            }
            if (cut > 0 || wantCut > 0)
            {   // the low cut: from the bottom of the dial it slides in, at the bottom it is gone
                const double lo = 4.32, to = wantCut > 0 ? wantCut : lo; if (cut <= 0) { cut = lo; cf = 0; snap(); } cf += ((wantCut > 0 || cut > lo + .02 ? 1.0 : 0.0) - cf) * ease; cut += (to - cut) * ease * .7; if ((++turn & 7) == 0) snap();
                if (wantCut <= 0 && cut < lo + .02 && cf < 4e-4) { cut = 0; cf = 0; for (auto& c : ch) c.f.clear(); }
                else for (int c = 0; c < count; ++c) { ch[c].f.tick (x[c]); x[c] += (tame4 (ch[c].f.high) - x[c]) * cf; }
            }
            double e = 0; for (int c = 0; c < count; ++c) { if (! std::isfinite (x[c])) { x[c] = 0; reset(); } e += x[c] * x[c]; } energy = energy * .9995 + e * .0005;
        }

    private:
        struct Chan { std::vector<double> d, s[5]; int at[5] {}; double lp = 0, held = 0, sl[5] {}; Svf f; };
        static double tame (double v) { return std::abs (v) < 1e-15 ? 0.0 : std::abs (v) < 1.0 ? v : (v > 0 ? 1.0 : -1.0) * (1.0 + std::tanh (std::abs (v) - 1.0)); }
        static double tame4 (double v) { return 4.0 * tame (v * .25); }
        void snap() { if (cut > 0) { Svf z; z.set (std::exp2 (cut), q, sr); for (auto& c : ch) { c.f.g = z.g; c.f.k = z.k; c.f.h = z.h; } } }
        double sr = 48000, ease = .001, want = 0, amt = 0, fade = 0, cut = 0, cf = 0, wantCut = 0, q = .7, ph = 0, tick = 1, energy = 0; int k = hexRing, next = hexRing, n = 1, w = 0; bool on = false; unsigned turn = 0; Chan ch[3];
    };
}
