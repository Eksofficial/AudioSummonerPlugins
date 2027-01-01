// Vane filter-shape test: the curve the window draws (VaneCurve.h) against the filter itself (SkMeridian.h), measured with a click.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Vane/Source plugins/console/Vane/tests/t_curve.cpp
#include "VaneCurve.h"
#include <cstdio>
#include <vector>
static int fails = 0;
static const double SR = 48000.0, PI = 3.14159265358979323846;

int main()
{
    static const char* const kind[4] = { "OTA", "Ladder", "Comb", "Formant" };
    static const char* const mode[4] = { "LP", "HP", "BP", "Notch" };
    const int N = 1 << 16;
    for (int k = 0; k < 4; ++k)
        for (int m = 0; m < 4; ++m)
        {
            double worst = 0.0;
            for (double cut : { 240.0, 1200.0, 4800.0 })
                for (double reso : { 0.0, 0.3, 0.8 })
                    for (double phase : { 0.0, 0.7 })
                    {
                        sk::Meridian flt; flt.prepare (SR);
                        const double tuned = k == sk::Meridian::comb ? SR / (SR / cut - 1.0) : cut;      // as VaneDsp::tuned
                        flt.set (tuned, sk::Meridian::normOf (cut), reso, k, m, 0.0, phase);
                        std::vector<double> y ((size_t) N);
                        for (int n = 0; n < N; ++n) y[(size_t) n] = flt.process (n == 0 ? 1.0e-5 : 0.0) * 1.0e5;
                        for (double f = 40.0; f < 18000.0; f *= 1.31)
                        {
                            std::complex<double> s = 0.0, rot = std::polar (1.0, -2.0 * PI * f / SR), z = 1.0;
                            for (int n = 0; n < N; ++n) { s += y[(size_t) n] * z; z *= rot; }
                            const double a = std::abs (s), b = vne::filterGain (k, m, cut, reso, phase, f, SR);
                            if (a < 0.02 && b < 0.02) continue;                                              // far below the window's floor
                            worst = std::max (worst, std::abs (20.0 * std::log10 (std::max (a, 1.0e-6) / std::max (b, 1.0e-6))));
                        }
                    }
            const bool ok = worst < 1.0;
            std::printf ("%s %s %s: curve within %.2f dB of the filter\n", ok ? "ok  " : "FAIL", kind[k], mode[m], worst);
            if (! ok) ++fails;
        }
    std::printf ("%d failed\n", fails);
    return fails == 0 ? 0 : 1;
}
