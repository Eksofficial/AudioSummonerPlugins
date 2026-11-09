// Conjure 1.1 (the v2 list): loops, live control, mods, switches, Feed, audio trigger, auto-repeat, kit-key chains,
// surround, and their renders. Offline, no JUCE.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Conjure/Source plugins/instruments/Conjure/tests/t_v2.cpp -o t_v2 && ./t_v2

#include "ConjureRender.h"
#include "ConjureRune.h"
#include <chrono>
#include <cstdio>
#if defined(__SSE__) || defined(__x86_64__)
 #include <xmmintrin.h>
#endif

using namespace conjure;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static const double SR = 48000.0;

static std::vector<float> presetVec (int i)
{
    std::vector<float> v ((size_t) kNumParams);
    for (int k = 0; k < kNumParams; ++k) v[(size_t) k] = params()[k].def;
    for (const auto& kv : presets()[(size_t) i].values) v[(size_t) kv.first] = kv.second;
    return v;
}
// a plain steady tone: Body sine, no variation, dry
static std::vector<float> toneVec()
{
    std::vector<float> v ((size_t) kNumParams);
    for (int k = 0; k < kNumParams; ++k) v[(size_t) k] = params()[k].def;
    Patch p; p.layer[1] = mk (gOsc, 0.6f, 0, 300, 2, 0, 0, 60, 0.0f, 0.0f);
    paramsFromPatch (p, v.data());
    v[pVPitch] = v[pVTime] = v[pVTone] = v[pVLevel] = 0;
    return v;
}
struct Buf { std::vector<float> ch[8]; bool bad = false; };
// runs `secs`, calling setParams every 64 samples like the kit does once per block; `in` is an optional input signal
static Buf run (Dsp& d, const std::vector<float>& v, double secs, const std::vector<float>* in = nullptr)
{
    Buf b; const int n = (int) (secs * SR);
    for (int i = 0; i < n; ++i)
    {
        if (i % 64 == 0) d.setParams (v.data());
        const double x = in && i < (int) in->size() ? (*in)[(size_t) i] : 0.0;
        double o[8]; d.process (x, x, o);
        for (int c = 0; c < 8; ++c) { if (! std::isfinite (o[c])) b.bad = true; b.ch[c].push_back ((float) o[c]); }
    }
    return b;
}
static double peakIn (const std::vector<float>& a, double t0, double t1)
{
    double p = 0; for (int i = (int) (t0 * SR); i < (int) (t1 * SR) && i < (int) a.size(); ++i) p = std::max (p, (double) std::abs (a[(size_t) i]));
    return p;
}
static double rmsIn (const std::vector<float>& a, double t0, double t1)
{
    double s = 0; int n = 0; for (int i = (int) (t0 * SR); i < (int) (t1 * SR) && i < (int) a.size(); ++i, ++n) s += a[(size_t) i] * (double) a[(size_t) i];
    return std::sqrt (s / std::max (1, n));
}
static int crossings (const std::vector<float>& a, double t0, double t1)
{
    int c = 0; for (int i = (int) (t0 * SR) + 1; i < (int) (t1 * SR) && i < (int) a.size(); ++i) if (a[(size_t) i - 1] < 0 && a[(size_t) i] >= 0) ++c;
    return c;
}
static uint32_t rd32 (const std::vector<unsigned char>& b, size_t at) { return b[at] | (b[at + 1] << 8) | (b[at + 2] << 16) | ((uint32_t) b[at + 3] << 24); }
static std::vector<unsigned char> slurp (const std::filesystem::path& p)
{
    std::ifstream f (p, std::ios::binary);
    return std::vector<unsigned char> ((std::istreambuf_iterator<char> (f)), std::istreambuf_iterator<char>());
}

int main()
{
#if defined(__SSE__) || defined(__x86_64__)
    _mm_setcsr (_mm_getcsr() | 0x8040);
#endif
    // ---------------------------------------------------------------- every Loop preset holds, then stops
    for (int i = 0; i < kLoopPresets; ++i)
    {
        Dsp d; d.prepare (SR); d.regenerate (3);
        const auto v = presetVec (loopPreset (i));
        CHECK (v[pLoop] > 0.5f, "%s is not a loop", loopName (i));
        d.setParams (v.data()); d.midiEvent (1, 1, 60, 100);
        auto a = run (d, v, 1.0);
        d.midiEvent (2, 1, 60, 0);                                   // note-off: ignored
        auto b = run (d, v, 4.0);
        CHECK (! a.bad && ! b.bad, "%s NaN", loopName (i));
        CHECK (rmsIn (b.ch[0], 3.0, 4.0) > 0.003 && d.engine().loopHeld(), "%s does not hold (%.5f)", loopName (i), rmsIn (b.ch[0], 3.0, 4.0));
        CHECK (peakIn (b.ch[0], 0, 4.0) <= 0.892, "%s over ceiling", loopName (i));
        d.midiEvent (1, 1, 60, 100);                                 // the same key again: stop
        auto c = run (d, v, 9.0);
        CHECK (d.engine().activeVoices() == 0 && peakIn (c.ch[0], 8.5, 9.0) < 1e-3, "%s does not stop (%d voices, %.5f)", loopName (i), d.engine().activeVoices(), peakIn (c.ch[0], 8.5, 9.0));
        std::printf ("%-12s held rms %.4f\n", loopName (i), rmsIn (b.ch[0], 3.0, 4.0));
    }
    {
        // the Trigger parameter: on starts a Loop sound, off stops it; all-notes-off stops it too
        Dsp d; d.prepare (SR); d.regenerate (3);
        auto v = toneVec(); v[pLoop] = 1; auto on = v; on[pTrigger] = 1;
        run (d, v, 0.05); auto a = run (d, on, 1.0);
        CHECK (d.engine().loopHeld() && rmsIn (a.ch[0], 0.5, 1.0) > 0.01, "trigger did not start the loop");
        run (d, v, 1.0);
        CHECK (d.engine().activeVoices() == 0, "trigger off did not stop the loop");
        d.midiEvent (1, 1, 64, 100); run (d, v, 0.3); d.midiEvent (3, 1, 0, 0); run (d, v, 1.0);
        CHECK (d.engine().activeVoices() == 0, "all notes off did not stop the loop");
    }

    // ---------------------------------------------------------------- live control
    {
        auto v = toneVec(); v[pGate] = 1;
        for (int live = 0; live < 2; ++live)
        {
            Dsp d; d.prepare (SR); d.regenerate (3);
            d.event (8, 0, 1, (float) pl (1, lLevel)); d.event (8, 0, 0, 0); d.event (8, 0, 2, 1.0f); d.event (8, 0, 3, 0.0f); d.event (9, 1, 0, 0);   // lane 1: level 100 -> 0
            auto w = v; w[pLive] = (float) live; w[pLane1] = 40;
            d.setParams (w.data()); d.midiEvent (1, 1, 60, 100);
            const auto a = run (d, w, 0.5);
            w[pLane1] = 100;
            const auto b = run (d, w, 0.5);
            const double r0 = rmsIn (a.ch[0], 0.3, 0.5), r1 = rmsIn (b.ch[0], 0.3, 0.5);
            if (live) CHECK (r1 < r0 * 0.05, "live: the lane did not move the held sound (%.4f -> %.4f)", r0, r1);
            else CHECK (std::abs (r1 - r0) < r0 * 0.02, "live off: the held sound moved (%.4f -> %.4f)", r0, r1);
        }
        // pitch follows live, without a click bigger than the tone
        Dsp d; d.prepare (SR); d.regenerate (3);
        auto w = v; d.setParams (w.data()); d.midiEvent (1, 1, 60, 100);
        const auto a = run (d, w, 0.5);
        w[pl (1, lPitch)] = 12;
        const auto b = run (d, w, 0.5);
        const int c0 = crossings (a.ch[0], 0.25, 0.5), c1 = crossings (b.ch[0], 0.25, 0.5);
        CHECK (std::abs (c1 - 2 * c0) <= 2, "live pitch: %d -> %d crossings", c0, c1);
        CHECK (peakIn (b.ch[0], 0, 0.5) < peakIn (a.ch[0], 0.2, 0.5) * 1.5, "live pitch clicks");
        // a one-shot stays a snapshot
        Dsp e; e.prepare (SR); e.regenerate (3);
        auto o = toneVec(); o[pl (1, lLength)] = 2000;
        e.setParams (o.data()); e.midiEvent (1, 1, 60, 100);
        const auto oa = run (e, o, 0.3);
        o[pl (1, lPitch)] = 12;
        const auto ob = run (e, o, 0.3);
        CHECK (std::abs (crossings (ob.ch[0], 0.0, 0.25) - crossings (oa.ch[0], 0.05, 0.3)) <= 2, "a one-shot followed its controls");
        // the master follows between hits: lowering the ceiling under a held sound
        Dsp m; m.prepare (SR); m.regenerate (3);
        auto mv = v; mv[pl (1, lLevel)] = 100; mv[pGain] = 12;
        m.setParams (mv.data()); m.midiEvent (1, 1, 60, 127);
        const auto ma = run (m, mv, 0.4);
        mv[pCeiling] = -12;
        const auto mb = run (m, mv, 0.4);
        CHECK (peakIn (ma.ch[0], 0.2, 0.4) > 0.5 && peakIn (mb.ch[0], 0.2, 0.4) <= 0.2512 * 1.001, "master: ceiling did not follow (%.3f -> %.3f)", peakIn (ma.ch[0], 0.2, 0.4), peakIn (mb.ch[0], 0.2, 0.4));
    }

    // ---------------------------------------------------------------- mods
    {
        Dsp d; d.prepare (SR); d.regenerate (3);
        auto v = toneVec();
        d.event (16, 0, 0, (float) mVelocity); d.event (16, 0, 1, (float) pl (1, lPitch)); d.event (16, 0, 2, 0.25f); d.event (17, 1, 0, 0);    // +24 st at full velocity
        d.setParams (v.data());
        d.midiEvent (1, 1, 60, 127); const float hi = d.engine().patch (0).layer[1].pitch;
        d.midiEvent (1, 1, 60, 1);   const float lo = d.engine().patch (0).layer[1].pitch;
        CHECK (std::abs (hi - 24.0f) < 0.01f && lo < 0.5f, "mod velocity -> pitch: %.2f / %.2f", hi, lo);
        // bad targets are refused, amount is clamped
        d.event (16, 1, 1, (float) pMode); d.event (16, 1, 2, 7.0f);
        CHECK (d.modDef().m[1].target == -1 && d.modDef().m[1].amount == 1.0f, "mod: bad target / amount accepted");
        // Random: one seed, one value; other seeds, other values
        d.event (16, 0, 0, (float) mRandom);
        d.setParams (v.data());
        d.play (60, 0.8, 11); const float r1 = d.engine().patch (0).layer[1].pitch;
        d.play (60, 0.8, 12); const float r2 = d.engine().patch (0).layer[1].pitch;
        d.play (60, 0.8, 11); const float r3 = d.engine().patch (0).layer[1].pitch;
        CHECK (r1 == r3 && r1 != r2 && std::abs (r1) <= 24.0f, "mod random: %.2f %.2f %.2f", r1, r2, r3);
        // Combo climbs when hits come quickly, and falls back after a pause
        d.event (16, 0, 0, (float) mCombo);
        d.setParams (v.data());
        d.reset(); d.regenerate (3); d.setParams (v.data());
        float c[4];
        for (int i = 0; i < 3; ++i) { d.midiEvent (1, 1, 60, 100); c[i] = d.engine().patch (0).layer[1].pitch; run (d, v, 0.2); }
        run (d, v, 2.0); d.midiEvent (1, 1, 60, 100); c[3] = d.engine().patch (0).layer[1].pitch;
        CHECK (c[0] == 0.0f && c[1] > c[0] && c[2] > c[1] && c[3] == 0.0f, "mod combo: %.2f %.2f %.2f %.2f", c[0], c[1], c[2], c[3]);
        // Take: the last take of 4 reaches the full amount
        d.event (16, 0, 0, (float) mTake);
        auto tv = v; tv[pTakeMode] = 3; tv[pTakes] = 4; tv[pTake] = 4;
        d.setParams (tv.data()); d.midiEvent (1, 1, 60, 100);
        CHECK (std::abs (d.engine().patch (0).layer[1].pitch - 24.0f) < 0.01f, "mod take: %.2f", d.engine().patch (0).layer[1].pitch);
        // saved and restored
        const std::string t = d.saveExtra();
        Dsp e; e.prepare (SR); CHECK (e.loadExtra (t), "mod state refused"); e.setParams (v.data());
        CHECK (e.modDef().n == 1 && e.modDef().m[0].source == mTake && e.modDef().m[0].target == pl (1, lPitch) && e.saveExtra() == t, "mod state not restored");
        CHECK (! e.loadExtra ("conjure-kit 5\nn 0 99 -1 0 0\n") , "bad mod source accepted");
        CHECK (! e.loadExtra ("conjure-kit 4\n"), "old state version accepted");
    }
    {
        // an LFO on a held sound's level: the level swings; on a one-shot it is read once
        Dsp d; d.prepare (SR); d.regenerate (3);
        auto v = toneVec(); v[pGate] = 1; v[pLfo1Rate] = 2.0f; v[pl (1, lLevel)] = 50;
        d.event (16, 0, 0, (float) mLfo1); d.event (16, 0, 1, (float) pl (1, lLevel)); d.event (16, 0, 2, 0.4f); d.event (17, 1, 0, 0);
        d.setParams (v.data()); d.midiEvent (1, 1, 60, 100);
        const auto a = run (d, v, 1.5);
        double lo = 1e9, hi = 0;
        for (double t = 0.5; t < 1.45; t += 0.05) { const double r = rmsIn (a.ch[0], t, t + 0.05); lo = std::min (lo, r); hi = std::max (hi, r); }
        CHECK (! a.bad && hi > lo * 3.0, "LFO on a held sound: rms %.4f .. %.4f", lo, hi);
        // the Input level is a source too
        Dsp e; e.prepare (SR); e.regenerate (3);
        auto w = toneVec(); w[pGate] = 1; w[pl (1, lLevel)] = 10;
        e.event (16, 0, 0, (float) mInput); e.event (16, 0, 1, (float) pl (1, lLevel)); e.event (16, 0, 2, 0.9f); e.event (17, 1, 0, 0);
        e.setParams (w.data()); e.midiEvent (1, 1, 60, 100);
        std::vector<float> in ((size_t) SR, 0.0f); for (int i = (int) (0.5 * SR); i < (int) SR; ++i) in[(size_t) i] = 0.8f * (float) std::sin (0.05 * i);
        const auto b = run (e, w, 1.0, &in);
        CHECK (rmsIn (b.ch[0], 0.8, 1.0) > rmsIn (b.ch[0], 0.3, 0.5) * 4.0, "input level did not move the sound (%.4f -> %.4f)", rmsIn (b.ch[0], 0.3, 0.5), rmsIn (b.ch[0], 0.8, 1.0));
    }

    // ---------------------------------------------------------------- switches
    {
        Dsp d; d.prepare (SR); d.regenerate (3);
        auto v = presetVec (eventPreset (evHit));
        d.setParams (v.data());
        d.event (21, 0, (float) swSurface, 0);                 // Switch A: Grass / Stone / Wood / Metal
        d.event (20, (float) (1 * 32 + 3 * 8 + 0), (float) pWeight, 80.0f);     // Switch B state 4: Weight 80
        d.event (20, (float) (1 * 32 + 3 * 8 + 1), (float) pMode, 1.0f);        // refused
        CHECK (d.switchDef().set[0] == swSurface && d.switchDef().o[1][3][1].param == -1, "switch template / bad target");
        int gens[4]; double peaks[4];
        for (int st = 0; st < 4; ++st)
        {
            auto w = v; w[pSwitchA] = (float) st;
            d.reset(); d.regenerate (3); d.setParams (w.data()); d.midiEvent (1, 1, 60, 100);
            gens[st] = d.engine().patch (0).layer[0].gen;
            const auto a = run (d, w, 3.0);
            peaks[st] = peakIn (a.ch[0], 0, 3.0);
            CHECK (! a.bad && peaks[st] > 0.02 && peaks[st] <= 0.892 && peakIn (a.ch[0], 2.9, 3.0) < 2e-3, "surface %s: peak %.3f", switchStateName (swSurface, st), peaks[st]);
        }
        CHECK (gens[0] == gBurst && gens[1] == gClick && gens[2] == gThwack, "surface generators %d %d %d", gens[0], gens[1], gens[2]);
        auto w = v; w[pSwitchB] = 3;
        d.setParams (w.data());
        const Patch heavy = d.patchNow (0);
        d.setParams (v.data());
        CHECK (heavy.layer[1].pitch < d.patchNow (0).layer[1].pitch - 5.0f, "switch B did not set the macro");
        // kit keys take the switch too
        auto k = v; k[pMode] = 1; k[pKitLow] = 36; k[pSwitchA] = 2;
        d.setParams (k.data());
        CHECK (d.patchNow (4).layer[0].gen == gThwack, "switch did not reach a kit key");
        // the other templates fill something in every state they should
        for (int set : { swSize, swElement })
        {
            Override o[kSwStates][kSwOver];
            switchTemplate (set, v.data(), o);
            int n = 0; for (auto& st : o) for (auto& x : st) n += x.param >= 0 ? 1 : 0;
            CHECK (n >= 8, "template %s is thin (%d)", kSwitchSets[set], n);
        }
        // saved and restored
        const std::string t = d.saveExtra();
        Dsp e; e.prepare (SR); CHECK (e.loadExtra (t), "switch state refused"); e.setParams (v.data());
        CHECK (e.saveExtra() == t && e.switchDef().o[1][3][0].param == pWeight && e.switchDef().o[1][3][0].value == 80.0f, "switch state not restored");
        // clearing
        d.event (21, 0, (float) swCustom, 0); d.setParams (v.data());
        CHECK (! switchUsed (d.switchDef(), 0) && switchUsed (d.switchDef(), 1), "switch clear");
    }

    // ---------------------------------------------------------------- Feed (your own sample)
    {
        Dsp d; d.prepare (SR); d.regenerate (3);
        std::vector<float> v ((size_t) kNumParams);
        for (int k = 0; k < kNumParams; ++k) v[(size_t) k] = params()[k].def;
        Patch p; p.layer[1] = mk (gFeed, 0.8f, 0, 800, 1.0f, 0, 0, 60, 0.0f, 0.0f);
        paramsFromPatch (p, v.data());
        v[pVPitch] = v[pVTime] = v[pVTone] = v[pVLevel] = 0;
        d.setParams (v.data()); d.midiEvent (1, 1, 60, 100);
        const auto none = run (d, v, 0.5);
        CHECK (! none.bad && peakIn (none.ch[0], 0, 0.5) == 0.0, "Feed without a sample makes sound");
        std::vector<float> smp ((size_t) SR); for (size_t i = 0; i < smp.size(); ++i) smp[i] = 0.7f * (float) std::sin (sk::twoPi * 440.0 * (double) i / SR);
        d.setFeedAudio (smp.data(), (int) smp.size());
        CHECK (d.feedLength() == (int) SR, "feed length %d", d.feedLength());
        d.midiEvent (1, 1, 60, 100);
        const auto a = run (d, v, 0.5);
        d.midiEvent (1, 1, 72, 100);
        const auto b = run (d, v, 0.5);
        const int c0 = crossings (a.ch[0], 0.05, 0.25), c1 = crossings (b.ch[0], 0.05, 0.25);
        CHECK (! a.bad && peakIn (a.ch[0], 0, 0.3) > 0.1 && std::abs (c0 - 88) <= 2 && std::abs (c1 - 176) <= 3, "Feed: peak %.3f, %d / %d cycles in 0.2 s", peakIn (a.ch[0], 0, 0.3), c0, c1);
        // held past the end of the sample: wraps without NaN or a spike
        auto g = v; g[pGate] = 1; d.reset(); d.regenerate (3); d.setParams (g.data()); d.midiEvent (1, 1, 60, 100);
        const auto h = run (d, g, 2.5);
        CHECK (! h.bad && rmsIn (h.ch[0], 2.0, 2.5) > 0.05 && peakIn (h.ch[0], 0, 2.5) <= 0.892, "Feed held: rms %.3f", rmsIn (h.ch[0], 2.0, 2.5));
        // Lock Randomness keeps the sample, mods, switches and kit chains
        d.event (17, 3, 0, 0); d.event (15, 2, 4, 0); d.event (20, 0, (float) pGrit, 50.0f);
        Dsp pristine; pristine.prepare (SR);
        d = pristine;
        d.setParams (v.data());
        CHECK (d.feedLength() == (int) SR && d.modDef().n == 3 && d.kitChains().n[2] == 4 && d.switchDef().o[0][0][0].param == pGrit, "restart lost the sample or the setup");
        d.midiEvent (1, 1, 60, 100);
        CHECK (peakIn (run (d, v, 0.3).ch[0], 0, 0.3) > 0.1, "restart: Feed silent");
    }

    // ---------------------------------------------------------------- audio trigger
    {
        Dsp d; d.prepare (SR); d.regenerate (3);
        auto v = presetVec (eventPreset (evUI)); v[pAudioTrig] = 1; v[pTrigThresh] = -24;
        std::vector<float> in ((size_t) (2 * SR), 0.0f); Rng r; r.seed (4);
        auto burst = [&] (double at, double amp) { for (int i = 0; i < 2400; ++i) in[(size_t) (at * SR) + (size_t) i] = (float) (amp * r.bip() * std::exp (-i / 400.0)); };
        burst (0.2, 0.8); burst (0.7, 0.8); burst (1.2, 0.15); burst (1.6, 0.01);      // loud, loud, soft, under the threshold
        const auto a = run (d, v, 2.0, &in);
        CHECK (d.engine().hits() == 3, "audio trigger: %d hits (want 3)", d.engine().hits());
        CHECK (! a.bad && peakIn (a.ch[0], 0.2, 0.4) > 0.05 && peakIn (a.ch[0], 1.2, 1.4) < peakIn (a.ch[0], 0.2, 0.4) * 0.8, "audio trigger: level does not follow the input (%.3f / %.3f)", peakIn (a.ch[0], 0.2, 0.4), peakIn (a.ch[0], 1.2, 1.4));
        // a steady tone triggers once, not all the time; off: never
        Dsp e; e.prepare (SR); e.regenerate (3);
        std::vector<float> tone ((size_t) (2 * SR)); for (size_t i = 0; i < tone.size(); ++i) tone[i] = 0.5f * (float) std::sin (0.03 * (double) i);
        run (e, v, 2.0, &tone);
        CHECK (e.engine().hits() == 1, "steady input: %d hits", e.engine().hits());
        v[pAudioTrig] = 0; e.reset(); run (e, v, 2.0, &in);
        CHECK (e.engine().hits() == 0, "audio trigger off still fires");
    }

    // ---------------------------------------------------------------- auto-repeat
    {
        Dsp d; d.prepare (SR); d.regenerate (3);
        auto v = presetVec (eventPreset (evUI)); v[pRepeat] = 1; v[pRepRate] = 10.0f;
        d.setParams (v.data()); d.midiEvent (1, 1, 60, 100);
        run (d, v, 1.05);
        CHECK (d.engine().hits() == 11, "repeat free 10 Hz: %d hits in 1.05 s", d.engine().hits());
        d.midiEvent (2, 1, 60, 0); run (d, v, 0.5);
        CHECK (d.engine().hits() == 11, "repeat goes on after the key is up (%d)", d.engine().hits());
        // sync: 1/8 at 150 bpm = 0.2 s
        v[pRepeat] = 2; v[pRepDiv] = 3;
        d.reset(); d.regenerate (3); d.setTransport (150.0, 0.0, true); d.setParams (v.data()); d.midiEvent (1, 1, 60, 100);
        run (d, v, 1.05);
        CHECK (d.engine().hits() == 6, "repeat sync: %d hits", d.engine().hits());
        // jitter keeps the average rate and stays repeatable
        v[pRepeat] = 1; v[pRepJitter] = 100;
        int h[2];
        for (int k = 0; k < 2; ++k) { d.reset(); d.regenerate (9); d.setParams (v.data()); d.midiEvent (1, 1, 60, 100); run (d, v, 3.0); h[k] = d.engine().hits(); }
        CHECK (h[0] == h[1] && h[0] >= 24 && h[0] <= 38, "repeat jitter: %d / %d hits", h[0], h[1]);
        // the Trigger parameter repeats too
        v[pRepJitter] = 0; auto on = v; on[pTrigger] = 1;
        d.reset(); d.regenerate (3); run (d, v, 0.01); run (d, on, 0.55);
        CHECK (d.engine().hits() == 6, "repeat with Trigger: %d", d.engine().hits());
    }

    // ---------------------------------------------------------------- Kit mode: a chain per key, and keys are not pitches
    {
        Dsp d; d.prepare (SR); d.regenerate (3);
        auto v = presetVec (0); v[pMode] = 1; v[pKitLow] = 36; v[pVPitch] = v[pVTime] = v[pVTone] = v[pVLevel] = 0;
        for (int k = 0; k < kKitKeys; ++k) d.event (1, (float) k, (float) eventPreset (evUI), 0);
        d.event (15, 2, 2, 0);                                                 // key 2: two steps
        d.event (14, 2 * 8 + 0, 4, 5); d.event (14, 2 * 8 + 0, 0, 250);       //   key 5 after 250 ms
        d.event (14, 2 * 8 + 1, 4, 2); d.event (14, 2 * 8 + 1, 0, 500); d.event (14, 2 * 8 + 1, 2, -12);     //   itself again after 500 ms, quieter (no chain of its own then)
        d.setParams (v.data()); d.midiEvent (1, 1, 38, 100);
        const auto a = run (d, v, 1.2);
        const double p0 = peakIn (a.ch[0], 0, 0.12), p1 = peakIn (a.ch[0], 0.25, 0.37), p2 = peakIn (a.ch[0], 0.5, 0.62), gap = peakIn (a.ch[0], 0.16, 0.24), late = peakIn (a.ch[0], 0.7, 1.2);
        std::printf ("kit chain: %.3f %.3f %.3f, gap %.5f, after %.5f\n", p0, p1, p2, gap, late);
        CHECK (d.engine().hits() == 3 && p0 > 0.05 && p1 > 0.05 && p2 > 0.01 && p2 < p1 * 0.7 && gap < 1e-3 && late < 1e-3, "kit chain");
        d.reset(); d.regenerate (3); d.setParams (v.data()); d.midiEvent (1, 1, 39, 100); run (d, v, 1.0);
        CHECK (d.engine().hits() == 1, "a key without a chain played one (%d)", d.engine().hits());
        const std::string t = d.saveExtra();
        Dsp e; e.prepare (SR); CHECK (e.loadExtra (t), "kit chain state refused"); e.setParams (v.data());
        CHECK (e.saveExtra() == t && e.kitChains().n[2] == 2 && e.kitChains().step[2][0].slot == 5 && e.kitChains().step[2][1].gainDb == -12.0f, "kit chain state not restored");
        // a kit key sounds like the same sound played on the root key in Chromatic mode, wherever the kit sits
        auto c = presetVec (eventPreset (evUI)); c[pVPitch] = c[pVTime] = c[pVTone] = c[pVLevel] = 0;
        Dsp x; x.prepare (SR); x.regenerate (3); x.setParams (c.data()); x.play (60, 0.8, 77);
        const auto ref = run (x, c, 0.3);
        Dsp y; y.prepare (SR); y.regenerate (3); y.event (1, 9, (float) eventPreset (evUI), 0); y.setParams (v.data()); y.play (45, 0.8, 77);
        const auto kit = run (y, v, 0.3);
        double diff = 0; for (size_t i = 0; i < ref.ch[0].size(); ++i) diff = std::max (diff, (double) std::abs (ref.ch[0][i] - kit.ch[0][i]));
        CHECK (diff < 1e-6, "a kit key is pitched by its key (diff %.4f)", diff);
    }

    // ---------------------------------------------------------------- surround
    {
        auto v = presetVec (eventPreset (evCast)); v[pVPitch] = v[pVTime] = v[pVTone] = v[pVLevel] = 0;
        auto render = [&] (sk::OutMode mode, float depth, double lfe)
        {
            Dsp d; d.prepare (SR); d.regenerate (3); d.setOutput (mode, lfe);
            auto w = v; for (int l = 0; l < kLayers; ++l) w[pl (l, lDepth)] = depth;
            d.setParams (w.data()); d.play (60, 0.8, 5);
            return run (d, w, 3.0);
        };
        const auto st = render (sk::OutMode::stereo, 100, 1.0);
        for (int c = 2; c < 8; ++c) CHECK (peakIn (st.ch[c], 0, 3) == 0.0, "stereo: channel %d is not silent", c);
        const auto st0 = render (sk::OutMode::stereo, 0, 0.0);
        double dd = 0; for (size_t i = 0; i < st.ch[0].size(); ++i) dd = std::max (dd, (double) std::abs (st.ch[0][i] - st0.ch[0][i]));
        CHECK (dd == 0.0, "stereo: Depth changes the sound (%.6f)", dd);
        const auto front = render (sk::OutMode::surround51, 0, 0.0);
        dd = 0; for (size_t i = 0; i < st.ch[0].size(); ++i) dd = std::max (dd, (double) std::abs (front.ch[0][i] - st0.ch[0][i]) + (double) std::abs (front.ch[1][i] - st0.ch[1][i]));
        CHECK (dd < 1e-9, "5.1 at Depth 0: the front pair differs from stereo (%.6f)", dd);
        CHECK (peakIn (front.ch[2], 0, 3) == 0.0 && peakIn (front.ch[3], 0, 3) == 0.0 && peakIn (front.ch[6], 0, 3) == 0.0, "5.1: C / LFE / rear not silent");
        CHECK (peakIn (front.ch[4], 0, 3) > 0.001 && peakIn (front.ch[4], 0, 3) < peakIn (front.ch[0], 0, 3) * 0.6, "5.1 at Depth 0: the surrounds should carry only room (%.4f vs %.4f)", peakIn (front.ch[4], 0, 3), peakIn (front.ch[0], 0, 3));
        const auto back = render (sk::OutMode::surround51, 100, 0.5);
        CHECK (! back.bad && rmsIn (back.ch[4], 0, 2) > rmsIn (back.ch[0], 0, 2) * 2.0, "5.1 at Depth 100: not behind (front %.4f, rear %.4f)", rmsIn (back.ch[0], 0, 2), rmsIn (back.ch[4], 0, 2));
        CHECK (peakIn (back.ch[3], 0, 3) > 1e-4, "5.1: no LFE");
        const auto mid = render (sk::OutMode::surround71, 50, 0.0);
        const double e = rmsIn (mid.ch[4], 0, 2);
        CHECK (! mid.bad && e > 1e-3 && std::abs (rmsIn (mid.ch[6], 0, 2) - e) < 1e-9 && rmsIn (mid.ch[0], 0, 2) > 1e-3, "7.1 at Depth 50: sides / rears / front");
        for (int c = 0; c < 8; ++c) CHECK (peakIn (back.ch[c], 0, 3) <= 0.892 && peakIn (mid.ch[c], 0, 3) <= 0.892, "surround channel %d over the ceiling", c);
        std::printf ("surround: 5.1 depth 100 front %.4f rear %.4f lfe %.4f; 7.1 depth 50 front %.4f side %.4f\n", rmsIn (back.ch[0], 0, 2), rmsIn (back.ch[4], 0, 2), rmsIn (back.ch[3], 0, 2), rmsIn (mid.ch[0], 0, 2), e);
    }

    // ---------------------------------------------------------------- rune codes carry the new sound parameters
    {
        auto v = presetVec (loopPreset (3)); v[pl (2, lDepth)] = 70; v[pLfo1Rate] = 5.0f; v[pRepeat] = 2;
        const std::string code = rune::encode (v.data(), 4242);
        std::vector<float> w ((size_t) kNumParams); uint32_t seed = 0;
        CHECK (code.compare (0, 5, "CNJ2-") == 0 && rune::decode (code, w.data(), seed) && seed == 4242, "rune: v2 code");
        CHECK (w[pLoop] == 1.0f && std::abs (w[pl (2, lDepth)] - 70.0f) < 0.01f && std::abs (w[pLfo1Rate] - 5.0f) < 0.01f && w[pRepeat] == 2.0f, "rune: new parameters lost");
        std::string old = code; old[3] = '1';
        CHECK (! rune::decode (old, w.data(), seed), "rune: a v1 code is accepted");
    }

    // ---------------------------------------------------------------- renders
    {
        namespace fs = std::filesystem;
        const fs::path root = fs::temp_directory_path() / "conjure_t_v2";
        std::error_code ec; fs::remove_all (root, ec);
        // loop: right length, seamless, marked
        render::Job job; job.params = presetVec (loopPreset (0)); job.opt.folder = (root / "loop").string(); job.opt.soundName = "Engine";
        job.opt.count = 2; job.opt.bits = 32; job.opt.loopSeconds = 2.0; job.opt.loopFadeMs = 300;
        const auto loops = render::renderLoops (job);
        CHECK (loops.size() == 2 && std::abs (loops[0].seconds - 2.0) < 1e-3, "loop render: %d files", (int) loops.size());
        if (! loops.empty())
        {
            const auto b = slurp (root / "loop" / loops[0].file);
            CHECK (b.size() > 44 + 2 * 96000 * 4 && rd32 (b, 40) == 2u * 96000u * 4u, "loop wav size");
            const size_t data = 44, n = 96000;
            auto smp = [&] (size_t i) { float f; std::memcpy (&f, &b[data + i * 8], 4); return (double) f; };
            double step = 0, seam = std::abs (smp (0) - smp (n - 1)), pk = 0;
            for (size_t i = 1; i < n; ++i) { step = std::max (step, std::abs (smp (i) - smp (i - 1))); pk = std::max (pk, std::abs (smp (i))); }
            CHECK (seam <= step * 1.5 && pk > 0.5, "loop seam %.4f against the largest step inside %.4f (peak %.3f)", seam, step, pk);
            const size_t sm = data + n * 8;
            CHECK (b.size() == sm + 68 && std::memcmp (&b[sm], "smpl", 4) == 0 && rd32 (b, sm + 8 + 28) == 1 && rd32 (b, sm + 8 + 36 + 12) == n - 1, "loop marker");
            std::printf ("loop render: seam %.5f, largest step %.5f\n", seam, step);
        }
        // a Loop sound in a batch render still ends
        job.opt.folder = (root / "batch").string(); job.opt.count = 1; job.opt.maxSeconds = 6.0;
        const auto bt = render::renderBatch (job);
        CHECK (bt.size() == 1 && bt[0].seconds > 2.5 && bt[0].seconds < 6.0, "loop sound in a batch: %.2f s", bt.empty() ? 0.0 : bt[0].seconds);
        // surround: one 6-channel file, or six mono files
        render::Job sj; sj.params = presetVec (eventPreset (evCast)); sj.params[pl (3, lDepth)] = 100; sj.opt.folder = (root / "s51").string();
        sj.opt.count = 1; sj.opt.layout = 1; sj.opt.lfe = 0.5; sj.opt.bits = 16; sj.opt.name = "cast";
        const auto s1 = render::renderBatch (sj);
        CHECK (s1.size() == 1 && s1[0].file == "cast.wav", "5.1 batch");
        if (! s1.empty())
        {
            const auto b = slurp (root / "s51" / "cast.wav");
            CHECK (b.size() > 68 && (b[20] | (b[21] << 8)) == 0xFFFE && b[22] == 6 && rd32 (b, 40) == 0x3F, "5.1 wav header");
        }
        sj.opt.layout = 2; sj.opt.splitSpeakers = true; sj.opt.folder = (root / "s71").string();
        const auto s2 = render::renderBatch (sj);
        int files = 0; for (auto& e : fs::directory_iterator (root / "s71", ec)) files += e.path().extension() == ".wav" ? 1 : 0;
        CHECK (s2.size() == 1 && s2[0].file == "cast_{spk}.wav" && files == 8 && fs::exists (root / "s71" / "cast_Lsr.wav"), "7.1 split: %d files", files);
        // switch matrix
        Dsp d; d.prepare (SR); const auto hv = presetVec (eventPreset (evHit)); d.setParams (hv.data());
        d.event (21, 0, (float) swSurface, 0); d.event (21, 1, (float) swSize, 0); d.setParams (hv.data());
        render::Job wj; wj.params = hv; wj.extra = d.saveExtra(); wj.opt.folder = (root / "sw").string(); wj.opt.soundName = "Step"; wj.opt.bits = 16;
        const auto sw = render::renderSwitches (wj);
        CHECK (sw.size() == 16 && fs::exists (root / "sw" / "Step_Wood_Huge.wav") && fs::exists (root / "sw" / "Step_switches.json"), "switch matrix: %d files", (int) sw.size());
        std::ifstream jf (root / "sw" / "Step_switches.json"); std::string js ((std::istreambuf_iterator<char> (jf)), std::istreambuf_iterator<char>());
        CHECK (js.find ("\"A\": \"Metal\", \"B\": \"Small\", \"file\": \"Step_Metal_Small.wav\"") != std::string::npos && js.find ("\"kind\": \"Surface\"") != std::string::npos, "switch json");
        wj.extra.clear();
        CHECK (render::renderSwitches (wj).empty(), "switch matrix without switches");
        // Feed in a render (the sample is resampled to the render's rate)
        render::Job fj; fj.params.assign ((size_t) kNumParams, 0.0f);
        for (int k = 0; k < kNumParams; ++k) fj.params[(size_t) k] = params()[k].def;
        Patch p; p.layer[1] = mk (gFeed, 0.8f, 0, 500, 1.0f, 0, 0, 60, 0.0f, 0.0f); paramsFromPatch (p, fj.params.data());
        fj.feed.resize (44100); for (size_t i = 0; i < fj.feed.size(); ++i) fj.feed[i] = 0.5f * (float) std::sin (sk::twoPi * 300.0 * (double) i / 44100.0);
        fj.feedSr = 44100.0; fj.opt.folder = (root / "feed").string(); fj.opt.count = 1;
        CHECK (render::renderBatch (fj).size() == 1, "Feed render is silent");
        fs::remove_all (root, ec);
    }

    // ---------------------------------------------------------------- repeatable, and what the live path costs
    {
        auto v = presetVec (loopPreset (3));
        std::vector<float> a, b;
        for (int k = 0; k < 2; ++k)
        {
            Dsp d; d.prepare (SR); d.regenerate (31);
            d.event (16, 0, 0, (float) mLfo2); d.event (16, 0, 1, (float) pl (2, lCutoff)); d.event (16, 0, 2, 0.3f);
            d.event (16, 1, 0, (float) mRandom); d.event (16, 1, 1, (float) pl (1, lPitch)); d.event (16, 1, 2, 0.1f); d.event (17, 2, 0, 0);
            d.setParams (v.data()); d.midiEvent (1, 1, 60, 100); d.midiEvent (1, 1, 67, 90);
            (k == 0 ? a : b) = run (d, v, 2.0).ch[0];
        }
        CHECK (a == b, "the same seed gives a different loop");

        Dsp d; d.prepare (SR); d.regenerate (31); d.setOutput (sk::OutMode::surround71, 0.5);
        for (int i = 0; i < kMods; ++i) { d.event (16, (float) i, 0, (float) (i & 1 ? mLfo1 : mLfo2)); d.event (16, (float) i, 1, (float) pl (i % 4, i < 4 ? lCutoff : lLevel)); d.event (16, (float) i, 2, 0.1f); }
        d.event (17, kMods, 0, 0);
        for (int l = 0; l < kLayers; ++l) v[pl (l, lDepth)] = 50;
        d.setParams (v.data());
        for (int k = 0; k < 8; ++k) d.midiEvent (1, 1, 48 + 3 * k, 100);
        const auto t0 = std::chrono::steady_clock::now();
        const auto r = run (d, v, 5.0);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("CPU: 8 held loop voices, 8 running mods, 7.1: %.1f%% of one core (peak %.3f)\n", sec / 5.0 * 100.0, peakIn (r.ch[0], 0, 5));
        CHECK (! r.bad && d.engine().activeVoices() == 8 && sec / 5.0 < 0.6, "live path too slow or broken");
    }

    std::printf (fails == 0 ? "t_v2: all ok\n" : "t_v2: %d failures\n", fails);
    return fails == 0 ? 0 : 1;
}
