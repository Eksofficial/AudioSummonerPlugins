#pragma once

// Sigils (plain C++, no JUCE): a name becomes a small pattern on a ring of 12 nodes, the way a spell is a
// drawing. Nothing is stored: the pattern is a pure function of the name (FNV-1a into a xorshift), so the
// same preset name always draws the same sigil. A hollow start node sits in the gap at the top of the ring;
// a line runs from it to a hub node, spokes fan out from the hub, and a few chords cross between the spokes.
// Used by Matterize's preset bar and, via SkSigilUI.h, by every preset bar.

#include <array>
#include <cmath>
#include <cstdint>

namespace sk::sigil
{
    constexpr int kNodes = 12;

    struct Sigil
    {
        int hub = 0;
        int spokeCount = 0;
        std::array<int, 7> spokes {};
        int chordCount = 0;
        std::array<std::array<int, 2>, 3> chords {};
        unsigned used = 0;          // bit i set: node i is on a line
    };

    inline uint32_t hashName (const char* s)
    {
        uint32_t h = 2166136261u;
        for (; *s != 0; ++s) { h ^= (uint8_t) *s; h *= 16777619u; }
        return h != 0 ? h : 1u;
    }

    inline Sigil fromName (const char* name)
    {
        uint32_t st = hashName (name);
        auto next = [&st] { st ^= st << 13; st ^= st >> 17; st ^= st << 5; return (double) st / 4294967296.0; };
        for (int i = 0; i < 4; ++i) next();

        Sigil s;
        s.hub = (int) (next() * kNodes) % kNodes;
        const int want = 3 + (int) (next() * 5.0);                       // 3 to 7 spokes
        unsigned have = 1u << s.hub;
        while (s.spokeCount < want)
        {
            const int n = (int) (next() * kNodes) % kNodes;
            if (have & (1u << n)) continue;
            have |= 1u << n;
            s.spokes[(size_t) s.spokeCount++] = n;
        }
        const int c = 1 + (int) (next() * 3.0);                          // 1 to 3 chords
        for (int i = 0; i < c; ++i)
        {
            const int a = s.spokes[(size_t) ((int) (next() * s.spokeCount) % s.spokeCount)];
            const int b = (int) (next() * kNodes) % kNodes;
            if (a != b && b != s.hub) s.chords[(size_t) s.chordCount++] = { a, b };
        }
        s.used = 1u << s.hub;
        for (int i = 0; i < s.spokeCount; ++i) s.used |= 1u << s.spokes[(size_t) i];
        for (int i = 0; i < s.chordCount; ++i) s.used |= (1u << s.chords[(size_t) i][0]) | (1u << s.chords[(size_t) i][1]);
        return s;
    }

    // Node i on a unit ring (x right, y down); the start node is at the top, in the gap (0, -1).
    inline void nodeAt (int i, float& x, float& y)
    {
        const double a = -1.5707963267948966 + (double) (i + 1) * 6.283185307179586 / (double) (kNodes + 1);
        x = (float) std::cos (a);
        y = (float) std::sin (a);
    }
}
