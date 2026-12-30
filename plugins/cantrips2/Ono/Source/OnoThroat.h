#pragma once

// ONO 2: a simulated throat (plain C++17, no JUCE).
//
//   * two vocal folds as unequal two-mass springs (after Steinecke and Herzel): the inequality makes the pulses
//     uneven the way a roar's are, so the roughness is not an effect laid on top;
//   * false folds that flap at a half or a third of the voice, pulled towards it but never quite locked: the growl;
//   * the air column as 44 short tubes whose shape follows the mouth (areas, not formants, are what moves), with a
//     nose, the small pockets beside the larynx, and noise that is born only while air is moving.
// The tube always has the same number of sections, so a longer throat runs at a lower rate and is resampled at the end.
// Offline only: OnoTake.h builds the takes from it. The voice of Ono 1 (Retro) is OnoVoice.h (its Talk is OnoTongues.h).

#include "OnoVoice.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace ono::throat
{
    // Areas in cm2: pharynx, mouth, lips, the narrow part above the folds; and how far (0..1) and where the tongue closes in.
    struct Mouth { double ph, oral, lip, epi, tongue, tongueAt; };
    enum MouthShape { mRest, mAh, mAeh, mOh, mOo, mRoar, mSnarl, mShut, kMouths };
    inline constexpr Mouth kMouth[kMouths] =
    {
        { 3.0, 3.0, 2.5, 0.70, 0.00, 0.60 }, { 1.3, 7.0, 6.0,  0.45, 0.00, 0.45 }, { 2.4, 6.5, 7.0, 0.40, 0.00, 0.50 }, { 2.2, 6.0, 1.6,  0.60, 0.25, 0.50 },
        { 3.2, 4.5, 0.6, 0.70, 0.70, 0.55 }, { 2.6, 9.0, 11.0, 0.40, 0.00, 0.50 }, { 4.8, 2.0, 4.5, 0.35, 0.55, 0.72 }, { 3.0, 2.5, 0.12, 0.70, 0.30, 0.70 },
    };

    // One moment of a performance: time 0..1, lung pressure, semitones, roughness, air, mouth.
    struct Key { double t, p, st, rough, air, mouth; };

    // A creature's throat.
    struct Body
    {
        double len;         // cm, folds to lips (a man: 17.5)
        double f0;          // Hz
        double unequal;     // how different the two folds are
        double flap;        // depth of the false folds
        double flapRatio;   // their speed against the voice
        double wet, breath, nasal, twang, chest;
        double under;       // level of the second voice
        double underRatio;  // its pitch against the first
        double top;         // how much of the very top is left
    };

    inline constexpr Body kBody[kCreatures] =
    {
        //  len   f0   uneq  flap  ratio  wet  brth  nas   twg   chest und   uRat  top
        { 18.5, 100, 0.30, 0.55, 0.500, 0.9, 0.75, 0.25, 0.25, 0.25, 0.00, 0.50, 0.45 },   // Undead
        { 27.0,  74, 0.22, 0.55, 0.500, 0.5, 0.30, 0.05, 0.55, 0.80, 0.45, 0.62, 0.50 },   // Troll
        { 14.0, 225, 0.22, 0.35, 0.333, 0.5, 0.25, 0.55, 0.95, 0.00, 0.00, 0.50, 0.65 },   // Goblin
        { 21.5,  98, 0.20, 0.50, 0.500, 0.5, 0.25, 0.10, 0.80, 0.60, 0.30, 0.60, 0.55 },   // Orc
        { 30.0,  66, 0.20, 0.50, 0.500, 0.7, 0.40, 0.00, 0.40, 0.90, 0.45, 0.58, 0.45 },   // Ogre
        { 24.0,  84, 0.26, 0.70, 0.333, 0.4, 0.35, 0.05, 0.95, 0.80, 0.60, 0.55, 0.60 },   // Demon
        { 17.0, 150, 0.15, 0.10, 0.500, 0.1, 1.10, 0.15, 0.35, 0.00, 0.30, 1.50, 0.70 },   // Wraith
        { 25.0,  92, 0.26, 0.60, 0.500, 0.6, 0.40, 0.15, 0.65, 0.70, 0.30, 0.66, 0.50 },   // Beast
        { 38.0,  62, 0.22, 0.55, 0.333, 0.5, 0.50, 0.00, 0.60, 1.00, 0.55, 0.55, 0.55 },   // Dragon
        { 22.0, 104, 0.28, 0.75, 0.333, 0.2, 0.30, 0.05, 0.90, 0.40, 0.30, 0.70, 0.60 },   // Gargoyle
        { 16.0, 150, 0.06, 0.05, 0.500, 0.2, 0.35, 0.05, 0.35, 0.05, 0.00, 0.50, 0.80 },   // Elf
        { 19.5,  98, 0.16, 0.30, 0.500, 0.5, 0.25, 0.05, 0.60, 0.65, 0.15, 0.50, 0.55 },   // Dwarf
        { 10.0, 330, 0.05, 0.00, 0.500, 0.2, 0.15, 0.20, 0.50, 0.00, 0.00, 0.50, 0.90 },   // Critter
    };

    struct Knobs { double rough = 1.0, breath = 1.0, chest = 1.0; };

    // A slow random line made of several speeds, about unit spread.
    struct Drift
    {
        double a = 0.0, b = 0.0, c = 0.0;
        double step (Rng& r, double dt)
        {
            auto move = [&] (double& y, double hz)
            {
                const double k = 1.0 - std::exp (-2.0 * kPiOno * hz * dt);
                y += k * (r.gauss() * std::sqrt ((2.0 - k) / k) - y);
            };
            move (a, 0.8); move (b, 3.5); move (c, 14.0);
            return 0.62 * a + 0.55 * b + 0.45 * c;
        }
    };

    // A windowed-sinc read of x at 'ratio' input samples per output sample (above 1: faster, so it is low-passed too).
    inline std::vector<double> resample (const std::vector<double>& x, double ratio)
    {
        const int n = (int) x.size(), m = std::max (0, (int) (n / ratio) - 1);
        std::vector<double> out ((size_t) m, 0.0);
        const double fc = std::min (1.0, 1.0 / ratio) * 0.95;
        constexpr int H = 16;
        const int half = (int) (H / fc);
        for (int i = 0; i < m; ++i)
        {
            const double pos = i * ratio;
            const int b = (int) pos;
            double s = 0.0;
            for (int q = std::max (0, b - half + 1); q <= std::min (n - 1, b + half); ++q)
            {
                const double d = (pos - q) * fc, w = std::cos (kPiOno * 0.5 * clampd (d / H, -1.0, 1.0));
                s += x[(size_t) q] * (std::abs (d) < 1.0e-9 ? 1.0 : std::sin (kPiOno * d) / (kPiOno * d)) * w * w;
            }
            out[(size_t) i] = s * fc;
        }
        return out;
    }

    inline void evalKeys (const std::vector<Key>& k, double u, Key& o, Mouth& mo)
    {
        size_t j = 0;
        while (j + 2 < k.size() && u >= k[j + 1].t) ++j;
        const Key& a = k[j];
        const Key& b = k[j + 1];
        const double w = smooth ((u - a.t) / std::max (1.0e-6, b.t - a.t));
        auto mix = [w] (double x, double y) { return x + (y - x) * w; };
        auto area = [w] (double x, double y) { return x * std::pow (y / x, w); };
        o = { u, mix (a.p, b.p), mix (a.st, b.st), mix (a.rough, b.rough), mix (a.air, b.air), 0.0 };
        const Mouth& x = kMouth[(int) a.mouth];
        const Mouth& y = kMouth[(int) b.mouth];
        mo = { area (x.ph, y.ph), area (x.oral, y.oral), area (x.lip, y.lip), area (x.epi, y.epi), mix (x.tongue, y.tongue), mix (x.tongueAt, y.tongueAt) };
    }

    // One voice for 'seconds', at sr. Empty when cancelled.
    inline std::vector<double> render (const Body& w, const Knobs& kn, const std::vector<Key>& keys, double seconds, double semis,
                                       double sr, uint64_t seed, const std::atomic<bool>* cancel)
    {
        // Set by a search against recordings of animals and creatures (docs/CANTRIPS.md), not by ear.
        constexpr double kOpen = 0.200, kRough = 0.264, kAsp = 0.00338, kNoiseHz = 3500.0, kHiss = 0.0009, kChest = 0.0020, kLeak = 0.0164,
                         kTopHz = 1200.0, kFlapNoise = 0.80, kUneven = 1.37, kWall = 0.99909;
        constexpr int N = 44, nNose = 18, nPocket = 5, ctl = 32;
        const double fs = 35000.0 * N / w.len, dtc = ctl / fs;
        const int n = (int) ((seconds + 0.06) * fs);
        Rng r (seed);
        std::vector<double> out ((size_t) std::max (1, n), 0.0);

        double area[N], fwd[N] = {}, bwd[N] = {}, k[N] = {}, nf[N], nb[N];
        double noseF[nNose] = {}, noseB[nNose] = {}, pockF[nPocket] = {}, pockB[nPocket] = {};
        struct Fold { double x1 = 0.02, v1 = 0.0, x2 = 0.0, v2 = 0.0; } fold[2];
        fold[1].x1 = 0.018;

        Drift dP, dSt, dPh, dOr, dRo, dAir;
        Key K {};
        Mouth M {};
        double pres = 0.0, rough = 0.0, air = 0.0, unequal = 1.0, flapDepth = 0.0, f0 = w.f0, level = 0.0, tight = 1.0;
        int tightAt = 30;
        double flapPh = 0.0, flapNoise = 0.0, pulses = 0.0, cycle = 1.0, shim = 1.0, lastGap = 0.0;
        double folLP = 0.0, lipLP = 0.0, noseLP = 0.0, nLP = 0.0, nLP2 = 0.0, hissLP = 0.0, ch1 = 0.0, ch2 = 0.0, chDc = 0.0, top1 = 0.0, top2 = 0.0;
        double wetE = 0.0, wetHz = 0.0, wetPh = 0.0, wetFall = 0.0;

        const double folK = clampd (4.0 * kPiOno * 9000.0 * 17.5 / w.len / fs, 0.0, 1.0);
        const double nK = clampd (2.0 * kPiOno * kNoiseHz * std::sqrt (17.5 / w.len) * (0.6 + 0.8 * w.top) / fs, 0.0, 1.0);
        const double nK2 = clampd (2.0 * kPiOno * 500.0 / fs, 0.0, 1.0);
        const double hissK = clampd (2.0 * kPiOno * 5600.0 * 17.5 / w.len / fs, 0.0, 1.0);
        const double chK = 2.0 * kPiOno * 1650.0 / w.len / fs, dcK = 2.0 * kPiOno * 22.0 / fs;
        const double topK = clampd (2.0 * kPiOno * kTopHz * (1.0 + 1.4 * w.top) * clampd (24.0 / w.len, 1.0, 1.8) / fs, 0.0, 1.0);
        const double flK = 60.0 / fs, noseIn = 0.32 * w.nasal;
        double lipK = 0.2;

        for (int i = 0; i < n; ++i)
        {
            if (i % ctl == 0)
            {
                if ((i & 8191) == 0 && cancel != nullptr && cancel->load()) return {};
                const double t = i / fs, u = t / seconds;
                evalKeys (keys, std::min (1.0, u), K, M);
                const double e1 = dP.step (r, dtc), e2 = dSt.step (r, dtc), e3 = dPh.step (r, dtc), e4 = dOr.step (r, dtc), e5 = dRo.step (r, dtc), e6 = dAir.step (r, dtc);
                rough = clampd (K.rough * kn.rough * kRough * (1.0 + 0.45 * e5), 0.0, 1.5);
                pres = std::max (0.0, K.p * (1.0 + 0.16 * e1 * (0.6 + rough)));
                if (u > 1.0) pres *= std::exp (-(t - seconds) / 0.015);
                air = clampd ((K.air + 0.12 * e6) * (0.55 + 0.9 * w.breath) * kn.breath, 0.0, 1.2);
                unequal = clampd (1.0 - w.unequal * (0.25 + 0.75 * rough) * (1.0 + 0.10 * e6), 0.42, 1.0);
                flapDepth = clampd (w.flap * rough * (1.0 + 0.4 * e5), 0.0, 0.93);
                // pushing harder raises the pitch by itself
                f0 = 1.184 * w.f0 * std::pow (2.0, (K.st + semis + e2 * (0.35 + 0.9 * rough) + 2.2 * (pres - 0.7)) / 12.0);
                level = std::pow (std::max (pres, 1.0e-4), 0.75);

                // the shape of the tube
                const double epi = M.epi / (1.0 + 0.9 * w.twang * pres), ph = M.ph * std::exp (0.16 * e3), oral = M.oral * std::exp (0.14 * e4), lip = M.lip * std::exp (0.12 * e1);
                const double close = 0.93 * clampd (M.tongue * (1.0 + 0.12 * e3), 0.0, 1.0);
                tight = 99.0;
                for (int s = 0; s < N; ++s)
                {
                    const double x = (s + 0.5) / N;
                    double a = epi;
                    if (x >= 0.09)
                    {
                        a = ph * std::pow (oral / ph, smooth ((x - 0.36) / 0.22));
                        a = epi + (a - epi) * smooth ((x - 0.09) / 0.07);
                        const double q = (x - (0.40 + 0.42 * M.tongueAt) - 0.02 * e4) / 0.085;
                        a *= 1.0 - close * std::exp (-q * q);
                        if (x > 0.86) a *= std::pow (lip / oral, smooth ((x - 0.86) / 0.1));
                    }
                    area[s] = std::max (a, 0.03);
                    if (x > 0.3 && area[s] < tight) { tight = area[s]; tightAt = s; }
                }
                for (int s = 1; s < N; ++s) k[s] = (area[s - 1] - area[s]) / (area[s - 1] + area[s]);
                lipK = clampd (0.55 * 35000.0 / std::sqrt (area[N - 1] / kPiOno) / fs, 0.02, 1.0);
            }

            // ---- the folds, in their own time, so any pitch keeps the same physics
            const double back = fwd[0] + bwd[0];
            const double dt = f0 / 132.0 * 1000.0 / fs * cycle;
            const int subs = dt > 0.045 ? 2 : 1;
            const double h = dt / subs, ps = 0.0075 * std::max (0.0, 1.55 * pres - 0.10 * back), rest = 0.028 + 0.07 * air;
            double gap = 0.0;
            for (int q = 0; q < subs; ++q)
            {
                const double a1 = rest + 1.4 * (fold[0].x1 + fold[1].x1), a2 = rest + 1.4 * (fold[0].x2 + fold[1].x2);
                gap = std::max (0.0, std::min (a1, a2));
                const double p1 = a1 > 0.0 ? ps * (1.0 - (gap / a1) * (gap / a1)) : 0.0;
                for (int z = 0; z < 2; ++z)
                {
                    const double Q = z ? unequal : 1.0;
                    Fold& g = fold[z];
                    const double f1 = 0.35 * p1 - 0.02 * g.v1 - 0.08 * Q * g.x1 - (a1 < 0.0 ? 0.24 * Q * a1 / 2.8 : 0.0) - 0.025 * Q * (g.x1 - g.x2);
                    const double f2 = -0.02 * g.v2 - 0.008 * Q * g.x2 - (a2 < 0.0 ? 0.024 * Q * a2 / 2.8 : 0.0) - 0.025 * Q * (g.x2 - g.x1);
                    g.v1 += h * f1 * Q / 0.125; g.v2 += h * f2 * Q / 0.025;
                    g.x1 += h * g.v1; g.x2 += h * g.v2;
                }
            }
            if (gap > 0.0 && lastGap <= 0.0)
            {
                cycle = clampd (1.0 + (0.012 + 0.03 * rough) * kUneven * r.gauss(), 0.7, 1.4);
                shim = std::max (0.2, 1.0 + (0.04 + 0.10 * rough) * kUneven * r.gauss());
                pulses += 1.0;
            }
            lastGap = gap;

            // ---- the false folds
            const double target = f0 * w.flapRatio;
            flapPh += (target * (1.0 + 0.35 * flapNoise) + 0.5 * target * std::sin (2.0 * kPiOno * (pulses * w.flapRatio - flapPh))) / fs;
            flapNoise = clampd (flapNoise + (r.gauss() * 30.0 - flapNoise) * flK, -1.5, 1.5);
            double fl = 0.5 - 0.5 * std::cos (2.0 * kPiOno * flapPh);
            fl *= fl;
            const double gate = 1.0 - flapDepth * (1.0 - fl);

            const double flow = 18.0 * gap * shim * gate * std::sqrt (std::max (0.0, pres - 0.12 * back));
            const double jet = flow + 6.3 * kLeak * air * std::sqrt (pres);

            // ---- noise, only where and while air moves
            const double white = r.gauss();
            nLP += (white - nLP) * nK;
            const double turb = nLP - nLP2;
            nLP2 += (nLP - nLP2) * nK2;
            const double asp = kAsp * turb * (jet * jet * 0.10 * (0.35 + air) + jet * (0.05 + 0.30 * air) + flapDepth * jet * (1.0 - gate) * kFlapNoise);

            // ---- spit: small damped bubbles
            if (wetE < 1.0e-4 && pres > 0.03 && r.uni() < w.wet * (6.0 + 34.0 * (1.0 - clampd (pres, 0.0, 1.0)) + 20.0 * rough) / fs)
            {
                const double a = r.uni(), b = r.uni();
                wetE = (0.15 + 0.85 * a * a) * (0.25 + 0.75 * pres);
                wetHz = (500.0 + 2600.0 * b * b) * 24.5 / w.len;
                wetPh = 0.0;
                wetFall = std::exp (-1.0 / (fs * (0.0015 + 0.006 * r.uni())));
            }
            double wet = 0.0;
            if (wetE >= 1.0e-4)
            {
                wetPh += wetHz / fs;
                wetHz *= 1.0 + 12.5 / fs;
                wet = wetE * std::sin (2.0 * kPiOno * wetPh) * (0.003 + 0.004 * std::abs (white));
                wetE *= wetFall;
            }

            // ---- the air column
            folLP += (bwd[0] - folLP) * folK;
            nf[0] = folLP * (0.93 - clampd (gap * kOpen + 0.05 * air, 0.0, 0.45)) + 0.5 * flow + asp;
            for (int s = 1; s < N; ++s)
            {
                const double d = k[s] * (fwd[s - 1] - bwd[s]);
                nf[s] = fwd[s - 1] + d;
                nb[s - 1] = bwd[s] + d;
            }
            const double atLips = fwd[N - 1];
            lipLP += (atLips - lipLP) * lipK;
            nb[N - 1] = -0.92 * lipLP;

            {   // the nose joins at the soft palate
                const double d = nf[19], b = noseB[0];
                nf[19] = d * (1.0 - noseIn) + b * noseIn;
                noseLP += (noseF[nNose - 1] - noseLP) * 0.35;
                for (int s = nNose - 1; s > 0; --s) noseF[s] = noseF[s - 1] * 0.985;
                noseF[0] = d * noseIn + b * (1.0 - noseIn) * 0.6;
                for (int s = 0; s < nNose - 1; ++s) noseB[s] = noseB[s + 1] * 0.985;
                noseB[nNose - 1] = -0.8 * noseLP;
            }
            {   // the pockets beside the larynx
                const double d = nf[4], b = pockB[0], e = pockF[nPocket - 1] * 0.93;
                nf[4] = d * 0.88 + b * 0.12;
                for (int s = nPocket - 1; s > 0; --s) pockF[s] = pockF[s - 1];
                pockF[0] = d * 0.12 + b * 0.8;
                for (int s = 0; s < nPocket - 1; ++s) pockB[s] = pockB[s + 1];
                pockB[nPocket - 1] = e;
            }
            hissLP += (white - hissLP) * hissK;
            nf[std::min (N - 1, tightAt + 2)] += (white - hissLP) * clampd (0.35 * jet / std::max (0.15, tight) - 0.25, 0.0, 3.0) * kHiss * (1.0 + w.breath);
            nf[30] += wet;
            for (int s = 0; s < N; ++s) { fwd[s] = nf[s] * kWall; bwd[s] = nb[s] * kWall; }

            // ---- what leaves the mouth, the nose and the chest
            double y = atLips - 0.97 * lipLP + (noseF[nNose - 1] - noseLP) * w.nasal * 0.9;
            ch1 += chK * (flow - ch1); ch2 += chK * (ch1 - ch2);
            y += (ch2 - chDc) * w.chest * kn.chest * kChest;
            chDc += (ch2 - chDc) * dcK;
            if (! std::isfinite (y))   // (never seen; a broken sample must not stay)
            {
                y = 0.0; folLP = lipLP = noseLP = ch1 = ch2 = chDc = top1 = top2 = 0.0;
                for (int s = 0; s < N; ++s) fwd[s] = bwd[s] = 0.0;
                for (int s = 0; s < nNose; ++s) noseF[s] = noseB[s] = 0.0;
                for (int s = 0; s < nPocket; ++s) pockF[s] = pockB[s] = 0.0;
                fold[0] = Fold(); fold[1] = Fold();
            }
            top1 += topK * (y - top1); top2 += topK * (top1 - top2);
            out[(size_t) i] = top2 * level;
        }
        return resample (out, fs / sr);
    }
}
