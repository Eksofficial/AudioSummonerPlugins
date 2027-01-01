// Chisel page-2 test: the pairs of a surround track (on, trim, link, mode), the detector (peak / RMS, tilt, listen), Carve's attack, release, range and extra
// channels, the analyzer speed and the dynamic nodes' smoothing.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Chisel/Source plugins/console/Chisel/tests/t_rkn2.cpp
#include "ChiselDsp.h"
#include <cstdio>
#include <functional>
#include <random>
using namespace rkn;
static int fails = 0, total = 0;
static void check (bool ok, const char* w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig { Multi d; float v[kNumParams]; Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pCompOn] = 1; v[pCeiling] = -1; d.setParams (v); } void set (int p, float x) { v[p] = x; d.setParams (v); } };
// every channel gets noise of its own amplitude (amps[k]) or a sine
static std::vector<std::vector<double>> run (Rig& r, int slots, int n, std::vector<double> amps, bool sine = false, double f = 200.0, std::function<double (int)> g = nullptr)
{
    std::mt19937 rng (3); std::uniform_real_distribution<double> u (-1.0, 1.0); std::vector<std::vector<double>> o (8, std::vector<double> ((size_t) n)); double in[8] = {}, out[8];
    for (int i = 0; i < n; ++i)
    {
        const double base = sine ? std::sin (6.283185307179586 * f * i / SR) : u (rng);
        for (int k = 0; k < 8; ++k) in[k] = base * (k < (int) amps.size() ? amps[(size_t) k] : amps.back()) * (g ? g (i) : 1.0);
        r.d.processMulti (in, slots, out); for (int k = 0; k < 8; ++k) o[(size_t) k][(size_t) i] = out[k];
    }
    return o;
}
static double rms (const std::vector<double>& x, size_t a = 0) { double e = 0; for (size_t i = a; i < x.size(); ++i) e += x[i] * x[i]; return std::sqrt (e / std::max<size_t> (1, x.size() - a)); }
static double gz (const std::vector<double>& x, size_t a, size_t b, double f) { double s1 = 0, s2 = 0; const double w = 2.0 * std::cos (6.283185307179586 * f / SR); for (size_t i = a; i < b; ++i) { const double s0 = x[i] + w * s1 - s2; s2 = s1; s1 = s0; } return std::sqrt (std::max (0.0, s1 * s1 + s2 * s2 - w * s1 * s2)) * 2.0 / (double) (b - a); }
static Multi::View view (Rig& r) { Multi::View v; r.d.fillView (v); return v; }

int main()
{
    // 1. every pair of a 7.1 track is processed by its own engine: a bell on all pairs, one pair switched off, one trimmed
    {
        Rig r; r.set (pCompOn, 0); r.set (pChTrim0 + 3, -12); r.set (pChOn0 + 4, 0); r.set (pG (2), 12); r.set (pF (2), 1000); r.set (pQ (2), 1.0f);
        auto o = run (r, 8, 48000, { 0.1 }, true, 1000.0);
        const double l = rms (o[0], 10000), c = rms (o[2], 10000), ls = rms (o[4], 10000), lsr = rms (o[6], 10000);
        check (l > 0.25 && std::abs (l - c) < 0.03 * l && std::abs (l - rms (o[1], 10000)) < 0.03 * l, "L R and C each get the bell (+12 dB at 1 kHz)");
        check (std::abs (ls / l - std::pow (10.0, -12.0 / 20.0)) < 0.03, "Pair 4 (Ls Rs) trimmed -12 dB");
        check (std::abs (lsr - 0.1 * 0.7071) < 0.01, "Pair 5 (Lsr Rsr) switched off passes the sound untouched");
    }
    // 2. Link: a loud pair turns the quiet linked pairs down too
    {
        auto grQuiet = [] (bool linked) { Rig r; r.set (pCompThresh, -30); r.set (pRatio, 8); r.set (pAttack, 1); r.set (pChLink0 + 3, linked ? 1.0f : 0.0f); r.set (pChLink0, 1);
            auto o = run (r, 8, 48000, { 0.9, 0.9, 0.9, 0.9, 0.001, 0.001, 0.001, 0.001 }); auto v = view (r); (void) o; return v.pairGr[3]; };
        const double gl = grQuiet (true), gu = grQuiet (false);
        check (gl > 6.0 && gu < 1.0, "Link: the quiet pair is turned down with the loud one; unlinked it is not");
    }
    // 3. per-pair Mode: Mid only leaves the side alone
    {
        Rig r; r.set (pCompOn, 0); r.set (pG (2), 12); r.set (pF (2), 1000); r.set (pQ (2), 1.0f); r.set (pChMode0 + 3, 3);          // pair 4: Side only
        std::mt19937 rng (2); std::uniform_real_distribution<double> u (-1, 1); double in[8], out[8]; double eM = 0, eS = 0, eMo = 0, eSo = 0;
        for (int i = 0; i < 48000; ++i) { const double m = 0.2 * std::sin (6.283185307179586 * 1000.0 * i / SR), s = 0.2 * std::sin (6.283185307179586 * 1000.0 * i / SR + 1.0); for (int k = 0; k < 8; ++k) in[k] = (k & 1) ? m - s : m + s; r.d.processMulti (in, 8, out);
            if (i > 12000) { eMo += std::pow (0.5 * (out[4] + out[5]), 2); eSo += std::pow (0.5 * (out[4] - out[5]), 2); eM += std::pow (0.5 * (in[4] + in[5]), 2); eS += std::pow (0.5 * (in[4] - in[5]), 2); } }
        check (std::abs (std::sqrt (eMo / eM) - 1.0) < 0.1 && std::sqrt (eSo / eS) > 2.5, "Mode Side on a pair lifts only its side (+12 dB at 1 kHz), the mid stays");
    }
    // 4. the detector: RMS ignores a short click that Peak turns down; Tilt keeps a bass tone from pumping the compressor; Listen plays the detector
    {
        auto gr = [] (int det) { Rig r; r.set (pCompThresh, -12); r.set (pRatio, 10); r.set (pAttack, 0.1f); r.set (pRelease, 50); r.set (pDetMode, (float) det); r.set (pScHP, 20);
            double in[8] = {}, out[8]; float peak = 0; for (int i = 0; i < 24000; ++i) { in[0] = in[1] = (i % 12000) < 12 ? 0.5 : 0.0; r.d.processMulti (in, 2, out); Multi::View v; if (i % 100 == 0) { r.d.fillView (v); peak = std::max (peak, v.gr); } } return (double) peak; };
        check (gr (0) > 3.0 * gr (1) + 1.0, "a short click is turned down by the Peak detector and mostly ignored by RMS");
        auto bass = [] (float tilt) { Rig r; r.set (pCompThresh, -30); r.set (pRatio, 10); r.set (pDetMode, 0); r.set (pScHP, 20); r.set (pTilt, tilt); run (r, 2, 48000, { 0.3 }, true, 80.0); return view (r).gr; };
        check (bass (6) < 0.85 * bass (0) && bass (-6) > bass (0), "Tilt +6 dB: a bass tone makes the compressor work much less");
        Rig l; l.set (pScHP, 500); l.set (pListen, 1); auto o = run (l, 2, 48000, { 0.3 }, true, 100.0);
        check (rms (o[0], 12000) < 0.03, "Listen plays the detector: a 100 Hz tone through a 500 Hz high-pass is almost gone");
    }
    // 5. Carve: Send on one instance, Receive on another: the receiver ducks the sender's band; range, attack, release, an extra channel and depth
    {
        auto duck = [] (std::function<void (Rig&)> setup, int band) {
            Rig tx, rx; tx.set (pCarveMode, 1); tx.set (pCarveSlot, 5); rx.set (pCarveMode, 2); rx.set (pCarveSlot, 5); rx.set (pCarveDepth, 100); rx.set (pCvAtk, 5); setup (rx);
            std::mt19937 g (1); std::uniform_real_distribution<double> u (-0.5, 0.5); double in[8] = {}, out[8];
            for (int i = 0; i < 96000; ++i) { in[0] = in[1] = u (g); tx.d.processMulti (in, 2, out); const double q = 0.001 * u (g); in[0] = in[1] = q; rx.d.processMulti (in, 2, out); }
            return view (rx).carveCut[(size_t) band]; };
        const double full = duck ([] (Rig&) {}, 1);
        check (full > 3.0, "Carve: a receiver ducks the bands a sender is using");
        check (duck ([] (Rig& r) { r.set (pCvRange, 3); }, 1) < 0.01 && duck ([] (Rig& r) { r.set (pCvRange, 3); }, 7) > 3.0, "Range High: only the high bands are ducked");
        check (duck ([] (Rig& r) { r.set (pCarveDepth, 20); }, 1) < 0.5 * full, "Depth 20 ducks far less");
        check (duck ([] (Rig& r) { r.set (pCarveSlot, 2); r.set (pCv2Slot, 6); r.set (pCv2Depth, 100); }, 1) > 3.0, "a second channel (E) can be made room for as well");
    }
    // 6. the analyzer speed and the dynamic nodes' smoothing
    {
        auto decay = [] (int sp) { Rig r; r.set (pAnSpeed, (float) sp); run (r, 2, 48000, { 0.5 }, true, 1000.0); run (r, 2, 4800, { 0.0 }, true, 1000.0); auto v = view (r); double m = -200; for (float x : v.inBands) m = std::max (m, (double) x); return m; };
        check (decay (0) > decay (2) + 6.0, "a Slow analyzer is still showing the sound 0.1 s after it stops; a Fast one has dropped");
        auto off = [] (float atk) { Rig r; r.set (pD (2), -100); r.set (pF (2), 1000); r.set (pDT (2), -60); r.set (pDynAtk, atk); run (r, 2, 2400, { 0.5 }, true, 1000.0); return std::abs (view (r).nodeOffset[2]); };
        check (off (1) > 1.5 * off (100), "a short Dynamic Attack moves the node sooner than a long one");
    }
    // 7. everything at once: finite and under the ceiling on 1, 2, 6 and 8 channels
    {
        bool fin = true, under = true;
        for (int slots : { 1, 2, 6, 8 })
        {
            Rig r; r.set (pDetMode, 1); r.set (pTilt, 6); r.set (pCvRange, 2); r.set (pCarveMode, 2); r.set (pCv2Slot, 3); r.set (pCv3Slot, 4); r.set (pChMode0 + 1, 2); r.set (pChMode0, 3); r.set (pChOn0 + 2, 0); r.set (pChTrim0 + 4, 12); r.set (pCompThresh, -40); r.set (pRatio, 20); r.set (pDynAtk, 1); r.set (pD (2), 100);
            auto o = run (r, slots, 60000, { 0.9 });
            for (auto& c : o) for (double x : c) { if (! std::isfinite (x)) fin = false; if (std::abs (x) > 1.2) under = false; }
        }
        check (fin && under, "finite and under the ceiling with every page-2 setting on, on 1, 2, 6 and 8 channels");
    }
    std::printf ("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
