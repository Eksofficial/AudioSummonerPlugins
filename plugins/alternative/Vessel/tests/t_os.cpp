// The oversampler on its own: with no shaping it passes the band flat and without alias; the decimator rejects what is above Nyquist.
//   g++ -std=c++17 -O2 -I plugins/alternative/Vessel/Source plugins/alternative/Vessel/tests/t_os.cpp -o t_os
#include "VesselOversample.h"
#include <cstdio>
#include <vector>
using namespace vsl;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)
static double amp (const std::vector<double>& v, double f, double sr, int a, int b)
{ double c = 0, s = 0; for (int i = a; i < b; ++i) { const double ph = 2 * M_PI * f * i / sr; c += v[(size_t) i] * std::cos (ph); s += v[(size_t) i] * std::sin (ph); } return 2.0 * std::sqrt (c * c + s * s) / (b - a); }
template <int K> static void passband()
{
    for (double f : { 100.0, 1000.0, 5000.0, 10000.0, 15000.0, 19000.0 })
    {
        Oversampler<K> os; const double sr = 48000; const int n = 48000; std::vector<double> y ((size_t) n);
        for (int i = 0; i < n; ++i) y[(size_t) i] = os.process (0.5 * std::sin (2 * M_PI * f * i / sr), [] (double v) { return v; });
        const double g = 20 * std::log10 (amp (y, f, sr, 4800, n) / 0.5);
        CHECK (std::abs (g) < 0.01, "%dx: %.0f Hz gain %+.4f dB", K, f, g);
    }
    // alias test: a 20 kHz-ish tone through a squaring nonlinearity lands its square at 2f (40 kHz): above Nyquist, it must not fold back
    for (double f : { 14000.0, 17000.0 })
    {
        Oversampler<K> os; const double sr = 48000; const int n = 48000; std::vector<double> y ((size_t) n);
        for (int i = 0; i < n; ++i) y[(size_t) i] = os.process (0.5 * std::sin (2 * M_PI * f * i / sr), [] (double v) { return v * v; });
        const double fold = 48000.0 - 2 * f, level = 20 * std::log10 (amp (y, fold, sr, 4800, n) / 0.125 + 1e-12);   // 2f folded to 48000 - 2f
        CHECK (level < -70.0, "%dx: square of %.0f Hz folded to %.0f Hz at %.1f dB", K, f, fold, level);
        std::printf ("  %dx: %.0f Hz squared, alias at %.0f Hz: %.1f dB\n", K, f, fold, level);
    }
}
int main()
{
    std::printf ("2x\n"); passband<2>(); std::printf ("4x\n"); passband<4>();
    // group delay at low frequency (samples at the base rate), for the notes
    { Oversampler<2> os; double d = 0, y = 0; for (int i = 0; i < 400; ++i) { y = os.process (i == 0 ? 1.0 : 0.0, [] (double v) { return v; }); d += y * i; } std::printf ("2x impulse centroid %.2f samples\n", d); }
    std::printf (fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails ? 1 : 0;
}
