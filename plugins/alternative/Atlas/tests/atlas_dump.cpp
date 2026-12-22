// Renders every scene of the plug-in to raw float files (for before / after comparisons: tests/atlas_cmp.py). Synthetic noise in, nothing heard.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Atlas/Source plugins/alternative/Atlas/tests/atlas_dump.cpp -o atlas_dump
// ./atlas_dump outdir [mode 0 stereo | 1 binaural | 2 5.1 | 3 7.1] [seconds=4] [sr=48000] [first=0] [count=9999]
#include "AtlasDsp.h"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
using namespace atl;
int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    const int mode = argc > 2 ? std::atoi (argv[2]) : 0;
    const double secs = argc > 3 ? std::atof (argv[3]) : 4.0, sr = argc > 4 ? std::atof (argv[4]) : 48000.0;
    const size_t first = argc > 5 ? (size_t) std::atoi (argv[5]) : 0, count = argc > 6 ? (size_t) std::atoi (argv[6]) : 9999;
    const bool anim = std::getenv ("ATL_ANIM") != nullptr;   // ATL_ANIM=1: automate the doors and the sources
    const auto& P = presets();
    for (size_t k = first; k < P.size() && k < first + count; ++k)
    {
        std::vector<float> p ((size_t) numParams());
        for (int i = 0; i < numParams(); ++i) p[(size_t) i] = params()[i].def;
        for (auto& kv : P[k].values) p[(size_t) kv.first] = kv.second;
        const std::vector<float> base = p;
        Dsp d; d.prepare (sr); d.setOutput ((sk::OutMode) mode, 0.0); d.setParams (p.data());
        std::mt19937 rng (11 + (unsigned) k); std::uniform_real_distribution<double> u (-1, 1);
        const long long n = (long long) (secs * sr);
        std::vector<float> o; o.reserve ((size_t) n * 8);
        double in[8], out[8];
        const int frames = std::getenv ("ATL_FRAMES") ? std::min (256, std::atoi (std::getenv ("ATL_FRAMES"))) : 0; int fn = 0;
        std::vector<double> fi (8 * 256), fo (8 * 256);
        for (long long i = 0; i < n; ++i)
        {
            if (i % 256 == 0)
            {
                if (anim)   // doors swing and every source drifts a little, as with automation
                {
                    const double t = (double) i / sr;
                    for (int q = 0; q < kPortals; ++q) p[(size_t) pPortal (q, qfOpen)] = (float) (50.0 + 50.0 * std::sin (t * (1.0 + 0.3 * q)));
                    for (int sI = 0; sI < kSources; ++sI) { p[(size_t) pSource (sI, sfX)] = base[(size_t) pSource (sI, sfX)] + (float) (0.8 * std::sin (t * (0.7 + 0.1 * sI))); p[(size_t) pSource (sI, sfY)] = base[(size_t) pSource (sI, sfY)] + (float) (0.6 * std::cos (t * (0.9 + 0.1 * sI))); }
                }
                d.setParams (p.data());
            }
            const double env = std::fmod ((double) i / sr, 1.0) < 0.5 ? 1.0 : 0.15;
            for (int c = 0; c < 8; ++c) in[c] = 0.2 * env * u (rng);
            if (! frames) { d.processMulti (in, 8, out); for (int c = 0; c < 8; ++c) o.push_back ((float) out[c]); continue; }
            for (int c = 0; c < 8; ++c) fi[(size_t) (8 * fn + c)] = in[c];   // ATL_FRAMES=n: the same through processFrames, in runs of up to n (cut at every setParams)
            if (++fn == frames || (i + 1) % 256 == 0 || i + 1 == n) { d.processFrames (fi.data(), 8, fo.data(), fn); for (int c = 0; c < 8 * fn; ++c) o.push_back ((float) fo[(size_t) c]); fn = 0; }
        }
        char name[512]; std::snprintf (name, sizeof name, "%s/%03zu.f32", dir.c_str(), k);
        FILE* f = std::fopen (name, "wb"); if (f) { std::fwrite (o.data(), 4, o.size(), f); std::fclose (f); }
    }
    std::printf ("%zu scenes\n", P.size());
    return 0;
}
