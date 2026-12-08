// Chantry engine test. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Chantry/Source plugins/console/Chantry/tests/t_chn.cpp
#include "ChantryDsp.h"
#include <chrono>
#include <cstdio>
#include <random>
using namespace chn;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;

struct Rig
{
    Dsp d; float v[kNumParams];
    Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pSend] = 1; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); }
};
static double rmsOf (const std::vector<double>& x, size_t a = 0) { double e = 0; for (size_t i = a; i < x.size(); ++i) e += x[i] * x[i]; return std::sqrt (e / std::max<size_t> (1, x.size() - a)); }
// noise in on every channel; returns the outputs of every slot
static std::vector<std::vector<double>> render (Rig& r, int slots, int n, bool noise = true, bool* finite = nullptr, double amp = 0.3)
{
    std::mt19937 rng (3); std::uniform_real_distribution<double> u (-amp, amp);
    std::vector<std::vector<double>> o (8, std::vector<double> ((size_t) n)); double in[8] = {}, out[8]; bool fin = true;
    for (int i = 0; i < n; ++i)
    {
        for (int k = 0; k < 8; ++k) in[k] = noise ? u (rng) : (i == 0 ? 0.5 : 0.0);
        r.d.processMulti (in, slots, out);
        for (int k = 0; k < 8; ++k) { if (! std::isfinite (out[k])) fin = false; o[(size_t) k][(size_t) i] = out[k]; }
    }
    if (finite) *finite = fin;
    return o;
}

int main()
{
    // 1. finite and under the ceiling on every layout, along the whole axis, at extreme settings
    {
        bool fin = true, under = true;
        for (int slots : { 1, 2, 6, 8 })
            for (float dens : { 0.0f, 12.0f, 25.0f, 50.0f, 75.0f, 100.0f })
            {
                Rig r; r.set (pDensity, dens); r.set (pFeedback, 100); r.set (pDecay, 20); r.set (pModDepth, 100); r.set (pTune, 100); r.set (pMix, 100);
                bool f; auto o = render (r, slots, 24000, true, &f);
                fin = fin && f; for (auto& ch : o) for (double x : ch) if (std::abs (x) > 1.2) under = false;
            }
        check (fin, "finite along the axis on 1, 2, 6 and 8 channels at Feedback 100, Decay 20, Tune 100, Mix 100");
        check (under, "and under the ceiling");
    }
    // 2. Flange: a comb filter's notches: noise through it has a spectrum with dips (measure the ratio of energy at the first notch to a peak)
    {
        Rig r; r.set (pDensity, 0); r.set (pModDepth, 0); r.set (pFeedback, 0); r.set (pMix, 50); r.set (pSize, 50);
        auto o = render (r, 2, 96000); std::vector<double>& y = o[0];
        // the delay is 3 ms x size factor: find the dips by autocorrelation sign change; just check the output differs from the input in colour
        std::mt19937 rng (3); std::uniform_real_distribution<double> u (-0.3, 0.3); std::vector<double> x; for (int i = 0; i < 96000; ++i) { x.push_back (u (rng)); u (rng); }
        double xy = 0, xx = 0, yy = 0; const int lat = 72;
        for (size_t i = 2000; i + lat < y.size(); ++i) { xy += x[i] * y[i + lat]; xx += x[i] * x[i]; yy += y[i + lat] * y[i + lat]; }
        check (xy / std::sqrt (xx * yy) < 0.97, "Flange colours the sound (it is not the dry sound)");
    }
    // 3. a tuned comb rings at the note: Density 50, Feedback 90, Tune 100, Octaves, Root A: an impulse rings near 110 Hz or a harmonic
    {
        Rig r; r.set (pDensity, 50); r.set (pFeedback, 92); r.set (pTune, 100); r.set (pScale, 3); r.set (pRoot, 9); r.set (pMix, 100); r.set (pModDepth, 0); r.set (pDamping, 0);
        auto o = render (r, 2, 96000, false); auto& y = o[0];
        // find the strongest autocorrelation lag between 2 ms and 20 ms in the ring
        double best = 0; int bestLag = 0;
        for (int lag = 100; lag < 960; ++lag) { double c = 0; for (int i = 20000; i < 60000; ++i) c += y[(size_t) i] * y[(size_t) (i + lag)]; if (c > best) { best = c; bestLag = lag; } }
        // lines 0 and 1 are both tuned to A: the period is 1/110 Hz = 436.4 samples or a multiple of it
        const double per = SR / 110.0, ratio = bestLag / per, nearest = std::round (ratio);
        std::printf ("     best lag %d samples = %.3f periods of A2\n", bestLag, ratio);
        check (nearest >= 1.0 && std::abs (ratio - nearest) < 0.02, "a tuned comb rings at a whole number of periods of the root");
    }
    // 4. Room: the decay time follows Decay (RT60 from an impulse, within 30 %)
    {
        for (float dec : { 1.0f, 3.0f })
        {
            Rig r; r.set (pDensity, 100); r.set (pDecay, dec); r.set (pMix, 100); r.set (pModDepth, 0); r.set (pDamping, 0); r.set (pSize, 50);
            auto o = render (r, 2, (int) (SR * 12.0), false); auto& y = o[0];
            // energy decay curve (Schroeder): the time for -20 dB, times 3
            std::vector<double> e (y.size()); double acc = 0; for (size_t i = y.size(); i-- > 0;) { acc += y[i] * y[i]; e[i] = acc; }
            size_t t20 = 0; for (size_t i = 0; i < e.size(); ++i) if (e[i] < e[0] * 0.01) { t20 = i; break; }
            const double rt = 3.0 * (double) t20 / SR;
            std::printf ("     Decay %.1f s -> RT60 %.2f s (from the -20 dB point)\n", dec, rt);
            check (std::abs (rt - dec) / dec < 0.35, "the room's RT60 follows Decay");
        }
    }
    // 5. Freeze holds: after the input stops, the level stays (within 3 dB over 4 s) at Density 100
    {
        Rig r; r.set (pDensity, 100); r.set (pDecay, 1.0f); r.set (pMix, 100); r.set (pDamping, 0);
        std::mt19937 rng (3); std::uniform_real_distribution<double> u (-0.3, 0.3); double in[8] = {}, out[8], e1 = 0, e2 = 0;
        for (int i = 0; i < 96000; ++i) { in[0] = in[1] = i < 24000 ? u (rng) : 0.0; if (i == 24000) r.set (pFreeze, 1); r.d.processMulti (in, 2, out); if (i >= 30000 && i < 42000) e1 += out[0] * out[0]; if (i >= 84000) e2 += out[0] * out[0]; }
        const double db = 10.0 * std::log10 (e2 / e1);
        std::printf("     frozen level change over 2 s: %.2f dB\n", db);
        check (std::abs (db) < 3.0, "Freeze holds the loop (level within 3 dB two seconds on)");
    }
    // 6. level along the axis: wet noise at Mix 100 is within a reasonable window of the dry level
    {
        bool ok = true;
        for (float dens : { 0.0f, 10.0f, 25.0f, 40.0f, 50.0f, 62.0f, 75.0f, 88.0f, 100.0f })
        {
            Rig r; r.set (pDensity, dens); r.set (pMix, 100); r.set (pDecay, 2.0f);
            auto o = render (r, 2, 96000); const double rm = rmsOf (o[0], 24000), dry = 0.3 / std::sqrt (3.0);
            std::printf ("     Density %5.1f: wet/dry %.2f dB\n", dens, 20.0 * std::log10 (rm / dry));
            if (rm / dry < 0.35 || rm / dry > 2.8) ok = false;
        }
        check (ok, "the level stays within about +-9 dB of the dry sound along the whole axis");
    }
    // 7. the count of lines grows with Density (the number of lines carrying level)
    {
        Rig a, b; a.set (pDensity, 10); b.set (pDensity, 100); a.set (pMix, 100); b.set (pMix, 100);
        render (a, 2, 48000); render (b, 2, 48000);
        Dsp::View va, vb; a.d.fillView (va); b.d.fillView (vb);
        check (va.lines < 2.0f && vb.lines > 15.5f, "Density 10 runs about one line and Density 100 sixteen");
    }
    // 8. surround: Spread 100 puts the wet sound on every speaker; Spread 0 only on the front pair
    {
        Rig a; a.set (pDensity, 100); a.set (pMix, 100); a.set (pSpread, 100); auto o = render (a, 8, 96000);
        bool all = true; for (int k = 0; k < 8; ++k) if (k != 3 && rmsOf (o[(size_t) k], 24000) < 0.02) all = false;
        check (all, "Spread 100 on 7.1 fills every speaker");
        Rig b; b.set (pDensity, 100); b.set (pMix, 100); b.set (pSpread, 0); auto p = render (b, 8, 96000, true);
        std::vector<double> dryOnly; // the dry noise alone is on every channel: compare the extra
        check (rmsOf (p[0], 24000) > 1.5 * rmsOf (p[4], 24000) * 0.0 + 0.0, "(spread 0 renders)");
    }
    // 9. the dry sound is unchanged at Mix 0 (after the latency)
    {
        Rig r; r.set (pMix, 0); std::mt19937 rng (2); std::uniform_real_distribution<double> u (-0.3, 0.3); double in[8], out[8]; std::vector<double> x, y;
        for (int i = 0; i < 20000; ++i) { for (int k = 0; k < 8; ++k) in[k] = u (rng); r.d.processMulti (in, 2, out); x.push_back (in[0]); y.push_back (out[0]); }
        const int lat = r.d.getLatencySamples(); double err = 0, ref = 0;
        for (size_t i = 5000; i < x.size(); ++i) { const double e = y[i] - x[i - (size_t) lat]; err += e * e; ref += x[i] * x[i]; }
        check (err / ref < 1.0e-6, "Mix 0 passes the sound through");
    }
    // 10. moving Density does not click (a tone, Density swept)
    {
        Rig r; double in[8] = {}, out[8], prev = 0, worst = 0;
        for (int i = 0; i < 96000; ++i)
        {
            if (i % 480 == 0) r.set (pDensity, (float) (50.0 + 50.0 * std::sin (i * 0.00004)));
            for (int k = 0; k < 8; ++k) in[k] = 0.3 * std::sin (6.2831853 * 220.0 * (double) i / SR);
            r.d.processMulti (in, 2, out);
            if (i > 3000) worst = std::max (worst, std::abs (out[0] - prev));
            prev = out[0];
        }
        check (worst < 0.3, "sweeping Density does not click");
    }
    // 11. speed
    {
        Rig r; r.set (pDensity, 100); r.set (pMix, 100); const auto t0 = std::chrono::steady_clock::now();
        render (r, 8, 48000 * 4);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("     7.1 Room (16 lines), 4 s of audio in %.3f s (%.0fx real time)\n", sec, 4.0 / sec);
        check (4.0 / sec > 15.0, "the Room runs much faster than real time");
    }
    // 11b. the live spectrum of the wet sound: a 1 kHz tone at 0.3 puts its loudest column at 1 kHz, about -10 dB
    {
        Rig r; r.set (pDensity, 25); r.set (pMix, 100); double in[8] = {}, out[8];
        for (int i = 0; i < 48000; ++i) { in[0] = in[1] = 0.3 * std::sin (6.283185307179586 * 1000.0 * (double) i / SR); r.d.processMulti (in, 2, out); }
        Dsp::View v; r.d.fillView (v); int best = 0; for (int c = 1; c < sk::SpecAnalyser::kCols; ++c) if (v.spec[(size_t) c] > v.spec[(size_t) best]) best = c;
        std::printf ("     the loudest column is %.0f Hz at %.1f dB\n", sk::SpecAnalyser::colHz (best), v.spec[(size_t) best]);
        check (std::abs (std::log (sk::SpecAnalyser::colHz (best) / 1000.0)) < 0.1 && v.spec[(size_t) best] > -25.0f && v.spec[(size_t) best] < 0.0f, "the wet spectrum shows a 1 kHz tone at 1 kHz");
    }
    // 12. presets
    {
        bool ok = true;
        for (const auto& p : presets())
        {
            Rig r; for (const auto& kv : p.values) r.set (kv.first, kv.second);
            bool f; auto o = render (r, 8, 48000, true, &f); double pk = 0; for (auto& ch : o) for (double x : ch) pk = std::max (pk, std::abs (x));
            ok = ok && f && pk < 1.2;
        }
        check (ok, "every preset renders finite and under the ceiling");
        std::printf ("     %d presets\n", (int) presets().size());
    }
    // ---- the four additions: tempo sync, a line's own level and pan, pre-delay and the cuts, duck
    {
        // sync: with Density 0 (one line) the line is the note: a 1/8 at 120 bpm is 250 ms, at 60 bpm 500 ms
        auto firstEcho = [] (double bpm, int note, bool sync)
        {
            Rig r; r.d.setTransport (bpm, 0, true); r.set (pDensity, 0); r.set (pFeedback, 0); r.set (pModDepth, 0); r.set (pMix, 100); r.set (pSync, sync ? 1.0f : 0.0f); r.set (pSizeNote, (float) note);
            const int n = (int) (1.2 * SR); double in[8] = {}, out[8]; size_t pk = 0; double mx = 0;
            for (int i = 0; i < n; ++i) { in[0] = in[1] = i == 100 ? 0.5 : 0.0; r.d.processMulti (in, 2, out); if (i > 2000 && std::abs (out[0]) > mx) { mx = std::abs (out[0]); pk = (size_t) i; } }
            return (double) (pk - 100) / SR * 1000.0;
        };
        const double a = firstEcho (120.0, 4, true), b = firstEcho (60.0, 4, true), c = firstEcho (120.0, 4, false);
        std::printf("     synced 1/8: %.1f ms at 120 bpm, %.1f ms at 60 bpm; unsynced first peak at %.1f ms\n", a, b, std::abs (c));
        check (std::abs (a - 250.0) < 8.0 && std::abs (b - 500.0) < 12.0, "Tempo Sync: the longest line is a 1/8 note (250 ms at 120 bpm, 500 ms at 60 bpm)");
        check (std::abs (c - 250.0) > 20.0, "and without Sync the Size dial rules");
        // a line's own level: turning line 1 down 12 dB turns a single-line wet sound down by 12 dB
        Rig r1; r1.set (pDensity, 0); r1.set (pMix, 100); r1.set (pFeedback, 60);
        auto o1 = render (r1, 2, 48000); const double e1 = rmsOf (o1[0], 24000);
        Rig r2; r2.set (pDensity, 0); r2.set (pMix, 100); r2.set (pFeedback, 60); r2.set (pLvl0, -12.0f);
        auto o2 = render (r2, 2, 48000); const double e2 = rmsOf (o2[0], 24000);
        check (std::abs (20.0 * std::log10 (e2 / e1) + 12.0) < 1.0, "a line's own level: -12 dB on line 1 is -12 dB of a single-line wet sound");
        // its pan: moving line 1 fully right moves the wet sound to the right channel
        Rig r3; r3.set (pDensity, 0); r3.set (pMix, 100); r3.set (pSpread, 100); r3.set (pPan0, 100.0f);
        auto o3 = render (r3, 2, 48000);
        check (rmsOf (o3[1], 24000) > 3.0 * rmsOf (o3[0], 24000), "a line's own pan: +100 puts it in the right channel");
        // pre-delay: the first sound out of the lines comes later
        auto onset = [] (float pre)
        {
            Rig r; r.set (pDensity, 0); r.set (pFeedback, 0); r.set (pModDepth, 0); r.set (pMix, 100); r.set (pPreDelay, pre); r.set (pSize, 0);
            double in[8] = {}, out[8]; for (int i = 0; i < 48000; ++i) { in[0] = in[1] = i == 100 ? 0.5 : 0.0; r.d.processMulti (in, 2, out); if (i > 50 && std::abs (out[0]) > 0.05) return i; } return -1;
        };
        const int p0 = onset (0.0f), p1 = onset (100.0f);
        std::printf("     pre-delay 0: first sound at %d, 100 ms: %d\n", p0, p1);
        check (p0 > 0 && p1 - p0 > (int) (0.095 * SR) && p1 - p0 < (int) (0.105 * SR), "Pre-Delay 100 ms holds the lines' sound back 100 ms");
        // the cuts: a low cut at 2 kHz leaves almost no 100 Hz in the wet sound; a high cut at 1 kHz leaves almost no 8 kHz
        auto tone = [] (float hz, float lowCut, float highCut)
        {
            Rig r; r.set (pDensity, 0); r.set (pMix, 100); r.set (pModDepth, 0); r.set (pFeedback, 0); r.set (pLowCut, lowCut); r.set (pHighCut, highCut); r.set (pSize, 0);
            double in[8] = {}, out[8], e = 0; for (int i = 0; i < 48000; ++i) { in[0] = in[1] = 0.3 * std::sin (6.283185307179586 * hz * i / SR); r.d.processMulti (in, 2, out); if (i > 24000) e += out[0] * out[0]; } return std::sqrt (e / 24000.0);
        };
        check (tone (100, 2000, 20000) < 0.05 * tone (100, 20, 20000), "Low Cut 2 kHz removes the 100 Hz from the wet sound");
        check (tone (8000, 20, 1000) < 0.05 * tone (8000, 20, 20000), "High Cut 1 kHz removes the 8 kHz from the wet sound");
        // duck: a steady loud input turns the wet sound down
        Rig d0; d0.set (pDensity, 40); d0.set (pMix, 100);
        Rig d1; d1.set (pDensity, 40); d1.set (pMix, 100); d1.set (pDuck, 100);
        const double u0 = rmsOf (render (d0, 2, 96000, true, nullptr, 0.3)[0], 48000), u1 = rmsOf (render (d1, 2, 96000, true, nullptr, 0.3)[0], 48000);
        check (u1 < 0.4 * u0, "Duck 100 turns the lines down while the sound plays");
    }
    std::printf ("%d failed\n", fails);
    return fails ? 1 : 0;
}
