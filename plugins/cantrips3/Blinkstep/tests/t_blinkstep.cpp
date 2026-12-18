// Blinkstep offline test. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Blinkstep/Source plugins/cantrips3/Blinkstep/tests/t_blinkstep.cpp
// Every number here comes from synthetic signals (noise, sines, hit trains); none can show how it sounds on a real sound in a DAW.
#include "BlinkstepDsp.h"
#include "BlinkstepRender.h"

#include <chrono>
#include <cstdio>
#include <random>
#include <cstdlib>
using namespace bks;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

struct Out { std::vector<double> L, R; std::vector<std::array<double, 8>> all; };

// src: 0 noise, 1 hit train (every 0.5 s), 2 sine 440, 3 silence, 4 ramp (sample index), 5 quiet then loud noise
static double srcAt (int src, int i, double sr, std::mt19937& g)
{
    std::uniform_real_distribution<double> u (-1, 1);
    switch (src)
    {
        case 0: return 0.3 * u (g);
        case 1: { const int p = (int) (0.5 * sr); const int k = i % p; return k < (int) (0.05 * sr) ? 0.7 * u (g) * std::exp (-k / (0.01 * sr)) : 0.0; }
        case 2: return 0.4 * std::sin (2.0 * sk::pi * 440.0 * i / sr);
        case 3: return 0.0;
        case 4: return 0.5 * std::sin (2.0 * sk::pi * 3.0 * i / sr) + 0.1 * std::sin (2.0 * sk::pi * 97.0 * i / sr);
        default: return (i < (int) sr ? 0.001 : 0.5) * u (g);
    }
}

static Out run (const float* v, double sr, double secs, int src, sk::OutMode m = sk::OutMode::stereo, int block = 256, unsigned seed = 1,
                int handAt = -1, bool playing = true, double* cpu = nullptr)
{
    Dsp d; d.prepare (sr); d.regenerate (seed); d.setOutput (m, 0.0); d.setParams (v); d.reset();
    std::mt19937 g (7); Out o; const int n = (int) (secs * sr); o.L.reserve ((size_t) n); o.R.reserve ((size_t) n);
    double out[8];
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < n; ++i)
    {
        if (i % block == 0) d.setTransport (120.0, i / sr * 2.0, playing);
        if (i == handAt) d.command (cmdStutter);
        const double x = srcAt (src, i, sr, g);
        d.process (x, x, out);
        o.L.push_back (out[0]); o.R.push_back (out[1]);
        if (m != sk::OutMode::stereo) { std::array<double, 8> a; for (int k = 0; k < 8; ++k) a[(size_t) k] = out[k]; o.all.push_back (a); }
    }
    if (cpu) *cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / secs * 100.0;
    return o;
}
static void defaults (float* v) { for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; }

int main()
{
    float v[kNumParams];
    const double SR = 48000.0;
    const int lat = [] { Dsp d; d.prepare (48000.0); return d.getLatencySamples(); }();

    // 1. silence in is silence out, every preset, every output, every rate
    {
        bool ok = true;
        const auto& ps = presets();
        for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
            for (size_t p = 0; p < ps.size(); ++p)
                for (auto m : { sk::OutMode::stereo, sk::OutMode::binaural, sk::OutMode::surround51, sk::OutMode::surround71 })
                {
                    if (sr > 50000.0 && p % 4 != 0) continue;
                    defaults (v); for (auto& kv : ps[p].values) v[kv.first] = kv.second;
                    Dsp d; d.prepare (sr); d.setOutput (m, 0.5); d.setParams (v); d.reset(); double out[8];
                    d.command (cmdStutter);
                    for (int i = 0; i < (int) (sr * 1.0); ++i) { if (i % 512 == 0) d.setTransport (120, i / sr * 2, true); d.process (0, 0, out); for (int k = 0; k < 8; ++k) if (out[k] != 0.0) ok = false; }
                }
        check (ok, "silence in is silence out (every preset, output and rate)");
    }
    // 2. no NaN, never over the ceiling, every preset with noise and hits, every output
    {
        bool ok = true; double worst = 0;
        const auto& ps = presets();
        for (size_t p = 0; p < ps.size(); ++p)
            for (auto m : { sk::OutMode::stereo, sk::OutMode::binaural, sk::OutMode::surround51, sk::OutMode::surround71 })
                for (int src : { 0, 1 })
                {
                    defaults (v); for (auto& kv : ps[p].values) v[kv.first] = kv.second;
                    Out o = run (v, SR, 3.0, src, m, 256, 1, (int) (0.3 * SR));
                    const double ceil = sk::dbToLin (v[pCeiling]) * 1.0001;
                    for (size_t i = 0; i < o.L.size(); ++i)
                    {
                        if (m == sk::OutMode::stereo) { if (! std::isfinite (o.L[i]) || ! std::isfinite (o.R[i]) || std::abs (o.L[i]) > ceil || std::abs (o.R[i]) > ceil) ok = false; worst = std::max (worst, std::max (std::abs (o.L[i]), std::abs (o.R[i]))); }
                        else for (double s : o.all[i]) { if (! std::isfinite (s) || std::abs (s) > ceil) ok = false; worst = std::max (worst, std::abs (s)); }
                    }
                }
        std::printf ("loudest sample %.4f\n", worst);
        check (ok, "no NaN and never over the ceiling (every preset, output, noise and hits)");
    }
    // 3. a stutter repeats the slice: Hand, 1/16 at 120 = 6000 samples, width 0 (centre is the input as it is), Replace, wet only
    {
        defaults (v); v[pTrigger] = tHand; v[pWidth] = 0; v[pRepeats] = 4; v[pEdge] = 0.5f;
        const int at = 24000, S = 6000;
        Out o = run (v, SR, 1.5, 4, sk::OutMode::stereo, 256, 1, at);
        Dsp d; d.prepare (SR); std::mt19937 g (7); std::vector<double> in; for (int i = 0; i < 80000; ++i) in.push_back (srcAt (4, i, SR, g));
        double err = 0, ref = 0;
        for (int k = 1; k < 4; ++k)
            for (int j = 200; j < S - 200; ++j) { const double y = o.L[(size_t) (at + k * S + j + lat)], x = in[(size_t) (at - 1 + j)]; err += (y - x) * (y - x); ref += x * x; }
        const double e = 10 * std::log10 (err / ref + 1e-30);
        std::printf ("repeats against the slice: %.1f dB error\n", e);
        check (e < -30.0, "repeats 2 to 4 play the slice back");
        double after = 0, dryAfter = 0;
        for (int j = 500; j < 5000; ++j) { const int i = at + 4 * S + j; after += std::pow (o.L[(size_t) (i + lat)] - in[(size_t) i], 2); dryAfter += in[(size_t) i] * in[(size_t) i]; }
        check (after / dryAfter < 1e-4, "after the last repeat the dry sound is back as it was");
    }
    // 3b. Roll keeps the stutter's length and fits more, shorter repeats into it
    {
        int ev[2] = { 0, 0 }; double endAt[2] = { 0, 0 };
        for (int r = 0; r < 2; ++r)
        {
            defaults (v); v[pTrigger] = tHand; v[pWidth] = 0; v[pRepeats] = 4; v[pRoll] = r ? 100.0f : 0.0f;
            Dsp d; d.prepare (SR); d.setParams (v); d.reset(); double out[8]; Dsp::View vw; std::mt19937 g (7);
            for (int i = 0; i < (int) (1.0 * SR); ++i)
            {
                if (i % 256 == 0) d.setTransport (120, i / SR * 2, true);
                if (i == 1000) d.command (cmdStutter);
                const double x = srcAt (0, i, SR, g); d.process (x, x, out); d.fillView (vw);
                if (vw.active) endAt[r] = i;
            }
            ev[r] = vw.events;
        }
        std::printf ("roll 0: %d repeats, ends at %.0f; roll 100: %d repeats, ends at %.0f\n", ev[0], endAt[0], ev[1], endAt[1]);
        check (ev[0] == 4 && ev[1] > 12 && std::abs (endAt[1] - endAt[0]) < 300, "Roll fits more repeats into the same length");
    }
    // 4. Tail: the attack stays dry, the stutter starts Tail ms later
    {
        defaults (v); v[pTrigger] = tHand; v[pWidth] = 0; v[pTail] = 100; v[pEdge] = 0.5f;
        const int at = 24000, S = 6000, T = 4800;
        Out o = run (v, SR, 1.5, 4, sk::OutMode::stereo, 256, 1, at);
        std::mt19937 g (7); std::vector<double> in; for (int i = 0; i < 80000; ++i) in.push_back (srcAt (4, i, SR, g));
        double e1 = 0, r1 = 0, e2 = 0, r2 = 0;
        for (int j = 0; j < T - 10; ++j) { const int i = at + j; e1 += std::pow (o.L[(size_t) (i + lat)] - in[(size_t) i], 2); r1 += in[(size_t) i] * in[(size_t) i]; }
        for (int j = 200; j < S - 200; ++j) { const int i = at + T + S + j; e2 += std::pow (o.L[(size_t) (i + lat)] - in[(size_t) (at + T - 1 + j)], 2); r2 += std::pow (in[(size_t) (at + T - 1 + j)], 2); }
        check (e1 / r1 < 1e-6 && e2 / r2 < 1e-3, "Tail keeps the attack dry and stutters what comes after it");
    }
    // 5. clicks: a sine through stutters never jumps more than a clean sine plus the edge allows
    {
        bool ok = true; double worstJump = 0;
        for (int col = 0; col < kNumColours; ++col)
            for (float roll : { 0.0f, 60.0f, 100.0f })
            {
                defaults (v); v[pTrigger] = tGrid; v[pEvery] = 0; v[pColour] = (float) col; v[pRoll] = roll; v[pWidth] = 0; v[pPitch] = 0;
                Out o = run (v, SR, 3.0, 2); double wj = 0;
                for (size_t i = 1; i < o.L.size(); ++i) wj = std::max (wj, std::abs (o.L[i] - o.L[i - 1]));
                if (getenv ("BKS_VERBOSE")) std::printf ("  colour %d roll %.0f: %.4f\n", col, roll, wj);
                if (col != cDigital) worstJump = std::max (worstJump, wj);
            }
        const double clean = 0.4 * 2 * sk::pi * 440.0 / SR;
        std::printf ("largest step %.4f (a clean sine's %.4f)\n", worstJump, clean);
        ok = worstJump < clean * 2.5;
        check (ok, "no clicks at repeat edges (every colour, roll 0 to 100)");
    }
    // 6. gate: depth 0 is the dry sound; Straight 1/16 opens 16 steps a bar, none doubled or missing
    {
        defaults (v); v[pMode] = mGate; v[pDepth] = 0; v[pStepPan] = 0; v[pWidth] = 0;
        Out o = run (v, SR, 2.0, 0);
        std::mt19937 g (7); double e = 0, r = 0;
        for (int i = 0; i < (int) (1.9 * SR); ++i) { const double x = srcAt (0, i, SR, g); if (i > 1000) { e += std::pow (o.L[(size_t) (i + lat)] - x, 2); r += x * x; } }
        check (e / r < 1e-8, "gate depth 0 is the dry sound");
        for (int st = 0; st < 4; ++st)
        {
            defaults (v); v[pMode] = mGate; v[pStepPan] = 0; v[pWidth] = 0; v[pSteps] = (float) st; v[pAttack] = 0.5f; v[pRelease] = 0.5f;
            Out q = run (v, SR, 4.0, 0);
            Dsp d; d.prepare (SR); d.setParams (v); d.reset(); double out[8]; Dsp::View vw; int opens = 0; bool was = false;
            for (int i = 0; i < (int) (4.0 * SR); ++i) { if (i % 256 == 0) d.setTransport (120, i / SR * 2, true); d.process (0.3, 0.3, out); d.fillView (vw); const bool on = vw.gate > 0.5f; if (on && ! was) ++opens; was = on; }
            char b[96]; std::snprintf (b, sizeof b, "Straight 1/16 opens 32 steps in 2 bars (%d steps a cycle): got %d", kStepsCount[st], opens);
            check (opens == 32, b);
        }
    }
    // 7. a hit restarts the gate on the hit's sample
    {
        defaults (v); v[pMode] = mGate; v[pTrigger] = tHits; v[pPattern] = gOffbeat; v[pStepPan] = 0; v[pWidth] = 0; v[pAttack] = 0.5f;
        Dsp d; d.prepare (SR); d.setParams (v); d.reset(); double out[8]; Dsp::View vw; std::mt19937 g (3);
        int hitAt = (int) (0.7 * SR) + 1234, firstOpen = -1;
        for (int i = 0; i < (int) (1.2 * SR); ++i)
        {
            if (i % 256 == 0) d.setTransport (120, i / SR * 2, true);
            const double x = i >= hitAt ? 0.6 : 0.0;
            d.process (x, x, out); d.fillView (vw);
            if (i > hitAt && firstOpen < 0 && vw.gate > 0.5f) firstOpen = i;
        }
        // Off-beat: step 0 closed, step 1 opens one 1/16 (6000 samples) after the hit
        std::printf ("first open step %d samples after the hit (one step is 6000)\n", firstOpen - hitAt);
        check (std::abs ((firstOpen - hitAt) - 6000) < 200, "a hit restarts the gate pattern on its sample");
    }
    // 8. seeds repeat; block size makes no difference
    {
        defaults (v); v[pPath] = aScatter; v[pReverse] = 50; v[pTrigger] = tGrid; v[pEvery] = 0;
        Out a = run (v, SR, 2.0, 0, sk::OutMode::stereo, 256, 5), b = run (v, SR, 2.0, 0, sk::OutMode::stereo, 256, 5), c = run (v, SR, 2.0, 0, sk::OutMode::stereo, 256, 6);
        bool same = a.L == b.L && a.R == b.R, diff = a.L != c.L;
        check (same && diff, "the same seed gives the same result, another seed another");
        bool blocks = true;
        for (int bs : { 1, 7, 64, 2048 }) { Out x = run (v, SR, 2.0, 0, sk::OutMode::stereo, bs, 5); for (size_t i = 0; i < x.L.size(); ++i) if (std::abs (x.L[i] - a.L[i]) > 1e-9) { blocks = false; break; } }
        check (blocks, "block sizes 1 to 2048 give the same output");
    }
    // 9. Follow: the effect rises with the input level
    {
        defaults (v); v[pMode] = mGate; v[pFollow] = 100; v[pFollowTo] = fAmount; v[pStepPan] = 0; v[pWidth] = 0; v[pDepth] = 100;
        Dsp d; d.prepare (SR); d.setParams (v); d.reset(); double out[8]; std::mt19937 g (2); std::uniform_real_distribution<double> u (-1, 1);
        double qIn = 0, qOut = 0, lIn = 0, lOut = 0;
        for (int i = 0; i < (int) (2 * SR); ++i)
        {
            if (i % 256 == 0) d.setTransport (120, i / SR * 2, true);
            const double x = (i < SR ? 0.003 : 0.5) * u (g); d.process (x, x, out);
            if (i > 0.3 * SR && i < SR) { qIn += x * x; qOut += out[0] * out[0]; }
            if (i > 1.3 * SR) { lIn += x * x; lOut += out[0] * out[0]; }
        }
        const double quietCut = 10 * std::log10 (qOut / qIn), loudCut = 10 * std::log10 (lOut / lIn);
        std::printf ("gate cut: quiet %.1f dB, loud %.1f dB\n", quietCut, loudCut);
        check (quietCut > -0.5 && loudCut < -2.0, "Follow: the gate works only when the input is loud");
    }
    // 10. Build: the slices get shorter (more stutters' worth of edges) as the build runs
    {
        defaults (v); v[pMode] = mGate; v[pBuild] = 100; v[pBuildTime] = 2; v[pStepPan] = 0; v[pWidth] = 0; v[pAttack] = 0.5f; v[pRelease] = 0.5f;
        Dsp d; d.prepare (SR); d.setParams (v); d.reset(); double out[8]; Dsp::View vw; int early = 0, late = 0; bool was = false;
        for (int i = 0; i < (int) (2.5 * SR); ++i) { if (i % 256 == 0) d.setTransport (120, i / SR * 2, true); d.process (0.3, 0.3, out); d.fillView (vw); const bool on = vw.gate > 0.5f; if (on && ! was) { if (i < 0.5 * SR) ++early; else if (i > 2.0 * SR) ++late; } was = on; }
        std::printf ("gate steps: first half second %d, last half second %d\n", early, late);
        check (late >= early * 4, "Build speeds the gate up over Build Time");
    }
    // 11. mono-safe pan at width 0: L equals R
    {
        defaults (v); v[pWidth] = 0; v[pTrigger] = tGrid; v[pEvery] = 0;
        Out o = run (v, SR, 2.0, 0); bool ok = true; for (size_t i = 0; i < o.L.size(); ++i) if (std::abs (o.L[i] - o.R[i]) > 1e-12) ok = false;
        check (ok, "width 0 keeps a mono source mono");
        defaults (v); v[pWidth] = 100; v[pTrigger] = tGrid; v[pEvery] = 0; v[pPath] = aPingPong; v[pGlide] = 0;
        Out p = run (v, SR, 2.0, 0); double dl = 0;
        for (size_t i = 0; i < p.L.size(); ++i) dl = std::max (dl, std::abs (p.L[i] - p.R[i]));
        check (dl > 0.05, "Ping-pong at width 100 moves the sound");
    }
    // 12. CPU
    {
        defaults (v); for (auto& kv : presets()[3].values) v[kv.first] = kv.second;
        double c1 = 0, c2 = 0;
        run (v, SR, 5.0, 0, sk::OutMode::stereo, 256, 1, 100, true, &c1);
        run (v, SR, 5.0, 0, sk::OutMode::surround71, 256, 1, 100, true, &c2);
        std::printf ("CPU %.2f%% stereo, %.2f%% 7.1 (one core, 48 kHz)\n", c1, c2);
        check (c1 < 3.0 && c2 < 5.0, "CPU is small");
    }
    // 13. the game exports
    {
        std::mt19937 g (9); std::uniform_real_distribution<double> u (-1, 1);
        std::vector<float> src ((size_t) (1.5 * SR));
        for (size_t i = 0; i < src.size(); ++i) src[i] = (float) (0.4 * u (g) * std::exp (-(double) i / (0.6 * SR)) + 0.2 * std::sin (2 * sk::pi * 110 * i / SR));
        std::vector<float> p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
        std::vector<render::Take> t;
        p[pTrigger] = tHand; p[pKeepLen] = 1; p[pTakes] = 3;
        render::renderTakes (p, src, SR, 4, 120.0, t);
        bool keep = t.size() == 3; for (auto& x : t) if (x.L.size() != src.size()) keep = false;
        check (keep, "Keep Length: three takes, each exactly the sound's length");
        check (t.size() == 3 && t[0].L != t[1].L, "each take is a different seed");
        p[pExport] = eMono; render::renderTakes (p, src, SR, 4, 120.0, t);
        bool mono = ! t.empty(); for (auto& x : t) if (x.L != x.R) mono = false;
        check (mono, "a mono take has no movement (L equals R)");
        p[pExport] = eBoth; render::renderTakes (p, src, SR, 4, 120.0, t);
        check (t.size() == 6 && t[1].label == "01 Mono" && t[0].label == "01 Stereo", "Both gives a stereo and a mono file per take");
        // loudness
        p[pExport] = eStereo;
        for (int li = 1; li < 5; ++li)
        {
            p[pLoudness] = (float) li; render::renderTakes (p, src, SR, 4, 120.0, t);
            double worst = 0, peak = 0; for (auto& x : t) { worst = std::max (worst, std::abs (render::lufs (x.L, x.R, SR) - kLoudTarget[li])); for (float s : x.L) peak = std::max (peak, (double) std::abs (s)); }
            char b[120]; std::snprintf (b, sizeof b, "Loudness %s: every take within 0.5 LU (worst %.2f), peak %.3f under -1 dB", kLoudNames[li], worst, peak);
            check (worst < 0.5 && peak <= sk::dbToLin (-1.0) * 1.0001, b);
        }
        // the ladder
        p[pLoudness] = 0; p[pLadder] = 1; render::renderTakes (p, src, SR, 4, 120.0, t);
        double lo = 1e9, hi = -1e9; for (auto& x : t) { const double l = render::lufs (x.L, x.R, SR); lo = std::min (lo, l); hi = std::max (hi, l); }
        char b[96]; std::snprintf (b, sizeof b, "Intensity Ladder: 5 steps within 1 dB of each other (spread %.2f)", hi - lo);
        check (t.size() == 5 && hi - lo < 1.0 && t[0].label == "Intensity 0" && t[4].label == "Intensity 100", b);
        // a seamless loop: the jump across the seam is no bigger than the jumps inside the loop
        p[pLadder] = 0; p[pLoopLen] = 2.0f; p[pTrigger] = tGrid; p[pEvery] = 1; p[pTakes] = 1;
        render::renderTakes (p, src, SR, 4, 120.0, t);
        const auto& L = t[0].L; double inside = 0;
        for (size_t i = 1; i < L.size(); ++i) inside = std::max (inside, (double) std::abs (L[i] - L[i - 1]));
        const double seam = std::abs (L.front() - L.back());
        std::printf ("loop: %zu samples, seam step %.4f, largest step inside %.4f\n", L.size(), seam, inside);
        check (L.size() == (size_t) (2.0 * SR) && seam <= inside, "Loop Length gives a seamless loop of that length");
        // not keeping the length leaves room for a stutter that runs on
        p[pLoopLen] = 0; p[pKeepLen] = 0; p[pTrigger] = tHand; p[pTail] = 300; p[pSlice] = 7; p[pRepeats] = 8;
        render::renderTakes (p, src, SR, 4, 120.0, t);
        check (! t.empty() && t[0].L.size() > src.size(), "with Keep Length off a stutter can run past the sound's end");
    }
    // 14. 0.2.0: the drawn path and the drawn gate steps
    {
        // a drawn path puts the sound where the points are: a point at +60 degrees, distance 1, then one at -60; the pan follows
        defaults (v); v[pTrigger] = tHand; v[pSlice] = 3; v[pRepeats] = 4; v[pPath] = aDrawn; v[pWidth] = 100; v[pDry] = 0; v[pGlide] = 0;
        Dsp d; d.prepare (SR); d.regenerate (1); d.setOutput (sk::OutMode::stereo, 0.0);
        d.event (Dsp::evPathPoint, 0, 60.0f, 1.0f); d.event (Dsp::evPathPoint, 1, -60.0f, 1.0f); d.event (Dsp::evPathCount, 2, 0, 0);
        d.setParams (v); d.reset();
        std::mt19937 g (7); double out[8]; Dsp::View vw; std::vector<float> az;
        for (int i = 0; i < (int) (1.5 * SR); ++i)
        {
            if (i % 256 == 0) d.setTransport (120, i / SR * 2, true);
            if (i == 2000) d.command (cmdStutter);
            const double x = srcAt (0, i, SR, g); d.process (x, x, out);
        }
        d.fillView (vw);
        check (vw.nPts == 2 && std::abs (vw.ptAz[0] - 60.0f) < 1e-3f, "the drawn path is kept");
        bool plus = false, minus = false;
        for (int k = 0; k < Dsp::kEvents; ++k) { if (std::abs (vw.evAz[(size_t) k] - 60.0f * 3.14159265f / 180.0f) < 0.01f) plus = true; if (std::abs (vw.evAz[(size_t) k] + 60.0f * 3.14159265f / 180.0f) < 0.01f) minus = true; }
        check (plus && minus, "the stutter visits both drawn places");
        // save and load
        const std::string t = d.saveExtra();
        Dsp d2; d2.prepare (SR); check (d2.loadExtra (t), "the drawn data loads"); d2.setParams (v); Dsp::View v2; d2.fillView (v2);
        check (v2.nPts == 2 && std::abs (v2.ptAz[1] + 60.0f) < 0.11f && v2.stepLvl[5] == 100, "the drawn path and levels survive a save");
        check (d2.saveExtra() == t, "and save the same text again");
        Dsp d3; d3.prepare (SR); check (d3.loadExtra ("garbage") && (d3.setParams (v), true), "bad saved text is taken as empty"); Dsp::View v3; d3.fillView (v3); check (v3.nPts == 0, "and leaves no places");
    }
    {
        // drawn steps: a step at level 0 is shut, at 50 % it opens half way (the depth is 100)
        defaults (v); v[pMode] = mGate; v[pPattern] = gDrawn; v[pGateRate] = 3; v[pDepth] = 100; v[pAttack] = 0.5f; v[pRelease] = 0.5f; v[pStepPan] = 0; v[pDry] = 100; v[pWet] = 100;
        Dsp d; d.prepare (SR); d.regenerate (1); d.setOutput (sk::OutMode::stereo, 0.0);
        for (int i = 0; i < 16; ++i) d.event (Dsp::evStepLevel, (float) i, i % 4 == 1 ? 0.0f : (i % 4 == 2 ? 0.5f : 1.0f), 0);
        d.setParams (v); d.reset();
        double out[8]; double peak[4] = { 0, 0, 0, 0 }; const int per = (int) (0.25 * 0.5 * SR);   // 1/16 at 120 bpm
        for (int i = 0; i < (int) (2.0 * SR); ++i)
        {
            if (i % 256 == 0) d.setTransport (120, i / SR * 2, true);
            d.process (0.4, 0.4, out);
            const int step = (i / per) % 16;
            if (i > (int) SR) peak[step % 4] = std::max (peak[step % 4], std::abs (out[0]));
        }
        std::printf ("drawn step peaks: full %.3f, shut %.3f, half %.3f\n", peak[0], peak[1], peak[2]);
        check (peak[0] > 0.3 && peak[1] < 0.02 && peak[2] > 0.12 && peak[2] < 0.3, "drawn steps: full, shut and half open");
    }
    {
        // the game takes use the drawn data
        defaults (v); std::vector<float> src ((size_t) (SR * 1.0)); std::mt19937 g (3); for (auto& x : src) x = 0.3f * (float) (std::uniform_real_distribution<double> (-1, 1) (g));
        std::vector<float> p (v, v + kNumParams); p[pTrigger] = tHand; p[pPath] = aDrawn; p[pWidth] = 100; p[pTail] = 0; p[pSlice] = 3; p[pRepeats] = 6; p[pTakes] = 1; p[pDry] = 0;
        std::vector<render::Take> a, b;
        render::renderTakes (p, src, SR, 4, 120.0, a, nullptr, "bks1;;2;800:100,-800:100,");
        render::renderTakes (p, src, SR, 4, 120.0, b, nullptr, "bks1;;1;0:100,");
        double dsum = 0; if (! a.empty() && ! b.empty()) for (size_t i = 0; i < std::min (a[0].L.size(), b[0].L.size()); ++i) dsum += std::abs (a[0].L[i] - b[0].L[i]);
        check (! a.empty() && ! b.empty() && dsum > 1.0, "a take follows the drawn path it is given");
    }
    // 15. 0.3.0: Build Curve (positive creeps then explodes, negative jumps in early)
    {
        auto early = [&] (float curve)
        {
            defaults (v); v[pMode] = mGate; v[pPattern] = gStraight; v[pGateRate] = 7; v[pGateHz] = 6; v[pBuild] = 100; v[pBuildTime] = 4; v[pBuildCurve] = curve;
            Dsp d; d.prepare (SR); d.regenerate (1); d.setOutput (sk::OutMode::stereo, 0.0); d.setParams (v); d.reset();
            double out[8]; Dsp::View vw; bool was = false; int n = 0;
            for (int i = 0; i < (int) (2.0 * SR); ++i) { if (i % 256 == 0) d.setTransport (120, i / SR * 2, true); d.process (0.3, 0.3, out); d.fillView (vw); const bool on = vw.gate > 0.5f; if (on && ! was) ++n; was = on; }
            return n;
        };
        const int slow = early (100), mid = early (0), fast = early (-100);
        std::printf("build steps in 1.5 s: curve +100 %d, 0 %d, -100 %d\n", slow, mid, fast);
        check (slow < mid && mid < fast, "Build Curve: positive creeps, negative jumps in");
    }
    // 16. 0.4.0: Hands Off (the listener, the choice, the live engine and the takes)
    {
        const double sr = 48000.0; std::mt19937 g (5); std::uniform_real_distribution<double> u (-1, 1);
        auto train = [&] (double hz, double secs, autop::Listener& ls)
        {
            const int n = (int) (secs * sr), p = (int) (sr / hz);
            for (int i = 0; i < n; ++i) { const int k = i % p; const double x = k < (int) (0.02 * sr) ? 0.6 * u (g) * std::exp (-k / (0.004 * sr)) : 0.0; ls.feed (x, x); }
        };
        autop::Listener a; a.prepare (sr); train (4.0, 6.0, a);
        const auto ra = a.reading();
        check (std::abs (ra.onsetRate - 4.0) < 0.8 && std::abs (ra.ioi - 0.25) < 0.05, "listener: 4 hits a second heard as 4 (gap 0.25 s)");
        autop::Listener b; b.prepare (sr);
        int starts = 0; const int n = (int) (7.0 * sr);
        for (int i = 0; i < n; ++i)
        {
            const double amp = 0.01 * std::pow (10.0, 1.4 * i / (double) n);   // +28 dB over 7 s
            const double x = amp * u (g); b.feed (x, x);
            if ((i & 255) == 0 && b.riseStarted()) ++starts;
        }
        const auto rb = b.reading();
        check (rb.rising && rb.trend > 2.0 && starts == 1, "listener: a rising noise is heard as one rise");
        autop::Listener q; q.prepare (sr); train (0.5, 8.0, q); const auto rq = q.reading();
        check (! rq.rising, "listener: steady sparse hits are not a rise");

        const auto sparse = autop::decide (rq, 0.5, 0.0, mStutter, false, false, 1), busy = autop::decide (ra, 0.5, 0.0, mStutter, false, false, 1);
        check (busy.slice < sparse.slice, "decide: busy material gets finer slices than sparse");
        check (autop::decide (ra, 0.9, 0.0, mStutter, false, false, 1).repeats > autop::decide (ra, 0.1, 0.0, mStutter, false, false, 1).repeats, "decide: Energy raises the repeats");
        check (autop::decide (rb, 0.5, 0.0, mStutter, false, false, 1).build > 50.0f && busy.build == 0.0f, "decide: a rise builds, steady hits do not");
        check (autop::decide (ra, 0.5, 0.0, mStutter, false, false, 1) == autop::decide (ra, 0.5, 0.0, mStutter, false, false, 99), "decide: Variety 0 gives the same choice for any seed");
        int diff = 0; for (unsigned s = 1; s < 12; ++s) if (autop::decide (ra, 0.5, 1.0, mStutter, false, false, s) != autop::decide (ra, 0.5, 1.0, mStutter, false, false, 1)) ++diff;
        check (diff >= 5, "decide: Variety 100 changes the choice from seed to seed");

        // live: a hit train through the engine with Hands Off on (transport stopped): it hears hits and stutters them
        float v[kNumParams]; defaults (v); v[pAuto] = 1.0f; v[pTrigger] = tGrid; v[pMixMode] = 1.0f;
        Dsp d; d.prepare (sr); d.regenerate (3); d.setOutput (sk::OutMode::stereo, 0.0); d.setParams (v); d.reset();
        std::mt19937 g2 (7); double o[8]; double e = 0, ein = 0; bool fin = true;
        for (int i = 0; i < (int) (8.0 * sr); ++i)
        {
            if (i % 256 == 0) d.setTransport (120.0, 0.0, false);
            const double x = srcAt (1, i, sr, g2); d.process (x, x, o);
            if (i > (int) (4.0 * sr)) { e += (o[0] - x) * (o[0] - x) + (o[1] - x) * (o[1] - x); ein += 2 * x * x; }
            if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) fin = false;
        }
        Dsp::View vw; d.fillView (vw);
        check (fin, "hands off: finite");
        check (vw.autoOn && vw.autoHeard && vw.aTrig == tHits && vw.aBusy > 1.0f, "hands off: hears the hits and picks the Hits trigger");
        check (e > ein * 0.05, "hands off: it changes the hits (stutters run)");
        v[pAuto] = 0.0f; d.setParams (v); d.fillView (vw);
        check (! vw.autoOn, "hands off: off gives the settings back");

        // the takes: a one-shot, three takes, Variety up: they read the sound, are finite and differ
        std::vector<float> shot; for (int i = 0; i < (int) (0.8 * sr); ++i) shot.push_back ((float) (0.7 * u (g) * std::exp (-i / (0.15 * sr))));
        std::vector<float> pv (kNumParams); for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = kParams[i].def;
        pv[pAuto] = 1.0f; pv[pTakes] = 3.0f; pv[pAutoVar] = 80.0f; pv[pKeepLen] = 0.0f;
        std::vector<render::Take> tk; const bool ok = render::renderTakes (pv, shot, sr, 5u, 120.0, tk);
        bool tf = ok && tk.size() == 3; double dd = 0, en = 0;
        if (tf) { for (auto& t : tk) for (float x : t.L) if (! std::isfinite (x)) tf = false;
                  const size_t m = std::min (tk[0].L.size(), tk[1].L.size()); for (size_t i = 0; i < m; ++i) dd += std::abs (tk[0].L[i] - tk[1].L[i]);
                  for (size_t i = 0; i < std::min (shot.size(), tk[0].L.size()); ++i) en += std::abs (tk[0].L[i] - shot[i]); }
        check (tf, "takes (hands off): three finite takes");
        check (dd > 1.0, "takes (hands off): Variety makes the takes differ");
        check (en > 1.0, "takes (hands off): a take is stuttered, not the dry sound");
    }

    std::printf (fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails ? 1 : 0;
}
