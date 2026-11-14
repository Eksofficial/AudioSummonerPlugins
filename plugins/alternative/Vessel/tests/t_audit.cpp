// Preset audit: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Vessel/Source -I plugins/alternative/Vessel/tests plugins/alternative/Vessel/tests/t_audit.cpp
// usage: ./a.out old|new   prints, per preset: loudness change per signal (drums bass vocal mix), peak, crest, range, strength, nearest neighbour.
#include "vsl_audit.h"
#include "vsl_old_presets.h"
#include <cstring>
using namespace vslaudit;

int main (int argc, char** argv)
{
    const bool old = argc > 1 && ! strcmp (argv[1], "old");
    const auto& P = old ? oldPresets() : presets();
    std::vector<Feat> F;
    for (auto& pr : P) F.push_back (render (sk::presetValues (pr, kParams, kNumParams)));
    printf ("%-34s %6s %6s %6s %6s | peak  crest range | strength  nearest (dist)\n", "preset", "drums", "bass", "vocal", "mix");
    double mn = 1e9, nnSum = 0;
    for (size_t i = 0; i < P.size(); ++i)
    {
        double nn = 1e9; size_t nj = 0; for (size_t j = 0; j < P.size(); ++j) if (j != i) { const double d = distance (F[i], F[j]); if (d < nn) { nn = d; nj = j; } }
        mn = std::min (mn, nn); nnSum += nn;
        double pk = -99, cr = 0, rg = 0; for (int s = 0; s < kSig; ++s) { pk = std::max (pk, F[i].peakDb[s]); cr += F[i].crest[s] / kSig; rg += F[i].range[s] / kSig; }
        printf ("%-34s %+6.1f %+6.1f %+6.1f %+6.1f | %+5.1f %+5.1f %+5.1f | %6.2f   %s (%.2f)%s\n", P[i].name, F[i].loud[0], F[i].loud[1], F[i].loud[2], F[i].loud[3], pk, cr, rg, strength (F[i]), P[nj].name, nn, F[i].bad ? " BAD" : "");
    }
    printf ("count %zu | min pairwise distance %.3f dB | mean nearest-neighbour %.3f dB\n", P.size(), mn, nnSum / P.size());
    double all = 0; int c = 0; for (size_t i = 0; i < P.size(); ++i) for (size_t j = i + 1; j < P.size(); ++j) { all += distance (F[i], F[j]); ++c; }
    printf ("mean pairwise distance %.3f dB\n", all / c);
}
