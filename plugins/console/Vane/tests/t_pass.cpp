// Vane 1.7: the headphone preview (Binaural), your sound (ARM INPUT) and the Orbit's phase by hand (the offline pass).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Vane/Source plugins/console/Vane/tests/t_pass.cpp
#include "VaneDsp.h"
#include <cstdio>
#include <random>
using namespace vne;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
int main()
{
    std::mt19937 rng (2); std::normal_distribution<double> nd (0.0, 0.2);
    // 1. the head: an impulse in the right speaker reaches the right ear first and louder; the centre reaches both ears together
    {
        auto ears = [&] (int spk, int slots) { Binaural b; b.prepare (SR); std::vector<double> L (200), R (200); double x[8];
            for (int i = 0; i < 200; ++i) { for (double& v : x) v = 0.0; if (i == 20) x[spk] = 1.0; b.process (x, slots, L[(size_t) i], R[(size_t) i]); } return std::make_pair (L, R); };
        auto pk = [] (const std::vector<double>& v) { int at = 0; double m = 0; for (size_t i = 0; i < v.size(); ++i) if (std::abs (v[i]) > m) { m = std::abs (v[i]); at = (int) i; } return std::make_pair (at, m); };
        auto [L1, R1] = ears (1, 6); auto pl = pk (L1), pr = pk (R1);
        std::printf ("     right speaker: left ear peak at +%d samples (%.2f), right ear at +%d (%.2f)\n", pl.first - 20, pl.second, pr.first - 20, pr.second);
        check (pl.first - pr.first >= 8 && pl.first - pr.first <= 18 && pr.second > pl.second * 1.2, "a speaker on the right: the far ear is 8 to 18 samples later and quieter");
        auto [L2, R2] = ears (2, 6); double md = 0; for (size_t i = 0; i < L2.size(); ++i) md = std::max (md, std::abs (L2[i] - R2[i]));
        check (md < 1e-12, "the centre speaker reaches both ears alike");
        auto [L3, R3] = ears (6, 8); auto [L4, R4] = ears (0, 8);
        double eRear = 0, eFront = 0; for (size_t i = 0; i < L3.size(); ++i) { eRear += L3[i] * L3[i] + R3[i] * R3[i]; eFront += L4[i] * L4[i] + R4[i] * R4[i]; }
        check (eRear < eFront, "a rear speaker is duller (less energy) than a front one");
    }
    // 2. the preview: only the first two outputs, finite, and not the same as the plain mix
    {
        Dsp d; d.prepare (SR); float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pPreview] = 1; v[pCut] = 20000; d.setParams (v);
        double in[8], o[8]; bool ok = true; double e01 = 0, erest = 0;
        for (int i = 0; i < 48000; ++i) { for (int c = 0; c < 8; ++c) in[c] = nd (rng); d.processMulti (in, 8, o); if (i > 4800) { e01 += o[0] * o[0] + o[1] * o[1]; for (int c = 2; c < 8; ++c) erest += o[c] * o[c]; } if (! std::isfinite (o[0])) ok = false; }
        check (ok && e01 > 1.0 && erest == 0.0, "Headphone Preview: a stereo mix in slots 1 and 2, the rest silent");
        Dsp q; q.prepare (SR); v[pPreview] = 0; q.setParams (v); double e2 = 0;
        for (int i = 0; i < 48000; ++i) { for (int c = 0; c < 8; ++c) in[c] = nd (rng); q.processMulti (in, 8, o); if (i > 4800) for (int c = 2; c < 8; ++c) e2 += o[c] * o[c]; }
        check (e2 > 1.0, "Preview off: every speaker plays");
    }
    // 3. ARM INPUT keeps a sound
    {
        Dsp d; d.prepare (SR); float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v);
        d.command (0); double in[8] = {}, o[8]; const int before = d.memSlots();
        for (int i = 0; i < 24000; ++i) { const double x = i < 3000 ? 0.3 * std::sin (6.283185307179586 * 440 * i / SR) : (i < 4000 ? 0.0 : 0.0); in[0] = in[1] = x; d.processMulti (in, 2, o); }
        for (int i = 0; i < 48000; ++i) { in[0] = in[1] = 0.0; d.processMulti (in, 2, o); }
        Dsp::View vw; d.fillView (vw);
        std::printf ("     captured: %d, length %.0f samples, memVersion %d\n", vw.captures, d.memMeta()[0], vw.memVersion);
        check (before == 1 && vw.captures == 1 && d.memMeta()[0] > 2000.0f, "ARM INPUT records the next sound into memory");
    }
    // 4. the Orbit by hand: swept through a turn, the bright spot visits the room
    {
        Dsp d; d.prepare (SR); float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pOrbit] = 3.0f; v[pSmooth] = 1.0f; d.setParams (v);
        bool seen[8] = {}; double in[8] = {}, o[8]; Dsp::View vw; const int N = 48000;
        for (int i = 0; i < N; ++i)
        {
            d.setOrbitPhase (6.283185307179586 * i / N, true); for (int c = 0; c < 8; ++c) in[c] = nd (rng); d.processMulti (in, 8, o);
            if (i % 400 == 399) { d.fillView (vw); int best = 0; for (int k = 0; k < 8; ++k) if (k != 3 && vw.cutHz[(size_t) k] > vw.cutHz[(size_t) best]) best = k; seen[best] = true; }
        }
        int cnt = 0; for (int k = 0; k < 8; ++k) cnt += seen[k];
        std::printf ("     speakers that were the brightest during one turn: %d\n", cnt);
        check (cnt >= 5, "Orbit phase by hand: one turn takes the bright spot round at least 5 speakers");
        // the same phase gives the same cutoffs (a render is repeatable)
        Dsp a, b; a.prepare (SR); b.prepare (SR); a.setParams (v); b.setParams (v); double md = 0;
        for (int i = 0; i < 24000; ++i) { a.setOrbitPhase (6.283185307179586 * i / 24000, true); b.setOrbitPhase (6.283185307179586 * i / 24000, true); for (int c = 0; c < 8; ++c) in[c] = 0.2 * std::sin (i * 0.05 + c); double oa[8], ob[8]; a.processMulti (in, 8, oa); b.processMulti (in, 8, ob); for (int c = 0; c < 8; ++c) md = std::max (md, std::abs (oa[c] - ob[c])); }
        check (md == 0.0, "the same phase and sound give the same render");
    }
    std::printf ("%s (%d failed)\n", fails ? "FAILED" : "all passed", fails);
    return fails ? 1 : 0;
}
