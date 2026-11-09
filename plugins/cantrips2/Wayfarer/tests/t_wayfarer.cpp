// Offline test of the Wayfarer engine (no JUCE):
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Wayfarer/Source plugins/cantrips2/Wayfarer/tests/t_wayfarer.cpp -o t_wayfarer && ./t_wayfarer
#include "WayfarerDsp.h"
#include "WayfarerRender.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>
#include <vector>

using namespace wyf;
static const double SR = 48000.0;
static int bad = 0;

static std::vector<float> defaults()
{
    std::vector<float> p (kNumParams);
    for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    return p;
}
static std::vector<float> presetParams (int k)
{
    auto p = defaults();
    for (auto& v : presets()[(size_t) k].values) p[(size_t) v.first] = v.second;
    return p;
}
struct Res { double peak = 0, rms = 0, wrms = 0; bool nan = false; std::vector<float> L, R; };

// input: 0 silence, 1 tone, 2 noise, 3 click train, 4 footstep rhythm, 5 voice-like
static double inputSample (int kind, int i, sk::Rng& r)
{
    const double t = i / SR;
    switch (kind)
    {
        case 1: return 0.3 * std::sin (6.2831853 * 220.0 * t);
        case 2: return 0.3 * r.bip();
        case 3: return (i % 24000) < 4 ? 0.8 : 0.0;
        case 4: { const double ph = std::fmod (t, 0.55); return ph < 0.03 ? 0.7 * std::exp (-ph / 0.006) * r.bip() : (std::fmod (t + 0.275, 0.55) < 0.015 ? 0.4 * r.bip() * std::exp (-std::fmod (t + 0.275, 0.55) / 0.004) : 0.0); }
        case 5: return 0.25 * std::sin (6.2831853 * 140.0 * t) * (0.6 + 0.4 * std::sin (6.2831853 * 3.0 * t)) + 0.05 * r.bip();
    }
    return 0.0;
}

static Res render (std::vector<float> p, double secs, int input = 0, bool loadRec = false, sk::OutMode mode = sk::OutMode::stereo, bool transport = false, double* cpu = nullptr, int* stepsOut = nullptr)
{
    auto d = std::make_unique<Dsp>();
    d->prepare (SR);
    d->regenerate (1u);
    if (loadRec)
    {
        auto& a = d->memAudio(); auto& m = d->memMeta();
        sk::Rng r; r.seed (77);
        const int len = (int) (0.4 * SR); float pk = 0;
        for (int i = 0; i < len; ++i)
        {
            const double t = i / SR, s = i < (int) (0.05 * SR) ? 0.0 : 1.0;   // 50 ms of silence first
            const double x = s * (std::exp (-(t - 0.05) / 0.01) * r.bip() + 0.5 * std::exp (-(t - 0.05) / 0.08) * std::sin (6.28 * 120 * t));
            a[(size_t) i] = (float) x; pk = std::max (pk, (float) std::abs (x));
        }
        m[0] = (float) len; m[1] = pk; m[2] = 1.0f;
        d->memorySwapped();
    }
    d->setOutput (mode, 0.0);
    d->setParams (p.data());
    if (transport) d->setTransport (120.0, 0.0, true);
    Res res;
    const int n = (int) (secs * SR);
    sk::Rng r; r.seed (5);
    double o[8], e = 0, ew = 0; int cnt = 0; sk::Biquad hpw; hpw.highpass (SR, 300.0);
    const auto t0 = std::chrono::steady_clock::now();
    int s0 = 0;
    for (int i = 0; i < n; ++i)
    {
        if (transport && (i & 511) == 0) d->setTransport (120.0, i / SR * 2.0, true);
        if ((i & 511) == 0) d->setParams (p.data());
        d->process (inputSample (input, i, r), inputSample (input, i, r) * 0.9, o);
        for (int c = 0; c < 8; ++c) if (! std::isfinite (o[c])) res.nan = true;
        res.peak = std::max (res.peak, std::max (std::abs (o[0]), std::abs (o[1])));
        e += o[0] * o[0] + o[1] * o[1]; { const double y = hpw.process (o[0] + o[1]); ew += y * y; } ++cnt;
        res.L.push_back ((float) o[0]); res.R.push_back ((float) o[1]);
    }
    if (cpu) *cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / secs * 100.0;
    Dsp::View v; d->fillView (v); if (stepsOut) *stepsOut = v.steps; (void) s0;
    res.rms = std::sqrt (e / (2.0 * std::max (1, cnt))); res.wrms = std::sqrt (ew / (4.0 * std::max (1, cnt)));
    return res;
}
static double db (double x) { return 20.0 * std::log10 (std::max (1e-9, x)); }

int main()
{
    // 1. every surface x footwear x gait
    double worstPk = 0; int cases = 0;
    std::vector<double> surfRms (kNumSurfaces, 0.0), surfPk (kNumSurfaces, 0.0);
    for (int s = 0; s < kNumSurfaces; ++s)
        for (int f = 0; f < kNumFootwear; ++f)
            for (int g = 0; g < kNumGaits; ++g)
            {
                auto p = defaults(); p[pSurface] = (float) s; p[pFootwear] = (float) f; p[pGait] = (float) g; p[pWalk] = 1; p[pWetness] = (s + f + g) % 3 == 0 ? 50.0f : 0.0f;
                auto r = render (p, 3.0);
                ++cases;
                if (r.nan || r.peak >= 1.0 || r.rms < 1e-5) { std::printf ("FAIL s%d f%d g%d nan=%d pk=%.3f rms=%.5f\n", s, f, g, r.nan, r.peak, r.rms); ++bad; }
                worstPk = std::max (worstPk, r.peak);
                if (f == fLeather && g == gWalk) { p[pWetness] = 0; auto q = render (p, 8.0); surfRms[(size_t) s] = q.wrms; surfPk[(size_t) s] = q.peak; }
            }
    std::printf ("%d surface/footwear/gait cases, worst peak %.3f\n", cases, worstPk);
    double mn = 1e9, mx = -1e9;
    for (int s = 0; s < kNumSurfaces; ++s)
    {
        std::printf ("  %-12s walk (leather) weighted rms %.1f dB  peak %.1f dB\n", kSurfaces[s], db (surfRms[(size_t) s]), db (surfPk[(size_t) s]));
        mn = std::min (mn, db (surfRms[(size_t) s])); mx = std::max (mx, db (surfRms[(size_t) s]));
    }
    std::printf ("  surface weighted-rms spread %.1f dB\n", mx - mn);
    // footwear spread on stone and gravel
    for (int s : { (int) sStone, (int) sGravel })
    {
        double a = 1e9, b = -1e9;
        for (int f = 0; f < kNumFootwear; ++f) { auto p = defaults(); p[pSurface] = (float) s; p[pFootwear] = (float) f; p[pWalk] = 1; auto r = render (p, 8.0); a = std::min (a, db (r.wrms)); b = std::max (b, db (r.wrms)); }
        std::printf ("  footwear weighted-rms spread on %s: %.1f dB\n", kSurfaces[s], b - a);
    }

    // 2. presets x inputs x trigger modes x output modes
    for (int k = 0; k < (int) presets().size(); ++k)
        for (int input = 0; input <= 5; ++input)
            for (int trig = 0; trig < 2; ++trig)
            {
                auto p = presetParams (k); p[pTrigger] = (float) trig; p[pDry] = 50; if (trig == 0) p[pWalk] = 1;
                auto r = render (p, 3.0, input, input == 2);
                if (r.nan || r.peak >= 1.0) { std::printf ("PRESET FAIL %s input %d trig %d nan=%d pk=%.3f\n", presets()[(size_t) k].name, input, trig, r.nan, r.peak); ++bad; }
            }
    for (int m = 0; m < 4; ++m)
    {
        auto p = presetParams (8); p[pWalk] = 1; p[pWetness] = 40;
        auto r = render (p, 4.0, 0, false, (sk::OutMode) m);
        if (r.nan || r.peak >= 1.0) { std::printf ("OUT MODE %d FAIL\n", m); ++bad; }
    }
    std::printf ("presets / inputs / output modes done\n");

    // 3. Input Hits: click train and footstep rhythm
    for (int input : { 3, 4 })
    {
        auto p = defaults(); p[pTrigger] = 1; p[pDry] = 0;
        int steps = 0; render (p, 10.0, input, false, sk::OutMode::stereo, false, nullptr, &steps);
        std::printf ("Input Hits, %s: %d steps in 10 s (expected %d)\n", input == 3 ? "click train 0.5 s" : "footstep rhythm", steps, input == 3 ? 20 : 36);
        if (steps < (input == 3 ? 18 : 30)) ++bad;
    }
    // steps via sensitivity: silence gives none
    { auto p = defaults(); p[pTrigger] = 1; int steps = 0; render (p, 3.0, 0, false, sk::OutMode::stereo, false, nullptr, &steps); if (steps != 0) { std::printf ("FAIL silent input stepped\n"); ++bad; } }

    // 4. walking with the transport and with sync
    { auto p = defaults(); p[pSync] = 2; int steps = 0; render (p, 5.0, 0, false, sk::OutMode::stereo, true, nullptr, &steps); std::printf ("Sync 1/4 at 120 bpm, transport 5 s: %d steps (expected 10)\n", steps); if (steps < 9 || steps > 11) ++bad; }
    { auto p = defaults(); int steps = 0; render (p, 5.0, 0, false, sk::OutMode::stereo, false, nullptr, &steps); if (steps != 0) { std::printf ("FAIL walked without a transport or Walk\n"); ++bad; } }
    { auto p = defaults(); p[pWalk] = 1; int steps = 0; render (p, 6.0, 0, false, sk::OutMode::stereo, false, nullptr, &steps); std::printf ("Free walk 105 spm, 6 s: %d steps (expected ~10)\n", steps); }

    // 5. steps differ, seeds repeat
    {
        auto p = defaults(); p[pSurface] = sGravel; p[pWalk] = 1;
        auto a = render (p, 6.0), b = render (p, 6.0);
        bool same = a.L == b.L && a.R == b.R;
        p[pSeed] = 2; auto c = render (p, 6.0);
        bool diff = a.L != c.L;
        std::printf ("seed repeat: %s, different seed differs: %s\n", same ? "yes" : "NO", diff ? "yes" : "NO");
        if (! same || ! diff) ++bad;
        // consecutive steps: compare 0.4 s windows at the step times (peak, energy, spectral centroid via zero-crossings)
        const int per = (int) (60.0 / 105.0 * SR);
        std::printf ("  consecutive step windows (peak dB / zero-cross rate):");
        for (int s = 1; s < 7; ++s)
        {
            double pk = 0; int zc = 0;
            for (int i = s * per; i < (s + 1) * per && i + 1 < (int) a.L.size(); ++i) { pk = std::max (pk, (double) std::abs (a.L[(size_t) i])); if ((a.L[(size_t) i] > 0) != (a.L[(size_t) i + 1] > 0)) ++zc; }
            std::printf (" %.1f/%d", db (pk), zc);
        }
        std::printf ("\n");
        // the same for hard ground
        p[pSurface] = sStone; auto st = render (p, 6.0);
        std::printf ("  stone step peaks (dB):");
        for (int s = 1; s < 7; ++s) { double pk = 0; for (int i = s * per; i < (s + 1) * per; ++i) pk = std::max (pk, (double) std::abs (st.L[(size_t) i])); std::printf (" %.1f", db (pk)); }
        std::printf ("\n");
        // left foot is left: energy per channel on alternate steps
        std::printf ("  left/right energy per step (stone):");
        for (int s = 1; s < 7; ++s) { double l = 0, rr = 0; for (int i = s * per; i < (s + 1) * per; ++i) { l += st.L[(size_t) i] * st.L[(size_t) i]; rr += st.R[(size_t) i] * st.R[(size_t) i]; } std::printf (" %+.1f", 10 * std::log10 ((l + 1e-12) / (rr + 1e-12))); }
        std::printf (" dB\n");
    }

    // 6. recording
    { auto p = defaults(); p[pWalk] = 1; auto a = render (p, 4.0, 0, true); p[pSurface] = sGravel; auto b = render (p, 4.0, 0, true); p[pRecording] = 0; auto c = render (p, 4.0, 0, true);
      std::printf ("recording: dirt rms %.1f dB, gravel %.1f dB, recording 0%% %.1f dB\n", db (a.wrms), db (b.wrms), db (c.wrms));
      if (a.nan || b.nan || a.peak >= 1.0 || b.peak >= 1.0) ++bad; }

    // 7. extremes
    { auto p = defaults(); p[pWalk] = 1; p[pPace] = 200; p[pGait] = gRun; p[pWeight] = 100; p[pWetness] = 100; p[pStagger] = 100; p[pLeftRight] = 100; p[pBody] = 100; p[pShoe] = 100; p[pTexture] = 100; p[pOutput] = 12; p[pDistance] = 100;
      auto r = render (p, 5.0); std::printf ("extremes: peak %.3f nan %d\n", r.peak, r.nan); if (r.nan || r.peak >= 1.0) ++bad;
      p[pDistance] = 0; p[pSurface] = sSand; r = render (p, 5.0); if (r.nan || r.peak >= 1.0) ++bad; }

    // 8. CPU
    { auto p = defaults(); p[pWalk] = 1; double cpu = 0; p[pSurface] = sGravel; p[pGait] = gRun; p[pPace] = 200; p[pWeight] = 100; p[pWetness] = 80;
      render (p, 10.0, 0, false, sk::OutMode::stereo, false, &cpu); std::printf ("CPU worst (gravel, run, 200 spm, wet): %.2f %% of one core\n", cpu);
      p = defaults(); p[pWalk] = 1; p[pFootwear] = fPlate; p[pSurface] = sGrate; render (p, 10.0, 0, false, sk::OutMode::stereo, false, &cpu); std::printf ("CPU plate on grate: %.2f %%\n", cpu);
      p = defaults(); p[pWalk] = 1; render (p, 10.0, 0, false, sk::OutMode::binaural, false, &cpu); std::printf ("CPU binaural default: %.2f %%\n", cpu); }

    // 9. finished()
    { auto d = std::make_unique<Dsp>(); d->prepare (SR); d->regenerate (1u); auto p = defaults(); d->setParams (p.data()); d->command (cmdStep); double o[8]; int i = 0; for (; i < (int) (8 * SR); ++i) { d->process (0, 0, o); if (i > 100 && d->finished()) break; }
      std::printf ("single Step finishes after %.2f s\n", i / SR); if (i >= (int) (8 * SR) - 1) ++bad; }

    // 10. the export render (uses the same engine): all presets, seeds repeat, files end quiet
    {
        std::atomic<bool> cancel { false };
        for (int k = 0; k < (int) presets().size(); ++k)
        {
            auto p = presetParams (k); p[pLength] = 4;
            std::vector<float> L, R, L2, R2, e;
            const bool ok = renderVariation (p, SR, e, e, 0, cancel, L, R) && renderVariation (p, SR, e, e, 0, cancel, L2, R2);
            double pk = 0; bool nan = false;
            for (float x : L) { pk = std::max (pk, (double) std::abs (x)); if (! std::isfinite (x)) nan = true; }
            if (! ok || nan || pk >= 1.0 || pk < 0.01 || L != L2 || R != R2) { std::printf ("EXPORT FAIL %s ok=%d pk=%.3f rep=%d\n", presets()[(size_t) k].name, ok, pk, L == L2); ++bad; }
        }
        std::vector<float> L, R, e; renderVariation (presetParams (0), SR, e, e, 2, cancel, L, R);
        std::printf ("export: all presets render and repeat; Forest Path variation 3 (seed 3) = %.2f s\n", L.size() / SR);
    }

    std::printf (bad ? "FAILURES: %d\n" : "ALL OK\n", bad);
    return bad ? 1 : 0;
}
