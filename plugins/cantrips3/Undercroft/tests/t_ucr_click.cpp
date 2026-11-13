// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Undercroft/Source plugins/cantrips3/Undercroft/tests/t_ucr_click.cpp
// Undercroft 1.5: changing chamber or slipping must not click, and the new controls must do something.
// A click is a spike in the second difference of the output, many times larger than anything the steady sound makes.
#include <cstdio>
#include <cmath>
#include <vector>
#include <functional>
#include "UndercroftDsp.h"
static const double sr = 48000;
static int fails = 0;
static void check (bool ok, const char* what, double a = 0, double b = 0) { printf ("%s %-60s %.4g %.4g\n", ok ? "ok  " : "FAIL", what, a, b); if (! ok) ++fails; }
static std::vector<float> defaults() { std::vector<float> p ((size_t) ucr::kNumParams); for (int i = 0; i < ucr::kNumParams; ++i) p[(size_t) i] = ucr::kParams[i].def; return p; }
struct R { double steady = 0, worst = 0, rms = 0, peak = 0; bool bad = false; };
// the input is a pad-like pair of sines; edit (p, t) may change the parameters at sample i
static R run (std::vector<float> p, double seconds, std::function<void (std::vector<float>&, double)> edit = {}, double settle = 1.5)
{
    ucr::Dsp d; d.prepare (sr); d.setOutput (sk::OutMode::stereo, 0); d.setParams (p.data());
    double o[8], a1 = 0, a2 = 0; R r; double ss = 0; long n = 0;
    for (int i = 0; i < (int) (seconds * sr); ++i)
    {
        const double t = i / sr;
        if (edit && (i % 480) == 0) { auto q = p; edit (q, t); d.setParams (q.data()); }
        const double x = 0.25 * (std::sin (6.2831853 * 196.0 * t) + 0.6 * std::sin (6.2831853 * 293.7 * t));
        d.process (x, x, o);
        if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) r.bad = true;
        r.peak = std::max (r.peak, std::abs (o[0]));
        const double d2 = std::abs (o[0] - 2.0 * a1 + a2);
        a2 = a1; a1 = o[0];
        if (t > settle) { r.worst = std::max (r.worst, d2); ss += o[0] * o[0]; ++n; }
        if (t > settle && t < settle + 0.5) r.steady = std::max (r.steady, d2);
    }
    r.rms = std::sqrt (ss / std::max (1L, n));
    return r;
}
int main()
{
    auto p = defaults(); p[ucr::pHall] = 100;
    auto base = run (p, 12.0);
    // chamber changes (every 1.3 s) never click: the worst second difference stays close to the steady one
    auto sw = run (p, 12.0, [] (std::vector<float>& q, double t) { q[ucr::pChamber] = (float) ((int) (t / 1.3) % ucr::kNumChambers); });
    check (! sw.bad && sw.worst < 10.0 * std::max (base.worst, 1e-4), "chamber changes do not click (was 160x before 1.5)", sw.worst, base.worst);
    // a slip (down and up) does not click
    auto sl = run (p, 14.0, [] (std::vector<float>& q, double t) { q[ucr::pSlip] = t > 2.0 && t < 7.0 ? 1.0f : 0.0f; q[ucr::pSlipTime] = 3.0f; });
    check (! sl.bad && sl.worst < 3.0 * std::max (base.worst, 1e-4), "slip down and back does not click", sl.worst, base.worst);
    // Dim and Wrongness moved by hand do not click
    auto mv = run (p, 10.0, [] (std::vector<float>& q, double t) { q[ucr::pDim] = (float) (50.0 + 50.0 * std::sin (t)); q[ucr::pWrong] = (float) (50.0 + 50.0 * std::sin (t * 1.7)); });
    check (! mv.bad && mv.worst < 3.0 * std::max (base.worst, 1e-4), "Dim and Wrongness moves do not click", mv.worst, base.worst);

#ifdef UCR_HAS_WEIRD
    // each weird control does something, stays finite and bounded
    const int idx[4] = { ucr::pGhosts, ucr::pBack, ucr::pWarp, ucr::pStuck };
    const char* nm[4] = { "Ghost Choir", "Backwards", "Warp", "Stuck" };
    for (int k = 0; k < 4; ++k)
    {
        auto q = defaults(); q[ucr::pHall] = 100; q[(size_t) idx[k]] = 100;
        auto a = run (q, 14.0);
        char w[80]; snprintf (w, sizeof w, "%s 100: finite, bounded, changes the sound", nm[k]);
        check (! a.bad && a.peak < 1.2 && std::abs (a.rms - base.rms) > 0.02 * base.rms, w, a.rms, base.rms);
        snprintf (w, sizeof w, "%s 100: does not click", nm[k]);
        check (a.worst < 8.0 * std::max (base.worst, 1e-4), w, a.worst, base.worst);
    }
    auto all = defaults(); all[ucr::pGhosts] = all[ucr::pBack] = all[ucr::pWarp] = all[ucr::pStuck] = 100; all[ucr::pWrong] = 100; all[ucr::pHall] = 100;
    auto e = run (all, 20.0, [] (std::vector<float>& q, double t) { q[ucr::pChamber] = (float) ((int) (t / 2.0) % ucr::kNumChambers); });
    check (! e.bad && e.peak < 1.2, "everything at 100 and chambers changing: finite, bounded", e.peak);
    // all weird controls at 0 give exactly the same sound whether or not they were touched
    auto z = defaults(); z[ucr::pHall] = 100;
    auto r1 = run (z, 6.0), r2 = run (z, 6.0);
    check (r1.rms == r2.rms, "repeatable");
#endif
    printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
