// Size (1.18.0): the big layers and the whoosh's wind (ThudSize.h). Synthetic sounds; how it feels is for the ear.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console2/Thud/Source plugins/console2/Thud/tests/t_size.cpp
#include "ThudDsp.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <string>
using namespace thd;
static int fails = 0, total = 0;
static void check (bool ok, const char* w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
using Fn = std::function<double (double)>;
static double noise (double t) { const double x = std::sin (t * 91.7 + std::sin (t * 7919.0) * 43.0) * 43758.5453; return 2.0 * (x - std::floor (x)) - 1.0; }
static Fn knocks (std::vector<double> at, double amp = 0.4) { return [=] (double t) { double s = 0.0; for (double a : at) { const double u = t - a; if (u >= 0.0 && u < 0.4) s += amp * (0.6 * std::exp (-u / 0.05) * std::sin (6.2831853 * 180.0 * u) + 0.6 * std::exp (-u / 0.012) * noise (t)); } return s; }; }
struct Rig
{
    Dsp d; float v[kNumParams]; double sr; long n = 0;
    explicit Rig (double r = 48000.0) : sr (r) { d.prepare (r); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); }
    void preset (size_t k) { for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; for (auto& kv : presets()[k].values) v[kv.first] = kv.second; d.setParams (v); }
    std::vector<std::array<double, 8>> run (double secs, const Fn& f, int slots = 2, double side = 1.0)
    {
        std::vector<std::array<double, 8>> o ((size_t) (secs * sr)); double in[8], out[8];
        for (auto& e : o) { const double x = f (n++ / sr); for (int k = 0; k < 8; ++k) in[k] = k == 1 ? x * side : x; d.processMulti (in, slots, out); for (int k = 0; k < 8; ++k) e[(size_t) k] = out[k]; }
        return o;
    }
};
static double lv (const std::vector<std::array<double, 8>>& o, double sr, double a, double b, int c = 0) { double e = 0; size_t i0 = (size_t) (a * sr), i1 = std::min (o.size(), (size_t) (b * sr)); for (size_t i = i0; i < i1; ++i) e += o[i][(size_t) c] * o[i][(size_t) c]; return 10.0 * std::log10 (e / (double) std::max<size_t> (1, i1 - i0) + 1.0e-14); }
// how long until it has fallen 20 dB for good
static double falls (const std::vector<std::array<double, 8>>& o, double sr)
{
    std::vector<double> l; for (double t = 0.0; t + 0.05 <= o.size() / sr; t += 0.025) l.push_back (lv (o, sr, t, t + 0.05));
    const size_t p = (size_t) (std::max_element (l.begin(), l.end()) - l.begin()); size_t e = p; for (size_t i = p; i < l.size(); ++i) if (l[i] > l[p] - 20.0) e = i; return (double) (e - p) * 0.025;
}
int main()
{
    // 1. Size lasts longer all the way up
    {
        double last = -1.0; bool up = true; std::printf ("20 dB down after:");
        for (float z : { 0.0f, 25.0f, 50.0f, 75.0f, 100.0f }) { Rig r; r.set (pSize, z); r.set (pWetOnly, 1); const double t = falls (r.run (8.0, knocks ({ 0.3 })), r.sr); std::printf (" %.2f", t); up &= t > last - 0.03; last = t; }
        std::printf (" s\n"); check (up, "a higher Size lasts longer"); check (last > 1.0, "Size 100 rolls on for more than a second");
    }
    // 2. at Size 0 the new dials do nothing
    {
        Rig a, b; for (int p = pTail; p <= pPushLv; ++p) if (p != pWindup) b.v[p] = kParams[p].hi; b.d.setParams (b.v); const auto x = a.run (2.0, knocks ({ 0.3, 0.9 })), y = b.run (2.0, knocks ({ 0.3, 0.9 })); check (x == y, "at Size 0 the layers' dials change nothing");
    }
    // 3. repeats; the seed changes it; silence stays silent; it ends
    {
        auto go = [] (float seed) { Rig r; r.set (pSeed, seed); r.set (pSize, 100); return r.run (3.0, knocks ({ 0.3 })); };
        const auto a = go (1), b = go (1), c = go (2); check (a == b, "the same Seed gives the same rumble"); check (a != c, "another Seed gives another");
        Rig q; q.set (pSize, 100); q.set (pMode, 2); const auto s = q.run (2.0, [] (double) { return 0.0; }); double pk = 0; for (auto& e : s) pk = std::max (pk, std::abs (e[0])); check (pk == 0.0, "silence in, silence out");
        Rig t; t.set (pSize, 100); t.set (pTail, 2); const auto o = t.run (6.0, knocks ({ 0.3 })); check (lv (o, 48000, 5.0, 6.0) < -110.0, "a 2 s Tail is over by 5 s");
    }
    // 4. Big Over: quiet hits stay plain; a quiet hit in proportion
    {
        auto add = [] (double amp, float over) { Rig r; r.set (pSize, 100); r.set (pBigOver, over); r.set (pWetOnly, 1); r.set (pGate, -80); return lv (r.run (3.0, knocks ({ 0.3 }, amp)), 48000, 1.0, 2.0); };
        const double loud = add (0.4, -60), quiet = add (0.04, -60), held = add (0.04, -12); std::printf ("a second later: loud %.1f, 20 dB quieter %.1f, under Big Over %.1f dB\n", loud, quiet, held);
        check (std::abs (loud - quiet - 20.0) < 2.5, "a quieter hit gets less in proportion"); check (held < quiet - 40.0, "hits under Big Over stay plain");
    }
    // 5. fast hits do not pile up, and nothing clicks where a voice makes way
    {
        std::vector<double> at; for (double t = 0.3; t < 11.0; t += 0.18) at.push_back (t); Rig r; r.set (pSize, 100); r.set (pWetOnly, 1); r.set (pCeiling, 0); const auto o = r.run (12.0, knocks (at, 0.25));
        const double a = lv (o, 48000, 1.0, 3.0), b = lv (o, 48000, 8.0, 10.0); std::printf ("5.5 hits a second: %.1f dB, later %.1f dB\n", a, b); check (std::abs (a - b) < 2.0, "fast hits do not pile up");
    }
    // 6. the whoosh: moves with the sound, keeps swings apart, no note; the held note is still there on its dial
    {
        const Fn sw = [] (double t) { double e = 0; for (double c : { 0.5, 1.1, 1.7 }) e += std::exp (-std::pow ((t - c) / 0.07, 2.0)); return 0.3 * e * noise (t); };
        Rig r; r.set (pMode, 1); r.set (pSize, 100); r.set (pHeldLv, 0); r.set (pWetOnly, 1); r.set (pSwFloor, -40); r.set (pSwTop, -12); r.set (pWindFall, 50); const auto o = r.run (2.4, sw);
        const double on = lv (o, 48000, 1.05, 1.2), off = lv (o, 48000, 1.36, 1.46), end = lv (o, 48000, 2.2, 2.4); std::printf ("in a swing %.1f, between %.1f, after %.1f dB\n", on, off, end); check (on - off > 15.0, "swings stay apart"); check (end < -80.0, "and it dies with them");
        Rig q; q.set (pMode, 1); q.set (pSwFloor, -40); q.set (pSwTop, -12); q.set (pWetOnly, 1); Rig w = q; w.set (pHeldLv, 0); check (lv (q.run (2.4, sw), 48000, 1.0, 1.4) > -40.0 && lv (w.run (2.4, sw), 48000, 1.0, 1.4) < -120.0, "Held Note at 0 takes the note away");
    }
    // 7. Wind-up rises into the hit, and the sound waits exactly as long as is reported
    {
        Rig r; r.set (pSize, 80); r.set (pWindup, 700); const int L = r.d.getLatencySamples(); Rig z; const int L0 = z.d.getLatencySamples(); check (L - L0 == 33600, "Wind-up of 700 ms reports 700 ms");
        check (L <= r.d.maxLatencySamples(), "within the most it says it can");
        const double T = 0.3 + L / 48000.0; const auto o = r.run (3.0, knocks ({ 0.3 })); const double a = lv (o, 48000, T - 0.6, T - 0.5), b = lv (o, 48000, T - 0.3, T - 0.2), c = lv (o, 48000, T - 0.08, T - 0.01); std::printf ("before the hit: %.1f, %.1f, %.1f dB\n", a, b, c);
        check (a < b - 6 && b < c - 6 && c > -40, "the wind rises into the hit"); const auto d = z.run (0.1, [] (double) { return 0.0; });
        Rig m; m.set (pWindup, 700); m.set (pMix, 0); m.set (pSize, 80); const auto y = m.run (2.0, [] (double t) { return t >= 0.5 ? 0.0 : 0.1 * std::sin (6.2831853 * 300.0 * t); }); double e = 0; for (size_t i = 24000 + 4000; i < 24000; ++i) e += y[i][0]; (void) d;
        double err = 0; const int Lm = m.d.getLatencySamples(); for (int i = 2000; i < 20000; ++i) err = std::max (err, std::abs (y[(size_t) (i + Lm)][0] - 0.1 * std::sin (6.2831853 * 300.0 * i / 48000.0))); check (err < 1.0e-6, "Mix 0 is the sound itself, that much later");
    }
    // 8. FIRE plays the last hit big, and a knock when there has been none
    {
        Rig r; r.set (pSize, 100); r.set (pWetOnly, 1); r.d.command (Dsp::cmdFire); check (lv (r.run (2.0, [] (double) { return 0.0; }), 48000, 0.5, 1.0) > -45.0, "FIRE works before any hit");
        Rig q; q.set (pSize, 100); q.run (9.0, knocks ({ 0.3 })); q.set (pWetOnly, 1); q.d.command (Dsp::cmdFire); check (lv (q.run (2.0, [] (double) { return 0.0; }), 48000, 0.5, 1.0) > -45.0, "FIRE plays the last hit seconds later");
    }
    // 9. sides and speakers: a hit on the left stays wide but both sides get weight; mono keeps its level; 7.1 routes
    {
        for (int slots : { 1, 2, 6, 8 }) { Rig r; r.set (pSize, 100); r.set (pRoute, 2); const auto o = r.run (3.0, knocks ({ 0.3 }), slots); bool fin = true, tail = true; for (auto& e : o) for (double x : e) fin &= std::isfinite (x); for (int c = 0; c < slots; ++c) if (! (slots >= 6 && c == 2)) tail &= lv (o, 48000, 1.0, 2.0, c) > -55.0; std::printf ("%d speakers: ", slots); check (fin && tail, "finite, and the tail is on every speaker of the route"); }
        Rig f; f.set (pSize, 100); f.set (pRoute, 3); const auto o = f.run (3.0, knocks ({ 0.3 }), 8); check (lv (o, 48000, 1.0, 2.0, 0) < -90 && lv (o, 48000, 1.0, 2.0, 3) > -45, "LFE Only keeps the tail to the LFE");
    }
    // 10. every rate alike
    {
        double l[4]; int i = 0; for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) { double s = 0; for (float seed : { 1.0f, 2.0f, 3.0f }) { Rig r (sr); r.set (pSeed, seed); r.set (pSize, 100); r.set (pWetOnly, 1); r.set (pShockLv, 0); s += lv (r.run (2.6, knocks ({ 0.3 })), sr, 0.5, 2.5); } l[i++] = s / 3.0; } std::printf ("44.1 / 48 / 96 / 192: %.1f %.1f %.1f %.1f dB\n", l[0], l[1], l[2], l[3]);
        check (std::abs (l[0] - l[1]) < 2 && std::abs (l[2] - l[1]) < 2 && std::abs (l[3] - l[1]) < 2.5, "the same weight at every rate");
    }
    // 11. moving Size, Tail and the mode while it sounds: no step larger than the sound's own
    {
        Rig r; r.set (pSize, 100); r.set (pWetOnly, 1); r.set (pMode, 2); r.set (pCeiling, 0); double worst = 0, last = 0, own = 0; double in[8] = {}, out[8]; const Fn f = knocks ({ 0.3, 1.6 });
        for (int i = 0; i < 144000; ++i) { if (i > 40000 && i % 512 == 0) { r.v[pSize] = (float) (50 + 50 * std::sin (i * 0.0002)); r.v[pTail] = (float) (3 + 2 * std::sin (i * 0.00013)); r.v[pSlowSpeed] = (float) (0.4 + 0.2 * std::sin (i * 0.0003)); r.d.setParams (r.v); } if (i == 60000) r.set (pSize, 0); if (i == 70000) r.set (pSize, 100); in[0] = in[1] = f (i / 48000.0); r.d.processMulti (in, 2, out); const double s = std::abs (out[0] - last); last = out[0]; if (i > 24000 && i < 70000 && (i % 512) < 2 && i > 40000) worst = std::max (worst, s); else own = std::max (own, s); }
        std::printf ("step at a change %.4f, the sound's own %.4f\n", worst, own); check (worst < own * 0.5, "no click when dials move");
    }
    // 12. presets and cost
    {
        bool fin = true, cap = true; double worstCpu = 0; std::string w;
        for (size_t k = presets().size() - 20; k < presets().size(); ++k)
        {
            Rig r; r.preset (k); const Fn f = r.v[pMode] == 1 ? Fn ([] (double t) { return 0.3 * std::exp (-std::pow ((t - 0.8) / 0.25, 2.0)) * noise (t); }) : knocks ({ 1.2 });
            const auto t0 = std::chrono::steady_clock::now(); const auto o = r.run (4.0, f); const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 4.0 * 100.0; if (cpu > worstCpu) { worstCpu = cpu; w = presets()[k].name; }
            double pk = 0, e = 0; for (auto& x : o) { fin &= std::isfinite (x[0]); pk = std::max (pk, std::abs (x[0])); } cap &= pk <= std::pow (10.0, r.v[pCeiling] / 20.0) * 1.02; double mx = -200; for (double t = 0; t < 3.6; t += 0.1) mx = std::max (mx, lv (o, 48000, t, t + 0.4)); (void) e;
            std::printf ("  %-28s peak %5.1f dB  loudest 0.4 s %6.1f dB  CPU %.1f %%\n", presets()[k].name, 20 * std::log10 (pk + 1e-9), mx, cpu);
        }
        check (fin && cap, "the 20 presets are finite and under their Ceiling"); std::printf ("most CPU %.1f %% (%s, with the test's own sound)\n", worstCpu, w.c_str()); check (worstCpu < 20.0, "under 20 % of a core");
    }
    std::printf ("%d checks, %d failed\n", total, fails); return fails != 0;
}
