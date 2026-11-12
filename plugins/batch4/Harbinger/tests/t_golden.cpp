// Harbinger golden test: renders every Character (stereo and 7.1, three setups each, plus the live engine) and hashes the output.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch4/Harbinger/Source plugins/batch4/Harbinger/tests/t_golden.cpp -o golden
//   ./golden write FILE            (run on the code before a change; writes with the 1.5 Characters)
//   ./golden check FILE legacy     (after: every Character, every hash must be bit-identical with the build shapes switched off)
//   ./golden check FILE            (after: with the build shapes on, Cinematic must still be bit-identical; the others are meant to differ)
// Uses only parameters that exist in 1.5 and the defaults of everything else, so it must pass for ever.
#include "HarbingerDsp.h"
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
using namespace hrb;
static const double SR = 48000.0;
static std::vector<float> defaults() { std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
static unsigned long long fnv (unsigned long long h, const void* d, size_t n) { auto* b = (const unsigned char*) d; for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; } return h; }

int main (int argc, char** argv)
{
    if (argc < 3) return 2;
    const bool wr = std::strcmp (argv[1], "write") == 0;
    const bool legacy = wr || (argc > 3 && std::strcmp (argv[3], "legacy") == 0);
    gLegacyShapes = legacy;
    std::map<std::string, unsigned long long> now, was;
    for (int c = 0; c < 6; ++c)
        for (int fmt : { 1, 4 })
            for (int var = 0; var < 3; ++var)
            {
                auto p = defaults();
                p[pCharacter] = (float) c; p[pFormat] = (float) fmt;
                double bpm = 120.0;
                if (var == 0) { p[pSeconds] = 3.0f; p[pTail] = 2.0f; }                       // defaults, shortened
                if (var == 1) { p[pSeconds] = 2.5f; p[pGap] = 0; p[pIntensity] = 100; p[pBright] = 40; p[pWeight] = 90; p[pTail] = 1.5f; p[pSpread] = 40; p[pOutput] = 3; }
                if (var == 2)
                {
                    p[pLenMode] = 1; p[pBars] = 1; bpm = 100.0; p[pTail] = 2.5f; p[pGap] = 0.3f;
                    p[synParam (0, sfSource)] = 2; p[synParam (1, sfSource)] = 1; p[synParam (1, sfWhen)] = 1; p[synParam (2, sfSource)] = 3; p[synParam (2, sfFilter)] = 2;
                    p[routeParam (rtNoise, fMotion)] = 2; p[routeParam (rtBody, fMotion)] = 4; p[routeParam (rtCrack, fMotion)] = 3; p[routeParam (rtRev, fMotion)] = 6; p[routeParam (rtTail, fMotion)] = 5;
                    p[mixParam (3, mxMute)] = 1; p[mixParam (6, mxLevel)] = -4;
                }
                RenderOut r; renderFile (p, 11 + (unsigned) var, SR, 0, bpm, {}, {}, nullptr, r);
                unsigned long long h = 1469598103934665603ull;
                for (auto& ch : r.ch) h = fnv (h, ch.data(), ch.size() * sizeof (float));
                now["render c" + std::to_string (c) + " f" + std::to_string (fmt) + " v" + std::to_string (var)] = h;
            }
    for (int c : { 0, 4 })       // the live engine
    {
        auto p = defaults(); p[pCharacter] = (float) c; p[pSeconds] = 2.0f; p[pTail] = 1.0f;
        auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setOutput (sk::OutMode::surround51, 0.3); d->setParams (p.data()); d->command (cmdPlay);
        unsigned long long h = 1469598103934665603ull; double o[8];
        for (int i = 0; i < (int) (3.5 * SR); ++i) { d->process (0.0, 0.0, o); h = fnv (h, o, 8 * sizeof (double)); }
        now["live c" + std::to_string (c)] = h;
    }
    if (wr)
    {
        FILE* f = std::fopen (argv[2], "w"); for (auto& kv : now) std::fprintf (f, "%s %llu\n", kv.first.c_str(), kv.second); std::fclose (f);
        std::printf ("wrote %zu hashes\n", now.size()); return 0;
    }
    FILE* f = std::fopen (argv[2], "r"); if (! f) { std::printf ("no golden file\n"); return 2; }
    char line[256];
    while (std::fgets (line, sizeof line, f)) { char* sp = std::strrchr (line, ' '); if (! sp) continue; *sp = 0; was[line] = std::strtoull (sp + 1, nullptr, 10); }
    std::fclose (f);
    int bad = 0;
    int compared = 0;
    for (auto& kv : was) if (legacy || kv.first.find (" c0") != std::string::npos) { ++compared; if (now[kv.first] != kv.second) { ++bad; std::printf ("DIFFERS: %s\n", kv.first.c_str()); } }
    int shapedDiffer = 0; if (! legacy) for (auto& kv : was) if (kv.first.find (" c0") == std::string::npos && now[kv.first] != kv.second) ++shapedDiffer;
    std::printf ("%s: %d golden hashes compared, %d differ -> %s", legacy ? "legacy shapes" : "build shapes on (Cinematic only)", compared, bad, bad ? "FAIL" : "bit-identical");
    if (! legacy) std::printf ("  (%d of the other %zu Character hashes changed, as intended)", shapedDiffer, was.size() - (size_t) compared);
    std::printf ("\n");
    return bad ? 1 : 0;
}
