// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/standalones/Matterize/Source Common/Source/SummonerKit/tests/sigil_test.cpp -o /tmp/sigil_test
// Sigils: a name always gives the same pattern, every node and line is valid, and Matterize's 20 preset names all differ.
#include "SkSigil.h"
#include "MatterizeParams.h"
#include <cstdio>
#include <set>
#include <string>

static std::string key (const sk::sigil::Sigil& s)
{
    std::string k = std::to_string (s.hub) + ":";
    for (int i = 0; i < s.spokeCount; ++i) k += std::to_string (s.spokes[(size_t) i]) + ",";
    k += "/";
    for (int i = 0; i < s.chordCount; ++i) k += std::to_string (s.chords[(size_t) i][0]) + "-" + std::to_string (s.chords[(size_t) i][1]) + ",";
    return k;
}

int main()
{
    int bad = 0;
    std::set<std::string> seen;
    for (int i = 0; i < mz::kNumPresets; ++i)
    {
        const auto a = sk::sigil::fromName (mz::kPresets[i].name), b = sk::sigil::fromName (mz::kPresets[i].name);
        if (key (a) != key (b)) { std::printf ("NOT REPEATABLE: %s\n", mz::kPresets[i].name); ++bad; }
        if (! seen.insert (key (a)).second) { std::printf ("SAME SIGIL AS ANOTHER: %s\n", mz::kPresets[i].name); ++bad; }
        std::printf ("%-16s hub %2d spokes %d chords %d\n", mz::kPresets[i].name, a.hub, a.spokeCount, a.chordCount);
    }
    // many names: always valid
    for (int n = 0; n < 20000; ++n)
    {
        const std::string name = "preset " + std::to_string (n);
        const auto s = sk::sigil::fromName (name.c_str());
        bool ok = s.hub >= 0 && s.hub < 12 && s.spokeCount >= 3 && s.spokeCount <= 7 && s.chordCount <= 3;
        for (int i = 0; i < s.spokeCount; ++i) ok = ok && s.spokes[(size_t) i] >= 0 && s.spokes[(size_t) i] < 12 && s.spokes[(size_t) i] != s.hub;
        for (int i = 0; i < s.chordCount; ++i) ok = ok && s.chords[(size_t) i][0] != s.chords[(size_t) i][1] && s.chords[(size_t) i][1] != s.hub;
        if (! ok) { ++bad; break; }
    }
    const auto e = sk::sigil::fromName (""), c = sk::sigil::fromName ("Custom");
    std::printf ("empty name and \"Custom\" valid: %s\n", e.spokeCount >= 3 && c.spokeCount >= 3 ? "yes" : "NO");
    std::printf (bad ? "FAILED (%d)\n" : "ok: %d presets, all different and repeatable\n", bad ? bad : mz::kNumPresets);
    return bad ? 1 : 0;
}
