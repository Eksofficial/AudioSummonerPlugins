// Upmix71's presets in every mode: all 31 presets set Upmix, Ambience Bed and Canopy values (UpmixPresets.h). Checks each value is inside its
// parameter's range, then renders pink-ish stereo noise through the Bed and the Canopy engine with each preset's values (level dials through the
// dB law, as the processor does) and checks the output is finite and not wild, and that a preset with surround in it puts level behind you.
// The Upmix engine itself is processor code (no JUCE-free copy), so for Upmix only the ranges are checked.
//   g++ -std=c++17 -O2 -I plugins/standalones/Upmix71/Source -I plugins/alternative/Canopy/Source -I Common/Source/SummonerKit plugins/standalones/Upmix71/tests/presets_test.cpp
#include "UpmixPresets.h"
#include "UpmixLaw.h"
#include "BedDsp.h"
#include "CanopyDsp.h"
#include <cstdio>
#include <random>
#include <vector>
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static float lvl (const char* id, float pct) { return upl::isLevelId (id) ? (float) (100.0 * upl::gain ((double) upl::legacyPercent (pct) * 0.01, true)) : pct; }

int main()
{
    const double sr = 48000; const int n = (int) (3.0 * sr);
    const float upLo[9] = { 0, 0, 0, 0, 0, 0, -12, -24, 0 }, upHi[9] = { 100, 200, 200, 100, 200, 200, 0, 12, 1 };
    const float bdLo[8] = { 0, 0, 0, 0, 0, 0.02f, 0, 1 }, bdHi[8] = { 200, 100, 200, 100, 100, 0.3f, 100, 999 };
    std::mt19937 rng (3); std::normal_distribution<double> nd (0.0, 0.1);
    std::vector<float> L (n), R (n); double lp = 0, rp = 0;
    for (int i = 0; i < n; ++i) { lp = 0.9 * lp + nd (rng); rp = 0.9 * rp + 0.5 * lp + 0.5 * nd (rng); L[i] = (float) lp; R[i] = (float) rp; }
    double inE = 0; for (int i = 0; i < n; ++i) inE += 0.5 * (L[i] * L[i] + R[i] * R[i]);

    std::printf ("%-3s %-28s  bed: front / surr dB   canopy: front / surr dB\n", "#", "preset");
    for (int p = 0; p < upp::kNum; ++p)
    {
        const auto f = upp::make (p);
        for (int i = 0; i < 9; ++i) CHECK (f.up[i] >= upLo[i] - 1e-3f && f.up[i] <= upHi[i] + 1e-3f, "preset %d up[%d] = %g out of range", p, i, f.up[i]);
        for (int i = 0; i < 8; ++i) CHECK (f.bed[i] >= bdLo[i] - 1e-3f && f.bed[i] <= bdHi[i] + 1e-3f, "preset %d bed[%d] = %g out of range", p, i, f.bed[i]);
        for (int i = 0; i < cny::kNumParams; ++i)
            if (i != cny::pLevel && i != cny::pSource) CHECK (f.cny[i] >= cny::kParams[i].lo - 1e-3f && f.cny[i] <= cny::kParams[i].hi + 1e-3f, "preset %d cny[%d] = %g out of range", p, i, f.cny[i]);

        // Ambience Bed (the shared Front / Centre / LFE come from the Upmix values)
        double bF = 0, bS = 0; bool fin = true;
        {
            bed::Engine e; e.prepare (sr);
            bed::Params bp;
            bp.front = (float) upl::gain (upl::legacyPercent (f.up[5]) * 0.01, true); bp.centre = (float) upl::gain (upl::legacyPercent (f.up[0]) * 0.01, true);
            bp.sideLevel = (float) upl::gain (upl::legacyPercent (f.bed[0]) * 0.01, true); bp.sideWidth = f.bed[1] * 0.01f;
            bp.rearLevel = (float) upl::gain (upl::legacyPercent (f.bed[2]) * 0.01, true); bp.rearWidth = f.bed[3] * 0.01f;
            bp.drift = f.bed[4] * 0.01f; bp.driftRate = f.bed[5]; bp.depthDark = f.bed[6] * 0.01f;
            bp.lfe = (float) upl::gain (upl::legacyPercent (f.up[3]) * 0.01, true); bp.seed = f.bed[7]; bp.master = 0.0f;
            e.setParams (bp);
            std::vector<std::vector<float>> o (8, std::vector<float> ((size_t) n)); float* o8[8]; for (int k = 0; k < 8; ++k) o8[k] = o[(size_t) k].data();
            e.process (L.data(), R.data(), o8, n);
            for (int k = 0; k < 8; ++k) for (int i = n / 2; i < n; ++i) { const double v = o[(size_t) k][(size_t) i]; if (! std::isfinite (v) || std::abs (v) > 4.0) { fin = false; std::printf ("  preset %d bed ch %d peak %.2f\n", p, k, std::abs (v)); } (k < 2 ? bF : (k >= 4 ? bS : bF)) += v * v; }
        }
        CHECK (fin, "preset %d: Bed output not finite or wild", p);
        // Canopy
        double cF = 0, cS = 0; bool finC = true;
        {
            cny::Dsp e; e.prepare (sr); e.regenerate (1u); e.setLayoutMask (0xFF);
            float cv[cny::kNumParams]; for (int i = 0; i < cny::kNumParams; ++i) cv[i] = f.cny[i];
            for (int i : { (int) cny::pCentre, (int) cny::pFront, (int) cny::pSurround, (int) cny::pRoom, (int) cny::pBass }) cv[i] = lvl ("cny_x", 0) * 0 + (float) (100.0 * upl::gain (upl::legacyPercent (f.cny[i]) * 0.01, true));
            cv[cny::pLevel] = 0; cv[cny::pSource] = (float) cny::sStereo;
            e.setParams (cv);
            for (int i = 0; i < n; ++i)
            {
                const double in[8] = { L[(size_t) i], R[(size_t) i], 0, 0, 0, 0, 0, 0 }; double o[8];
                e.processMulti (in, 8, o);
                for (int k = 0; k < 8; ++k) { if (! std::isfinite (o[k]) || std::abs (o[k]) > 4.0) finC = false; if (i >= n / 2) { if (k < 2) cF += o[k] * o[k]; else if (k >= 4) cS += o[k] * o[k]; } }
            }
        }
        CHECK (finC, "preset %d: Canopy output not finite or wild", p);
        const double ref = 0.5 * inE;   // (the second half only)
        auto db = [&] (double e) { return 10.0 * std::log10 ((e + 1e-20) / (ref + 1e-20)); };
        std::printf ("%-3d %-28s  %6.1f / %6.1f        %6.1f / %6.1f\n", p, p < upp::kNumUpmix ? "(upmix)" : (p < upp::kFirstCanopy ? "(bed)" : "(canopy)"), db (bF), db (bS), db (cF), db (cS));
        if (f.up[1] + f.up[2] > 20.0f) { CHECK (db (bS) > -45.0, "preset %d: no surround in Bed mode (%.1f dB)", p, db (bS)); CHECK (db (cS) > -45.0, "preset %d: no surround in Canopy mode (%.1f dB)", p, db (cS)); }
    }
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
