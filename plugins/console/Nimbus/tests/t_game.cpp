// Nimbus GAME page test: Stability (a steady bed) and Charge / Discharge.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Nimbus/Source plugins/console/Nimbus/tests/t_game.cpp
#include "NimbusDsp.h"
#include <cstdio>
#include <random>
using namespace nmb;
static int fails = 0, total = 0;
static void check (bool ok, const char* w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig { Dsp d; float v[kNumParams]; Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); } void set (int p, float x) { v[p] = x; d.setParams (v); } };
static std::vector<double> run (Rig& r, int n, double amp, int cmdAt = -1, int cmd = 0, int quietFrom = 1 << 30)
{
    std::mt19937 rng (5); std::uniform_real_distribution<double> u (-1, 1);
    std::vector<double> o ((size_t) n); double in[2], out[8];
    for (int i = 0; i < n; ++i) { if (i == cmdAt) r.d.command (cmd); const double x = i < quietFrom ? amp * u (rng) : 0.0; in[0] = in[1] = x; r.d.processMulti (in, 2, out); o[(size_t) i] = out[0]; }
    return o;
}
static double rms (const std::vector<double>& x, size_t a, size_t b) { double e = 0; for (size_t i = a; i < b; ++i) e += x[i] * x[i]; return std::sqrt (e / (double) (b - a)); }
// the variation of the short-time level: lumpiness of a cloud
static double lump (const std::vector<double>& x, size_t a)
{
    std::vector<double> e; for (size_t i = a; i + 480 <= x.size(); i += 480) e.push_back (rms (x, i, i + 480));
    double m = 0, s = 0; for (double v : e) m += v; m /= (double) e.size(); for (double v : e) s += (v - m) * (v - m); return std::sqrt (s / (double) e.size()) / std::max (1.0e-9, m);
}
int main()
{
    // 2. Stability steadies a sparse cloud
    {
        Rig a, b; for (auto* r : { &a, &b }) { r->set (pMix, 100); r->set (pReverb, 0); r->set (pDensity, 30); r->set (pSize, 15); r->set (pScatter, 60); r->set (pJitter, 50); }
        b.set (pStability, 100);
        auto oa = run (a, 120000, 0.3), ob = run (b, 120000, 0.3);
        const double la = lump (oa, 30000), lb = lump (ob, 30000);
        std::printf ("lumpiness %.3f -> %.3f\n", la, lb);
        check (lb < 0.7 * la, "Stability 100 makes a sparse cloud steadier");
        check (rms (ob, 30000, 120000) > 0.01, "the bed is audible");
    }
    // 3. Charge fills with sound, leaks in silence, and discharges on its own
    {
        Rig r; r.set (pChargeTime, 2.0f); r.set (pDischargeAuto, 0); r.set (pMix, 100); r.set (pReverb, 0);
        run (r, (int) (1.0 * SR), 0.3); Dsp::View v; r.d.fillView (v);
        std::printf ("charge after 1 s: %.2f\n", v.charge);
        check (v.charge > 0.35 && v.charge < 0.65, "Charge Time 2 s: half full after one second of sound");
        run (r, (int) (3.0 * SR), 0.0); r.d.fillView (v);
        check (v.charge < 0.4, "it leaks when the input is quiet");
        run (r, (int) (4.0 * SR), 0.3); r.d.fillView (v);
        check (v.charge > 0.99, "with Auto Discharge off it stays full");
    }
    {
        Rig r; r.set (pChargeTime, 1.0f); r.set (pDischargeAuto, 1); run (r, (int) (0.9 * SR), 0.3); Dsp::View v; run (r, (int) (0.4 * SR), 0.3); r.d.fillView (v);
        check (v.discharge > 0.5 || v.charge < 0.5, "Auto Discharge fires when it is full and empties the charge");
    }
    // 4. a Discharge is a burst: louder than the cloud just before it
    {
        Rig r; for (auto* q : { &r }) { q->set (pMix, 100); q->set (pReverb, 0); q->set (pDensity, 20); q->set (pSize, 10); q->set (pChargeTime, 3.0f); q->set (pDischargeAuto, 0); q->set (pDischarge, 100); }
        auto o = run (r, (int) (4.5 * SR), 0.3, (int) (3.5 * SR), Dsp::cmdDischarge);
        const size_t f = (size_t) (3.5 * SR);
        const double before = rms (o, f - 12000, f), burst = rms (o, f, f + 12000);
        std::printf ("before %.4f burst %.4f\n", before, burst);
        check (burst > 1.5 * before, "FIRE / Discharge releases a burst");
        Dsp::View v; r.d.fillView (v); check (v.charge < 0.5, "the charge is spent by it");
    }
    // 5. nothing but a finite output on any setting
    {
        Rig r; for (int i = 0; i < kNumParams; ++i) r.v[i] = kParams[i].hi; r.v[pFreeze] = 0; r.d.setParams (r.v);
        auto o = run (r, 100000, 0.5, 20000, Dsp::cmdDischarge); bool ok = true; for (double x : o) if (! std::isfinite (x) || std::abs (x) > 4.0) ok = false;
        check (ok, "everything at maximum stays finite");
    }
    std::printf ("%d checks, %d failed\n", total, fails); return fails != 0;
}
