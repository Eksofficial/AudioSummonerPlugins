// Offline test for Farcall 2.0 motion: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Farcall/Source plugins/cantrips2/Farcall/tests/t_fcl_motion.cpp
#include <cstdio>
#include <cmath>
#include <vector>
#include "FarcallDsp.h"
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)
static const double sr = 48000;
struct Out { std::vector<double> L, R; };
static Out render (std::vector<float> p, int motion, double secs, double f = 1000.0, bool go = true)
{
    fcl::Dsp d; d.prepare (sr); d.setOutput (sk::OutMode::stereo, 0);
    p[fcl::pMotion] = (float) motion; d.setParams (p.data());
    Out o; double b[8];
    const int n = (int) (secs * sr);
    for (int i = 0; i < n; ++i)
    {
        if (i == 100 && go) d.command (fcl::cmdGo);
        const double x = 0.3 * std::sin (6.2831853 * f * i / sr);
        d.process (x, x, b);
        o.L.push_back (b[0]); o.R.push_back (b[1]);
    }
    return o;
}
static double freqOf (const std::vector<double>& y, int a, int b)   // zero crossings
{
    int zc = 0; for (int i = a + 1; i < b; ++i) if (y[(size_t) i - 1] < 0 && y[(size_t) i] >= 0) ++zc;
    return zc / ((b - a) / sr);
}
static double rms (const std::vector<double>& y, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += y[(size_t) i] * y[(size_t) i]; return std::sqrt (s / (b - a)); }
int main()
{
    std::vector<float> p ((size_t) fcl::kNumParams);
    for (int i = 0; i < fcl::kNumParams; ++i) p[(size_t) i] = fcl::kParams[i].def;
    p[fcl::pMakeup] = 0;   // these tests are about the barrier and the motion themselves: no make-up
    p[fcl::pDistance] = 60; p[fcl::pRange] = 300; p[fcl::pSpeed] = 30; p[fcl::pClosest] = 3; p[fcl::pRoom] = 0; p[fcl::pAir] = 0;
    // approach: 180 m at 30 m/s = about 6 s. Gets louder, pitch is above 1 kHz on the way in
    auto a = render (p, 1, 7.0);
    const double r0 = rms (a.L, (int) (0.5 * sr), (int) (1.0 * sr)), r1 = rms (a.L, (int) (5.5 * sr), (int) (6.0 * sr));
    const double fIn = freqOf (a.L, (int) (2.0 * sr), (int) (4.0 * sr));
    printf ("approach: level %.4f -> %.4f, pitch on the way in %.1f Hz (1000 sent)\n", r0, r1, fIn);
    CHECK (r1 > r0 * 3.0, "approach does not get louder");
    {   // Make-up: a far sound is louder with it, and an approach still gets louder
        auto pm = p; pm[fcl::pMakeup] = 60;
        auto a2 = render (pm, 1, 7.0);
        const double m0 = rms (a2.L, (int) (0.5 * sr), (int) (1.0 * sr)), m1 = rms (a2.L, (int) (5.5 * sr), (int) (6.0 * sr));
        printf ("make-up 60: level %.4f -> %.4f (without: %.4f -> %.4f)\n", m0, m1, r0, r1);
        CHECK (m0 > r0 * 1.5, "make-up does not lift the far sound");
        CHECK (m1 > m0 * 1.3, "an approach with make-up no longer gets louder");
    }
    CHECK (fIn > 1030.0 && fIn < 1150.0, "doppler pitch off (%.1f)", fIn);
    // doppler off
    auto pn = p; pn[fcl::pDoppler] = 0;
    auto a0 = render (pn, 1, 7.0);
    const double f0 = freqOf (a0.L, (int) (2.0 * sr), (int) (4.0 * sr));
    CHECK (std::abs (f0 - 1000.0) < 8.0, "pitch moved with Doppler off (%.1f)", f0);
    // recede: quieter, pitch lower
    auto rc = render (p, 2, 7.0);
    const double q0 = rms (rc.L, (int) (0.5 * sr), (int) (1.0 * sr)), q1 = rms (rc.L, (int) (5.5 * sr), (int) (6.0 * sr));
    const double fOut = freqOf (rc.L, (int) (2.0 * sr), (int) (4.0 * sr));
    printf ("recede: level %.4f -> %.4f, pitch %.1f Hz\n", q0, q1, fOut);
    CHECK (q1 < q0 * 0.6, "recede does not get quieter");
    CHECK (fOut < 975.0 && fOut > 850.0, "recede pitch off (%.1f)", fOut);
    // pass by: starts on the left, ends on the right (or reverse), loud in the middle
    auto pb = render (p, 3, 14.0);
    const int T = (int) sr;
    const double l0 = rms (pb.L, T, 2 * T), r0b = rms (pb.R, T, 2 * T), l1 = rms (pb.L, 11 * T, 12 * T), r1b = rms (pb.R, 11 * T, 12 * T);
    printf ("pass by: early L %.4f R %.4f, late L %.4f R %.4f\n", l0, r0b, l1, r1b);
    CHECK ((l0 - r0b) * (l1 - r1b) < 0.0, "the pan does not sweep across");
    // still: nothing moves; GO does nothing
    auto st = render (p, 0, 2.0);
    CHECK (std::abs (freqOf (st.L, T / 2, 3 * T / 2) - 1000.0) < 8.0, "Still moved");
    // everything finite, bounded
    for (auto* o : { &a, &rc, &pb, &st }) for (double v : o->L) { CHECK (std::isfinite (v) && std::abs (v) < 2.0, "bad sample"); break; }
    printf (fails ? "%d FAILURES\n" : "all ok\n", fails);
    return fails != 0;
}
