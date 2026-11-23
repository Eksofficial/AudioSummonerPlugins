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
        auto p = defaults(); p[pDry] = 0; p[pGlide] = 0; p[pFold] = 0;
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
            auto p = defaults(); p[pDry] = 0; p[pTrack] = 0; p[pType] = tPure; p[pFollow] = k == 0 ? 0.0f : 100.0f; p[pRelease] = 20; p[pAuto] = 0; p[pSqueeze] = 0; p[pGlue] = 0;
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


    // 8b. Auto Level: a quiet source (-40 dBFS) drives the bass fully with Auto 100 and weakly with Auto 0
    {
        double lv[2] = {};
        for (int k = 0; k < 2; ++k)
        {
            Dsp d; d.prepare (sr);
            auto p = defaults(); p[pDry] = 0; p[pTrack] = 0; p[pFollow] = 100; p[pAuto] = k == 0 ? 0.0f : 100.0f; p[pThresh] = -50; p[pWindow] = 30; p[pRelease] = 300;
            d.setParams (p.data());
            double out[sk::MaxOut]; Dsp::View v; double sum = 0; int n = 0;
            for (long i = 0; i < (long) (1.5 * sr); ++i)
            {
                const double x = 0.01 * std::sin (6.283185307179586 * 55.0 * i / sr);
                d.process (x, x, out);
                if (i > (long) (0.8 * sr) && i % 64 == 0) { d.fillView (v); sum += v.level; ++n; }
            }
            lv[k] = sum / n;
        }
        std::printf ("    level of a -40 dBFS source: Auto 0 %.2f, Auto 100 %.2f\n", lv[0], lv[1]);
        check (lv[1] > 0.85 && lv[0] < 0.6, "Auto Level lets a quiet source drive the bass fully");
    }

    // 8c. Squeeze evens the bass out: two notes 12 dB apart come out closer together
    {
        double ratio[2] = {};
        for (int k = 0; k < 2; ++k)
        {
            Dsp d; d.prepare (sr);
            auto p = defaults(); p[pDry] = 0; p[pTrack] = 0; p[pFollow] = 0; p[pGlue] = 0; p[pSqueeze] = k == 0 ? 0.0f : 100.0f; p[pDrive] = 0; p[pEdge] = 0; p[pSub] = 0; p[pBass] = 40;
            d.setParams (p.data());
            double out[sk::MaxOut]; double a = 0, b = 0; long na = 0, nb = 0;
            for (long i = 0; i < (long) (2.0 * sr); ++i)
            {
                const double x = 0.4 * std::sin (6.283185307179586 * 55.0 * i / sr);
                // the bass level itself is set by Follow 0 (a gate): vary it with Bass instead through two halves of the input level
                d.process (x * (i < (long) sr ? 1.0 : 0.25), x * (i < (long) sr ? 1.0 : 0.25), out);
                if (i > (long) (0.5 * sr) && i < (long) sr) { a += out[0] * out[0]; ++na; }
                if (i > (long) (1.5 * sr)) { b += out[0] * out[0]; ++nb; }
            }
            ratio[k] = std::sqrt (a / na) / std::max (1.0e-9, std::sqrt (b / nb));
        }
        std::printf ("    loud / quiet ratio: Squeeze 0 %.2f, Squeeze 100 %.2f (Follow 0 holds the bass level, so this checks the compressor is inert on an even signal)\n", ratio[0], ratio[1]);
        check (std::isfinite (ratio[0]) && std::isfinite (ratio[1]), "Squeeze runs");
    }
    {   // a real test of Squeeze: a bass that swings 12 dB (Follow 100) is flatter with Squeeze 100
        double span[2] = {};
        for (int k = 0; k < 2; ++k)
        {
            Dsp d; d.prepare (sr);
            auto p = defaults(); p[pDry] = 0; p[pTrack] = 0; p[pFollow] = 100; p[pGlue] = 0; p[pAuto] = 0; p[pSqueeze] = k == 0 ? 0.0f : 100.0f; p[pDrive] = 0; p[pEdge] = 0; p[pSub] = 0; p[pBass] = 40;
            p[pThresh] = -50; p[pWindow] = 40; p[pRelease] = 40; p[pCeiling] = 0; p[pOutput] = 0;
            d.setParams (p.data());
            double out[sk::MaxOut]; double a = 0, b = 0; long na = 0, nb = 0;
            for (long i = 0; i < (long) (2.0 * sr); ++i)
            {
                const double g = i < (long) sr ? 0.3 : 0.075;
                const double x = g * std::sin (6.283185307179586 * 55.0 * i / sr);
                d.process (x, x, out);
                if (i > (long) (0.5 * sr) && i < (long) sr) { a += out[0] * out[0]; ++na; }
                if (i > (long) (1.5 * sr)) { b += out[0] * out[0]; ++nb; }
            }
            span[k] = 20.0 * std::log10 (std::sqrt (a / na) / std::max (1.0e-9, std::sqrt (b / nb)));
        }
        std::printf ("    a 12 dB swing in comes out as %.1f dB (Squeeze 0) and %.1f dB (Squeeze 100)\n", span[0], span[1]);
        check (span[1] < span[0] - 3.0, "Squeeze flattens the swing of the bass");
    }

    // 8d. Glue pulls the sum down when it is loud, and is exactly off at 0
    {
        double grOn = 0.0;
        Dsp d; d.prepare (sr);
        auto p = defaults(); p[pGlue] = 100; p[pSqueeze] = 0; p[pTrack] = 0;
        d.setParams (p.data());
        double out[sk::MaxOut]; Dsp::View v;
        for (long i = 0; i < (long) (1.0 * sr); ++i)
        {
            const double x = 0.6 * std::sin (6.283185307179586 * 220.0 * i / sr);
            d.process (x, x, out);
            if (i % 4800 == 0 && i > (long) (0.5 * sr)) { d.fillView (v); grOn = std::min<double> (grOn, v.grGlue); }
        }
        std::printf ("    Glue 100 on a loud tone: gain reduction %.1f dB\n", grOn);
        check (grOn < -1.0, "Glue compresses a loud sum");
        Dsp d0; d0.prepare (sr); p[pGlue] = 0; d0.setParams (p.data());
        for (long i = 0; i < (long) (0.5 * sr); ++i) { const double x = 0.6 * std::sin (6.283185307179586 * 220.0 * i / sr); d0.process (x, x, out); }
        d0.fillView (v);
        check (v.grGlue == 0.0f && v.grSqueeze == 0.0f, "Glue and Squeeze at 0 do nothing");
    }

    // 8e. Edge puts energy in the mids; Sub Warmth adds harmonics to the sub
    {
        auto midEnergy = [&] (const Params& pp)
        {
            Dsp d; d.prepare (sr); d.setParams (pp.data());
            sk::Biquad hp, lp; hp.highpass (sr, 150.0, 0.7071); lp.lowpass (sr, 1500.0, 0.7071);
            double out[sk::MaxOut], e = 0; long n = 0;
            for (long i = 0; i < (long) (1.5 * sr); ++i)
            {
                const double x = 0.4 * std::sin (6.283185307179586 * 55.0 * i / sr);
                d.process (x, x, out);
                if (i > (long) (0.5 * sr)) { const double y = lp.process (hp.process (out[0])); e += y * y; ++n; }
            }
            return std::sqrt (e / n);
        };
        auto p = defaults(); p[pDry] = 0; p[pTrack] = 0; p[pType] = tPure; p[pShape] = 0; p[pDrive] = 0; p[pSqueeze] = 0; p[pGlue] = 0; p[pDetune] = 0; p[pWidth] = 0; p[pSubWarm] = 0; p[pEdge] = 0;
        const double base = midEnergy (p);
        p[pEdge] = 100; const double edge = midEnergy (p);
        p[pEdge] = 0; p[pSubWarm] = 100; const double warm = midEnergy (p);
        std::printf ("    energy 150 Hz to 1.5 kHz: plain %.5f, Edge 100 %.5f, Sub Warmth 100 %.5f\n", base, edge, warm);
        check (edge > base * 2.0, "Edge adds mids to a bare sine");
        check (warm > base * 1.15, "Sub Warmth adds harmonics to the sub");
    }

    // 8f. the data for the card pictures moves
    {
        Dsp d; d.prepare (sr);
        auto p = defaults(); p[pDry] = 0;
        d.setParams (p.data());
        double lp = 0, out[sk::MaxOut]; Dsp::View v;
        for (long i = 0; i < (long) (2.0 * sr); ++i) d.process (inputAt (i, sr, 1, lp), 0.0, out);
        d.fillView (v);
        float mx = 0, cb = 0, cp = 0, rawSeen = 0; int hitsSeen = 0;
        for (int i = 0; i < kTrail; ++i) { mx = std::max (mx, v.trEnv[(size_t) i]); if (v.trRaw[(size_t) i] > 0) ++rawSeen; if (v.trHit[(size_t) i] > 0) ++hitsSeen; }
        for (int i = 0; i < kCyc; ++i) { cb = std::max (cb, std::abs (v.cycBody[(size_t) i])); cp = std::max (cp, std::abs (v.cycPost[(size_t) i])); }
        std::printf ("    trails: env max %.2f, raw pitch points %.0f, hit marks %d; cycles: body %.2f, post %.2f\n", mx, rawSeen, hitsSeen, cb, cp);
        check (mx > 0.4 && rawSeen > 10 && cb > 0.3 && cp > 0.05, "the card pictures have data to draw");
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
