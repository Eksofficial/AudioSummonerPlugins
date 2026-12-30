#pragma once

// Siegecraft STARTER SOUNDS. Siegecraft plays your sounds; with none loaded and nothing played into its track it is
// silent. The starter kit fills every tile with a sound made for it (2.16.0; before, one short synthetic take was cut up
// by Build From Input, and it sounded like a synthesiser). Each sound is built the way the real thing sounds: blades as
// two ringing bars with the click of contact, skins as drum modes, hooves as heel and toe on turf, horns as lips and a
// bell, the crowd as hundreds of separate voices. No recordings are used.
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

        // a blade: the modes of a free bar (not harmonic), each a close pair that beats; the higher ones die sooner
        inline void blade (Buf& b, sk::Rng& r, double at, double f0, double ring, double g)
        {
            static const double ratio[9] = { 1.0, 2.756, 5.404, 8.933, 13.34, 18.64, 1.73, 4.11, 7.2 };
            static const double amp[9]   = { 0.9, 1.0,   0.75,  0.45,  0.22,  0.1,   0.55, 0.3,  0.18 };
            for (int k = 0; k < 9; ++k)
            {
                const double f = f0 * ratio[k] * r.range (0.985, 1.015);
                const double d = ring / (1.0 + f / 3500.0) * r.range (0.7, 1.25);
                const double a = g * amp[k] * r.range (0.6, 1.0) * 0.16;
                b.mode (at, f, d, a);
                b.mode (at, f * r.range (1.0015, 1.006), d * 0.8, a * 0.6);
            }
            for (int k = 0; k < 26; ++k)   // and the crowd of small ones that makes it a blade rather than a bell
            {
                const double f = f0 * std::pow (2.0, r.range (1.4, 4.6));
                b.mode (at, f, ring * r.range (0.04, 0.3) / (1.0 + f / 6000.0), g * r.range (0.006, 0.026));
            }
        }

        inline void clash (Buf& b, sk::Rng& r, int kind)
        {
            const double g = 1.0;
            b.burst (r, 0.001, 0.0035, 1.7 * g, 1, 1500.0, 0.7);                       // the edge meeting the edge
            b.burst (r, 0.001, 0.045, 0.16 * g, 1, 3200.0, 0.7);
            b.burst (r, 0.001, 0.012, 0.6 * g, 2, r.range (3000.0, 5000.0), 1.2);
            if (kind == 3)   // a blade on a shield: a wooden body and an iron boss
            {
                for (double f : { 118.0, 196.0, 311.0, 468.0, 702.0 }) b.mode (0.001, f * r.range (0.97, 1.03), 0.045 + 6.0 / f * r.range (0.6, 1.4), 0.28);
                blade (b, r, 0.001, r.range (330.0, 420.0), 0.05, 0.55);
                blade (b, r, 0.001, r.range (900.0, 1100.0), 0.06, 0.5);
                b.burst (r, 0.001, 0.03, 0.55, 0, 700.0, 0.8);
                return;
            }
            const double f0 = kind == 0 ? r.range (380.0, 460.0) : (kind == 1 ? r.range (520.0, 620.0) : r.range (290.0, 350.0));
            b.burst (r, 0.001, 0.02, 1.4 * g, 2, r.range (800.0, 1100.0), 1.0);        // the weight behind it
            blade (b, r, 0.001, f0, kind == 2 ? 0.05 : 0.065, g);
            blade (b, r, 0.0015, f0 * r.range (1.18, 1.45), kind == 2 ? 0.04 : 0.05, 0.8 * g);
            const double bounce = r.range (0.014, 0.034);                              // the blades meet again as they part
            b.burst (r, bounce, 0.0016, 0.7, 1, 2500.0, 0.7);
            blade (b, r, bounce, f0 * r.range (0.99, 1.01), 0.045, 0.3);
            if (kind == 1 || kind == 2)   // and slide: a rough scrape
            {
                Flt band; double grain = 0.0, held = 0.0;
                const double len = kind == 2 ? 0.11 : 0.07, from = r.range (2600.0, 3400.0), to = r.range (5200.0, 7000.0);
                int n = 0;
                b.add (bounce + 0.004, len, [&] (double t)
                {
                    if ((n++ & 63) == 0) band.set (2, from + (to - from) * t / len, 7.0, b.sr);
                    if (--held <= 0.0) { held = r.range (0.0004, 0.003) * b.sr; grain = r.uni() * r.uni(); }
                    return 3.0 * grain * band (r.bip()) * std::sin (3.14159265 * t / len);
                });
            }
        }

        // an arrow going by: air over the shaft and the flutter of its fletching, falling in pitch as it passes
        inline void arrow (Buf& b, sk::Rng& r, int k)
        {
            const double len = b.seconds(), pass = len * 0.58, flutter = r.range (38.0, 62.0), f0 = k == 0 ? 2600.0 : 1800.0;
            Flt hi, lo, whistle; double ph = 0.0; int n = 0;
            b.add (0.0, len, [&] (double t)
            {
                const double u = (t - pass) / 0.13;
                const double dop = 1.0 - 0.28 * std::tanh (u * 1.4);                     // coming, then going
                if ((n++ & 31) == 0)
                {
                    hi.set (2, f0 * dop, 1.6, b.sr); lo.set (2, 0.34 * f0 * dop, 1.1, b.sr);
                    whistle.set (2, 1.45 * f0 * dop, 28.0, b.sr);
                }
                const double near = 1.0 / (1.0 + u * u * 1.6);
                const double env = (0.06 + 0.94 * near) * std::min (1.0, t / 0.08) * std::min (1.0, (len - t) / 0.12);
                ph += flutter * dop / b.sr; if (ph >= 1.0) ph -= 1.0;
                const double fl = 0.68 + 0.32 * std::pow (0.5 + 0.5 * std::sin (tau * ph), 3.0) * 2.0;
                const double in = r.bip();
                return env * fl * (1.7 * hi (in) + 1.1 * lo (in) + (k == 0 ? 2.4 : 1.2) * whistle (in));
            });
        }

        inline void impact (Buf& b, sk::Rng& r, int k)
        {
            if (k == 0)   // an arrow into wood: the crack, the board, and the shaft left quivering
            {
                b.burst (r, 0.001, 0.0015, 1.5, 1, 1200.0, 0.7);
                for (double f : { 182.0, 405.0, 690.0, 1130.0, 1720.0, 2600.0 }) b.mode (0.001, f * r.range (0.95, 1.05), 0.012 + 9.0 / f, 0.36);
                b.burst (r, 0.001, 0.014, 0.9, 2, 900.0, 0.8);
                const double buzz = r.range (34.0, 46.0);
                Flt body; body.set (2, 720.0, 2.5, b.sr);
                b.add (0.02, 0.45, [&] (double t)
                {
                    const double flap = std::pow (std::max (0.0, std::sin (tau * buzz * t * (1.0 + 0.25 * t))), 6.0);
                    return 1.3 * flap * body (r.bip()) * std::exp (-t / 0.11);
                });
                return;
            }
            // into earth and leather: a dull, heavy slap with grit
            double ph = 0.0;
            b.add (0.001, 0.35, [&] (double t)
            {
                ph += (62.0 + 110.0 * std::exp (-t / 0.012)) / b.sr;
                return 0.8 * std::sin (tau * ph) * std::exp (-t / 0.045) * std::min (1.0, t / 0.001);
            });
            b.burst (r, 0.001, 0.02, 1.4, 0, 1100.0, 0.7, 0.0008);
            b.burst (r, 0.001, 0.004, 0.8, 2, 2200.0, 0.8);
            for (int n = 0; n < 40; ++n) b.burst (r, 0.012 + 0.16 * r.uni() * r.uni(), 0.0008 + 0.0015 * r.uni(), 0.28 * r.uni(), 2, r.range (900.0, 4500.0), 2.0);
        }

        // one hoof on turf over stone: the heel, then the toe, the hollow "clop" of the hoof and the dirt it throws
        inline void hoof (Buf& b, sk::Rng& r, int k)
        {
            const double gap = r.range (0.016, 0.026), clop = k == 0 ? r.range (620.0, 720.0) : r.range (470.0, 560.0);
            for (int c = 0; c < 2; ++c)
            {
                const double at = 0.001 + gap * c, g = c == 0 ? 0.75 : 1.0;
                b.burst (r, at, 0.0018, 1.1 * g, 2, r.range (1800.0, 2600.0), 0.9);
                b.burst (r, at, 0.009, 1.0 * g, 2, clop * (c == 0 ? 0.92 : 1.0), 4.5);
                b.mode (at, clop * r.range (0.98, 1.02), 0.013, 0.3 * g);
                b.mode (at, clop * 1.63, 0.008, 0.16 * g);
                double ph = 0.0;
                b.add (at, 0.16, [&] (double t)
                {
                    ph += (68.0 + 60.0 * std::exp (-t / 0.008)) / b.sr;
                    return 0.55 * g * std::sin (tau * ph) * std::exp (-t / 0.022) * std::min (1.0, t / 0.0012);
                });
                b.burst (r, at, 0.016, 0.45 * g, 0, 500.0, 0.7, 0.001);
            }
            for (int n = 0; n < 34; ++n) b.burst (r, gap + 0.008 + 0.11 * r.uni() * r.uni(), 0.0006 + 0.001 * r.uni(), 0.2 * r.uni(), 2, r.range (1500.0, 6000.0), 1.8);
        }

        // siege fire: the low blow, the crash, then timber and stones coming down
        inline void siege (Buf& b, sk::Rng& r, int k)
        {
            double ph = 0.0, ph2 = 0.0;
            const double f = k == 0 ? 46.0 : 38.0;
            b.add (0.001, 3.0, [&] (double t)
            {
                ph  += f * (1.0 + 1.6 * std::exp (-t / 0.05)) / b.sr;
                ph2 += f * 1.52 * (1.0 + 0.8 * std::exp (-t / 0.04)) / b.sr;
                return std::min (1.0, t / 0.003) * (0.95 * std::sin (tau * ph) * std::exp (-t / (k == 0 ? 0.42 : 0.6)) + 0.4 * std::sin (tau * ph2) * std::exp (-t / 0.22));
            });
            b.burst (r, 0.001, 0.02, 1.3, 0, 3800.0, 0.7);
            b.burst (r, 0.001, 0.18, 1.1, 0, 620.0, 0.7, 0.002);
            b.burst (r, 0.01, 0.55, 2.2, 0, 150.0, 0.7, 0.01);
            for (int n = 0; n < (k == 0 ? 14 : 8); ++n)   // timber splitting
            {
                const double at = 0.01 + 0.5 * r.uni() * r.uni(), fm = r.range (190.0, 900.0);
                b.burst (r, at, 0.004, 0.55 * r.uni(), 2, fm * 2.3, 1.5);
                b.mode (at, fm, r.range (0.012, 0.045), 0.16 * r.uni());
            }
            const int stones = k == 0 ? 130 : 320;
            for (int n = 0; n < stones; ++n)   // rubble
            {
                const double u = r.uni(), at = 0.08 + 2.1 * u * u, fall = std::exp (-at / 0.8);
                b.burst (r, at, 0.0012 + 0.006 * r.uni() * r.uni(), 0.8 * r.uni() * r.uni() * fall, 2, r.range (350.0, 3500.0), 1.4);
            }
        }

        // a war drum: the modes of a struck skin (not harmonic), sagging in pitch after the blow, and the stick
        inline void drum (Buf& b, sk::Rng& r, int k)
        {
            static const double ratio[8] = { 1.0, 1.593, 2.136, 2.296, 2.653, 2.918, 3.156, 3.5 };
            static const double amp[8]   = { 1.0, 0.55,  0.35,  0.3,   0.22,  0.18,  0.13,  0.1 };
            const double f0 = k == 0 ? 62.0 : (k == 1 ? 92.0 : 128.0), ring = k == 0 ? 0.55 : (k == 1 ? 0.34 : 0.22);
            for (int m = 0; m < 8; ++m)
            {
                double ph = r.uni() * 0.02;
                const double f = f0 * ratio[m] * r.range (0.99, 1.01), d = ring / (1.0 + 0.9 * m), a = 0.62 * amp[m];
                b.add (0.001, d * 7.0, [&] (double t)
                {
                    ph += f * (1.0 + 0.16 * std::exp (-t / 0.035)) / b.sr;
                    return a * std::sin (tau * ph) * std::exp (-t / d) * std::min (1.0, t / 0.0015);
                });
            }
            b.burst (r, 0.001, 0.008, 2.4, 2, k == 2 ? 3200.0 : 2100.0, 0.8);
            b.burst (r, 0.001, 0.045, 1.3, 2, 380.0 + 170.0 * k, 0.9, 0.001);
            for (double f : { 4.6, 6.3, 8.1 }) b.mode (0.001, f0 * f * r.range (0.97, 1.03), ring * 0.14, 0.1);   // the shell
        }

        // a war horn: two blowers a little apart. Each partial rises with how hard it is blown, the bell picks out two
        // bands, the pitch scoops up into the note, and there is breath in it
        inline void horn (Buf& b, sk::Rng& r, int k)
        {
            const double len = b.seconds(), f0 = k == 0 ? 116.5 : 155.6;
            for (int p = 0; p < 2; ++p)
            {
                const double f = f0 * (p == 0 ? 1.0 : r.range (1.004, 1.009)), late = p == 0 ? 0.0 : r.range (0.03, 0.07), vibF = r.range (4.2, 5.4);
                double ph = 0.0, jit = 0.0;
                double a[24]; for (int h = 0; h < 24; ++h) a[h] = 0.0;
                Flt breath; breath.set (2, 900.0, 0.8, b.sr);
                int n = 0; double env = 0.0;
                b.add (late, len - late, [&] (double t)
                {
                    const double left = len - late - t;
                    env = std::min (1.0, t / 0.28) * std::min (1.0, left / 0.5) * (0.86 + 0.14 * std::min (1.0, t / 1.6));
                    env *= env * (3.0 - 2.0 * env);
                    jit += 0.0015 * (r.bip() - jit);
                    const double scoop = std::pow (2.0, -(1.6 * std::exp (-t / 0.11)) / 12.0);
                    const double sag = std::pow (2.0, -(0.7 * std::max (0.0, 0.35 - left) / 0.35) / 12.0);
                    const double vib = 1.0 + 0.004 * std::min (1.0, t / 1.2) * std::sin (tau * vibF * t) + 0.05 * jit;
                    const double fn = f * scoop * sag * vib;
                    if ((n++ & 63) == 0)
                        for (int h = 0; h < 24; ++h)
                        {
                            const double fh = fn * (h + 1);
                            const double bell = 0.25 + 1.0 / (1.0 + std::pow ((fh - 520.0) / 260.0, 2.0)) + 0.55 / (1.0 + std::pow ((fh - 1350.0) / 450.0, 2.0));
                            const double bright = std::exp (-(double) h * fn / (260.0 + 1500.0 * env));
                            a[h] = fh < 0.45 * b.sr ? bell * bright / std::pow (h + 1.0, 0.35) : 0.0;
                        }
                    ph += fn / b.sr; if (ph >= 1.0) ph -= 1.0;
                    // the partials by recurrence (one sine each would cost twenty times as much)
                    const double s1 = std::sin (tau * ph), c2 = 2.0 * std::cos (tau * ph);
                    double prev = 0.0, cur = s1, sum = 0.0;
                    for (int h = 0; h < 24; ++h) { sum += a[h] * cur; const double nx = c2 * cur - prev; prev = cur; cur = nx; }
                    return env * (0.2 * std::tanh (0.55 * sum) / 0.55 + 0.05 * breath (r.bip()) * (1.0 + 2.0 * std::exp (-t / 0.1)));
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
            for (double t = 0.6; t < len - 0.8; t += r.range (0.9, 2.2)) { blade (b, r, t, r.range (610.0, 640.0), 0.07, 0.3); b.burst (r, t, 0.002, 0.4, 1, 1500.0, 0.7); }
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
