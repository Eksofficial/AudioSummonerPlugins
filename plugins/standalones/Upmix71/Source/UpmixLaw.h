#pragma once
// Upmix71's dial law (1.13.0): what a level dial's amount means. Linear (the original): the amount is the gain, so 50 % is -6 dB and
// 10 % is -20 dB: most of the change is in the bottom third of the dial. dB law (opt-in, "DB DIAL LAW"): the dial is spread over the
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
    inline double db (double a, bool dbLaw)
    {
        const double g = gain (a, dbLaw);
        return g > 1.0e-6 ? 20.0 * std::log10 (g) : -120.0;
    }
}
