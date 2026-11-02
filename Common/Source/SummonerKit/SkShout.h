#pragma once

// SkShout.h (opt-in): one synthetic human shout. War cries, roars, effort
// grunts, death screams, drilled chants ("HU!"), the moans of the wounded,
// two-syllable commands ("LOOSE!") and howls. A band-limited glottal saw
// (with a period-doubling growl and jitter) and breath noise through four
// formant filters, with a pitch, vowel and loudness contour per kind.
// Plain C++, no allocation; a few dozen can run at once.

#include "SkDsp.h"

namespace sk
{
    // PolyBLEP correction for a naive saw (phase 0..1, dt = increment per sample).
    inline double polyBlep (double p, double dt)
    {
        if (p < dt) { p /= dt; return p + p - p * p - 1.0; }
        if (p > 1.0 - dt) { p = (p - 1.0) / dt; return p * p + p + p + 1.0; }
        return 0.0;
    }

    struct Shout
    {
        enum Kind { Roar = 0, Grunt = 1, Scream = 2, Chant = 3, Moan = 4, Command = 5, Howl = 6 };

        bool on = false;
        int kind = 0;
        double t = 0.0, dur = 1.0;   // seconds

        // size: 1 = a grown man, > 1 bigger and lower, < 1 smaller and higher.
        // vowel: 0 A, 1 O, 2 U, 3 E, 4 I; -1 picks the kind's own.
        void start (double sampleRate, Rng& r, int k, double size = 1.0, double gain = 1.0, int vowel = -1)
        {
            sr = sampleRate; kind = k; on = true; t = 0.0;
            ph = r.uni(); subPh = 0.0; ctl = 0; jit = 0.0; jitT = 0.0; vibPh = r.uni();
            for (auto& f : bp) f.reset();
            src.s = 0.0; envNow = 0.0;
            size = clampd (size, 0.5, 2.0);
            amp = gain;
            const double pm = 1.0 / size;
            switch (k)
            {
                case Roar:    f0 = r.range (145.0, 215.0); dur = r.range (0.7, 2.0);  att = 0.06;  rough = r.range (0.35, 0.65); effort = 0.85; breath = 0.16; vib = 0.25; vA = 0; vB = 1; break;
                case Grunt:   f0 = r.range (105.0, 160.0); dur = r.range (0.12, 0.3); att = 0.008; rough = r.range (0.3, 0.55);  effort = 0.6;  breath = 0.45; vib = 0.0;  vA = r.chance (0.5) ? 2 : 0; vB = vA; break;
                case Scream:  f0 = r.range (250.0, 420.0); dur = r.range (0.5, 1.3);  att = 0.025; rough = r.range (0.45, 0.8);  effort = 1.0;  breath = 0.12; vib = 0.15; vA = 0; vB = 3; break;
                case Chant:   f0 = r.range (120.0, 165.0); dur = r.range (0.18, 0.3); att = 0.01;  rough = r.range (0.15, 0.35); effort = 0.75; breath = 0.12; vib = 0.0;  vA = 2; vB = 2; break;
                case Moan:    f0 = r.range (88.0, 128.0);  dur = r.range (1.2, 2.8);  att = 0.22;  rough = r.range (0.05, 0.2);  effort = 0.2;  breath = 0.35; vib = 0.3;  vA = 1; vB = 2; break;
                case Command: f0 = r.range (150.0, 200.0); dur = r.range (0.55, 0.9); att = 0.015; rough = r.range (0.2, 0.4);  effort = 0.9;  breath = 0.14; vib = 0.0;  vA = 1; vB = 0; break;
                default:      f0 = r.range (190.0, 290.0); dur = r.range (1.0, 2.0);  att = 0.12;  rough = r.range (0.15, 0.3);  effort = 0.8;  breath = 0.1;  vib = 0.35; vA = 1; vB = 2; break;
            }
            if (vowel >= 0) vA = vB = std::max (0, std::min (4, vowel));
            f0 *= pm;
            fmul = pm * r.range (0.94, 1.06);
            vibRate = r.range (4.6, 6.2);
            src.c = lpCoef (1400.0 + 5200.0 * effort, sr);
            update (r);
        }

        inline double tick (Rng& r)
        {
            if (! on) return 0.0;
            if (++ctl >= kCtl) { ctl = 0; update (r); }
            envNow += envStep;
            ph += inc;
            if (ph >= 1.0) { ph -= 1.0; subPh = subPh < 0.5 ? 0.5 : 0.0; }
            double s = 2.0 * ph - 1.0 - polyBlep (ph, inc);
            s *= 1.0 + rough * 0.55 * (subPh < 0.5 ? 1.0 : -1.0);   // period doubling: the growl
            const double n = r.bip();
            const double x = src.process (s * voiced + n * breath * 1.6);
            double y = bp[0].process (x) * 1.0 + bp[1].process (x) * 0.72 + bp[2].process (x) * (0.25 + 0.35 * effort) + bp[3].process (x) * 0.18 * effort;
            y += x * 0.06;
            t += 1.0 / sr;
            if (t >= dur) { on = false; return 0.0; }
            return y * envNow * amp * kNorm;
        }

    private:
        static constexpr int kCtl = 32;
        static constexpr double kNorm = 0.9;

        // F1..F4 of A, O, U, E, I (a man's voice).
        static void formants (double pos, double* f)
        {
            static const double tab[5][4] = { { 730, 1090, 2440, 3400 }, { 570, 840, 2410, 3300 }, { 300, 870, 2240, 3200 },
                                              { 530, 1840, 2480, 3500 }, { 270, 2290, 3010, 3600 } };
            pos = clampd (pos, 0.0, 4.0);
            const int i = std::min (3, (int) pos);
            const double u = pos - i;
            for (int k = 0; k < 4; ++k) f[k] = tab[i][k] + (tab[i + 1][k] - tab[i][k]) * u;
        }

        // the kind's pitch (semitones) and loudness at u = t / dur
        void contour (double u, double& semi, double& lvl) const
        {
            const double tail = std::min (1.0, (1.0 - u) * dur / std::max (0.02, rel()));
            lvl = std::min (1.0, t / att) * clampd (tail, 0.0, 1.0);
            switch (kind)
            {
                case Roar:    semi = 2.0 * std::min (1.0, u / 0.2) - 5.0 * std::max (0.0, (u - 0.75) / 0.25); break;
                case Grunt:   semi = 1.0 - 6.0 * u; break;
                case Scream:  semi = (u < 0.1 ? 3.0 * u / 0.1 : 3.0 - 13.0 * std::pow ((u - 0.1) / 0.9, 1.4)); break;
                case Chant:   semi = -2.0 * std::max (0.0, (u - 0.6) / 0.4); break;
                case Moan:    semi = (u < 0.3 ? u / 0.3 : 1.0 - 5.0 * (u - 0.3) / 0.7); break;
                case Command:
                {
                    // two syllables: a short one, a breath, a longer one higher up
                    if (u < 0.32) semi = 0.0;
                    else semi = 3.0 - 5.0 * (u - 0.32) / 0.68;
                    const double gap = clampd (std::abs (u - 0.37) / 0.05, 0.0, 1.0);
                    lvl *= 0.08 + 0.92 * gap;
                    break;
                }
                default:      semi = (u < 0.4 ? -3.0 + 8.0 * u / 0.4 : 5.0 - 11.0 * (u - 0.4) / 0.6); break;
            }
        }
        double rel() const
        {
            switch (kind) { case Grunt: return 0.06; case Chant: return 0.07; case Command: return 0.12; case Moan: return 0.6; default: return 0.3 * dur; }
        }

        void update (Rng& r)
        {
            const double u = clampd (t / dur, 0.0, 1.0);
            double semi = 0.0, lvl = 0.0;
            contour (u, semi, lvl);
            jitT -= kCtl / sr;
            if (jitT <= 0.0) { jitT = 0.03; jitTarget = r.bip(); }
            jit += (jitTarget - jit) * 0.3;
            vibPh += vibRate * kCtl / sr; vibPh -= std::floor (vibPh);
            semi += vib * sin01 (vibPh) * std::min (1.0, u * 4.0) + jit * (0.25 + 0.6 * rough);
            const double f = f0 * std::pow (2.0, semi / 12.0);
            inc = clampd (f / sr, 0.0, 0.45);
            voiced = 1.0 - breath * 0.5;

            double fa[4];
            const double vp = kind == Command ? (u < 0.35 ? (double) vA : (double) vB) : vA + (vB - vA) * clampd ((u - 0.3) / 0.6, 0.0, 1.0);
            formants (vp, fa);
            const double open = 1.0 + 0.12 * effort * lvl;   // a louder shout opens the jaw: F1 up
            bp[0].bandpass (sr, fa[0] * fmul * open, 5.0);
            bp[1].bandpass (sr, fa[1] * fmul, 7.0);
            bp[2].bandpass (sr, fa[2] * fmul, 9.0);
            bp[3].bandpass (sr, fa[3] * fmul, 9.0);
            envStep = (lvl - envNow) / kCtl;
        }

        double sr = 48000.0, f0 = 150.0, fmul = 1.0, amp = 1.0, att = 0.05, rough = 0.3, effort = 0.8, breath = 0.15, vib = 0.2;
        double ph = 0.0, subPh = 0.0, inc = 0.0, voiced = 1.0, jit = 0.0, jitT = 0.0, jitTarget = 0.0, vibPh = 0.0, vibRate = 5.0;
        double envNow = 0.0, envStep = 0.0;
        int vA = 0, vB = 0, ctl = 0;
        Biquad bp[4];
        Lp1 src;
    };
}
