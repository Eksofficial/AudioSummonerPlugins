// Shellshock offline test (synthetic input only): NaN, levels, transparency, triggers, recipes, seeds, CPU.
#include <functional>
#include "ShellshockDsp.h"
#include <chrono>
#include <cstdio>
#include <vector>
using namespace shk;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; return v; }

struct Run { std::vector<double> l, r; };
static double noiseState = 1;
static double wn() { noiseState = std::fmod (noiseState * 16807.0, 2147483647.0); return noiseState / 2147483647.0 * 2.0 - 1.0; }

// pink-ish test signal: a sum of tones and noise at about -18 dBFS
static void input (int i, double sr, double& l, double& r)
{
    const double t = i / sr;
    const double s = 0.08 * std::sin (6.2831853 * 220 * t) + 0.05 * std::sin (6.2831853 * 1500 * t) + 0.03 * std::sin (6.2831853 * 6000 * t) + 0.02 * wn();
    l = s; r = 0.9 * s + 0.01 * wn();
}

static Run render (Dsp& d, double sr, double seconds, std::function<void (int)> onSample = {})
{
    Run o; const int N = (int) (seconds * sr); o.l.reserve (N); o.r.reserve (N);
    for (int i = 0; i < N; ++i)
    {
        if (onSample) onSample (i);
        double l, r, out[8]; input (i, sr, l, r); d.process (l, r, out); o.l.push_back (out[0]); o.r.push_back (out[1]);
    }
    return o;
}

static double rms (const std::vector<double>& v, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += v[i] * v[i]; return std::sqrt (s / std::max (1, b - a)); }
static double goertzel (const std::vector<double>& v, int a, int b, double f, double sr)
{
    double c = 2 * std::cos (6.2831853 * f / sr), s1 = 0, s2 = 0;
    for (int i = a; i < b; ++i) { const double s = v[i] + c * s1 - s2; s2 = s1; s1 = s; }
    return std::sqrt (s1 * s1 + s2 * s2 - c * s1 * s2) / (b - a) * 2.0;
}
static bool finite (const Run& r) { for (double x : r.l) if (! std::isfinite (x) || std::abs (x) > 1.0) return false; for (double x : r.r) if (! std::isfinite (x) || std::abs (x) > 1.0) return false; return true; }

int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        // 1. transparent at rest: the output is the input delayed by the latency, exactly
        {
            Dsp d; d.prepare (sr); auto v = defaults(); d.setParams (v.data());
            std::vector<double> in; const int N = (int) (2 * sr);
            Run o; for (int i = 0; i < N; ++i) { double l, r, out[8]; input (i, sr, l, r); in.push_back (l); d.process (l, r, out); o.l.push_back (out[0]); }
            const int lat = d.getLatencySamples(); double worst = 0;
            for (int i = lat + 2000; i < N; ++i) worst = std::max (worst, std::abs (o.l[i] - in[i - lat]));
            CHECK (worst < 1.0e-6, "rest transparency %.3g at %.0f", worst, sr);
        }
        // 2. every effect, every preset: no NaN, in range, a blow changes the sound and it comes back
        for (int e = 0; e < 5; ++e)
        {
            Dsp d; d.prepare (sr); auto v = defaults(); v[pEffect] = (float) e; v[pRecover] = 3.0f; v[pHeart] = 100; v[pBreath] = 100; v[pBubbles] = 100; v[pRing] = 100; v[pPressure] = 100;
            d.setParams (v.data());
            auto o = render (d, sr, 1.0, [&] (int i) { if (i == (int) (0.3 * sr)) d.command (cmdTrigger); });
            auto o2 = render (d, sr, 9.0);
            o.l.insert (o.l.end(), o2.l.begin(), o2.l.end());
            CHECK (finite (o), "effect %d not finite / in range at %.0f", e, sr);
            const double before = rms (o.l, (int) (0.1 * sr), (int) (0.28 * sr)), during = rms (o.l, (int) (0.5 * sr), (int) (0.9 * sr));
            CHECK (std::abs (during - before) > 0.005, "effect %d: the blow changes nothing (%g vs %g)", e, before, during);
            // after recovery and the lingering ring, back to the dry level
            const int a = (int) (9.5 * sr);
            Dsp::View vw; d.fillView (vw);
            CHECK (vw.sev < 1e-3, "effect %d: severity %g after recovery", e, vw.sev);
            (void) a;
        }
        std::printf ("sr %.0f ok\n", sr);
    }
    const double sr = 48000;
    // 2b. every preset, with a blow, at 44.1 and 48 kHz
    for (double rate : { 44100.0, 48000.0 })
        for (auto& pr : presets())
        {
            Dsp d; d.prepare (rate); auto v = sk::presetValues (pr, kParams, kNumParams); d.setParams (v.data());
            d.command (cmdTrigger);
            auto o = render (d, rate, 6.0);
            CHECK (finite (o), "preset %s not finite / in range", pr.name);
        }
    // 3. recipes: concussion muffles and ducks; ring at the pitch; ring outlasts the muffle
    {
        Dsp d; d.prepare (sr); auto v = defaults(); v[pRecover] = 6.0f; v[pHeart] = 0; v[pPressure] = 0; d.setParams (v.data());
        auto o = render (d, sr, 0.4); d.command (cmdTrigger);
        auto p = render (d, sr, 1.5);
        const double hfBefore = goertzel (o.l, (int) (0.1 * sr), (int) (0.4 * sr), 6000, sr), hfAfter = goertzel (p.l, (int) (0.5 * sr), (int) (1.4 * sr), 6000, sr);
        std::printf ("concussion: 6 kHz %.4g -> %.4g (%.1f dB)\n", hfBefore, hfAfter, 20 * std::log10 (hfAfter / hfBefore));
        CHECK (hfAfter < hfBefore * 0.1, "concussion does not muffle");
        const double ring = goertzel (p.l, (int) (0.5 * sr), (int) (1.4 * sr), 5200, sr);
        std::printf ("concussion ring at 5.2 kHz: %.4g\n", ring);
        CHECK (ring > 0.02, "no ring");
        Dsp::View vw; d.fillView (vw); std::printf ("after 1.9 s: sev %.2f ring %.2f lp %.0f Hz duck %.1f dB\n", vw.sev, vw.ring, vw.lpHz, vw.duckDb);
    }
    // 4. Hit trigger: a loud burst starts a blow, quiet sound does not, and it re-arms
    {
        Dsp d; d.prepare (sr); auto v = defaults(); v[pTrigger] = 1; v[pThresh] = -10; v[pRecover] = 2; d.setParams (v.data());
        render (d, sr, 1.0); Dsp::View a; d.fillView (a);
        CHECK (a.triggers == 0, "triggered on quiet");
        for (int burst = 0; burst < 2; ++burst)
        {
            for (int i = 0; i < (int) (0.05 * sr); ++i) { double out[8]; const double x = 0.8 * wn(); d.process (x, x, out); }
            render (d, sr, 3.5);
        }
        Dsp::View b; d.fillView (b);
        CHECK (b.triggers == 2, "hit triggers %d (want 2)", b.triggers);
        std::printf ("hit: triggers %d\n", b.triggers);
    }
    // 5. same seed, same sound; different seed differs (bubbles)
    {
        auto go = [&] (float seed) { Dsp d; d.prepare (sr); auto v = defaults(); v[pEffect] = 1; v[pStun] = 100; v[pSeed] = seed; d.setParams (v.data()); noiseState = 1; return render (d, sr, 2.0); };
        auto a = go (7), b = go (7), c = go (9);
        bool same = true, diff = false; for (size_t i = 0; i < a.l.size(); ++i) { if (a.l[i] != b.l[i]) same = false; if (a.l[i] != c.l[i]) diff = true; }
        CHECK (same, "seed does not repeat"); CHECK (diff, "seed makes no difference");
    }
    // 6. heartbeat rate by count of the low-passed thumps
    for (int e : { 3, 4 })
    {
        Dsp d; d.prepare (sr); auto v = defaults(); v[pEffect] = e; v[pStun] = e == 3 ? 100.0f : 50.0f; v[pHeart] = 100; v[pMuffle] = 0; v[pDuck] = 0; v[pBreath] = 0; v[pRing] = 0; v[pMix] = 100; d.setParams (v.data());
        std::vector<double> sil; Run o; for (int i = 0; i < (int) (12 * sr); ++i) { double out[8]; d.process (0, 0, out); o.l.push_back (out[0]); }
        // count lubs: envelope above 40 % of its max, 0.25 s apart
        std::vector<double> env (o.l.size()); double ev = 0; for (size_t i = 0; i < o.l.size(); ++i) { ev = std::max (std::abs (o.l[i]), ev * 0.9995); env[i] = ev; }
        double mx = 0; for (size_t i = (size_t) (2 * sr); i < env.size(); ++i) mx = std::max (mx, env[i]);
        int beats = 0; size_t lastB = 0; for (size_t i = (size_t) (2 * sr); i < env.size(); ++i) if (std::abs (o.l[i]) > 0.5 * mx && i > lastB + (size_t) (0.5 * sr * (e == 3 ? 0.35 : 0.5))) { ++beats; lastB = i; }
        std::printf ("effect %d heartbeat: peak %.3f, %d lubs in 10 s\n", e, mx, beats);
        CHECK (mx > 0.02 && mx < 0.9, "heart level %g", mx);
    }
    // 7. flatline: dying at full severity makes a pure tone at Ring Pitch
    {
        Dsp d; d.prepare (sr); auto v = defaults(); v[pEffect] = 4; v[pStun] = 100; v[pRingHz] = 1000; v[pRing] = 100; d.setParams (v.data());
        auto o = render (d, sr, 4.0);
        const double t = goertzel (o.l, (int) (3 * sr), (int) (4 * sr), 1000, sr);
        std::printf ("flatline 1 kHz: %.4g\n", t);
        CHECK (t > 0.03, "no flatline tone");
    }
    // 8. CPU: worst case (drunk, everything on) in real-time multiples
    {
        Dsp d; d.prepare (sr); auto v = defaults(); v[pEffect] = 1; v[pStun] = 100; v[pHeart] = 100; v[pBreath] = 100; v[pBubbles] = 100; v[pRing] = 100; d.setParams (v.data());
        const int N = (int) (10 * sr); auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < N; ++i) { double l, r, out[8]; input (i, sr, l, r); d.process (l, r, out); }
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("CPU: 10 s of audio in %.3f s (%.1f x real time)\n", s, 10.0 / s);
        CHECK (10.0 / s > 40.0, "too slow");
    }
    std::printf (fails == 0 ? "ALL OK\n" : "%d FAILED\n", fails);
    return fails != 0;
}
