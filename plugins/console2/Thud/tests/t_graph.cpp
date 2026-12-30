// The next-thump graph's arithmetic (ThudGraph.h) and that moving Snap's code changed nothing.
#include "ThudGraph.h"
#include <cstdio>
#include <vector>
using namespace thd;
static int bad = 0;
static void ok (bool c, const char* what) { std::printf ("%s  %s\n", c ? "ok  " : "FAIL", what); if (! c) ++bad; }
int main()
{
    const graph::Set s0;
    { double e = 0.0; for (double t = 0.0; t <= 3.1; t += 0.001) e = std::max (e, std::abs (graph::tOf (graph::xOf (t)) - t)); ok (e < 1.0e-9, "time axis goes there and back"); }
    { graph::Set s = s0; s.length = kParams[pLength].hi; s.attack = kParams[pAttack].hi; s.weight = 100.0; const auto q = graph::thump (s); ok (graph::xOf (q.att + q.len) <= 1.0, "the longest thump fits the axis"); }
    // a press that does not move changes nothing; a drag out and back returns to the start; the same travel gives the same value however many steps it took
    const double base[4] = { s0.length, s0.pitch, s0.drop, s0.attack };
    bool still = true, mono = true;
    for (double w : { 0.0, 50.0, 100.0 }) for (double snap : { 0.0, 90.0 }) for (int h = 0; h < 4; ++h)
    {
        graph::Set s = s0; s.weight = w; s.snap = snap;
        still &= std::abs (graph::dragged (h, s, 0.0, 0.0) - base[h]) < 1.0e-6 * std::max (1.0, std::abs (base[h]));
        double last = -1.0e9; for (double d = -0.05; d <= 0.3; d += 0.005) { const double v = graph::dragged (h, s, d, d); mono &= v >= last && (v > last || d <= 0.0); last = v; }
    }
    ok (still, "a press alone changes nothing (Weight 0 / 50 / 100, Snap on and off)");
    ok (mono, "every dot moves its value one way");
    // the dot lands under the pointer: set what the drag gives, the dot's place has moved by the travel
    {
        double worst = 0.0;
        for (double w : { 0.0, 50.0, 100.0 }) for (double d : { -0.1, 0.05, 0.2 })
        {
            graph::Set s = s0; s.weight = w; const auto a = graph::thump (s); graph::Set t = s;
            t.length = graph::dragged (graph::hLength, s, d, 0); auto b = graph::thump (t); worst = std::max (worst, std::abs (graph::xOf (b.att + b.len) - graph::xOf (a.att + a.len) - d));
            t = s; t.pitch = graph::dragged (graph::hPitch, s, 0, d); b = graph::thump (t); worst = std::max (worst, std::abs (graph::yOf (b.f0) - graph::yOf (a.f0) - d));
        }
        ok (worst < 1.0e-6, "the dot stays under the pointer");
    }
    // the graph's thump is the engine's
    {
        double worst = 0.0;
        for (float w : { 0.0f, 30.0f, 100.0f }) for (float sn : { 0.0f, 60.0f, 100.0f }) for (int sc = 0; sc < 5; ++sc) for (float p = 25.0f; p <= 120.0f; p += 6.5f)
        {
            float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
            v[pWeight] = w; v[pSnap] = sn; v[pScale] = (float) sc; v[pRoot] = 4; v[pFine] = 12; v[pPitch] = p; v[pDistance] = 25;
            static Dsp d; static bool once = false; if (! once) { d.prepare (48000.0); once = true; }
            d.setParams (v); Dsp::View o; d.fillView (o);
            graph::Set s { p, v[pLength], v[pDrop], v[pAttack], w, 25.0, sn, 12.0, 4, sc }; const auto q = graph::thump (s);
            worst = std::max ({ worst, std::abs (q.f0 - o.effPitch), std::abs (q.len - o.effLen), std::abs (q.drop - o.effDrop), std::abs (q.att - o.effAtt) });
        }
        ok (worst < 1.0e-4, "the graph draws the thump the engine plays");
    }
    // 1.18.0: MAIN's axis (a strip before the hit, then on to the longest Tail) and the layers
    {
        const auto ax = graph::kHitAxis; double e = 0.0; for (double t = -1.0; t <= 10.9; t += 0.001) e = std::max (e, std::abs (graph::tOf (graph::xOf (t, ax), ax) - t)); ok (e < 1.0e-9, "MAIN's axis goes there and back, before the hit too");
        ok (graph::xOf (kParams[pTail].hi, ax) < 0.99 && graph::xOf (-kParams[pWindup].hi * 0.001, ax) >= 0.0 && graph::fallX (kParams[pWindFall].hi * 0.001) < 0.99, "the longest Tail, Wind-up and Fall fit");
        ok (std::abs (graph::fallOf (graph::fallX (0.4)) - 0.4) < 1.0e-9 && std::abs (graph::windHz (graph::windY (650.0)) - 650.0) < 1.0e-6, "Fall's and the wind's dots go there and back");
        bool st = true; for (int h = 0; h < 4; ++h) st &= std::abs (graph::dragged (h, s0, 0.0, 0.0, ax) - base[h]) < 1.0e-6 * std::max (1.0, std::abs (base[h])); ok (st, "a press alone changes nothing on MAIN either");
        big::Set s; bool fin = true, none = true, grows = true; double last = -1.0;
        for (double z : { 0.0, 0.25, 0.5, 0.75, 1.0 })
        {
            s.size = z; const auto f = big::scaleOf (s); double area = 0.0; graph::Shock k[64]; const int n = graph::shocksOf (f, s, k, 64);
            for (double t = 0.0; t < 11.0; t += 0.01) { const double v = graph::slowAt (f, t) + graph::rumbleAt (f, t) + graph::ringAt (f, t); fin &= std::isfinite (v) && v >= 0.0 && v <= 3.0; area += v; }
            for (int i = 0; i < n; ++i) fin &= k[i].a >= 0.0 && k[i].a <= 1.0 && k[i].t < 0.85 * f.tail + 0.2;
            if (z == 0.0) none = area == 0.0 && n == 0; grows &= area > last; last = area;
        }
        ok (fin, "every layer is drawn inside the picture"); ok (none, "at Size 0 there is no layer to draw"); ok (grows, "a higher Size is a bigger picture");
    }
    std::printf (bad ? "%d FAILED\n" : "all passed\n", bad); return bad != 0;
}
