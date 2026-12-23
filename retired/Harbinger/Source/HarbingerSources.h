#pragma once

// Harbinger 1.14: the featured sources (plain C++, no JUCE).
//   RiserGen   a riser of its own over the build (15 kinds), with an optional rhythm gate
//   ImpactGen  an impact of its own at the hit (16 kinds)
//   TailFx     what the tail is made of beyond the composed reverb (Cathedral ... Rumble)
//   Colour     a master colour after the room (Warm tape ... Bright air)
// Each is deterministic from its seed, allocation-free while running, bounded (every voice decays or is clamped)
// and stereo: the engine places the left and right halves in the room. Nothing here runs unless a preset or the
// user picks it, so the composed sound stays bit-identical.

#include "SkDsp.h"
#include <algorithm>
#include <cmath>

namespace hrb
{
namespace src
{
    using sk::clampd;
    constexpr double kTwoPi = 6.283185307179586;

    inline double blep (double t, double dt)
    {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
        return 0.0;
    }
    // band-limited saw; ph 0..1 advanced by the caller
    inline double saw (double ph, double dt) { return 2.0 * ph - 1.0 - blep (ph, dt); }
    inline double adv (double& ph, double f, double sr) { const double dt = std::min (0.45, std::max (0.0, f / sr)); ph += dt; if (ph >= 1.0) ph -= std::floor (ph); return dt; }

    // TPT state-variable filter: low / band / high from one call
    struct Svf
    {
        double ic1 = 0, ic2 = 0, lp = 0, bp = 0, hp = 0;
        void reset() { ic1 = ic2 = lp = bp = hp = 0; }
        inline void run (double x, double fc, double k, double sr)
        {
            const double g = std::tan (3.141592653589793 * clampd (fc, 15.0, sr * 0.45) / sr);
            const double a1 = 1.0 / (1.0 + g * (g + k)), a2 = g * a1, a3 = g * a2;
            const double v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0 * v1 - ic1; ic2 = 2.0 * v2 - ic2;
            lp = v2; bp = v1; hp = x - k * v1 - v2;
        }
    };
    struct OnePole { double s = 0; inline double lp (double x, double c) { s += (x - s) * c; return s; } };
    inline double cOf (double hz, double sr) { return 1.0 - std::exp (-kTwoPi * clampd (hz, 1.0, sr * 0.45) / sr); }

    //==========================================================================
    // A riser of its own. u: progress through the build (0..1). Output left / right (about -12 dBFS RMS near the top at 0 dB) and a low part for the LFE.
    class RiserGen
    {
    public:
        void start (int type, double sampleRate, unsigned int seed, double pitchSt, double edge, int gate, double buildSec, double bpm)
        {
            kind = type; sr = sampleRate; E = clampd (edge, 0.0, 1.0); pr = std::pow (2.0, clampd (pitchSt, -24.0, 24.0) / 12.0);
            gateKind = gate; Tb = std::max (0.05, buildSec); tempo = clampd (bpm, 20.0, 400.0);
            rng.seed (seed * 2246822519u + 3266489917u);
            n = 0; gPh = 0.0; gS = 1.0; acc = 0.0; beat = -1.0; dub = -1.0; tick = 0;
            for (int i = 0; i < kV; ++i) { ph[i] = rng.uni(); ph2[i] = rng.uni(); lfo[i] = rng.uni(); }
            for (auto& f : fl) f.reset();
            for (auto& f : fr) f.reset();
            for (auto& o : op) o.s = 0.0;
            for (auto& g : gr) g.on = false;
            for (auto& r : res) r.reset();
            env1 = env2 = 0.0; fA = fB = 0.0;
        }

        inline void process (double u, double& l, double& r, double& low)
        {
            const double t = (double) n / sr;
            ++n;
            l = r = low = 0.0;
            u = clampd (u, 0.0, 1.0);
            switch (kind)
            {
                case 1: supersaw (u, l, r); break;
                case 2: ringMetal (u, l, r); break;
                case 3: braam (u, l, r, low); break;
                case 4: choir (u, t, l, r); break;
                case 5: granular (u, l, r); break;
                case 6: siren (u, l, r); break;
                case 7: heart (u, l, r, low); break;
                case 8: strings (u, t, l, r); break;
                case 9: whoosh (u, l, r); break;
                case 10: laser (u, t, l, r); break;
                case 11: whistle (u, t, l, r); break;
                case 12: clock (u, l, r); break;
                case 13: revCymbal (t, l, r); break;
                case 14: drone (u, t, l, r, low); break;
                case 15: engine (u, l, r, low); break;
                default: return;
            }
            {
                // level-matched (about -13 dBFS RMS over the last second of a 4 s build at 0 dB)
                static const double kGainDb[16] = { 0, -0.4, 0.4, -2.9, -4.1, 4.0, 1.0, 1.0, 4.0, 3.0, 3.7, -2.2, 12.0, 0.9, -1.9, -3.8 };
                const double g = std::pow (10.0, kGainDb[kind] / 20.0);
                l *= g; r *= g; low *= g;
            }
            if (gateKind > 0)
            {
                double rate = 8.0, x = 1.0;
                if (gateKind == 1) { rate = tempo / 60.0 * 4.0; }
                else if (gateKind == 2) { rate = 4.0 * std::pow (2.0, 2.0 * std::pow (u, 1.5)); }
                else { rate = 2.0 * std::pow (2.0, 4.0 * std::pow (u, 1.3)); }
                gPh += rate / sr; if (gPh >= 1.0) gPh -= std::floor (gPh);
                if (gateKind == 2) x = 0.5 + 0.5 * sk::sin01 (gPh);
                else x = gPh < (gateKind == 1 ? 0.5 : 0.55) ? 1.0 : 0.0;
                gS += (x - gS) * cOf (gateKind == 2 ? 200.0 : 120.0, sr);
                l *= gS; r *= gS; low *= gS;
            }
            l = clampd (l, -4.0, 4.0); r = clampd (r, -4.0, 4.0); low = clampd (low, -4.0, 4.0);
        }

    private:
        static constexpr int kV = 16, kG = 24;
        struct Grain { bool on = false; double ph = 0, f = 0, pos = 0, len = 1, amp = 0, pan = 0, noisy = 0; };
        int kind = 0, gateKind = 0, tick = 0;
        double sr = 48000.0, E = 0.5, pr = 1.0, Tb = 1.0, tempo = 120.0, gPh = 0, gS = 1, acc = 0, beat = -1, dub = -1;
        long long n = 0;
        double ph[kV] = {}, ph2[kV] = {}, lfo[kV] = {};
        double env1 = 0, env2 = 0, fA = 0, fB = 0;
        Svf fl[3], fr[3];
        OnePole op[4];
        Grain gr[kG];
        sk::Resonator res[4];
        sk::Rng rng;

        void supersaw (double u, double& l, double& r)
        {
            const double f = 110.0 * pr * std::pow (2.0, 2.0 * std::pow (u, 1.6));
            const double spread = 8.0 + 40.0 * E;
            double a = 0, b = 0;
            for (int i = 0; i < 7; ++i)
            {
                const double fi = f * std::pow (2.0, (i - 3) * spread / 3.0 / 1200.0);
                const double dt = adv (ph[i], fi, sr);
                const double s = saw (ph[i], dt);
                if (i == 3) { a += 0.6 * s; b += 0.6 * s; } else if (i & 1) a += s; else b += s;
            }
            const double fc = 180.0 * std::pow (2.0, 6.0 * std::pow (u, 1.3)) * (0.5 + E);
            fl[0].run (a, fc, 0.9, sr); fr[0].run (b, fc, 0.9, sr);
            const double env = 0.08 + 0.92 * std::pow (u, 1.5);
            l = fl[0].lp * env * 0.22; r = fr[0].lp * env * 0.22;
        }
        void ringMetal (double u, double& l, double& r)
        {
            const double fc = 220.0 * pr * std::pow (2.0, 2.5 * std::pow (u, 1.8));
            adv (ph[0], fc, sr); adv (ph[1], fc * (1.37 + 0.9 * E), sr); adv (ph[2], fc * 2.76, sr); adv (ph[3], fc * (0.71 + 0.3 * E), sr);
            adv (ph[4], fc * 1.003, sr); adv (ph[5], fc * (1.41 + 0.9 * E), sr);
            const double a = sk::sin01 (ph[0]) * sk::sin01 (ph[1]) + 0.5 * sk::sin01 (ph[2]) * sk::sin01 (ph[3]);
            const double b = sk::sin01 (ph[4]) * sk::sin01 (ph[5]) + 0.5 * sk::sin01 (ph[2] + 0.31) * sk::sin01 (ph[3] + 0.17);
            const double env = 0.04 + 0.96 * std::pow (u, 1.8);
            l = a * env * 0.42; r = b * env * 0.42;
        }
        void braam (double u, double& l, double& r, double& low)
        {
            const double f = 55.0 * pr * std::pow (2.0, std::pow (u, 3.0) / 12.0);
            static const double rat[6] = { 1.0, 1.0, 1.5, 1.5, 2.0, 2.0 };
            static const double det[6] = { -7.0, 7.0, -5.0, 6.0, -4.0, 3.0 };
            double a = 0, b = 0;
            for (int i = 0; i < 6; ++i)
            {
                const double dt = adv (ph[i], f * rat[i] * std::pow (2.0, det[i] / 1200.0), sr);
                const double s = saw (ph[i], dt) * (i >= 4 ? 0.6 : 1.0);
                if (i & 1) b += s; else a += s;
            }
            adv (ph[6], f * 0.5, sr);
            const double sub = sk::sin01 (ph[6]);
            const double fc = 140.0 * std::pow (2.0, 4.6 * std::pow (u, 1.2) * (0.6 + 0.8 * E));
            fl[0].run (a, fc, 0.8, sr); fr[0].run (b, fc, 0.8, sr);
            const double env = 0.05 + 0.95 * std::pow (u, 1.3);
            l = std::tanh (1.8 * fl[0].lp) * env * 0.36 + sub * env * 0.18;
            r = std::tanh (1.8 * fr[0].lp) * env * 0.36 + sub * env * 0.18;
            low = sub * env * 0.3;
        }
        void choir (double u, double t, double& l, double& r)
        {
            static const double iv[5] = { -12.0, 0.0, 3.0, 7.0, 12.0 };
            const double base = 220.0 * pr * std::pow (2.0, u * E * 7.0 / 12.0);
            double a = 0, b = 0;
            for (int i = 0; i < 10; ++i)
            {
                const int note = i >> 1;
                const double vib = 1.0 + 0.004 * sk::sin01 (5.2 * t + lfo[i]);
                const double fi = base * std::pow (2.0, iv[note] / 12.0) * std::pow (2.0, ((i & 1) ? 5.0 : -5.0) / 1200.0) * vib;
                const double dt = adv (ph[i], fi, sr);
                const double s = saw (ph[i], dt) * (note == 0 ? 0.7 : 1.0);
                if (i & 1) b += s; else a += s;
            }
            static const double oo[3] = { 300.0, 870.0, 2240.0 }, ah[3] = { 730.0, 1090.0, 2440.0 }, gn[3] = { 1.0, 0.55, 0.3 }, bw[3] = { 80.0, 90.0, 120.0 };
            const double v = std::pow (u, 0.8);
            double ya = 0, yb = 0;
            for (int k = 0; k < 3; ++k)
            {
                const double fc = oo[k] + (ah[k] - oo[k]) * v;
                fl[k].run (a, fc, bw[k] / fc, sr); fr[k].run (b, fc, bw[k] / fc, sr);
                ya += fl[k].bp * gn[k]; yb += fr[k].bp * gn[k];
            }
            const double env = 0.06 + 0.94 * std::pow (u, 1.4);
            l = ya * env * 0.33; r = yb * env * 0.33;
        }
        void granular (double u, double& l, double& r)
        {
            const double rate = 6.0 + 150.0 * u * u;
            acc += rate / sr;
            while (acc >= 1.0)
            {
                acc -= 1.0;
                for (auto& g : gr)
                    if (! g.on)
                    {
                        g.on = true; g.ph = rng.uni(); g.pos = 0.0;
                        g.f = 300.0 * pr * std::pow (2.0, 1.5 * u) * std::pow (2.0, rng.bip() * (0.3 + 0.9 * E));
                        g.len = std::max (64.0, (0.02 + 0.08 * rng.uni()) * (1.2 - 0.6 * u) * sr);
                        g.amp = 0.5 + 0.5 * rng.uni(); g.pan = rng.bip(); g.noisy = (++tick % 3 == 0) ? 1.0 : 0.0;
                        break;
                    }
            }
            double a = 0, b = 0;
            for (auto& g : gr)
            {
                if (! g.on) continue;
                adv (g.ph, g.f, sr);
                double s = sk::sin01 (g.ph);
                if (g.noisy > 0.0) s *= rng.bip();
                s *= sk::hann01 (g.pos / g.len) * g.amp;
                a += s * (0.5 - 0.5 * g.pan); b += s * (0.5 + 0.5 * g.pan);
                g.pos += 1.0; if (g.pos >= g.len) g.on = false;
            }
            const double env = 0.15 + 0.85 * std::pow (u, 1.2);
            l = a * env * 0.32; r = b * env * 0.32;
        }
        void siren (double u, double& l, double& r)
        {
            const double f0 = 380.0 * pr * std::pow (2.0, 0.8 * u);
            const double rate = 0.4 * std::pow (2.0, 4.0 * std::pow (u, 1.5));
            const double depth = (0.25 + 0.4 * E) * (1.0 - 0.3 * u);
            lfo[0] += rate / sr; if (lfo[0] >= 1.0) lfo[0] -= 1.0;
            const double fa = f0 * std::pow (2.0, depth * sk::sin01 (lfo[0])), fb = f0 * 1.01 * std::pow (2.0, depth * sk::sin01 (lfo[0] + 0.25));
            adv (ph[0], fa, sr); adv (ph[1], fb, sr);
            auto horn = [] (double p) { return sk::sin01 (p) + 0.25 * sk::sin01 (2.0 * p) + 0.15 * sk::sin01 (3.0 * p); };
            const double env = 0.25 + 0.75 * u;
            l = horn (ph[0]) * env * 0.26; r = horn (ph[1]) * env * 0.26;
        }
        // one thump of the heartbeat: a sine falling from f to f / 2
        inline double thump (double age, double f, double& phase)
        {
            if (age < 0.0 || age > 0.5) return 0.0;
            const double fi = f * (0.5 + 0.5 * std::exp (-age / 0.04));
            adv (phase, fi, sr);
            return sk::sin01 (phase) * std::exp (-age / 0.09) * std::min (1.0, age / 0.002);
        }
        void heart (double u, double& l, double& r, double& low)
        {
            const double bps = 1.0 * std::pow (2.0, 1.6 * std::pow (u, 1.4));
            acc += bps / sr;
            if (acc >= 1.0 || beat < 0.0) { if (acc >= 1.0) acc -= 1.0; beat = 0.0; dub = -std::min (0.22, 0.3 / bps); }
            const double a = thump (beat, 90.0 * pr, ph[0]) + 0.7 * thump (dub, 104.0 * pr, ph[1]);
            beat += 1.0 / sr; dub += 1.0 / sr;
            const double nz = op[0].lp (rng.bip(), cOf (300.0, sr)) * (beat < 0.03 ? 1.0 - beat / 0.03 : 0.0);
            const double env = 0.3 + 0.7 * u;
            const double y = (a * 0.9 + nz * 2.0) * env * 0.6;
            l = y; r = y * 0.96;
            low = a * env * 0.6;
        }
        void strings (double u, double t, double& l, double& r)
        {
            static const double cl[6] = { 0.0, 1.0, 3.0, 5.0, 6.0, 8.0 };
            const double f = 196.0 * pr * std::pow (2.0, std::pow (u, 2.0) * 2.0 / 12.0);
            double a = 0, b = 0;
            for (int i = 0; i < 12; ++i)
            {
                const int note = i >> 1;
                const double fi = f * std::pow (2.0, cl[note] * (0.4 + 1.2 * E) / 12.0) * (1.0 + ((i & 1) ? 0.003 : -0.003));
                const double dt = adv (ph[i], fi, sr);
                const double trem = 0.55 + 0.45 * sk::sin01 ((11.0 + 0.3 * i + 3.0 * u) * t + lfo[i]);
                const double s = saw (ph[i], dt) * trem;
                if (i & 1) b += s; else a += s;
            }
            const double fc = 1200.0 * std::pow (2.0, 2.3 * u);
            fl[0].run (a, fc, 1.2, sr); fr[0].run (b, fc, 1.2, sr);
            const double env = 0.05 + 0.95 * std::pow (u, 1.6);
            l = fl[0].lp * env * 0.17; r = fr[0].lp * env * 0.17;
        }
        void whoosh (double u, double& l, double& r)
        {
            const double d = (1.0 - u) * 7.0, w = 1.0 / (1.0 + d * d);
            const double fc = 220.0 * pr * std::pow (2.0, 3.8 * w);
            const double k = 1.3 - 0.9 * E;
            fl[0].run (rng.bip(), fc, k, sr); fr[0].run (rng.bip(), fc * 1.07, k, sr);
            const double pan = clampd (-1.0 + 2.0 * w, -1.0, 1.0);
            const double gl = std::cos ((pan + 1.0) * 0.7853981633974483), gR = std::sin ((pan + 1.0) * 0.7853981633974483);
            const double env = std::pow (w, 1.1) * 1.3;
            l = fl[0].bp * env * gl * 0.75; r = fr[0].bp * env * gR * 0.75;
        }
        void laser (double u, double t, double& l, double& r)
        {
            const double fc = 180.0 * pr * std::pow (2.0, 5.0 * std::pow (u, 2.2));
            const double I = (1.5 + 3.0 * E) / kTwoPi;
            adv (ph[0], fc, sr); adv (ph[1], fc * 2.0, sr); adv (ph[2], fc * 1.006, sr); adv (ph[3], fc * 2.01, sr);
            const double a = sk::sin01 (ph[0] + I * sk::sin01 (ph[1])) + 0.3 * sk::sin01 (2.0 * ph[0]);
            const double b = sk::sin01 (ph[2] + I * sk::sin01 (ph[3])) + 0.3 * sk::sin01 (2.0 * ph[2]);
            const double tr = u > 0.8 ? 1.0 - 0.5 * (u - 0.8) / 0.2 * (0.5 + 0.5 * sk::sin01 (25.0 * t)) : 1.0;
            const double env = (0.1 + 0.9 * u) * tr;
            l = a * env * 0.22; r = b * env * 0.22;
        }
        void whistle (double u, double t, double& l, double& r)
        {
            const double vib = 1.0 + 0.012 * (0.3 + E) * u * sk::sin01 (6.5 * t);
            const double f = 520.0 * pr * std::pow (2.0, 1.6 * std::pow (u, 1.1)) * vib;
            adv (ph[0], f, sr);
            const double br = op[0].lp (rng.bip(), cOf (2500.0, sr)) * 0.08;
            const double y = sk::sin01 (ph[0]) + 0.08 * sk::sin01 (2.0 * ph[0]) + br;
            const double env = 0.45 + 0.55 * u;
            l = y * env * 0.3; r = y * env * 0.28;
        }
        void clock (double u, double& l, double& r)
        {
            const double rate = 2.0 * std::pow (2.0, 3.0 * std::pow (u, 1.6));
            acc += rate / sr;
            double ex = 0.0;
            if (acc >= 1.0 || n == 1)
            {
                if (acc >= 1.0) acc -= 1.0;
                ++tick; env1 = 1.0;
                const bool tk = tick & 1;
                res[0].set (sr, (tk ? 3200.0 : 2100.0) * pr, 0.025, 1.0); res[1].set (sr, (tk ? 900.0 : 760.0) * pr, 0.03, 1.0);
                ex = 1.0;
            }
            const double nb = env1 > 1.0e-3 ? rng.bip() * env1 : 0.0;
            env1 *= std::exp (-1.0 / (0.002 * sr));
            const double y = res[0].process (ex * 0.5 + nb * 0.6) * 1.1 + res[1].process (ex * 0.3 + nb * 0.3) * 0.8;
            const double env = 0.5 + 0.5 * u;
            const double pan = (tick & 1) ? -0.4 : 0.4;
            l = y * env * (0.5 - 0.5 * pan) * 1.8; r = y * env * (0.5 + 0.5 * pan) * 1.8;
        }
        void revCymbal (double t, double& l, double& r)
        {
            const double tau = std::min (Tb, 3.0) / 5.0;
            const double env = std::exp ((t - Tb) / tau);
            const double hp = 2500.0 * pr * (0.6 + 0.8 * E);
            fl[0].run (rng.bip(), hp, 0.7, sr); fr[0].run (rng.bip(), hp, 0.7, sr);
            l = fl[0].hp * env * 0.55; r = fr[0].hp * env * 0.55;
        }
        void drone (double u, double t, double& l, double& r, double& low)
        {
            const double f = 41.2 * pr;
            static const double rat[5] = { 1.0, 1.0595, 1.5, 2.012, 0.5 };
            double a = 0, b = 0;
            for (int i = 0; i < 5; ++i)
            {
                const double dt = adv (ph[i], f * rat[i], sr), dt2 = adv (ph2[i], f * rat[i] * 1.004, sr);
                const double g = i == 4 ? 0.0 : 1.0;
                a += saw (ph[i], dt) * g; b += saw (ph2[i], dt2) * g;
            }
            const double sub = sk::sin01 (ph[4]);
            const double fc = 120.0 * std::pow (2.0, 3.0 * u * (0.5 + E));
            fl[0].run (a, fc, 0.7, sr); fr[0].run (b, fc, 0.7, sr);
            lfo[0] += 0.8 * std::pow (2.0, 3.0 * u) / sr; if (lfo[0] >= 1.0) lfo[0] -= 1.0;
            const double beat = 1.0 - 0.4 * (0.5 + 0.5 * sk::sin01 (lfo[0]));
            const double env = (0.15 + 0.85 * std::pow (u, 1.2)) * beat;
            (void) t;
            l = (std::tanh (2.5 * fl[0].lp) * 0.32 + sub * 0.2) * env;
            r = (std::tanh (2.5 * fr[0].lp) * 0.32 + sub * 0.2) * env;
            low = sub * env * 0.35;
        }
        void engine (double u, double& l, double& r, double& low)
        {
            const double x = u * 3.0; const int gear = std::min (2, (int) x); const double gp = x - gear;
            const double f = 28.0 * pr * std::pow (2.0, 1.5 * std::pow (gp, 0.8) + 0.6 * gear);
            const double dt = adv (ph[0], f, sr);
            const double pulse = (ph[0] < 0.18 ? 1.0 : 0.0) - 0.18;
            (void) dt;
            const double nz = rng.bip() * (ph[0] < 0.3 ? 1.0 : 0.25);
            const double src = pulse * 1.6 + nz * 0.5 * (0.5 + E);
            fl[0].run (src, f * 7.0, 0.6, sr);
            adv (ph[1], f * 0.5, sr);
            const double y = std::tanh (2.0 * fl[0].lp);
            const double env = 0.25 + 0.75 * std::pow (u, 0.8);
            l = y * env * 0.4; r = (y * 0.92 + nz * 0.03) * env * 0.4;
            low = sk::sin01 (ph[1]) * env * 0.2;
        }
    };

    //==========================================================================
    // An impact of its own. Starts at the hit (process() from sample 0 after it). left / right and a low part for the LFE.
    class ImpactGen
    {
    public:
        void start (int type, double sampleRate, unsigned int seed, double pitchSt, double decay)
        {
            kind = type; sr = sampleRate; pr = std::pow (2.0, clampd (pitchSt, -24.0, 24.0) / 12.0); D = clampd (decay, 0.25, 4.0);
            rng.seed (seed * 1597334677u + 3812015801u);
            n = 0; acc = 0.0; slice = -1; sliceEnd = 0; sCnt = 0;
            for (int i = 0; i < kV; ++i) { ph[i] = 0.0; }
            for (auto& f : fl) f.reset();
            for (auto& f : fr) f.reset();
            for (auto& o : op) o.s = 0.0;
            for (auto& r : rs) r.reset();
            for (auto& g : gv) g.on = false;
            hold = 0.0; holdN = 0; sh = 0.0; shT = 0.0; shS = 0.0;
            setup();
        }
        bool finished() const { return kind == 0 || (double) n / sr > maxT; }

        inline void process (double& l, double& r, double& low)
        {
            l = r = low = 0.0;
            if (finished()) return;
            const double t = (double) n / sr;
            ++n;
            switch (kind)
            {
                case 1: subBoom (t, l, r, low); break;
                case 2: modal (t, l, r, low, 0.0); break;
                case 3: modal (t, l, r, low, 1.0); break;
                case 4: explosion (t, l, r, low); break;
                case 5: door (t, l, r, low); break;
                case 6: stab (t, l, r, low); break;
                case 7: glitch (t, l, r); break;
                case 8: punch (t, l, r, low); break;
                case 9: gun (t, l, r, low); break;
                case 10: crumble (t, l, r, low, false); break;
                case 11: bonk (t, l, r); break;
                case 12: ping (t, l, r); break;
                case 13: blast (t, l, r); break;
                case 14: crumble (t, l, r, low, true); break;
                case 15: thunder (t, l, r, low); break;
                case 16: drum (t, l, r, low); break;
                default: break;
            }
            {
                // level-matched (transients only half way: a gunshot stays shorter and lighter than a boom)
                static const double kGainDb[17] = { 0, -4.0, 6.0, 1.2, -1.9, 5.0, -1.9, -2.3, -1.1, 5.0, -1.4, -4.8, 1.0, 2.5, 6.0, 5.0, -4.9 };
                const double g = std::pow (10.0, kGainDb[kind] / 20.0);
                l *= g; r *= g; low *= g;
            }
            // the last 50 ms of the impact's life fade out, so a voice never stops on a step
            const double left = maxT - t;
            if (left < 0.05) { const double g = std::max (0.0, left / 0.05); l *= g; r *= g; low *= g; }
            l = clampd (l, -4.0, 4.0); r = clampd (r, -4.0, 4.0); low = clampd (low, -4.0, 4.0);
        }

    private:
        static constexpr int kV = 16, kR = 16, kG = 24;
        struct Shard { bool on = false; int res = 0; double age = 0, len = 0, amp = 0, pan = 0; };
        int kind = 0, slice = -1, sCnt = 0, holdN = 0;
        long long n = 0, sliceEnd = 0;
        double sr = 48000.0, pr = 1.0, D = 1.0, maxT = 1.0, acc = 0, hold = 0, sh = 0, shT = 0, shS = 0;
        double ph[kV] = {}, sF = 100, sAmp = 0, sPan = 0; int sKind = 0;
        Svf fl[3], fr[3];
        OnePole op[4];
        sk::Resonator rs[kR];
        double rsPan[kR] = {};
        Shard gv[kG];
        sk::Rng rng;

        static inline double att (double t, double a) { return std::min (1.0, t / a); }

        void setup()
        {
            switch (kind)
            {
                case 1: maxT = 3.0 * D; break;
                case 2:
                {
                    static const double rat[8] = { 1.0, 2.76, 5.40, 8.93, 1.59, 3.71, 6.6, 11.3 }, dc[8] = { 1.6, 1.1, 0.8, 0.5, 1.2, 0.9, 0.6, 0.4 };
                    for (int m = 0; m < 8; ++m) { rs[m].set (sr, 820.0 * pr * rat[m] * (1.0 + 0.01 * rng.bip()), dc[m] * 0.6 * D, 1.0 / (1.0 + 0.3 * m)); rsPan[m] = (m & 1) ? 0.5 : -0.5; }
                    maxT = 1.5 * D + 0.2; break;
                }
                case 3:
                    for (int m = 0; m < 12; ++m)
                    {
                        const double f = 180.0 * pr * std::pow (5200.0 / 180.0, rng.uni());
                        rs[m].set (sr, f, (0.3 + 1.5 * rng.uni()) * D, 0.7); rsPan[m] = rng.bip() * 0.8;
                    }
                    maxT = 2.4 * D + 0.2; break;
                case 4: maxT = 4.0 * D; break;
                case 5:
                {
                    static const double f[5] = { 105.0, 228.0, 410.0, 690.0, 1150.0 }, dc[5] = { 0.18, 0.12, 0.08, 0.06, 0.04 };
                    for (int m = 0; m < 5; ++m) { rs[m].set (sr, f[m] * pr, dc[m] * D, 1.0); rsPan[m] = (m & 1) ? 0.25 : -0.25; }
                    rs[5].set (sr, 2800.0 * pr, 0.03, 1.0); rs[6].set (sr, 4100.0 * pr, 0.025, 1.0); rsPan[5] = 0.6; rsPan[6] = -0.4;
                    maxT = 0.8 * D + 0.2; break;
                }
                case 6: maxT = 2.5 * D + 0.2; break;
                case 7: maxT = 0.9 * D; break;
                case 8: maxT = 0.7 * D + 0.1; break;
                case 9: maxT = 0.9 * D + 0.2; break;
                case 10: maxT = 2.2 * D + 0.2; break;
                case 11: maxT = 1.6 * D + 0.1; break;
                case 12: maxT = 1.4 * D + 0.2; break;
                case 13: maxT = 0.8 * D + 0.1; break;
                case 14: maxT = 1.6 * D + 0.2; break;
                case 15: maxT = 6.0 * D; break;
                case 16:
                    rs[0].set (sr, 400.0 * pr, 0.05, 1.0);
                    maxT = 2.2 * D; break;
                default: maxT = 0.0; break;
            }
        }

        void subBoom (double t, double& l, double& r, double& low)
        {
            const double f = 38.0 * pr + 72.0 * pr * std::exp (-t / 0.045);
            adv (ph[0], f, sr);
            const double a = std::exp (-t / (1.1 * D)) * att (t, 0.001);
            const double y = std::tanh (1.5 * sk::sin01 (ph[0])) / std::tanh (1.5), yq = std::tanh (1.5 * sk::sin01 (ph[0] + 0.25)) / std::tanh (1.5);
            const double ck = t < 0.004 ? op[0].lp (rng.bip(), cOf (2500.0, sr)) * (1.0 - t / 0.004) * 0.6 : 0.0;
            l = (y + ck) * a * 0.75; r = (yq + ck) * a * 0.75;
            low = y * a * 0.9;
        }
        // 2: hammer and anvil (few bright modes, a thunk); 3: metal slam (many random modes, crash, low body)
        void modal (double t, double& l, double& r, double& low, double slam)
        {
            const int nm = slam > 0.0 ? 12 : 8;
            double ex = 0.0;
            if (slam > 0.0) ex = t < 0.025 ? rng.bip() * (1.0 - t / 0.025) * 0.6 : 0.0;
            else ex = (n == 1 ? 1.0 : 0.0) + (t < 0.002 ? rng.bip() * 0.5 : 0.0);
            double a = 0, b = 0;
            for (int m = 0; m < nm; ++m) { const double y = rs[m].process (ex); a += y * (0.5 - 0.5 * rsPan[m]); b += y * (0.5 + 0.5 * rsPan[m]); }
            const double g = slam > 0.0 ? 2.2 : 3.0;
            a *= g; b *= g;
            if (slam > 0.0)
            {
                fl[0].run (rng.bip(), 1500.0 * pr, 0.7, sr); fr[0].run (rng.bip(), 1500.0 * pr, 0.7, sr);
                const double cr = std::exp (-t / (0.6 * D)) * att (t, 0.002) * 0.25;
                adv (ph[0], 55.0 * pr, sr);
                const double body = sk::sin01 (ph[0]) * std::exp (-t / (0.4 * D)) * 0.5;
                a += fl[0].hp * cr + body; b += fr[0].hp * cr + body;
                low = body;
            }
            else
            {
                adv (ph[0], 90.0 * pr + 50.0 * pr * std::exp (-t / 0.01), sr);
                const double th = sk::sin01 (ph[0]) * std::exp (-t / 0.05) * 0.6;
                a += th; b += th; low = th;
            }
            l = a * 0.7; r = b * 0.7;
        }
        void explosion (double t, double& l, double& r, double& low)
        {
            const double fc = 300.0 + 7000.0 * pr * std::exp (-t / 0.12);
            fl[0].run (rng.bip(), fc, 0.9, sr); fr[0].run (rng.bip(), fc, 0.9, sr);
            if (--holdN <= 0) { holdN = (int) (sr / 25.0); shT = rng.uni(); }
            shS += (shT - shS) * cOf (40.0, sr);
            const double am = 1.0 - 0.35 * shS;
            const double env = att (t, 0.003) * (0.65 * std::exp (-t / (0.25 * D)) + 0.35 * std::exp (-t / (1.6 * D))) * am;
            double crk = 0.0;
            if (t < 1.2 * D && rng.chance (0.0015 * std::exp (-t / (0.5 * D)) * 48000.0 / sr)) hold = rng.bip() * 0.8;
            crk = hold; hold *= 0.9;
            adv (ph[0], 32.0 * pr + 20.0 * pr * std::exp (-t / 0.08), sr);
            const double sub = sk::sin01 (ph[0]) * std::exp (-t / (0.6 * D)) * att (t, 0.002);
            l = (fl[0].lp * 1.3 + crk * 0.5) * env + sub * 0.55;
            r = (fr[0].lp * 1.3 - crk * 0.4) * env + sub * 0.55;
            low = sub * 0.8 + op[0].lp (fl[0].lp, cOf (120.0, sr)) * env;
        }
        void door (double t, double& l, double& r, double& low)
        {
            const double ex = t < 0.006 ? op[0].lp (rng.bip(), cOf (1800.0, sr)) * (1.0 - t / 0.006) : 0.0;
            double a = 0, b = 0;
            for (int m = 0; m < 5; ++m) { const double y = rs[m].process (ex); a += y * (0.5 - 0.5 * rsPan[m]); b += y * (0.5 + 0.5 * rsPan[m]); }
            const double e2 = (t > 0.035 && t < 0.037) || (t > 0.06 && t < 0.0615) ? rng.bip() : 0.0;
            for (int m = 5; m < 7; ++m) { const double y = rs[m].process (e2) * 0.6; a += y * (0.5 - 0.5 * rsPan[m]); b += y * (0.5 + 0.5 * rsPan[m]); }
            adv (ph[0], 70.0 * pr, sr);
            const double th = sk::sin01 (ph[0]) * std::exp (-t / (0.08 * D)) * att (t, 0.001) * 0.7;
            l = a * 4.0 + th; r = b * 4.0 + th;
            low = th;
        }
        void stab (double t, double& l, double& r, double& low)
        {
            static const double iv[6] = { 0.0, 7.0, 12.0, 15.0, 19.0, 24.0 };
            const double f = 98.0 * pr;
            double a = 0, b = 0;
            for (int i = 0; i < 12; ++i)
            {
                const double fi = f * std::pow (2.0, iv[i >> 1] / 12.0) * ((i & 1) ? 1.004 : 0.996);
                const double dt = adv (ph[i], fi, sr);
                const double s = saw (ph[i], dt);
                if (i & 1) b += s; else a += s;
            }
            const double fc = 700.0 + 5000.0 * std::exp (-t / 0.15);
            fl[0].run (a, fc, 0.9, sr); fr[0].run (b, fc, 0.9, sr);
            const double env = att (t, 0.006) * (std::exp (-t / (0.35 * D)) + 0.2 * std::exp (-t / (1.2 * D)));
            adv (ph[12], 73.0 * pr * (1.0 + 0.1 * std::exp (-t / 0.05)), sr); adv (ph[13], 73.0 * pr * 1.5, sr);
            const double timp = (sk::sin01 (ph[12]) + 0.4 * sk::sin01 (ph[13]) * std::exp (-t / 0.3)) * std::exp (-t / (0.9 * D)) * att (t, 0.002);
            fl[1].run (rng.bip(), 5000.0, 0.7, sr); fr[1].run (rng.bip(), 5000.0, 0.7, sr);
            const double cym = std::exp (-t / (1.2 * D)) * att (t, 0.004) * 0.12;
            l = fl[0].lp * env * 0.16 + timp * 0.45 + fl[1].hp * cym;
            r = fr[0].lp * env * 0.16 + timp * 0.45 + fr[1].hp * cym;
            low = timp * 0.5;
        }
        void glitch (double t, double& l, double& r)
        {
            if ((long long) n >= sliceEnd)
            {
                ++slice;
                const int len = (int) ((0.025 + 0.045 * rng.uni()) * sr);
                sliceEnd = n + len;
                const int pick = rng.below (8);
                if (slice > 0 && pick < 2) { /* stutter: the last slice again */ ph[0] = 0.0; }
                else { sKind = pick < 5 ? 0 : (pick < 7 ? 1 : 2); sF = 80.0 * pr * std::pow (2500.0 / 80.0, rng.uni()); sPan = rng.bip() * 0.8; ph[0] = 0.0; }
                sAmp = 0.6 + 0.4 * rng.uni();
            }
            double x = 0.0;
            if (sKind == 0) { adv (ph[0], sF, sr); x = ph[0] < 0.5 ? 0.7 : -0.7; }
            else if (sKind == 1) x = rng.bip() * 0.6;
            if (++sCnt % 6 == 0) hold = std::round (x * 4.0) / 4.0;
            const double env = std::exp (-t / (0.5 * D)) * sAmp;
            l = hold * env * (0.5 - 0.5 * sPan) * 1.4; r = hold * env * (0.5 + 0.5 * sPan) * 1.4;
        }
        void punch (double t, double& l, double& r, double& low)
        {
            adv (ph[0], 55.0 * pr + 115.0 * pr * std::exp (-t / 0.025), sr);
            const double body = sk::sin01 (ph[0]) * std::exp (-t / (0.18 * D)) * att (t, 0.0008);
            const double ck = t < 0.0025 ? op[0].lp (rng.bip(), cOf (4000.0, sr)) * (1.0 - t / 0.0025) : 0.0;
            fl[0].run (rng.bip(), 900.0 * pr, 1.0, sr);
            const double slap = fl[0].bp * std::exp (-t / 0.012) * 0.8;
            const double y = body * 1.1 + ck * 1.2 + slap;
            l = y * 0.8; r = y * 0.8; low = body;
        }
        void gun (double t, double& l, double& r, double& low)
        {
            auto crack = [&] (double tt, Svf& f, double x) { f.run (x, 900.0 * pr, 0.7, sr); return tt >= 0.0 && tt < 0.08 ? f.hp * std::exp (-tt / 0.006) : 0.0; };
            const double x1 = rng.bip(), x2 = rng.bip();
            const double c = crack (t, fl[0], x1);
            fl[1].run (x1, 1400.0 * pr, 0.33, sr);
            const double mid = fl[1].bp * std::exp (-t / 0.03) * 0.9;
            adv (ph[0], 55.0 * pr + 35.0 * pr * std::exp (-t / 0.02), sr);
            const double th = sk::sin01 (ph[0]) * std::exp (-t / 0.07) * att (t, 0.0005);
            const double te = t - 0.11 * D;
            const double echo = op[0].lp (crack (te, fr[0], x2), cOf (2200.0, sr)) * 0.5 + (te > 0.0 ? op[1].lp (rng.bip(), cOf (600.0, sr)) * std::exp (-te / (0.25 * D)) * 0.25 : 0.0);
            l = (c * 1.4 + mid + th * 0.8) * 0.8 + echo * 0.3;
            r = (c * 1.3 + mid + th * 0.8) * 0.8 + echo * 0.9;
            low = th * 0.7;
        }
        // 10: stone crumble (low-mid grains, a thud and a rumble); 14: glass shatter (high ringing shards on a bright crack)
        void crumble (double t, double& l, double& r, double& low, bool glass)
        {
            const double rate = (glass ? 320.0 : 220.0) * std::exp (-t / ((glass ? 0.25 : 0.35) * D));
            acc += rate / sr;
            if (acc >= 1.0 && t < maxT - 0.25)
            {
                acc -= std::floor (acc);
                for (int k = 0; k < kG; ++k)
                    if (! gv[k].on)
                    {
                        auto& g = gv[k];
                        g.on = true; g.res = k % kR; g.age = 0.0; g.amp = (0.3 + 0.7 * rng.uni()); g.pan = rng.bip() * 0.9;
                        const double f = glass ? 2200.0 * pr * std::pow (9000.0 / 2200.0, rng.uni()) : 250.0 * pr * std::pow (2600.0 / 250.0, rng.uni());
                        g.len = glass ? (0.03 + 0.22 * rng.uni()) : (0.004 + 0.014 * rng.uni());
                        rs[g.res].set (sr, f, glass ? g.len : 0.03 + 0.05 * rng.uni(), 1.0);
                        rs[g.res].reset();
                        break;
                    }
            }
            double a = 0, b = 0;
            for (auto& g : gv)
            {
                if (! g.on) continue;
                const double ex = glass ? (g.age == 0.0 ? 1.0 : 0.0) : (g.age < g.len ? rng.bip() : 0.0);
                const double y = rs[g.res].process (ex) * g.amp * (glass ? 2.2 : 1.6);
                a += y * (0.5 - 0.5 * g.pan); b += y * (0.5 + 0.5 * g.pan);
                g.age += 1.0 / sr;
                if (g.age > (glass ? g.len * 1.5 : g.len + 0.1)) g.on = false;
            }
            if (glass)
            {
                fl[0].run (rng.bip(), 2000.0 * pr, 0.7, sr); fr[0].run (rng.bip(), 2000.0 * pr, 0.7, sr);
                const double ce = std::exp (-t / 0.012) * 0.9;
                l = a + fl[0].hp * ce; r = b + fr[0].hp * ce;
            }
            else
            {
                adv (ph[0], 60.0 * pr, sr);
                const double thud = sk::sin01 (ph[0]) * std::exp (-t / 0.15) * att (t, 0.002) * 0.6;
                const double rum = op[0].lp (rng.bip(), cOf (140.0, sr)) * std::exp (-t / (0.6 * D)) * att (t, 0.01) * 2.5;
                l = a + thud + rum; r = b + thud + rum * 0.9;
                low = thud + rum;
            }
        }
        void bonk (double t, double& l, double& r)
        {
            const double f = 330.0 * pr * (1.0 + 0.35 * std::exp (-t / 0.25) * sk::sin01 (11.0 * t));
            adv (ph[0], f, sr);
            const double a = std::exp (-t / (0.55 * D)) * att (t, 0.002);
            if (n == 1) rs[0].set (sr, 1250.0 * pr, 0.06, 1.0);
            const double wb = rs[0].process (n == 1 ? 1.0 : 0.0) * 2.0;
            const double y = (sk::sin01 (ph[0]) + 0.2 * sk::sin01 (2.0 * ph[0])) * a * 0.7 + wb;
            l = y; r = y;
        }
        void ping (double t, double& l, double& r)
        {
            auto note = [&] (double tt, double f, double& p1, double& p2, double& p3)
            {
                if (tt < 0.0) return 0.0;
                adv (p1, f, sr); adv (p2, f * 2.0, sr); adv (p3, f * 3.0, sr);
                return (sk::sin01 (p1) + 0.35 * sk::sin01 (p2) * std::exp (-tt / 0.08) + 0.12 * sk::sin01 (p3) * std::exp (-tt / 0.04)) * std::exp (-tt / (0.35 * D)) * att (tt, 0.0015);
            };
            const double f1 = 1318.5 * pr;
            const double a = note (t, f1, ph[0], ph[1], ph[2]), b = note (t - 0.09, f1 * 1.4983, ph[3], ph[4], ph[5]);
            l = (a * 0.7 + b * 0.35) * 0.55; r = (a * 0.35 + b * 0.7) * 0.55;
        }
        void blast (double t, double& l, double& r)
        {
            const double f = 150.0 * pr + 3800.0 * pr * std::exp (-t / 0.06);
            const double I = 2.5 * std::exp (-t / 0.15) / kTwoPi;
            adv (ph[0], f, sr); adv (ph[1], f * 1.5, sr); adv (ph[2], f * 1.02, sr); adv (ph[3], f * 1.53, sr);
            const double a = std::exp (-t / (0.22 * D)) * att (t, 0.001);
            fl[0].run (rng.bip(), 3000.0, 0.7, sr);
            const double zap = fl[0].hp * std::exp (-t / 0.02) * 0.3;
            l = (sk::sin01 (ph[0] + I * sk::sin01 (ph[1])) * a + zap) * 0.55;
            r = (sk::sin01 (ph[2] + I * sk::sin01 (ph[3])) * a + zap) * 0.55;
        }
        void thunder (double t, double& l, double& r, double& low)
        {
            fl[0].run (rng.bip(), 600.0 * pr, 0.7, sr); fr[0].run (rng.bip(), 600.0 * pr, 0.7, sr);
            const double crk = std::exp (-t / 0.025) * 1.1;
            if (--holdN <= 0) { holdN = (int) (sr / 3.0); shT = 0.3 + 0.7 * rng.uni(); }
            shS += (shT - shS) * cOf (4.0, sr);
            const double re = (1.0 - std::exp (-t / 0.15)) * std::exp (-t / (1.8 * D)) * shS;
            const double ra = op[0].lp (rng.bip(), cOf (220.0 * pr, sr)), rb = op[1].lp (rng.bip(), cOf (220.0 * pr, sr));
            l = fl[0].hp * crk + ra * re * 3.2; r = fr[0].hp * crk + rb * re * 3.2;
            low = (ra + rb) * re * 1.6;
        }
        void drum (double t, double& l, double& r, double& low)
        {
            const double f = 62.0 * pr + 40.0 * pr * std::exp (-t / 0.03);
            adv (ph[0], f, sr); adv (ph[1], f * 1.59, sr); adv (ph[2], f * 2.14, sr);
            const double a = std::exp (-t / (0.7 * D)) * att (t, 0.0015);
            const double body = sk::sin01 (ph[0]) * a + 0.35 * sk::sin01 (ph[1]) * std::exp (-t / (0.25 * D)) + 0.2 * sk::sin01 (ph[2]) * std::exp (-t / (0.15 * D));
            const double skin = rs[0].process (t < 0.02 ? rng.bip() * (1.0 - t / 0.02) : 0.0) * 1.4;
            l = (body * 0.85 + skin) * 0.85; r = (body * 0.85 + skin * 0.9) * 0.85;
            low = sk::sin01 (ph[0]) * a;
        }
    };

    //==========================================================================
    // What the tail is made of, on top of (or instead of) the composed reverb. x: the send into the tail (after its low cut), t: seconds after the hit.
    class TailFx
    {
    public:
        void start (int type, double sampleRate, unsigned int seed, double tailSec, double bright)
        {
            kind = type; sr = sampleRate; T = std::max (0.3, tailSec); bf = std::pow (2.0, bright);
            rng.seed (seed * 3266489917u + 668265263u);
            for (auto& r : res) r.reset();
            static const double rat[6] = { 1.0, 1.51, 2.37, 3.14, 4.11, 5.73 };
            for (int m = 0; m < 6; ++m) res[m].set (sr, std::min (0.44 * sr, 340.0 * rat[m] * bf), (2.4 - 0.25 * m) * std::min (2.0, T / 3.0), 1.0 / (1.0 + 0.3 * m));
            dlen = std::max (64, std::min (kD - 2, (int) (0.38 * sr)));
            if (kind == 6) { for (auto& v : dl) v = 0.0; for (auto& v : dr) v = 0.0; }
            dp = 0; lpL = lpR = 0.0; acc = 0.0; holdN = 0; shT = shS = 0.0; rumL = rumR = 0.0;
            for (auto& g : gv) g.on = false;
        }
        // how loud the composed reverb stays at time t (1 = as composed)
        inline double reverbGain (double t) const
        {
            switch (kind)
            {
                case 3: { const double x = clampd (t / (0.85 * T), 0.0, 1.0); const double cut = t > 0.85 * T ? std::max (0.0, 1.0 - (t - 0.85 * T) / 0.02) : 1.0; return (0.05 + 1.6 * x * x) * cut; }
                case 7: return t < 0.28 ? 1.4 : std::max (0.0, 1.0 - (t - 0.28) / 0.03) * 1.4;
                case 4: return 0.5;
                case 5: return 0.6;
                case 6: return 0.35;
                case 8: return 0.6;
                default: return 1.0;
            }
        }
        // the extra part (left / right) and a low part for the LFE
        inline void process (double x, double t, double& l, double& r, double& low)
        {
            l = r = low = 0.0;
            switch (kind)
            {
                case 4:
                {
                    double a = 0, b = 0;
                    for (int m = 0; m < 6; ++m) { const double y = res[m].process (x); if (m & 1) b += y; else a += y; }
                    l = a * 1.2; r = b * 1.2;
                    break;
                }
                case 5:      // debris: pebbles and splinters falling, thinning out
                {
                    const double rate = 70.0 * std::exp (-t / (0.35 * T));
                    acc += rate / sr;
                    if (acc >= 1.0 && t < T * 0.9)
                    {
                        acc -= std::floor (acc);
                        for (int k = 0; k < kG; ++k)
                            if (! gv[k].on)
                            {
                                auto& g = gv[k]; g.on = true; g.age = 0.0; g.len = 0.002 + 0.01 * rng.uni(); g.amp = (0.2 + 0.8 * rng.uni()) * std::exp (-t / (0.5 * T)); g.pan = rng.bip();
                                gres[k].set (sr, 400.0 * bf * std::pow (12.0, rng.uni()), 0.02 + 0.06 * rng.uni(), 1.0); gres[k].reset();
                                break;
                            }
                    }
                    double a = 0, b = 0;
                    for (int k = 0; k < kG; ++k)
                    {
                        auto& g = gv[k]; if (! g.on) continue;
                        const double y = gres[k].process (g.age < g.len ? rng.bip() : 0.0) * g.amp * 1.4;
                        a += y * (0.5 - 0.5 * g.pan); b += y * (0.5 + 0.5 * g.pan);
                        g.age += 1.0 / sr; if (g.age > g.len + 0.12) g.on = false;
                    }
                    l = a; r = b;
                    break;
                }
                case 6:      // echo: a ping-pong delay, darker each time round
                {
                    const int rd = (dp - dlen + kD) % kD;
                    const double ol = dl[rd], orr = dr[rd];
                    lpL += (orr - lpL) * cOf (3000.0 * bf, sr); lpR += (ol - lpR) * cOf (3000.0 * bf, sr);
                    dl[dp] = x * 1.5 + lpL * 0.55; dr[dp] = lpR * 0.55;
                    dp = (dp + 1) % kD;
                    l = ol * 1.3; r = orr * 1.3;
                    break;
                }
                case 8:      // rumble: a low roll that swells and fades over the tail
                {
                    if (--holdN <= 0) { holdN = (int) (sr / 2.5); shT = 0.35 + 0.65 * rng.uni(); }
                    shS += (shT - shS) * cOf (3.0, sr);
                    const double e = (1.0 - std::exp (-t / 0.3)) * std::exp (-t / (0.45 * T)) * shS;
                    rumL += (rng.bip() - rumL) * cOf (160.0, sr); rumR += (rng.bip() - rumR) * cOf (160.0, sr);
                    l = rumL * e * 2.6; r = rumR * e * 2.6; low = (rumL + rumR) * e * 1.2;
                    break;
                }
                default: break;
            }
        }
        int kind = 0;

    private:
        static constexpr int kG = 16, kD = 96000;      // (the echo line: 0.38 s up to 192 kHz)
        struct G { bool on = false; double age = 0, len = 0, amp = 0, pan = 0; };
        double sr = 48000.0, T = 4.0, bf = 1.0, lpL = 0, lpR = 0, acc = 0, shT = 0, shS = 0, rumL = 0, rumR = 0;
        int dlen = 1, dp = 0, holdN = 0;
        double dl[kD] = {}, dr[kD] = {};
        sk::Resonator res[6], gres[kG];
        G gv[kG];
        sk::Rng rng;
    };

    //==========================================================================
    // A master colour after the room, on every output channel. amt 0..1. Only runs when picked.
    class Colour
    {
    public:
        void start (int type, double amount, double sampleRate)
        {
            kind = type; a = clampd (amount, 0.0, 1.0); sr = sampleRate;
            for (int c = 0; c < 8; ++c) { s1[c] = s2[c] = s3[c] = hold[c] = 0.0; cnt[c] = 0; for (auto& f : bq[c]) f.reset(); }
            ph = 0.0; lfo = 0.0; wp = 0;
            if (kind == 6) for (auto& row : wb) for (auto& v : row) v = 0.0;
            if (kind == 5) for (int c = 0; c < 8; ++c) { bq[c][0].highpass (sr, 300.0 + 200.0 * a, 0.8); bq[c][1].lowpass (sr, 3400.0 - 1200.0 * a, 0.9); }
            if (kind == 7) for (int c = 0; c < 8; ++c) { bq[c][0].lowpass (sr, 1400.0 - 1000.0 * a, 0.9); bq[c][1].lowpass (sr, 1400.0 - 1000.0 * a, 0.6); }
        }
        bool on() const { return kind > 0 && a > 0.0; }

        inline void process (double* out, int nc)
        {
            nc = std::min (nc, 8);
            ph += (60.0 + 90.0 * a) / sr; if (ph >= 1.0) ph -= 1.0;
            lfo += 0.45 / sr; if (lfo >= 1.0) lfo -= 1.0;
            for (int c = 0; c < nc; ++c)
            {
                const double x = out[c];
                double y = x;
                switch (kind)
                {
                    case 1: { s1[c] += (x - s1[c]) * cOf (9000.0 - 4000.0 * a, sr); const double g = 1.0 + 3.0 * a; y = std::tanh (g * s1[c]) / std::tanh (g) * (1.0 + 0.3 * a); break; }
                    case 2: { const int N = 1 + (int) (a * 7.0); if (cnt[c]++ % N == 0) { const double q = std::pow (2.0, 12.0 - 8.0 * a); hold[c] = std::round (x * q) / q; } y = (1.0 - a) * x + a * hold[c] * 1.1; break; }
                    case 3: { const double m = sk::sin01 (ph + 0.13 * c); y = (1.0 - a) * x + a * x * m * 1.7; break; }
                    case 4: { s1[c] += (x - s1[c]) * cOf (60.0, sr); const double h = (x - s1[c]) * (1.0 + 8.0 * a); double f = h; for (int k = 0; k < 2 && std::abs (f) > 1.0; ++k) f = f > 1.0 ? 2.0 - f : (f < -1.0 ? -2.0 - f : f); y = (1.0 - a) * x + a * std::tanh (1.5 * f) * 0.7; break; }
                    case 5: { const double b = bq[c][1].process (bq[c][0].process (x)); y = (1.0 - a) * x + a * std::tanh (2.0 * b) * 1.6; break; }
                    case 6:
                    {
                        const double d = (0.006 + 0.006 * a * (0.5 + 0.5 * sk::sin01 (lfo + 0.17 * c))) * sr;
                        wb[c][wp] = x;
                        const double rp = wp - d; int i0 = (int) std::floor (rp); const double fr = rp - i0;
                        auto at = [&] (int i) { i %= kW; if (i < 0) i += kW; return wb[c][i]; };
                        const double w = at (i0) + (at (i0 + 1) - at (i0)) * fr;
                        y = (1.0 - 0.5 * a) * x + a * w * 0.9;
                        break;
                    }
                    case 7: { const double b = bq[c][1].process (bq[c][0].process (x)); y = (1.0 - a) * x + a * b * 1.5; break; }
                    case 8: { s1[c] += (x - s1[c]) * cOf (3500.0, sr); const double hi = x - s1[c]; y = x + a * std::tanh (3.0 * hi) * 0.8; break; }
                    default: break;
                }
                out[c] = y;
            }
            if (kind == 6) wp = (wp + 1) % kW;
        }

    private:
        static constexpr int kW = 2048;
        int kind = 0, wp = 0, cnt[8] = {};
        double a = 0, sr = 48000.0, ph = 0, lfo = 0;
        double s1[8] = {}, s2[8] = {}, s3[8] = {}, hold[8] = {};
        sk::Biquad bq[8][2];
        double wb[8][kW] = {};
    };
}
}
