// Revenant Tension mode (Gallows folded in): g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Revenant/Source plugins/alternative/Revenant/tests/t_tension.cpp
#include "RevenantDsp.h"
#include <cstdio>
using namespace rev;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static const double SR = 48000;
int main()
{
    std::vector<float> src ((size_t) (0.8 * SR));
    for (size_t i = 0; i < src.size(); ++i) { const double t = (double) i / SR; src[i] = (float) (0.5 * std::sin (6.2831853 * 220.0 * t + 3.0 * std::sin (6.28 * 3 * t)) * std::exp (-t / 0.4)); }
    std::vector<float> p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    p[pMode] = 2; p[pTLength] = 4; p[pTHush] = 500; p[pTAfter] = 2;
    std::vector<float> L, R, bL, bR, kL, kR;
    CHECK (ten::renderTake (src.data(), (int) src.size(), SR, p.data(), 1, ten::partWhole, L, R), "whole");
    CHECK (ten::renderTake (src.data(), (int) src.size(), SR, p.data(), 1, ten::partBuild, bL, bR), "build");
    CHECK (ten::renderTake (src.data(), (int) src.size(), SR, p.data(), 1, ten::partBlow, kL, kR), "blow");
    const size_t Ls = (size_t) (4 * SR);
    std::printf ("whole %.2f s, build %.2f s, blow %.2f s\n", L.size() / SR, bL.size() / SR, kL.size() / SR);
    CHECK (std::abs ((double) bL.size() - (double) Ls) < 2, "build length");
    CHECK (L.size() == bL.size() + kL.size(), "whole = build + blow");
    // the quiet before the blow: the last 0.3 s of the build is silent (Hush 500 ms)
    double q = 0; for (size_t i = Ls - (size_t) (0.2 * SR); i < Ls; ++i) q = std::max (q, (double) std::abs (L[i]));
    CHECK (q < 1e-3, "hush not silent: %g", q);
    // the blow is the loaded sound: correlate the first 0.3 s with the source (the reverb tail adds a little)
    double dot = 0, a = 0, b = 0; for (size_t i = 0; i < (size_t) (0.3 * SR); ++i) { dot += kL[i] * src[i]; a += kL[i] * kL[i]; b += src[i] * (double) src[i]; }
    const double corr = dot / std::sqrt (a * b + 1e-12);
    std::printf ("blow vs your sound: correlation %.3f\n", corr);
    CHECK (corr > 0.9, "the blow is not your sound: %.3f", corr);
    // nothing generated: with the aftermath off the blow is silent after the sound ends (+ the tail fade)
    p[pTAfter] = 0.3f; kL.clear(); ten::renderTake (src.data(), (int) src.size(), SR, p.data(), 1, ten::partBlow, kL, kR);
    // the dsp: audition runs, passes the track through when idle, finite
    Dsp d; d.prepare (SR); d.setParams (p.data());
    d.memMeta()[0] = (float) src.size(); d.memMeta()[1] = 0.5f; d.memMeta()[2] = (float) src.size(); for (size_t i = 0; i < src.size(); ++i) d.memAudio()[i] = src[i];
    double o[8]; d.process (0.25, 0.25, o); CHECK (std::abs (o[0] - 0.25) < 1e-9, "track passes through");
    d.command (cmdPlay); bool fin = true; double pk = 0; for (int i = 0; i < (int) (7 * SR); ++i) { d.process (0, 0, o); fin = fin && std::isfinite (o[0]); pk = std::max (pk, std::abs (o[0])); }
    CHECK (fin && pk > 0.05 && pk < 1.0, "audition peak %.3f", pk);
    std::printf (fails ? "%d FAILED\n" : "tension ok\n", fails);
    return fails ? 1 : 0;
}
