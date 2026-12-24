// Conclave gesture: exact ends, order of events, no clicks, keys, Play and transport, recording, variations.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Conclave/Source plugins/instruments/Conclave/tests/gesture_test.cpp
#include "ConclaveGesture.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <new>
using namespace cnc;
static int fails = 0, checks = 0; static long allocs = 0;
void* operator new (std::size_t n) { ++allocs; void* p = std::malloc (n ? n : 1); if (! p) throw std::bad_alloc(); return p; }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
static void yes (const char* w, bool ok, double x = 0) { ++checks; if (! ok) { ++fails; std::printf ("  FAIL %s (%g)\n", w, x); } }
static void near (const char* w, double a, double b, double t) { ++checks; if (! (std::fabs (a - b) <= t)) { ++fails; std::printf ("  FAIL %s: %g, wanted %g\n", w, a, b); } }

template <int N> static void draw (Curve<N>& c, std::initializer_list<CurvePt> p) { c.n = 0; for (auto q : p) c.p[(size_t) c.n++] = q; }
struct Got { long t; int type, note, slot; bool cut; };
struct Rig   // stands in for the engine: voices that play a constant, each on its own grid of 32
{
    State s; std::unique_ptr<Gestures> g = std::make_unique<Gestures>(); double sr; long t = 0; std::vector<Got> ev; std::vector<float> gate, sum, semis; std::vector<int> clears; struct V { int slot, at; long from; }; std::vector<V> v;
    Rig (double r = 48000) : sr (r) { s.gesture.on = true; g->prepare (r); ev.reserve (20000); v.reserve (4000); clears.reserve (1000); }
    void run (long until, const std::function<void (Rig&, std::vector<Players::Out>&)>& f = {})
    {
        std::vector<Players::Out> in; in.reserve (400); Gestures::Ev out[Gestures::kEvents]; gate.reserve ((size_t) until + 64); sum.resize ((size_t) until + 128); semis.resize ((size_t) until + 128);
        while (t < until)
        {
            in.clear(); if (const int c = g->takeClear()) { clears.push_back (c); v.clear(); } if (f) f (*this, in);
            const long before = allocs; const int n = g->block (s, in.data(), (int) in.size(), out); int last = 0;
            for (int i = 0; i < n; ++i) { const auto& e = out[i]; yes ("in order", e.o.offset >= last && e.o.offset < 32); last = e.o.offset; ev.push_back ({ t + e.o.offset, e.o.type, e.o.note, e.slot, e.cut }); if (e.o.type == 1) v.push_back ({ e.slot, e.o.offset, t + e.o.offset }); }
            const float* q = g->gate(); for (int i = 0; i < 32; ++i) gate.push_back (q ? q[i] : 1.0f);
            for (auto& w : v) { float a[32], l[4]; g->gains (s, w.slot, w.at, a); g->lanes (s, w.slot, w.at, l); const float p = g->pitch (s, w.slot, w.at); for (int i = 0; i < 32; ++i) { sum[(size_t) (t + w.at + i)] += a[i]; semis[(size_t) (t + w.at + i)] = p; } }
            if (allocs != before) yes ("no allocation", false); t += 32;
        }
    }
    int count (int type) const { int n = 0; for (auto& e : ev) n += e.type == type; return n; }
};
static Players::Out on (int note, int at, int ch = 1) { return { 1, ch, note, 0.8f, at, 255, false, 0 }; }
static Players::Out off (int note, int at, int ch = 1) { return { 2, ch, note, 0, at, 255, false, 0 }; }
static float step (const std::vector<float>& x, size_t a, size_t b) { float m = 0; for (size_t i = a + 1; i < b; ++i) m = std::max (m, std::fabs (x[i] - x[i - 1])); return m; }

int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 }) for (float sec : { 0.05f, 0.3337f, 1.0f, 2.71f }) for (int at : { 0, 1, 13, 31 })
    {   // once, exact, key let go early
        Rig r (sr); r.s.gesture.seconds = sec; const long len = std::lround ((double) sec * sr), e = 320 + at + len;
        r.run (e + 5000, [&] (Rig& q, auto& in) { if (q.t == 320) in.push_back (on (64, at)); if (q.t == 960) in.push_back (off (64, 5)); });
        yes ("one on, one off", r.count (1) == 1 && r.count (2) == 1, r.count (2)); near ("starts on the sample", r.ev[0].t, 320 + at, 0); near ("ends on the sample", r.ev.back().t, e, 0); yes ("cut", r.ev.back().cut);
        bool z = true; for (size_t i = (size_t) e; i < r.gate.size(); ++i) z = z && r.gate[i] == 0 && r.sum[i] == 0; yes ("silent from the end on", z, sec); const size_t f = (size_t) std::lround (0.005 * sr);
        yes ("whole until 5 ms before", r.gate[(size_t) e - f - 2] == 1 && r.sum[(size_t) e - f - 2] == 1); yes ("the fades are smooth", step (r.gate, 330 + (size_t) at, (size_t) e + 100) < 1.7f / (float) f && step (r.sum, 330 + (size_t) at, (size_t) e + 100) < 1.7f / (float) f); yes ("emptied once, in two steps", r.clears.size() == 2 && r.clears[0] == 1 && r.clears[1] == 2);
    }
    {   // curves
        Rig r; auto& g = r.s.gesture; g.seconds = 1; g.pitchRange = 12; draw (g.pitch, { { 0, 0.5f }, { 1, 1 } }); draw (g.level, { { 0, 1 }, { 0.5f, 0.5f }, { 0.5f, 0 }, { 0.75f, 0 }, { 0.75f, 1 } }); draw (g.lane[2], { { 0, 0 }, { 1, 1 } });
        float lane = -1, p = -1; r.run (49000, [&] (Rig& q, auto& in) { if (q.t == 0) in.push_back (on (60, 0)); if (q.t == 24032) { float l[4]; q.g->lanes (q.s, q.v[0].slot, 0, l); lane = l[2]; yes ("empty lane", l[0] == 0); p = q.g->progress(); } });
        near ("pitch half way", r.semis[24000], 6, 1e-3); near ("lane", lane, 0.5, 1e-3); near ("progress", p, 0.5, 1e-3); near ("level", r.sum[20000], std::pow (1 - 20000.0 / 48000, 2), 5e-3); near ("level after the step", r.sum[30000], 0, 0); near ("level back", r.sum[40000], 1, 0); yes ("upright steps do not click", step (r.sum, 0, 48000) < 0.009f, step (r.sum, 0, 48000));
    }
    {   // loop and hold
        Rig r; auto& g = r.s.gesture; g.ends = 1; g.seconds = 0.1f; draw (g.pitch, { { 0, 0 }, { 1, 1 } }); draw (g.level, { { 0, 1 }, { 1, 0 } }); r.run (40000, [&] (Rig& q, auto& in) { if (q.t == 0) in.push_back (on (60, 0)); if (q.t == 9600) q.s.gesture.seconds = 0.2f; if (q.t == 32000) in.push_back (off (60, 7)); });
        const long at[5] = { 0, 4800, 9600, 19200, 28800 }; int k = 0; bool pairs = true; for (size_t i = 0; i < r.ev.size(); ++i) { const auto& e = r.ev[i]; if (e.type == 1 && k < 5) near ("loop: struck at each turn, the new length from the next one", (double) e.t, (double) at[k++], 0); if (e.type == 1 && i > 0) pairs = pairs && r.ev[i - 1].type == 2 && r.ev[i - 1].t == e.t && r.ev[i - 1].slot != e.slot && ! r.ev[i - 1].cut; }
        yes ("loop: turns", r.count (1) == 5 && r.count (2) == 5, r.count (1)); yes ("loop: the old one is let go as the new one starts", pairs); near ("loop: held until the key goes", (double) r.ev.back().t, 32007, 0); near ("loop: each turn from the start", r.semis[4800 + 2400], 0, 0.1); near ("loop: longer turn", r.semis[9600 + 4800], 0, 0.1); near ("loop: the old one waits at its end", r.sum[4800], 1, 0.01); yes ("loop: no gate", *std::min_element (r.gate.begin(), r.gate.end()) == 1);
        Rig h; h.s.gesture.ends = 2; h.s.gesture.seconds = 0.1f; draw (h.s.gesture.pitch, { { 0, 0.5f }, { 1, 1 } }); h.run (30000, [&] (Rig& q, auto& in) { if (q.t == 0) in.push_back (on (60, 0)); if (q.t == 20000) in.push_back (off (60, 3)); }); near ("hold: waits at the end", h.semis[15000], 12, 1e-6); near ("hold: until released", h.ev.back().t, 20003, 0); yes ("hold: not cut", ! h.ev.back().cut);
    }
    {   // two keys: the first ends alone, the last shuts the output
        Rig r; r.s.gesture.seconds = 0.5f; r.run (60000, [&] (Rig& q, auto& in) { if (q.t == 0) in.push_back (on (60, 0)); if (q.t == 9600) in.push_back (on (67, 9)); }); near ("first ends", r.ev[2].t, 24000, 0); near ("second ends", r.ev[3].t, 33609, 0); yes ("own slots", r.ev[0].slot != r.ev[1].slot); yes ("open while the second plays", r.gate[25000] == 1); near ("the first is silent by itself", r.sum[24000], 1, 0); yes ("shut after the last", r.gate[33608] == 0 && r.gate[33609] == 0);
        // a new one inside the final fade: no jump down to it, and the old tails come back slowly
        Rig f; f.s.gesture.seconds = 0.1f; f.run (12000, [&] (Rig& q, auto& in) { if (q.t == 0) in.push_back (on (60, 0)); if (q.t == 4672) in.push_back (on (62, 3)); }); yes ("start inside the fade", step (f.gate, 0, 4675 + 4700) < 0.006f, step (f.gate, 0, 9300)); yes ("open again", f.gate[5000] == 1);
        Rig n; n.s.gesture.seconds = 0.1f; n.run (12000, [&] (Rig& q, auto& in) { if (q.t == 0) in.push_back (on (60, 0)); if (q.t == 6400) in.push_back (on (62, 3)); }); yes ("after the clearing: whole from its first sample", n.gate[6402] == 0 && n.gate[6403] == 1);
        // a plain key held under a gesture from Play
        Rig p; p.s.gesture.seconds = 0.1f; p.s.gesture.keys = false; p.run (12000, [&] (Rig& q, auto& in) { if (q.t == 0) in.push_back (on (40, 0)); if (q.t == 320) q.g->play (true); if (q.t == 9600) in.push_back (off (40, 0)); }); yes ("a plain key keeps the output open", *std::min_element (p.gate.begin(), p.gate.end()) == 1 && p.count (2) == 2);
    }
    {   // Play and the transport
        Rig r; r.s.gesture.on = false; r.s.gesture.ends = 1; r.s.gesture.note = 50; r.run (20000, [&] (Rig& q, auto&) { if (q.t == 320 || q.t == 3200) q.g->play (true); if (q.t == 640) yes ("running", q.g->running()); if (q.t == 9600) q.g->play (false); }); yes ("Play, again, stop", r.ev.size() == 4 && r.ev[0].t == 320 && r.ev[0].note == 50 && r.ev[1].type == 2 && r.ev[1].t == 3200 && r.ev[2].type == 1 && r.ev[3].t == 9600, (double) r.ev.size()); yes ("stopped", ! r.g->running() && r.g->progress() == -1);
        Rig h; h.s.gesture.follow = true; h.s.gesture.seconds = 0.1f; h.run (20000, [&] (Rig& q, auto&) { if (q.t == 320) q.g->host (true, 17); if (q.t == 9600) q.g->host (true, 0); if (q.t == 11200) q.g->host (false, 5); }); yes ("the host's sample", h.ev.size() == 4 && h.ev[0].t == 337 && h.ev[1].t == 337 + 4800 && h.ev[1].cut && h.ev[3].t == 11205 && ! h.ev[3].cut, (double) h.ev.size()); yes ("stopped early: tails ring", h.gate[14500] == 1);
        Rig k; k.s.gesture.seconds = 5; k.run (20000, [&] (Rig& q, auto& in) { if (q.t == 0) in.push_back (on (60, 0)); if (q.t == 3200) in.push_back ({ 3, 1, 0, 0, 4, 255, false, 0 }); }); yes ("all notes off", k.ev.size() == 3 && k.ev[1].type == 2 && k.ev[2].type == 3);
    }
    for (std::uint32_t seed = 1; seed <= 300; ++seed)
    {   // random playing: every on has its off, every on its own slot, nothing hangs, and it repeats
        auto go = [seed] (Rig& r) { std::uint32_t n = 0; auto u = [&] { return md::hash01 (seed, ++n); }; auto& g = r.s.gesture; g.ends = (std::int8_t) (u() * 3); g.seconds = 0.05f + 0.3f * u(); g.exact = u() < 0.7f; draw (g.level, { { 0, u() }, { u(), u() }, { 1, u() } }); bool down[8] = {};
            r.run (48000, [&] (Rig& q, auto& in) { for (int i = 0, m = u() < 0.1f ? 1 + (int) (u() * 5) : 0, at = 0; i < m; ++i) { at = std::min (31, at + (int) (u() * 12)); const int k = (int) (u() * 8); in.push_back (down[k] ? off (50 + k, at) : on (50 + k, at)); down[k] = ! down[k]; } if (u() < 0.002f) q.g->play (u() < 0.6f); if (u() < 0.001f) q.s.gesture.keys = ! q.s.gesture.keys; if (u() < 0.0005f) q.s.gesture.on = ! q.s.gesture.on; });
            r.run (70000, [&] (Rig& q, auto& in) { if (q.t == 48000) { q.g->play (false); for (int k = 0; k < 8; ++k) if (down[k]) in.push_back (off (50 + k, 1)); } }); };
        Rig a, b; go (a); go (b); std::map<int, int> open; int plain = 0; for (auto& e : a.ev) { if (e.slot < 0) { plain += e.type == 1 ? 1 : -1; continue; } auto& x = open[e.slot]; yes ("on, then off, once", e.type == 1 ? x == 0 : x == 1, seed); x += e.type; } int hang = plain != 0; for (auto& x : open) hang += x.second != 3; yes ("nothing hangs", hang == 0, seed);
        bool same = a.ev.size() == b.ev.size() && a.gate == b.gate && a.sum == b.sum; yes ("repeats", same, seed); bool ok = true; for (float x : a.gate) ok = ok && x >= 0 && x <= 1; yes ("gate in range", ok, seed);
    }
    {   // recording
        GestureRecorder q; Curve<32> c; auto f = [] (float x) { return 0.5f + 0.4f * std::sin (9 * x) * std::exp (-x); }; q.begin(); for (int i = 0; i <= 20000; ++i) q.add ((float) i / 20000, f ((float) i / 20000)); q.add (0.1f, 1); yes ("recorded", q.finish (c)); float w = 0; for (int i = 0; i <= 1000; ++i) w = std::max (w, std::fabs (md::curveAt (c, (float) i / 1000) - f ((float) i / 1000))); yes ("at most 32 points, close", c.n <= 32 && w < 0.012f, w); std::printf ("recording: %d points, worst %.4f\n", c.n, w);
        q.begin(); for (int i = 0; i <= 100; ++i) q.add (0.4f + 0.002f * (float) i, 1); q.finish (c); yes ("only the stretch moved over", c.n <= 32 && md::curveAt (c, 0.5f) > 0.99f && std::fabs (md::curveAt (c, 0.2f) - f (0.2f)) < 0.02f && std::fabs (md::curveAt (c, 0.8f) - f (0.8f)) < 0.02f); q.begin(); Curve<32> z = c; yes ("nothing recorded, nothing changed", ! q.finish (z) && z.n == c.n);
        q.begin(); for (int i = 0; i < 3000; ++i) q.add ((float) i / 3000, md::hash01 (3, (std::uint32_t) i)); q.finish (c); yes ("a wild hand", c.n == 32);
    }
    for (std::uint32_t seed = 0; seed < 500; ++seed)
    {   // variations
        Gesture g; draw (g.level, { { 0, 0 }, { 0.1f, 1 }, { 0.6f, 0.4f }, { 1, 0 } }); draw (g.lane[1], { { 0, 0.2f }, { 0.5f, 0.9f }, { 1, 0.1f } }); Gesture a = g, b = g, z = g, k = g; varyGesture (a, seed, 1); varyGesture (b, seed, 1); varyGesture (z, seed, 0); varyGesture (k, seed, 1, { true, true, true, true });
        auto same = [] (const Gesture& x, const Gesture& y) { bool s = x.seconds == y.seconds && x.pitch.n == y.pitch.n; for (size_t i = 0; i < 32; ++i) s = s && x.pitch.p[i].y == y.pitch.p[i].y && x.level.p[i].y == y.level.p[i].y && x.level.p[i].x == y.level.p[i].x && x.lane[1].p[i].y == y.lane[1].p[i].y; return s; };
        yes ("repeats", same (a, b)); yes ("0 and locks change nothing", same (z, g) && same (k, g)); yes ("changes", ! same (a, g)); const float st = std::fabs (2 * a.pitch.p[0].y - 1) * 12; yes ("small", a.seconds > 1.41f && a.seconds < 2.83f && st <= 2.001f, st); yes ("level stays 0 at its ends", a.level.p[0].y == 0 && a.level.p[3].y == 0); bool up = true; for (size_t i = 1; i < 4; ++i) up = up && a.level.p[i].x > a.level.p[i - 1].x; yes ("points in order", up);
    }
    {   // load: 32 voices, all curves full
        Rig r; auto& g = r.s.gesture; g.seconds = 60; for (Curve<32>* c : { &g.pitch, &g.level, &g.lane[0], &g.lane[1], &g.lane[2], &g.lane[3] }) { c->n = 32; for (int i = 0; i < 32; ++i) c->p[(size_t) i] = { (float) i / 31, 0.5f, 0.5f }; }
        const auto a = std::chrono::steady_clock::now(); r.run (480000, [] (Rig& q, auto& in) { if (q.t == 0) for (int i = 0; i < 32; ++i) in.push_back (on (40 + i, 0)); }); std::printf ("cpu: %.3f %% a voice with every curve full, %zu bytes\n", std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count() * 10 / 32, sizeof (Gestures));
    }
    std::printf ("%d checks, %d failed\n", checks, fails); return fails != 0;
}
