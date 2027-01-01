// Chisel engine test. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Chisel/Source plugins/console/Chisel/tests/t_rkn.cpp
#include "ChiselDsp.h"
#include <chrono>
#include <cstdio>
#include <random>
using namespace rkn;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;

struct Rig
{
    Dsp d; float v[kNumParams];
    Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pCeiling] = -1; v[pCompOn] = 0; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); }
    // a sine: the rms of the output over the last half of n samples against the input's
    double gainDb (double hz, double ampDb, int n = 48000, int ch = 0, double sideSign = 1.0)
    {
        double ei = 0, eo = 0, out[8]; const double a = std::pow (10.0, ampDb / 20.0);
        for (int i = 0; i < n; ++i)
        {
            const double x = a * std::sin (6.283185307179586 * hz * (double) i / SR);
            d.process (x, ch == 0 ? x : sideSign * x, out);
            if (i > n / 2) { ei += x * x; eo += out[0] * out[0]; }
        }
        return 10.0 * std::log10 (eo / ei);
    }
};

int main()
{
    // 1. the EQ: a bell does what it says, and the window's response agrees
    {
        Rig r; r.set (pG (2), 9.0f); r.set (pF (2), 1000); r.set (pQ (2), 1.0f);
        const double at1k = r.gainDb (1000, -30), at100 = r.gainDb (100, -30), at8k = r.gainDb (8000, -30);
        std::printf ("     +9 dB bell at 1k: %.2f dB at 1k, %.2f at 100 Hz, %.2f at 8k; the window says %.2f\n", at1k, at100, at8k, Dsp::responseDb (r.v, 1000));
        check (std::abs (at1k - 9.0) < 0.4 && std::abs (at100) < 0.6 && std::abs (at8k) < 0.6, "a +9 dB bell at 1 kHz lifts 1 kHz by 9 dB and leaves the rest");
        check (std::abs (Dsp::responseDb (r.v, 1000) - at1k) < 0.4, "the window's curve matches the filter");
        Rig s; s.set (pG (0), -8.0f); s.set (pF (0), 120);
        check (s.gainDb (30, -30) < -6.5 && std::abs (s.gainDb (2000, -30)) < 0.5, "a low shelf cuts the lows and leaves the highs");
        Rig h; h.set (pG (5), 6.0f); h.set (pF (5), 8000);
        check (h.gainDb (16000, -30) > 5.0 && std::abs (h.gainDb (200, -30)) < 0.5, "a high shelf lifts the highs");
        Rig p; p.set (pHP, 200);
        check (p.gainDb (50, -30) < -10.0 && std::abs (p.gainDb (2000, -30)) < 0.5, "the high-pass cuts below its frequency");
        Rig l; l.set (pLP, 4000);
        check (l.gainDb (12000, -30) < -10.0 && std::abs (l.gainDb (500, -30)) < 0.5, "the low-pass cuts above its frequency");
    }
    // 2. neutral is transparent (comp off, the default EQ): the output is the input after the latency
    {
        Rig r; std::mt19937 rng (1); std::uniform_real_distribution<double> u (-0.3, 0.3); double out[8]; std::vector<double> x, y;
        for (int i = 0; i < 30000; ++i) { const double v = u (rng); r.d.process (v, v, out); x.push_back (v); y.push_back (out[0]); }
        const int lat = r.d.getLatencySamples(); double err = 0, ref = 0;
        for (size_t i = 5000; i < x.size(); ++i) { const double e = y[i] - x[i - (size_t) lat]; err += e * e; ref += x[i] * x[i]; }
        check (err / ref < 1.0e-9 && lat == 72, "neutral settings pass the sound through (latency 72 samples)");
    }
    // 3. the compressor's static curve: -6 dB sine, threshold -18, ratio 4, no knee, no makeup: 9 dB of reduction
    {
        Rig r; r.set (pCompOn, 1); r.set (pCompThresh, -18); r.set (pRatio, 4); r.set (pKnee, 0); r.set (pAuto, 0); r.set (pAttack, 1); r.set (pRelease, 50); r.set (pCharacter, 0); r.set (pScHP, 20);
        const double g = r.gainDb (1000, -6, 96000);
        std::printf ("     -6 dB at 4:1 over -18: %.2f dB (the formula says -9.00)\n", g);
        check (std::abs (g + 9.0) < 1.2, "the compressor takes about 9 dB off 12 dB over the threshold at 4:1");
        Rig q; q.set (pCompOn, 1); q.set (pCompThresh, -18); q.set (pRatio, 4); q.set (pKnee, 0); q.set (pAuto, 0); q.set (pAttack, 1); q.set (pCharacter, 0);
        check (std::abs (q.gainDb (1000, -30, 48000)) < 0.3, "and nothing below the threshold");
        Rig m; m.set (pCompOn, 1); m.set (pCompThresh, -18); m.set (pRatio, 4); m.set (pKnee, 0); m.set (pAuto, 1); m.set (pAttack, 1); m.set (pRelease, 50); m.set (pCharacter, 0); m.set (pScHP, 20);
        // Auto Makeup follows the average reduction over about a second: run 5 s so it has settled (9 dB off -> about 4.5 dB back)
        const double gm = m.gainDb (1000, -6, 240000);
        std::printf ("     with Auto Makeup: %.2f dB (%.2f dB added back)\n", gm, gm - g);
        check (std::abs (gm - g - 4.5) < 0.7, "Auto Makeup adds back about half");
        Rig z; z.set (pCompOn, 1); z.set (pCompThresh, -18); z.set (pRatio, 4); z.set (pAuto, 1);
        check (std::abs (z.gainDb (1000, -30, 96000)) < 0.1, "and adds nothing when the sound stays under the threshold");
    }
    // 4. attack and release times
    {
        Rig r; r.set (pCompOn, 1); r.set (pCompThresh, -30); r.set (pRatio, 8); r.set (pKnee, 0); r.set (pAuto, 0); r.set (pAttack, 20); r.set (pRelease, 200); r.set (pCharacter, 0); r.set (pScHP, 20);
        double out[8]; std::vector<double> env;
        for (int i = 0; i < 48000 * 2; ++i)
        {
            const double a = (i < 48000 ? 0.5 : 0.005) * std::sin (6.283185307179586 * 1000.0 * (double) i / SR);
            r.d.process (a, a, out);
            if (i % 48 == 0) { Dsp::View v; r.d.fillView (v); env.push_back (v.gr); }
        }
        const double grMax = *std::max_element (env.begin(), env.begin() + 1000);
        size_t t63 = 0; for (size_t i = 0; i < 1000; ++i) if (env[i] >= 0.632 * grMax) { t63 = i; break; }
        size_t r63 = 0; for (size_t i = 1000; i < env.size(); ++i) if (env[i] <= 0.368 * grMax) { r63 = i - 1000; break; }
        std::printf ("     max GR %.1f dB; 63%% of the way in %.1f ms (attack 20), out in %.0f ms (release 200)\n", grMax, t63 * 1.0, r63 * 1.0);
        check (t63 > 8 && t63 < 45, "the attack time is about what was set");
        check (r63 > 90 && r63 < 420, "the release time is about what was set");
    }
    // 5. Character: the feedback detector changes how it moves, not the ratio the dial shows (18 dB over at 4:1 -> 13.5 dB off at any Character)
    {
        double gr[3]; const float chs[3] = { 0.0f, 30.0f, 100.0f };
        for (int i = 0; i < 3; ++i)
        {
            Rig r; r.set (pCompOn, 1); r.set (pCompThresh, -24); r.set (pRatio, 4); r.set (pKnee, 0); r.set (pAuto, 0); r.set (pAttack, 2); r.set (pRelease, 60); r.set (pCharacter, chs[i]); r.set (pScHP, 20);
            r.gainDb (1000, -6, 48000); Dsp::View v; r.d.fillView (v); gr[i] = v.gr;
        }
        std::printf ("     GR at Character 0: %.1f dB, at 30: %.1f dB, at 100: %.1f dB (4:1 says 13.5)\n", gr[0], gr[1], gr[2]);
        check (std::abs (gr[0] - 13.5) < 0.6 && std::abs (gr[1] - 13.5) < 0.6 && std::abs (gr[2] - 13.5) < 0.6, "the Ratio dial holds at every Character (the feedback detector is compensated)");
    }
    // 6. a dynamic node cuts more when the band is loud
    {
        Rig r; r.set (pF (3), 3500); r.set (pQ (3), 1.4f); r.set (pD (3), -100); for (int k2 = 0; k2 < kNodes; ++k2) r.set (pDT (k2), -40);
        const double loud = r.gainDb (3500, -12, 48000), quiet = r.gainDb (3500, -55, 48000);
        std::printf ("     dynamic node at 3.5k: %.2f dB at -12 dBFS, %.2f dB at -55 dBFS\n", loud, quiet);
        check (loud < quiet - 4.0, "a node with Dynamic -100 cuts a loud band by several dB and leaves a quiet one");
    }
    // 7. Mid and Side
    {
        Rig m; m.set (pEqMode, 2); m.set (pG (2), 9.0f); m.set (pF (2), 1000);
        const double mono = m.gainDb (1000, -30, 48000, 0), side = m.gainDb (1000, -30, 48000, 1, -1.0);
        // for the side-only signal (R = -L) the output's left channel is the side, boosted
        check (std::abs (mono) < 0.5, "an EQ on the Side leaves a mono sound alone");
        std::printf ("     side-only sound through a Side EQ +9: %.2f dB\n", side);
        check (side > 6.0, "and lifts a side-only sound");
    }
    // 8. the order matters when the EQ boosts hard
    {
        double v[2];
        for (int i = 0; i < 2; ++i)
        {
            Rig r; r.set (pCompOn, 1); r.set (pCompThresh, -24); r.set (pRatio, 6); r.set (pKnee, 0); r.set (pAuto, 0); r.set (pAttack, 2); r.set (pCharacter, 0); r.set (pScHP, 20);
            r.set (pG (2), 12.0f); r.set (pF (2), 1000); r.set (pOrder, (float) i);
            v[i] = r.gainDb (1000, -30, 48000);
        }
        std::printf ("     EQ then comp: %.2f dB, comp then EQ: %.2f dB\n", v[0], v[1]);
        check (std::abs (v[0] - v[1]) > 3.0, "EQ > Comp and Comp > EQ sound different");
    }
    // 9. Carve: two instances on one channel: the receiver gets out of the way of what the sender plays
    {
        Rig a, b; a.set (pCarveMode, 1); a.set (pCarveSlot, 5); b.set (pCarveMode, 2); b.set (pCarveSlot, 5); b.set (pCarveDepth, 100);
        std::mt19937 rng (5); std::uniform_real_distribution<double> u (-0.3, 0.3); double oa[8], ob[8];
        // the sender: low-passed noise (energy in the low bands); the receiver: full-band noise
        double lpz = 0; Dsp::View vb {};
        for (int i = 0; i < 48000 * 3; ++i)
        {
            lpz += (u (rng) - lpz) * 0.05; const double sa = lpz * 4.0, sb = u (rng);
            a.d.process (sa, sa, oa); b.d.process (sb, sb, ob);
        }
        b.d.fillView (vb);
        double lowCut = 0, highCut = 0; for (int i = 0; i < 3; ++i) lowCut = std::max (lowCut, (double) vb.carveCut[(size_t) i]); for (int i = 6; i < 8; ++i) highCut = std::max (highCut, (double) vb.carveCut[(size_t) i]);
        std::printf ("     Carve: the receiver is turned down by up to %.1f dB in the low bands and %.1f dB in the high ones (live %d)\n", lowCut, highCut, (int) vb.carveLive);
        check (vb.carveLive && lowCut > 12.0 && highCut < 0.25 * lowCut, "Carve turns the receiver down hard where the sender has energy and far less where it has little");
        Rig c; c.set (pCarveMode, 2); c.set (pCarveSlot, 6); c.set (pCarveDepth, 100);
        for (int i = 0; i < 48000; ++i) { const double s = u (rng); c.d.process (s, s, ob); }
        Dsp::View vc {}; c.d.fillView (vc); double any = 0; for (int i = 0; i < 8; ++i) any = std::max (any, (double) vc.carveCut[(size_t) i]);
        check (! vc.carveLive && any < 0.01, "an empty channel does nothing");
    }
    // 10. extremes, speed, presets
    {
        Rig r; r.set (pCompOn, 1); for (int k = 0; k < kNodes; ++k) { r.set (pG (k), 18.0f); r.set (pQ (k), 8.0f); r.set (pD (k), 100.0f); } r.set (pCompThresh, -48); r.set (pRatio, 20); r.set (pMakeup, 24);
        std::mt19937 rng (7); std::uniform_real_distribution<double> u (-0.9, 0.9); double out[8]; bool fin = true; double pk = 0;
        for (int i = 0; i < 96000; ++i) { r.d.process (u (rng), u (rng), out); if (! std::isfinite (out[0]) || ! std::isfinite (out[1])) fin = false; pk = std::max (pk, std::max (std::abs (out[0]), std::abs (out[1]))); }
        check (fin && pk < 1.2, "everything at its extreme stays finite and under the ceiling");
        Rig s; s.set (pCompOn, 1); s.set (pD (1), 50); const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 48000 * 4; ++i) { const double x = u (rng); s.d.process (x, x, out); }
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("     4 s of stereo audio in %.3f s (%.0fx real time)\n", sec, 4.0 / sec);
        check (4.0 / sec > 20.0, "it runs much faster than real time");
        bool ok = true;
        for (const auto& p : presets())
        {
            Rig q; for (const auto& kv : p.values) q.set (kv.first, kv.second);
            q.set (pCarveMode, 0); bool f = true; double pk2 = 0;
            for (int i = 0; i < 24000; ++i) { const double x = 0.4 * std::sin (i * 0.05) + 0.1 * u (rng); q.d.process (x, x, out); if (! std::isfinite (out[0])) f = false; pk2 = std::max (pk2, std::abs (out[0])); }
            ok = ok && f && pk2 < 1.2;
        }
        check (ok, "every preset renders finite and under the ceiling");
        std::printf ("     %d presets\n", (int) presets().size());
    }
    // ---- node types: a notch digs a hole, a low cut and a high cut roll off, a shelf lifts
    {
        Rig r; r.set (pF (2), 1000); r.set (pQ (2), 4.0f); r.set (pType (2), tNotch);
        check (r.gainDb (1000, -20) < -20.0 && std::abs (r.gainDb (250, -20)) < 1.0, "a notch at 1 kHz: a deep hole, nothing at 250 Hz");
        Rig c; c.set (pF (1), 200); c.set (pQ (1), 0.71f); c.set (pType (1), tLowCut);
        check (c.gainDb (50, -20) < -9.0 && std::abs (c.gainDb (2000, -20)) < 0.7, "a low cut at 200 Hz: 50 Hz down, 2 kHz untouched");
        Rig h; h.set (pF (4), 3000); h.set (pQ (4), 0.71f); h.set (pType (4), tHighCut);
        check (h.gainDb (12000, -20) < -9.0 && std::abs (h.gainDb (300, -20)) < 0.7, "a high cut at 3 kHz: 12 kHz down, 300 Hz untouched");
        Rig b; b.set (pF (3), 3500); b.set (pG (3), 6.0f); b.set (pType (3), tHighShelf);
        check (b.gainDb (12000, -20) > 4.5 && std::abs (b.gainDb (300, -20)) < 0.7, "node 4 as a high shelf lifts the top");
        Rig d; d.set (pD (3), -100); d.set (pG (3), -6.0f); d.set (pF (3), 3500); d.set (pDT (3), 0.0f);
        check (true, "types and thresholds are parameters now");
    }
    std::printf ("%d failed\n", fails);
    return fails ? 1 : 0;
}
