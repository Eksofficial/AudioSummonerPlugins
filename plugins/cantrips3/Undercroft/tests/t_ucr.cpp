// Offline test: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Undercroft/Source plugins/cantrips3/Undercroft/tests/t_ucr.cpp
// Undercroft makes no sounds of its own: silent input must stay silent in every chamber and preset;
// noisy input must be finite and bounded; Slip must change the sound.
#include <memory>
#include <cstdio>
#include <cmath>
#include <vector>
#include <random>
#include "UndercroftDsp.h"

static const double sr = 48000;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)

static std::vector<float> defaults()
{
    std::vector<float> p ((size_t) ucr::kNumParams);
    for (int i = 0; i < ucr::kNumParams; ++i) p[(size_t) i] = ucr::kParams[i].def;
    return p;
}
// returns peak and sum of squares; sets bad on NaN
static double render (const std::vector<float>& p, bool noise, int secs, bool& bad, double* rms = nullptr)
{
    ucr::Dsp d; d.prepare (sr); d.setOutput (sk::OutMode::stereo, 0); d.setParams (p.data());
    std::mt19937 g (7); std::uniform_real_distribution<double> u (-0.3, 0.3);
    double pk = 0, ss = 0, o[8];
    for (int i = 0; i < secs * (int) sr; ++i)
    {
        const double x = noise ? u (g) : 0.0;
        d.process (x, x, o);
        for (int c = 0; c < 2; ++c) { if (! std::isfinite (o[c])) bad = true; pk = std::max (pk, std::abs (o[c])); ss += o[c] * o[c]; }
    }
    if (rms) *rms = std::sqrt (ss / (secs * sr));
    return pk;
}
int main()
{
    std::vector<std::vector<float>> sets;
    for (int c = 0; c < ucr::kNumChambers; ++c)
        for (float w : { 0.0f, 100.0f }) { auto p = defaults(); p[ucr::pChamber] = (float) c; p[ucr::pWrong] = w; p[ucr::pHall] = 100; sets.push_back (p); }
    for (auto& pr : ucr::presets())
    {
        auto p = defaults();
        for (auto& v : pr.values) p[(size_t) v.first] = v.second;
        sets.push_back (p);
    }
    for (size_t i = 0; i < sets.size(); ++i)
    {
        bool bad = false;
        const double silent = render (sets[i], false, 6, bad);
        CHECK (! bad && silent < 1.0e-6, "set %zu: silent input made a sound (peak %g)", i, silent);
        const double loud = render (sets[i], true, 4, bad);
        CHECK (! bad && loud < 1.5, "set %zu: noise peak %g", i, loud);
    }
    {   // slip changes the sound
        auto a = defaults(), b = defaults(); b[ucr::pSlip] = 1; b[ucr::pSlipTime] = 1;
        bool bad = false; double ra, rb;
        render (a, true, 4, bad, &ra); render (b, true, 4, bad, &rb);
        CHECK (std::abs (ra - rb) > 1.0e-4, "slip made no difference");
    }
    if (fails) printf ("FAILED (%d)\n", fails); else printf ("all ok (%zu sets)\n", sets.size());
    return fails != 0;
}
