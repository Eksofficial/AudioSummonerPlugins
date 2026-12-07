// Reckoner 1.9.0: ALL NODES, the Fix layer (helpers learned from a sound whose problem comes and goes, and following it) and the Timeline.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Reckoner/Source plugins/cantrips3/Reckoner/tests/t_fix.cpp
#include "ReckonerLearn.h"
#include <cstdio>
#include <random>
using namespace rkn;
static int fails = 0;
static void check (bool c, const char* m) { std::printf ("%s %s\n", c ? "ok  " : "FAIL", m); if (! c) ++fails; }
static const double SR = 48000.0;

struct Rig
{
    Multi d; float v[kNumParams];
    Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pCompOn] = 0; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); }
};
// noise with a 2 kHz ringing burst for 0.3 s every 1.5 s (a problem that comes and goes)
static double sig (std::mt19937& g, long i)
{
    static std::uniform_real_distribution<double> u (-0.05, 0.05);
    const double t = (double) i / SR, ph = std::fmod (t, 1.5);
    const double burst = ph < 0.3 ? 0.06 * std::sin (6.283185307179586 * 2000.0 * t) : 0.0;
    return u (g) + burst;
}
// the level of a band (rms, dB) in blocks where the burst is on and where it is off
static void bandLevels (Rig& r, double hz, double& on, double& off, double seconds = 12.0)
{
    std::mt19937 g (3); Bq bp; bp.c = bandpass (SR, hz, 4.0); double eOn = 0, eOff = 0; long nOn = 0, nOff = 0; double out[8];
    for (long i = 0; i < (long) (SR * seconds); ++i)
    {
        const double x = sig (g, i); r.d.process (x, x, out);
        if (i < (long) (SR * 4.0)) continue;                                            // let the helper settle
        const double y = bp.process (out[0]); const double ph = std::fmod ((double) i / SR, 1.5);
        if (ph > 0.05 && ph < 0.28) { eOn += y * y; ++nOn; } else if (ph > 0.6 && ph < 1.4) { eOff += y * y; ++nOff; }
    }
    on = 10.0 * std::log10 (eOn / nOn + 1e-20); off = 10.0 * std::log10 (eOff / nOff + 1e-20);
}

int main()
{
    // 1. ALL NODES
    {
        float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
        v[pG (2)] = -4.0f; v[pG (3)] = 2.0f; v[pD (2)] = -50.0f; v[pAllG] = 3.0f; v[pAllF] = 1.0f; v[pAllQ] = 50.0f;
        float w[kNumParams]; std::memcpy (w, v, sizeof v); Dsp::applyAll (w);
        check (std::abs (w[pG (2)] + 1.0f) < 1e-4 && std::abs (w[pG (3)] - 5.0f) < 1e-4, "ALL NODES Gain adds to every node");
        check (std::abs (w[pF (2)] - 2000.0f) < 0.5f && std::abs (w[pQ (2)] - 2.0f * v[pQ (2)]) < 1e-3, "ALL NODES Freq is in octaves and Q is a factor");
        check (std::abs (w[pD (2)] + 50.0f) < 1e-4, "Add leaves Dynamic where it was while its dial is 0");
        v[pAllMode] = 1.0f; v[pAllD] = 40.0f; v[pAllDT] = 6.0f; std::memcpy (w, v, sizeof v); Dsp::applyAll (w);
        bool all = true; for (int k = 0; k < kNodes; ++k) all = all && std::abs (w[pD (k)] - 40.0f) < 1e-4 && std::abs (w[pDT (k)] + 24.0f) < 1e-4 && std::abs (w[pQ (k)] - 2.0f) < 1e-3;
        check (all, "Absolute: every node gets the same Dynamic, threshold and Q");
        float z[kNumParams]; for (int i = 0; i < kNumParams; ++i) z[i] = kParams[i].def; std::memcpy (w, z, sizeof z); Dsp::applyAll (w);
        check (std::memcmp (w, z, sizeof z) == 0, "everything at zero in Add mode changes nothing");
        Rig r; r.set (pG (2), 6.0f); r.set (pF (2), 1000.0f);
        double o[8], ei = 0, eo = 0; for (int i = 0; i < 48000; ++i) { const double x = 0.03 * std::sin (6.283185307179586 * 1000.0 * i / SR); r.d.process (x, x, o); if (i > 24000) { ei += x * x; eo += o[0] * o[0]; } }
        const double a = 10.0 * std::log10 (eo / ei); r.set (pAllG, -6.0f); ei = eo = 0;
        for (int i = 0; i < 48000; ++i) { const double x = 0.03 * std::sin (6.283185307179586 * 1000.0 * i / SR); r.d.process (x, x, o); if (i > 24000) { ei += x * x; eo += o[0] * o[0]; } }
        const double b = 10.0 * std::log10 (eo / ei);
        std::printf ("     a +6 dB bell: %.2f dB; with ALL NODES Gain -6: %.2f dB\n", a, b);
        check (std::abs (a - 6.0) < 0.5 && std::abs (b) < 0.6, "the engine hears ALL NODES (a +6 bell with Gain -6 is flat; the unused nodes stay out)");
    }
    // 2. LEARN finds the problem that comes and goes: a Learner fed the real analyser's frames
    Fit fit; double on0, off0;
    {
        sk::SpecAnalyser an; an.prepare (SR); std::mt19937 g (3); Learner L; long hop = 0;
        for (long i = 0; i < (long) (SR * 20.0); ++i)
        {
            const double x = sig (g, i); an.push (x);
            if (++hop >= (long) (SR / 30.0)) { hop = 0; L.feed (an.cols(), 0.05f, 1.0 / 30.0); }
        }
        fit = L.fit (false, 100.0f);
        int best = -1; for (int h = 0; h < kHelpers; ++h) if (fit.helper[h].used && (best < 0 || fit.helper[h].cut < fit.helper[best].cut)) best = h;
        std::printf ("     helpers placed: %d; the deepest at %.0f Hz, Q %.1f, cut %.1f dB\n", fit.helpers, best >= 0 ? fit.helper[best].f : 0.0, best >= 0 ? fit.helper[best].q : 0.0, best >= 0 ? fit.helper[best].cut : 0.0);
        check (best >= 0 && std::abs (std::log2 (fit.helper[best].f / 2000.0)) < 0.35 && fit.helper[best].cut < -3.0, "LEARN places a Fix-layer cut on the 2 kHz that comes and goes");
        Rig r; bandLevels (r, 2000.0, on0, off0);
        // a steady bump is not a helper's job
        sk::SpecAnalyser an2; an2.prepare (SR); std::mt19937 g2 (4); Learner L2; hop = 0; std::uniform_real_distribution<double> u (-0.05, 0.05); Bq steady; steady.c = peaking (SR, 3000.0, 9.0, 2.0);
        for (long i = 0; i < (long) (SR * 20.0); ++i) { an2.push (steady.process (u (g2))); if (++hop >= (long) (SR / 30.0)) { hop = 0; L2.feed (an2.cols(), 0.05f, 1.0 / 30.0); } }
        const Fit f2 = L2.fit (false, 100.0f);
        check (f2.helpers == 0 || f2.helper[0].cut > -2.0f, "a steady bump gets no helper (the nodes take it)");
    }
    // 3. the helpers follow the sound: on during the burst, off between, scaled by Dynamic, off with the toggle
    {
        auto load = [&] (Rig& r) { for (int h = 0; h < kHelpers; ++h) { r.v[pHelper0 + 3 * h] = fit.helper[h].f; r.v[pHelper0 + 3 * h + 1] = fit.helper[h].q; r.v[pHelper0 + 3 * h + 2] = fit.helper[h].used ? fit.helper[h].cut : 0.0f; } r.d.setParams (r.v); };
        double on, off;
        Rig a; load (a); bandLevels (a, 2000.0, on, off);
        std::printf ("     2 kHz band: burst %.1f dB, between %.1f dB; with the Fix layer: burst %.1f dB, between %.1f dB\n", on0, off0, on, off);
        check (on0 - on > 3.0, "the Fix layer turns the burst down by several dB");
        check (std::abs (off0 - off) < 1.0, "and leaves the band alone between bursts");
        Rig b; load (b); b.set (pFixFollow, 0.0f); bandLevels (b, 2000.0, on, off);
        check (std::abs (on0 - on) < 0.3 && std::abs (off0 - off) < 0.3, "Dynamic 0: the Fix layer does nothing");
        Rig c; load (c); c.set (pFixFollow, 50.0f); double on5, off5; bandLevels (c, 2000.0, on5, off5);
        Rig d; load (d); bandLevels (d, 2000.0, on, off);
        check (on0 - on5 > 0.3 * (on0 - on) && on0 - on5 < 0.8 * (on0 - on), "Dynamic 50: about half as far");
        Rig e; load (e); e.set (pFixOn, 0.0f); bandLevels (e, 2000.0, on, off);
        check (std::abs (on0 - on) < 0.3, "the Fix layer toggle off: nothing");
    }
    // 4. the Timeline: record the Fix layer against the song position, then play it back from the table
    {
        auto load = [&] (Rig& r) { for (int h = 0; h < kHelpers; ++h) { r.v[pHelper0 + 3 * h] = fit.helper[h].f; r.v[pHelper0 + 3 * h + 1] = fit.helper[h].q; r.v[pHelper0 + 3 * h + 2] = fit.helper[h].used ? fit.helper[h].cut : 0.0f; } r.d.setParams (r.v); };
        auto pass = [&] (Rig& r, std::vector<double>* outv, int seconds) {
            std::mt19937 g (3); double o[8]; double ppq = 0.0; const double bpm = 120.0;
            for (long i = 0; i < (long) (SR * seconds); ++i)
            {
                if ((i & 255) == 0) { r.d.setTransport (bpm, ppq, true); }
                if ((i & 255) == 255) ppq += 256.0 * bpm / (60.0 * SR) - 0.0;
                const double x = sig (g, i); r.d.process (x, x, o); if (outv) outv->push_back (o[0]);
            }
        };
        Rig live; load (live); std::vector<double> ref; pass (live, &ref, 10);
        Rig rec; load (rec); rec.set (pFixRec, 1.0f); pass (rec, nullptr, 10); rec.set (pFixRec, 0.0f); rec.set (pFixMode, 1.0f);
        check (rec.d.timelineRecorded(), "the Timeline was recorded");
        std::vector<double> tl; pass (rec, &tl, 10);
        double de = 0, re = 0; for (size_t i = (size_t) (SR * 3); i < ref.size(); ++i) { const double d = tl[i] - ref[i]; de += d * d; re += ref[i] * ref[i]; }
        std::printf ("     timeline playback against the live pass: difference %.1f dB below the signal\n", 10.0 * std::log10 (re / (de + 1e-30)));
        check (10.0 * std::log10 (re / (de + 1e-30)) > 20.0, "playing the Timeline gives what the live Fix layer gave");
        Rig loaded; load (loaded); loaded.set (pFixMode, 1.0f); const std::string saved = rec.d.saveExtra(); loaded.d.loadExtra (saved);
        std::vector<double> tl2; pass (loaded, &tl2, 10); double d2 = 0, r2 = 0; for (size_t i = (size_t) (SR * 2); i < tl.size(); ++i) { d2 += (tl2[i] - tl[i]) * (tl2[i] - tl[i]); r2 += tl[i] * tl[i]; }
        check (10.0 * std::log10 (r2 / (d2 + 1e-30)) > 30.0 && saved.size() > 100, "the Timeline survives being saved and loaded");
        Rig stopped; load (stopped); stopped.set (pFixMode, 1.0f); stopped.d.loadExtra (saved);
        std::vector<double> st; { std::mt19937 g (3); double o[8]; for (long i = 0; i < (long) (SR * 10); ++i) { const double x = sig (g, i); stopped.d.process (x, x, o); st.push_back (o[0]); } }
        double de2 = 0; for (size_t i = (size_t) (SR * 3); i < ref.size(); ++i) { const double d = st[i] - ref[i]; de2 += (d * d); }
        check (10.0 * std::log10 (re / (de2 + 1e-30)) > 20.0, "with the transport stopped the Fix layer works live");
    }
    // 5. safety: a long noisy run is finite
    { Rig r; for (int h = 0; h < kHelpers; ++h) { r.v[pHelper0 + 3 * h] = 200.0f * (h + 1); r.v[pHelper0 + 3 * h + 2] = -12.0f; } r.d.setParams (r.v); std::mt19937 g (1); std::uniform_real_distribution<double> u (-1, 1); double o[8]; bool ok = true; for (int i = 0; i < 480000; ++i) { r.d.process (u (g), u (g), o); ok = ok && std::isfinite (o[0]) && std::isfinite (o[1]); } check (ok, "finite output on loud noise with every helper at -12 dB"); }
    std::printf ("%d failed\n", fails);
    return fails ? 1 : 0;
}
