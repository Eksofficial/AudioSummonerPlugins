// Vane audit test (1.24.0): every fix of the audit, on synthetic sound. Fails on 1.23.0.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Vane/Source plugins/console/Vane/tests/t_audit.cpp
#include "VaneDsp.h"
#if __has_include("VanePass.h")
 #include "VanePass.h"
 #define HAS_PASS 1
#endif
#include <cstdio>
#include <cstring>
#include <limits>
using namespace vne;
using Set = std::vector<std::pair<int, float>>;
static int fails = 0, count = 0;
static void check (bool ok, const char* w, double a = 0, double b = 0) { ++count; std::printf ("%s %-86s %.4g  %.4g\n", ok ? "ok  " : "FAIL", w, a, b); if (! ok) ++fails; }
static double db (double x) { return 20.0 * std::log10 (std::max (x, 1.0e-12)); }
static const double TAU = 6.283185307179586;
struct Rig
{
    Dsp d; std::vector<float> v; double sr;
    explicit Rig (const Set& s = {}, double r = 48000.0) : v (kNumParams), sr (r) { d.prepare (sr); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; set (s); }
    void set (const Set& s) { for (auto& p : s) v[(size_t) p.first] = p.second; d.setParams (v.data()); }
};
// the largest 4th difference in the half second after a change at 1 s, on a 0.3 sine
static double click (const Set& base, const Set& ev, int n, double f = 200.0, bool lfeOnly = false, const Set& ev2 = {}, int gap = 0)
{
    Rig r (base); double in[8], o[8], h[8][4] = {}, m = 0.0; const int E = 48011;
    for (int i = 0; i < 72000; ++i)
    {
        if (i == E) r.set (ev);
        if (gap > 0 && i == E + gap) r.set (ev2);
        const double s = 0.3 * std::sin (TAU * f * i / 48000.0);
        for (int c = 0; c < 8; ++c) in[c] = lfeOnly && c != 3 ? 0.0 : s;
        r.d.processMulti (in, n, o);
        for (int c = 0; c < 8; ++c)
        {
            auto* q = h[c]; const double d4 = o[c] - 4 * q[0] + 6 * q[1] - 4 * q[2] + q[3]; q[3] = q[2]; q[2] = q[1]; q[1] = q[0]; q[0] = o[c];
            if (i >= E - 2) m = std::max (m, std::abs (d4));
        }
    }
    return m;
}

int main()
{
    // 1. automation jumps
    check (click ({}, { { pDrive, 40 } }, 2) < 1.0e-4, "Drive 0 to 40 does not click (4th difference)", click ({}, { { pDrive, 40 } }, 2));
    check (click ({ { pDrive, 40 } }, { { pDrive, 0 } }, 2) < 1.0e-4, "Drive 40 to 0 does not click", click ({ { pDrive, 40 } }, { { pDrive, 0 } }, 2));
    { double w = 0.0; for (int k = 0; k < 4; ++k) for (int m = 0; m < 4; ++m) w = std::max (w, click ({ { pKind, (float) k }, { pMode, (float) m }, { pReso, 10 } }, { { pReso, 90 } }, 2)); check (w < 0.012, "Reso 10 to 90 does not click in any Filter and Mode", w); }
    { const double c = click ({ { pCut, 80 } }, { { pLfe, 1 } }, 6, 60, true); check (c < 3.0e-3, "LFE Too fades in", c); }
    { const double c = click ({}, { { pLfeMute, 1 } }, 6, 60, true); check (c < 3.0e-3, "Mute the LFE fades", c); }
    { const double c = click ({ { pOcc, 100 } }, { { pOccLeak, 100 } }, 8); check (c < 3.0e-3, "Leak glides", c); }
    { const double c = click ({ { pCut, 18000 } }, { { pKind, 1 } }, 2, 200, false, { { pKind, 3 } }, 200); check (c < 5.0e-3, "a second change of Filter 4 ms after the first does not click", c); }
    const Set F { { pFly, 1 }, { pFlyAuto, 0 }, { pFlyPos, 10 }, { pCut, 18000 } };
    { const double c = click (F, { { pFlyDist, 20 } }, 8);  check (c < 5.0e-3, "a flight: Closest does not click", c); }
    { const double c = click (F, { { pFlyReach, 80 } }, 8); check (c < 5.0e-3, "a flight: Reach does not click", c); }
    { const double c = click (F, { { pFlyDopp, 300 } }, 8); check (c < 5.0e-3, "a flight: Doppler does not click", c); }
    { const double c = click (F, { { pFlyAxis, 120 } }, 8); check (c < 2.0e-3, "a flight: Pass Side does not click", c); }
    { const double c = click (F, { { pFlyAuto, 1 } }, 8);   check (c < 5.0e-3, "a flight: AUTO does not click", c); }
    {
        Rig r ({ { pFly, 1 }, { pCut, 18000 }, { pFlyTime, 2 } }); r.d.command (1); double in[8] = {}, o[8], h[4] = {}, m = 0.0; Dsp::View w; double p0 = 0, p1 = 0;
        for (int i = 0; i < 60000; ++i)
        {
            if (i == 40000) { r.d.fillView (w); p0 = w.flyPos; r.set ({ { pFlyTime, 8 } }); }
            in[0] = in[1] = 0.3 * std::sin (TAU * 200 * i / 48000.0); r.d.processMulti (in, 2, o);
            if (i == 40016) { r.d.fillView (w); p1 = w.flyPos; }
            const double d4 = o[0] - 4 * h[0] + 6 * h[1] - 4 * h[2] + h[3]; h[3] = h[2]; h[2] = h[1]; h[1] = h[0]; h[0] = o[0]; if (i > 39990 && i < 42000) m = std::max (m, std::abs (d4));
        }
        check (m < 5.0e-3 && std::abs (p1 - p0) < 0.01, "a new Fly Time during a flight goes on from the same place", m, p1 - p0);
    }
    { const double c = click ({}, { { pPreview, 1 } }, 8); check (c < 0.02, "HEADPHONES fades in", c); }

    // 2. the Comb rings at the cutoff at every sample rate
    {
        double worst = 0.0;
        for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (double fc : { 440.0, 2000.0, 5000.0 })
        {
            Rig r ({ { pKind, 2 }, { pReso, 95 }, { pCut, (float) fc } }, sr); double in[8] = {}, o[8]; std::vector<double> y;
            for (int i = 0; i < (int) (sr * 0.3); ++i) { in[0] = in[1] = i == 100 ? 0.5 : 0.0; r.d.processMulti (in, 2, o); if (i > 400) y.push_back (o[0]); }
            double best = 0.0, bf = 1.0;
            for (double f = fc * 0.86; f < fc * 1.05; f *= 1.001)
            {
                double a = 0.0, b = 0.0; const double c1 = std::cos (TAU * f / sr), s1 = std::sin (TAU * f / sr); double c = 1.0, s = 0.0;
                for (double x : y) { a += x * c; b += x * s; const double t = c * c1 - s * s1; s = s * c1 + c * s1; c = t; }
                if (a * a + b * b > best) { best = a * a + b * b; bf = f; }
            }
            worst = std::max (worst, std::abs (1200.0 * std::log2 (bf / fc)));
        }
        check (worst < 5.0, "Comb: rings within 5 cents of the cutoff, 440 Hz to 5 kHz, 44.1 to 192 kHz", worst);
    }

    // 3. Orbit Sync is smooth inside a block; the Random path is as fast at every sample rate
    {
        double w = 0.0;
        for (int blk : { 17, 512, 2048 })
        {
            Rig r ({ { pSync, 1 }, { pDiv, 0 }, { pOrbit, 4 }, { pCut, 1000 }, { pSmooth, 1 } }); double in[8] = { 0.1, 0.1 }, o[8], last = 0.0; Dsp::View v;
            for (int i = 0; i < 48000; ++i) { if (i % blk == 0) r.d.setTransport (240, i / 48000.0 * 4.0, true); r.d.processMulti (in, 8, o); if (i > 1000 && i % 16 == 0) { r.d.fillView (v); const double c = std::log2 (v.cutHz[0]); if (last != 0.0) w = std::max (w, std::abs (c - last)); last = c; } }
        }
        check (w < 0.02, "Orbit Sync: the largest cutoff step in 16 samples (octaves), blocks up to 2048", w);
        double tr[2]; int q = 0;
        for (double sr : { 48000.0, 192000.0 })
        {
            Rig r ({ { pPath, 3 }, { pOrbit, 4 }, { pRate, 60 }, { pSmooth, 1 } }, sr); double in[8] = {}, o[8], sum = 0.0, last = 0.0; Dsp::View v;
            for (int i = 0; i < (int) (sr * 6); ++i) { r.d.processMulti (in, 8, o); if (i % (int) (sr / 100) == 0) { r.d.fillView (v); const double c = std::log2 (v.cutHz[0]); if (i > 0) sum += std::abs (c - last); last = c; } }
            tr[q++] = sum;
        }
        check (std::abs (tr[1] / tr[0] - 1.0) < 0.03, "Random path: the same travel at 48 and 192 kHz (ratio)", tr[1] / tr[0]);
    }

    // 4. Ping-pong held behind: the rears open
    {
        Rig r ({ { pPath, 2 }, { pOrbHold, 1 }, { pOrbAngle, 180 }, { pOrbit, 3 } }); double in[8] = {}, o[8]; Dsp::View v; for (int i = 0; i < 24000; ++i) r.d.processMulti (in, 8, o); r.d.fillView (v);
        check (v.cutHz[6] > 4.0 * v.cutHz[0], "Ping-pong with Hold at 180: the rear speakers are the bright ones (Hz rear, front)", v.cutHz[6], v.cutHz[0]);
    }

    // 5. fly-by levels and its start
    {
        double lv[3]; int q = 0;
        for (int n : { 2, 6, 8 })
        {
            Rig r ({ { pFly, 1 }, { pFlyAuto, 0 }, { pFlyPos, 50 }, { pCut, 20000 }, { pReso, 0 }, { pCeiling, 0 } }); double in[8] = {}, o[8], e = 0.0;
            for (int i = 0; i < 60000; ++i) { in[0] = in[1] = 0.1 * std::sin (TAU * 300 * i / 48000.0); r.d.processMulti (in, n, o); if (i >= 50000) for (int c = 0; c < 8; ++c) if (c != 3) e += o[c] * o[c]; }
            lv[q++] = 10.0 * std::log10 (e / 10000.0);
        }
        check (std::abs (lv[1] - lv[0]) < 0.1 && std::abs (lv[2] - lv[0]) < 0.1, "a stereo source flies as loud on 5.1 and 7.1 as on stereo (dB over stereo)", lv[1] - lv[0], lv[2] - lv[0]);
        Rig r ({ { pFlyDist, 8 }, { pFlyReach, 80 }, { pCut, 20000 }, { pReso, 0 } }); double in[8] = {}, o[8], a = 0.0, b = 0.0;
        for (int i = 0; i < 12000; ++i) { r.d.setFlyPosition (0.0, true); in[0] = in[1] = i < 480 ? 0.3 * std::sin (TAU * 1000 * i / 48000.0) : 0.0; r.d.processMulti (in, 2, o); (i < 2000 ? a : b) = std::max (i < 2000 ? a : b, std::abs (o[0]) + std::abs (o[1])); }
        check (a < 1.0e-6 && b > 0.01, "a sound that starts in flight is not heard unflown first (peak early, flown)", a, b);
    }

    // 6. the headphone fold is under the Ceiling
    {
        double m = 0.0; for (float cl : { -1.0f, -6.0f }) { Rig r ({ { pPreview, 1 }, { pCut, 20000 }, { pCeiling, cl } }); double o[8], in[8]; for (int i = 0; i < 24000; ++i) { for (int c = 0; c < 8; ++c) in[c] = 0.5 * std::sin (TAU * 200 * i / 48000.0); r.d.processMulti (in, 8, o); m = std::max (m, std::max (std::abs (o[0]), std::abs (o[1])) / sk::dbToLin (cl)); } }
        check (db (m) < 0.02, "Headphone Preview of a full 7.1 mix stays under the Ceiling (dB over)", db (m));
    }

    // 7. a reset renders the same again; a bad sample does not stay
    {
        Rig r ({ { pPath, 3 }, { pOrbit, 3 }, { pRate, 60 }, { pFolAmt, 2 }, { pKind, 1 }, { pDrive, 30 } }); std::vector<double> y[2];
        for (auto& t : y) { r.d.reset(); unsigned s = 1; double in[8], o[8]; for (int i = 0; i < 48000; ++i) { s = s * 1664525u + 1013904223u; for (double& x : in) x = 0.2 * ((s >> 9) / 4194304.0 - 1.0); r.d.processMulti (in, 6, o); t.push_back (o[0]); } }
        double m = 0.0; for (size_t i = 0; i < y[0].size(); ++i) m = std::max (m, std::abs (y[0][i] - y[1][i]));
        check (m == 0.0, "the same render after a reset, bit for bit", m);
        int bad = 0; double off = 0.0;
        for (int k = 0; k < 4; ++k) for (double x : { std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), 1.0e30 })
        {
            const Set s { { pKind, (float) k }, { pReso, 60 }, { pOcc, 50 }, { pFly, 1 }, { pFlyAuto, 0 }, { pFlyPos, 50 }, { pPhase, 50 }, { pFolAmt, 1 }, { pSmooth, 1 } }; Rig a (s), b (s); double in[8], oa[8], ob[8];
            for (int i = 0; i < 144000; ++i) { for (double& q : in) q = 0.1 * std::sin (i * 0.05); b.d.processMulti (in, 8, ob); if (i == 100) in[2] = in[3] = x; a.d.processMulti (in, 8, oa); for (int c = 0; c < 8; ++c) { if (! std::isfinite (oa[c])) ++bad; if (i > 140000) off = std::max (off, std::abs (oa[c] - ob[c])); } }
        }
        check (bad == 0 && off < 1.0e-3, "NaN, infinity and 1e30 in: finite, and back to normal after 3 s (bad samples, difference)", bad, off);
    }

    // 8. extremes: every Filter and Mode with everything up, at every rate and layout
    {
        int bad = 0; double over = 0.0;
        for (double sr : { 44100.0, 88200.0, 192000.0 }) for (int k = 0; k < 4; ++k) for (int m = 0; m < 4; ++m) for (float cut : { 80.0f, 20000.0f })
        {
            Rig r ({ { pKind, (float) k }, { pMode, (float) m }, { pCut, cut }, { pReso, 100 }, { pResoFB, 100 }, { pDrive, 100 }, { pPhase, 100 }, { pOrbit, 4 }, { pRate, 240 }, { pPath, 3 }, { pFrontBack, 4 }, { pSmooth, 1 }, { pFolAmt, 4 }, { pFolAtk, 1 }, { pOutput, 12 }, { pOcc, 100 }, { pFly, 1 }, { pFlyLoop, 1 }, { pFlyTime, 0.5f }, { pFlyDist, 3 }, { pFlyReach, 60 }, { pFlyDopp, 300 }, { pLfe, 1 } }, sr);
            r.d.command (1); unsigned s = 7; double in[8], o[8]; const int ns[4] = { 1, 2, 6, 8 };
            for (int i = 0; i < 8000; ++i) { for (double& x : in) { s = s * 1664525u + 1013904223u; x = (s >> 9) / 4194304.0 - 1.0; } r.d.processMulti (in, ns[(i / 2000) & 3], o); for (double x : o) { if (! std::isfinite (x)) ++bad; over = std::max (over, std::abs (x)); } }
        }
        check (bad == 0 && db (over) < -0.98 && over > 0.1, "extremes: finite and under the Ceiling (bad samples, peak dB)", bad, db (over));
    }

    // 9. the presets hold values their parameters can take
    {
        int bad = 0; for (auto& p : presets()) for (auto& kv : p.values) { const auto& i = kParams[(size_t) kv.first]; if (kv.first < 0 || kv.first >= kNumParams || kv.second < i.lo || kv.second > i.hi) { ++bad; std::printf ("     %s: %s\n", p.name, i.name); } }
        check (bad == 0 && std::strlen (presetGroups()) == presets().size(), "presets: ids and values in range, one group letter each", bad, (double) presets().size());
    }

    // 10. the export
   #if HAS_PASS
    {
        auto P = [] (const Set& s) { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; for (auto& p : s) v[(size_t) p.first] = p.second; return v; };
        auto rms = [] (const std::vector<float>& x) { double e = 0.0; for (float y : x) e += y * y; return e; };
        std::vector<float> src (24000); for (size_t i = 0; i < src.size(); ++i) src[i] = (float) (0.4 * std::sin (TAU * 300 * (double) i / 48000.0));
        PassOut a, b;
        renderPass (src, P ({ { pSolo0, 1 }, { pPassLayout, 2 } }), 48000, 120, {}, a);
        double lo = 1e9; for (auto& s : a.spk) lo = std::min (lo, rms (s)); check (a.spk.size() == 8 && lo > 1.0, "export: a Solo does not silence the other files (lowest energy)", lo);
        double pk = 0.0; for (float x : a.hpL) pk = std::max (pk, (double) std::abs (x)); check (a.hpL.size() == a.spk[0].size() && db (pk) < -0.98, "export: the headphone file is under the Ceiling (peak dB)", db (pk));
        renderPass (src, P ({ { pSync, 1 }, { pDiv, 0 }, { pOrbit, 4 } }), 48000, 120, {}, a); renderPass (src, P ({ { pSync, 1 }, { pDiv, 0 }, { pOrbit, 4 } }), 48000, 60, {}, b);
        double df = 0.0; for (size_t i = 0; i < a.spk[0].size(); ++i) df = std::max (df, (double) std::abs (a.spk[0][i] - b.spk[0][i])); check (df > 0.01, "export: Orbit Sync follows the song's tempo", df);
        double e[3]; for (int l = 0; l < 3; ++l) { renderPass (src, P ({ { pPassKind, 2 }, { pPassLayout, (float) l }, { pCut, 20000 } }), 48000, 120, {}, a); e[l] = 0.0; for (size_t c = 0; c < a.spk.size(); ++c) if (c != 3) e[l] += rms (a.spk[c]); }
        check (std::abs (10 * std::log10 (e[1] / e[0])) < 0.2 && std::abs (10 * std::log10 (e[2] / e[0])) < 0.2, "export: a fly-by is as loud in 5.1 and 7.1 as in Stereo (dB over)", 10 * std::log10 (e[1] / e[0]), 10 * std::log10 (e[2] / e[0]));
        std::vector<float> hit (4800, 0.0f); for (size_t i = 0; i < 480; ++i) hit[i] = 0.8f * (float) std::sin (0.1 * (double) i);
        renderPass (hit, P ({ { pKind, 2 }, { pReso, 100 }, { pCut, 80 } }), 48000, 120, {}, a); double end = 0.0; const size_t L = a.spk[0].size(); for (size_t i = L - 2000; i < L - 480; ++i) end = std::max (end, (double) std::abs (a.spk[0][i]));
        check (db (end) < -55.0, "export: a Comb rings out before the file ends (dB at the end, seconds)", db (end), (double) L / 48000.0);
    }
   #else
    check (false, "export: VanePass.h is not there");
   #endif
    std::printf ("%d checks, %d failed\n", count, fails); return fails ? 1 : 0;
}
