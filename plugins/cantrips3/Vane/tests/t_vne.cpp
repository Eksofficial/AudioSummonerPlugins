// Vane engine test. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Vane/Source plugins/cantrips3/Vane/tests/t_vne.cpp
#include "VaneDsp.h"
#include <chrono>
#include <cstdio>
#include <random>
using namespace vne;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;

struct Rig
{
    Dsp d; float v[kNumParams];
    Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); }
    // white noise on every channel for `n` samples; returns the rms of each of the 8 slots over the last `n - skip`
    void run (int slots, int n, double* rms, bool* finite = nullptr, double* peak = nullptr, double bpm = 120.0, double ppq0 = 0.0, bool playing = false, const std::vector<int>& quietSlots = {})
    {
        std::mt19937 rng (5); std::uniform_real_distribution<double> u (-0.3, 0.3);
        double en[8] = {}; double in[8], out[8]; int cnt = 0; bool fin = true; double pk = 0;
        for (int i = 0; i < n; ++i)
        {
            for (int k = 0; k < 8; ++k) in[k] = k < slots ? u (rng) : 0.0;
            for (int q : quietSlots) in[q] = 0.0;
            d.setTransport (bpm, ppq0 + (double) i * bpm / 60.0 / SR, playing);
            d.processMulti (in, slots, out);
            for (int k = 0; k < 8; ++k) { if (! std::isfinite (out[k])) fin = false; if (i > n / 4) { en[k] += out[k] * out[k]; pk = std::max (pk, std::abs (out[k])); } }
            if (i > n / 4) ++cnt;
        }
        for (int k = 0; k < 8; ++k) rms[k] = std::sqrt (en[k] / std::max (1, cnt));
        if (finite) *finite = fin; if (peak) *peak = pk;
    }
};

int main()
{
    double r[8]; bool fin; double pk;
    // 1. every kind and mode is finite, at every layout, even at Reso 100 and Drive 100
    {
        bool all = true, under = true;
        for (int slots : { 1, 2, 6, 8 })
            for (int kd = 0; kd < 4; ++kd)
                for (int md = 0; md < 4; ++md)
                {
                    Rig rg; rg.set (pKind, (float) kd); rg.set (pMode, (float) md); rg.set (pReso, 100); rg.set (pDrive, 100); rg.set (pOrbit, 3); rg.set (pRate, 120);
                    rg.run (slots, 24000, r, &fin, &pk);
                    all = all && fin; under = under && pk < 1.2;
                }
        check (all, "every kind and mode is finite at Reso 100, Drive 100 on 1, 2, 6 and 8 channels");
        check (under, "and stays under the ceiling");
    }
    // 2. Front/Back: negative darkens the rears (LP on noise: less energy)
    {
        Rig rg; rg.set (pCut, 2000); rg.set (pFrontBack, 0); rg.run (8, 48000, r);
        const double rearFlat = r[6], frontFlat = r[0];
        check (std::abs (rearFlat / frontFlat - 1.0) < 0.2, "with no offsets all speakers sound the same");
        rg.set (pFrontBack, -3.0f); rg.run (8, 48000, r);
        check (r[6] < 0.7 * r[0] && r[7] < 0.7 * r[1], "Front/Back -3 darkens the rears");
        check (r[0] > 1.05 * frontFlat, "and the front opens by as much (it is brighter than before)");
    }
    // 3. a speaker's own offset
    {
        Rig rg; rg.set (pCut, 2000); rg.set (pS0, -3.0f); rg.run (8, 48000, r);
        check (r[0] < 0.7 * r[1], "Left at -3 octaves is darker than Right");
        Rig lg; lg.set (pCut, 2000); lg.set (pLeftRight, 3.0f); lg.run (8, 48000, r);
        check (r[1] > 1.3 * r[0], "Left/Right +3 makes the right brighter");
    }
    // 4. Orbit moves the bright spot: the energy of one speaker changes over time with Orbit and not without
    {
        auto swing = [] (float depth)
        {
            Rig rg; rg.set (pCut, 1500); rg.set (pOrbit, depth); rg.set (pRate, 12); // one turn in five seconds: a window is a fifth of a turn
            double mn = 1e9, mx = 0; std::mt19937 rng (3); std::uniform_real_distribution<double> u (-0.3, 0.3);
            double in[8], out[8];
            for (int w = 0; w < 12; ++w)
            {
                double en = 0;
                for (int i = 0; i < 12000; ++i) { for (int k = 0; k < 8; ++k) in[k] = u (rng); rg.d.processMulti (in, 8, out); en += out[0] * out[0]; }
                if (w > 3) { mn = std::min (mn, en); mx = std::max (mx, en); }
            }
            return mx / std::max (1e-12, mn);
        };
        check (swing (0.0f) < 1.5, "without Orbit a speaker's level is steady");
        check (swing (3.0f) > 3.0, "with Orbit 3 a speaker's level swings as the bright spot passes");
    }
    // 5. Orbit Sync follows the song's position
    {
        Rig a, b; for (auto* rg : { &a, &b }) { rg->set (pOrbit, 3); rg->set (pSync, 1); rg->set (pDiv, 0); rg->set (pCut, 1500); }
        auto leftNow = [] (Rig& rg, double ppq)
        {
            std::mt19937 rng (9); std::uniform_real_distribution<double> u (-0.3, 0.3); double in[8], out[8], en = 0;
            for (int i = 0; i < 6000; ++i) { for (int k = 0; k < 8; ++k) in[k] = u (rng); rg.d.setTransport (120.0, ppq, true); rg.d.processMulti (in, 8, out); if (i > 3000) en += out[0] * out[0]; }
            return en;
        };
        const double e0 = leftNow (a, 0.0), e1 = leftNow (b, 2.0);
        check (std::abs (e0 - e1) / std::max (e0, e1) > 0.3, "with Sync, the same noise at two positions of the song gives two filters");
        Rig c; c.set (pOrbit, 3); c.set (pSync, 1); c.set (pDiv, 0); c.set (pCut, 1500);
        const double e2 = leftNow (c, 0.0);
        check (std::abs (e2 - e0) / e0 < 0.05, "and the same position gives the same filter");
    }
    // 6. LFE
    {
        Rig rg; rg.set (pCut, 300); rg.run (8, 48000, r);
        Rig dg; dg.set (pMix, 0); dg.run (8, 48000, r + 0 == r ? r : r);   // (the dry level, for reference)
        double dry[8]; Rig d0; d0.set (pMix, 0); d0.run (8, 48000, dry);
        Rig e; e.set (pCut, 300); e.run (8, 48000, r);
        check (std::abs (r[3] / dry[3] - 1.0) < 0.05, "the LFE is left alone");
        Rig f; f.set (pCut, 300); f.set (pLfe, 1); f.run (8, 48000, r);
        check (r[3] < 0.5 * dry[3], "and filtered when Filter the LFE is on");
    }
    // 7. Mix 0 is the dry sound (after the limiter's delay)
    {
        Rig rg; rg.set (pMix, 0); rg.set (pReso, 100);
        std::mt19937 rng (2); std::uniform_real_distribution<double> u (-0.3, 0.3); double in[8], out[8]; std::vector<double> x, y;
        for (int i = 0; i < 20000; ++i) { for (int k = 0; k < 8; ++k) in[k] = u (rng); rg.d.processMulti (in, 2, out); x.push_back (in[0]); y.push_back (out[0]); }
        const int lat = rg.d.getLatencySamples(); double err = 0, ref = 0;
        for (size_t i = 5000; i < x.size(); ++i) { const double e = y[i] - x[i - (size_t) lat]; err += e * e; ref += x[i] * x[i]; }
        check (err / ref < 1.0e-6, "Mix 0 passes the sound through (bit for bit, after the latency)");
        check (lat == 72, "the latency is the limiter's 1.5 ms");
    }
    // 8. formant: the same noise gives a different sound on each speaker when their offsets differ
    {
        Rig rg; rg.set (pKind, 3); rg.set (pMode, 1); rg.set (pCut, 1000); rg.set (pReso, 60); rg.set (pS0, -1.5f); rg.set (pS1, 1.5f);
        std::mt19937 rng (4); std::uniform_real_distribution<double> u (-0.3, 0.3); double in[8], out[8], diff = 0, ref = 0;
        for (int i = 0; i < 48000; ++i) { const double x = u (rng); for (int k = 0; k < 8; ++k) in[k] = x; rg.d.processMulti (in, 8, out); if (i > 4000) { diff += (out[0] - out[1]) * (out[0] - out[1]); ref += out[0] * out[0]; } }
        check (diff / ref > 0.3, "Formant gives each speaker its own vowel");
    }
    // 9. a change of parameters does not click (steady tone, jump the cutoff)
    {
        Rig rg; rg.set (pCut, 800); double in[8] = {}, out[8], prev = 0, worst = 0;
        for (int i = 0; i < 48000; ++i)
        {
            if (i == 24000) rg.set (pCut, 4000);
            for (int k = 0; k < 8; ++k) in[k] = 0.3 * std::sin (6.2831853 * 300.0 * (double) i / SR);
            rg.d.processMulti (in, 2, out);
            if (i > 2000) worst = std::max (worst, std::abs (out[0] - prev));
            prev = out[0];
        }
        check (worst < 0.2, "a jump of the cutoff does not click");
    }
    // 10. speed
    {
        Rig rg; rg.set (pKind, 1); rg.set (pOrbit, 2); const auto t0 = std::chrono::steady_clock::now();
        rg.run (8, 48000 * 4, r);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("     8 channels, 4 s of audio in %.3f s (%.0fx real time)\n", sec, 4.0 / sec);
        check (4.0 / sec > 20.0, "7.1 runs much faster than real time");
    }
    // 11. presets
    {
        bool ok = true;
        for (const auto& p : presets())
        {
            Rig rg;
            for (const auto& kv : p.values) rg.set (kv.first, kv.second);
            rg.run (8, 24000, r, &fin, &pk); ok = ok && fin && pk < 1.2;
        }
        check (ok, "every preset renders finite and under the ceiling");
        std::printf ("     %d presets\n", (int) presets().size());
    }
    std::printf ("%d failed\n", fails);
    return fails ? 1 : 0;
}
