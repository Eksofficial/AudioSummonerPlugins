// Offline test of the Plant signals (CabalPlant.h): range, repeatability, touch.
#include "CabalPlant.h"
#include <cstdio>
using namespace cnc;
int main()
{
    int fails = 0;
    for (float sense : { 0.0f, 0.5f, 1.0f }) for (float sm : { 0.0f, 0.5f, 1.0f }) for (std::uint32_t seed : { 1u, 7u, 999u })
    {
        const plant::Set s { sense, sm, seed }; float lo = 9, hi = -9, jump = 0, prev = plant::at (s, 0, 0); double diff = 0;
        for (int i = 1; i < 60000; ++i) { const double t = i * 0.001; const float v = plant::at (s, 0, t), w = plant::at (s, 1, t); if (! std::isfinite (v) || v < 0 || v > 1) ++fails; if (v != plant::at (s, 0, t)) ++fails; lo = std::min (lo, v); hi = std::max (hi, v); jump = std::max (jump, std::fabs (v - prev)); prev = v; diff += std::fabs (v - w); }
        if (hi - lo < 0.15f || diff < 100) ++fails;
        if (seed == 7) printf ("sense %.1f smooth %.1f: %.2f..%.2f, biggest step per ms %.3f\n", sense, sm, lo, hi, jump);
    }
    const plant::Set s; printf ("touch adds %.2f after 100 ms\n", plant::at (s, 0, 3.0, 0.1f) - plant::at (s, 0, 3.0));
    printf (fails ? "%d FAILED\n" : "all passed\n", fails); return fails != 0;
}
