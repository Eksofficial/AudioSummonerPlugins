// Reference renders: fixed signals through fixed settings at three sample rates, written as raw float32 (left channel) plus a summary
// (rms, peak, a hash of both channels). Used to see that a change does not alter the sound unless it is meant to.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Vessel/Source plugins/alternative/Vessel/tests/t_render.cpp -o t_render
//   t_render --summary out.txt [--out DIR]       then:  python3 tools/vessel-verify/compare_render.py <golden> <new>
// Everything here is synthetic: it shows that the sound did or did not change, not that it is right.
#include "VesselDsp.h"
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
using namespace vsl;

namespace
{
    struct Pink
    {
        sk::Rng r; double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
        Pink() { r.seed (3); }
        double next()
        {
            const double w = r.bip();
            b0 = .99886 * b0 + w * .0555179; b1 = .99332 * b1 + w * .0750759; b2 = .969 * b2 + w * .153852;
            b3 = .8665 * b3 + w * .3104856; b4 = .55 * b4 + w * .5329522; b5 = -.7616 * b5 - w * .016898;
            const double y = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * .5362) * .11; b6 = w * .115926; return y;
        }
    };

    using Gen = std::function<double (int, double)>;   // sample index, rate
    struct Signal { const char* name; Gen make (); };

    std::vector<std::pair<std::string, std::function<std::vector<double> (int, double)>>> signals()
    {
        using V = std::vector<double>;
        auto fill = [] (int n, const std::function<double (int)>& f) { V v ((size_t) n); for (int i = 0; i < n; ++i) v[(size_t) i] = f (i); return v; };
        return {
            { "pink",    [=] (int n, double) { Pink p; return fill (n, [&] (int) { return 0.3 * p.next(); }); } },
            { "sines",   [=] (int n, double sr) { return fill (n, [&] (int i) { return 0.5 * std::sin (2 * M_PI * 100.0 * i / sr) + 0.05 * std::sin (2 * M_PI * 5000.0 * i / sr); }); } },
            { "bursts",  [=] (int n, double sr) { Pink p; return fill (n, [&] (int i) { const int per = (int) (0.3 * sr); return 1.2 * p.next() * std::exp (-((i % per) / sr) / 0.03); }); } },
            { "sweep",   [=] (int n, double sr) { const double T = n / sr, k = std::log (1000.0); return fill (n, [&] (int i) { const double t = i / sr; return 0.5 * std::sin (2 * M_PI * 20.0 * T / k * (std::exp (t / T * k) - 1.0)); }); } },
            { "impulses",[=] (int n, double sr) { return fill (n, [&] (int i) { return i % (int) (0.1 * sr) == 7 ? 1.0 : 0.0; }); } },
            { "dcstep",  [=] (int n, double sr) { return fill (n, [&] (int i) { return i < (int) (0.3 * sr) ? 0.0 : 0.5; }); } },
            { "silence", [=] (int n, double) { return V ((size_t) n, 0.0); } },
            { "square",  [=] (int n, double sr) { return fill (n, [&] (int i) { return std::fmod (i * 100.0 / sr, 1.0) < 0.5 ? 0.9 : -0.9; }); } },
        };
    }

    std::vector<std::pair<std::string, std::vector<std::pair<int, float>>>> settings()
    {
        return {
            { "default",   {} },   // the factory state (Tame/Emphasize -40 %)
            { "tame",      { { pAmount, -100 }, { pFocus, 100 }, { pSpeed, 100 }, { pRange, 18 } } },
            { "emphasize", { { pAmount, 100 }, { pFocus, 60 }, { pSpeed, 80 }, { pRange, 12 } } },
            { "squash",    { { pAmount, 0 }, { pSquash, 100 }, { pDynThresh, -24 } } },
            { "splash",    { { pAmount, 0 }, { pSplash, 100 } } },
            { "pool",      { { pAmount, 0 }, { pPool, -100 } } },
            { "hush",      { { pAmount, 0 }, { pHush, 100 } } },
            { "loudness",  { { pAmount, 0 }, { pLoudness, 100 } } },
            { "heat0",     { { pAmount, 0 }, { pHeat, 100 }, { pHeatStyle, 0 } } },
            { "heat1",     { { pAmount, 0 }, { pHeat, 100 }, { pHeatStyle, 1 }, { pSizzle, 60 } } },
            { "heat2",     { { pAmount, 0 }, { pHeat, 100 }, { pHeatStyle, 2 } } },
            { "storm64",   { { pAmount, 10 }, { pStorm, 100 }, { pBands, 1 }, { pLiquid, 3 } } },
        };
    }

    uint64_t fnv (uint64_t h, const void* p, size_t n) { const unsigned char* c = (const unsigned char*) p; for (size_t i = 0; i < n; ++i) { h ^= c[i]; h *= 1099511628211ull; } return h; }
}

int main (int argc, char** argv)
{
    std::string outDir, sumFile;
    for (int a = 1; a < argc; ++a) { if (! strcmp (argv[a], "--out") && a + 1 < argc) outDir = argv[++a]; else if (! strcmp (argv[a], "--summary") && a + 1 < argc) sumFile = argv[++a]; }
    FILE* sum = sumFile.empty() ? stdout : fopen (sumFile.c_str(), "w");
    if (! sum) { fprintf (stderr, "cannot write %s\n", sumFile.c_str()); return 2; }
    fprintf (sum, "# name  latency  rms_dB  peak_dB  hash(L+R float32)\n");
    int count = 0;
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        const int n = (int) (1.5 * rate);
        for (auto& sg : signals())
        {
            const std::vector<double> x = sg.second (n, rate);
            for (auto& st : settings())
            {
                float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def;
                if (st.first != "default") p[pAmount] = 0;
                for (auto& kv : st.second) p[kv.first] = kv.second;
                Dsp d; d.prepare (rate); d.setParams (p);
                std::vector<float> L ((size_t) n), R ((size_t) n); double o[sk::MaxOut], s2 = 0, pk = 0;
                for (int i = 0; i < n; ++i)
                {
                    d.process (x[(size_t) i], 0.8 * x[(size_t) i], o);
                    L[(size_t) i] = (float) o[0]; R[(size_t) i] = (float) o[1];
                    s2 += o[0] * o[0]; pk = std::max (pk, std::max (std::abs (o[0]), std::abs (o[1])));
                }
                uint64_t h = 1469598103934665603ull; h = fnv (h, L.data(), L.size() * 4); h = fnv (h, R.data(), R.size() * 4);
                char name[160]; snprintf (name, sizeof name, "%s__%s__%d", sg.first.c_str(), st.first.c_str(), (int) rate);
                fprintf (sum, "%s %d %.3f %.3f %016llx\n", name, d.getLatencySamples(), 10 * std::log10 (s2 / n + 1e-20), 20 * std::log10 (pk + 1e-10), (unsigned long long) h);
                if (! outDir.empty())
                {
                    const std::string f = outDir + "/" + name + ".f32"; FILE* fp = fopen (f.c_str(), "wb");
                    if (! fp) { fprintf (stderr, "cannot write %s\n", f.c_str()); return 2; }
                    fwrite (L.data(), 4, L.size(), fp); fclose (fp);
                }
                ++count;
            }
        }
    }
    if (sum != stdout) fclose (sum);
    fprintf (stderr, "%d renders\n", count);
    return 0;
}
