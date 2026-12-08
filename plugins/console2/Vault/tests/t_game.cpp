// Vault GAME page engine test (scene A/B morph, Door Muffle). g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console2/Vault/Source plugins/console2/Vault/tests/t_game.cpp
#include "VaultDsp.h"
#include <cstdio>
#include <random>
using namespace vlt;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig { Dsp d; float v[kNumParams]; Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pMix] = 100; v[pEarly] = 0; v[pMod] = 0; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); } };
static double t60 (const std::vector<double>& h)
{
    std::vector<double> e (h.size()); double s = 0; for (size_t i = h.size(); i-- > 0;) { s += h[i] * h[i]; e[i] = s; }
    int a = -1, b = -1; for (size_t i = 0; i < e.size(); ++i) { const double d = 10 * std::log10 (e[i] / e[0] + 1e-30); if (a < 0 && d < -5) a = (int) i; if (b < 0 && d < -35) { b = (int) i; break; } }
    return (a < 0 || b < 0) ? 1e9 : 2.0 * (b - a) / SR;
}
int main()
{
    std::mt19937 rng (3); std::normal_distribution<double> nd (0.0, 0.25); double o[8];
    // 1. morph 0 with B set to anything: identical to no B
    {
        Rig a, b; b.set (pBSize, 90); b.set (pBDecay, 9.0f); b.set (pDoor, 100); bool same = true;
        for (int i = 0; i < 48000; ++i) { const double x = nd (rng); double o2[8]; a.d.process (x, x, o); b.d.process (x, x, o2); if (o[0] != o2[0] || o[1] != o2[1]) same = false; }
        check (same, "Morph 0: B and Door have no effect, bit for bit");
    }
    // 2. morph 100 from the start: the tail follows room B's decay
    for (double dc : { 1.0, 3.0 })
    {
        Rig r; r.set (pDamp, 0); r.set (pBDamp, 0); r.set (pDecay, 1.5f); r.set (pBDecay, (float) dc); r.set (pDiff, 100); r.set (pBDiff, 100); r.set (pPre, 0); r.set (pBPre, 0); r.set (pTravel, 0.2f); r.set (pMorph, 100); for (int i = 0; i < 24000; ++i) r.d.process (0.0, 0.0, o);
        std::vector<double> L ((size_t) (SR * (dc * 1.4 + 1.0)));
        for (size_t i = 0; i < L.size(); ++i) { r.d.process (i == 0 ? 1.0 : 0.0, i == 0 ? 1.0 : 0.0, o); L[i] = o[0]; }
        const double t = t60 (L); std::printf ("     B Decay %.1f s -> measured T60 %.2f s\n", dc, t);
        char w[80]; std::snprintf (w, sizeof w, "Morph 100: T60 follows B Decay %.1f s (25 %%)", dc); check (std::abs (t / dc - 1.0) < 0.25, w);
    }
    // 3. travel: moving the Morph takes the Travel Time and the room changes in between (no click)
    {
        Rig r; r.set (pDecay, 0.6f); r.set (pBDecay, 6.0f); r.set (pTravel, 2.0f); float prevD = 0; bool smooth = true; double prevO = 0, maxStep = 0;
        for (int i = 0; i < (int) (SR * 0.5); ++i) { r.d.process (nd (rng), 0.0, o); }
        r.set (pMorph, 100);
        Dsp::View v; double tReach = -1;
        for (int i = 0; i < (int) (SR * 3.0); ++i)
        {
            r.d.process (nd (rng) * 0.2, 0.0, o);
            if (i % 480 == 0) { r.d.fillView (v); if (tReach < 0 && v.morph >= 0.9999f) tReach = i / SR; }
            maxStep = std::max (maxStep, std::abs (o[0] - prevO)); prevO = o[0]; (void) prevD; (void) smooth;
        }
        r.d.fillView (v);
        std::printf ("     morph reached 1.0 at %.2f s (Travel 2.0 s)\n", tReach);
        check (tReach > 1.8 && tReach < 2.3, "Morph takes the Travel Time");
        check (v.rt[3] > v.rtA[3] * 2.0 && std::abs (v.rt[2] - v.rtB[2]) < 0.02, "the live band times arrive at room B's");
        check (maxStep < 2.0, "no click while the room moves");
    }
    // 4. the door: at half morph the highs are lower and the level is lower with Door than without
    {
        auto hf = [&] (float door)
        {
            Rig r; r.set (pDecay, 2.0f); r.set (pBDecay, 2.0f); r.set (pDamp, 0); r.set (pBDamp, 0); r.set (pMorph, 50); r.set (pDoor, door);
            std::mt19937 g (9); std::normal_distribution<double> n (0.0, 0.25); double e = 0, lo = 0; sk::Biquad hp; hp.highpass (SR, 5000, 0.7071); sk::Biquad lp; lp.lowpass (SR, 300, 0.7071);
            for (int i = 0; i < (int) (SR * 3); ++i) { r.d.process (n (g), 0.0, o); if (i > SR) { const double h = hp.process (o[0]); e += h * h; const double l = lp.process (o[0]); lo += l * l; } }
            return std::pair<double, double> { 10 * std::log10 (e + 1e-12), 10 * std::log10 (lo + 1e-12) };
        };
        const auto a = hf (0), b = hf (100);
        std::printf ("     highs %.1f -> %.1f dB, lows %.1f -> %.1f dB\n", a.first, b.first, a.second, b.second);
        check (b.first < a.first - 6.0, "Door 100 at half morph: the highs are 6 dB lower or more");
        check (b.second > a.second - 4.0, "the lows stay (a door muffles, it does not mute)");
        const auto c = hf (100); Rig r; r.set (pDoor, 100); r.set (pMorph, 100); Dsp::View v; r.d.fillView (v);
        check (v.doorK < 0.01f, "at either end of the morph there is no door");
        (void) c;
    }
    // 5. every preset, morph included: finite and bounded
    {
        const auto& pr = presets(); bool fin = true; double mx = 0;
        for (const auto& p : pr)
        {
            Rig r; for (int i = 0; i < kNumParams; ++i) r.v[i] = kParams[i].def; for (auto& kv : p.values) r.v[kv.first] = kv.second; r.d.setParams (r.v);
            for (int i = 0; i < (int) (SR * 2); ++i) { const double x = (i % 24000) < 2400 ? nd (rng) : 0.0; r.d.process (x, x, o); if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) fin = false; mx = std::max (mx, std::abs (o[0])); }
        }
        check (fin && mx < 6.0, "all presets finite and bounded");
    }
    std::printf ("%s (%d failed)\n", fails ? "FAILED" : "all passed", fails); return fails ? 1 : 0;
}
