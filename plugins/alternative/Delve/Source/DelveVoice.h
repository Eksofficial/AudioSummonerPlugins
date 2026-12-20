#pragma once

// Delve's one-shot voices (plain C++, no JUCE, no allocation): drips, creaks, knocks, whispers, scrapes, chimes, shouts, chains, a breath,
// claws, a footstep, a drum, the big ones (a sting, a rumble, a shatter), and since 1.5 birds and owls, frogs, clinking mugs, a whoosh,
// a beast's throat, magic sparkles, bubbles, rattling bones, thunder and a fanfare. Every voice is made from numbers (the `Voice::start`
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
        vBreath, vSkitter, vStep, vTom, vSting, vRumble, vShatter,
        // 1.5: the voices of a D&D table
        vBird, vCroak, vClink,                                                          // events 9..11 (birds and owls, frogs, mugs and glasses)
        vWhoosh, vBeast, vSparkle, vBubbles, vRattle, vThunder, vFanfare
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
        double ph[12] = {};
        double tk[32] = {}, fk[32] = {}, ak[32] = {};
        int nk = 0, ci = 0, ctl = 0;
        sk::Biquad bq[4];
        sk::Lp1 lp, lp2;
        sk::Shout shout;
        double envNow = 0.0, jit = 0.0, jitT = 0.0;

        static constexpr double kPi = 3.14159265358979323846;

        bool finished() const { return ! on; }

        // evens the voices out: each one's raw peak (measured over six seeds, tests/t_dlv.cpp "norms") comes to about 1
        static double normOf (int ty)
        {
            switch (ty)
            {
                case vDrip: return 1.21;   case vCreak: return 3.41;  case vKnock: return 0.64;  case vWhisper: return 2.07;
                case vScrape: return 1.67; case vChime: return 0.86;  case vShout: return 1.84;  case vMetal: return 0.77;
                case vBreath: return 0.73; case vSkitter: return 0.42; case vStep: return 0.95;  case vTom: return 0.82;
                case vSting: return 0.70;  case vRumble: return 0.40;  case vShatter: return 0.64;
                case vBird: return 0.96;   case vCroak: return 3.94;  case vClink: return 0.82;  case vWhoosh: return 1.31;
                case vBeast: return 0.35;  case vSparkle: return 1.06; case vBubbles: return 0.95; case vRattle: return 1.10;
                case vThunder: return 0.38; case vFanfare: return 0.35;
                default: return 1.0;
            }
        }

        // a band-limited saw from a phase 0..1 and its step (polyBLEP)
        static double saw (double ph01, double dph)
        {
            double y = 2.0 * ph01 - 1.0;
            if (dph <= 0.0) return y;
            if (ph01 < dph) { const double x = ph01 / dph; y -= x + x - x * x - 1.0; }
            else if (ph01 > 1.0 - dph) { const double x = (ph01 - 1.0) / dph; y -= x * x + x + x + 1.0; }
            return y;
        }
        static double S (double cycles) { return sinPh (cycles); }

        // type, a seed for the random stream, up to four numbers (see each type)
        void start (double sampleRate, int ty, uint32_t seed, double a, double b, double c, double d, double delaySeconds = 0.0)
        {
            sr = sampleRate; type = ty; on = true; t = 0.0; wait = delaySeconds; ctl = 0; ci = 0; nk = 0; envNow = 0.0; jit = 0.0; jitT = 0.0;
            rng.seed (seed);
            for (auto& x : ph) x = 0.0;
            for (auto& f : bq) f.reset();
            lp.s = 0.0; lp2.s = 0.0;
            p[0] = a; p[1] = b; p[2] = c; p[3] = d; p[4] = p[5] = p[6] = p[7] = 0.0;
            switch (type)
            {
                case vDrip:    // a water drop: the bubble it traps rings and rises in pitch (van den Doel 2004), with a small splash. a = Hz, b = decay s
                    p[4] = rng.range (0.5, 1.4);                      // how far the pitch rises
                    p[5] = rng.range (0.6, 1.0);                      // the splash
                    dur = 8.0 * p[1] + 0.08;
                    bq[0].highpass (sr, 3500.0, 0.7);
                    break;
                case vCreak:   dur = c; p[4] = rng.range (0.25, 0.9); break;                      // a = slip Hz, b = centre Hz, c = seconds, d = sweep
                case vKnock:   // a struck wooden board: five modes, a felt click, each hit a little different. a = Hz, b = hits, c = spacing, d = decay
                {
                    p[4] = std::max (1.0, std::floor (b)); dur = p[4] * c + 6.0 * d + 0.1;
                    static const double r[5] = { 1.0, 1.71, 2.53, 3.48, 4.91 };
                    for (int i = 0; i < 5; ++i) { fk[i] = a * 1.9 * r[i] * rng.range (0.97, 1.03); ak[i] = 1.0 / (1.0 + 0.9 * i); tk[i] = d * 1.4 / (1.0 + 0.8 * i); }
                    for (int h = 0; h < 8; ++h) tk[8 + h] = rng.range (0.6, 1.0);
                    bq[0].bandpass (sr, rng.range (1400.0, 2600.0), 1.1);
                    break;
                }
                case vWhisper: // breathy syllables: each its own vowel (two formants) and some open on an s or sh. b = syllables, c = seconds
                {
                    dur = c; nk = (int) std::max (3.0, std::min (8.0, b));
                    static const double F1[5] = { 800.0, 330.0, 380.0, 560.0, 520.0 }, F2[5] = { 1250.0, 2250.0, 900.0, 1800.0, 950.0 };
                    for (int i = 0; i < nk; ++i)
                    {
                        tk[i] = rng.range (0.4, 1.0);
                        const int v = rng.below (5);
                        fk[i] = F1[v] * rng.range (0.9, 1.15) + 400.0 * a; ak[i] = F2[v] * rng.range (0.9, 1.12);
                        tk[16 + i] = rng.chance (0.45) ? rng.range (0.6, 1.0) : 0.0;      // a hiss at its start
                        fk[16 + i] = rng.chance (0.5) ? 6200.0 : 3600.0;                    // s or sh
                    }
                    bq[2].bandpass (sr, 5000.0, 1.2);
                    break;
                }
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
                        const double f = a * ratio[i] * (1.0 + 0.002 * rng.bip());
                        fk[i] = f; tk[i] = std::max (0.05, tau[i] * tsc);
                        slowest = std::max (slowest, tk[i]);
                        fk[8 + i] = f < sr * 0.45 ? ba[i] / (1.0 + (f / fc) * (f / fc)) : 0.0;
                        fk[16 + i] = rng.range (0.3, 1.2);                                         // each partial beats a little (a real bell is never round)
                    }
                    dur = std::min (9.0, 8.0 * slowest);
                    break;
                }
                case vShout:   shout.start (sr, rng, (int) b, c, 1.0); dur = 10.0; break;         // b = kind, c = size
                case vMetal:   // chains and iron: inharmonic modes, a bright strike, a rattle of links. a = Hz, d = decay scale
                {
                    dur = 0.4 + 2.2 * d;
                    static const double r[6] = { 1.0, 2.32, 3.86, 5.12, 6.95, 8.41 };
                    for (int i = 0; i < 6; ++i) fk[i] = r[i] * rng.range (0.96, 1.04);
                    nk = 1 + rng.below (5);                                                        // links that knock after the strike
                    for (int i = 0; i < nk; ++i) { tk[8 + i] = rng.range (0.03, 0.35); ak[8 + i] = rng.range (0.2, 0.6); }
                    bq[0].bandpass (sr, std::min (sr * 0.4, a * 6.0), 1.5);
                    break;
                }
                case vBreath:  dur = c; break;                                                    // a = Hz, b = rasp, c = seconds
                case vSkitter: nk = (int) std::max (4.0, std::min (22.0, b));                      // b = clicks, a = centre Hz
                {
                    double tt = 0.0;
                    for (int i = 0; i < nk; ++i) { tk[i] = tt; fk[i] = rng.range (0.5, 1.0); tt += rng.range (0.014, 0.075) * (rng.chance (0.2) ? 2.5 : 1.0); }
                    dur = tt + 0.05;
                    break;
                }
                case vStep:    // a footstep: heel then toe (two hits 50 to 110 ms apart), a thump, the grit under the boot and a scuff. a = Hz, b = grit
                    p[4] = rng.range (0.05, 0.11);                    // toe after heel
                    p[5] = rng.range (0.45, 0.8);                     // toe level
                    p[6] = rng.range (1100.0, 2400.0);                // the surface
                    dur = 0.45;
                    bq[0].bandpass (sr, p[6], 0.9);
                    bq[1].bandpass (sr, p[6] * 2.3, 1.4);
                    break;
                case vTom:     // a drum (or a heartbeat at noise 0): a membrane with its first modes, a skin slap, the shell. a = Hz, b = drop, c = noise, d = seconds
                    dur = d;
                    bq[0].bandpass (sr, rng.range (900.0, 1500.0), 0.8);
                    p[4] = rng.range (0.9, 1.1);
                    break;
                case vSting:   // a dread sting: a dissonant brass-and-string swell that blooms open, then a hit. a = root Hz
                    dur = 5.5;
                    for (int i = 0; i < 5; ++i) fk[i] = rng.range (-0.004, 0.004);                 // the players are not quite together
                    break;
                case vRumble:  dur = 5.0; break;
                case vShatter: dur = 1.9; nk = 20;
                    for (int i = 0; i < nk; ++i) { tk[i] = rng.uni() * rng.uni() * 1.0; fk[i] = rng.range (2200.0, 9000.0); }
                    break;
                case vBird:    // a = 0..1 which bird (under 0.25 an owl), b = Hz
                    if (a < 0.25)
                    {   // an owl: hoo, hoo-hoo, breathy and soft
                        nk = 2 + rng.below (3);
                        double tt = 0.0;
                        for (int i = 0; i < nk; ++i) { tk[i] = tt; fk[i] = b * 0.12 * rng.range (0.95, 1.05) * (i == 0 ? 1.0 : 0.97); ak[i] = i == 0 ? 0.45 : 0.22; tt += ak[i] + rng.range (0.08, 0.3); }
                        dur = tt + 0.2; p[4] = 1.0;
                        bq[0].bandpass (sr, b * 0.12, 4.0);
                    }
                    else
                    {   // a songbird: two to seven chirps, each a fast sweep with a trill
                        nk = 2 + rng.below (6);
                        double tt = 0.0;
                        for (int i = 0; i < nk; ++i)
                        {
                            tk[i] = tt; ak[i] = rng.range (0.04, 0.14);
                            fk[i] = b * rng.range (0.8, 1.25); fk[16 + i] = fk[i] * rng.range (0.6, 1.6);
                            tk[16 + i] = rng.range (0.0, 60.0);       // trill Hz
                            tt += ak[i] + rng.range (0.02, 0.12);
                        }
                        dur = tt + 0.1; p[4] = 0.0;
                    }
                    break;
                case vCroak:   // a frog: a buzz of pulses through two formants, one to three croaks. a = pulse Hz, b = formant Hz
                    nk = 1 + rng.below (3);
                    for (int i = 0; i < nk; ++i) { tk[i] = (double) i * rng.range (0.3, 0.5); ak[i] = rng.range (0.12, 0.3); }
                    dur = tk[nk - 1] + ak[nk - 1] + 0.1;
                    bq[0].bandpass (sr, b, 5.0); bq[1].bandpass (sr, b * 2.6, 6.0);
                    break;
                case vClink:   // mugs, glasses and cutlery: small hard modes, one to three touches. a = Hz, b = touches
                {
                    nk = (int) std::max (1.0, std::min (4.0, b));
                    double tt = 0.0;
                    for (int i = 0; i < nk; ++i) { tk[i] = tt; ak[i] = rng.range (0.4, 1.0); tt += rng.range (0.06, 0.22); }
                    static const double r[4] = { 1.0, 2.76, 5.40, 8.93 };
                    for (int i = 0; i < 4; ++i) { fk[i] = a * r[i] * rng.range (0.98, 1.02); fk[8 + i] = rng.range (0.08, 0.35) / (1.0 + i); }
                    dur = tt + 0.6;
                    break;
                }
                case vWhoosh:  // air moved past you: noise through a sweeping band, a swell that peaks at d. a = start Hz, b = end Hz, c = seconds, d = peak 0..1
                    dur = c; p[3] = std::max (0.1, std::min (0.9, d));
                    bq[0].bandpass (sr, a, 1.6); bq[1].bandpass (sr, a * 1.8, 2.5);
                    break;
                case vBeast:   // a big throat: a slow buzz with fry and a sub-octave, three low formants, breath. a = Hz, b = size, c = seconds
                    dur = c;
                    p[4] = std::max (0.6, std::min (2.5, b));
                    p[5] = rng.range (0.15, 0.4);                     // attack share
                    bq[0].bandpass (sr, 320.0 / p[4], 2.2); bq[1].bandpass (sr, 820.0 / p[4], 3.0); bq[2].bandpass (sr, 1900.0 / std::sqrt (p[4]), 4.0);
                    bq[3].bandpass (sr, 1200.0 / p[4], 0.8);
                    break;
                case vSparkle: // magic: bright grains on a pentatonic scale that rise as it goes. a = base Hz, b = octaves risen, c = seconds, d = density 0..1
                {
                    dur = c + 0.6;
                    nk = 8 + (int) (std::max (0.0, std::min (1.0, d)) * 22.0);
                    static const int pent[5] = { 0, 2, 4, 7, 9 };
                    for (int i = 0; i < nk; ++i)
                    {
                        const double u = (double) i / (double) nk;
                        tk[i] = c * u * rng.range (0.85, 1.0);
                        const double oct = b * u + (double) rng.below (2);
                        fk[i] = a * std::pow (2.0, oct + pent[rng.below (5)] / 12.0);
                        ak[i] = rng.range (0.5, 1.0) * (0.6 + 0.4 * u);
                    }
                    break;
                }
                case vBubbles: // mud, lava or something wet: a run of bubbles, each rising as it rings. a = Hz, b = count, c = seconds
                {
                    nk = (int) std::max (1.0, std::min (24.0, b));
                    for (int i = 0; i < nk; ++i) { tk[i] = c * rng.uni() * rng.uni(); fk[i] = a * rng.range (0.6, 1.6); ak[i] = rng.range (0.4, 1.0); }
                    std::sort (tk, tk + nk);
                    dur = c + 0.25;
                    break;
                }
                case vRattle:  // bones or a loose shield: dry hollow clicks. a = Hz, b = clicks, c = seconds
                {
                    nk = (int) std::max (2.0, std::min (24.0, b));
                    double tt = 0.0;
                    for (int i = 0; i < nk; ++i) { tk[i] = tt; fk[i] = a * rng.range (0.7, 1.4); ak[i] = rng.range (0.4, 1.0); tt += c / nk * rng.range (0.3, 1.7); }
                    dur = tt + 0.1;
                    break;
                }
                case vThunder: // a crack, then a long roll that comes and goes. a = 0..1 how near
                    dur = 7.0; p[4] = std::max (0.0, std::min (1.0, a));
                    nk = 4 + rng.below (5);
                    for (int i = 0; i < nk; ++i) { tk[i] = 0.25 + rng.uni() * 3.5; ak[i] = rng.range (0.4, 1.0); }
                    break;
                case vFanfare: // a = root Hz, b = 0 victory (major, rising), 1 initiative (fifths and a drum roll)
                    dur = b > 0.5 ? 3.2 : 4.5;
                    for (int i = 0; i < 6; ++i) fk[i] = rng.range (-0.003, 0.003);
                    break;
                default: on = false; break;
            }
            lp.c = sk::lpCoef (type == vStep ? 900.0 : (type == vTom ? 800.0 : (type == vSting ? 2500.0 : 1500.0)), sr);
            lp2.c = sk::lpCoef (300.0, sr);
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
                    bq[2].bandpass (sr, p[1] * 0.52 * sw, 5.0);   // the board under it
                    break;
                }
                case vWhisper:
                {
                    const double s = u * (double) nk;
                    const int si = std::min (nk - 1, (int) s);
                    const int sj = std::min (nk - 1, si + 1);
                    const double f = s - (double) si, w = f * f * (3.0 - 2.0 * f);
                    bq[0].bandpass (sr, fk[si] + (fk[sj] - fk[si]) * w * 0.5, 4.5);
                    bq[1].bandpass (sr, ak[si] + (ak[sj] - ak[si]) * w * 0.5, 5.0);
                    break;
                }
                case vScrape:
                    bq[0].bandpass (sr, p[0] + (p[1] - p[0]) * u, 2.6);
                    bq[1].bandpass (sr, (p[0] + (p[1] - p[0]) * u) * 1.7, 4.0);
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
                    // the trapped bubble: its pitch rises as it shrinks, and it dies away fast
                    const double f = p[0] * (1.0 + p[4] * (1.0 - std::exp (-t / (0.6 * p[1]))));
                    ph[0] += f * dt; if (ph[0] >= 1.0) ph[0] -= 1.0;
                    const double e = std::exp (-t / p[1]) * (t < 0.0006 ? t / 0.0006 : 1.0);
                    const double splash = bq[0].process (noise()) * std::exp (-t / 0.0025) * p[5];
                    y = S (ph[0]) * e * 0.85 + splash * 0.6;
                    break;
                }
                case vCreak:
                {
                    if (++ctl >= 64) { ctl = 0; setBands (u); }
                    const double fs = p[0] * (1.0 + 0.28 * std::sin (2.0 * kPi * (2.3 * t + p[4])) + 0.1 * noise());
                    ph[0] += fs * dt;
                    double x = 0.012 * noise();
                    if (ph[0] >= 1.0) { ph[0] -= 1.0; x += 1.0 + 0.4 * noise(); }
                    y = (bq[0].process (x) + 0.6 * bq[1].process (x) + 0.8 * bq[2].process (x)) * 9.0;
                    y *= std::pow (std::sin (kPi * std::min (1.0, u)), 1.4);
                    break;
                }
                case vKnock:
                {
                    const int h = std::min ((int) p[4] - 1, (int) (t / p[2]));
                    const double tt = t - (double) h * p[2];
                    const double hv = tk[8 + (h & 7)];
                    const double att = tt < 0.0008 ? tt / 0.0008 : 1.0;
                    for (int i = 0; i < 5; ++i)
                    {
                        ph[i] += fk[i] * (1.0 + 0.06 * std::exp (-tt / 0.004)) * dt; if (ph[i] >= 1.0) ph[i] -= 1.0;
                        if (fk[i] < sr * 0.45) y += S (ph[i]) * ak[i] * std::exp (-tt / tk[i]);
                    }
                    const double click = bq[0].process (noise()) * std::exp (-tt / 0.004);
                    y = (y * 0.75 + click * 2.4) * att * hv;
                    break;
                }
                case vWhisper:
                {
                    if (++ctl >= 32) { ctl = 0; setBands (u); }
                    const double s = u * (double) nk;
                    const int si = std::min (nk - 1, (int) s);
                    const double loc = s - (double) si;
                    const double e = std::pow (std::sin (kPi * loc), 2.0) * tk[si] * std::pow (std::sin (kPi * std::min (1.0, u)), 0.8);
                    const double x = noise();
                    // the consonant: a short s or sh at the start of the syllable
                    double hiss = 0.0;
                    if (tk[16 + si] > 0.0 && loc < 0.3)
                    {
                        if (ctl == 0) bq[2].bandpass (sr, fk[16 + si], 1.4);
                        hiss = bq[2].process (x) * tk[16 + si] * std::sin (kPi * loc / 0.3) * 0.9;
                    }
                    y = (bq[0].process (x) + 0.7 * bq[1].process (x)) * e * 1.9 + hiss * std::pow (std::sin (kPi * std::min (1.0, u)), 0.8);
                    break;
                }
                case vScrape:
                {
                    if (++ctl >= 64) { ctl = 0; setBands (u); }
                    ph[0] += p[2] * (1.0 + 0.4 * std::sin (2.0 * kPi * 3.1 * t)) * dt;
                    if (ph[0] >= 1.0) ph[0] -= 1.0;
                    // stone on stone: grit that catches (sparse spikes) over a rough hiss
                    const double n = noise();
                    const double grit = n * n * n * n * n * 3.0;
                    const double am = 0.35 + 0.65 * std::abs (std::sin (kPi * ph[0] * 2.0)) * (0.6 + 0.4 * noise());
                    const double x = n * 0.6 + grit;
                    y = (bq[0].process (x) + 0.5 * bq[1].process (x)) * am * 1.5 * std::pow (std::sin (kPi * std::min (1.0, u)), 1.2);
                    break;
                }
                case vChime:
                {
                    for (int i = 0; i < 8; ++i)
                    {
                        if (fk[8 + i] == 0.0) continue;
                        ph[i] += fk[i] * dt; if (ph[i] >= 1.0) ph[i] -= 1.0;
                        const double beat = 1.0 - 0.12 * (0.5 + 0.5 * S (fk[16 + i] * t));
                        y += fk[8 + i] * S (ph[i]) * std::exp (-t / tk[i]) * beat;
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
                        ph[i] += f * dt; if (ph[i] >= 1.0) ph[i] -= 1.0;
                        y += S (ph[i]) * std::exp (-t / ((0.12 + 0.5 * p[3]) / std::sqrt (fk[i]))) * (1.0 / (1.0 + 0.3 * (double) i));
                    }
                    double links = 0.0;
                    for (int i = 0; i < nk; ++i)
                    {
                        const double tt = t - tk[8 + i];
                        if (tt < 0.0 || tt > 0.06) continue;
                        links += ak[8 + i] * std::exp (-tt / 0.006);
                    }
                    const double n = noise();
                    y = y * 0.4 + bq[0].process (n) * (std::exp (-t / 0.004) * 1.2 + links * 1.4) + n * std::exp (-t / 0.0015) * 0.3;
                    y *= (t < 0.0005 ? t / 0.0005 : 1.0);
                    break;
                }
                case vBreath:
                {
                    const double e = std::pow (std::sin (kPi * std::min (1.0, u)), 2.0) * (u < 0.42 ? 0.65 : 1.0);
                    const double x = noise();
                    ph[0] += 5.5 * dt;
                    const double rasp = 1.0 + p[1] * 0.5 * std::sin (2.0 * kPi * ph[0]);
                    if (++ctl >= 64) { ctl = 0; bq[0].bandpass (sr, p[0] * (0.8 + 0.5 * e), 0.9); bq[1].highpass (sr, 3800.0, 0.7); bq[2].bandpass (sr, p[0] * 2.2 * (0.9 + 0.3 * e), 3.0); }
                    y = (bq[0].process (x) * 1.3 + bq[1].process (x) * 0.22 + bq[2].process (x) * 0.6) * e * rasp * 1.6;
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
                    // heel, then toe: each a thump of the leg and the grit of the ground
                    const double t2 = t - p[4];
                    auto hit = [&] (double tt, int k) { return tt < 0.0 ? 0.0 : (tt < 0.0015 ? tt / 0.0015 : 1.0) * std::exp (-tt / (k == 0 ? 0.045 : 0.03)); };
                    const double h1 = hit (t, 0), h2 = hit (t2, 1) * p[5];
                    ph[0] += p[0] * (1.0 + 0.8 * std::exp (-t / 0.015)) * dt; if (ph[0] >= 1.0) ph[0] -= 1.0;
                    const double n = noise();
                    const double crunch = n * n * n * 2.2;                                         // gravel and grit (spiky)
                    const double gt1 = t < 0.0 ? 0.0 : std::exp (-t / 0.02), gt2 = t2 < 0.0 ? 0.0 : std::exp (-t2 / 0.03) * p[5];
                    const double scuff = (t2 > 0.0 && t2 < 0.18) ? std::sin (kPi * t2 / 0.18) * 0.18 : 0.0;
                    y = S (ph[0]) * (h1 + 0.5 * h2) * 1.1
                        + bq[0].process (n * 0.6 + crunch) * (gt1 + gt2) * p[1] * 1.8
                        + bq[1].process (n) * scuff * p[1];
                    break;
                }
                case vTom:
                {
                    // the membrane: a fundamental that falls as the skin relaxes, its first two modes (1.59, 2.14), the slap of the stick
                    const double drop = 1.0 + p[1] * std::exp (-t / 0.022);
                    ph[0] += p[0] * drop * dt; ph[1] += p[0] * 1.59 * p[4] * drop * dt; ph[2] += p[0] * 2.14 * drop * dt;
                    for (int i = 0; i < 3; ++i) if (ph[i] >= 1.0) ph[i] -= 1.0;
                    const double att = t < 0.0015 ? t / 0.0015 : 1.0;
                    const double modes = std::min (1.0, p[2] * 2.0);
                    const double body = S (ph[0]) * std::exp (-t / (0.28 * dur))
                                        + modes * (0.32 * S (ph[1]) * std::exp (-t / (0.11 * dur)) + 0.2 * S (ph[2]) * std::exp (-t / (0.07 * dur)));
                    const double n = noise();
                    const double slap = (bq[0].process (n) * 1.5 + lp.process (n) * 0.6) * std::exp (-t / 0.01) * p[2];
                    y = body * att + slap;
                    break;
                }
                case vSting:
                {
                    // five players: each a bright stack whose top opens up as it swells (brass), the top two with a tremolo (strings)
                    static const double semi[5] = { 0.0, 1.0, 6.0, 7.0, 13.0 };
                    const double rise = std::min (1.0, t / 0.35), fall = std::exp (-std::max (0.0, t - 0.35) / 1.9);
                    const double bright = 0.25 + 0.75 * rise * (0.4 + 0.6 * fall);
                    for (int i = 0; i < 5; ++i)
                    {
                        const double f = p[0] * std::pow (2.0, semi[i] / 12.0) * (1.0 + fk[i] + 0.012 * (1.0 - std::exp (-t / 1.5)));
                        ph[i] += f * dt; if (ph[i] >= 1.0) ph[i] -= 1.0;
                        double s = 0.0;
                        for (int h = 1; h <= 7; ++h)
                        {
                            if (f * h > sr * 0.45) break;
                            s += S (ph[i] * h) * std::pow ((double) h, -(2.6 - 1.5 * bright));
                        }
                        const double trem = i >= 3 ? 0.75 + 0.25 * S (6.3 * t + 0.2 * i) : 1.0;
                        y += s * trem / (1.0 + 0.35 * (double) i);
                    }
                    // the hit at the top of the swell
                    const double th = t - 0.35;
                    double hit = 0.0;
                    if (th > 0.0)
                    {
                        ph[6] += (42.0 + 40.0 * std::exp (-th / 0.05)) * dt; if (ph[6] >= 1.0) ph[6] -= 1.0;
                        hit = S (ph[6]) * std::exp (-th / 0.45) * 1.4 + lp.process (noise()) * std::exp (-th / 0.03) * 2.0;
                    }
                    y = y * 0.3 * rise * fall + hit;
                    break;
                }
                case vRumble:
                {
                    const double e = std::min (1.0, t / 0.5) * std::exp (-std::max (0.0, t - 0.5) / 1.6);
                    if (++ctl >= 32) { ctl = 0; lp.c = sk::lpCoef (30.0 + 170.0 * std::exp (-t / 1.2), sr); lp2.c = sk::lpCoef (2.0 + 6.0 * e, sr); }
                    ph[0] += 38.0 * dt; ph[1] += 54.0 * dt;
                    const double roll = 0.55 + 4.0 * std::abs (lp2.process (noise()));            // the floor shakes unevenly
                    y = (lp.process (noise()) * 5.0 * roll + 0.5 * std::sin (2.0 * kPi * ph[0]) + 0.3 * std::sin (2.0 * kPi * ph[1])) * e;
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
                case vBird:
                {
                    while (ci + 1 < nk && t >= tk[ci + 1]) ++ci;
                    const double tt = t - tk[ci], len = ak[ci];
                    if (p[4] > 0.5)
                    {   // owl
                        if (tt < len)
                        {
                            const double e = std::pow (std::sin (kPi * tt / len), 1.5);
                            ph[0] += fk[ci] * (1.0 - 0.06 * tt / len) * dt; if (ph[0] >= 1.0) ph[0] -= 1.0;
                            y = (S (ph[0]) * 0.8 + bq[0].process (noise()) * 0.5) * e;
                        }
                    }
                    else if (tt < len)
                    {
                        const double w = tt / len, e = std::pow (std::sin (kPi * w), 1.2);
                        const double f = fk[ci] + (fk[16 + ci] - fk[ci]) * w;
                        const double trill = 1.0 + 0.06 * S (tk[16 + ci] * tt);
                        ph[0] += f * trill * dt; if (ph[0] >= 1.0) ph[0] -= 1.0;
                        y = (S (ph[0]) + 0.15 * S (2.0 * ph[0])) * e;
                    }
                    break;
                }
                case vCroak:
                {
                    while (ci + 1 < nk && t >= tk[ci + 1]) ++ci;
                    const double tt = t - tk[ci], len = ak[ci];
                    if (tt < len)
                    {
                        const double w = tt / len, e = std::pow (std::sin (kPi * w), 0.7);
                        ph[0] += p[0] * (1.0 + 0.15 * w) * dt;
                        double x = 0.0;
                        if (ph[0] >= 1.0) { ph[0] -= 1.0; x = 1.0; }
                        x += 0.05 * noise();
                        y = (bq[0].process (x) + 0.5 * bq[1].process (x)) * e * 4.0;
                    }
                    else { bq[0].process (0.0); bq[1].process (0.0); }
                    break;
                }
                case vClink:
                {
                    for (int k = 0; k < nk; ++k)
                    {
                        const double tt = t - tk[k];
                        if (tt < 0.0) break;
                        if (tt > 0.6) continue;
                        double s = 0.0;
                        for (int i = 0; i < 4; ++i) if (p[0] * 9.0 < sr * 0.45 || i < 3) s += std::sin (2.0 * kPi * fk[i] * tt) * std::exp (-tt / fk[8 + i]) / (1.0 + 0.7 * i);
                        y += s * ak[k] * (tt < 0.0003 ? tt / 0.0003 : 1.0);
                    }
                    y *= 0.6;
                    break;
                }
                case vWhoosh:
                {
                    if (++ctl >= 32)
                    {
                        ctl = 0;
                        const double f = p[0] * std::pow (p[1] / std::max (1.0, p[0]), u);
                        bq[0].bandpass (sr, f, 1.6); bq[1].bandpass (sr, std::min (sr * 0.45, f * 1.8), 2.5);
                    }
                    const double e = u < p[3] ? std::pow (u / p[3], 2.2) : std::pow (std::max (0.0, 1.0 - (u - p[3]) / (1.0 - p[3])), 1.6);
                    const double x = noise();
                    y = (bq[0].process (x) + 0.45 * bq[1].process (x)) * e * 1.6;
                    break;
                }
                case vBeast:
                {
                    // the throat: a buzz whose pitch wanders and breaks (fry), a sub-octave, three formants, breath on top
                    const double e = (u < p[5] ? std::pow (u / p[5], 1.4) : std::pow (std::max (0.0, 1.0 - (u - p[5]) / (1.0 - p[5])), 0.9));
                    if (++ctl >= 64) { ctl = 0; jitT = 0.35 * noise(); }
                    jit += (jitT - jit) * 0.0015;
                    const double f = p[0] * (1.0 + 0.12 * jit + 0.08 * e) * (0.85 + 0.15 * std::min (1.0, u / std::max (0.05, p[5])));
                    const double dph = f * dt;
                    ph[0] += dph; if (ph[0] >= 1.0) ph[0] -= 1.0;
                    ph[1] += 0.5 * dph; if (ph[1] >= 1.0) ph[1] -= 1.0;
                    const double fry = (ph[0] < 0.08 ? 1.0 + 0.8 * noise() : 1.0);
                    const double src = (saw (ph[0], dph) * fry + 0.6 * saw (ph[1], 0.5 * dph)) * (0.7 + 0.3 * noise() * 0.5);
                    const double n = noise();
                    y = (bq[0].process (src) * 1.2 + bq[1].process (src) * 0.9 + bq[2].process (src) * 0.4 + bq[3].process (n) * 0.6 * (0.4 + e)) * e * 2.2;
                    break;
                }
                case vSparkle:
                {
                    for (int i = 0; i < nk; ++i)
                    {
                        const double tt = t - tk[i];
                        if (tt < 0.0) break;
                        if (tt > 0.6 || fk[i] > sr * 0.45) continue;
                        y += std::sin (2.0 * kPi * fk[i] * tt) * std::exp (-tt / 0.11) * ak[i] * (tt < 0.002 ? tt / 0.002 : 1.0);
                    }
                    y *= 0.45;
                    break;
                }
                case vBubbles:
                {
                    for (int i = 0; i < nk; ++i)
                    {
                        const double tt = t - tk[i];
                        if (tt < 0.0) break;
                        if (tt > 0.2) continue;
                        const double f = fk[i] * (1.0 + 0.8 * tt / 0.05);
                        y += std::sin (2.0 * kPi * (fk[i] * tt + 0.8 * fk[i] * tt * tt / 0.1)) * std::exp (-tt / 0.035) * ak[i] * (tt < 0.001 ? tt / 0.001 : 1.0);
                        (void) f;
                    }
                    y *= 0.7;
                    break;
                }
                case vRattle:
                {
                    for (int i = 0; i < nk; ++i)
                    {
                        const double tt = t - tk[i];
                        if (tt < 0.0) break;
                        if (tt > 0.05) continue;
                        y += (std::sin (2.0 * kPi * fk[i] * tt) + 0.5 * std::sin (2.0 * kPi * fk[i] * 2.71 * tt)) * std::exp (-tt / 0.008) * ak[i];
                    }
                    y *= 0.7;
                    break;
                }
                case vThunder:
                {
                    // the crack (near ones only) and a roll of low noise that swells several times as the sound comes off the clouds
                    if (++ctl >= 32) { ctl = 0; lp.c = sk::lpCoef (60.0 + 500.0 * p[4] * std::exp (-t / 0.8), sr); }
                    double roll = 0.0;
                    for (int i = 0; i < nk; ++i)
                    {
                        const double tt = t - tk[i];
                        if (tt < 0.0) continue;
                        roll += ak[i] * std::min (1.0, tt / 0.3) * std::exp (-tt / 1.2);
                    }
                    const double base = std::min (1.0, t / 0.08) * std::exp (-t / 2.2);
                    const double n = noise();
                    const double crack = n * std::exp (-t / 0.03) * p[4] * (0.5 + 0.5 * std::abs (noise()));
                    y = lp.process (n) * (base + roll) * 6.0 + crack * 0.9;
                    break;
                }
                case vFanfare:
                {
                    // victory: a major chord that rises a step; initiative: open fifths over a drum roll that speeds into a hit
                    const bool init = p[1] > 0.5;
                    static const double vSemi[6] = { 0.0, 4.0, 7.0, 12.0, 16.0, 19.0 }, iSemi[6] = { 0.0, 7.0, 12.0, 19.0, 24.0, 7.0 };
                    const double* semi = init ? iSemi : vSemi;
                    const double step = (! init && t > 0.45) ? 2.0 : 0.0;                          // the rise
                    const double rise = std::min (1.0, t / (init ? 1.6 : 0.08)), fall = std::exp (-std::max (0.0, t - (init ? 1.8 : 0.5)) / (init ? 0.9 : 1.1));
                    for (int i = 0; i < 6; ++i)
                    {
                        const double f = p[0] * std::pow (2.0, (semi[i] + step) / 12.0) * (1.0 + fk[i]);
                        ph[i] += f * dt; if (ph[i] >= 1.0) ph[i] -= 1.0;
                        double s = 0.0;
                        for (int h = 1; h <= 6; ++h) { if (f * h > sr * 0.45) break; s += S (ph[i] * h) * std::pow ((double) h, -(2.2 - 0.9 * rise)); }
                        y += s / (1.0 + 0.3 * (double) i);
                    }
                    y *= 0.32 * rise * fall;
                    if (init)
                    {   // the roll: hits closer and closer together for 1.7 s, then one big one
                        const double rate = 6.0 + 22.0 * std::min (1.0, t / 1.7);
                        ph[8] += rate * dt;
                        if (ph[8] >= 1.0 && t < 1.7) { ph[8] -= 1.0; ph[9] = 0.0; }
                        ph[9] += dt;
                        const double n = noise();
                        y += lp.process (n) * std::exp (-ph[9] / 0.04) * 1.2 * std::min (1.0, t / 1.7);
                        const double th = t - 1.75;
                        if (th > 0.0) { ph[10] += (48.0 + 50.0 * std::exp (-th / 0.04)) * dt; if (ph[10] >= 1.0) ph[10] -= 1.0; y += S (ph[10]) * std::exp (-th / 0.5) * 1.5 + n * std::exp (-th / 0.02) * 0.8; }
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
