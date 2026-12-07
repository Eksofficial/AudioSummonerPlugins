// renders every preset (the first N) on a synthetic sound to a file, for comparing two versions of the engine bit for bit
#include "FrayDsp.h"
#include <cstdio>
#include <cstdlib>
int main (int argc, char** argv)
{
    const int N = argc > 1 ? std::atoi (argv[1]) : 1000; const double sr = 48000.0;
    std::vector<double> x ((size_t) (2.0 * sr)); unsigned s = 5;
    for (size_t i = 0; i < x.size(); ++i) { s = s * 1664525u + 1013904223u; const double t = i / sr; x[i] = 0.4 * std::sin (6.2831853 * 220.0 * t) * (0.6 + 0.4 * std::sin (6.2831853 * 2.0 * t)) + 0.1 * ((s >> 9) / 4194304.0 - 1.0); }
    FILE* f = std::fopen (argc > 2 ? argv[2] : "out.f64", "wb");
    const auto& pr = fry::presets();
    for (int p = 0; p < (int) pr.size() && p < N; ++p)
    {
        float v[fry::kNumParams]; for (int i = 0; i < fry::kNumParams; ++i) v[i] = fry::kParams[i].def;
        for (auto& kv : pr[(size_t) p].values) v[kv.first] = kv.second;
        fry::Dsp d; d.prepare (sr); d.setParams (v);
        double o[8], in[2];
        for (size_t i = 0; i < x.size(); ++i) { in[0] = x[i]; in[1] = 0.7 * x[i]; d.processMulti (in, 2, o); std::fwrite (o, 8, 2, f); }
    }
    std::fclose (f); std::printf ("%d presets\n", (int) pr.size()); return 0;
}
