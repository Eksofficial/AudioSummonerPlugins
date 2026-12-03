#pragma once
// Upmix71's dial law (2.0.0, always on): what a level dial's amount means. Linear (up to 1.13): the amount is the gain, so 50 % is -6 dB and
// 10 % is -20 dB: most of the change is in the bottom third of the dial. dB law: the dial is spread over the
// decibels, so 100 % is 0 dB, 75 % is -5 dB, 50 % is -14 dB, 25 % is -26 dB, 10 % is -34 dB and 0 % is off (the lowest 2 % fade out
// so the dial does not jump from -40 dB to nothing). Above 100 % (the 0 to 200 % dials) it is +6 dB at 200 % in both laws.
#include <cmath>
namespace upl
{
    constexpr double kRangeDb = 40.0;

    inline double gain (double a, bool dbLaw)
    {
        if (! dbLaw) return a;
        if (a <= 0.0) return 0.0;
        if (a >= 1.0) return std::pow (10.0, 6.0 * (a - 1.0) / 20.0);
        const double db = -kRangeDb * std::pow (1.0 - a, 1.5);
        return std::pow (10.0, db / 20.0) * (a < 0.02 ? a / 0.02 : 1.0);
    }
    // the dial amount (0..2, 1 = 100 %) whose gain is g: how an old linear setting is carried over so it sounds the same (bisection; gain() is monotone)
    inline double inverse (double g)
    {
        if (g <= 0.0) return 0.0;
        double lo = 0.0, hi = 2.0;
        for (int i = 0; i < 50; ++i) { const double mid = 0.5 * (lo + hi); if (gain (mid, true) < g) lo = mid; else hi = mid; }
        return 0.5 * (lo + hi);
    }
    // the same in dial units: an old linear percentage -> the dial position (percent, to a whole step) that sounds the same
    inline float legacyPercent (float pct) { return (float) std::round (inverse ((double) pct * 0.01) * 100.0); }
    // the parameters whose values are level dials (a gain), the ones the law applies to: ids in a session or a user preset
    inline bool isLevelId (const char* id)
    {
        static const char* const ids[] = { "center", "side", "rear", "lfe", "front", "bedSideLevel", "bedRearLevel",
                                           "cny_centre", "cny_front", "cny_surround", "cny_room", "cny_bass" };
        for (const char* k : ids) { const char* a = k; const char* b = id; while (*a && *a == *b) { ++a; ++b; } if (! *a && ! *b) return true; }
        return false;
    }

    inline double db (double a, bool dbLaw)
    {
        const double g = gain (a, dbLaw);
        return g > 1.0e-6 ? 20.0 * std::log10 (g) : -120.0;
    }
}
