// Module-level tests for the Conflux time Invocations (Halt, Stammer, Rend, Stillness).
// cd /home/user/AudioSummonerPlugins && g++ -std=c++17 -O2 -Wall -I Common/Source/SummonerKit -I plugins/alternative/Conflux/Source,
//    //     plugins/alternative/Conflux/tests/t_time.cpp -o $SP/t_time && $SP/t_time
#include "InvTime.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <vector>

using namespace cfx;
using Vec = std::vector<double>;

static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("  FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static const double SR = 48000.0;

// ---------------------------------------------------------------------------------------------- rig
template <class M>
struct Rig
{
    M m; double e[kNumParams]; Clock clk; long n = 0; double sr = SR;
    explicit Rig (uint32_t seed = 1, double bpm = 120.0, double s = SR)
    {
        sr = s;
        for (int p = 0; p < kNumParams; ++p) e[p] = kParams[p].def;
        clk.sr = sr; clk.bpm = bpm; clk.beat = 0.0; clk.playing = true;
        m.prepare (sr); m.seed (seed);
    }
    template <class F>
    void run (long N, F in, Vec* oL = nullptr, Vec* oR = nullptr, Vec* iL = nullptr, std::function<void (long)> every = nullptr)
    {
        for (long i = 0; i < N; ++i, ++n)
        {
            if (n % kCtl == 0) { if (every) every (n); m.control (e, clk); }
            double l, r; in (n, l, r);
            if (iL) iL->push_back (l);
            m.process (l, r);
            if (oL) oL->push_back (l);
            if (oR) oR->push_back (r);
            if ((n + 1) % kCtl == 0) clk.beat += kCtl * clk.bpm / (60.0 * sr);
        }
    }
};

static bool finite (const Vec& v, double lim = 8.0)
{
    for (double x : v) if (! std::isfinite (x) || std::abs (x) > lim) return false;
    return true;
}
static double rms (const Vec& v, long a, long b)
{
    double s = 0; b = std::min<long> (b, (long) v.size());
    for (long i = a; i < b; ++i) s += v[(size_t) i] * v[(size_t) i];
    return std::sqrt (s / std::max<long> (1, b - a));
}
static double maxDiff (const Vec& a, const Vec& b, long from = 0)
{
    double d = 0;
    for (size_t i = (size_t) from; i < a.size() && i < b.size(); ++i) d = std::max (d, std::abs (a[i] - b[i]));
    return d;
}
// frequency of the strongest Goertzel bin in lo..hi Hz over [a, b)
static double peakFreq (const Vec& v, long a, long b, double lo, double hi, double step = 1.0, double* amp = nullptr)
{
    double best = 0, bf = 0;
    for (double f = lo; f <= hi; f += step)
    {
        const double w = sk::twoPi * f / SR, cw = 2.0 * std::cos (w);
        double s1 = 0, s2 = 0;
        for (long i = a; i < b; ++i)
        {
            const double x = v[(size_t) i] * (0.5 - 0.5 * std::cos (sk::twoPi * (double) (i - a) / (double) (b - a)));
            const double s0 = x + cw * s1 - s2; s2 = s1; s1 = s0;
        }
        const double p = s1 * s1 + s2 * s2 - cw * s1 * s2;
        if (p > best) { best = p; bf = f; }
    }
    if (amp) *amp = std::sqrt (best) * 4.0 / (double) (b - a);
    return bf;
}
static Vec noise (long N, uint32_t seed, double g = 0.4)
{
    sk::Rng r; r.seed (seed); Vec v ((size_t) N);
    for (auto& x : v) x = g * r.bip();
    return v;
}
static Vec noiseLp (long N, uint32_t seed, double hz = 500.0, double g = 1.2)
{
    Vec v = noise (N, seed, 1.0); sk::Lp1 lp; lp.c = sk::lpCoef (hz, SR);
    for (auto& x : v) x = g * lp.process (x);
    return v;
}
static double sine (long n, double f, double a = 0.5) { return a * std::sin (sk::twoPi * f * (double) n / SR); }

// ---------------------------------------------------------------------------------------------- Halt
static void testHalt()
{
    std::printf ("== Halt\n");
    const Vec nz = noise ((long) (12 * SR), 5);
    auto sn = [&] (long n, double& l, double& r) { l = sine (n, 1000.0) + 0.3 * nz[(size_t) n % nz.size()]; r = l * 0.8; };
    // neutral: default (tape stop, switch off) and Manual 100% with wow and flutter high
    {
        Rig<HaltInv> R; Vec o, in; R.run ((long) (2 * SR), sn, &o, nullptr, &in);
        CHECK (maxDiff (o, in) < 1e-9, "default not transparent");
        std::printf ("  neutral default: max diff %.2e (%.0f dB)\n", maxDiff (o, in), 20 * std::log10 (maxDiff (o, in) + 1e-30));
        Rig<HaltInv> R2; R2.e[pHtMode] = 0; R2.e[pHtWow] = 100; R2.e[pHtFlutter] = 100; R2.e[pHtSpeed] = 100;
        Vec o2, in2; R2.run ((long) (2 * SR), sn, &o2, nullptr, &in2);
        CHECK (maxDiff (o2, in2) < 1e-9, "manual 100 percent not transparent");
        std::printf ("  neutral manual 100%% + full wow/flutter: max diff %.2e\n", maxDiff (o2, in2));
    }
    // tape stop and wind-up
    {
        Rig<HaltInv> R; R.e[pHtWow] = 0; R.e[pHtFlutter] = 0; R.e[pHtStop] = 0.8; R.e[pHtWind] = 0.6; R.e[pHtMode] = 1;
        Vec o, in, om0;
        auto every = [&] (long n) { R.e[pHtSwitch] = (n >= (long) (1.0 * SR) && n < (long) (3.0 * SR)) ? 1.0 : 0.0; };
        R.run ((long) (6 * SR), [&] (long n, double& l, double& r) { l = r = sine (n, 1000.0); }, &o, nullptr, &in, every);
        auto f = [&] (double t) { return peakFreq (o, (long) (t * SR), (long) ((t + 0.08) * SR), 20, 1200, 2.0); };
        std::printf ("  tape stop (stop 0.8 s, from t=1.0):");
        for (double t : { 0.9, 1.1, 1.3, 1.5, 1.7 }) std::printf ("  t=%.1f %.0fHz", t, f (t));
        std::printf ("\n");
        const double fHalf = f (1.36);      // 0.4 s in = middle of the linear slowdown
        CHECK (fHalf > 380 && fHalf < 620, "mid-stop pitch %.0f not ~500", fHalf);
        const double lv = rms (o, (long) (1.95 * SR), (long) (2.9 * SR));
        std::printf ("  level after stop (1.95-2.9 s): %.5f (input 0.354)\n", lv);
        CHECK (lv < 0.005, "not silent when stopped");
        // wind up from 3.0 s over 0.6 s
        std::printf ("  wind-up (from t=3.0):");
        for (double t : { 3.05, 3.2, 3.35, 3.5, 3.7, 3.9 }) std::printf ("  t=%.2f %.0fHz", t, f (t));
        std::printf ("\n");
        CHECK (f (3.9) > 940 && f (3.9) < 1060, "wind-up did not return to pitch: %.0f", f (3.9));
        // after 5 s idle again: transparent
        const double d = maxDiff (o, in, (long) (5.0 * SR));
        std::printf ("  after wind-up (t>5 s): max diff vs input %.2e\n", d);
        CHECK (d < 1e-6, "not transparent again after wind-up (%.2e)", d);
    }
    // wind-up overshoot / flutter present with defaults, wow omen
    {
        Rig<HaltInv> R; R.e[pHtMode] = 1; R.e[pHtWow] = 80; R.e[pHtFlutter] = 80; R.e[pHtStop] = 0.3; R.e[pHtWind] = 0.3;
        Vec o; double slowMax = 0, wowMax = 0, slowIdle = 1, wowIdle = 1;
        auto every = [&] (long n) { R.e[pHtSwitch] = (n >= (long) (1.0 * SR) && n < (long) (2.0 * SR)) ? 1.0 : 0.0; };
        for (long i = 0; i < (long) (4 * SR); ++i, ++R.n)
        {
            if (R.n % kCtl == 0) { every (R.n); R.m.control (R.e, R.clk); }
            double l = sine (R.n, 700.0), r = l; R.m.process (l, r); o.push_back (l);
            if ((R.n + 1) % kCtl == 0) R.clk.beat += kCtl * R.clk.bpm / (60.0 * SR);
            if (R.n > 1.3 * SR && R.n < 1.9 * SR) { slowMax = std::max (slowMax, R.m.om[0]); wowMax = std::max (wowMax, R.m.om[1]); }
            if (R.n > 3.5 * SR) { slowIdle = std::min (slowIdle, R.m.om[0]); wowIdle = std::min (wowIdle, R.m.om[1]); slowIdle = std::min (slowIdle, 1.0); }
        }
        std::printf ("  Omens: Slowing %.2f while stopped, Wow %.2f engaged; idle: Slowing %.3f Wow %.3f\n", slowMax, wowMax, R.m.om[0], R.m.om[1]);
        CHECK (slowMax > 0.95, "slowing omen low"); CHECK (wowMax > 0.5, "wow omen low");
        CHECK (R.m.om[0] < 0.02 && R.m.om[1] < 0.02, "omens not idle");
        CHECK (finite (o), "nan");
    }
    // reverse: correlate with the time-reversed input
    for (int mode : { 2, 3 })
    {
        Rig<HaltInv> R; R.e[pHtMode] = mode; R.e[pHtWow] = 0; R.e[pHtFlutter] = 0; R.e[pHtWind] = 0.05; R.e[pHtStop] = 0.05; R.e[pHtMix] = 100;
        const Vec z = noiseLp ((long) (4 * SR), 11, 300.0);
        Vec o, in;
        auto every = [&] (long n) { if (mode == 3) R.e[pHtSwitch] = n >= (long) (1.5 * SR) ? 1.0 : 0.0; };
        R.run ((long) (3.5 * SR), [&] (long n, double& l, double& r) { l = r = z[(size_t) n]; }, &o, nullptr, &in, every);
        // output block [1.0 s, 1.0 s + 3000) vs in reversed: find c with o[n] = in[c - n]
        const long a = (long) ((mode == 3 ? 2.3 : 1.0) * SR), len = 800; double best = 0; long bc = 0;
        double eo = 0; for (long i = 0; i < len; ++i) eo += o[(size_t) (a + i)] * o[(size_t) (a + i)];
        for (long c = a; c > a - (long) (1.95 * SR) && c > len; --c)
        {
            double s = 0, ei = 0;
            for (long i = 0; i < len; i += 3) { const double x = in[(size_t) (c - i)]; s += o[(size_t) (a + i)] * x; ei += x * x; }
            const double cc = s / std::sqrt (eo / 3.0 * ei + 1e-30);
            if (cc > best) { best = cc; bc = c; }
        }
        std::printf ("  %s: best correlation with reversed input %.3f (source offset %.3f s)\n", mode == 2 ? "Reverse" : "Fwd-Rev", best, (double) bc / SR);
        CHECK (best > 0.9, "reverse correlation %.3f", best);
        CHECK (finite (o), "nan");
    }
    // sequence: steps 5,6 stopped (mask 0x0060) with short stop/wind
    {
        Rig<HaltInv> R; R.e[pHtMode] = 1; R.e[pHtUseSeq] = 1; R.e[pHtSeq] = 0x0060; R.e[pHtStop] = 0.02; R.e[pHtWind] = 0.02; R.e[pHtWow] = 0; R.e[pHtFlutter] = 0;
        Vec o;
        R.run ((long) (4 * SR), [&] (long n, double& l, double& r) { l = r = sine (n, 500.0); }, &o);
        const double step = 60.0 / 120.0 / 4.0;  // 125 ms
        const double on = rms (o, (long) ((16 + 1) * step * SR), (long) ((16 + 3) * step * SR));
        const double off = rms (o, (long) ((16 + 5.4) * step * SR), (long) ((16 + 6.6) * step * SR));
        std::printf ("  sequence: rms on-steps %.3f, stopped steps %.4f\n", on, off);
        CHECK (on > 0.3 && off < 0.02, "sequence mask");
    }
}

// ---------------------------------------------------------------------------------------------- Stammer
static void testStammer()
{
    std::printf ("== Stammer\n");
    const Vec nz = noise ((long) (12 * SR), 7);
    auto nin = [&] (long n, double& l, double& r) { l = nz[(size_t) n]; r = nz[(size_t) (n + 7)]; };
    const Vec nl = noiseLp ((long) (12 * SR), 8);
    auto lin = [&] (long n, double& l, double& r) { l = nl[(size_t) n]; r = nl[(size_t) (n + 7)]; };
    // not triggered (Switch off) transparent
    {
        Rig<StammerInv> R; R.e[pStTrig] = 2; Vec o, in; R.run ((long) (2 * SR), nin, &o, nullptr, &in);
        CHECK (maxDiff (o, in) == 0.0, "switch off not transparent");
        std::printf ("  idle (Switch off): max diff %.1e\n", maxDiff (o, in));
        Rig<StammerInv> R2; R2.e[pStTrig] = 1; R2.e[pStMix] = 100; Vec o2, in2; R2.run ((long) (2 * SR), [&] (long n, double& l, double& r) { l = r = sine (n, 200, 0.001); }, &o2, nullptr, &in2);
        CHECK (maxDiff (o2, in2) == 0.0, "on-hits idle not transparent");
    }
    // repeat period = division at the bpm, on the beat
    for (double bpm : { 120.0, 93.0 })
        for (int div : { 1, 2, 4 })
        {
            Rig<StammerInv> R (1, bpm); R.e[pStTrig] = 2; R.e[pStDiv] = div; R.e[pStMix] = 100; R.e[pStSlice] = 100;
            static const double bpFor[6] = { 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0 };
            const double D = bpFor[div] * 60.0 / bpm;
            Vec o;
            auto every = [&] (long n) { R.e[pStSwitch] = n >= (long) (1.3 * SR) ? 1.0 : 0.0; };
            R.run ((long) (5 * SR), lin, &o, nullptr, nullptr, every);
            const long a = (long) std::lround (std::ceil (1.3 / D) * D * SR), len = (long) (std::min (D * 0.7, 0.25) * SR);
            double best = -1; long bl = 0;
            const long lc = (long) std::lround (D * SR);
            for (long lag = lc - 6; lag <= lc + 6; ++lag)
            {
                double s = 0, e1 = 0, e2 = 0;
                for (long i = 0; i < len; ++i) { const double x = o[(size_t) (a + i)], y = o[(size_t) (a + i + lag)]; s += x * y; e1 += x * x; e2 += y * y; }
                const double cc = s / std::sqrt (e1 * e2 + 1e-30);
                if (cc > best) { best = cc; bl = lag; }
            }
            // half-division lag must be uncorrelated (noise)
            double s = 0, e1 = 0, e2 = 0; const long hl = lc / 2;
            for (long i = 0; i < len; ++i) { const double x = o[(size_t) (a + i)], y = o[(size_t) (a + i + hl)]; s += x * y; e1 += x * x; e2 += y * y; }
            const double ch = s / std::sqrt (e1 * e2 + 1e-30);
            std::printf ("  bpm %.0f div %d: period %.3f ms (expected %.3f), corr %.3f, half-lag corr %.3f\n", bpm, div, (double) bl / SR * 1000, D * 1000, best, ch);
            CHECK (std::abs (bl - lc) <= 1 && best > 0.98, "repeat period");
            CHECK (finite (o), "nan");
            // on the grid: the sample at each beat division start restarts the slice (repeat k+1 start == repeat k start)
            const long gridStart = a;
            double dd = 0; for (long i = 8; i < 400; ++i) dd = std::max (dd, std::abs (o[(size_t) (gridStart + i)] - o[(size_t) (gridStart + i + lc)]));
            CHECK (dd < 0.06, "repeat starts not on the grid (%.2e)", dd);
        }
    // pitch step per repeat: 500 Hz sine, +7 st per repeat
    {
        Rig<StammerInv> R; R.e[pStTrig] = 2; R.e[pStDiv] = 0; R.e[pStMix] = 100; R.e[pStPitch] = 7; R.e[pStSwitch] = 0;
        Vec o;
        auto every = [&] (long n) { R.e[pStSwitch] = n >= (long) (1.0 * SR) ? 1.0 : 0.0; };
        R.run ((long) (6 * SR), [&] (long n, double& l, double& r) { l = r = sine (n, 500.0); }, &o, nullptr, nullptr, every);
        // repeats of 0.5 s on the grid; the first burst's repeat k >= 1 starts at grid k; find the burst: first full repeat after 1.0 s
        const double D = 0.5;
        const long g0 = (long) (std::ceil (1.0 / D) * D * SR);       // first boundary after the switch: repeat 1 of the burst
        std::printf ("  pitch step +7 st: repeat freqs:");
        const double want[4] = { 500.0, 500.0 * std::exp2 (7.0 / 12), 500.0 * std::exp2 (14.0 / 12), 500.0 * std::exp2 (21.0 / 12) };
        for (int k = 1; k <= 3; ++k)
        {
            const long a = g0 + (long) (k * D * SR) + (long) (0.02 * SR);
            const double f = peakFreq (o, a, a + (long) (0.15 * SR), 400, 1900, 1.0);
            std::printf ("  #%d %.0f (want %.0f)", k, f, want[k]);
            CHECK (std::abs (f / want[k] - 1.0) < 0.02, "pitch step repeat %d: %.0f vs %.0f", k, f, want[k]);
        }
        std::printf ("\n");
    }
    // On Hits: nothing before the hit; burst after
    {
        Rig<StammerInv> R; R.e[pStTrig] = 1; R.e[pStDiv] = 1; R.e[pStMix] = 100;
        Vec o, in; const Vec hz = noise ((long) (8 * SR), 3, 0.8);
        auto sig = [&] (long n, double& l, double& r)
        {
            const double t = (double) n / SR;
            const double hit = (t > 3.013 && t < 3.15) ? std::exp (-(t - 3.013) * 25) : 0.0;
            l = r = sine (n, 150.0, 0.03) + hit * hz[(size_t) n];
        };
        double actBefore = 0, actAfter = 0;
        for (long i = 0; i < (long) (6 * SR); ++i, ++R.n)
        {
            if (R.n % kCtl == 0) R.m.control (R.e, R.clk);
            double l, r; sig (R.n, l, r); const double x = l; R.m.process (l, r); o.push_back (l); in.push_back (x);
            if ((R.n + 1) % kCtl == 0) R.clk.beat += kCtl * R.clk.bpm / (60.0 * SR);
            if (R.n < 3.0 * SR) actBefore = std::max (actBefore, R.m.om[1]);
            if (R.n > 3.2 * SR && R.n < 4.0 * SR) actAfter = std::max (actAfter, R.m.om[1]);
        }
        const double d0 = maxDiff (o, in) ;
        double dBefore = 0; for (long i = 0; i < (long) (3.0 * SR); ++i) dBefore = std::max (dBefore, std::abs (o[(size_t) i] - in[(size_t) i]));
        std::printf ("  On Hits: diff before hit %.1e, Stack omen before %.2f / after %.2f (max diff overall %.2f)\n", dBefore, actBefore, actAfter, d0);
        CHECK (dBefore == 0.0 && actBefore == 0.0, "stuttered without a hit");
        CHECK (actAfter > 0.2, "no burst after hit");
        // burst ends: transparent again later
        double dEnd = 0; for (long i = (long) (5.5 * SR); i < (long) (6 * SR); ++i) dEnd = std::max (dEnd, std::abs (o[(size_t) i] - in[(size_t) i]));
        CHECK (dEnd < 1e-9, "burst did not end (%.2e)", dEnd);
    }
    // Switch off ends it
    {
        Rig<StammerInv> R; R.e[pStTrig] = 2; R.e[pStMix] = 100; Vec o, in;
        auto every = [&] (long n) { R.e[pStSwitch] = (n >= (long) (1.0 * SR) && n < (long) (2.0 * SR)) ? 1.0 : 0.0; };
        R.run ((long) (4 * SR), nin, &o, nullptr, &in, every);
        const double dIn = rms (o, (long) (1.2 * SR), (long) (1.8 * SR)) ;
        double dEnd = 0; for (long i = (long) (3.0 * SR); i < (long) (4 * SR); ++i) dEnd = std::max (dEnd, std::abs (o[(size_t) i] - in[(size_t) i]));
        std::printf ("  Switch: level while on %.3f, diff after off %.1e\n", dIn, dEnd);
        CHECK (dEnd == 0.0, "switch off did not release");
    }
    // sequence mask silences off steps: alternating bits (0x5555), 1/8 division at 120 bpm (250 ms)
    {
        Rig<StammerInv> R; R.e[pStTrig] = 0; R.e[pStDiv] = 1; R.e[pStMix] = 100; R.e[pStUseSeq] = 1; R.e[pStLen] = 0; R.e[pStSeq0] = 0x5555;
        Vec o; R.run ((long) (5 * SR), nin, &o);
        double onR = 0, offR = 0; int nOn = 0, nOff = 0;
        for (int k = 8; k < 16; ++k)
        {
            const double r1 = rms (o, (long) ((k * 0.25 + 0.03) * SR), (long) ((k * 0.25 + 0.22) * SR));
            if (k % 2 == 0) { onR += r1; ++nOn; } else { offR += r1; ++nOff; }
        }
        std::printf ("  sequence 0x5555: rms on-steps %.3f, off-steps %.4f\n", onR / nOn, offR / nOff);
        CHECK (onR / nOn > 0.1 && offR / nOff < 0.005, "sequence");
    }
    // swing: odd repeats start later
    {
        Rig<StammerInv> R; R.e[pStTrig] = 0; R.e[pStDiv] = 1; R.e[pStMix] = 100; R.e[pStSwing] = 100; R.e[pStSlice] = 30;
        Vec o; R.run ((long) (4 * SR), nin, &o);
        // with slice 30% (75 ms) energy windows: repeat starts at k*0.25 (even) and 0.25*(k+1.33) (odd)
        auto energyAt = [&] (double t) { return rms (o, (long) (t * SR), (long) ((t + 0.02) * SR)); };
        const double e0 = energyAt (2.0 + 0.01), eSwingedOdd = energyAt (2.25 + 0.01), eSwingedOdd2 = energyAt (2.25 + 0.33 * 0.25 + 0.01);
        std::printf ("  swing 100%%: rms at nominal odd start %.3f, at swung odd start %.3f, even start %.3f\n", eSwingedOdd, eSwingedOdd2, e0);
        CHECK (eSwingedOdd < 0.02 && eSwingedOdd2 > 0.05, "swing");
    }
    // extremes
    {
        sk::Rng rr; rr.seed (99); bool ok = true; double peak = 0;
        for (int trial = 0; trial < 40; ++trial)
        {
            Rig<StammerInv> R (trial + 1, 40.0 + rr.uni() * 250.0);
            Vec o;
            auto every = [&] (long)
            {
                for (int p : { pStDiv, pStSlice, pStPitch, pStGate, pStTrig, pStMix, pStSwitch, pStSwing, pStUseSeq, pStLen, pStSeq0, pStSeq1, pStSeq2, pStSeq3 })
                    if (rr.chance (0.02) || R.n == 0) R.e[p] = kParams[p].lo + (kParams[p].hi - kParams[p].lo) * (rr.chance (0.4) ? (rr.chance (0.5) ? 0.0 : 1.0) : rr.uni());
                for (int p : { pStDiv, pStTrig, pStLen }) R.e[p] = std::round (R.e[p]);
                R.clk.bpm = clampd (R.clk.bpm + rr.bip() * 3.0, 20.0, 400.0);
            };
            R.run ((long) (6 * SR), nin, &o, nullptr, nullptr, every);
            if (! finite (o, 4.0)) ok = false;
            for (double x : o) peak = std::max (peak, std::abs (x));
        }
        std::printf ("  40 random-automation runs: %s, peak %.2f\n", ok ? "finite" : "BAD", peak);
        CHECK (ok, "stammer extremes");
    }
}

// ---------------------------------------------------------------------------------------------- Rend
static void testRend()
{
    std::printf ("== Rend\n");
    const Vec nz = noise ((long) (12 * SR), 21, 0.5);
    auto nin = [&] (long n, double& l, double& r)
    {
        const double t = (double) n / SR, env = std::exp (-std::fmod (t, 0.5) * 6.0);
        l = nz[(size_t) n] * env; r = nz[(size_t) (n + 5)] * env;
    };
    {
        Rig<RendInv> R; R.e[pRdTear] = 0; R.e[pRdScratch] = 0; Vec o, in; R.run ((long) (3 * SR), nin, &o, nullptr, &in);
        CHECK (maxDiff (o, in) == 0.0, "tear 0 not transparent");
        std::printf ("  Tear 0, Scratch 0: max diff %.1e\n", maxDiff (o, in));
    }
    static const char* mn[6] = { "Reverse", "Skip", "Tear", "Bit Shift", "Pitch Drop", "Freeze" };
    for (int mode = 0; mode < 6; ++mode)
    {
        Vec a, b, c, in;
        for (int k = 0; k < 3; ++k)
        {
            Rig<RendInv> R (k == 2 ? 777 : 5); R.e[pRdMode] = mode; R.e[pRdTear] = 100; R.e[pRdMix] = 100; R.e[pRdSync] = 4;
            Vec& dst = k == 0 ? a : (k == 1 ? b : c);
            R.run ((long) (6 * SR), nin, &dst, nullptr, k == 0 ? &in : nullptr);
        }
        double dif = 0, e = 0; for (size_t i = 0; i < a.size(); ++i) { dif += (a[i] - in[i]) * (a[i] - in[i]); e += in[i] * in[i]; }
        std::printf ("  mode %-10s: diff from input %.1f dB rel, rms %.3f, seed repeats %s, seed 777 %s\n", mn[mode], 10 * std::log10 (dif / e), rms (a, 0, (long) a.size()),
                     maxDiff (a, b) == 0.0 ? "yes" : "NO", maxDiff (a, c) > 0.01 ? "differs" : "SAME");
        CHECK (finite (a, 2.0), "nan/runaway"); CHECK (dif / e > 0.05, "mode %d does not change the signal", mode);
        CHECK (maxDiff (a, b) == 0.0, "seed not repeatable"); CHECK (maxDiff (a, c) > 0.01, "seeds identical");
    }
    // every zone x mode finite incl. smear extremes
    {
        bool ok = true;
        for (int mode = 0; mode < 6; ++mode) for (int z = 0; z < 7; ++z) for (double sm : { 0.0, 100.0 })
        {
            Rig<RendInv> R (z + 1); R.e[pRdMode] = mode; R.e[pRdZone] = z; R.e[pRdTear] = 100; R.e[pRdMix] = 100; R.e[pRdSync] = (z % 3 == 0) ? 0 : 6; R.e[pRdRate] = 100; R.e[pRdSmear] = sm; R.e[pRdBits] = 100;
            R.e[pRdScratch] = (z % 2) ? 100 : -100;
            Vec o; R.run ((long) (3 * SR), nin, &o); if (! finite (o, 3.0)) ok = false;
        }
        CHECK (ok, "zone/mode sweep"); std::printf ("  zone x mode x smear sweep (with full scratch): %s\n", ok ? "finite" : "BAD");
    }
    // scratch speed: 440 Hz sine, scratch 25/50/100 %, negative; zone 2
    {
        std::printf ("  scratch pitch (440 Hz in, speed = scratch*2):");
        for (double sc : { 25.0, 50.0, 100.0, -50.0, -100.0 })
        {
            Rig<RendInv> R; R.e[pRdTear] = 0; R.e[pRdMix] = 100; R.e[pRdScratch] = sc; R.e[pRdZone] = 2; R.e[pRdSmear] = 10;
            Vec o; R.run ((long) (3 * SR), [&] (long n, double& l, double& r) { l = r = sine (n, 440.0); }, &o);
            const double f = peakFreq (o, (long) (1.0 * SR), (long) (1.4 * SR), 100, 1200, 1.0);
            const double want = 440.0 * std::abs (sc) / 50.0;
            std::printf ("  %+.0f%%: %.0f Hz (want ~%.0f)", sc, f, want);
            CHECK (std::abs (f / want - 1.0) < 0.06, "scratch pitch");
            CHECK (finite (o), "nan");
        }
        std::printf ("\n");
        Rig<RendInv> R; R.e[pRdTear] = 0; R.e[pRdScratch] = -70; Vec o; R.run ((long) (1.5 * SR), nin, &o);
        std::printf ("  Omens: Scratch %.2f (want 0.70), Tear %.2f\n", R.m.om[1], R.m.om[0]);
        CHECK (std::abs (R.m.om[1] - 0.7) < 0.05, "scratch omen");
    }
    // extremes with automation
    {
        sk::Rng rr; rr.seed (5); bool ok = true; double peak = 0;
        for (int trial = 0; trial < 30; ++trial)
        {
            Rig<RendInv> R (trial + 1, 40.0 + rr.uni() * 250.0); Vec o;
            auto every = [&] (long)
            {
                for (int p : { pRdZone, pRdMode, pRdTear, pRdScratch, pRdRate, pRdMix, pRdBits, pRdSmear, pRdSync })
                    if (rr.chance (0.03) || R.n == 0) R.e[p] = kParams[p].lo + (kParams[p].hi - kParams[p].lo) * (rr.chance (0.4) ? (rr.chance (0.5) ? 0.0 : 1.0) : rr.uni());
                for (int p : { pRdZone, pRdMode, pRdSync }) R.e[p] = std::round (R.e[p]);
            };
            R.run ((long) (6 * SR), nin, &o, nullptr, nullptr, every);
            if (! finite (o, 4.0)) ok = false;
            for (double x : o) peak = std::max (peak, std::abs (x));
        }
        std::printf ("  30 random-automation runs: %s, peak %.2f\n", ok ? "finite" : "BAD", peak);
        CHECK (ok, "rend extremes");
    }
}

// ---------------------------------------------------------------------------------------------- Stillness
static void testStill()
{
    std::printf ("== Stillness\n");
    const Vec nz = noise ((long) (14 * SR), 31, 0.5);
    {
        Rig<StillInv> R; Vec o, in; R.run ((long) (2 * SR), [&] (long n, double& l, double& r) { l = nz[(size_t) n]; r = nz[(size_t) n + 3]; }, &o, nullptr, &in);
        CHECK (maxDiff (o, in) == 0.0, "1x not transparent");
        std::printf ("  1x neutral: max diff %.1e\n", maxDiff (o, in));
    }
    // pitch preserved at 0.25 .. 8x
    {
        std::printf ("  sine 440 Hz, pitch estimate at stretch:");
        for (double S : { 0.25, 0.5, 1.5, 2.0, 4.0, 8.0 })
        {
            Rig<StillInv> R; R.e[pSlStretch] = S; R.e[pSlMix] = 100; R.e[pSlSmear] = 40;
            Vec o; R.run ((long) (5 * SR), [&] (long n, double& l, double& r) { l = r = sine (n, 440.0); }, &o);
            double amp = 0; const double f = peakFreq (o, (long) (2.0 * SR), (long) (2.6 * SR), 300, 700, 0.5, &amp);
            std::printf ("  %.2fx: %.1f Hz (amp %.2f, rms %.3f)", S, f, amp, rms (o, (long) (2 * SR), (long) (5 * SR)));
            CHECK (std::abs (f - 440.0) < 8.0, "pitch %.1f at %.2fx", f, S);
            CHECK (finite (o), "nan");
        }
        std::printf ("\n");
        std::printf ("  pitch +12 st at 1x:");
        Rig<StillInv> R; R.e[pSlStretch] = 1.0; R.e[pSlPitch] = 12; R.e[pSlMix] = 100; Vec o;
        R.run ((long) (4 * SR), [&] (long n, double& l, double& r) { l = r = sine (n, 440.0); }, &o);
        const double f = peakFreq (o, (long) (2.0 * SR), (long) (2.6 * SR), 300, 1500, 0.5);
        std::printf ("  %.1f Hz (want 880)\n", f);
        CHECK (std::abs (f - 880.0) < 15.0, "pitch shift");
    }
    // spectral movement rate: linear chirp 300 Hz + 100 Hz/s, stretch 1 (reference, via pitch 0.1st), 2x, 0.5x
    {
        std::printf ("  chirp slope (input 100 Hz/s):");
        for (double S : { 2.0, 4.0, 0.5 })
        {
            Rig<StillInv> R; R.e[pSlStretch] = S; R.e[pSlMix] = 100; R.e[pSlSmear] = 20; R.e[pSlGrain] = 120;
            Vec o; R.run ((long) (9 * SR), [&] (long n, double& l, double& r) { const double t = (double) n / SR; l = r = 0.5 * std::sin (sk::twoPi * (300.0 * t + 50.0 * t * t)); }, &o);
            std::vector<double> sl; const double sp = S >= 4.0 ? 0.5 : (S >= 1.0 ? 0.8 : 0.25);
            for (double t = 3.0; t < 6.5; t += 0.1)
            {
                const double f1 = peakFreq (o, (long) (t * SR), (long) ((t + 0.2) * SR), 150, 1800, 2.0);
                const double f2 = peakFreq (o, (long) ((t + sp) * SR), (long) ((t + sp + 0.2) * SR), 150, 1800, 2.0);
                sl.push_back ((f2 - f1) / sp);
            }
            std::sort (sl.begin(), sl.end());
            const double med = sl[sl.size() / 2];
            std::printf ("  %.1fx: median %.0f Hz/s (want %.0f)", S, med, 100.0 / S);
            CHECK (std::abs (med / (100.0 / S) - 1.0) < 0.35, "stretch rate %.1f", S);
        }
        std::printf ("\n");
    }
    // freeze steady for 5 s
    {
        Rig<StillInv> R; R.e[pSlMix] = 100; R.e[pSlSmear] = 40; R.e[pSlGrain] = 90;
        Vec o;
        auto every = [&] (long n) { R.e[pSlFreeze] = n >= (long) (3.0 * SR) ? 1.0 : 0.0; };
        // a pad-like input: two sines and noise, gone after freeze
        R.run ((long) (10 * SR), [&] (long n, double& l, double& r) { const double on = n < (long) (3.0 * SR) ? 1.0 : 0.0; l = r = on * (sine (n, 220.0, 0.3) + sine (n, 331.0, 0.2) + 0.2 * nz[(size_t) n]); }, &o, nullptr, nullptr, every);
        double mn = 1e9, mx = 0;
        for (double t = 4.5; t < 9.5; t += 0.1) { const double v = rms (o, (long) (t * SR), (long) ((t + 0.1) * SR)); mn = std::min (mn, v); mx = std::max (mx, v); }
        std::printf ("  freeze 4.5-9.5 s: 100 ms rms range %.3f .. %.3f (%.1f dB), Hold omen %.2f\n", mn, mx, 20 * std::log10 (mx / (mn + 1e-12)), R.m.om[0]);
        CHECK (mn > 0.02 && 20 * std::log10 (mx / (mn + 1e-12)) < 5.0, "freeze not steady");
        CHECK (finite (o), "nan");
        // shimmer, not buzz: spectral flatness-ish check: the 100 ms rms varies a little but no strong periodic line at the grain rate
    }
    // holdIn blends the freeze in
    {
        double lv[3];
        int i = 0;
        for (double h : { 0.0, 0.5, 1.0 })
        {
            Rig<StillInv> R; R.e[pSlMix] = 100; R.e[pSlStretch] = 1.0; Vec o;
            auto every = [&] (long n) { R.m.holdIn = n >= (long) (2.0 * SR) ? h : 0.0; };
            R.run ((long) (6 * SR), [&] (long n, double& l, double& r) { const double on = n < (long) (2.0 * SR) ? 1.0 : 0.0; l = r = on * sine (n, 330.0, 0.4); }, &o, nullptr, nullptr, every);
            lv[i++] = rms (o, (long) (4 * SR), (long) (6 * SR));
        }
        std::printf ("  holdIn 0 / 0.5 / 1 after the input stops: level %.4f / %.4f / %.4f\n", lv[0], lv[1], lv[2]);
        CHECK (lv[0] < 1e-6 && lv[1] > 0.02 && lv[2] > 0.05, "holdIn blend");
    }
    // extremes
    {
        sk::Rng rr; rr.seed (17); bool ok = true; double peak = 0;
        for (int trial = 0; trial < 30; ++trial)
        {
            Rig<StillInv> R (trial + 1, 40.0 + rr.uni() * 250.0); Vec o;
            auto every = [&] (long)
            {
                for (int p : { pSlStretch, pSlFreeze, pSlGrain, pSlSmear, pSlPitch, pSlMix, pSlSync, pSlPos, pSlWidth })
                    if (rr.chance (0.03) || R.n == 0) R.e[p] = kParams[p].lo + (kParams[p].hi - kParams[p].lo) * (rr.chance (0.4) ? (rr.chance (0.5) ? 0.0 : 1.0) : rr.uni());
                R.e[pSlSync] = std::round (R.e[pSlSync]); R.e[pSlFreeze] = R.e[pSlFreeze] > 0.5 ? 1.0 : 0.0;
                R.m.holdIn = rr.chance (0.01) ? rr.uni() : R.m.holdIn;
            };
            R.run ((long) (7 * SR), [&] (long n, double& l, double& r) { l = nz[(size_t) n]; r = nz[(size_t) n + 9]; }, &o, nullptr, nullptr, every);
            if (! finite (o, 6.0)) ok = false;
            for (double x : o) peak = std::max (peak, std::abs (x));
        }
        std::printf ("  30 random-automation runs: %s, peak %.2f\n", ok ? "finite" : "BAD", peak);
        CHECK (ok, "still extremes");
    }
}

// ---------------------------------------------------------------------------------------------- CPU
template <class M>
static double cpu (const char* name, std::function<void (double*)> setup, const char* what)
{
    Rig<M> R; setup (R.e);
    const long N = (long) (10 * SR); double sink = 0;
    sk::Rng r; r.seed (1);
    auto t0 = std::chrono::steady_clock::now();
    for (long i = 0; i < N; ++i, ++R.n)
    {
        if (R.n % kCtl == 0) R.m.control (R.e, R.clk);
        double l = 0.4 * r.bip(), rr = 0.4 * r.bip();
        R.m.process (l, rr); sink += l + rr;
        if ((R.n + 1) % kCtl == 0) R.clk.beat += kCtl * R.clk.bpm / (60.0 * SR);
    }
    const double us = std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count() / (double) N;
    std::printf ("  %-10s %-34s %.4f us/sample (%.2f%% of one core at 48k)%s\n", name, what, us, us * 48000.0 / 1.0e4, sink == 12345.678 ? "!" : "");
    return us;
}

int main()
{
    testHalt(); testStammer(); testRend(); testStill();
    std::printf ("== CPU (10 s of noise)\n");
    cpu<HaltInv> ("Halt", [] (double* e) { e[pHtMode] = 0; e[pHtSpeed] = 60; e[pHtWow] = 50; e[pHtFlutter] = 50; }, "manual 60% (engaged)");
    cpu<HaltInv> ("Halt", [] (double*) {}, "idle");
    cpu<StammerInv> ("Stammer", [] (double* e) { e[pStTrig] = 0; e[pStDiv] = 3; e[pStPitch] = 2; e[pStGate] = 50; }, "always, 1/32, pitch step");
    cpu<StammerInv> ("Stammer", [] (double* e) { e[pStTrig] = 2; }, "idle");
    cpu<RendInv> ("Rend", [] (double* e) { e[pRdTear] = 100; e[pRdMode] = 2; e[pRdSync] = 6; e[pRdScratch] = 60; e[pRdMix] = 100; }, "tear mode, 1/32 + scratch");
    cpu<RendInv> ("Rend", [] (double* e) { e[pRdTear] = 0; }, "idle");
    cpu<StillInv> ("Stillness", [] (double* e) { e[pSlStretch] = 4; e[pSlGrain] = 10; e[pSlSmear] = 100; e[pSlWidth] = 100; }, "4x, 10 ms grains, smear 100");
    cpu<StillInv> ("Stillness", [] (double* e) { e[pSlStretch] = 2; }, "2x, 90 ms grains");
    cpu<StillInv> ("Stillness", [] (double*) {}, "idle (1x)");
    std::printf (fails ? "\n%d FAILURES\n" : "\nALL OK\n", fails);
    return fails ? 1 : 0;
}
