// SkScatter.h: g++ -std=c++17 -O2 -I Common/Source/SummonerKit Common/Source/SummonerKit/tests/scatter_test.cpp -o /tmp/scatter && /tmp/scatter
#include "SkScatter.h"
#include <cstdio>
using namespace sk;
static int fails = 0; static void check (bool ok, const char* w, double v) { std::printf ("%s  %-64s %g\n", ok ? "pass" : "FAIL", w, v); if (! ok) ++fails; }
int main()
{
    const ParamInfo p[] = { cont ("a", "A", 0, 100, 1, 50, 0, "%"), cont ("b", "B", 0.12f, 4, 0.01f, 0.45f, 2, "s", 0.7f), scatter::amount ("ar", "A random"), scatter::amount ("br", "B random") }; const int dials[2] = { 0, 1 }; scatter::Throw<2> t;
    float v[4] = { 50, 0.7f, 0, 0 }; check (! t.roll (v, 2, 9) && ! t.any, "no amount: nothing is drawn", 0);
    v[2] = 40; v[3] = 100; double lo = 1e9, hi = -1e9, sum = 0, below = 0; const int N = 20000; for (int i = 0; i < N; ++i) { float w[4] = { v[0], v[1], 0, 0 }; t.roll (v, 2, (unsigned) i + 1); t.apply (w, p, dials); lo = std::min (lo, (double) w[0]); hi = std::max (hi, (double) w[0]); sum += w[0]; if (w[1] < 0.7f) ++below; if (w[1] < 0.12f || w[1] > 4.0f) ++fails; }
    check (lo > 29.99 && lo < 30.1 && hi < 70.01 && hi > 69.9, "40 % moves a dial by up to a fifth of its range, either way", hi - lo); check (std::abs (sum / N - 50) < .3, "and as often up as down", sum / N); check (std::abs (below / N - .5) < .015, "a curved dial too", below / N);
    float a[4] = { 50, .7f, 0, 0 }, b[4] = { 50, .7f, 0, 0 }; t.roll (v, 2, 77); t.apply (a, p, dials); t.roll (v, 2, 77); t.apply (b, p, dials); check (a[0] == b[0] && a[1] == b[1], "the same take, the same values", a[0]);
    std::printf ("%d failed\n", fails); return fails;
}
