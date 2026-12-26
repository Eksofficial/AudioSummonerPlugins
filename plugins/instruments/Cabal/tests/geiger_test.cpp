// Offline test of the Geiger counter (SpiritGeiger.h): levels, rates, seeds, width.
#include "SpiritGeiger.h"
#include "CabalParams.h"
#include <chrono>
#include <cstdio>
#include <cmath>
using namespace cnc;
struct Out { double peak = 0, rms = 0, diff = 0, ms = 0; bool bad = false; std::vector<float> l, r; };
static Out run (double sr, const float (&d)[kDials], int kind, std::uint32_t seed, double secs = 2.0, bool strike = false)
{
    SpiritGeiger s; s.prepare (sr, 2); NoteInfo n; s.start (n, nullptr, seed); Out o; float L[kBlock], R[kBlock], hz[kBlock]; for (auto& h : hz) h = 261.63f;
    const int blocks = (int) (secs * sr / kBlock); const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < blocks; ++i)
    {
        SpiritBlock b; b.pitchHz = hz; for (int k = 0; k < kDials; ++k) b.dial[k] = d[k]; b.opt[0] = (float) kind; b.outL = L; b.outR = R; if (strike && i % 200 == 100) { b.strikeAt = 3; b.strikeVel = 1; }
        s.render (b);
        for (int k = 0; k < kBlock; ++k) { if (! std::isfinite (L[k]) || ! std::isfinite (R[k])) o.bad = true; o.peak = std::max (o.peak, (double) std::fabs (L[k])); o.rms += L[k] * L[k]; o.diff += std::fabs (L[k] - R[k]); o.l.push_back (L[k]); }
    }
    o.ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count(); o.rms = std::sqrt (o.rms / std::max ((size_t) 1, o.l.size())); return o;
}
int main()
{
    int fails = 0; auto check = [&] (bool ok, const char* what) { if (! ok) { ++fails; printf ("FAIL %s\n", what); } };
    float def[kDials]; for (int k = 0; k < kDials; ++k) def[k] = kDial[eGeiger][k].def;
    for (double sr : { 22050.0, 44100.0, 48000.0, 96000.0 }) for (int kind = 0; kind < 3; ++kind)
    {
        const auto o = run (sr, def, kind, 5); check (! o.bad && o.peak > 0.05 && o.peak < 1.5, "default level");
        float hi[kDials]; for (int k = 0; k < kDials; ++k) hi[k] = kDial[eGeiger][k].hi; const auto h = run (sr, hi, kind, 5, 2.0, true); check (! h.bad && h.peak <= 4.0, "all up");
        float lo[kDials]; for (int k = 0; k < kDials; ++k) lo[k] = kDial[eGeiger][k].lo; const auto l = run (sr, lo, kind, 5); check (! l.bad && l.peak <= 4.0, "all down");
        printf ("%6.0f kind %d: default peak %.2f rms %.3f, all up peak %.2f rms %.3f, %.2f %% of one core\n", sr, kind, o.peak, o.rms, h.peak, h.rms, h.ms / 20.0);
    }
    const auto a = run (48000, def, 0, 9), b = run (48000, def, 0, 9), c = run (48000, def, 0, 10); check (a.l == b.l, "seed repeats"); check (a.l != c.l, "seeds differ");
    auto count = [] (const std::vector<float>& x) { int n = 0, quiet = 1000; for (float v : x) { if (std::fabs (v) > 0.03f && quiet > 200) ++n; quiet = std::fabs (v) > 0.03f ? 0 : quiet + 1; } return n; };
    float d[kDials]; for (int k = 0; k < kDials; ++k) d[k] = def[k]; d[2] = 0; d[4] = 0; d[6] = 0; d[7] = 0;
    for (float r : { 3.0f, 14.0f, 60.0f }) { d[0] = r; printf ("rate %.0f: %.1f clicks a second heard\n", r, count (run (48000, d, 0, 3, 20.0).l) / 20.0); }
    d[0] = 3; d[1] = 100; const int near = count (run (48000, d, 0, 3, 5.0).l); d[1] = 0; const int far_ = count (run (48000, d, 0, 3, 5.0).l); check (near > 8 * far_, "closeness"); printf ("closeness: %d clicks far, %d near, in 5 s\n", far_, near);
    d[10] = 0; check (run (48000, d, 0, 3).diff == 0, "width 0 is mono"); d[10] = 100; check (run (48000, d, 0, 3).diff > 0, "width");
    printf (fails ? "%d FAILED\n" : "all passed\n", fails); return fails != 0;
}
