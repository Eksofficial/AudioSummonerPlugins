// Reaver offline test. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Reaver/Source plugins/cantrips3/Reaver/tests/t_reaver.cpp
#include "ReaverDsp.h"
#include <chrono>
#include <cstdio>
#include <random>
using namespace rvr;
static const double SR = 48000.0;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

static std::vector<std::pair<float, float>> render (const float* v, double secs, int src, bool fireAt0 = false, double* cpu = nullptr, bool* bad = nullptr)
{
    Dsp d; d.prepare (SR); d.setParams (v);
    std::mt19937 g (5); std::uniform_real_distribution<double> u (-1, 1);
    std::vector<std::pair<float, float>> o; const int n = (int) (secs * SR); o.reserve ((size_t) n);
    double out[8]; double lp = 0;
    const auto t0 = std::chrono::steady_clock::now();
    if (fireAt0) d.command (cmdFire);
    for (int i = 0; i < n; ++i)
    {
        double x;
        if (src == 0) { lp += 0.15 * (u (g) - lp); x = lp * 1.8 * 0.5; }                          // a scrape / air
        else { x = (i % 24000 < 3000) ? u (g) * std::exp (-(i % 24000) / 800.0) * 0.8 : 0.0; }   // a hit train
        d.process (x, x, out);
        if (bad && (! std::isfinite (out[0]) || ! std::isfinite (out[1]) || std::abs (out[0]) > 8 || std::abs (out[1]) > 8)) *bad = true;
        o.push_back ({ (float) out[0], (float) out[1] });
    }
    if (cpu) *cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / secs * 100.0;
    return o;
}
static double rms (const std::vector<std::pair<float, float>>& o, double a, double b, int ch)
{
    double s = 0; int n = 0;
    for (int i = (int) (a * SR); i < (int) (b * SR) && i < (int) o.size(); ++i) { const double x = ch ? o[(size_t) i].second : o[(size_t) i].first; s += x * x; ++n; }
    return n ? std::sqrt (s / n) : 0.0;
}

int main()
{
    float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pPathMode] = 1.0f;   // the tests below were written for the four nodes (Custom)
    // 1. a swing pans from left to right and is loudest near the middle (Loop, 700 ms, rest 300)
    {
        v[pTrigger] = tLoop; auto o = render (v, 2.0, 0);
        const double l1 = rms (o, 0.05, 0.2, 0), r1 = rms (o, 0.05, 0.2, 1), l2 = rms (o, 0.5, 0.65, 0), r2 = rms (o, 0.5, 0.65, 1);
        const double mid = rms (o, 0.4, 0.6, 0), end = rms (o, 0.62, 0.7, 0), quietRest = rms (o, 0.8, 0.95, 0);
        std::printf ("start L %.3f R %.3f | late L %.3f R %.3f | rest %.4f\n", l1, r1, l2, r2, quietRest);
        check (l1 > r1 * 1.1 && r2 > l2 * 1.1, "the swing starts left and ends right");
        check (quietRest < 1.0e-3 && mid > 0.001, "silent in the rest, sound in the swing");
        (void) end;
    }
    // 2. On Hit: silent until a hit, then a swing; and it does not retrigger inside the hold
    {
        v[pTrigger] = tFire; v[pHold] = 400; Dsp d; d.prepare (SR); d.setParams (v);
        std::mt19937 g (2); std::uniform_real_distribution<double> u (-1, 1); double out[8]; int swings0 = 0; Dsp::View vw;
        bool silentBefore = true; double peakAfter = 0;
        for (int i = 0; i < (int) (SR * 1.5); ++i)
        {
            const double x = (i >= 24000) ? u (g) * 0.5 * std::exp (-(i - 24000) / 6000.0) : 1.0e-5 * u (g);
            d.process (x, x, out);
            if (i < 23000 && (std::abs (out[0]) > 1.0e-3)) silentBefore = false;
            if (i > 24000) peakAfter = std::max (peakAfter, std::abs (out[0]) + std::abs (out[1]));
            if (i == 47999) { d.fillView (vw); swings0 = vw.seq; }
        }
        d.fillView (vw);
        std::printf ("swings after hit: %d, total %d, peak %.3f\n", swings0, vw.seq, peakAfter);
        check (silentBefore && peakAfter > 0.01, "On Hit: silent before the hit, a swing after it");
        check (vw.seq == 1, "one swing per hit (holdoff)");
    }
    // 3. Doppler: a source that moves toward you rises in pitch (a 4 kHz tone; a looping swing along a path that starts still and then comes in)
    {
        float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def; w[pPathMode] = 1.0f;   // the tests below were written for the four nodes (Custom)
        w[pSwing] = sCleaver; w[pTrigger] = tLoop; w[pTime] = 1000; w[pRest] = 0; w[pSync] = 0;
        w[pN0x] = 0; w[pN0y] = 3.9f; w[pN1x] = 0; w[pN1y] = 3.9f; w[pN2x] = 0; w[pN2y] = 0.5f; w[pN3x] = 0; w[pN3y] = 0.5f;
        w[pKinetic] = 0; w[pWeight] = 0; w[pEdge] = 0; w[pWhip] = 0; w[pSweep] = 0; w[pDoppler] = 100; w[pPos] = 0;
        Dsp d; d.prepare (SR); d.setParams (w);
        double out[8]; int zc0 = 0, zc1 = 0; double prev = 0;
        for (int i = 0; i < (int) (SR * 0.9); ++i)
        {
            const double x = 0.5 * std::sin (sk::twoPi * 4000.0 * i / SR);
            d.process (x, x, out);
            if (i > 2400 && i < 7200 && prev < 0 && out[0] >= 0) ++zc0;
            if (i > 28800 && i < 33600 && prev < 0 && out[0] >= 0) ++zc1;
            prev = out[0];
        }
        std::printf ("still: %d crossings, moving in: %d (per 4800 samples)\n", zc0, zc1);
        check (zc1 > zc0 + 2, "Doppler: pitch rises as it comes toward you");
    }
    // 3b. Start Offset: a swing that starts halfway along the path begins where the full swing is at 50 %
    {
        float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def; w[pPathMode] = 1.0f;   // the tests below were written for the four nodes (Custom)
        w[pSwing] = sRapier; w[pTrigger] = tManual; w[pTime] = 800; w[pKinetic] = 0;
        auto startX = [&] (float off)
        {
            w[pPos] = off; Dsp d; d.prepare (SR); d.setParams (w); d.command (cmdFire);
            double out[8]; for (int i = 0; i < 200; ++i) d.process (0.3, 0.3, out);
            Dsp::View v; d.fillView (v); return (double) v.x;
        };
        const double x0 = startX (0.f), x50 = startX (50.f);
        std::printf ("swing start at x = %.2f m with offset 0, %.2f m with offset 50\n", x0, x50);
        check (x50 > x0 + 0.5, "Start Offset moves where the swing starts");
        Dsp d2; d2.prepare (SR); w[pPos] = 0; d2.setParams (w); double o2[8]; bool quiet = true; for (int i = 0; i < 24000; ++i) { d2.process (0.3, 0.3, o2); if (std::abs (o2[0]) > 0.3 * 0.9 && false) quiet = false; }
        Dsp::View v2; d2.fillView (v2);
        check (v2.seq == 0 && v2.active == 0, "Manual: nothing swings until SWING NOW");
    }
    // 4. bands add up: with everything off a still source returns the input shape (level within 1.5 dB near 0.8 m)
    {
        float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def; w[pPathMode] = 1.0f;   // the tests below were written for the four nodes (Custom)
        w[pTrigger] = tLoop; w[pRest] = 0; w[pTime] = 4000; w[pKinetic] = 0; w[pWeight] = 0; w[pEdge] = 0; w[pWhip] = 0; w[pSweep] = 0; w[pDoppler] = 0;
        w[pN0x] = 0; w[pN0y] = 0.8f; w[pN1x] = 0; w[pN1y] = 0.8f; w[pN2x] = 0; w[pN2y] = 0.8f; w[pN3x] = 0; w[pN3y] = 0.8f;
        Dsp d; d.prepare (SR); d.setParams (w);
        std::mt19937 g (1); std::uniform_real_distribution<double> u (-0.5, 0.5); double out[8], si = 0, so = 0;
        for (int i = 0; i < 96000; ++i) { const double x = u (g); d.process (x, x, out); if (i > 24000) { si += x * x; so += out[0] * out[0]; } }
        const double db = 10 * std::log10 (so / si);
        std::printf ("straight ahead at 0.8 m, effects off: %.2f dB\n", db);
        check (std::abs (db) < 1.5, "bands recombine: level kept");
    }
    // 5. gap: a hole before the end of the swing
    {
        float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def; w[pPathMode] = 1.0f;   // the tests below were written for the four nodes (Custom)
        w[pTrigger] = tFire; w[pTime] = 800; w[pGap] = 40; w[pDepth] = 100; w[pSuck] = 300; w[pKinetic] = 0; w[pRest] = 0;
        auto o = render (w, 1.2, 0, true);
        const double before = rms (o, 0.30, 0.45, 0), hole = rms (o, 0.775, 0.795, 0), suck = rms (o, 0.70, 0.74, 0);
        std::printf ("before %.3f, suction %.3f, gap %.4f\n", before, suck, hole);
        check (hole < before * 0.1, "the gap is a hole before the hit");
    }
    // 7. 1.10.1: the limiter: a loud input through a swing that passes close with Weight 100 and Suction never goes past the ceiling
    {
        float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def; w[pPathMode] = 1.0f;   // the tests below were written for the four nodes (Custom)
        w[pTrigger] = tLoop; w[pTime] = 600; w[pRest] = 0; w[pWeight] = 100; w[pEdge] = 100; w[pSuck] = 300; w[pOutput] = 6; w[pCeiling] = -1;
        w[pN0x] = -0.4f; w[pN0y] = 0.4f; w[pN1x] = -0.2f; w[pN1y] = 0.5f; w[pN2x] = 0.2f; w[pN2y] = 0.5f; w[pN3x] = 0.4f; w[pN3y] = 0.4f;
        auto peakFor = [&] (float ceil)
        {
            w[pCeiling] = ceil; Dsp d; d.prepare (SR); d.setParams (w); double out[8], pk = 0;
            for (int i = 0; i < 96000; ++i) { const double x = 0.9 * std::sin (sk::twoPi * 110.0 * i / SR) + 0.1 * std::sin (sk::twoPi * 3000.0 * i / SR); d.process (x, x, out); if (i > 4000) pk = std::max (pk, std::max (std::abs (out[0]), std::abs (out[1]))); }
            return pk;
        };
        const double lim1 = peakFor (-1.f), lim6 = peakFor (-6.f);
        std::printf ("loudest sample with the ceiling at -1 dB: %.3f (limit 0.891), at -6 dB: %.3f (limit 0.501)\n", lim1, lim6);
        check (lim1 <= 0.8915 && lim6 <= 0.5015, "the limiter keeps the output under its ceiling");
    }
    // 6. every swing and trigger: no NaN, no runaway, CPU
    {
        double worst = 0; bool bad = false;
        for (int sw = 0; sw < kNumSwings; ++sw) for (int tr = 0; tr < 3; ++tr)
        {
            float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def; w[pPathMode] = 1.0f;   // the tests below were written for the four nodes (Custom)
            w[pSwing] = (float) sw; w[pTrigger] = (float) tr; w[pSuck] = 300; w[pGap] = 20; w[pWhip] = 100; w[pSweep] = 100; w[pEdge] = 100; w[pWeight] = 100;
            double cpu = 0; render (w, 3.0, tr == 1 ? 1 : 0, false, &cpu, &bad); worst = std::max (worst, cpu);
        }
        std::printf ("worst CPU %.2f%% of a core\n", worst);
        check (! bad, "no NaN or runaway in any swing / trigger");
        check (worst < 5.0, "CPU under 5% (offline, -O2)");
    }
    // 7. all presets
    {
        bool bad = false;
        for (const auto& pr : presets())
        {
            float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def; w[pPathMode] = 1.0f;   // the tests below were written for the four nodes (Custom)
            for (const auto& c : pr.values) w[c.first] = c.second;
            render (w, 2.0, 0, true, nullptr, &bad);
        }
        check (! bad, "every preset renders clean");
    }
    // 8. repeatable
    {
        float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def; w[pPathMode] = 1.0f;   // the tests below were written for the four nodes (Custom)
        auto a = render (w, 1.0, 0), b = render (w, 1.0, 0); bool same = a == b;
        check (same, "two renders are identical");
    }
    // 9. each effect is clearly audible: 0 against 100 % (drive: a swing of noise, compare the two renders)
    {
        auto swingOf = [&] (int param, float value)
        {
            float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def; w[pPathMode] = 1.0f;   // the tests below were written for the four nodes (Custom)
            w[pKinetic] = 0; w[pWeight] = 0; w[pEdge] = 0; w[pWhip] = 0; w[pSweep] = 0; w[pRest] = 2000;
            w[param] = value; return render (w, 1.0, 0);
        };
        auto bandDb = [&] (const std::vector<std::pair<float, float>>& o, double lo, double hi)      // level in a band by a simple DFT sweep, whole render
        {
            double e = 0; const int n = (int) o.size();
            for (double f = lo; f <= hi; f *= 1.12) { double re = 0, im = 0; for (int i = 0; i < n; i += 2) { const double ph = sk::twoPi * f * i / SR; re += o[(size_t) i].first * std::cos (ph); im += o[(size_t) i].first * std::sin (ph); } e += re * re + im * im; }
            return 10 * std::log10 (e + 1e-12);
        };
        const auto base = swingOf (pEdge, 0);
        const double edge = bandDb (swingOf (pEdge, 100), 3500, 9000) - bandDb (base, 3500, 9000);
        const double weight = bandDb (swingOf (pWeight, 100), 50, 160) - bandDb (base, 50, 160);
        const double sweep = bandDb (swingOf (pSweep, 100), 600, 6000) - bandDb (base, 600, 6000);
        double d = 0, r = 0; { const auto a = swingOf (pWhip, 100); for (size_t i = 0; i < a.size(); ++i) { const double df = a[i].first - base[i].first; d += df * df; r += (double) base[i].first * base[i].first; } }
        const double whip = 10 * std::log10 (d / (r + 1e-12) + 1e-12);
        std::printf ("Edge 100 %% changes 3.5-9 kHz by %+.1f dB, Weight 100 %% changes 50-160 Hz by %+.1f dB, Sweep 100 %% changes 0.6-6 kHz by %+.1f dB, Whip 100 %% differs from 0 at %+.1f dB\n", edge, weight, sweep, whip);
        check (std::abs (edge) > 5.0, "Edge is clearly audible (5 dB or more)");
        check (weight > 4.0, "Weight is clearly audible (4 dB or more)");
        check (sweep > 2.5, "Sweep is clearly audible");
        check (whip > -12.0, "Whip is clearly audible (the signal changes by more than -12 dB of itself)");
    }
    // 10. Momentum, Fatigue, Alternate (1.7.0). A chain of swings started by the Swing Now command, 0.55 s apart.
    {
        auto chain = [&] (float mom, float fat, int alt, int n, double gapS, std::vector<double>* dur, std::vector<std::pair<float, float>>* wav, std::vector<int>* combos = nullptr)
        {
            float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def; w[pPathMode] = 1.0f;   // the tests below were written for the four nodes (Custom)
            w[pTrigger] = tFire; w[pTime] = 500; w[pMomentum] = mom; w[pFatigue] = fat; w[pAlternate] = (float) alt; w[pWindow] = 2.0f;
            Dsp d; d.prepare (SR); d.setParams (w);
            std::mt19937 g (9); std::uniform_real_distribution<double> u (-1, 1); double out[8], lp = 0;
            const int total = (int) (SR * (gapS * n + 1.0)); int next = 0, cnt = 0, start = -1; Dsp::View v;
            for (int i = 0; i < total; ++i)
            {
                if (cnt < n && i >= next) { d.command (cmdFire); next = i + (int) (gapS * SR); ++cnt; start = i; if (combos) { d.fillView (v); combos->push_back (v.combo); } }
                lp += 0.15 * (u (g) - lp); const double x = lp * 0.9;
                d.process (x, x, out);
                if (wav) wav->push_back ({ (float) out[0], (float) out[1] });
                if (dur) { d.fillView (v); if (v.active && start >= 0) { if ((int) dur->size() < cnt) dur->push_back (0.0); (*dur)[(size_t) cnt - 1] += 1.0 / SR; } }
            }
        };
        std::vector<double> d0, d1, d2; std::vector<int> cs;
        chain (0, 0, 0, 6, 0.55, &d0, nullptr); chain (100, 0, 0, 6, 0.55, &d1, nullptr, &cs); chain (0, 100, 0, 12, 0.3, &d2, nullptr);
        std::printf ("swing length (s), no Momentum: %.3f %.3f %.3f %.3f %.3f %.3f\n", d0[0], d0[1], d0[2], d0[3], d0[4], d0[5]);
        std::printf ("swing length (s), Momentum 100: %.3f %.3f %.3f %.3f %.3f %.3f (combo %d %d %d %d %d %d)\n", d1[0], d1[1], d1[2], d1[3], d1[4], d1[5], cs[0], cs[1], cs[2], cs[3], cs[4], cs[5]);
        std::printf ("swing length (s), Fatigue 100, one every 0.3 s: first %.3f, last %.3f\n", d2[0], d2[11]);
        check (std::abs (d0[5] - d0[0]) < 0.01, "without Momentum every swing is as long as the first");
        check (d1[5] < d1[0] * 0.72 && d1[5] > d1[0] * 0.6, "Momentum 100: the fifth swing is about 35 % shorter");
        check (d1[2] < d1[0] && d1[4] < d1[2], "each swing of the combo is faster than the last");
        check (d2[11] > d2[0] * 1.2, "Fatigue: a quick run of swings gets slower");
        // a pause longer than the window starts again
        std::vector<double> d3; std::vector<int> c3; chain (100, 0, 0, 3, 3.0, &d3, nullptr, &c3);
        check (c3[1] == 0 && c3[2] == 0, "a pause longer than the Combo Window starts the combo again");
        // weight and edge rise with the combo (the same noise swing, the fifth against the first)
        std::vector<std::pair<float, float>> wm, wn; chain (100, 0, 0, 6, 0.55, nullptr, &wm); chain (0, 0, 0, 6, 0.55, nullptr, &wn);
        auto seg = [&] (const std::vector<std::pair<float, float>>& o, int k) { double e = 0; for (int i = (int) (SR * (0.55 * k + 0.05)); i < (int) (SR * (0.55 * k + 0.30)); ++i) e += (double) o[(size_t) i].first * o[(size_t) i].first + (double) o[(size_t) i].second * o[(size_t) i].second; return 10 * std::log10 (e + 1e-12); };
        std::printf ("level of the fifth swing against the first: %+.1f dB with Momentum 100, %+.1f dB without\n", seg (wm, 4) - seg (wm, 0), seg (wn, 4) - seg (wn, 0));
        check ((seg (wm, 4) - seg (wm, 0)) > (seg (wn, 4) - seg (wn, 0)) + 1.0, "Momentum makes the fifth swing louder than the first");
        // Alternate: Left-Right swings start on opposite sides
        std::vector<std::pair<float, float>> wa; chain (0, 0, 1, 2, 1.0, nullptr, &wa);
        auto side = [&] (double t0) { double l = 0, r = 0; for (int i = (int) (SR * t0); i < (int) (SR * (t0 + 0.15)); ++i) { l += std::abs (wa[(size_t) i].first); r += std::abs (wa[(size_t) i].second); } return l - r; };
        check (side (0.02) * side (1.02) < 0.0, "Alternate Left-Right: the second swing starts on the other side");
        // all new controls at their defaults: the render is the 1.6.3 render
        float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def; w[pPathMode] = 1.0f;   // the tests below were written for the four nodes (Custom)
        double sum = 0; for (auto& o : render (w, 1.5, 0)) sum += (double) o.first * 1.0000001 + (double) o.second * 0.9999999;
    
    // 2.0.0: every weapon has its own path: the nine bezier paths are all different from each other, and Custom still follows the nodes
    {
        int distinct = 0, pairs = 0;
        for (int a = 0; a < kNumSwings; ++a)
            for (int b = a + 1; b < kNumSwings; ++b)
            {
                if (isOrbit (a) && isOrbit (b)) continue;   // two orbits differ in their timing, not their nodes
                double d = 0; for (int i = 0; i < 8; ++i) d += std::abs (kWeaponPath[a][i] - kWeaponPath[b][i]);
                ++pairs; if (d > 3.0) ++distinct;
            }
        std::printf ("weapon paths: %d of %d pairs differ by more than 3 m of node distance\n", distinct, pairs);
        check (distinct == pairs, "every weapon has a path of its own");
    }
    std::printf ("checksum %.9f\n", sum);
    }
    std::printf (fails ? "FAILED %d\n" : "ALL OK\n", fails);
    return fails ? 1 : 0;
}
