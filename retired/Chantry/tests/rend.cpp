// renders every preset (the first N) on a synthetic sound to a file, for comparing two versions of the engine bit for bit
#include "ChantryDsp.h"
#include <cstdio>
#include <cstdlib>
int main (int argc, char** argv)
{
    const int N = argc > 1 ? std::atoi (argv[1]) : 1000; const double sr = 48000.0;
    std::vector<double> x ((size_t) (1.5 * sr)); unsigned s = 5;
    for (size_t i = 0; i < x.size(); ++i) { s = s * 1664525u + 1013904223u; const double t = i / sr, e = std::exp (-std::fmod (t, 0.4) * 10.0); x[i] = 0.5 * e * std::sin (6.2831853 * 180.0 * t) + 0.3 * e * ((s >> 9) / 4194304.0 - 1.0) + 0.1 * std::sin (6.2831853 * 440.0 * t); }
    FILE* f = std::fopen (argc > 2 ? argv[2] : "out.f64", "wb");
    const auto& pr = chn::presets();
    for (int p = 0; p < (int) pr.size() && p < N; ++p)
    {
        float v[chn::kNumParams]; for (int i = 0; i < chn::kNumParams; ++i) v[i] = chn::kParams[i].def;
        for (auto& kv : pr[(size_t) p].values) v[kv.first] = kv.second;
        chn::Dsp d; d.prepare (sr); d.setParams (v);
        double o[8], in[2];
        for (size_t i = 0; i < x.size(); ++i) { in[0] = x[i]; in[1] = 0.7 * x[i]; d.processMulti (in, 2, o); std::fwrite (o, 8, 2, f); }
    }
    std::fclose (f); std::printf ("%d presets\n", (int) pr.size()); return 0;
}
