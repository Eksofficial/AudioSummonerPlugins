#pragma once


// Listen: from a few seconds of the sound and what you say it is, where the six dials could start. Plain rules: the low and high ends
// against the middle, how far the hits stand out and how much of the time is quiet, each against what suits that kind of sound.

#include <array>
#include "Sanctum2Dsp.h"

namespace snc
{
    struct Heard { float low, high, crest; };   // dB
    inline Heard heard (const Dsp::View& v)
    {
        auto sum = [&v] (int a, int b) { float s = 0.0f; for (int i = a; i <= b; ++i) s += std::pow (10.0f, v.band[i] / 10.0f); return 10.0f * std::log10 (s / (float) (b - a + 1) + 1.0e-12f); };
        const float mid = sum (3, 5);
        return { sum (0, 2) - mid, sum (6, 8) - mid, 20.0f * std::log10 (std::max (1.0e-6f, v.heardPeak) / std::max (1.0e-6f, v.heardRms)) };
    }
    inline std::array<float, 6> suggest (int what, const Dsp::View& v)
    {
        struct Want { float low, high, crest, punch, dirt, close, space; };
        static const Want w[6] = { { -5, -12, 16, 0, 0, 34, 0 }, { 4, -11, 15, 12, 26, 30, 12 }, { 5, -7, 20, 45, 14, 10, 12 },
                                   { -2, -7, 20, 25, 0, 45, 8 }, { -2, -12, 12, -20, 0, 8, 26 }, { 3, -9, 14, 14, 8, 16, 8 } };
        const auto& t = w[std::clamp (what, 0, 5)];
        const auto h = heard (v);
        auto lim = [] (float x, float a, float b) { return std::round (std::clamp (x, a, b)); };
        return { lim ((t.low - h.low) * 4.5f, -65.0f, 65.0f), lim ((t.high - h.high) * 4.0f, -60.0f, 60.0f), lim (t.punch + (t.crest - h.crest) * 2.5f, -50.0f, 75.0f),
                 t.dirt, lim (t.close + (h.crest - t.crest) * 2.0f, 0.0f, 70.0f), t.space };
    }
}
