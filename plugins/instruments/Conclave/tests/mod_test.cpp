// Conclave modulators and matrix: envelopes and LFOs hit their times, matrix sums against hand-worked values, repeatable, load.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Conclave/Source plugins/instruments/Conclave/tests/mod_test.cpp
#include "ConclaveMod.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <new>
using namespace cnc;
static int fails = 0, checks = 0; static long allocs = 0;
void* operator new (std::size_t n) { ++allocs; void* p = std::malloc (n ? n : 1); if (! p) throw std::bad_alloc(); return p; }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
static void near (const char* w, double a, double b, double tol = 1e-4) { ++checks; if (! (std::fabs (a - b) <= tol)) { ++fails; std::printf ("  FAIL %s: %.6f, wanted %.6f\n", w, a, b); } }
static void yes (const char* w, bool ok) { ++checks; if (! ok) { ++fails; std::printf ("  FAIL %s\n", w); } }

struct Rig
{
    std::unique_ptr<State> s = std::make_unique<State>(); std::vector<float> h; std::unique_ptr<ModShared> m = std::make_unique<ModShared>(); std::unique_ptr<ModVoice> v = std::make_unique<ModVoice>(); double sr;
    Rig (double r = 48000) : sr (r) { for (int i = 0; i < kNumParams; ++i) h.push_back (control (i).def); m->prepare (r); v->prepare (r); }
    void on (float vel = 1, int note = 60, std::uint32_t seed = 5) { NoteInfo n; n.velocity = vel; n.note = note; m->noteOn(); v->start (n, seed); }
    void tick (int n) { m->tick (*s, h.data(), n); v->tick (*m, *s, h.data(), n); }
    void run (double sec, int n = 16) { for (int i = 0; i < (int) std::lround (sec * sr / n); ++i) tick (n); }
    Row& row (int r, int src, int dst, float amt) { auto& w = s->row[(size_t) r]; w = Row(); w.on = true; w.source = (std::int16_t) src; w.dest = (std::int16_t) dst; h[(size_t) (pRows + r)] = amt; return w; }
    float norm (int c) { return ModVoice::toNorm (control (c), v->value (c)); }
};

static void envelopes()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        Env e; e.prepare (sr); EnvSet s; s.delay = 0.01f; s.attack = 0.02f; s.hold = 0.015f; s.decay = 0.1f; s.sustain = 0.4f; s.release = 0.05f; s.curve = 0; s.vel = 0; e.set (s); e.start (1, false);
        auto at = [&] (double t) { return (int) std::lround (t * sr); }; std::vector<float> o ((size_t) at (0.3)); e.render (o.data(), at (0.2)); e.release(); e.render (o.data() + at (0.2), at (0.1));
        near ("delay is silent", o[(size_t) at (0.0098)], 0, 1e-6); near ("attack half way", o[(size_t) at (0.02) - 1], 0.5, 2e-3); near ("attack at its end", o[(size_t) at (0.03) - 1], 1, 2e-3); near ("hold", o[(size_t) at (0.044)], 1, 1e-6);
        near ("decay half way", o[(size_t) at (0.095) - 1], 0.7, 1e-3); near ("sustain", o[(size_t) at (0.146)], 0.4, 1e-3); near ("release half way", o[(size_t) at (0.225) - 1], 0.2, 1e-3); near ("released", o[(size_t) at (0.2505)], 0, 1e-6); yes ("done", e.done());
        // chunks of any size: the same gains, to rounding
        Env a, b; a.prepare (sr); b.prepare (sr); s.curve = 0.6f; a.set (s); b.set (s); a.start (0.5f); b.start (0.5f); std::vector<float> x (9600), y (9600); a.render (x.data(), 9600); for (int i = 0; i < 9600; i += 32) b.render (&y[(size_t) i], 32); double d = 0; for (size_t i = 0; i < 9600; ++i) d = std::max (d, (double) std::fabs (x[i] - y[i])); near ("32 at a time", d, 0, 2e-3);
        b.reset(); b.start (0.5f); for (int i = 0; i < 9600; i += 16) near ("advance = render", b.advance (16), y[(size_t) i + 15], 2e-5);
    }
    Env e; e.prepare (48000); EnvSet s; s.attack = 0.01f; s.decay = 0.01f; s.sustain = 0.2f; s.curve = 0; s.vel = 0.5f; e.set (s); e.start (0.5f, false); std::vector<float> o (48000); e.render (o.data(), 480); near ("velocity 50 % of 0.5", o[479], 0.75);
    s.vel = 0; s.loop = true; e.set (s); e.reset(); e.start (1, false); e.render (o.data(), 4800); near ("loop: second top after 30 ms", o[1439], 1, 1e-2); near ("loop: third top after 50 ms", o[2399], 1, 1e-2); near ("loop: low", o[1919], 0.2, 1e-2);
    // restart from the middle, release from the attack, zero times: no step over 1/14 (0.3 ms) of the way
    s = {}; s.attack = 0; s.decay = 0.001f; s.release = 0.001f; s.sustain = 1; e.set (s); e.reset(); e.start (1); e.render (o.data(), 5); e.release(); e.render (o.data() + 5, 20); e.start (1); e.render (o.data() + 25, 400); double st = 0; for (int i = 1; i < 425; ++i) st = std::max (st, (double) std::fabs (o[(size_t) i] - o[(size_t) i - 1])); yes ("no jumps at zero times", st < 0.16);
    Curve<8> c; c.n = 4; c.p[0] = { 0, 0, 0 }; c.p[1] = { 0.25f, 1, 0 }; c.p[2] = { 0.75f, 0.5f, 0 }; c.p[3] = { 1, 0, 0 };
    s = {}; s.attack = 0.05f; s.hold = 0; s.decay = 0.10f; s.release = 0.1f; s.drawn = &c; e.set (s); e.reset(); e.start (1); e.render (o.data(), 14400); near ("drawn: peak at a third", o[2399], 1, 2e-3); near ("drawn: half way down", o[4799], 0.75, 2e-3); near ("drawn: holds", o[12000], 0.5); e.release(); e.render (o.data(), 4801); near ("drawn: release half way", o[2399], 0.25, 2e-3); near ("drawn: end", o[4800], 0, 1e-6); yes ("drawn: done", e.done());
}
static void lfos()
{
    for (double sr : { 44100.0, 96000.0 }) for (int shape = 1; shape < 5; ++shape)
    {
        const int T = sr > 50000 ? 32 : 16; Rig r (sr); r.s->set (lfoS (0, hShape), (float) shape); r.s->set (lfoS (0, hMode), 1); r.h[(size_t) lfoP (0, oRate)] = 3.7f; r.on(); double worst = 0; int turns = 0; float was = 0;
        for (int i = 1; i < 20000; ++i) { r.tick (T); const double p = md::frac (3.7 * i * T / sr); const float y = r.v->source (mLfo1); const double w = shape == 1 ? std::sin (2 * 3.14159265358979 * p) : shape == 2 ? (p < 0.25 ? 4 * p : p < 0.75 ? 2 - 4 * p : 4 * p - 4) : shape == 3 ? 2 * p - 1 : p < 0.5 ? 1 : -1; if (p > 0.002 && p < 0.998 && std::fabs (p - 0.5) > 0.002) worst = std::max (worst, std::fabs (y - w)); if (was < 0 && y >= 0) ++turns; was = y; }
        near ("LFO follows its formula", worst, 0, 2e-3); yes ("LFO turns", std::abs (turns - (int) (3.7 * 20000 * T / sr)) <= 1);
    }
    Rig r; auto& s = *r.s; s.set (lfoS (1, hSync), 7); s.set (lfoS (1, hMode), 0); r.m->setTransport (120, 10.0, true); r.on(); r.tick (0); near ("synced to a bar: beat 10 = half way through bar 3", r.v->source (mLfo1 + 1), std::sin (2 * 3.14159265 * 0.5), 1e-3); r.run (0.25); near ("half a beat on", r.v->source (mLfo1 + 1), std::sin (2 * 3.14159265 * 0.625), 1e-3);
    s.set (lfoS (1, hFeel), 1); r.m->setTransport (120, 1.0, true); r.tick (0); near ("triplet bar", r.v->source (mLfo1 + 1), std::sin (2 * 3.14159265 * 0.375), 1e-3);
    s.set (lfoS (2, hShape), 4); s.set (lfoS (2, hMode), 1); s.set (lfoS (2, hDelay), 0.1f); s.set (lfoS (2, hRise), 0.2f); r.h[(size_t) lfoP (2, oRate)] = 0.05f; r.on(); r.run (0.099); near ("delay", r.v->source (mLfo1 + 2), 0); r.run (0.101); near ("rise half way", r.v->source (mLfo1 + 2), 0.5, 5e-3); r.run (0.2); near ("rise done", r.v->source (mLfo1 + 2), 1);
    s.set (lfoS (3, hShape), 3); s.set (lfoS (3, hMode), 2); r.h[(size_t) lfoP (3, oRate)] = 10; r.on(); r.run (0.05); near ("once: middle", r.v->source (mLfo1 + 3), 0, 1e-2); r.run (0.5); near ("once: stays at the end", r.v->source (mLfo1 + 3), 1, 1e-3);
    s.set (lfoS (4, hPerVoice), 0); s.set (lfoS (4, hMode), 0); s.lfo[4].n = 2; s.lfo[4].p[0] = { 0, 1, 0 }; s.lfo[4].p[1] = { 1, 0, 0 }; s.set (lfoS (4, hShape), 0); r.h[(size_t) lfoP (4, oRate)] = 2; r.m->restart(); r.on(); r.run (0.125); near ("shared, drawn fall, a quarter through", r.v->source (mLfo1 + 4), 0.5, 1e-3); r.h[(size_t) lfoP (4, oDepth)] = 50; r.tick (16); r.tick (0); near ("depth", std::fabs (r.v->source (mLfo1 + 4)), 0.25, 5e-3);
    // smoothing rounds a square and never overshoots
    s.set (lfoS (5, hShape), 4); s.set (lfoS (5, hSmooth), 50); s.set (lfoS (5, hMode), 1); r.h[(size_t) lfoP (5, oRate)] = 4; r.on(); float was = 1, st = 0, mx = 0; for (int i = 0; i < 3000; ++i) { r.tick (16); const float y = r.v->source (mLfo1 + 5); if (i) st = std::max (st, std::fabs (y - was)); mx = std::max (mx, std::fabs (y)); was = y; } yes ("smooth square", st < 0.05f && mx <= 1.0f && mx > 0.7f);
}
static void randomAndSteps()
{
    Rig a, b; for (Rig* r : { &a, &b }) { r->s->set (rndS (1, rSteps), 0); r->on(); } double same = 0, step = 0; std::vector<float> xs; float was = 0;
    for (int i = 0; i < 30000; ++i) { a.tick (16); b.tick (16); same = std::max (same, (double) std::fabs (a.v->source (mRnd1) - b.v->source (mRnd1))); const float y = a.v->source (mRnd1 + 1); if (i) step = std::max (step, (double) std::fabs (y - was)); was = y; if (i % 750 == 10) xs.push_back (a.v->source (mRnd1)); }
    near ("random repeats", same, 0, 0); yes ("smooth random has no steps", step < 0.01); double m = 0, lo = 1, hi = -1; for (float x : xs) { m += x; lo = std::min (lo, (double) x); hi = std::max (hi, (double) x); } near ("random is centred", m / (double) xs.size(), 0, 0.25); yes ("random fills its range", lo < -0.8 && hi > 0.8);
    // the place decides, not the way there: jumping straight to a beat gives the same value as playing up to it
    Rig c, d; for (Rig* r : { &c, &d }) { r->s->set (rndS (0, rSync), 5); r->s->seq[0][5].chance = 50; for (int i = 0; i < 16; ++i) r->s->seq[0][(size_t) i].value = (float) i / 16; r->on(); } c.m->setTransport (120, 0, true); c.run (2.0); d.m->setTransport (120, 4.0, true); d.tick (0); near ("random: played = jumped", c.v->source (mRnd1), d.v->source (mRnd1), 1e-6); near ("steps: played = jumped", c.v->source (mSeq1), d.v->source (mSeq1), 1e-6);
    Rig e; auto& s = *e.s; for (int i = 0; i < 4; ++i) s.seq[0][(size_t) i].value = 0.25f * (float) (i + 1); s.seq[0][2].length = 50; s.seq[0][3].slide = true; s.set (seqS (0, qSteps), 4); s.set (seqS (0, qRate), 4); e.on();
    auto at = [&] (double beat) { e.m->restart(); e.m->setTransport (120, beat, true); e.tick (0); return e.v->source (mSeq1); };
    near ("step 1", at (0.5), 0.25); near ("step 2", at (1.01), 0.5); near ("step 3, first half", at (2.4), 0.75); near ("step 3, after its length", at (2.6), 0); near ("step 4 slides from 3", at (3.5), 0.875); near ("round again", at (4.2), 0.25);
    s.set (seqS (0, qSwing), 75); near ("swing: step 1 lasts to 1.5", at (1.4), 0.25); near ("swing: step 2 from 1.5", at (1.6), 0.5); s.set (seqS (0, qPhase), 90); near ("phase: one step on", at (1.2), 0.75); s.set (seqS (0, qSwing), 50); s.set (seqS (0, qPhase), 0); s.set (seqS (0, qDepth), 40); near ("depth", at (0.5), 0.1);
    s.set (seqS (0, qDepth), 100); s.set (seqS (0, qBoth), 1); s.seq[0][0].value = -0.6f; near ("both ways", at (0.5), -0.6);
    s.seq[0][0].chance = 30; int hits = 0; for (int i = 0; i < 1000; ++i) hits += at (4.0 * i + 0.5) != 0; yes ("chance 30 %", hits > 250 && hits < 350);
    fillSteps (s, 1, 3, 5); int n = 0; for (int i = 0; i < 16; ++i) n += s.seq[1][(size_t) i].value > 0.5f; yes ("Euclid 5 in 16", n == 5);
}
// rows on Random's and Steps' own settings: a macro moves each; one that cannot be moved is not offered and does nothing
static void settingsRows()
{
    struct Run { std::vector<float> a, b; };
    auto go = [] (int dest, float amount, bool perVoice, int via = mMacro1)
    {
        Rig q; q.h[(size_t) pMacros] = 100; q.s->set (rndS (0, rSmooth), 30); q.s->set (rndS (0, rSpread), 60); q.s->set (seqS (0, qSmooth), 10); q.s->set (seqS (0, qDepth), 60); q.s->set (seqS (0, qPerVoice), perVoice); q.s->set (seqS (0, qRate), 2);
        for (int i = 0; i < 16; ++i) q.s->seq[0][(size_t) i].value = (float) ((i * 7) % 16) / 16; if (dest >= 0) q.row (0, via, dest, amount); q.on(); Run o; for (int i = 0; i < 6000; ++i) { q.tick (16); o.a.push_back (q.v->source (mRnd1)); o.b.push_back (q.v->source (mSeq1)); } return o;
    };
    for (bool pv : { false, true })
    {
        const auto plain = go (-1, 0, pv);
        for (int k = 0; k < 3; ++k) { const int set = k == 0 ? rRate : k == 1 ? rSpread : rSmooth; const auto o = go (rndS (0, set), 30, pv); yes ("a row on Random moves it", o.a != plain.a && o.b == plain.b); }
        for (int set : { qRate, qSwing, qSmooth, qDepth }) { const auto o = go (seqS (0, set), 30, pv); yes ("a row on Steps moves it", o.b != plain.b && o.a == plain.a); }
        for (int c : { rndS (0, rSeed), rndS (0, rBias), seqS (0, qSteps), seqS (0, qPhase) }) { const auto o = go (c, 40, pv); yes ("what cannot be moved", ! routable (c) && o.a == plain.a && o.b == plain.b); }
        // a moved rate has no jumps: smooth random under an LFO steps no further than 4 times as fast a plain one would
        auto step = [] (const std::vector<float>& x) { double m = 0; for (size_t i = 1; i < x.size(); ++i) m = std::max (m, (double) std::fabs (x[i] - x[i - 1])); return m; };
        const auto wob = go (rndS (0, rRate), 25, pv, mLfo1); yes ("a swept rate is smooth", step (wob.a) < 4 * step (plain.a) + 0.01);
    }
    // steps: rate moved is continuous too (each step still comes in order)
    { Rig q; q.s->set (seqS (0, qSmooth), 100); q.s->set (seqS (0, qRate), 2); for (int i = 0; i < 16; ++i) q.s->seq[0][(size_t) i].value = (float) i / 16; q.row (0, mLfo1, seqS (0, qRate), 20).both = true; q.on(); float was = 0; double worst = 0; for (int i = 0; i < 3000; ++i) { q.tick (16); const float y = q.v->source (mSeq1); if (i > 3 && std::fabs (y - was) < 0.5f) worst = std::max (worst, (double) std::fabs (y - was)); was = y; } yes ("steps under a swept rate do not jump", worst < 0.05); }
}
static void matrix()
{
    Rig r; const int cut = filterP (0, fCutoff), pan = layerP (0, lPan), res = filterP (0, fReso); r.h[(size_t) res] = 20; r.m->wheel = 0.5f;
    r.row (0, mVel, res, 50); r.on (0.6f); r.tick (0); near ("20 % + 0.6 x 50 %", r.v->value (res), 50); near ("live offset", [&] { auto v = std::make_unique<View>(); r.v->fillView (*v); return v->live[(size_t) res]; }(), 0.3);
    r.row (1, mWheel, res, -20); r.tick (0); near ("two rows add", r.v->value (res), 40); r.s->row[1].via = mVel; r.tick (0); near ("with a via: 0.5 x 0.6 x -20", r.v->value (res), 44); r.s->row[1].viaDepth = 50; r.tick (0); near ("via at half: x 0.8", r.v->value (res), 42);
    r.h[(size_t) (pRows + 0)] = 100; r.h[(size_t) res] = 70; r.tick (0); near ("clipped at the top", r.v->value (res), 100); r.h[(size_t) (pRows + 0)] = -100; r.h[(size_t) (pRows + 1)] = -100; r.tick (0); near ("clipped at the bottom", r.v->value (res), 0);
    r.s->row[0].on = r.s->row[1].on = false; r.tick (0); near ("off", r.v->value (res), 70); yes ("not moved", ! r.v->moved (res));
    // a warped dial: cutoff 640 Hz is the middle; +25 % of the way
    r.h[(size_t) cut] = 640; r.row (2, mVel, cut, 25); r.on (1); r.tick (0); near ("cutoff in its own curve", r.v->value (cut), 20 + 19980 * std::pow (0.75, std::log (620.0 / 19980) / std::log (0.5)), 0.5);
    // a range that crosses zero without a centre is straight
    r.h[(size_t) filterP (0, fLevel)] = 0; r.row (3, mVel, filterP (0, fLevel), 10); r.tick (0); near ("-24 to 12 dB is straight", r.v->value (filterP (0, fLevel)), 3.6, 1e-3);
    // one way or both, low, high, offset, bend, drawn
    auto& w = r.row (4, mVel, pan, 50); r.on (0.25f); r.tick (0); near ("one way: 0.25 x 50 % of 200", r.v->value (pan), 25); w.both = true; r.tick (0); near ("both ways: -0.5 x 50 %", r.v->value (pan), -50); w.both = false; w.low = 20; w.high = 60; w.offset = 10; r.tick (0); near ("low 20 high 60 offset 10: 0.4", r.v->value (pan), 40);
    w.low = 0; w.high = 100; w.offset = 0; w.bend = 0.5f; r.tick (0); near ("bend 0.5", r.v->value (pan), 100 * (1 - std::exp (-0.75)) / (1 - std::exp (-3.0)), 1e-3); w.drawn = true; w.curve.n = 3; w.curve.p[0] = { 0, 1, 0 }; w.curve.p[1] = { 0.5f, 0, 0 }; w.curve.p[2] = { 1, 1, 0 }; r.tick (0); near ("drawn V: 0.5", r.v->value (pan), 50); w.via = mWheel; w.viaCurve.n = 2; w.viaCurve.p[0] = { 0, 1, 0 }; w.viaCurve.p[1] = { 1, 0, 0 }; r.m->wheel = 0.25f; r.tick (0); near ("via curve turned round: 0.75", r.v->value (pan), 37.5);
    { Rig q; q.s->set (lfoS (0, hShape), 4); q.s->set (lfoS (0, hMode), 1); q.row (0, mLfo1, pan, 30); q.on(); q.tick (16); near ("square, one way, up", q.v->value (pan), 60); q.run (0.6); near ("square, one way, down", q.v->value (pan), 0); q.s->row[0].both = true; q.tick (16); near ("square, both ways, down", q.v->value (pan), -60); }
    { Rig q; q.row (0, mKey, pan, 100).both = true; q.on (1, 90); q.tick (0); near ("key 90, both ways", q.v->value (pan), 100); q.on (1, 45); q.tick (0); near ("key 45", q.v->value (pan), -50); }
    // smoothing: 95 % after the time, up and down apart
    { Rig q; auto& x = q.row (0, mWheel, pan, 50); x.rise = 0.5f; x.fall = 0; q.on(); q.m->wheel = 1; q.run (0.5); near ("rise", q.v->value (pan), 95.02, 0.2); q.m->wheel = 0; q.tick (16); near ("fall at once", q.v->value (pan), 0); }
    // rows on modulators and on amounts, a tick later
    { Rig q; q.row (0, mVel, pRows + 1, 50); q.row (1, mVel, pan, 0); q.on(); q.tick (16); q.tick (16); near ("a row moves another's amount: 0 + 50 % of 200 = 100 %", q.v->value (pan), 100, 0.1); }
    { Rig q; q.h[(size_t) pMacros] = 30; q.row (0, mMacro1, pan, 100); q.on(); q.tick (0); near ("macro", q.v->value (pan), 60); }
    { Rig q; q.row (0, mLayer1 + 2, pan, 50); const float lv[8] = { 0, 0, 0.25f, 0, 0, 0, 0, 0 }, no[8] = {}; q.on(); for (int i = 0; i < 15; ++i) { q.v->setLayerLevels (lv); q.tick (16); } near ("follower: 5 ms up", q.v->source (mLayer1 + 2), 1 - std::exp (-1.0), 1e-3); for (int i = 0; i < 1500; ++i) { q.v->setLayerLevels (lv); q.tick (16); } near ("follower full", q.v->source (mLayer1 + 2), 1, 1e-3); for (int i = 0; i < 240; ++i) { q.v->setLayerLevels (no); q.tick (16); } near ("follower: 80 ms down", q.v->source (mLayer1 + 2), std::exp (-1.0), 1e-3); }
    // press by channel, by key, MPE curve; whole numbers stay whole
    { Rig q; q.v->setChannel (3); q.m->press[2] = 0.4f; q.on(); q.tick (0); near ("press by channel", q.v->source (mPress), 0.4); q.v->setPress (0.9f); q.tick (0); near ("press by key", q.v->source (mPress), 0.9); q.s->mpeCurve[2].n = 2; q.s->mpeCurve[2].p[0] = { 0, 1, 0 }; q.s->mpeCurve[2].p[1] = { 1, 0, 0 }; q.tick (0); near ("press curve", q.v->source (mPress), 0.1); q.row (0, mVel, layerP (0, lOct), 20); q.tick (0); near ("octave in whole steps: 0.2 x 8 = 1.6 > 2", q.v->value (layerP (0, lOct)), 2); }
    // a dial of an empty layer
    { Rig q; q.row (0, mVel, layerP (3, lDial + 2), 50); q.on(); q.tick (0); yes ("a row to an empty layer does nothing", ! q.v->moved (layerP (3, lDial + 2))); q.s->set (layerS (3, sEngine), eIron); q.tick (0); near ("and comes back with an engine", q.v->value (layerP (3, lDial + 2)), 1); q.s->row[0].on = false; q.tick (0); near ("and stops", q.v->value (layerP (3, lDial + 2)), 0.5); }
    { Row x; x.engine = eIron; x.source = mVel; x.dest = (std::int16_t) layerP (0, 0); auto st = std::make_unique<State>(); yes ("another engine's row sleeps", ! md::rowLives (x, *st)); st->set (layerS (0, sEngine), eIron); yes ("its own wakes it", md::rowLives (x, *st)); }
}
static void together()   // Row::shared
{
    const int pan = layerP (0, lPan); Rig q; auto& w = q.row (0, mVel, pan, 50); w.rise = w.fall = 0.5f; w.shared = true; auto b = std::make_unique<ModVoice>(); b->prepare (48000);
    auto both = [&] (double sec) { for (int i = 0; i < (int) std::lround (sec * 3000); ++i) { q.m->tick (*q.s, q.h.data(), 16); q.v->tick (*q.m, *q.s, q.h.data(), 16); b->tick (*q.m, *q.s, q.h.data(), 16); } };
    q.on (1); q.run (0.5); near ("shared: rises like any row", q.v->value (pan), 95.02, 0.3); q.run (2); NoteInfo n; n.velocity = 0; q.m->noteOn(); b->start (n, 2); both (0.0004); near ("shared: a new note carries on from there", b->value (pan), 100, 1.5); both (0.5); near ("shared: the newest steers, both hear it", q.v->value (pan), 4.98, 0.4); near ("shared: the same for both", q.v->value (pan), b->value (pan), 0);
    q.run (3); near ("shared: the older note takes over when the newest is gone", q.v->value (pan), 100, 0.1);
    w.shared = false; q.on (1); b->start (n, 3); both (0.5); near ("per note: its own rise", q.v->value (pan), 95.02, 0.3); near ("per note: the other stays down", b->value (pan), 0, 1e-3);
    w.shared = true; w.rise = w.fall = 0; both (0.01); near ("shared without a time: each its own", q.v->value (pan), 100, 1e-3); near ("shared without a time: each its own", b->value (pan), 0, 1e-3);
    w.rise = 1; q.run (3); w.on = false; q.tick (16); w.on = true; q.tick (16); yes ("shared: switched off, it starts again", q.v->value (pan) < 2);
}
static void junk()   // random tables: finite, inside every range, nothing allocated; and the load
{
    std::uint32_t k = 1; auto u = [&] { return md::hash01 (9, ++k); }; long before = 0; bool ok = true;
    for (int t = 0; t < 60; ++t)
    {
        Rig r (t & 1 ? 44100 : 96000); for (int i = 0; i < kNumParams; ++i) { const auto& p = control (i); r.h[(size_t) i] = p.lo + (p.hi - p.lo) * u(); } for (int i = kNumParams; i < kNumControls; ++i) { const auto& p = control (i); r.s->set (i, ModVoice::fromNorm (p, u())); }
        for (int i = 0; i < 64; ++i) { Row w; w.on = u() < 0.9f; w.source = (std::int16_t) (u() * kSources); w.via = (std::int16_t) (u() * kSources); w.dest = (std::int16_t) (u() * kNumControls); w.both = u() < 0.5f; w.shared = u() < 0.4f; w.engine = (std::int8_t) (u() < 0.7f ? -1 : (int) (u() * 10)); w.bend = 2 * u() - 1; w.rise = u() < 0.5f ? 0 : u(); w.fall = u() < 0.5f ? 0 : u(); w.low = 100 * u(); w.high = 100 * u(); w.drawn = u() < 0.3f; w.curve.n = (int) (u() * 17); for (int j = 0; j < w.curve.n; ++j) w.curve.p[(size_t) j] = { (float) j / 16, u(), 2 * u() - 1 }; r.s->row[(size_t) i] = w; }
        for (auto& c : r.s->env) { c.n = (int) (u() * 9); for (int j = 0; j < c.n; ++j) c.p[(size_t) j] = { u() < 0.2f ? 0.5f : (float) j / 8, u(), 2 * u() - 1 }; } for (auto& c : r.s->lfo) { c.n = (int) (u() * 33); for (int j = 0; j < c.n; ++j) c.p[(size_t) j] = { (float) j / 32, u(), 0 }; }
        before = allocs; for (int n = 0; n < 4; ++n) { r.on (u(), (int) (u() * 128)); r.m->setTransport (20 + 280 * u(), 1000 * u() - 20, u() < 0.7f); for (int i = 0; i < 400; ++i) { if (i == 200) r.v->release(); r.tick (i % 7 ? 16 : 32); for (int s = 0; s < kSources; ++s) if (! (std::fabs (r.v->source (s)) <= 1.0001f)) { if (ok) std::printf ("  source %d = %g\n", s, r.v->source (s)); ok = false; } for (int s = 0; s < r.m->numSlots; ++s) { const auto& p = control (r.m->dest[s]); const float v = r.v->value (r.m->dest[s]); if (! (v >= p.lo && v <= p.hi)) ok = false; } } }
        if (allocs != before) { yes ("no allocation", false); break; }
    }
    yes ("random tables stay finite and in range", ok);
    for (int rows : { 0, 8, 64 }) { Rig r; for (int i = 0; i < rows; ++i) r.row (i, mLfo1 + i % 6, layerP (i / 16, i % 16), 10); for (int l = 0; l < 4; ++l) r.s->set (layerS (l, sEngine), eIdol); r.on(); const int N = 60000; auto a = std::chrono::steady_clock::now(); for (int i = 0; i < N; ++i) r.m->tick (*r.s, r.h.data(), 16); auto b = std::chrono::steady_clock::now(); for (int i = 0; i < N; ++i) r.v->tick (*r.m, *r.s, r.h.data(), 16); auto c = std::chrono::steady_clock::now(); auto pc = [&] (auto x, auto y) { return std::chrono::duration<double> (y - x).count() / (N * 16 / 48000.0) * 100; }; std::printf ("cpu, %d rows: shared %.3f %%, one voice %.3f %%\n", rows, pc (a, b), pc (b, c)); }
    std::printf ("sizes: ModShared %zu, ModVoice %zu bytes\n", sizeof (ModShared), sizeof (ModVoice));
}
int main() { envelopes(); lfos(); randomAndSteps(); matrix(); settingsRows(); together(); junk(); std::printf ("%d checks, %d failed\n", checks, fails); return fails != 0; }
