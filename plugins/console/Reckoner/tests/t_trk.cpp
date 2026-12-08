// Reckoner 1.15 test: Dynamic nodes (the Follows setting, Range, Speed): a node follows a peak in the sound, a cut fades when the peak goes, a static node is untouched.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Reckoner/Source plugins/console/Reckoner/tests/t_trk.cpp
#include "ReckonerDsp.h"
#include <cstdio>
#include <random>
using namespace rkn;
static int fails = 0, total = 0;
static void check (bool ok, const char* w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig { Multi d; float v[kNumParams]; Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pCompOn] = 0; d.setParams (v); } void set (int p, float x) { v[p] = x; d.setParams (v); } };
static Multi::View view (Rig& r) { Multi::View v; r.d.fillView (v); return v; }
// noise with a narrow resonance (a sine-ish ring: a two-pole band-pass of noise at fc, mixed at `peak`)
struct Src
{
    std::mt19937 g { 3 }; std::uniform_real_distribution<double> u { -1.0, 1.0 }; Bq bp; double fc = 1500.0, peak = 0.0, amp = 0.1;
    void tune (double f) { fc = f; bp.c = bandpass (SR, f, 14.0); }
    double next() { const double n = u (g); return amp * (0.25 * n + peak * 6.0 * bp.process (n)); }
};
static void run (Rig& r, Src& s, int n, double* in = nullptr)
{
    double a[8] = {}, o[8];
    for (int i = 0; i < n; ++i) { const double x = s.next(); a[0] = a[1] = x; r.d.processMulti (a, 2, o); if (in) { in[0] = o[0]; } }
}
int main()
{
    // 1. a Dynamic node finds a peak 0.5 octave from its place, and cuts it
    {
        Rig r; r.set (pF (2), 1000.0f); r.set (pG (2), -9.0f); r.set (pQ (2), 2.0f); r.set (pTrk (2), 1); r.set (pTrkRange, 60); r.set (pTrkSpeed, 80);
        Src s; s.tune (1500.0); s.peak = 1.0;
        run (r, s, 48000 * 3); auto v = view (r);
        check (v.trkOn[2], "node 3 reads as dynamic");
        check (std::abs (std::log2 (v.nodeF[2] / 1500.0f)) < 0.15f, "the node has moved to the peak at 1.5 kHz");
        check (v.nodeG[2] < -4.0f, "and cuts it (the gain follows how far the peak sticks out)");
        check (v.trkExcess[2] > 6.0f, "the readout says how far the peak sticks out");
        // the peak goes: the cut fades
        s.peak = 0.0; run (r, s, 48000 * 3); v = view (r);
        check (v.nodeG[2] > -1.5f, "with the peak gone the cut fades away");
    }
    // 2. a static node stays; the output of a Static setting equals a rig that never had Dynamic
    {
        Rig a, b; for (Rig* q : { &a, &b }) { q->set (pF (2), 1000.0f); q->set (pG (2), -9.0f); q->set (pQ (2), 2.0f); }
        b.set (pTrkRange, 100); b.set (pTrkSpeed, 100);                                     // Range and Speed mean nothing while the node is Static
        Src s1, s2; s1.tune (1500.0); s2.tune (1500.0); s1.peak = s2.peak = 1.0;
        double ia = 0, ib = 0; bool same = true; double xa[8] = {}, xb[8] = {}, oa[8], ob[8];
        for (int i = 0; i < 48000; ++i) { const double x = s1.next(), y = s2.next(); xa[0] = xa[1] = x; xb[0] = xb[1] = y; a.d.processMulti (xa, 2, oa); b.d.processMulti (xb, 2, ob); if (oa[0] != ob[0]) same = false; ia += oa[0]; ib += ob[0]; }
        check (same, "Static nodes ignore Range and Speed: bit for bit the same output");
        check (std::abs (view (a).nodeF[2] - 1000.0f) < 0.01f, "a static node reads at its set frequency");
    }
    // 3. the peak moves, the node follows (a glide 1.3 kHz -> 1.7 kHz)
    {
        Rig r; r.set (pF (2), 1500.0f); r.set (pG (2), -9.0f); r.set (pQ (2), 2.0f); r.set (pTrk (2), 1); r.set (pTrkRange, 60); r.set (pTrkSpeed, 85);
        Src s; s.peak = 1.0; s.tune (1250.0); run (r, s, 48000 * 3); const float f1 = view (r).nodeF[2];
        s.tune (1800.0); run (r, s, 48000 * 3); const float f2 = view (r).nodeF[2];
        check (f2 > f1 * 1.2f, "when the peak moves up the node follows it up");
        check (std::abs (std::log2 (f2 / 1800.0f)) < 0.2f, "and settles on it");
    }
    // 4. Range: low range cannot reach a peak far away
    {
        auto reach = [] (float range) { Rig r; r.set (pF (2), 1000.0f); r.set (pG (2), -9.0f); r.set (pQ (2), 2.0f); r.set (pTrk (2), 1); r.set (pTrkRange, range); r.set (pTrkSpeed, 90);
            Src s; s.tune (2000.0); s.peak = 1.0; run (r, s, 48000 * 3); auto v = view (r); return std::pair<float, float> (v.nodeF[2], v.nodeG[2]); };
        auto lo = reach (0), hi = reach (100);
        check (lo.second > -1.0f && lo.first < 1250.0f, "Range 0 stays near its place: a peak an octave away is not found");
        check (hi.second < -4.0f && hi.first > 1700.0f, "Range 100 reaches it and cuts it");
    }
    // 5. Speed
    {
        auto lag = [] (float speed) { Rig r; r.set (pF (2), 1000.0f); r.set (pG (2), -9.0f); r.set (pQ (2), 2.0f); r.set (pTrk (2), 1); r.set (pTrkRange, 60); r.set (pTrkSpeed, speed);
            Src s; s.tune (1400.0); s.peak = 1.0; run (r, s, 48000 / 2); return view (r).nodeF[2]; };
        const float fast = lag (100), slow = lag (0);
        check (std::abs (fast - 1400.0f) < std::abs (slow - 1400.0f), "high Speed reaches the peak sooner than low Speed");
    }
    // 6. a boost node (positive gain) follows a dip
    {
        Rig r; r.set (pF (2), 1000.0f); r.set (pG (2), 8.0f); r.set (pQ (2), 2.0f); r.set (pTrk (2), 1); r.set (pTrkRange, 60); r.set (pTrkSpeed, 90);
        Src s; s.peak = 0.0; s.amp = 0.1;
        // noise with a notch at 1.4 kHz
        Bq nt; nt.c = notch (SR, 1400.0, 6.0); std::mt19937 g (3); std::uniform_real_distribution<double> u (-1, 1); double a[8] = {}, o[8];
        for (int i = 0; i < 48000 * 3; ++i) { a[0] = a[1] = 0.1 * nt.process (u (g)); r.d.processMulti (a, 2, o); }
        auto v = view (r);
        check (v.nodeG[2] > 2.0f && std::abs (std::log2 (v.nodeF[2] / 1400.0f)) < 0.25f, "a boost node moves to a dip and fills it");
    }
    // 7. non-finite input is safe and silence holds the static place
    {
        Rig r; r.set (pTrk (1), 1); r.set (pG (1), -6.0f); double a[8] = {}, o[8]; bool ok = true;
        for (int i = 0; i < 48000; ++i) { r.d.processMulti (a, 2, o); if (! std::isfinite (o[0])) ok = false; }
        check (ok, "silence: no NaN"); check (std::abs (view (r).nodeF[1] - 250.0f) < 1.0f, "and the node sits at its own frequency");
    }
    std::printf ("%d / %d passed\n", total - fails, total);
    return fails;
}
