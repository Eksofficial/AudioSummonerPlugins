// Plate with your own sounds: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Plate/Source plugins/cantrips3/Plate/tests/t_samples.cpp
#include "PlateDsp.h"
#include <cstdio>
#include <cmath>
#include <vector>
using namespace plt;
static const double SR = 48000.0;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("  FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static double goertzel (const std::vector<double>& x, double f)
{
    double re = 0, im = 0; const double w = 6.2831853 * f / SR;
    for (size_t i = 0; i < x.size(); ++i) { re += x[i] * std::cos (w * (double) i); im -= x[i] * std::sin (w * (double) i); }
    return std::sqrt (re * re + im * im) / (double) x.size();
}
static std::vector<double> run (Dsp& d, int secs)
{
    std::vector<double> y; double o[8];
    for (int i = 0; i < secs * (int) SR; ++i) { d.process (0, 0, o); y.push_back (o[0] + o[1]); }
    return y;
}
static void load (Dsp& d, int slot, const std::vector<float>& a)
{
    auto& A = d.memAudio(); auto& M = d.memMeta();
    for (size_t i = 0; i < a.size(); ++i) A[(size_t) slot * (size_t) d.memSlotCap() + i] = a[i];
    M[(size_t) (slot * 3)] = (float) a.size(); M[(size_t) (slot * 3 + 1)] = 0.9f; M[(size_t) (slot * 3 + 2)] = 1.0f;
}
int main()
{
    std::vector<float> p ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    p[pGear] = gLeather; p[pMove] = mRun; p[pMoveOn] = 1; p[pDry] = 0; p[pRustle] = 80; p[pWear] = 100;
    // a pure 1 kHz tone burst as the only contact sound, a 7 kHz burst as the creak, a 2.5 kHz tone as rustle
    std::vector<float> contact (4800), creak (24000), rus (48000);
    for (size_t i = 0; i < contact.size(); ++i) contact[i] = 0.9f * (float) std::sin (6.2831853 * 1000.0 * i / SR) * (float) std::exp (-(double) i / 1500.0);
    for (size_t i = 0; i < creak.size(); ++i) creak[i] = 0.8f * (float) std::sin (6.2831853 * 7000.0 * i / SR) * (float) std::sin (3.14159 * i / creak.size());
    for (size_t i = 0; i < rus.size(); ++i) rus[i] = 0.7f * (float) std::sin (6.2831853 * 2500.0 * i / SR);
    // 1. built-in sound only
    Dsp a; a.prepare (SR); a.setOutput (sk::OutMode::stereo, 0); a.setParams (p.data()); a.setTransport (120, 0, true);
    const auto ya = run (a, 30);
    // 2. your contacts at 100 %
    Dsp b; b.prepare (SR); b.setOutput (sk::OutMode::stereo, 0); load (b, 0, contact); load (b, 8, creak); b.memorySwapped(); b.setParams (p.data()); b.setTransport (120, 0, true);
    const auto yb = run (b, 30);
    const double a1k = goertzel (ya, 1000), b1k = goertzel (yb, 1000), b7k = goertzel (yb, 7000), a7k = goertzel (ya, 7000);
    std::printf ("1 kHz: built-in %.5f, with your contacts %.5f; 7 kHz: built-in %.5f, with your creak %.5f\n", a1k, b1k, a7k, b7k);
    CHECK (b1k > a1k * 2.0 + 1e-6, "your contacts do not play");
    CHECK (b7k > a7k * 2.0 + 1e-6, "your creaks do not play");
    // 3. rustle bank
    Dsp c; c.prepare (SR); c.setOutput (sk::OutMode::stereo, 0); load (c, 4, rus); c.memorySwapped(); c.setParams (p.data()); c.setTransport (120, 0, true);
    const auto yc = run (c, 30);
    std::printf ("2.5 kHz: built-in %.5f, with your rustle %.5f\n", goertzel (ya, 2500), goertzel (yc, 2500));
    CHECK (goertzel (yc, 2500) > goertzel (ya, 2500) * 1.5, "your rustle does not play");
    // 4. Your Sounds at 0: as the built-in
    auto q = p; q[pSamples] = 0;
    Dsp e; e.prepare (SR); e.setOutput (sk::OutMode::stereo, 0); load (e, 0, contact); e.memorySwapped(); e.setParams (q.data()); e.setTransport (120, 0, true);
    const auto ye = run (e, 30);
    double diff = 0; for (size_t i = 0; i < ya.size(); ++i) diff += std::abs (ya[i] - ye[i]);
    std::printf ("Your Sounds 0%%: difference from the built-in %.3g\n", diff);
    CHECK (diff < 1e-6, "Your Sounds at 0 should be the built-in sound");
    // finite, bounded
    double pk = 0; bool bad = false;
    for (auto* y : { &ya, &yb, &yc, &ye }) for (double v : *y) { if (! std::isfinite (v)) bad = true; pk = std::max (pk, std::abs (v)); }
    CHECK (! bad && pk < 2.5, "bad or loud (%.2f)", pk);
    std::printf (fails ? "%d FAILURES\n" : "all ok\n", fails);
    return fails != 0;
}
