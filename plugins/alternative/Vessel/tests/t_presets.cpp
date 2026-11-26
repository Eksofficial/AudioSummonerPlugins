// Preset checks: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/alternative/Vessel/Source -I plugins/alternative/Vessel/tests plugins/alternative/Vessel/tests/t_presets.cpp
// Renders every factory preset on four synthesised signals (drum loop, bass line, vocal-like, full mix) and checks:
// names and categories, values in range, finite, never silent, peaks under 0 dBFS, level-matched to the input
// (+-1.5 dB on the signals that preset is for, except the presets that are meant to be louder), not too subtle,
// and that no two presets are near-duplicates.
#include "vsl_audit.h"
#include <atomic>
#include <thread>
#include <map>
#include <set>
using namespace vslaudit;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)

int main()
{
    const auto& P = presets();
    const std::set<std::string> cats = { "Mix Bus", "Drums", "Bass", "Vocals", "Guitars", "Keys", "Master", "Sound Design", "Problem", "Font", "Chrism", "Mead", "Quicksilver", "Elixir", "Ichor", "Pitch", "Storm", "Remove", "Add", "Strings", "Synth", "Podcast", "Lo-fi", "Cinematic", "Creature" };
    std::map<std::string, int> count; std::set<std::string> seen;
    CHECK (P.size() >= 50, "only %zu presets", P.size());
    CHECK (std::string (P[0].name) == "Vessel" && P[0].values.empty(), "first preset must be the default state");
    std::vector<Feat> F (P.size());
    {   // the features of every preset, rendered on all cores (the checks below are unchanged): the signals and references are built once first
        signals(); for (int s = 0; s < kSig; ++s) ref (s);
        std::atomic<size_t> next { 0 }; std::vector<std::thread> pool;
        for (unsigned t = 0; t < std::max (1u, std::min (8u, std::thread::hardware_concurrency())); ++t)
            pool.emplace_back ([&] { for (size_t i; (i = next++) < P.size();) F[i] = render (sk::presetValues (P[i], kParams, kNumParams)); });
        for (auto& th : pool) th.join();
    }
    for (size_t i = 0; i < P.size(); ++i)
    {
        const std::string n = P[i].name; CHECK (seen.insert (n).second, "duplicate name %s", P[i].name);
        if (i > 0)
        {
            const auto c = n.find (": "); CHECK (c != std::string::npos && cats.count (n.substr (0, c)), "name/category: %s", P[i].name);
            if (c != std::string::npos) ++count[n.substr (0, c)];
        }
        for (auto& kv : P[i].values) CHECK (kv.first >= 0 && kv.first < kNumParams && kv.second >= kParams[kv.first].lo && kv.second <= kParams[kv.first].hi, "%s: value out of range (%s = %g)", P[i].name, kParams[kv.first].id, kv.second);
    }
    double worstLoud = 0, worstPeak = -99, minStrength = 99;
    for (size_t i = 0; i < P.size(); ++i)
    {
        const auto& f = F[i]; const char* n = P[i].name;
        CHECK (! f.bad, "%s: NaN or inf", n); CHECK (! f.silent, "%s: silent", n);
        const double ml = meanLoud (f, targetMask (n)) - targetLoud (n);
        if (i > 0) worstLoud = std::max (worstLoud, std::abs (ml));
        CHECK (std::abs (ml) <= (i == 0 ? 7.0 : 1.5), "%s: loudness %+.1f dB against the input (target %+.1f)", n, ml + targetLoud (n), targetLoud (n));
        const double pk = maxPeak (f, targetMask (n)); worstPeak = std::max (worstPeak, pk); CHECK (pk <= -0.05, "%s: peak %.2f dBFS", n, pk);
        if (i > 0) { const double st = strength (f); minStrength = std::min (minStrength, st); CHECK (st >= 0.6, "%s: too subtle (%.2f)", n, st); }
    }
    double minPair = 1e9, nnSum = 0; size_t a = 0, b = 0;
    for (size_t i = 0; i < P.size(); ++i)
    {
        double nn = 1e9;
        for (size_t j = 0; j < P.size(); ++j) if (j != i) { const double d = distance (F[i], F[j]); nn = std::min (nn, d); if (j > i && d < minPair) { minPair = d; a = i; b = j; } }
        nnSum += nn;
    }
    CHECK (minPair >= 0.5, "near-duplicate presets: %s / %s (%.2f dB)", P[a].name, P[b].name, minPair);
    printf ("presets %zu, categories %zu\n", P.size(), count.size());
    for (auto& c : count) printf ("  %-13s %d\n", c.first.c_str(), c.second);
    printf ("worst loudness error %.2f dB (limit 1.5), highest peak %.2f dBFS, weakest preset strength %.2f (limit 0.6)\n", worstLoud, worstPeak, minStrength);
    printf ("diversity: min pairwise %.2f dB (%s / %s), mean nearest-neighbour %.2f dB\n", minPair, P[a].name, P[b].name, nnSum / P.size());
    // repeats bit for bit
    { const auto p = sk::presetValues (P[P.size() / 2], kParams, kNumParams); const Feat x = render (p), y = render (p); bool same = true; for (int s = 0; s < kSig; ++s) same = same && x.loud[s] == y.loud[s] && x.peakDb[s] == y.peakDb[s]; CHECK (same, "render not repeatable"); printf ("repeatable: %s\n", same ? "yes" : "NO"); }
    printf (fails ? "%d FAILED\n" : "all preset checks pass\n", fails);
    return fails ? 1 : 0;
}
