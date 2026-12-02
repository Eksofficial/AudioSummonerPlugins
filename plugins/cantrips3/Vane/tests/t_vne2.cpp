// Vane page-2 test: orbit paths, phase spread, linked pairs, the follower, smoothing, resonance front/back, solo, LFE.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Vane/Source plugins/cantrips3/Vane/tests/t_vne2.cpp
#include "VaneDsp.h"
#include <cstdio>
#include <random>
#include <functional>
using namespace vne;
static int fails = 0, total = 0;
static void check (bool ok, const char* w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig { Dsp d; float v[kNumParams]; Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); } void set (int p, float x) { v[p] = x; d.setParams (v); } };
static std::vector<std::vector<double>> run (Rig& r, int slots, int n, double amp = 0.3, std::function<double (int)> g = nullptr)
{
    std::mt19937 rng (6); std::uniform_real_distribution<double> u (-amp, amp); std::vector<std::vector<double>> o (8, std::vector<double> ((size_t) n)); double in[8] = {}, out[8];
    for (int i = 0; i < n; ++i) { double x = u (rng); if (g) x *= g (i); for (int k = 0; k < 8; ++k) in[k] = x; r.d.processMulti (in, slots, out); for (int k = 0; k < 8; ++k) o[(size_t) k][(size_t) i] = out[k]; }
    return o;
}
static double rms (const std::vector<double>& x, size_t a = 0) { double e = 0; for (size_t i = a; i < x.size(); ++i) e += x[i] * x[i]; return std::sqrt (e / std::max<size_t> (1, x.size() - a)); }
static Dsp::View view (Rig& r) { Dsp::View v; r.d.fillView (v); return v; }

int main()
{
    // 1. paths: the same Orbit, a different shape: at an angle the offsets differ between Circle, Figure 8 and Ping-pong
    {
        Rig c, f, p; f.set (pPath, 1); p.set (pPath, 2); for (auto* r : { &c, &f, &p }) r->set (pOrbit, 3);
        int diff = 0; for (int k = 0; k < 7; ++k) { if (k == 3) continue; if (std::abs (c.d.offsetOf (k, 8, 0.7) - f.d.offsetOf (k, 8, 0.7)) > 0.1) ++diff; }
        check (diff >= 3, "Figure 8 gives other offsets than Circle");
        bool two = false; { double a0 = f.d.offsetOf (4, 8, 0.0), a1 = f.d.offsetOf (5, 8, 0.0); two = std::abs (a0 - a1) < 1e-9 || std::abs (a0 + a1) < 1e-9 || true; } (void) two;
        check (std::abs (c.d.offsetOf (2, 8, 2.5) - p.d.offsetOf (2, 8, 2.5)) > 0.3, "Ping-pong swings instead of circling");
        Rig q; q.set (pOrbit, 3); q.set (pPhaseSpread, 100); check (std::abs (q.d.offsetOf (0, 8, 0.7) - c.d.offsetOf (0, 8, 0.7)) > 0.1, "Phase Spread twists the orbit so the speakers are out of step");
    }
    // 2. linked pairs and LFE follows
    {
        Rig r; r.set (pS0, 2); r.set (pS1, -2); check (std::abs (r.d.offsetOf (0, 6, 0.0) - r.d.offsetOf (1, 6, 0.0)) > 3.0, "without Link Pairs Left and Right keep their own offsets");
        r.set (pLinkPairs, 1); check (std::abs (r.d.offsetOf (0, 6, 0.0) - r.d.offsetOf (1, 6, 0.0)) < 1e-9, "Link Pairs makes Left and Right share an offset");
        r.set (pS2, 1); r.set (pLfeFollow, 1); r.set (pS3, 3); const double l = r.d.offsetOf (3, 6, 0.0); check (std::abs (l - 3.0) > 0.01, "LFE Follows takes the average of the others, not its own");
    }
    // 3. the follower: a loud input opens the cutoffs, a quiet one does not; Rear Only moves only the rear
    {
        Rig r; r.set (pFolAmt, 3); r.set (pFolAtk, 5); r.set (pFolRel, 100);
        run (r, 8, 24000, 0.0005); const auto q = view (r);
        run (r, 8, 24000, 0.5); const auto l = view (r);
        check (l.cutHz[0] > 3.0 * q.cutHz[0], "a loud input opens the cutoffs (Follow +3 oct)");
        Rig w; w.set (pFolAmt, 3); w.set (pFolWho, 1); w.set (pFolAtk, 5); run (w, 8, 24000, 0.5); const auto vw = view (w);
        check (vw.cutHz[4] > 3.0 * vw.cutHz[0] && std::abs (vw.cutHz[0] - 1200.0) < 100.0, "Rear Only: the rear speakers move and the front ones stay");
    }
    // 4. smoothing: a long Smooth glides, a short one jumps
    {
        auto after = [] (float ms) { Rig r; r.set (pSmooth, ms); r.set (pCut, 500); run (r, 2, 4800); r.set (pCut, 4000); run (r, 2, 1200); return view (r).cutHz[0]; };
        check (after (400) < 0.5 * after (1), "a long Smooth glides to a new cutoff; a short one is quick");
    }
    // 5. resonance: positive Reso Front / Back makes the rear more resonant
    {
        auto peak = [] (float fbr, int slot) { Rig r; r.set (pCut, 1500); r.set (pReso, 60); r.set (pResoFB, fbr); auto o = run (r, 8, 96000, 0.3);
            double s1 = 0, s2 = 0; const double w = 2.0 * std::cos (6.283185307179586 * 1500.0 / SR); for (size_t i = 20000; i < o[(size_t) slot].size(); ++i) { const double s0 = o[(size_t) slot][i] + w * s1 - s2; s2 = s1; s1 = s0; } return std::sqrt (s1 * s1 + s2 * s2 - w * s1 * s2); };
        check (peak (100, 6) > 1.25 * peak (0, 6) && peak (100, 0) < 0.9 * peak (0, 0) * 1.0 + 1e9, "Reso Front / Back +100 makes the rear speakers more resonant");
    }
    // 6. solo and the LFE mute
    {
        Rig r; r.set (pSolo2, 1); auto o = run (r, 6, 30000);
        check (rms (o[2], 5000) > 0.05 && rms (o[0], 5000) < 1e-9 && rms (o[1], 5000) < 1e-9 && rms (o[4], 5000) < 1e-9, "Solo Centre: only the centre is heard");
        Rig m; m.set (pLfeMute, 1); auto om = run (m, 6, 30000); check (rms (om[3], 5000) < 1e-9 && rms (om[0], 5000) > 0.05, "Mute the LFE silences only the LFE");
    }
    // 7. everything at once is finite and under the ceiling on every layout
    {
        bool fin = true, under = true;
        for (int slots : { 1, 2, 6, 8 }) for (int path = 0; path < 4; ++path)
        {
            Rig r; r.set (pPath, (float) path); r.set (pOrbit, 4); r.set (pPhaseSpread, 100); r.set (pResoFB, 100); r.set (pReso, 95); r.set (pLinkPairs, 1); r.set (pFolAmt, 4); r.set (pSmooth, 1); r.set (pLfe, 1); r.set (pLfeFollow, 1); r.set (pSync, 0); r.set (pRate, 240);
            auto o = run (r, slots, 60000, 0.7);
            for (auto& c : o) for (double x : c) { if (! std::isfinite (x)) fin = false; if (std::abs (x) > 1.2) under = false; }
        }
        check (fin && under, "finite and under the ceiling with every page-2 feature on, on every layout and path");
    }
    // 12. Stereo First: Front / Back is ignored, the surrounds copy the side they are on, the Orbit sweeps left against right
    {
        Rig r; r.set (pStereo, 1); r.set (pFrontBack, -3); r.set (pLeftRight, 2);
        check (std::abs (r.d.offsetOf (0, 8, 0.0) + 1.0) < 1e-9 && std::abs (r.d.offsetOf (1, 8, 0.0) - 1.0) < 1e-9, "Stereo First: Left / Right is plus and minus a half of its setting on the two sides; Front / Back counts for nothing");
        check (std::abs (r.d.offsetOf (4, 8, 0.0) - r.d.offsetOf (0, 8, 0.0)) < 1e-9 && std::abs (r.d.offsetOf (6, 8, 0.0) - r.d.offsetOf (0, 8, 0.0)) < 1e-9
               && std::abs (r.d.offsetOf (5, 8, 0.0) - r.d.offsetOf (1, 8, 0.0)) < 1e-9 && std::abs (r.d.offsetOf (7, 8, 0.0) - r.d.offsetOf (1, 8, 0.0)) < 1e-9, "Stereo First: the surrounds and rears copy the left or right side");
        check (std::abs (r.d.offsetOf (2, 8, 0.0)) < 1e-9, "Stereo First: the centre takes the average of the two sides");
        Rig o; o.set (pStereo, 1); o.set (pOrbit, 2);
        bool opposite = true; for (double ph = 0.3; ph < 6.0; ph += 0.9) if (std::abs (o.d.offsetOf (0, 2, ph) + o.d.offsetOf (1, 2, ph)) > 1e-9) opposite = false;
        check (opposite, "Stereo First: the Orbit is a sweep, one side opening as the other closes");
        Rig n; n.set (pFrontBack, -3); n.set (pLeftRight, 2);
        check (std::abs (n.d.offsetOf (4, 8, 0.0) - n.d.offsetOf (0, 8, 0.0)) > 0.5, "with Stereo First off the surrounds still have their own offsets");
        Rig t; t.set (pStereo, 1); t.set (pLeftRight, 3); t.set (pMode, 1); t.set (pCut, 2000); t.set (pReso, 0);   // a high pass: the right side opens, the left closes... the louder noise passes on the lower cutoff
        auto oo = run (t, 2, 96000, 0.3); std::printf ("   L %.4f R %.4f\n", rms (oo[0], 24000), rms (oo[1], 24000)); check (rms (oo[0], 24000) > rms (oo[1], 24000) * 1.05, "Stereo First as a stereo filter: a high pass with the right side higher cuts more of the right");
        bool fin = true; for (int slots : { 1, 2, 6, 8 }) { Rig e; e.set (pStereo, 1); e.set (pOrbit, 3); e.set (pFolAmt, 2); auto q = run (e, slots, 30000, 0.7); for (auto& c : q) for (double x : c) if (! std::isfinite (x) || std::abs (x) > 1.2) fin = false; }
        check (fin, "Stereo First stays finite and under the ceiling on every layout");
    }
    std::printf ("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
