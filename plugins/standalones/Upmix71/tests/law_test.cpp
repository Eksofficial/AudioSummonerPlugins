// Upmix71's dial law. g++ -std=c++17 -O2 -I plugins/standalones/Upmix71/Source plugins/standalones/Upmix71/tests/law_test.cpp
#include "UpmixLaw.h"
#include <algorithm>
#include <cstdio>
#include <initializer_list>
int main()
{
    int fails = 0;
    auto chk = [&] (bool c, const char* m) { if (! c) { ++fails; std::printf ("FAIL: %s\n", m); } };
    for (int i = 0; i <= 200; ++i) { const double a = i * 0.01; chk (upl::gain (a, false) == a, "linear law is the identity"); }   // exactly the old sound
    chk (upl::gain (0.0, true) == 0.0, "0 is off");
    chk (std::abs (upl::gain (1.0, true) - 1.0) < 1e-12, "100 % is unity");
    chk (std::abs (upl::db (2.0, true) - 6.0) < 0.01, "200 % is +6 dB");
    chk (std::abs (upl::db (2.0, false) - 6.02) < 0.01, "linear 200 % is +6 dB");
    double prev = -1.0;
    for (int i = 0; i <= 200; ++i) { const double g = upl::gain (i * 0.01, true); chk (g >= prev, "monotone"); prev = g; }
    double worst = 0.0; for (int i = 1; i <= 200; ++i) worst = std::max (worst, std::abs (upl::db (i * 0.01, true) - upl::db ((i - 1) * 0.01, true)));
    std::printf ("largest step between 1 %% dial steps (above 1 %%): ");
    double w2 = 0; for (int i = 3; i <= 200; ++i) w2 = std::max (w2, std::abs (upl::db (i * 0.01, true) - upl::db ((i - 1) * 0.01, true)));
    std::printf ("%.2f dB\n", w2);
    chk (w2 < 2.0, "steps stay under 2 dB");
    for (double a : { 0.9, 0.75, 0.5, 0.25, 0.1, 0.05 }) std::printf ("%3.0f %%  linear %6.1f dB   dB law %6.1f dB\n", a * 100, upl::db (a, false), upl::db (a, true));
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
