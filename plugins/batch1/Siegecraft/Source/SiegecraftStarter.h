#pragma once

// Siegecraft STARTER SOUNDS. Siegecraft plays your sounds; with none loaded and nothing played into its track it is
// silent. The starter kit fills every tile with a physical model of the thing (2.16.0; before, one short synthetic take was
// cut up by Build From Input, and it sounded like a synthesiser): two swords as bending bars that strike and chatter, a
// felt beater on a round skin, lips driving a horn's tube, a hoof meeting the ground, the air round an arrow's shaft,
// blast and rubble, and a crowd of separate voices. No recordings are used.
// Plain C++ (no JUCE): the editor runs it on a background thread, the offline test runs it as is.

#include "SiegecraftDsp.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace sgc::starter
{
    struct Kit { double rate = 48000.0; std::vector<std::vector<float>> audio; std::vector<float> peak; };

    namespace make
    {
        constexpr double tau = 6.283185307179586;

        // a two-pole filter (RBJ), for noise shaping
        struct Flt
        {
            double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
            void set (int type, double f, double q, double sr)   // 0 low, 1 high, 2 band (peak 1)
            {
                f = sk::clampd (f, 10.0, 0.45 * sr);
                const double w = tau * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
                if (type == 0)      { b0 = (1 - c) * 0.5; b1 = 1 - c;    b2 = b0; }
                else if (type == 1) { b0 = (1 + c) * 0.5; b1 = -(1 + c); b2 = b0; }
                else                { b0 = al;            b1 = 0;        b2 = -al; }
                b0 /= a0; b1 /= a0; b2 /= a0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
            }
            double operator() (double x)
            {
                const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
                x2 = x1; x1 = x; y2 = y1; y1 = y;
                return y;
            }
        };

        struct Buf
        {
            double sr; std::vector<float> x;
            Buf (double rate, double seconds) : sr (rate), x ((size_t) (seconds * rate), 0.0f) {}
            double seconds() const { return (double) x.size() / sr; }
            template <class F> void add (double at, double len, F&& f)
            {
                const long a = (long) (at * sr), e = std::min ((long) x.size(), a + (long) (len * sr));
                for (long i = std::max (0L, a); i < e; ++i) x[(size_t) i] += (float) f ((double) (i - a) / sr);
            }
            // one ringing mode: a decaying sine that starts at zero
            void mode (double at, double f, double decay, double g, double attack = 0.0004)
            {
                if (f >= 0.45 * sr) return;
                const double w = tau * f / sr, r = std::exp (-1.0 / (decay * sr));
                const long a = (long) (at * sr), e = std::min ((long) x.size(), a + (long) (decay * 7.0 * sr));
                double c = std::cos (w), s = std::sin (w), re = 1.0, im = 0.0, env = g;
                const double atk = std::max (1.0, attack * sr);
                for (long i = std::max (0L, a); i < e; ++i)
                {
                    x[(size_t) i] += (float) (env * im * std::min (1.0, (double) (i - a) / atk));
                    const double nr = re * c - im * s; im = re * s + im * c; re = nr; env *= r;
                }
            }
            // a burst of filtered noise that dies away
            void burst (sk::Rng& r, double at, double decay, double g, int type, double f, double q, double attack = 0.0002)
            {
                Flt flt; flt.set (type, f, q, sr);
                add (at, decay * 7.0, [&] (double t) { return g * flt (r.bip()) * std::exp (-t / decay) * std::min (1.0, t / attack); });
            }
        };

        // ---- physical models: a striker and a body that rings, joined by a contact that only pushes ----
        constexpr int kOver = 4;   // the contacts are stiff, so they are worked out at four times the sample rate

        // a body as its modes of vibration: each a mass on a spring with its own loss, moved by the force at the contact
        struct Body
        {
            struct Mode { double a1, a2, b, y1, y2, at, out; };
            std::vector<Mode> m; double sr;
            explicit Body (double rate) : sr (rate) {}
            // f Hz, loss 1/s, modal mass kg, shape at the contact point, how well it radiates
            void add (double f, double loss, double mass, double at, double out)
            {
                if (f >= 0.4 * sr / kOver || f < 15.0) return;
                const double T = 1.0 / sr, w = tau * f, r = std::exp (-loss * T);
                m.push_back ({ 2.0 * r * std::cos (w * T), -r * r, r * std::sin (w * T) * T / (mass * w), 0.0, 0.0, at, out });
            }
            double surface() const { double x = 0.0; for (const auto& q : m) x += q.at * q.y1; return x; }
            double step (double force)   // returns the velocity that is heard
            {
                double v = 0.0;
                for (auto& q : m)
                {
                    const double y = q.a1 * q.y1 + q.a2 * q.y2 + q.b * q.at * force;
                    v += q.out * (y - q.y1); q.y2 = q.y1; q.y1 = y;
                }
                return v * sr;
            }
        };

        // runs a model at the high rate and adds it to the buffer at `at` seconds, filtered back down
        template <class F> inline void oversampled (Buf& b, double at, double seconds, double gain, F&& step)
        {
            Flt a, c; const double hi = b.sr * kOver;
            a.set (0, 0.42 * b.sr, 0.5412, hi); c.set (0, 0.42 * b.sr, 1.3066, hi);
            const long from = (long) (at * b.sr), n = std::min ((long) b.x.size() - from, (long) (seconds * b.sr));
            for (long i = 0; i < n; ++i)
            {
                double y = 0.0;
                for (int k = 0; k < kOver; ++k) y = c (a (step ((double) (i * kOver + k) / hi)));
                if (from + i >= 0) b.x[(size_t) (from + i)] += (float) (gain * y);
            }
        }

        // a sword blade: a free bar (held by a hand at one end). Its bending modes, their shapes at the point struck,
        // and the twisting modes; the hand takes the low ones away almost at once
        inline void sword (Body& s, sk::Rng& r, double length, double thick, double struckAt)
        {
            const double cBar = 5050.0, k = thick / std::sqrt (12.0), mass = 1.1;
            static const double first[3] = { 4.730, 7.853, 10.996 };
            for (int n = 1; n < 34; ++n)
            {
                const double beta = n <= 3 ? first[n - 1] : (2 * n + 1) * 1.5707963267948966;
                const double f = beta * beta * cBar * k / (tau * length * length) * r.range (0.99, 1.01);
                auto shape = [&] (double x) { return 1.414 * std::cos (beta * x + 0.7853981633974483) + std::exp (-beta * x) + (n % 2 ? 1.0 : -1.0) * std::exp (-beta * (1.0 - x)); };
                const double loss = 14.0 + 0.0045 * f + 260.0 * std::exp (-f / 550.0);
                s.add (f, loss, mass, shape (struckAt), shape (0.93) * std::min (1.0, f / 1800.0) * r.range (0.6, 1.4));
            }
            for (int n = 1; n < 12; ++n)   // twisting: whole multiples, from the width of the blade
            {
                const double f = n * 3170.0 * 2.0 * thick / 0.045 / (2.0 * length) * r.range (0.98, 1.02);
                s.add (f, 30.0 + 0.006 * f, mass * 0.6, std::sin (3.14159265 * n * struckAt + 0.7), 0.7 * r.range (0.5, 1.2));
            }
        }

        // two bodies meet at `speed` m/s; the arm behind the striker keeps pushing, so they chatter before they part
        inline void strike (Buf& b, Body& a, Body& c, double speed, double mass, double stiff, double power, double push, double gain)
        {
            double x = 0.0, v = speed, was = 0.0;
            const double T = 1.0 / (b.sr * kOver);
            oversampled (b, 0.001, b.seconds() - 0.001, gain, [&] (double t)
            {
                const double d = x + a.surface() - c.surface();
                double force = 0.0;
                if (d > 0.0) force = std::max (0.0, stiff * std::pow (d, power) * (1.0 + 0.6 * (d - was) / T));
                was = d;
                v += (push * std::exp (-t / 0.018) * (t < 0.05 ? 1.0 : 0.0) - force) / mass * T;
                x += v * T;
                return a.step (-force) + c.step (force);
            });
        }

        inline void clash (Buf& b, sk::Rng& r, int kind)
        {
            Body mine (b.sr * kOver), theirs (b.sr * kOver);
            sword (mine, r, r.range (0.72, 0.85), r.range (0.0046, 0.0056), r.range (0.58, 0.82));
            if (kind == 3)   // on a shield: a disc of planks (a plate's modes) with an iron boss
            {
                static const double ratio[14] = { 1.0, 2.08, 3.41, 3.89, 5.0, 5.95, 6.82, 8.28, 8.72, 9.94, 11.0, 12.6, 14.1, 15.8 };
                const double f0 = r.range (105.0, 130.0);
                for (int n = 0; n < 14; ++n) theirs.add (f0 * ratio[n] * r.range (0.97, 1.03), 38.0 + 0.05 * f0 * ratio[n], 2.6, r.range (0.4, 1.3) * (n % 3 == 2 ? -1.0 : 1.0), 1.0);
                for (double f : { 640.0, 1480.0, 2350.0, 3900.0 }) theirs.add (f * r.range (0.95, 1.05), 45.0 + 0.006 * f, 0.9, r.range (0.3, 0.9), 0.8);
                strike (b, mine, theirs, 7.5, 0.7, 4.0e8, 1.5, 120.0, 1.0);
                b.burst (r, 0.001, 0.004, 0.5, 1, 1500.0, 0.7);
                return;
            }
            sword (theirs, r, r.range (0.68, 0.9), r.range (0.0042, 0.006), r.range (0.55, 0.85));
            const double speed = kind == 0 ? 8.0 : (kind == 1 ? 6.0 : 5.0), push = kind == 2 ? 260.0 : 140.0;
            strike (b, mine, theirs, speed, 0.45, 4.0e9, 1.5, push, 1.0);
            b.burst (r, 0.001, 0.0012, 0.35, 1, 3000.0, 0.7);   // the nick of the two edges, too small and fast for the modes
        }

        // an arrow going by, from the air's side of it: the shaft sheds vortices at a pitch set by its speed and thickness
        // (Strouhal), the wake roars, the fletching flutters; what reaches you is delayed, shifted and louder as it nears
        inline void arrow (Buf& b, sk::Rng& r, int k)
        {
            const double speed = k == 0 ? 68.0 : 52.0, thick = k == 0 ? 0.0085 : 0.0105, miss = k == 0 ? 1.6 : 2.4, c = 343.0;
            const double len = b.seconds(), pass = len * 0.55, shed = 0.2 * speed / thick, flutter = r.range (38.0, 60.0);
            Flt tone, wake, body; double ph = 0.0; int n = 0;
            b.add (0.0, len, [&] (double t)
            {
                double te = t;
                for (int i = 0; i < 4; ++i) te = t - std::hypot (miss, speed * (te - pass)) / c + miss / c;
                const double along = speed * (te - pass), dist = std::hypot (miss, along), closing = -speed * along / dist;
                const double dop = 1.0 / (1.0 - closing / c);
                if ((n++ & 31) == 0) { tone.set (2, shed * dop, 14.0, b.sr); wake.set (2, 2.3 * shed * dop, 0.9, b.sr); body.set (2, 0.45 * shed * dop, 1.0, b.sr); }
                const double amp = std::pow (miss / dist, 1.4) * dop * dop * std::min (1.0, t / 0.06) * std::min (1.0, (len - t) / 0.12);
                ph += flutter * dop / b.sr; if (ph >= 1.0) ph -= 1.0;
                const double flap = 0.75 + 0.5 * std::pow (0.5 + 0.5 * std::sin (tau * ph), 4.0);
                const double in = r.bip();
                return amp * (2.6 * tone (in) + 1.0 * wake (in) * flap + 0.9 * body (in) * flap);
            });
        }

        // grit: loose grains shaken by a blow, each hit at random while the shaking lasts (Cook's particle model)
        inline void grit (Buf& b, sk::Rng& r, double at, double lasts, double perSecond, double lo, double hi, double g)
        {
            double t = at;
            while (t < std::min (b.seconds() - 0.02, at + 5.0 * lasts))
            {
                const double energy = std::exp (-(t - at) / lasts);
                t += -std::log (std::max (1.0e-6, r.uni())) / (perSecond * (0.15 + 0.85 * energy));
                b.burst (r, t, 0.0004 + 0.0016 * r.uni() * r.uni(), g * energy * r.uni() * r.uni(), 2, r.range (lo, hi), 2.2);
            }
        }

        inline void impact (Buf& b, sk::Rng& r, int k)
        {
            if (k == 0)   // an arrow head into a plank, and the shaft left quivering (a rod fixed at one end)
            {
                Body tip (b.sr * kOver), plank (b.sr * kOver);
                static const double ratio[9] = { 1.0, 2.76, 5.4, 8.93, 13.3, 1.9, 4.2, 6.7, 11.1 };
                for (int n = 0; n < 9; ++n) plank.add (172.0 * ratio[n] * r.range (0.95, 1.05), 55.0 + 0.04 * 172.0 * ratio[n], 1.8, r.range (0.4, 1.2), 1.0);
                strike (b, tip, plank, 26.0, 0.028, 6.0e7, 1.5, 0.0, 1.0);
                b.burst (r, 0.001, 0.003, 0.8, 1, 1400.0, 0.7);
                const double f1 = r.range (31.0, 40.0);
                Flt buzz; buzz.set (2, 760.0, 2.5, b.sr);
                b.add (0.015, 0.5, [&] (double t)
                {
                    const double tip1 = std::sin (tau * f1 * t) + 0.35 * std::sin (tau * f1 * 6.27 * t) * std::exp (-t / 0.05);
                    return 1.1 * std::pow (std::max (0.0, tip1), 5.0) * buzz (r.bip()) * std::exp (-t / 0.1);
                });
                return;
            }
            // into leather and earth: a soft, lossy contact
            Body tip (b.sr * kOver), earth (b.sr * kOver);
            for (double f : { 74.0, 128.0, 215.0, 340.0, 520.0 }) earth.add (f * r.range (0.93, 1.07), 90.0 + 0.3 * f, 3.0, 1.0, 1.0);
            strike (b, tip, earth, 22.0, 0.05, 2.5e6, 1.5, 0.0, 1.0);
            b.burst (r, 0.001, 0.016, 0.9, 0, 1200.0, 0.7, 0.0008);
            grit (b, r, 0.008, 0.05, 700.0, 900.0, 4500.0, 0.6);
        }

        // one hoof: heel then toe strike soft ground over stone; the horn of the hoof rings briefly, the ground thuds
        // with the force itself, and dirt is thrown
        inline void hoof (Buf& b, sk::Rng& r, int k)
        {
            const double gap = r.range (0.015, 0.025), stiff = k == 0 ? 9.0e6 : 3.0e6;
            for (int c = 0; c < 2; ++c)
            {
                Body wall (b.sr * kOver), ground (b.sr * kOver);
                const double tune = (k == 0 ? 1.0 : 0.78) * (c == 0 ? 0.92 : 1.0) * r.range (0.96, 1.04);
                for (double f : { 640.0, 1040.0, 1720.0, 2650.0 }) wall.add (f * tune, 190.0 + 0.09 * f, 0.55, r.range (0.5, 1.2), 3.0);
                for (double f : { 66.0, 105.0, 170.0 }) ground.add (f * r.range (0.93, 1.07), 120.0 + 0.3 * f, 8.0, 1.0, 0.8);
                double x = 0.0, v = c == 0 ? 3.2 : 4.0, was = 0.0;
                const double T = 1.0 / (b.sr * kOver), mass = 1.4;
                oversampled (b, 0.001 + gap * c, 0.13, c == 0 ? 0.75 : 1.0, [&] (double)
                {
                    const double d = x + wall.surface() - ground.surface();
                    const double force = d > 0.0 ? std::max (0.0, stiff * std::pow (d, 1.5) * (1.0 + 1.4 * (d - was) / T)) : 0.0;
                    was = d;
                    v -= force / mass * T; x += v * T;
                    return wall.step (-force) + ground.step (force) + 5.0e-5 * force;
                });
                b.burst (r, 0.001 + gap * c, 0.0022, c == 0 ? 0.8 : 1.1, 2, r.range (1900.0, 2600.0), 0.9);
            }
            grit (b, r, gap + 0.006, 0.035, 500.0, 1500.0, 6000.0, 0.16);
        }

        // siege fire: the pressure jump of a great blow (Friedlander's curve), the wall and ground ringing under it,
        // timber breaking, and rubble coming down as thousands of grains
        inline void siege (Buf& b, sk::Rng& r, int k)
        {
            const double push = k == 0 ? 0.009 : 0.014;
            double lp = 0.0, lp2 = 0.0; const double s = std::min (1.0, tau * 900.0 / b.sr);
            b.add (0.001, 0.2, [&] (double t)
            {
                const double p = (1.0 - t / push) * std::exp (-1.3 * t / push);
                lp += s * (p - lp); lp2 += s * (lp - lp2);
                return 1.3 * lp2;
            });
            {
                Body stone (b.sr * kOver), wall (b.sr * kOver);
                for (double f : { 36.0, 52.0, 79.0, 113.0 }) wall.add (f * r.range (0.93, 1.07), 6.0 + 0.04 * f, 60.0, 1.0, 1.6);
                for (double f : { 196.0, 281.0, 402.0, 545.0, 731.0, 960.0 }) wall.add (f * r.range (0.92, 1.08), 30.0 + 0.07 * f, 45.0, r.range (0.3, 1.0), 0.8);
                strike (b, stone, wall, 24.0, k == 0 ? 35.0 : 70.0, 4.0e7, 1.5, 0.0, 0.035);
            }
            b.burst (r, 0.001, 0.025, 1.1, 0, 3500.0, 0.7);
            b.burst (r, 0.01, 0.4, 0.9, 0, 170.0, 0.7, 0.01);
            for (int n = 0; n < (k == 0 ? 12 : 6); ++n)   // beams cracking: a snap into a length of wood
            {
                const double at = 0.015 + 0.45 * r.uni() * r.uni(), f = r.range (190.0, 640.0), g = r.uni();
                b.burst (r, at, 0.0025, 0.55 * g, 1, 900.0, 0.8);
                for (double q : { 1.0, 2.76, 5.4 }) b.mode (at, f * q, 0.035 / q, 0.22 * g / q);
            }
            grit (b, r, 0.07, k == 0 ? 0.45 : 0.75, k == 0 ? 260.0 : 600.0, 280.0, 3200.0, 1.0);
            grit (b, r, 0.25, 0.5, 40.0, 120.0, 500.0, 1.4);   // and the big blocks
        }

        // the zeros of the Bessel functions give a drum skin its modes; this is the function itself (a series, for x < 20)
        inline double besselJ (int n, double x)
        {
            double term = 1.0; for (int i = 1; i <= n; ++i) term *= 0.5 * x / i;
            double sum = term;
            for (int k = 1; k < 40; ++k) { term *= -0.25 * x * x / (k * (double) (n + k)); sum += term; }
            return sum;
        }

        // a war drum: a round skin struck off centre by a felt beater. The beater sinks in and is thrown back; the
        // stretched skin is sharper while it moves far, so the pitch sags as it dies
        inline void drum (Buf& b, sk::Rng& r, int k)
        {
            struct Zero { int m; double j; };
            static const Zero z[14] = { { 0, 2.405 }, { 1, 3.832 }, { 2, 5.136 }, { 0, 5.520 }, { 3, 6.380 }, { 1, 7.016 }, { 4, 7.588 },
                                        { 2, 8.417 }, { 0, 8.654 }, { 5, 8.772 }, { 3, 9.761 }, { 1, 10.173 }, { 0, 11.792 }, { 2, 11.620 } };
            const double f0 = k == 0 ? 58.0 : (k == 1 ? 86.0 : 122.0), skin = k == 0 ? 0.55 : (k == 1 ? 0.34 : 0.22);
            const double where = r.range (0.28, 0.4), mass = k == 0 ? 0.16 : 0.09, hiRate = b.sr * kOver, T = 1.0 / hiRate;
            const int count = 14;
            double q1[count] = {}, q2[count] = {}, a1[count], a2[count], gain[count], at[count], out[count], fq[count], loss[count];
            for (int i = 0; i < count; ++i)
            {
                const int m = z[i].m; const double j = z[i].j, edge = besselJ (m + 1, j);
                fq[i] = f0 * j / 2.405 * r.range (0.995, 1.005);
                loss[i] = (i == 0 ? 9.0 : 4.5) + 0.028 * fq[i] + (m == 0 ? 4.0 : 0.0);   // the round modes push the most air, and die first
                at[i] = besselJ (m, j * where);
                out[i] = (m == 0 ? 1.0 : std::pow (0.62, m)) * r.range (0.8, 1.2) * std::pow (fq[i] / f0, 0.9);
                gain[i] = 1.0 / (skin * edge * edge * (m == 0 ? 1.0 : 0.5));
            }
            double x = 0.0, v = k == 0 ? 5.0 : 4.2, was = 0.0, stretch = 0.0; long n = 0;
            oversampled (b, 0.001, b.seconds() - 0.001, 1.0, [&] (double)
            {
                if ((n++ & 127) == 0)
                    for (int i = 0; i < count; ++i)
                    {
                        const double w = tau * fq[i] * (1.0 + std::min (0.22, stretch)), rr = std::exp (-loss[i] * T);
                        a1[i] = 2.0 * rr * std::cos (w * T); a2[i] = -rr * rr;
                    }
                double surface = 0.0; for (int i = 0; i < count; ++i) surface += at[i] * q1[i];
                const double d = x - surface;
                const double force = d > 0.0 ? std::max (0.0, 6.0e8 * d * d * d * (1.0 + 0.5 * (d - was) / T) ) : 0.0;
                was = d;
                v -= force / mass * T; x += v * T;
                double sound = 0.0, size = 0.0;
                for (int i = 0; i < count; ++i)
                {
                    const double y = a1[i] * q1[i] + a2[i] * q2[i] + T * T * gain[i] * at[i] * force;
                    sound += out[i] * (y - q1[i]); size += y * y;
                    q2[i] = q1[i]; q1[i] = y;
                }
                stretch += 0.002 * (size * 6.0e3 - stretch);
                return sound * hiRate;
            });
            float body = 1.0e-9f; for (auto v : b.x) body = std::max (body, std::abs (v));
            // the slap of beater on hide, and the short crack of the skin and rim
            b.burst (r, 0.001, 0.014, (k == 2 ? 1.6 : 1.2) * body, 2, k == 2 ? 2600.0 : 1700.0, 0.6);
            for (int i = 0; i < 16; ++i) b.mode (0.001, r.range (600.0, 3800.0), r.range (0.006, 0.02), body * r.range (0.04, 0.12));
        }

        // a war horn: the player's lips are a spring that the breath blows open, driving a tube whose echo from the bell
        // tells them when to open again. Loud air in a long tube steepens as it goes, which is the brass in the sound.
        // Two players, a little apart
        inline void horn (Buf& b, sk::Rng& r, int k)
        {
            const double len = b.seconds(), f0 = k == 0 ? 116.5 : 155.6;
            const double fc = 1400.0, lpA = 1.0 - std::exp (-tau * fc / b.sr), lpDelay = (1.0 - lpA) / lpA, dcK = 0.002 * 48000.0 / b.sr;
            const double steep = 0.001 * b.sr, hpA = std::exp (-tau * 700.0 / b.sr);
            for (int p = 0; p < 2; ++p)
            {
                const double f = f0 * (p == 0 ? 1.0 : r.range (1.004, 1.008)), late = p == 0 ? 0.0 : r.range (0.03, 0.07), vibF = r.range (4.3, 5.4);
                std::vector<double> tube ((size_t) (b.sr / 20.0) + 8, 0.0), air ((size_t) (2.0 * steep) + 8, 0.0); size_t w = 0, aw = 0;
                double lip = 0.0, lipV = 0.0, lp = 0.0, dc = 0.0, jit = 0.0, hx = 0.0, hy = 0.0;
                b.add (late, len - late, [&] (double t)
                {
                    const double left = len - late - t;
                    const double env = std::min (1.0, t / 0.12) * std::min (1.0, left / 0.45);
                    jit += 0.002 * (r.bip() - jit);
                    const double scoop = std::pow (2.0, -(1.2 * std::exp (-t / 0.09)) / 12.0);
                    // 0.949: where this model settles, against what it is asked for
                    const double fn = 0.949 * f * scoop * (1.0 + 0.004 * std::min (1.0, t / 1.2) * std::sin (tau * vibF * t) + 0.04 * jit);
                    const double breath = env * (0.86 + 0.14 * std::min (1.0, t / 1.4)) * (1.0 + 0.01 * r.bip() * 1.7);
                    double pos = (double) w - (b.sr / fn - lpDelay); while (pos < 0.0) pos += (double) tube.size();
                    const size_t i0 = (size_t) pos, i1 = (i0 + 1) % tube.size(); const double fr = pos - (double) i0;
                    lp += lpA * (0.92 * (tube[i0] + fr * (tube[i1] - tube[i0])) - lp);
                    dc += dcK * (lp - dc);
                    const double in = lp - dc, dp = breath - 2.0 * in;
                    const double wl = tau * fn * 0.93 / b.sr;   // the lips: tuned a little under the note
                    lipV += wl * wl * (0.015 * dp - lip) - (wl / 6.0) * lipV; lip += lipV;
                    const double z = std::max (0.0, lip + 0.004) * 40.0;
                    const double u = dp > 0.0 ? 0.5 * z * (-z + std::sqrt (z * z + 4.0 * dp)) : -0.5 * z * (-z + std::sqrt (z * z - 4.0 * dp));
                    const double out = in + u;
                    tube[w] = out; w = (w + 1) % tube.size();
                    // the crests arrive early, then the bell lets the upper part out
                    air[aw] = sk::clampd (out / 0.9, -1.0, 1.0);
                    double at = (double) aw - steep * (1.0 - air[aw]); while (at < 0.0) at += (double) air.size();
                    const size_t a0 = (size_t) at % air.size(), a1 = (a0 + 1) % air.size(); const double af = at - std::floor (at);
                    const double wave = air[a0] + af * (air[a1] - air[a0]);
                    aw = (aw + 1) % air.size();
                    hy = hpA * (hy + wave - hx); hx = wave;
                    return env * 0.4 * (hy + 0.25 * wave + 0.006 * breath * r.bip());
                });
            }
        }

        // one far voice: a buzz through the three resonances of a vowel
        inline void voice (Buf& b, sk::Rng& r, double at, double len, double f0, double g, bool shout)
        {
            static const double vow[5][3] = { { 730, 1090, 2440 }, { 570, 840, 2410 }, { 440, 1020, 2240 }, { 660, 1720, 2410 }, { 300, 870, 2240 } };
            const int v = r.below (shout ? 2 : 5);
            Flt f1, f2, f3; f1.set (2, vow[v][0] * r.range (0.9, 1.1), 6.0, b.sr); f2.set (2, vow[v][1] * r.range (0.9, 1.1), 9.0, b.sr); f3.set (2, vow[v][2], 10.0, b.sr);
            double ph = r.uni(), jit = 0.0;
            const double rise = shout ? r.range (0.08, 0.3) : r.range (-0.08, 0.08);
            b.add (at, len, [&] (double t)
            {
                const double u = t / len;
                jit += 0.004 * (r.bip() - jit);
                ph += f0 * (1.0 + rise * std::sin (3.14159265 * std::min (1.0, u * 1.3)) + 0.25 * jit) / b.sr; if (ph >= 1.0) ph -= 1.0;
                const double src = (ph < 0.6 ? std::sin (3.14159265 * ph / 0.6) : 0.0) - 0.38 + (shout ? 0.22 : 0.1) * r.bip();   // lips and breath
                const double env = std::min (1.0, t / (shout ? 0.035 : 0.07)) * std::pow (std::max (0.0, 1.0 - u), shout ? 0.6 : 1.0);
                return g * env * (f1 (src) * 1.0 + f2 (src) * 0.7 + f3 (src) * 0.3);
            });
        }

        inline void wind (Buf& b, sk::Rng& r, double g)
        {
            Flt body, howl; double gust = 0.5, target = 0.5, held = 0.0, lp = 0.0; int n = 0;
            b.add (0.0, b.seconds(), [&] (double)
            {
                if (--held <= 0.0) { held = r.range (0.5, 1.8) * b.sr; target = r.range (0.15, 1.0); }
                gust += (target - gust) / (0.5 * b.sr);
                if ((n++ & 63) == 0) { body.set (0, 240.0 + 700.0 * gust, 0.8, b.sr); howl.set (2, 380.0 + 420.0 * gust, 9.0, b.sr); }
                const double in = r.bip();
                lp += 0.02 * (in - lp);
                return g * gust * (body (in) * 0.55 + lp * 1.4 + howl (in) * gust * 0.9);
            });
        }

        // small far things: a blade on mail, a buckle, a creak of leather
        inline void clinks (Buf& b, sk::Rng& r, int count, double g)
        {
            const double len = b.seconds();
            for (int n = 0; n < count; ++n)
            {
                const double at = 0.1 + (len - 0.6) * r.uni(), a = g * r.uni() * r.uni(), f = r.range (900.0, 4200.0);
                b.mode (at, f, r.range (0.008, 0.03), a); b.mode (at, f * r.range (2.2, 2.9), r.range (0.004, 0.015), a * 0.6);
                b.burst (r, at, 0.002, a * 2.0, 2, f * 1.3, 1.5);
            }
        }

        inline void ambience (Buf& b, sk::Rng& r, int k)
        {
            const double len = b.seconds();
            if (k == 0) { wind (b, r, 1.0); return; }
            if (k == 1 || k == 3)   // the host: talk and shouting, far off
            {
                const int talk = k == 1 ? 260 : 150, shouts = k == 1 ? 50 : 130;
                for (int n = 0; n < talk; ++n)   voice (b, r, (len - 0.8) * r.uni(), r.range (0.2, 0.75), r.range (95.0, 220.0), 0.11 * r.range (0.3, 1.0), false);
                for (int n = 0; n < shouts; ++n) voice (b, r, (len - 1.3) * r.uni(), r.range (0.35, 1.2), r.range (150.0, 330.0), 0.2 * r.range (0.25, 1.0), true);
                wind (b, r, 0.16);
                if (k == 3) clinks (b, r, 90, 0.22);
                return;
            }
            if (k == 2)   // the march: many feet and their gear
            {
                for (double t = 0.1; t < len - 0.3; t += 0.53)
                    for (int n = 0; n < 26; ++n)
                    {
                        const double at = t + 0.09 * r.bip() * r.uni();
                        b.burst (r, at, r.range (0.012, 0.035), 0.55 * r.uni(), 0, r.range (220.0, 700.0), 0.8, 0.003);
                        b.burst (r, at + 0.004, 0.004, 0.1 * r.uni(), 2, r.range (2000.0, 5000.0), 1.0);
                    }
                clinks (b, r, 220, 0.2);
                wind (b, r, 0.2);
                return;
            }
            // k == 4: a camp: a low fire, a hammer on an anvil now and then, gear
            for (int n = 0; n < 420; ++n) b.burst (r, (len - 0.1) * r.uni(), 0.0005 + 0.002 * r.uni(), 0.3 * r.uni() * r.uni(), 2, r.range (1200.0, 7000.0), 1.5);
            for (double t = 0.6; t < len - 0.8; t += r.range (0.9, 2.2))   // a hammer on an anvil
            {
                for (double q : { 1.0, 2.62, 4.05, 5.9 }) b.mode (t, 615.0 * q * r.range (0.995, 1.005), 0.09 / std::sqrt (q), 0.22 / q);
                b.burst (r, t, 0.002, 0.4, 1, 1500.0, 0.7);
            }
            clinks (b, r, 60, 0.16);
            wind (b, r, 0.35);
        }

        // no DC, a short fade at both ends (a longer one on a bed), peak at -3 dB
        inline float finish (std::vector<float>& x, double sr, bool bed)
        {
            double px = 0.0, py = 0.0; const double r = 1.0 - tau * 18.0 / sr;
            for (auto& v : x) { const double y = (double) v - px + r * py; px = v; py = y; v = (float) y; }
            const size_t in = std::min (x.size(), (size_t) ((bed ? 0.35 : 0.0006) * sr)), out = std::min (x.size(), (size_t) ((bed ? 0.5 : 0.03) * sr));
            for (size_t i = 0; i < in; ++i) x[i] *= (float) i / (float) in;
            for (size_t i = 0; i < out; ++i) x[x.size() - 1 - i] *= (float) i / (float) out;
            float pk = 1.0e-6f;
            for (auto v : x) pk = std::max (pk, std::abs (v));
            for (auto& v : x) v *= 0.7f / pk;
            return 0.7f;
        }
    }

    // Makes the sound of every tile (the same every time: each tile has its own seed). `cancel` is polled between tiles.
    template <class Cancel>
    inline bool build (double sr, Kit& kit, Cancel&& cancelled)
    {
        kit.rate = sr;
        kit.audio.assign ((size_t) Dsp::SLOTS, {});
        kit.peak.assign ((size_t) Dsp::SLOTS, 0.0f);
        const long cap = (long) (kSlotSeconds * sr);
        for (int bk = 0; bk < kBanks; ++bk)
            for (int k = 0; k < kBankCount[bk]; ++k)
            {
                if (cancelled()) return false;
                if (bk == bDebris || bk == bGate) continue;   // the walls' debris and gate are not made: they are for your own samples
                const int s = kBankFirst[bk] + k;
                sk::Rng r; r.seed (20261230u + (unsigned) s * 977u);
                static const double seconds[kBanks] = { 0.55, 1.4, 0.7, 0.28, 3.2, 1.8, 3.6, 7.8, 0.0, 0.0 };
                make::Buf b (sr, bk == bHorn && k == 1 ? 2.8 : seconds[bk]);
                switch (bk)
                {
                    case bSteel:  make::clash (b, r, k); break;
                    case bFlight: make::arrow (b, r, k); break;
                    case bImpact: make::impact (b, r, k); break;
                    case bHoof:   make::hoof (b, r, k); break;
                    case bSiege:  make::siege (b, r, k); break;
                    case bDrum:   make::drum (b, r, k); break;
                    case bHorn:   make::horn (b, r, k); break;
                    default:      make::ambience (b, r, k); break;
                }
                kit.peak[(size_t) s] = make::finish (b.x, sr, bk == bCrowd);
                if ((long) b.x.size() > cap) b.x.resize ((size_t) cap);
                kit.audio[(size_t) s] = std::move (b.x);
            }
        return true;
    }
}
