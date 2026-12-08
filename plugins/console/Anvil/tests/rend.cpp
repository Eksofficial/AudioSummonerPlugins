// renders every preset (the first N) on a synthetic drum loop to a file, for comparing two versions of the engine bit for bit
#include "AnvilDsp.h"
#include <cstdio>
#include <cstdlib>
static void loop (std::vector<double>& x, double sr)
{
    x.assign ((size_t) (3.0 * sr), 0.0); unsigned s = 7;
    for (int h = 0; h < 12; ++h)
    {
        const size_t t0 = (size_t) (h * 0.25 * sr); const bool kick = h % 2 == 0;
        for (size_t i = 0; i < (size_t) (0.4 * sr) && t0 + i < x.size(); ++i)
        {
            const double t = i / sr; s = s * 1664525u + 1013904223u; const double nz = ((s >> 9) / 4194304.0 - 1.0);
            x[t0 + i] += kick ? 0.8 * std::sin (6.2831853 * 55.0 * t) * std::exp (-t * 9.0) : (0.5 * nz * std::exp (-t * 25.0) + 0.2 * std::sin (6.2831853 * 190.0 * t) * std::exp (-t * 14.0));
        }
    }
}
int main (int argc, char** argv)
{
    const int N = argc > 1 ? std::atoi (argv[1]) : 1000; const double sr = 48000.0;
    std::vector<double> x; loop (x, sr);
    FILE* f = std::fopen (argc > 2 ? argv[2] : "out.f64", "wb");
    const auto& pr = anv::presets();
    for (int p = 0; p < (int) pr.size() && p < N; ++p)
    {
        float v[anv::kNumParams]; for (int i = 0; i < anv::kNumParams; ++i) v[i] = anv::kParams[i].def;
        for (auto& kv : pr[(size_t) p].values) v[kv.first] = kv.second;
        anv::Dsp d; d.prepare (sr); d.setParams (v);
        double o[8], in[2];
        for (size_t i = 0; i < x.size(); ++i) { in[0] = x[i]; in[1] = 0.8 * x[i]; d.processMulti (in, 2, o); std::fwrite (o, 8, 2, f); }
    }
    std::fclose (f); std::printf ("%d presets\n", (int) pr.size()); return 0;
}
