#pragma once

// Meridian: one channel of Conflagration's Filter (after Modbap's Meridian), as plain C++ for the plugins that need a filter per channel (Vane).
// Four kinds (OTA, Ladder, Comb, Formant) and four modes (LP, HP, BP, Notch), Drive and a Phase shift. The algorithms are the ones in
// ConflagrationModules.h; Conflagration keeps its own copy (stereo, with its Ping and LPG) so it does not change.
//   OTA     a 12 dB state-variable filter: LP, HP, BP, Notch
//   Ladder  a 24 dB zero-delay ladder: LP, HP, BP, Notch (from the four stages)
//   Comb    a delay tuned to the cutoff: LP = positive feedback (every harmonic), HP = negative feedback (odd harmonics),
//           BP = a damped ringing resonator, Notch = feed-forward (notches at the harmonics)
//   Formant three vowel resonances: the cutoff sweeps A E I O U; Reso is how sharp; Mode picks the voice (Bass, Tenor, Alto, Soprano)

#include "SkDsp.h"
#include <algorithm>
#include <cmath>

namespace sk
{
    class Meridian
    {
    public:
        enum Kind { ota = 0, ladder, comb, formant };
        enum Mode { lp = 0, hp, bp, notch };

        // the cutoff of a 0..1 dial: 80 Hz to 20 kHz
        static double hzOf (double norm) { return 80.0 * std::pow (250.0, norm); }
        static double normOf (double hz) { return std::log (std::max (1.0, hz) / 80.0) / std::log (250.0); }

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            const int n = (int) (0.0275 * sr) + 8;
            ringFb.init (n); ringFf.init (n);
            reset();
        }
        void reset()
        {
            ic1 = ic2 = 0.0; for (auto& v : ls) v = 0.0; for (auto& b : fm) { b[0] = b[1] = 0.0; } for (auto& v : apz) v = 0.0; cdamp = 0.0;
            ringFb.clear(); ringFf.clear();
        }

        // call every few samples: the cutoff in Hz, its 0..1 position (the formant uses it), Reso 0..1, Drive 0..1, Phase 0..1
        void set (double cutHz, double cutNorm, double reso_, int kind_, int mode_, double drive_, double phase_)
        {
            fc = std::clamp (cutHz, 20.0, sr * 0.45); norm = std::clamp (cutNorm, 0.0, 1.0); reso = reso_; kind = kind_; mode = mode_; drive = drive_; phase = phase_;
            g = std::tan (pi * fc / sr);
            const double q = 0.7 + reso * 7.3; kSvf = 1.0 / q;
            a1 = 1.0 / (1.0 + g * (g + kSvf)); a2 = g * a1; a3 = g * a2;
            G = g / (1.0 + g); kLad = std::min (3.9, reso * 4.0);
            apK = (g - 1.0) / (g + 1.0);
            combDelay = std::clamp (sr / fc, 3.0, (double) ringFb.size - 6.0);
            dg = 1.0 + drive * 8.0; dcomp = 0.5 / std::tanh (0.5 * dg);
        }

        inline double process (double x)
        {
            if (drive > 0.01) x = std::tanh (x * dg) * dcomp;
            double y;
            switch (kind)
            {
                case ota:    y = doOta (x); break;
                case ladder: y = doLadder (x); break;
                case comb:   y = doComb (x); break;
                default:     y = doFormant (x); break;
            }
            if (phase > 0.01)                                    // Phase: four all-pass stages at the cutoff mixed back in (notches that sweep with it)
            {
                double ap = y;
                for (int s = 0; s < 4; ++s) { const double v = ap - apK * apz[s]; const double o = apK * v + apz[s]; apz[s] = v; ap = o; }
                y = y * (1.0 - 0.5 * phase) + ap * (0.5 * phase);
            }
            return y;
        }

    private:
        static constexpr double pi = 3.14159265358979323846;
        double doOta (double x)
        {
            const double v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0 * v1 - ic1; ic2 = 2.0 * v2 - ic2;
            const double lpv = v2, bpv = v1 * kSvf, hpv = x - kSvf * v1 - v2;
            return mode == 0 ? lpv : mode == 1 ? hpv : mode == 2 ? bpv : lpv + hpv;
        }
        double doLadder (double x)
        {
            // a zero-delay-feedback ladder: four one-pole stages y = G * in + (1 - G) * s, with the loop solved for the sample
            const double G2 = G * G, G4 = G2 * G2, om = 1.0 - G;
            const double sg = G * G2 * om * ls[0] + G2 * om * ls[1] + G * om * ls[2] + om * ls[3];
            const double y4lin = (G4 * x + sg) / (1.0 + kLad * G4);
            const double u = std::tanh (x - kLad * y4lin);
            double in_ = u, y[4];
            for (int s = 0; s < 4; ++s) { const double v = (in_ - ls[s]) * G; y[s] = v + ls[s]; ls[s] = y[s] + v; in_ = y[s]; }
            const double lpv = y[3], hpv = u - 4.0 * y[0] + 6.0 * y[1] - 4.0 * y[2] + y[3], bpv = 4.0 * (y[1] - 2.0 * y[2] + y[3]) * 1.5;
            return mode == 0 ? lpv : mode == 1 ? hpv : mode == 2 ? bpv : lpv + hpv;
        }
        double doComb (double x)
        {
            const double fbk = reso * 0.97;
            double y;
            if (mode == 3) { y = x - (0.5 + 0.5 * reso) * ringFf.read (combDelay); ringFf.push (x); return y * 0.7; }   // feed-forward: notches at the harmonics
            double d = ringFb.read (combDelay);
            if (mode == 2) { const double damp = sk::lpCoef (std::max (300.0, fc * 2.0), sr); cdamp = damp * cdamp + (1.0 - damp) * d; d = cdamp; }
            y = x + (mode == 1 ? -fbk : fbk) * d;
            if (! std::isfinite (y)) y = 0.0;
            ringFb.push (std::clamp (y, -8.0, 8.0));
            return y / (1.0 + fbk * 0.6);
        }
        double doFormant (double x)
        {
            // the vowels A E I O U (a tenor's three formants), moved up or down for the voice
            static const double F[5][3] = { { 650, 1080, 2650 }, { 400, 1700, 2600 }, { 290, 1870, 2800 }, { 400, 800, 2600 }, { 350, 600, 2700 } };
            static const double bank[4] = { 0.85, 1.0, 1.15, 1.3 };
            const double pos = norm * 4.0; const int i0 = std::clamp ((int) pos, 0, 3); const double fr = pos - i0;
            const double q = 3.0 + reso * 16.0, gains[3] = { 1.0, 0.6, 0.35 };
            double sum = 0.0;
            for (int f = 0; f < 3; ++f)
            {
                const double hz = std::min (sr * 0.45, (F[i0][f] + (F[i0 + 1][f] - F[i0][f]) * fr) * bank[std::clamp (mode, 0, 3)]);
                const double gg = std::tan (pi * hz / sr), kk = 1.0 / q, aa1 = 1.0 / (1.0 + gg * (gg + kk)), aa2 = gg * aa1, aa3 = gg * aa2;
                const double v3 = x - fm[f][1], v1 = aa1 * fm[f][0] + aa2 * v3, v2 = fm[f][1] + aa2 * fm[f][0] + aa3 * v3;
                fm[f][0] = 2.0 * v1 - fm[f][0]; fm[f][1] = 2.0 * v2 - fm[f][1];
                sum += v1 * kk * gains[f];
            }
            return sum * 1.8;
        }
        double sr = 48000.0, g = 0.1, a1 = 1.0, a2 = 0.0, a3 = 0.0, kSvf = 1.0, G = 0.1, kLad = 0.0, apK = 0.0, fc = 1000.0, norm = 0.5, combDelay = 48.0;
        double reso = 0.3, drive = 0.0, phase = 0.0, dg = 1.0, dcomp = 1.0;
        int kind = 0, mode = 0;
        double ic1 = 0.0, ic2 = 0.0, ls[4] {}, fm[3][2] {}, apz[4] {}, cdamp = 0.0;
        sk::Ring ringFb, ringFf;
    };
}
