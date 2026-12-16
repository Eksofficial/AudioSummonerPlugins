// Does every Upmix71 preset change the sound in all three modes? For each preset, in the Ambience Bed and in Canopy, the eight channels'
// levels (dB against the input) are rendered and compared with the same mode's own default state and with every other preset; for Upmix
// (whose engine is processor code with no JUCE-free copy) the same is done on the gains the preset sets (front, centre, side x width,
// rear x width, LFE, through the dial law). A preset "changes things" in a mode when it is at least `minFromDefault` dB (vector distance
// over the channels) from that mode's default, and no two presets are closer than `minPair` dB. Preset 0 (Passthrough) is the neutral one.
//   g++ -std=c++17 -O2 -I plugins/standalones/Upmix71/Source -I retired/Canopy/Source -I Common/Source/SummonerKit plugins/standalones/Upmix71/tests/modes_test.cpp
#include "UpmixPresets.h"
#include "UpmixLaw.h"
#include "BedDsp.h"
#include "CanopyDsp.h"
#include <cstdio>
#include <random>
#include <vector>
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static double g (float pct) { return upl::gain (upl::legacyPercent (pct) * 0.01, true); }
using V = std::vector<double>;
static double dist (const V& a, const V& b) { double s = 0; for (size_t i = 0; i < a.size(); ++i) s += (a[i] - b[i]) * (a[i] - b[i]); return std::sqrt (s / (double) a.size()); }
int main()
{
    const double sr = 48000; const int n = (int) (3.0 * sr);
    std::mt19937 rng (3); std::normal_distribution<double> nd (0.0, 0.1);
    std::vector<float> L (n), R (n); double lp = 0, rp = 0;
    for (int i = 0; i < n; ++i) { lp = 0.9 * lp + nd (rng); rp = 0.9 * rp + 0.5 * lp + 0.5 * nd (rng); L[i] = (float) lp; R[i] = (float) rp; }
    double inE = 0; for (int i = n / 2; i < n; ++i) inE += 0.5 * (L[i] * L[i] + R[i] * R[i]);
    auto dbv = [&] (const double* e) { V v (8); for (int k = 0; k < 8; ++k) v[(size_t) k] = std::max (-60.0, 10.0 * std::log10 ((e[k] + 1e-20) / (inE + 1e-20))); return v; };

    auto renderBed = [&] (const upp::Full& f) {
        bed::Engine e; e.prepare (sr); bed::Params bp;
        bp.front = (float) g (f.up[5]); bp.centre = (float) g (f.up[0]); bp.sideLevel = (float) g (f.bed[0]); bp.sideWidth = f.bed[1] * 0.01f; bp.rearLevel = (float) g (f.bed[2]); bp.rearWidth = f.bed[3] * 0.01f;
        bp.drift = f.bed[4] * 0.01f; bp.driftRate = f.bed[5]; bp.depthDark = f.bed[6] * 0.01f; bp.lfe = (float) g (f.up[3]); bp.seed = f.bed[7]; bp.master = 0.0f;
        e.setParams (bp);
        std::vector<std::vector<float>> o (8, std::vector<float> ((size_t) n)); float* o8[8]; for (int k = 0; k < 8; ++k) o8[k] = o[(size_t) k].data();
        e.process (L.data(), R.data(), o8, n);
        double en[8] = {}; for (int k = 0; k < 8; ++k) for (int i = n / 2; i < n; ++i) en[k] += (double) o[(size_t) k][(size_t) i] * o[(size_t) k][(size_t) i];
        return dbv (en); };
    auto renderCny = [&] (const upp::Full& f) {
        cny::Dsp e; e.prepare (sr); e.regenerate (1u); e.setLayoutMask (0xFF);
        float cv[cny::kNumParams]; for (int i = 0; i < cny::kNumParams; ++i) cv[i] = f.cny[i];
        for (int i : { (int) cny::pCentre, (int) cny::pFront, (int) cny::pSurround, (int) cny::pRoom, (int) cny::pBass }) cv[i] = (float) (100.0 * g (f.cny[i]));
        cv[cny::pLevel] = 0; cv[cny::pSource] = (float) cny::sStereo; e.setParams (cv);
        double en[8] = {};
        for (int i = 0; i < n; ++i) { const double in[8] = { L[(size_t) i], R[(size_t) i], 0, 0, 0, 0, 0, 0 }; double o[8]; e.processMulti (in, 8, o); if (i >= n / 2) for (int k = 0; k < 8; ++k) en[k] += o[k] * o[k]; }
        return dbv (en); };
    auto upVec = [&] (const float* u) {   // gains in dB: front, centre, side, rear (width scales both), LFE
        auto d = [] (double x) { return std::max (-60.0, 20.0 * std::log10 (x + 1e-9)); };
        const double w = std::min (1.5, 0.4 + 0.6 * u[4] * 0.01);
        return V { d (g (u[5])), d (g (u[0])), d (g (u[1]) * w), d (g (u[2]) * w), d (g (u[3])) }; };

    // the default state of each mode: Upmix, Bed and Canopy defaults
    upp::Full def {};
    { const float ud[9] = { 0, 0, 0, 0, 100, 100, 0, 0, 0 }; for (int i = 0; i < 9; ++i) def.up[i] = ud[i];
      const float bd[8] = { 80, 100, 70, 100, 30, 0.08f, 50, 1 }; for (int i = 0; i < 8; ++i) def.bed[i] = bd[i];
      for (int i = 0; i < cny::kNumParams; ++i) def.cny[i] = cny::kParams[i].def; }
    const V dBed = renderBed (def), dCny = renderCny (def), dUp = upVec (def.up);
    std::vector<V> B, C, U;
    for (int p = 0; p < upp::kNum; ++p) { const auto f = upp::make (p); B.push_back (renderBed (f)); C.push_back (renderCny (f)); U.push_back (upVec (f.up)); }
    const double minFromDefault = 1.0, minPair = 0.7;
    // and by settings: how far each mode's own controls moved from their defaults (root of the summed squares, each as a share of its range)
    const float ulo[9] = { 0, 0, 0, 0, 0, 0, -12, -24, 0 }, uhi[9] = { 100, 200, 200, 100, 200, 200, 0, 12, 1 }, blo[8] = { 0, 0, 0, 0, 0, 0.02f, 0, 1 }, bhi[8] = { 200, 100, 200, 100, 100, 0.3f, 100, 999 };
    for (int p = 1; p < upp::kNum; ++p)
    {
        const auto f = upp::make (p); double su = 0, sb = 0, sc = 0;
        for (int i = 0; i < 9; ++i) { const double d = (f.up[i] - def.up[i]) / (uhi[i] - ulo[i]); su += d * d; }
        for (int i = 0; i < 8; ++i) { const double d = (f.bed[i] - def.bed[i]) / (bhi[i] - blo[i]); sb += d * d; }
        for (int i = 0; i < cny::kNumParams; ++i) if (i != cny::pLevel && i != cny::pSource) { const double d = (f.cny[i] - def.cny[i]) / (cny::kParams[i].hi - cny::kParams[i].lo); sc += d * d; }
        CHECK (std::sqrt (su) >= 0.3, "preset %d moves the Upmix settings only %.2f of their range", p, std::sqrt (su));
        CHECK (std::sqrt (sb) >= 0.2, "preset %d moves the Ambience Bed settings only %.2f of their range", p, std::sqrt (sb));
        CHECK (std::sqrt (sc) >= 0.3, "preset %d moves the Canopy settings only %.2f of their range", p, std::sqrt (sc));
    }
    std::printf ("%-3s %-26s  from default (dB): Upmix  Bed  Canopy\n", "#", "preset");
    const char* mode[3] = { "Upmix", "Ambience Bed", "Canopy" };
    for (int p = 0; p < upp::kNum; ++p)
    {
        const double a = dist (U[(size_t) p], dUp), b = dist (B[(size_t) p], dBed), c = dist (C[(size_t) p], dCny);
        std::printf ("%-3d %-26s  %6.1f %6.1f %6.1f\n", p, upp::kNum > 0 ? "" : "", a, b, c);
        if (p == 0) continue;
        const double v[3] = { a, b, c };
        for (int m = 0; m < 3; ++m) CHECK (v[m] >= minFromDefault, "preset %d barely changes %s (%.2f dB from its default)", p, mode[m], v[m]);
    }
    const std::vector<V>* set[3] = { &U, &B, &C };
    for (int m = 0; m < 3; ++m)
    {
        double best = 1e9; int x = 0, y = 0;
        for (int i = 0; i < upp::kNum; ++i) for (int j = i + 1; j < upp::kNum; ++j) { const double d = dist ((*set[m])[(size_t) i], (*set[m])[(size_t) j]); if (d < best) { best = d; x = i; y = j; } }
        std::printf ("%s: closest pair %.2f dB (presets %d and %d)\n", mode[m], best, x, y);
        CHECK (best >= minPair, "%s: presets %d and %d are %.2f dB apart", mode[m], x, y, best);
    }
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
