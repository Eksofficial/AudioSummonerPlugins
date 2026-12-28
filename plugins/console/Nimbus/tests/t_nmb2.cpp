// Nimbus page-2 test (the room, modulation, rhythm, follow, chord, reverb placement).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Nimbus/Source plugins/console/Nimbus/tests/t_nmb2.cpp
#include "NimbusDsp.h"
#include <cstdio>
#include <functional>
#include <random>
using namespace nmb;
static int fails = 0, total = 0;
static void check (bool ok, const char* w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig { Dsp d; float v[kNumParams]; Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); } void set (int p, float x) { v[p] = x; d.setParams (v); } };
struct Out { std::vector<std::vector<double>> ch; };
static Out run (Rig& r, int slots, int n, int toneEnd = -1, double f = 800.0, double amp = 0.3, bool noise = false, double bpm = 120.0, bool play = false, double ppq0 = 0.0, std::function<double (int)> ampAt = nullptr)
{
    std::mt19937 rng (5); std::uniform_real_distribution<double> u (-amp, amp);
    Out o; o.ch.assign (8, std::vector<double> ((size_t) n)); double in[8] = {}, out[8]; double ppq = ppq0;
    for (int i = 0; i < n; ++i)
    {
        if ((i & 511) == 0) { r.d.setTransport (bpm, ppq, play); }
        double x = (toneEnd < 0 || i < toneEnd) ? (noise ? u (rng) : amp * std::sin (6.283185307179586 * f * i / SR)) : 0.0;
        if (ampAt) x *= ampAt (i);
        for (int k = 0; k < 8; ++k) in[k] = x;
        r.d.processMulti (in, slots, out);
        for (int k = 0; k < 8; ++k) o.ch[(size_t) k][(size_t) i] = out[k];
        ppq += bpm / 60.0 / SR;
    }
    return o;
}
static double rms (const std::vector<double>& x, size_t a = 0) { double e = 0; for (size_t i = a; i < x.size(); ++i) e += x[i] * x[i]; return std::sqrt (e / std::max<size_t> (1, x.size() - a)); }
static double goertzel (const std::vector<double>& x, size_t a, size_t b, double f) { double s1 = 0, s2 = 0; const double w = 2.0 * std::cos (6.283185307179586 * f / SR); for (size_t i = a; i < b; ++i) { const double s0 = x[i] + w * s1 - s2; s2 = s1; s1 = s0; } return std::sqrt (std::max (0.0, s1 * s1 + s2 * s2 - w * s1 * s2)) * 2.0 / (double) (b - a); }
static void cloud (Rig& r) { r.set (pMix, 100); r.set (pReverb, 0); r.set (pDensity, 90); r.set (pTexture, 0); r.set (pSize, 40); r.set (pScatter, 0); r.set (pPosition, 20); }

int main()
{
    // 1. the room: still and unspread, the cloud is in front; with Spread 100 it reaches the rear; Rear level turns the rear down
    {
        Rig r; cloud (r); r.set (pSpread, 0); r.set (pMotion, 0);
        auto o = run (r, 8, 60000);
        const double front = rms (o.ch[0], 20000) + rms (o.ch[1], 20000) + rms (o.ch[2], 20000), rear = rms (o.ch[4], 20000) + rms (o.ch[5], 20000) + rms (o.ch[6], 20000) + rms (o.ch[7], 20000);
        check (front > 5.0 * rear, "a still cloud with no Spread sits in front of a 7.1 room");
        Rig r2; cloud (r2); r2.set (pSpread, 100); r2.set (pMotion, 0);
        auto o2 = run (r2, 8, 60000);
        const double rear2 = rms (o2.ch[4], 20000) + rms (o2.ch[5], 20000) + rms (o2.ch[6], 20000) + rms (o2.ch[7], 20000);
        check (rear2 > 0.3 * (rms (o2.ch[0], 20000) + rms (o2.ch[1], 20000)), "Spread 100 puts grains in the rear speakers too");
        Rig r3; cloud (r3); r3.set (pSpread, 100); r3.set (pMotion, 0); r3.set (pRearLvl, -24);
        auto o3 = run (r3, 8, 60000);
        const double rear3 = rms (o3.ch[4], 20000) + rms (o3.ch[5], 20000) + rms (o3.ch[6], 20000) + rms (o3.ch[7], 20000);
        check (rear3 < 0.2 * rear2, "Rear Level -24 dB turns the rear speakers down");
        check (rms (o2.ch[3], 20000) < 1.0e-6, "nothing goes to the LFE");
    }
    // 2. Orbit: the energy moves from the front to the rear and back over a turn
    {
        Rig r; cloud (r); r.set (pSpread, 0); r.set (pMotion, 1); r.set (pMotionRate, 30);   // about 0.3 turns a second
        auto o = run (r, 8, 192000);
        double fr[4], rr[4];
        for (int q = 0; q < 4; ++q) { const size_t a = 12000 + (size_t) q * 45000, b = a + 40000; double f = 0, e = 0; for (size_t i = a; i < b; ++i) { f += o.ch[0][i] * o.ch[0][i] + o.ch[1][i] * o.ch[1][i] + o.ch[2][i] * o.ch[2][i]; e += o.ch[4][i] * o.ch[4][i] + o.ch[5][i] * o.ch[5][i] + o.ch[6][i] * o.ch[6][i] + o.ch[7][i] * o.ch[7][i]; } fr[q] = f; rr[q] = e; }
        double minRatio = 1e9, maxRatio = 0; for (int q = 0; q < 4; ++q) { const double ra = rr[q] / std::max (1e-12, fr[q]); minRatio = std::min (minRatio, ra); maxRatio = std::max (maxRatio, ra); }
        check (maxRatio > 4.0 * minRatio, "Orbit swings the cloud between the front and the rear");
    }
    // 3. on a stereo track the layout is the old one (L R only) and a mono track gets a single channel
    {
        Rig r; cloud (r);
        auto o = run (r, 2, 40000);
        bool silentRest = true; for (int k = 2; k < 8; ++k) if (rms (o.ch[(size_t) k]) > 1e-9) silentRest = false;
        check (rms (o.ch[0], 10000) > 0.05 && rms (o.ch[1], 10000) > 0.05 && silentRest, "a stereo track gets the cloud on L and R only");
        Rig m; cloud (m); auto om = run (m, 1, 40000);
        check (rms (om.ch[0], 10000) > 0.05, "a mono track gets the cloud too");
    }
    // 4. rhythm: a pattern of 4 pulses in 16 steps on 1/16 notes gives 4 grains a bar, and the count follows Pulses
    {
        auto count = [] (int pulses, int steps, int rate, double skip) {
            Rig r; cloud (r); r.set (pRhMode, 1); r.set (pRhLen, 0); r.set (pRhSteps, (float) steps); r.set (pRhPulses, (float) pulses); r.set (pRhRate, (float) rate); r.set (pRhSkip, (float) skip); r.set (pSize, 10);
            run (r, 2, 40000, -1, 800.0, 0.3, false, 120.0, true, 0.0);          // record some sound first (the transport runs)
            const int s0 = r.d.grainsSpawned(); run (r, 2, 192000, -1, 800.0, 0.3, false, 120.0, true, 4.0);            // two bars at 120 bpm (4 s)
            return r.d.grainsSpawned() - s0; };
        const int a = count (4, 16, 0, 0), b = count (8, 16, 0, 0);
        check (a >= 7 && a <= 9, "4 pulses in 16 sixteenths: about 4 grains a bar (8 in two bars)");
        check (b >= 15 && b <= 17, "8 pulses: twice as many");
        check (count (16, 16, 0, 80) < 0.6 * count (16, 16, 0, 0), "Skip 80 % drops most of the steps");
        Rig r; cloud (r); r.set (pRhMode, 1); r.set (pRhLen, 0); r.set (pRhPulses, 8); const int s0 = r.d.grainsSpawned(); run (r, 2, 192000, -1, 800.0, 0.3, false, 120.0, false);
        check (r.d.grainsSpawned() - s0 >= 15 && r.d.grainsSpawned() - s0 <= 17, "Sync runs on by itself while the song is stopped (1.26.0)");
        Rig f; cloud (f); f.set (pRhMode, 2); f.set (pRhLen, 0); f.set (pRhPulses, 8); run (f, 2, 20000, -1, 800.0, 0.3, false, 120.0, false); const int f0 = f.d.grainsSpawned(); run (f, 2, 192000, -1, 800.0, 0.3, false, 120.0, false);
        check (f.d.grainsSpawned() - f0 >= 14, "Free plays at the song's tempo even when stopped");
    }
    // 5. follow: a louder input gives more grains when Follow drives Density
    {
        auto grains = [] (double gain) { Rig r; cloud (r); r.set (pDensity, 10); r.set (pFolAmt, 100); r.set (pFolTgt, 0); r.set (pSize, 10);
            run (r, 2, 30000, -1, 800.0, 0.3, false, 120, false, 0, [gain] (int) { return gain; }); const int s0 = r.d.grainsSpawned(); run (r, 2, 96000, -1, 800.0, 0.3, false, 120, false, 0, [gain] (int) { return gain; }); return r.d.grainsSpawned() - s0; };
        check (grains (1.0) > 1.8 * grains (0.02), "the follower raises Density with the input level");
    }
    // 6. transient trigger: On a Hit fires grains at each burst; Gate keeps the cloud quiet while the input is below the threshold
    {
        Rig r; cloud (r); r.set (pDensity, 0); r.set (pTrig, 1); r.set (pFolThr, -20); r.set (pSize, 10);
        run (r, 2, 20000, 20000);
        const int s0 = r.d.grainsSpawned();
        run (r, 2, 48000, -1, 800.0, 0.3, false, 120, false, 0, [] (int i) { return (i % 24000) < 4000 ? 1.0 : 0.0; });        // two bursts
        check (r.d.grainsSpawned() - s0 >= 6, "On a Hit fires a burst of grains for each hit");
        Rig g; cloud (g); g.set (pDensity, 90); g.set (pTrig, 2); g.set (pFolThr, -20); g.set (pSize, 10);
        run (g, 2, 30000, -1, 800.0, 0.3);
        const int g0 = g.d.grainsSpawned(); run (g, 2, 24000, 0); const int g1 = g.d.grainsSpawned(); run (g, 2, 48000, 0);         // silence: the gate shuts after a moment
        (void) g0; check (g.d.grainsSpawned() - g1 < 3, "Gate plays no new grains while the input is below the threshold");
    }
    // 7. LFO on Density: the number of grains changes over the cycle
    {
        Rig r; cloud (r); r.set (pDensity, 50); r.set (pSize, 10); r.set (pL1Tgt, 3); r.set (pL1Depth, 100); r.set (pL1Rate, 1.0); r.set (pL1Shape, 0);
        run (r, 2, 24000, -1, 800.0, 0.3); int cnt[4]; for (int q = 0; q < 4; ++q) { const int s0 = r.d.grainsSpawned(); run (r, 2, 12000, -1, 800.0, 0.3); cnt[q] = r.d.grainsSpawned() - s0; }
        const int mx = std::max (std::max (cnt[0], cnt[1]), std::max (cnt[2], cnt[3])), mn = std::min (std::min (cnt[0], cnt[1]), std::min (cnt[2], cnt[3]));
        check (mx > 2 * std::max (1, mn), "an LFO on Density makes the grain rate swing");
        Rig p; cloud (p); p.set (pL1Tgt, 2); p.set (pL1Depth, 100); p.set (pL1Rate, 4.0); p.set (pL1Shape, 3); p.set (pSize, 55); p.set (pDensity, 80);
        auto o = run (p, 2, 96000, -1, 500.0, 0.3);
        check (goertzel (o.ch[0], 20000, 96000, 250.0) > 0.01 && goertzel (o.ch[0], 20000, 96000, 1000.0) > 0.01, "a square LFO on Pitch (+-12 st) plays the tone at two pitches");
    }
    // 8. chord: Fifths over a C: the cloud plays 800 Hz and its fifth (1198 Hz) and not a second above
    {
        Rig r; cloud (r); r.set (pChord, 3); r.set (pRoot, 0); r.set (pSize, 60); r.set (pDensity, 90);
        auto o = run (r, 2, 96000, -1, 261.6255653, 0.3);
        const double g1 = goertzel (o.ch[0], 24000, 96000, 261.63), g5 = goertzel (o.ch[0], 24000, 96000, 196.0), g2 = goertzel (o.ch[0], 24000, 96000, 293.66);
        check (g1 > 0.02 && g5 > 0.008 && g2 < 0.25 * g5, "Chord Fifths over C plays C and the G below it (and no D)");
        Rig m; cloud (m); m.set (pChord, 1); m.set (pRoot, 7); m.set (pSize, 60); m.set (pDensity, 90);           // a G major chord over a C input: the notes are G B D
        auto om = run (m, 2, 96000, -1, 261.6255653, 0.3);
        check (goertzel (om.ch[0], 24000, 96000, 196.0) > 0.004 && goertzel (om.ch[0], 24000, 96000, 246.9) > 0.004 && goertzel (om.ch[0], 24000, 96000, 293.66) > 0.004, "G major over a C: G, B and D sound");
    }
    // 9. reverb placement: Front keeps it in front, Rear moves it behind; Width 0 is mono; Duck lowers it while the sound plays
    {
        auto place = [] (int pl) { Rig r; r.set (pDensity, 0); r.set (pMix, 100); r.set (pReverb, 100); r.set (pRvPlace, (float) pl); r.set (pRevTime, 4); r.set (pRvRear, 0); r.set (pSpread, 0);
            auto o = run (r, 8, 120000, 6000, 700.0, 0.4, true); return std::pair<double, double> (rms (o.ch[0], 30000) + rms (o.ch[1], 30000), rms (o.ch[4], 30000) + rms (o.ch[5], 30000)); };
        auto fr = place (0), rr = place (2);
        check (fr.first > 3.0 * fr.second && rr.second > 3.0 * rr.first, "reverb placed Front stays in front; Rear puts it behind");
        Rig w; w.set (pDensity, 0); w.set (pMix, 100); w.set (pReverb, 100); w.set (pRvWidth, 0); w.set (pRevTime, 3);
        auto o = run (w, 2, 80000, 6000, 700.0, 0.4, true);
        double dmax = 0; for (size_t i = 20000; i < 80000; ++i) dmax = std::max (dmax, std::abs (o.ch[0][i] - o.ch[1][i])); check (dmax < 0.05 * (1e-9 + rms (o.ch[0], 20000)) * 20 + 1e-4, "Reverb Width 0 makes the reverb mono");
        auto lvl = [] (float duck) { Rig r; r.set (pDensity, 90); r.set (pMix, 100); r.set (pReverb, 100); r.set (pRvDuck, duck); r.set (pRevTime, 3); auto o = run (r, 2, 96000, -1, 600.0, 0.4, true); return rms (o.ch[0], 30000); };
        check (lvl (100) < 0.8 * lvl (0), "Reverb Duck lowers the reverb while the sound plays");
    }
    // 10. everything on at once stays finite and under the ceiling on 1, 2, 6 and 8 channels
    {
        bool fin = true, under = true;
        for (int slots : { 1, 2, 6, 8 }) for (int mode = 0; mode < 4; ++mode)
        {
            Rig r; cloud (r); r.set (pMode, (float) mode); r.set (pMotion, 1); r.set (pMotionRate, 100); r.set (pL1Depth, 100); r.set (pL2Depth, 100); r.set (pWkDepth, 100); r.set (pRhMode, 2); r.set (pRhPulses, 12); r.set (pRhSwing, 80);
            r.set (pFolAmt, 100); r.set (pTrig, 1); r.set (pChord, 5); r.set (pChordSpread, 100); r.set (pFollowPitch, 100); r.set (pFeedback, 100); r.set (pReverb, 100); r.set (pRevTime, 20); r.set (pSpread, 100); r.set (pJitter, 100);
            auto o = run (r, slots, 60000, -1, 330.0, 0.6, false, 140, true);
            for (auto& c : o.ch) for (double x : c) { if (! std::isfinite (x)) fin = false; if (std::abs (x) > 1.2) under = false; }
        }
        check (fin, "finite with every page-2 feature on, in every mode, on every layout");
        check (under, "and under the ceiling");
    }
    std::printf ("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
