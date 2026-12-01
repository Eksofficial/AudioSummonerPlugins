#pragma once

// Delve's one-shot voices (plain C++, no JUCE, no allocation): drips, creaks, knocks, whispers, scrapes, chimes, shouts, metal, a breath,
// claws, a footstep, a drum, and the big ones (a sting, a rumble, a shatter). Every voice is made from numbers (the `Voice::start`
// arguments) and a random stream, so the same numbers always give the same sound.

#include "SkDsp.h"
#include "SkShout.h"
#include "SkSpatial.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace dlv
{
    inline uint32_t hash32 (uint32_t x)
    {
        x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
        return x;
    }
    inline uint32_t hashMix (uint32_t a, uint32_t b, uint32_t c = 0u)
    {
        return hash32 (a * 0x9E3779B1u ^ hash32 (b + 0x7F4A7C15u) ^ hash32 (c * 0x85EBCA6Bu + 17u));
    }
    inline double hash01 (uint32_t a, uint32_t b, uint32_t c = 0u) { return (double) (hashMix (a, b, c) >> 8) * (1.0 / 16777216.0); }

    // a sine from a phase 0..1 (a table with interpolation; the same value for the same phase)
    inline const float* sinTable()
    {
        static const std::vector<float> t = []
        {
            std::vector<float> v (8193);
            for (int i = 0; i <= 8192; ++i) v[(size_t) i] = (float) std::sin (2.0 * 3.14159265358979323846 * (double) i / 8192.0);
            return v;
        }();
        return t.data();
    }
    inline double sinPh (double ph01)
    {
        const float* t = sinTable();
        double x = (ph01 - std::floor (ph01)) * 8192.0;
        const int i = (int) x;
        const double f = x - (double) i;
        return (double) t[i] + f * (double) (t[i + 1] - t[i]);
    }

    enum VType
    {
        vNone = 0, vDrip, vCreak, vKnock, vWhisper, vScrape, vChime, vShout, vMetal,    // 1..8 are the event kinds
        vBreath, vSkitter, vStep, vTom, vSting, vRumble, vShatter
    };

    struct Voice
    {
        bool on = false;
        int type = vNone;
        double sr = 48000.0, t = 0.0, dur = 1.0, wait = 0.0;   // seconds; wait = seconds before it starts
        double gain = 1.0, send = 0.0;
        sk::Pan pan;
        sk::Lp1 dist;          // the distance (air) low-pass
        sk::Rng rng;
        double p[8] = {};
        double ph[8] = {};
        double tk[24] = {}, fk[24] = {};
        int nk = 0, ci = 0, ctl = 0;
        sk::Biquad bq[3];
        sk::Lp1 lp;
        sk::Shout shout;
        double envNow = 0.0;

        static constexpr double kPi = 3.14159265358979323846;

        bool finished() const { return ! on; }

        // evens the voices out: each one's raw peak (measured over six seeds) comes to about 1
        static double normOf (int ty)
        {
            switch (ty)
            {
                case vDrip: return 1.0;   case vCreak: return 4.0;  case vKnock: return 0.7;  case vWhisper: return 1.0;
                case vScrape: return 1.8; case vChime: return 0.78; case vShout: return 1.9;  case vMetal: return 0.68;
                case vBreath: return 0.65; case vSkitter: return 0.42; case vStep: return 0.92; case vTom: return 0.94;
                case vSting: return 0.83; case vRumble: return 0.62; case vShatter: return 0.6; default: return 1.0;
            }
        }

        // type, a seed for the random stream, up to four numbers (see each type)
        void start (double sampleRate, int ty, uint32_t seed, double a, double b, double c, double d, double delaySeconds = 0.0)
        {
            sr = sampleRate; type = ty; on = true; t = 0.0; wait = delaySeconds; ctl = 0; ci = 0; nk = 0; envNow = 0.0;
            rng.seed (seed);
            for (auto& x : ph) x = 0.0;
            for (auto& f : bq) f.reset();
            lp.s = 0.0;
            p[0] = a; p[1] = b; p[2] = c; p[3] = d;
            switch (type)
            {
                case vDrip:    dur = 9.0 * p[1] + 0.05; break;                                   // a = Hz, b = decay seconds
                case vCreak:   dur = c; p[4] = rng.range (0.25, 0.9); break;                      // a = slip Hz, b = centre Hz, c = seconds, d = sweep
                case vKnock:   p[4] = std::max (1.0, std::floor (b)); dur = p[4] * c + 6.0 * d + 0.1; break;   // a = Hz, b = hits, c = spacing, d = decay
                case vWhisper: dur = c; nk = (int) std::max (3.0, std::min (8.0, b));              // b = syllables, c = seconds
                    for (int i = 0; i < nk; ++i) tk[i] = rng.range (0.4, 1.0);                     // each syllable's loudness
                    break;
                case vScrape:  dur = d; break;                                                    // a = start Hz, b = end Hz, c = AM Hz, d = seconds
                case vChime:   // Bell of Silence's bell: eight inharmonic partials (the lowest a hum an octave under), a felt roll-off, a soft strike
                {                                                                                  // a = Hz, b = felt (0 clear .. 1 very dull), d = decay scale
                    static const double ratio[8] = { 0.5, 1.0, 1.19, 1.56, 2.0, 2.51, 2.66, 3.3 };
                    static const double ba[8]    = { 0.50, 1.0, 0.55, 0.40, 0.45, 0.20, 0.18, 0.08 };
                    static const double tau[8]   = { 1.4, 1.0, 0.7, 0.55, 0.4, 0.3, 0.25, 0.15 };
                    const double fc = 2200.0 - 1500.0 * std::max (0.0, std::min (1.0, b));
                    const double tsc = d * std::sqrt (196.0 / std::max (60.0, a));
                    double slowest = 0.0;
                    for (int i = 0; i < 8; ++i)
                    {
                        const double f = a * ratio[i];
                        fk[i] = f; tk[i] = std::max (0.05, tau[i] * tsc);
                        ph[i] = 0.0;
                        slowest = std::max (slowest, tk[i]);
                        fk[8 + i] = f < sr * 0.45 ? ba[i] / (1.0 + (f / fc) * (f / fc)) : 0.0;
                    }
                    dur = std::min (9.0, 8.0 * slowest);
                    break;
                }
                case vShout:   shout.start (sr, rng, (int) b, c, 1.0); dur = 10.0; break;         // b = kind, c = size
                case vMetal:   dur = 0.4 + 2.2 * d;                                               // a = Hz, d = decay scale
                    for (int i = 0; i < 6; ++i) fk[i] = 1.0 + rng.uni() * 7.5;
                    break;
                case vBreath:  dur = c; break;                                                    // a = Hz, b = rasp, c = seconds
                case vSkitter: nk = (int) std::max (4.0, std::min (22.0, b));                      // b = clicks, a = centre Hz
                {
                    double tt = 0.0;
                    for (int i = 0; i < nk; ++i) { tk[i] = tt; fk[i] = rng.range (0.5, 1.0); tt += rng.range (0.014, 0.075) * (rng.chance (0.2) ? 2.5 : 1.0); }
                    dur = tt + 0.05;
                    break;
                }
                case vStep:    dur = 0.55; break;                                                 // a = Hz, b = noise
                case vTom:     dur = d; break;                                                    // a = Hz, b = drop, c = noise, d = seconds
                case vSting:   dur = 5.5; break;                                                  // a = root Hz
                case vRumble:  dur = 5.0; break;
                case vShatter: dur = 1.9; nk = 20;
                    for (int i = 0; i < nk; ++i) { tk[i] = rng.uni() * rng.uni() * 1.0; fk[i] = rng.range (2200.0, 9000.0); }
                    break;
                default: on = false; break;
            }
            lp.c = sk::lpCoef (type == vStep ? 900.0 : (type == vTom ? 800.0 : (type == vSting ? 2500.0 : 1500.0)), sr);
            if (type == vCreak || type == vWhisper || type == vScrape) setBands (0.0);
        }

        inline double noise() { return rng.bip(); }

        void setBands (double u)
        {
            switch (type)
            {
                case vCreak:
                {
                    const double sw = 1.0 + p[3] * (u - 0.5);
                    bq[0].bandpass (sr, p[1] * sw, 7.0);
                    bq[1].bandpass (sr, p[1] * 2.45 * sw, 9.0);
                    break;
                }
                case vWhisper:
                    bq[0].bandpass (sr, 1500.0 + 900.0 * u + 500.0 * p[0], 3.2);
                    bq[1].bandpass (sr, 3300.0 + 1700.0 * (1.0 - u), 3.6);
                    break;
                case vScrape:
                    bq[0].bandpass (sr, p[0] + (p[1] - p[0]) * u, 2.6);
                    break;
                default: break;
            }
        }

        // one sample (before the voice's gain, distance filter and pan)
        inline double tick()
        {
            if (! on) return 0.0;
            if (wait > 0.0) { wait -= 1.0 / sr; return 0.0; }
            const double dt = 1.0 / sr, u = t / dur;
            double y = 0.0;
            switch (type)
            {
                case vDrip:
                {
                    const double f = p[0] * (1.0 + 0.3 * std::exp (-t / 0.014));
                    ph[0] += f * dt; ph[1] += 2.31 * f * dt;
                    const double e = std::exp (-t / p[1]) * (t < 0.0008 ? t / 0.0008 : 1.0);
                    y = (std::sin (2.0 * kPi * ph[0]) + 0.3 * std::sin (2.0 * kPi * ph[1]) * std::exp (-t / (0.4 * p[1]))) * e * 0.8;
                    break;
                }
                case vCreak:
                {
                    if (++ctl >= 64) { ctl = 0; setBands (u); }
                    const double fs = p[0] * (1.0 + 0.28 * std::sin (2.0 * kPi * (2.3 * t + p[4])) + 0.1 * noise());
                    ph[0] += fs * dt;
                    double x = 0.012 * noise();
                    if (ph[0] >= 1.0) { ph[0] -= 1.0; x += 1.0 + 0.4 * noise(); }
                    y = (bq[0].process (x) + 0.6 * bq[1].process (x)) * 9.0;
                    y *= std::pow (std::sin (kPi * std::min (1.0, u)), 1.4);
                    break;
                }
                case vKnock:
                {
                    const int h = std::min ((int) p[4] - 1, (int) (t / p[2]));
                    const double tt = t - (double) h * p[2];
                    const double f = p[0] * (1.0 + 0.9 * std::exp (-tt / 0.012));
                    ph[0] += f * dt;
                    const double e = std::exp (-tt / p[3]) * (tt < 0.0015 ? tt / 0.0015 : 1.0);
                    const double click = lp.process (noise()) * std::exp (-tt / 0.007);
                    y = std::sin (2.0 * kPi * ph[0]) * e + click * 1.6;
                    break;
                }
                case vWhisper:
                {
                    if (++ctl >= 64) { ctl = 0; setBands (u); }
                    const double s = u * (double) nk;
                    const int si = std::min (nk - 1, (int) s);
                    const double loc = s - (double) si;
                    const double e = std::pow (std::sin (kPi * loc), 2.0) * tk[si] * std::pow (std::sin (kPi * std::min (1.0, u)), 0.8);
                    const double x = noise();
                    y = (bq[0].process (x) + 0.8 * bq[1].process (x)) * e * 1.7;
                    break;
                }
                case vScrape:
                {
                    if (++ctl >= 64) { ctl = 0; setBands (u); }
                    ph[0] += p[2] * (1.0 + 0.4 * std::sin (2.0 * kPi * 3.1 * t)) * dt;
                    if (ph[0] >= 1.0) ph[0] -= 1.0;
                    const double am = 0.35 + 0.65 * std::abs (std::sin (kPi * ph[0] * 2.0)) * (0.6 + 0.4 * noise());
                    y = bq[0].process (noise()) * am * 1.5 * std::pow (std::sin (kPi * std::min (1.0, u)), 1.2);
                    break;
                }
                case vChime:
                {
                    for (int i = 0; i < 8; ++i)
                    {
                        if (fk[8 + i] == 0.0) continue;
                        ph[i] += fk[i] * dt;
                        y += fk[8 + i] * std::sin (2.0 * kPi * ph[i]) * std::exp (-t / tk[i]);
                    }
                    y *= (1.0 - std::exp (-t / 0.0012)) * 0.7;   // the strike is soft (about 3 ms)
                    break;
                }
                case vShout:
                    y = shout.tick (rng);
                    if (! shout.on) on = false;
                    break;
                case vMetal:
                {
                    for (int i = 0; i < 6; ++i)
                    {
                        const double f = p[0] * fk[i];
                        if (f > sr * 0.45) continue;
                        ph[i] += f * dt;
                        y += std::sin (2.0 * kPi * ph[i]) * std::exp (-t / ((0.12 + 0.5 * p[3]) / std::sqrt (fk[i]))) * (1.0 / (1.0 + 0.3 * (double) i));
                    }
                    y = y * 0.4 + noise() * std::exp (-t / 0.004) * 0.5;
                    y *= (t < 0.0008 ? t / 0.0008 : 1.0);
                    break;
                }
                case vBreath:
                {
                    const double e = std::pow (std::sin (kPi * std::min (1.0, u)), 2.0) * (u < 0.42 ? 0.65 : 1.0);
                    const double x = noise();
                    ph[0] += 5.5 * dt;
                    const double rasp = 1.0 + p[1] * 0.5 * std::sin (2.0 * kPi * ph[0]);
                    if (++ctl >= 64) { ctl = 0; bq[0].bandpass (sr, p[0] * (0.8 + 0.5 * e), 0.9); bq[1].highpass (sr, 3800.0, 0.7); }
                    y = (bq[0].process (x) * 1.3 + bq[1].process (x) * 0.22) * e * rasp * 1.6;
                    break;
                }
                case vSkitter:
                {
                    while (ci + 1 < nk && t >= tk[ci + 1]) ++ci;
                    const double tt = t - tk[ci];
                    if (++ctl >= 64) { ctl = 0; bq[0].bandpass (sr, p[0] * (0.7 + 0.6 * fk[ci]), 2.2); }
                    y = bq[0].process (noise()) * std::exp (-tt / 0.0035) * fk[ci] * 2.6;
                    break;
                }
                case vStep:
                {
                    ph[0] += p[0] * (1.0 + 0.7 * std::exp (-t / 0.02)) * dt;
                    y = std::sin (2.0 * kPi * ph[0]) * std::exp (-t / 0.085) * (t < 0.002 ? t / 0.002 : 1.0)
                        + lp.process (noise()) * std::exp (-t / 0.018) * p[1];
                    break;
                }
                case vTom:
                {
                    ph[0] += p[0] * (1.0 + p[1] * std::exp (-t / 0.022)) * dt;
                    y = std::sin (2.0 * kPi * ph[0]) * std::exp (-t / (0.28 * dur)) * (t < 0.002 ? t / 0.002 : 1.0)
                        + lp.process (noise()) * std::exp (-t / 0.012) * p[2];
                    break;
                }
                case vSting:
                {
                    static const double semi[5] = { 0.0, 1.0, 6.0, 7.0, 13.0 };
                    const double rise = std::min (1.0, t / 0.35), fall = std::exp (-std::max (0.0, t - 0.35) / 1.9);
                    for (int i = 0; i < 5; ++i)
                    {
                        const double f = p[0] * std::pow (2.0, semi[i] / 12.0) * (1.0 + 0.012 * (1.0 - std::exp (-t / 1.5)));
                        ph[i] += f * dt;
                        y += std::sin (2.0 * kPi * ph[i]) * (1.0 / (1.0 + 0.4 * (double) i)) + 0.35 * std::sin (4.0 * kPi * ph[i]);
                    }
                    y = (y * 0.32 + lp.process (noise()) * 0.25 * rise) * rise * fall * (1.0 + 2.2 * std::exp (-t / 0.05) * (t > 0.35 ? 1.0 : 0.0));
                    break;
                }
                case vRumble:
                {
                    const double e = std::min (1.0, t / 0.5) * std::exp (-std::max (0.0, t - 0.5) / 1.6);
                    if (++ctl >= 32) { ctl = 0; lp.c = sk::lpCoef (30.0 + 170.0 * std::exp (-t / 1.2), sr); }
                    ph[0] += 38.0 * dt; ph[1] += 54.0 * dt;
                    y = (lp.process (noise()) * 5.0 + 0.5 * std::sin (2.0 * kPi * ph[0]) + 0.3 * std::sin (2.0 * kPi * ph[1])) * e;
                    break;
                }
                case vShatter:
                {
                    const double e = std::exp (-t / 0.06);
                    if (++ctl >= 64) { ctl = 0; bq[0].highpass (sr, 2600.0 + 1800.0 * std::exp (-t / 0.2), 0.8); }
                    y = bq[0].process (noise()) * e * 0.9;
                    for (int i = 0; i < nk; ++i)
                    {
                        const double tt = t - tk[i];
                        if (tt < 0.0 || tt > 0.5) continue;
                        y += 0.28 * std::sin (2.0 * kPi * fk[i] * tt) * std::exp (-tt / 0.07) * (tt < 0.0006 ? tt / 0.0006 : 1.0);
                    }
                    break;
                }
                default: break;
            }
            y *= normOf (type);
            t += dt;
            if (t >= dur) on = false;
            else if (dur - t < 0.15) y *= (dur - t) / 0.15;   // never ends on a step
            return std::isfinite (y) ? y : 0.0;
        }
    };
}
