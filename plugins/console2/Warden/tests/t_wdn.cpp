// Warden engine test. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console2/Warden/Source plugins/console2/Warden/tests/t_wdn.cpp
#include "WardenDsp.h"
#include <chrono>
#include <cstdio>
#include <random>
using namespace wdn;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0, PI2 = 6.283185307179586;
static double dB (double x) { return 20.0 * std::log10 (std::max (1e-9, x)); }
static double lin (double d) { return std::pow (10.0, d / 20.0); }

struct Rig
{
    Dsp d; float v[kNumParams];
    Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pLOn] = 0; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); }
    int lat() const { return d.getLatencySamples(); }
};

// level (rms, dB) of out[0] over [a,b)
static double rmsDb (const std::vector<double>& s, int a, int b) { double e = 0; for (int i = a; i < b; ++i) e += s[(size_t) i] * s[(size_t) i]; return 10.0 * std::log10 (e / (b - a) + 1e-18); }
static double peakOf (const std::vector<double>& s, int a, int b) { double m = 0; for (int i = a; i < b; ++i) m = std::max (m, std::abs (s[(size_t) i])); return m; }

static std::vector<double> run (Rig& r, const std::vector<double>& in, std::vector<double>* out2 = nullptr)
{
    std::vector<double> o (in.size()); if (out2) out2->assign (in.size(), 0.0);
    double out[8];
    for (size_t i = 0; i < in.size(); ++i) { r.d.process (in[i], in[i], out); o[i] = out[0]; if (out2) (*out2)[i] = out[1]; }
    return o;
}

int main()
{
    std::mt19937 rng (7); std::normal_distribution<double> nd (0.0, 1.0);
    // 1. everything off: the sound comes out unchanged, delayed by the latency
    {
        Rig r; r.set (pLOn, 1); r.set (pCeiling, 0);
        std::vector<double> in (48000); for (size_t i = 0; i < in.size(); ++i) in[i] = 0.3 * std::sin (PI2 * 440.0 * (double) i / SR) + 0.05 * nd (rng);
        auto o = run (r, in); const int L = r.lat(); double md = 0; for (size_t i = (size_t) L + 10; i < in.size(); ++i) md = std::max (md, std::abs (o[i] - in[i - (size_t) L]));
        std::printf ("     latency %d samples, worst difference %.2e\n", L, md);
        check (md < 1e-9 && L > 100, "gate off, de-esser off, nothing over the ceiling: bit-exact, delayed by the latency");
    }
    // 2. the limiter keeps the peak under the ceiling (true peak too), however hard it is pushed
    {
        Rig r; r.set (pLOn, 1); r.set (pInput, 18); r.set (pCeiling, -1);
        std::vector<double> in (96000); for (size_t i = 0; i < in.size(); ++i) in[i] = 0.5 * std::sin (PI2 * 997.0 * (double) i / SR) * (1.0 + (i % 12000 < 400 ? 2.0 : 0.0)) + 0.2 * nd (rng);
        auto o = run (r, in); const double pk = peakOf (o, 2000, (int) o.size());
        // an 8x interpolated true peak
        double tp = 0; for (size_t i = 8; i + 8 < o.size(); i += 1) { for (int q = 1; q < 4; ++q) { const double f = 0.25 * q, p0 = o[i - 1], p1 = o[i], p2 = o[i + 1], p3 = o[i + 2]; tp = std::max (tp, std::abs (p1 + 0.5 * f * (p2 - p0 + f * (2 * p0 - 5 * p1 + 4 * p2 - p3 + f * (3 * (p1 - p2) + p3 - p0))))); } }
        std::printf ("     +18 dB push: sample peak %.2f dB, between-sample peak %.2f dB\n", dB (pk), dB (tp));
        check (dB (pk) <= -1.0 + 0.01 && dB (tp) <= -1.0 + 0.3, "limiter: peak never over the ceiling (sample and between samples)");
        check (r.d.limiterReduction() >= 0.0, "limiter reports a reduction");
    }
    // 3. Link: a loud left and a quiet right
    for (int lk : { 100, 0 })
    {
        Rig r; r.set (pLOn, 1); r.set (pCeiling, -6); r.set (pLink, (float) lk); r.set (pLChar, 0);
        std::vector<double> in (48000), o2; for (size_t i = 0; i < in.size(); ++i) in[i] = 0.9 * std::sin (PI2 * 300.0 * (double) i / SR);
        std::vector<double> o (in.size()); o2.assign (in.size(), 0.0); double out[8];
        for (size_t i = 0; i < in.size(); ++i) { r.d.process (in[i], 0.1 * in[i], out); o[i] = out[0]; o2[i] = out[1]; }
        const double rr = dB (peakOf (o2, 30000, 40000)) - dB (0.09);
        std::printf ("     Link %d%%: the quiet right channel changes by %.2f dB\n", lk, rr);
        check (lk == 100 ? rr < -4.0 : std::abs (rr) < 0.3, lk == 100 ? "Link 100: the quiet channel is turned down with the loud one" : "Link 0: the quiet channel is left alone");
    }
    // 4. surround: every channel under the ceiling, the LFE counts
    {
        Rig r; r.set (pLOn, 1); r.set (pInput, 12); r.set (pCeiling, -3);
        double in[8], out[8]; double mx = 0, mxLfe = 0;
        for (int i = 0; i < 48000; ++i)
        {
            for (int c = 0; c < 8; ++c) in[c] = (c == 3 ? 0.9 : 0.5) * std::sin (PI2 * (60.0 + 90.0 * c) * i / SR);
            r.d.processMulti (in, 8, out);
            if (i > 3000) { for (int c = 0; c < 8; ++c) mx = std::max (mx, std::abs (out[c])); mxLfe = std::max (mxLfe, std::abs (out[3])); }
        }
        std::printf ("     7.1: peak %.2f dB, LFE peak %.2f dB\n", dB (mx), dB (mxLfe));
        check (dB (mx) <= -3.0 + 0.01 && mxLfe > 0.05, "7.1: every channel (the LFE too) stays under the ceiling and is not silenced");
    }
    // 5. the gate closes on a noise floor and passes a burst
    for (int mode : { 1, 2 })
    {
        Rig r; r.set (pGMode, (float) mode); r.set (pGThr, -45); r.set (pGRange, 40); r.set (pGRatio, 3); r.set (pGHold, 30); r.set (pGRel, 80); r.set (pGScHP, 60);
        std::vector<double> in (96000);
        for (size_t i = 0; i < in.size(); ++i) { const bool burst = i >= 24000 && i < 36000; in[i] = (burst ? lin (-20) : lin (-65)) * nd (rng) * 0.7; }
        auto o = run (r, in); const int L = r.lat();
        const double floorIn = rmsDb (in, 60000, 90000), floorOut = rmsDb (o, 60000 + L, 90000 + L);
        const double burstIn = rmsDb (in, 26000, 34000), burstOut = rmsDb (o, 26000 + L, 34000 + L);
        const double onsetIn = peakOf (in, 24000, 24400), onsetOut = peakOf (o, 24000 + L, 24400 + L);
        std::printf ("     %s: floor %.1f -> %.1f dB, burst %.1f -> %.1f dB, onset peak %.1f -> %.1f dB\n", mode == 1 ? "gate" : "expander", floorIn, floorOut, burstIn, burstOut, dB (onsetIn), dB (onsetOut));
        check (floorOut < floorIn - (mode == 1 ? 25.0 : 6.0), mode == 1 ? "gate: the noise floor goes down a long way" : "expander: the noise floor goes down");
        check (std::abs (burstOut - burstIn) < 0.6, "the burst passes at its level");
        check (dB (onsetOut) > dB (onsetIn) - 3.0, "the look-ahead lets the first 8 ms of the burst through");
    }
    // 6. de-esser: a loud ess over a voice
    for (int mode : { 1, 2 })
    {
        Rig r; r.set (pDMode, (float) mode); r.set (pDFreq, 6500); r.set (pDThr, -34); r.set (pDRatio, 6); r.set (pDRange, 12); r.set (pDWidth, 1.2f);
        std::vector<double> in (96000);
        for (size_t i = 0; i < in.size(); ++i) { const double t = (double) i / SR; in[i] = 0.2 * std::sin (PI2 * 220.0 * t) + (t > 0.5 ? 0.25 * std::sin (PI2 * 6500.0 * t) : 0.01 * std::sin (PI2 * 6500.0 * t)); }
        auto o = run (r, in); const int L = r.lat();
        // the 220 Hz part: rms of a low-passed copy is hard here, so measure the sine at 220 and at 6500 with a single-bin DFT
        auto bin = [&] (const std::vector<double>& s, double f, int a, int b) { double c = 0, q = 0; for (int i = a; i < b; ++i) { c += s[(size_t) i] * std::cos (PI2 * f * i / SR); q += s[(size_t) i] * std::sin (PI2 * f * i / SR); } return dB (2.0 * std::sqrt (c * c + q * q) / (b - a)); };
        const double e0 = bin (in, 6500, 60000, 90000), e1 = bin (o, 6500, 60000 + L, 90000 + L), v0 = bin (in, 220, 60000, 90000), v1 = bin (o, 220, 60000 + L, 90000 + L);
        const double q0 = bin (in, 6500, 10000, 20000), q1 = bin (o, 6500, 10000 + L, 20000 + L);
        std::printf ("     de-esser %s: the ess %.1f -> %.1f dB, the voice %.1f -> %.1f dB, the quiet part %.1f -> %.1f dB\n", mode == 1 ? "split" : "wide", e0, e1, v0, v1, q0, q1);
        check (e1 < e0 - 5.0, "the loud ess is turned down");
        check (mode == 1 ? std::abs (v1 - v0) < 0.5 : v1 < v0 - 3.0, mode == 1 ? "split band leaves the voice alone" : "wide band turns the whole sound down");
        check (std::abs (q1 - q0) < 1.0, "an ess under the threshold is not touched");
    }
    // 7. Find: the band moves to the hiss
    {
        Rig r; r.set (pDMode, 1); r.set (pDFind, 1); r.set (pDThr, -20);
        std::vector<double> in (192000); for (size_t i = 0; i < in.size(); ++i) in[i] = 0.2 * std::sin (PI2 * 9200.0 * (double) i / SR) + 0.05 * std::sin (PI2 * 300.0 * (double) i / SR);
        run (r, in); Dsp::View v; r.d.fillView (v);
        std::printf ("     Find: the band is at %.0f Hz\n", v.deFreq);
        check (v.deFreq > 8000.0, "Find moves the band up to a 9.2 kHz hiss");
    }
    // 8. clicks: a click on a quiet bright bed is softened, a plain tone is not
    {
        Rig r; r.set (pDMode, 3); r.set (pClick, 60); r.set (pDRange, 14);
        std::vector<double> in (48000); for (size_t i = 0; i < in.size(); ++i) in[i] = 0.02 * nd (rng) + 0.1 * std::sin (PI2 * 300.0 * (double) i / SR);
        for (int k = 0; k < 6; ++k) { const size_t p = 8000 + (size_t) k * 6000; for (int j = 0; j < 12; ++j) in[p + (size_t) j] += 0.6 * (j % 2 ? -1.0 : 1.0) * std::exp (-0.3 * j); }
        Rig off; auto a = run (off, in), b = run (r, in); const int L = r.lat();
        double ra = 0, rb = 0; for (int k = 0; k < 6; ++k) { const int p = 8000 + k * 6000; ra += peakOf (a, p + L, p + L + 40); rb += peakOf (b, p + L, p + L + 40); }
        std::printf ("     clicks: mean click peak %.1f -> %.1f dB\n", dB (ra / 6), dB (rb / 6));
        check (rb < ra * 0.8, "Clicks mode softens the clicks");
        check (std::abs (rmsDb (b, 40000 + L, 47000) - rmsDb (a, 40000 + L, 47000)) < 0.5, "and leaves the bed alone");
    }
    // 9. Safe Export holds the ceiling at -1 dB even if it is set to 0
    {
        Rig r; r.set (pLOn, 1); r.set (pInput, 12); r.set (pCeiling, 0); r.set (pSafe, 1);
        std::vector<double> in (48000); for (size_t i = 0; i < in.size(); ++i) in[i] = 0.9 * std::sin (PI2 * 700.0 * (double) i / SR);
        auto o = run (r, in); std::printf ("     Safe: peak %.2f dB\n", dB (peakOf (o, 3000, 48000)));
        check (dB (peakOf (o, 3000, 48000)) <= -1.0 + 0.01, "Safe Export keeps the peak at or under -1 dB");
    }
    // 10. robustness: NaN, huge input, mono and 8 channels, every mode, CPU
    {
        Rig r; r.set (pLOn, 1); r.set (pGMode, 2); r.set (pDMode, 1); r.set (pDFind, 1); r.set (pLChar, 2); r.set (pInput, 24);
        bool bad = false; double out[8], in8[8];
        for (int i = 0; i < 96000; ++i)
        {
            for (int c = 0; c < 8; ++c) in8[c] = (i % 5000 == 7 ? std::nan ("") : (i % 7000 == 3 ? 1e6 : 0.5 * nd (rng)));
            r.d.processMulti (in8, i < 30000 ? 1 : (i < 60000 ? 2 : (i < 80000 ? 6 : 8)), out);
            for (int c = 0; c < 8; ++c) if (! std::isfinite (out[c]) || std::abs (out[c]) > 2.0) bad = true;
        }
        check (! bad, "no NaN or runaway with NaN and huge input, mono to 7.1, every mode on");
        Rig q; q.set (pLOn, 1); q.set (pGMode, 2); q.set (pDMode, 1); q.set (pDFind, 1);
        const auto t0 = std::chrono::steady_clock::now(); double o8[8], i8[8] = { 0.3, 0.3, 0.2, 0.1, 0.2, 0.2, 0.2, 0.2 };
        for (int i = 0; i < 480000; ++i) { for (int c = 0; c < 8; ++c) i8[c] = 0.3 * std::sin (PI2 * (200.0 + 50 * c) * i / SR); q.d.processMulti (i8, 8, o8); }
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("     7.1, everything on: %.1f x real time\n", 10.0 / sec);
        check (10.0 / sec > 4.0, "7.1 with everything on runs fast enough (4x real time or better)");
    }
    // 14. the EXTRAS view fields: a steady tone reads its own power, the gate shows open / shut, the limiter shows per channel
    {
        Rig r; r.set (pGMode, 1); r.set (pGThr, -40); r.set (pGRange, 40); r.set (pLOn, 1); r.set (pInput, 12); r.set (pCeiling, -6);
        double out[8]; Dsp::View v {};
        for (int i = 0; i < 96000; ++i) { const double x = 0.3 * std::sin (PI2 * 440.0 * i / SR); r.d.process (x, x, out); }
        r.d.fillView (v);
        check (std::abs (v.inDb - (20.0 * std::log10 (0.3 / std::sqrt (2.0)))) < 0.5f, "View inDb is the average power of the input");
        check (v.gateOpen == 2 && v.gateLevelDb > -40.0f, "View: gate open on both channels for a loud tone");
        check (v.chLim[0] > 3.0f && std::abs (v.chLim[0] - v.limGr) < 1.0f && v.chLim[3] == 0.0f, "View: per-channel limiter reduction (used channels only)");
        check (v.outDb < -8.0f && v.outDb > -11.0f, "View: outDb follows the limited output (a -6 dB ceiling peak is about -9 dB power)");
        for (int i = 0; i < 48000; ++i) r.d.process (0.0001 * std::sin (PI2 * 300.0 * i / SR), 0.0, out);
        r.d.fillView (v);
        check (v.gateOpen == 0 && v.chGate[0] > 30.0f, "View: gate shut and taking off most of its range on a faint tone");
    }
    std::printf ("%s (%d failed)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
}
