// The ends of a loaded file (SkTake.h as loadPacked's tidyEnds uses it).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit Common/Source/SummonerKit/tests/take_test.cpp
#include "SkTake.h"
#include <cstdio>
#include <vector>
static int fails = 0;
static void check (bool ok, const char* w, double v) { printf ("%s %s (%.4g)\n", ok ? "ok  " : "FAIL", w, v); if (! ok) ++fails; }
int main()
{
    const double pi2 = 6.283185307179586;
    for (double sr : { 22050.0, 48000.0, 192000.0 })
    {
        auto file = [&] (double lead, double len, double tail, double tick = 0) { std::vector<float> v ((size_t) ((lead + len + tail) * sr), 0.0f);
            for (int i = 0; i < (int) (len * sr); ++i) v[(size_t) (lead * sr) + (size_t) i] = (float) (0.5 * std::cos (pi2 * 200 * i / sr));
            if (tick > 0) for (int i = 0; i < (int) (0.004 * sr); ++i) v[(size_t) i] = (float) (0.02 * std::sin (pi2 * 1000 * i / sr));
            return v; };
        auto go = [&] (std::vector<float>& v) { v.resize ((size_t) sk::take::tidy (v.data(), nullptr, (int) v.size(), 0.5, 0.0, sr, true, false)); return v.size() / sr; };
        printf ("%.0f Hz\n", sr);
        { auto v = file (0.7, 1, 1.3); check (std::abs (go (v) - 1.025) < 0.004, "silence at both ends: length", v.size() / sr); }
        { auto v = file (0, 1, 0.5); const double l = go (v); check (std::abs (l - 1.02) < 0.004 && std::abs (v[0] - 0.5f) < 1e-6, "starts hard on its first sample: kept", v[0]); }
        { auto v = file (0.5, 1, 0.5, 1); const double l = go (v); check (l > 1.5, "a quiet tick 0.5 s before the sound is part of the file: length", l); }
        { auto v = file (0, 1, 0); check (go (v) == std::floor (sr) / sr && std::abs (v.back()) < 1e-6, "no silence at all: same length, ends at zero", v.back()); }
        { std::vector<float> v (4000, 0.0f); const double l = go (v); check (l * sr == 4000, "nothing but silence: left alone", l); }
        { auto v = file (0, 0.001, 0); const size_t n = v.size(); check (go (v) * sr <= (double) n + 0.5, "one millisecond", (double) v.size()); }
    }
    printf ("\n%d failed\n", fails); return fails ? 1 : 0;
}
