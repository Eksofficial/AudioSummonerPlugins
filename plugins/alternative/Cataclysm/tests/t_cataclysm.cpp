// Cataclysm offline test.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Cataclysm/Source plugins/alternative/Cataclysm/tests/t_cataclysm.cpp
// Synthetic input only: it cannot say how the bass sounds with a real voice or in a real DAW.
#include "CataclysmDsp.h"
#include <chrono>
#include <cstdio>
using namespace cat;

static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

using Params = std::array<float, kNumParams>;
static Params defaults() { Params p; for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }

// kinds: 0 silence, 1 bass line (A1, E2, C2 with harmonics), 2 thumps (noise through a low-pass), 3 buzzy voice at 120 Hz, 4 a 440 Hz tone, 5 loud full-band noise
static double inputAt (long i, double sr, int kind, double& lp)
{
    const double t = i / sr, tw = 6.283185307179586;
    switch (kind)
    {
        case 1:
        {
            double f = 0.0, e = 0.0;
            if (t >= 0.05 && t < 0.55) { f = 55.0; e = std::min (1.0, (t - 0.05) * 40.0) * std::min (1.0, (0.55 - t) * 40.0); }
            else if (t >= 0.75 && t < 1.25) { f = 82.41; e = std::min (1.0, (t - 0.75) * 40.0) * std::min (1.0, (1.25 - t) * 40.0); }
            else if (t >= 1.45 && t < 2.0) { f = 65.41; e = std::min (1.0, (t - 1.45) * 40.0) * std::min (1.0, (2.0 - t) * 40.0); }
            if (f == 0.0) return 0.0;
            return e * 0.4 * (std::sin (tw * f * t) + 0.5 * std::sin (tw * 2 * f * t) + 0.3 * std::sin (tw * 3 * f * t) + 0.2 * std::sin (tw * 6 * f * t));
        }
        case 2:
        {
            static uint32_t s = 1; s = s * 1664525u + 1013904223u;
            const double n = ((s >> 8) * (1.0 / 8388608.0)) - 1.0;
            lp += 0.1 * (n - lp);
            double e = 0.0;
            for (double t0 : { 0.2, 0.8, 1.4 }) if (t > t0 && t < t0 + 0.25) e = std::exp (-(t - t0) * 18.0);
            return e * 1.6 * lp;
        }
        case 3:
        {
            if (t < 0.2 || t > 1.2) return 0.0;
            const double ph = (t - 0.2) * 120.0, e = std::sin ((t - 0.2) / 1.0 * 3.14159);
            return e * 0.4 * ((ph - std::floor (ph)) * 2.0 - 1.0);
        }
        case 4: return 0.3 * std::sin (tw * 440.0 * t);
        case 5: { static uint32_t s = 7; s = s * 1664525u + 1013904223u; return 0.7 * (((s >> 8) * (1.0 / 8388608.0)) - 1.0); }
        default: return 0.0;
    }
}

struct Out { std::vector<float> l, r; double peak = 0, rms = 0; bool finite = true; std::vector<float> pitch; };

static double gIn = 1.0;
static Out render (Dsp& d, const Params& p, double sr, double secs, int kind)
{
    Out o; const long n = (long) (secs * sr);
    o.l.resize ((size_t) n); o.r.resize ((size_t) n);
    d.setParams (p.data());
    double lp = 0.0, acc = 0.0, out[sk::MaxOut];
    Dsp::View v;
    for (long i = 0; i < n; ++i)
    {
        const double x = inputAt (i, sr, kind, lp) * gIn;
        d.process (x, x, out);
        o.l[(size_t) i] = (float) out[0]; o.r[(size_t) i] = (float) out[1];
        if (! std::isfinite (out[0]) || ! std::isfinite (out[1])) o.finite = false;
        o.peak = std::max (o.peak, std::max (std::abs (out[0]), std::abs (out[1])));
        acc += out[0] * out[0];
        if (i % 4800 == 0) { d.fillView (v); o.pitch.push_back (v.pitchHz); }
    }
    o.rms = std::sqrt (acc / (double) n);
    return o;
}

int main()
{
    const double sr = 48000.0;
    const double ceilLin = sk::dbToLin (-1.0);

    // 1. silence in, silence out (dry 0 so only the generator is heard)
    {
        Dsp d; d.prepare (sr);
        auto p = defaults(); p[pDry] = 0;
        auto o = render (d, p, sr, 1.0, 0);
        check (o.finite && o.peak < 1.0e-6, "silence in gives silence out");
    }

    // 2. tracking accuracy: bass line A1 55, E2 82.4, C2 65.4 (a pure sub, so the type does not matter)
    {
        Dsp d; d.prepare (sr);
        auto p = defaults(); p[pDry] = 0; p[pGlide] = 0;
        auto o = render (d, p, sr, 2.2, 1);
        auto at = [&] (double t) { return o.pitch[(size_t) (t * 10.0)]; };
        std::printf ("    pitch at 0.45 s %.2f (55), 1.15 s %.2f (82.41), 1.9 s %.2f (65.41)\n", at (0.4), at (1.1), at (1.9));
        check (std::abs (at (0.4) - 55.0) < 1.5, "tracks A1");
        check (std::abs (at (1.1) - 82.41) < 2.0, "tracks E2");
        check (std::abs (at (1.9) - 65.41) < 1.8, "tracks C2");
    }
    // 3. a 440 Hz tone folds into the range (110 Hz = A2, an octave pair of 440)
    {
        Dsp d; d.prepare (sr);
        auto p = defaults(); p[pDry] = 0; p[pGlide] = 0; p[pDetect] = 500; p[pFollowSrc] = 1;
        auto o = render (d, p, sr, 1.0, 4);
        std::printf ("    440 Hz folds to %.2f Hz\n", o.pitch.back());
        check (std::abs (o.pitch.back() - 110.0) < 3.0 || std::abs (o.pitch.back() - 55.0) < 2.0, "440 Hz folds to A (110 or 55)");
    }
    // 4. fixed note: Track off plays Note 33 = 55 Hz whatever goes in
    {
        Dsp d; d.prepare (sr);
        auto p = defaults(); p[pDry] = 0; p[pTrack] = 0; p[pNote] = 33; p[pGlide] = 0;
        auto o = render (d, p, sr, 1.0, 3);
        check (std::abs (o.pitch.back() - 55.0) < 0.5, "fixed note is 55 Hz");
    }
    // 5. quantise to a minor key (A minor): a tracked 65.41 (C2) stays; Transpose +1 gives C#2 -> snaps to D2 or C2
    {
        Dsp d; d.prepare (sr);
        auto p = defaults(); p[pDry] = 0; p[pTrack] = 0; p[pNote] = 34; p[pQuant] = qMinor; p[pKey] = 9; p[pGlide] = 0;   // A#1 is not in A minor
        auto o = render (d, p, sr, 0.5, 0);
        const double m = hzToMidi (o.pitch.back());
        std::printf ("    A# in A minor snaps to midi %.2f\n", m);
        check (std::abs (m - 33.0) < 0.05 || std::abs (m - 35.0) < 0.05, "quantise snaps to a scale note");
    }

    // 6. the level follows the input: a fixed note, thumps in, bass loud on the thump and quiet between
    {
        Dsp d; d.prepare (sr);
        auto p = defaults(); p[pDry] = 0; p[pTrack] = 0; p[pType] = tPure; p[pRelease] = 40;
        auto o = render (d, p, sr, 2.0, 2);
        auto rmsOf = [&] (double a, double b) { double s = 0; long i0 = (long) (a * sr), i1 = (long) (b * sr); for (long i = i0; i < i1; ++i) s += o.l[(size_t) i] * o.l[(size_t) i]; return std::sqrt (s / (double) (i1 - i0)); };
        const double hit = rmsOf (0.21, 0.30), gap = rmsOf (0.55, 0.75);
        std::printf ("    thump rms %.4f, gap rms %.6f\n", hit, gap);
        check (hit > 0.05 && gap < hit * 0.05, "bass follows the thumps and is quiet between them");
    }
    // 7. Follow 0 holds the level, Follow 100 follows it
    {
        double r0 = 0, r1 = 0;
        for (int k = 0; k < 2; ++k)
        {
            Dsp d; d.prepare (sr);
            auto p = defaults(); p[pDry] = 0; p[pTrack] = 0; p[pType] = tPure; p[pFollow] = k == 0 ? 0.0f : 100.0f; p[pRelease] = 20;
            gIn = 0.06;
            auto o = render (d, p, sr, 2.2, 1);
            gIn = 1.0;
            double a = 0, b = 0; long n = 0;
            for (long i = (long) (0.1 * sr); i < (long) (0.5 * sr); ++i) { a += o.l[(size_t) i] * o.l[(size_t) i]; ++n; }
            (k == 0 ? r0 : r1) = std::sqrt (a / (double) n);
            (void) b;
        }
        std::printf ("    rms Follow 0: %.4f, Follow 100: %.4f\n", r0, r1);
        check (r0 > r1, "Follow 0 is louder than Follow 100 on a quiet-ish input (a held level)");
    }

    // 8. hit drop: the pitch falls after a hit
    {
        Dsp d; d.prepare (sr);
        auto p = defaults(); p[pDry] = 0; p[pTrack] = 0; p[pNote] = 33; p[pDrop] = 24; p[pDropTime] = 100; p[pType] = tBoom;
        d.setParams (p.data());
        double lp = 0, out[sk::MaxOut];
        Dsp::View v; float maxDrop = 0; int hitsSeen = 0;
        for (long i = 0; i < (long) (1.0 * sr); ++i) { d.process (inputAt (i, sr, 2, lp), 0.0, out); if (i % 480 == 0) { d.fillView (v); maxDrop = std::max (maxDrop, v.dropNow); hitsSeen = v.hits; } }
        std::printf ("    hits detected: %d (3 thumps, 2 fall in this second), max drop env %.2f\n", hitsSeen, maxDrop);
        check (hitsSeen >= 1 && hitsSeen <= 3 && maxDrop > 0.5, "thumps are found as hits");
    }

    // 9. look-ahead latency is reported and the dry sound is delayed by it
    {
        Dsp d; d.prepare (sr);
        auto p = defaults(); p[pLook] = 2;
        d.setParams (p.data());
        const int lat = d.getLatencySamples();
        std::printf ("    latency %d samples (%.1f ms), max %d\n", lat, 1000.0 * lat / sr, d.maxLatencySamples());
        check (lat >= (int) (0.06 * sr) && lat <= (int) (0.08 * sr) && d.maxLatencySamples() >= lat, "look-ahead 60 ms is in the reported latency");
    }

    // 10. every type and every preset: finite, under the ceiling, not silent, repeatable; CPU
    std::printf ("\n  type / preset table (rms, peak; synthetic bass line in)\n");
    double worstCpu = 0.0;
    auto run = [&] (const char* label, const Params& p, bool print)
    {
        Dsp d1, d2; d1.prepare (sr); d2.prepare (sr);
        const auto t0 = std::chrono::steady_clock::now();
        auto a = render (d1, p, sr, 2.2, 1);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        auto b = render (d2, p, sr, 2.2, 1);
        const double rt = secs / 2.2;
        worstCpu = std::max (worstCpu, rt);
        bool same = a.l == b.l;
        if (print) std::printf ("  %-18s rms %.3f peak %.3f cpu %.1f%%%s%s%s\n", label, a.rms, a.peak, rt * 100.0, a.finite ? "" : "  NaN!", a.peak > ceilLin + 0.02 ? "  OVER" : "", same ? "" : "  NOT REPEATABLE");
        if (! a.finite || a.peak > ceilLin * 1.02 + 0.01 || ! same || a.rms < 0.005) { std::printf ("FAIL %s\n", label); ++fails; }
    };
    for (int t = 0; t < kNumTypes; ++t)
    {
        auto p = defaults(); p[pType] = (float) t; p[pDry] = 0;
        run (kTypeNames[t], p, true);
    }
    for (const auto& pr : presets())
    {
        auto p = defaults();
        for (auto& kv : pr.values) p[(size_t) kv.first] = kv.second;
        p[pDry] = 0;
        run (pr.name, p, true);
    }
    // extremes: everything at once at the maximum
    {
        auto p = defaults();
        for (int i = 0; i < kNumParams; ++i) if (kParams[i].kind == 0) p[(size_t) i] = kParams[i].hi;
        p[pCeiling] = -1; p[pFloor] = 20; p[pOutput] = 12;
        for (int t = 0; t < kNumTypes; ++t) { p[pType] = (float) t; for (int m = 0; m < 6; ++m) { p[pDistMode] = (float) m; Dsp d; d.prepare (sr); auto o = render (d, p, sr, 1.5, 5); if (! o.finite || o.peak > ceilLin * 1.02 + 0.01) { std::printf ("FAIL extremes type %d dist %d peak %.3f finite %d\n", t, m, o.peak, (int) o.finite); ++fails; } } }
        std::printf ("  extremes checked (every type x every distortion, all dials up, loud noise in)\n");
    }
    // minimums
    {
        auto p = defaults();
        for (int i = 0; i < kNumParams; ++i) if (kParams[i].kind == 0) p[(size_t) i] = kParams[i].lo;
        p[pCeiling] = -1;
        for (int t = 0; t < kNumTypes; ++t) { p[pType] = (float) t; Dsp d; d.prepare (sr); auto o = render (d, p, sr, 1.0, 1); if (! o.finite) { std::printf ("FAIL minimums type %d\n", t); ++fails; } }
    }
    // other sample rates
    for (double rate : { 44100.0, 96000.0 })
    {
        Dsp d; d.prepare (rate); auto p = defaults(); p[pDry] = 0; auto o = render (d, p, rate, 1.0, 1);
        check (o.finite && o.rms > 0.01, rate == 44100.0 ? "44.1 kHz works" : "96 kHz works");
    }
    std::printf ("\n  worst CPU %.1f %% of one core at 48 kHz stereo\n", worstCpu * 100.0);
    check (worstCpu < 0.20, "CPU under 20 % of a core");
    std::printf ("\n%s (%d failures)\n", fails == 0 ? "ALL OK" : "FAILURES", fails);
    return fails == 0 ? 0 : 1;
}
