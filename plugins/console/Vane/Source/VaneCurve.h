#pragma once

// The shape of Vane's filter, for the window: how loud each pitch comes out of sk::Meridian at a cutoff (Drive left out: it is distortion, not a shape).
// The same filter maths as SkMeridian.h worked out at one frequency, so the curve can be drawn again every frame without running the filter.
// tests/t_curve.cpp measures the filter itself and holds this to it.

#include "SkMeridian.h"
#include <algorithm>
#include <cmath>
#include <complex>

namespace vne
{
    // gain (linear) at f Hz of a filter of this Filter kind and Mode, at this cutoff (Hz), Reso 0..1 and Phase 0..1
    inline double filterGain (int kind, int mode, double cutHz, double reso, double phase, double f, double sr)
    {
        using C = std::complex<double>;
        const double pi = 3.14159265358979323846;
        const double fc = std::clamp (cutHz, 20.0, sr * 0.45);
        const double w = 2.0 * pi * std::clamp (f, 1.0, sr * 0.499) / sr;
        const C z1 = std::polar (1.0, -w);                                  // one sample late
        const double set = kind == sk::Meridian::comb ? sr / std::max (3.0, sr / fc - 1.0) : fc;     // what the comb is set to (VaneDsp::tuned)
        const double g = std::tan (pi * set / sr);
        const C s (0.0, std::tan (w * 0.5) / g);                            // the trapezoidal filters: s over the cutoff
        C h (1.0, 0.0);
        if (kind == sk::Meridian::ota)
        {
            const double k = 1.0 / (0.7 + reso * 7.3);
            const C den = s * s + k * s + 1.0;
            h = (mode == 0 ? C (1.0) : mode == 1 ? s * s : mode == 2 ? k * s : s * s + 1.0) / den;
        }
        else if (kind == sk::Meridian::ladder)
        {
            const C P = 1.0 / (1.0 + s), Q = 1.0 - P;                       // one stage, and what it takes away
            const C u = 1.0 / (1.0 + std::min (3.9, reso * 4.0) * P * P * P * P);
            const C lp = u * P * P * P * P, hp = u * Q * Q * Q * Q;
            h = mode == 0 ? lp : mode == 1 ? hp : mode == 2 ? 6.0 * u * P * P * Q * Q : lp + hp;
        }
        else if (kind == sk::Meridian::comb)
        {
            const C zd = std::polar (1.0, -w * std::clamp (sr / fc, 3.0, sr * 0.0275));
            const double fbk = reso * 0.97;
            if (mode == 3) h = 0.7 * (1.0 - (0.5 + 0.5 * reso) * zd);
            else
            {
                C damped (1.0, 0.0);
                if (mode == 2) { const double d = sk::lpCoef (std::max (300.0, set * 2.0), sr); damped = (1.0 - d) / (1.0 - d * z1); }
                h = (1.0 / (1.0 - (mode == 1 ? -fbk : fbk) * zd * damped)) / (1.0 + fbk * 0.6);
            }
        }
        else
        {
            static const double F[5][3] = { { 650, 1080, 2650 }, { 400, 1700, 2600 }, { 290, 1870, 2800 }, { 400, 800, 2600 }, { 350, 600, 2700 } };
            static const double bank[4] = { 0.85, 1.0, 1.15, 1.3 }, gains[3] = { 1.0, 0.6, 0.35 };
            const double pos = std::clamp (sk::Meridian::normOf (cutHz), 0.0, 1.0) * 4.0; const int i0 = std::clamp ((int) pos, 0, 3); const double fr = pos - i0;
            const double q = 3.0 + reso * 16.0;
            C sum (0.0, 0.0);
            for (int i = 0; i < 3; ++i)
            {
                const double hz = std::min (sr * 0.45, (F[i0][i] + (F[i0 + 1][i] - F[i0][i]) * fr) * bank[std::clamp (mode, 0, 3)]);
                const C si (0.0, std::tan (w * 0.5) / std::tan (pi * hz / sr));
                sum += gains[i] * (si / q) / (si * si + si / q + 1.0);
            }
            h = sum * 1.8;
        }
        if (phase > 0.01)                                                   // Phase: four all-pass stages at the cutoff mixed back in
        {
            const double a = (g - 1.0) / (g + 1.0);
            const C ap = (a + z1) / (1.0 + a * z1);
            h *= (1.0 - 0.5 * phase) + 0.5 * phase * ap * ap * ap * ap;
        }
        return std::abs (h);
    }
}
