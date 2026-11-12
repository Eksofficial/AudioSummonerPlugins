// Portal Transition mode, offline.
// Portal Transition mode: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch2/Portal/Source plugins/batch2/Portal/tests/t_transition.cpp
#include "PortalDsp.h"
#include <cstdio>
#include <cmath>
#include <chrono>
#include <memory>
#include <vector>
using namespace prt;
static const double SR = 48000.0;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("  FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static std::vector<float> defaults() { std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }

struct Out
{
    std::vector<float> L, R;
    double peak = 0, endCross = -1, seconds = 0, crossAtEnd = -1, trEndTime = -1, maxCross = -1, minCross = 2;
    bool bad = false, finished = false, monotoneUp = true, monotoneDown = true;
    double plateauT = 0;   // seconds spent with cross > 0.999 while the transition runs
};

// like sk::render::renderOneShot, but keeps the view too
static Out render (std::vector<float> p, unsigned seed, double maxSec = 60.0, const std::vector<float>* mem = nullptr, double bpm = 120.0,
                   sk::OutMode om = sk::OutMode::stereo)
{
    Out r;
    auto d = std::make_unique<Dsp>();
    d->prepare (SR); d->regenerate (seed);
    if (mem != nullptr)
    {
        auto& a = d->memAudio(); auto& m = d->memMeta();
        for (size_t i = 0; i < mem->size(); ++i) a[i] = (*mem)[i];
        m[0] = (float) mem->size(); m[1] = 0.8f; m[2] = 1.0f;
        d->memorySwapped();
    }
    d->setOutput (om, 0.0);
    d->setTransport (bpm, 0.0, false);
    d->setParams (p.data());
    d->command (cmdCross);
    const int lat = d->getLatencySamples();
    const int maxN = (int) (maxSec * SR);
    double prev = -1;
    bool wasActive = true;
    for (int i = 0; i < maxN; ++i)
    {
        if ((i & 1023) == 0) d->setParams (p.data());
        double o[8];
        d->process (0.0, 0.0, o);
        if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) r.bad = true;
        r.peak = std::max (r.peak, std::max (std::abs (o[0]), std::abs (o[1])));
        if (i >= lat) { r.L.push_back ((float) o[0]); r.R.push_back ((float) o[1]); }
        if ((i & 31) == 0)
        {
            Dsp::View v; d->fillView (v);
            const double c = v.cross;
            r.maxCross = std::max (r.maxCross, c); r.minCross = std::min (r.minCross, c);
            if (prev >= 0)
            {
                if (c < prev - 1e-4) r.monotoneUp = false;
                if (c > prev + 1e-4) r.monotoneDown = false;
            }
            prev = c;
            if (v.trActive && c > 0.999) r.plateauT += 32.0 / SR;
            if (wasActive && ! v.trActive && r.trEndTime < 0) { r.trEndTime = i / SR; }
            wasActive = v.trActive;
        }
        if (i > lat + 64 && d->finished()) { r.finished = true; r.seconds = i / SR; break; }
    }
    Dsp::View v; d->fillView (v);
    r.crossAtEnd = v.cross;
    if (! r.finished) r.seconds = maxSec;
    return r;
}

int main()
{
    // ---- pure shape checks ----
    for (int c = 0; c < 5; ++c)
    {
        CHECK (std::abs (curveShape (c, 0.0)) < 1e-12 && std::abs (curveShape (c, 1.0) - 1.0) < 1e-12, "curve %d ends", c);
        double pv = -1; bool mono = true;
        for (int i = 0; i <= 1000; ++i) { const double s = curveShape (c, i / 1000.0); if (s < pv - 1e-12) mono = false; pv = s; }
        CHECK (mono, "curve %d monotone", c);
    }
    CHECK (curveShape (4, 0.5) < 0.05 && curveShape (4, 0.95) > 0.7, "slam: slow build, then sudden (%.3f %.3f)", curveShape (4, 0.5), curveShape (4, 0.95));
    CHECK (std::abs (transitionShape (2, 3, 0.5, 0.4).s - 1.0) < 1e-12 && transitionShape (2, 3, 0.5, 0.4).leg == 1, "there and back rests on the far side");
    CHECK (transitionShape (2, 3, 1.0, 0.4).s < 1e-9, "there and back ends at 0");
    CHECK (std::abs (transitionSeconds (4, 1, 8, 120) - 16.0) < 1e-9 && std::abs (transitionSeconds (4, 1, 8, 0) - 16.0) < 1e-9, "bars -> seconds (120 when unknown)");

    const char* realmN[5] = { "void", "drowned", "ethereal", "burning", "mirror" };
    const char* dirN[3] = { "to", "back", "there&back" };
    const auto t0 = std::chrono::steady_clock::now();
    double totalAudio = 0, worstPeak = 0;
    int runs = 0;
    for (int realm = 0; realm < 5; ++realm)
        for (int curve = 0; curve < 5; ++curve)
            for (int dir = 0; dir < 3; ++dir)
            {
                auto p = defaults();
                p[pMode] = 4; p[pRealm] = (float) realm; p[pTCurve] = (float) curve; p[pTDir] = (float) dir;
                p[pSource] = 1; p[pTLen] = 3.0f; p[pHold] = 0.6f; p[pRise] = 70; p[pWorm] = 40;
                auto a = render (p, 7);
                ++runs; totalAudio += a.L.size() / SR; worstPeak = std::max (worstPeak, a.peak);
                const double expEnd = dir == 0 ? 1.0 : 0.0;
                CHECK (! a.bad, "NaN: realm %s curve %d dir %s", realmN[realm], curve, dirN[dir]);
                CHECK (a.finished, "did not finish: realm %s curve %d dir %s (%.1f s)", realmN[realm], curve, dirN[dir], a.seconds);
                CHECK (a.peak < 1.0, "level: peak %.3f realm %s curve %d dir %s", a.peak, realmN[realm], curve, dirN[dir]);
                CHECK (std::abs (a.crossAtEnd - expEnd) < 0.02, "end value %.3f, wanted %.0f: realm %s curve %d dir %s", a.crossAtEnd, expEnd, realmN[realm], curve, dirN[dir]);
                CHECK (std::abs (a.trEndTime - 3.0) < 0.05, "transition length %.3f s, wanted 3 (realm %s curve %d dir %s)", a.trEndTime, realmN[realm], curve, dirN[dir]);
                if (dir == 0) CHECK (a.monotoneUp, "to: Crossing should only rise (curve %d)", curve);
                if (dir == 1) CHECK (a.monotoneDown, "back: Crossing should only fall (curve %d)", curve);
                if (dir == 2) CHECK (a.plateauT > 0.45 && a.plateauT < 0.8, "there&back: %.2f s on the far side (0.6 asked)", a.plateauT);
                if (dir == 0) CHECK (a.maxCross > 0.99 && a.minCross < 0.05, "to: range %.2f..%.2f", a.minCross, a.maxCross);
                if (dir == 1) CHECK (a.maxCross > 0.99 && a.minCross < 0.05, "back: range %.2f..%.2f", a.minCross, a.maxCross);
                // some actual sound came out, and it died away
                double rms = 0; for (float x : a.L) rms += x * x; rms = std::sqrt (rms / std::max<size_t> (1, a.L.size()));
                CHECK (rms > 0.005, "silent render (rms %.5f): realm %s curve %d dir %s", rms, realmN[realm], curve, dirN[dir]);
                CHECK (std::abs (a.L.back()) < 1e-3 && std::abs (a.R.back()) < 1e-3, "tail not faded at the end: realm %s", realmN[realm]);
            }
    const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
    std::printf ("%d runs, %.0f s of audio rendered in %.0f ms (%.0fx real time), worst peak %.3f\n", runs, totalAudio, ms, totalAudio * 1000.0 / ms, worstPeak);

    // ---- the same seed repeats ----
    for (int realm : { 1, 3, 4 })
    {
        auto p = defaults();
        p[pMode] = 4; p[pRealm] = (float) realm; p[pSource] = 1; p[pTLen] = 2.0f; p[pTDir] = 2;
        auto a = render (p, 42), b = render (p, 42), c = render (p, 43);
        CHECK (a.L == b.L && a.R == b.R, "same seed differs (realm %d)", realm);
        if (realm == 3) CHECK (a.L != c.L, "different seeds should differ for the flame");
    }

    // ---- rest values with a non-zero Crossing home ----
    {
        auto p = defaults(); p[pMode] = 4; p[pSource] = 1; p[pTLen] = 1.0f; p[pCrossing] = 20; p[pTDir] = 1;
        auto a = render (p, 1);
        CHECK (std::abs (a.crossAtEnd - 0.2) < 0.02, "back rests at the Crossing home (0.2): %.3f", a.crossAtEnd);
    }

    // ---- Bars use the host tempo ----
    for (double bpm : { 100.0, 140.0 })
    {
        auto p = defaults(); p[pMode] = 4; p[pSource] = 1; p[pTUnit] = 1; p[pTBars] = 2;
        auto a = render (p, 1, 60.0, nullptr, bpm);
        const double want = 2 * 240.0 / bpm;
        CHECK (std::abs (a.trEndTime - want) < 0.05, "2 bars at %.0f BPM: %.3f s, wanted %.3f", bpm, a.trEndTime, want);
    }
    {   // 30 s, the longest in seconds
        auto p = defaults(); p[pMode] = 4; p[pSource] = 1; p[pTLen] = 30.0f; p[pRealm] = 0;
        auto a = render (p, 1);
        CHECK (a.finished && ! a.bad && std::abs (a.trEndTime - 30.0) < 0.05 && a.peak < 1.0, "30 s transition: end %.2f finished %d peak %.2f", a.trEndTime, (int) a.finished, a.peak);
        std::printf ("30 s void transition: %.1f s rendered, ends at %.2f s, peak %.2f\n", a.seconds, a.trEndTime, a.peak);
    }

    // ---- your sound: a short click, looped / once ----
    {
        std::vector<float> click ((size_t) (0.3 * SR));
        for (size_t i = 0; i < click.size(); ++i) click[i] = (float) (0.8 * std::sin (6.2831853 * 440.0 * i / SR) * std::exp (-(double) i / (0.05 * SR)));
        for (int loop = 0; loop < 2; ++loop)
        {
            auto p = defaults(); p[pMode] = 4; p[pSource] = 1; p[pTLen] = 3.0f; p[pSoundLoop] = (float) loop; p[pRealm] = 2;
            auto a = render (p, 3, 60.0, &click);
            // where does the dry-ish sound happen: count energy in the last second of the transition
            double e = 0; for (size_t i = (size_t) (2.0 * SR); i < (size_t) (3.0 * SR) && i < a.L.size(); ++i) e += a.L[i] * a.L[i];
            CHECK (! a.bad && a.finished, "your sound (loop %d) ok", loop);
            std::printf ("your sound, loop %d: %.1f s, energy in last second %.4f\n", loop, a.seconds, e);
            if (loop) CHECK (e > 0.01, "looped sound should still be heard at 2-3 s");
        }
    }

    // ---- host start, the CROSS command, and the other modes unchanged ----
    {
        Dsp d; d.prepare (SR); d.regenerate (1); d.setOutput (sk::OutMode::stereo, 0);
        auto p = defaults(); p[pMode] = 4; p[pStartHost] = 1; p[pTLen] = 1.0f; p[pSource] = 0;
        d.setParams (p.data());
        double o[8]; Dsp::View v;
        d.setTransport (120, 0, false);
        for (int i = 0; i < 4800; ++i) d.process (0.2, 0.2, o);
        d.fillView (v); CHECK (! v.trActive, "no transition before the host plays");
        d.setTransport (120, 0, true);
        for (int i = 0; i < 4800; ++i) d.process (0.2, 0.2, o);
        d.fillView (v); CHECK (v.trActive && v.transitions == 1, "the host starting begins the transition (active %d)", (int) v.trActive);
        for (int i = 0; i < 96000; ++i) d.process (0.2, 0.2, o);
        d.fillView (v); CHECK (! v.trActive && v.cross > 0.99, "ended at 100 %% (%.3f)", v.cross);
        d.setTransport (120, 0, true);   // still playing: no new start
        for (int i = 0; i < 4800; ++i) d.process (0.2, 0.2, o);
        d.fillView (v); CHECK (v.transitions == 1, "no restart while it keeps playing");
        d.command (cmdCross);
        for (int i = 0; i < 4800; ++i) d.process (0.2, 0.2, o);
        d.fillView (v); CHECK (v.transitions == 2 && v.trActive, "CROSS starts it");
        // changing to Hold ends it
        p[pMode] = 0; d.setParams (p.data()); d.process (0, 0, o); d.fillView (v); CHECK (! v.trActive, "leaving the mode stops it");
        // the teleport still works in Teleport mode via the same command
        p[pMode] = 2; d.setParams (p.data()); d.command (cmdCross);
        for (int i = 0; i < 4800; ++i) d.process (0.2, 0.2, o);
        d.fillView (v); CHECK (v.tpState != 0 && v.transitions == 2, "CROSS in Teleport mode teleports (tpState %d)", v.tpState);
    }

    // ---- live input through the transition (Source = Input), idle rest values ----
    {
        Dsp d; d.prepare (SR); d.regenerate (1); d.setOutput (sk::OutMode::stereo, 0);
        auto p = defaults(); p[pMode] = 4; p[pTDir] = 1; p[pTLen] = 1.0f;
        d.setParams (p.data());
        double o[8]; Dsp::View v; double pk = 0; bool bad = false;
        for (int i = 0; i < 24000; ++i) { d.process (0.3 * std::sin (i * 0.05), 0.3 * std::sin (i * 0.05), o); }
        d.fillView (v); CHECK (std::abs (v.cross - 1.0) < 0.01, "Back, before any CROSS, waits on the far side (%.3f)", v.cross);
        d.command (cmdCross);
        for (int i = 0; i < 96000; ++i) { d.process (0.3 * std::sin (i * 0.05), 0.3 * std::sin (i * 0.05), o); pk = std::max (pk, std::abs (o[0])); if (! std::isfinite (o[0])) bad = true; }
        d.fillView (v); CHECK (v.cross < 0.01 && ! bad && pk < 1.0, "live back: end %.3f peak %.3f", v.cross, pk);
        // Source = Input is not muted, Source = Your sound with nothing playing is
        double eS[2];
        for (int src = 0; src < 2; ++src)
        {
            Dsp d2; d2.prepare (SR); d2.regenerate (1); d2.setOutput (sk::OutMode::stereo, 0);
            auto q = defaults(); q[pMode] = 4; q[pSource] = (float) src; d2.setParams (q.data());
            double e = 0; for (int i = 0; i < 24000; ++i) { d2.process (0.3 * std::sin (i * 0.05), 0.3 * std::sin (i * 0.05), o); e += std::abs (o[0]); }
            eS[src] = e;
        }
        CHECK (eS[0] > 100.0 && eS[1] < 1.0, "Source: input passes (%.1f), Your sound mutes it while idle (%.3f)", eS[0], eS[1]);
    }

    // ---- ARM: record the next sound, then it crosses ----
    {
        Dsp d; d.prepare (SR); d.regenerate (1); d.setOutput (sk::OutMode::stereo, 0);
        auto p = defaults(); p[pMode] = 4; p[pTLen] = 1.0f;
        d.setParams (p.data());
        double o[8]; Dsp::View v;
        d.command (cmdArm);
        for (int i = 0; i < 24000; ++i) d.process (0.0, 0.0, o);
        d.fillView (v); CHECK (v.armed && ! v.recording, "armed, waiting");
        for (int i = 0; i < 24000; ++i) { const double x = 0.6 * std::sin (i * 0.1) * std::exp (-i / 6000.0); d.process (x, x, o); }
        d.fillView (v); CHECK (v.recording || v.captures > 0, "recording started");
        for (int i = 0; i < 48000; ++i) d.process (0.0, 0.0, o);
        d.fillView (v);
        CHECK (v.captures == 1 && ! v.usingStarter && v.transitions == 1, "captured (%d), sound is now ours (%d), crossing started (%d)", v.captures, (int) ! v.usingStarter, v.transitions);
    }

    // ---- binaural render, and the rendered output with the render copy's params ----
    {
        auto p = defaults(); p[pMode] = 4; p[pSource] = 1; p[pTLen] = 2.0f; p[pRenderBin] = 1; p[pRealm] = 3;
        auto a = render (p, 5, 60.0, nullptr, 120.0, sk::OutMode::stereo);
        CHECK (! a.bad && a.finished && a.peak < 1.0, "binaural render: bad %d finished %d peak %.2f", (int) a.bad, (int) a.finished, a.peak);
        p[pRenderBin] = 0; auto s = render (p, 5);
        CHECK (a.L != s.L, "binaural differs from stereo");
    }

    // ---- every factory preset that uses Transition mode, rendered the way the drag-out chip does ----
    for (auto& pr : presets())
    {
        auto p = presetValues (pr, kParams, kNumParams);
        if ((int) std::lround (p[pMode]) != 4) continue;
        if (p[pTUnit] > 0.5f) { p[pTLen] = (float) transitionSeconds (p[pTLen], 1, p[pTBars], 120.0); p[pTUnit] = 0; }
        p[pSource] = 1;
        auto a = render (p, 11);
        double rms = 0; for (float x : a.L) rms += x * x; rms = std::sqrt (rms / std::max<size_t> (1, a.L.size()));
        std::printf ("preset %-20s %5.1f s long, ends at %.2f, peak %.2f, rms %.3f\n", pr.name, a.L.size() / SR, a.crossAtEnd, a.peak, rms);
        CHECK (! a.bad && a.finished && a.peak < 1.0 && rms > 0.005, "preset %s", pr.name);
        CHECK (std::abs (a.crossAtEnd - (p[pTDir] == 0 ? 1.0 : 0.0)) < 0.02, "preset %s end value %.3f", pr.name, a.crossAtEnd);
    }

    std::printf (fails == 0 ? "all ok\n" : "%d FAILED\n", fails);
    return fails != 0;
}
