// Testudo's engine checks, no JUCE: testudo_test <part> (keys, swell, random [seed], takes, roof, hands, steps, surround, cpu, presets [outdir])
#include <memory>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include "TestudoRender.h"
using namespace tst;

static int fails = 0;
static void check (bool ok, const char* what, double got) { std::printf ("%s  %-72s %g\n", ok ? "pass" : "FAIL", what, got); if (! ok) ++fails; }
static std::vector<float> defaults() { std::vector<float> v; for (const auto& p : kParams) v.push_back (p.def); return v; }
static std::vector<float> preset (int i) { return sk::presetValues (presets()[(size_t) i], kParams, kNumParams); }
static std::uint32_t rs = 12345; static double R() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs / 4294967296.0; }
static double db (double x) { return 10.0 * std::log10 (x + 1e-14); }
static double run (Dsp& d, double sr, double s, double* top = nullptr) { double o[8], e = 0; const int n = (int) (s * sr); for (int i = 0; i < n; ++i) { d.process (0, 0, o); e += o[0] * o[0]; if (top) *top = std::max (*top, std::abs (o[0])); } return e / std::max (1, n); }
static void every (std::vector<float>& v, int what, float x) { for (int i = 0; i < kShields; ++i) v[(size_t) at (i, what)] = x; }
static std::unique_ptr<Dsp> make (double sr, const std::vector<float>& v, unsigned seed = 1) { auto d = std::make_unique<Dsp>(); d->prepare (sr); d->regenerate (seed); d->setParams (v.data()); return d; }

static void keys()
{
    int silent = 0; for (int note = 0; note < 128; ++note) { if (note == 41 || note == 42) continue; auto d = make (48000, preset (6)); d->midiEvent (1, 1, note, 100); if (db (run (*d, 48000, .15)) < -60) { ++silent; std::printf ("      quiet key %d\n", note); } } check (silent == 0, "every key but the roof's makes a sound", silent);
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (int key : { 48, 55, 72 })
    {   // the first mode of a hide, counted in cycles
        auto v = defaults(); every (v, oWall, hide); every (v, oWith, felt); every (v, oBend, 0); every (v, oRing, 100); every (v, oTune, 0); v[pSpot] = 0; v[pYard] = 0; v[pDrive] = 0; v[pVary] = 0; auto d = make (sr, v); d->midiEvent (1, 1, key, 60); run (*d, sr, 1.5);
        const auto k = keyOf (key); const double want = sizeDef (hide).f[k.shield] * std::pow (2.0, k.tune / 12.0), c = 1 - std::exp (-kTau * want * .8 / sr); double o[8], a = 0, b = 0, e = 0, was = 0, first = -1, last = -1; int cyc = 0; const int n = (int) sr;
        for (int i = 0; i < n; ++i) { d->process (0, 0, o); a += (o[0] - a) * c; b += (a - b) * c; e += (b - e) * c; if (was < 0 && e >= 0) { const double t = i - e / (e - was); if (first < 0) first = t; else ++cyc; last = t; } was = e; }
        const double cents = 1200 * std::log2 (cyc / ((last - first) / sr) / want); char s[90]; std::snprintf (s, sizeof s, "key %d at %.0f Hz is in tune (cents off)", key, sr); check (std::abs (cents) < 15, s, cents);
    }
    for (int p : { 1, 6, 11, 14, 9 }) { double e[4]; int q = 0; for (double sr : { 48000.0, 44100.0, 96000.0, 192000.0 }) { double s = 0; for (int h = 0; h < 10; ++h) { auto v = preset (p); v[pVary] = 0; auto d = make (sr, v, (unsigned) h + 1); d->event (Dsp::evStrike, (float) (h % 5), 1, 0); s += run (*d, sr, .4); } e[q++] = db (s / 10); } const double worst = std::max ({ std::abs (e[1] - e[0]), std::abs (e[2] - e[0]), std::abs (e[3] - e[0]) }); char s[90]; std::snprintf (s, sizeof s, "%s is as loud at 44.1, 96 and 192 kHz (worst dB)", presets()[(size_t) p].name); check (worst < 1.5, s, worst); }
}
static std::vector<float> randomPatch() { std::vector<float> v; for (const auto& p : kParams) v.push_back (p.kind ? (float) (int) (R() * (p.hi + 0.999)) : p.lo + (float) R() * (p.hi - p.lo)); v[pVolume] = 0; if (R() < .6) v[pShut] = 0; return v; }
static void random (int seed)
{
    rs = (std::uint32_t) seed * 7919u + 1u; int bad = 0, silent = 0, resets = 0, stuck = 0; const int N = 60;
    for (int q = 0; q < N; ++q)
    {
        const double sr = q % 4 == 0 ? 44100.0 : q % 4 == 1 ? 48000.0 : q % 4 == 2 ? 96000.0 : 192000.0; auto v = randomPatch(); auto d = make (sr, v, (unsigned) q + 1); d->setOutput (q % 3 == 0 ? sk::OutMode::surround71 : sk::OutMode::stereo, .3); double o[8], pk = 0;
        for (int i = 0; i < (int) (sr * 1.6); ++i)
        {
            if (i == 0) d->midiEvent (1, 1, 36 + (int) (R() * 5), 127);
            if (i == (int) (sr * .5)) d->midiEvent (1, 1, 24 + (int) (R() * 84), 1 + (int) (R() * 126));
            if (i == (int) (sr * .7)) d->midiEvent (4, 1, 1, (int) (R() * 127));
            if (i == (int) (sr * .8)) d->midiEvent (4, 1, 1, 0);
            if (i == (int) (sr * .9)) v = randomPatch();
            if (i == (int) (sr * 1.0)) d->midiEvent (1, 1, 24 + (int) (R() * 84), 100);
            if (i == (int) (sr * 1.2)) d->midiEvent (5, 1, (int) (R() * 16383), 0);
            if (i % 64 == 0) d->setParams (v.data());
            d->process (0, 0, o); for (double x : o) { if (! std::isfinite (x)) ++bad; pk = std::max (pk, std::abs (x)); } if (pk > .9501) ++bad;
        }
        if (pk < 3e-3) { ++silent; std::printf ("      quiet %d: peak %g\n", q, pk); }
        v[pYard] = 0; every (v, oRing, 20); d->setParams (v.data()); d->midiEvent (3, 1, 0, 0); for (int i = 0; i < (int) (sr * 25); ++i) { d->process (0, 0, o); if (! d->sounding()) break; } if (d->sounding()) { ++stuck; std::printf ("      still going %d\n", q); }
        resets += d->machine().resets;
    }
    check (bad == 0, "random walls: no bad samples, none over the ceiling", bad); check (silent == 0, "random walls: none silent", silent); check (stuck == 0, "random walls: all fall silent and sleep", stuck); check (resets == 0, "random walls: the model never ran away", resets);
}
constexpr int G = 48000;
static std::vector<double> hits (std::vector<float> v, int n, unsigned seed = 5, int block = 64)
{
    auto d = make (48000, v, seed); std::vector<double> a; double o[8];
    for (int h = 0; h < n; ++h) for (int i = 0; i < G; ++i) { if (i == 0) d->midiEvent (1, 1, 36, 110); if (i % block == 0) d->setParams (v.data()); d->process (0, 0, o); a.push_back (o[0] + .5 * o[1]); }
    return a;
}
static double apart (const std::vector<double>& a, int i, int j) { double m = 0, e = 0; for (int q = 0; q < G; ++q) { const double x = a[(size_t) (i * G + q)], d = x - a[(size_t) (j * G + q)]; m += d * d; e += x * x; } return db (m / e); }
static void takesTest()
{
    auto v = defaults(); v[pVary] = 60; v[pYard] = 0; auto a = hits (v, 12), b = hits (v, 12); double m = 0; for (size_t i = 0; i < a.size(); ++i) m = std::max (m, std::abs (a[i] - b[i])); check (m == 0, "the same seed plays the same takes", m);
    b = hits (v, 12, 5, 441); m = 0; for (size_t i = 0; i < a.size(); ++i) m = std::max (m, std::abs (a[i] - b[i])); check (m == 0, "the buffer size changes nothing", m);
    check (apart (a, 1, 4) > -12, "New each hit: hits differ (dB of the difference)", apart (a, 1, 4)); v[pTakes] = 2; a = hits (v, 12); check (apart (a, 1, 9) < -20 && apart (a, 1, 4) > -12, "Eight in turn: hit 2 is hit 10", apart (a, 1, 9)); v[pTakes] = 1; a = hits (v, 12); check (apart (a, 1, 4) < -20, "The same: hits match", apart (a, 1, 4));
    auto x = make (48000, v, 9), y = make (48000, v, 9); x->midiEvent (1, 1, 38, 90); run (*x, 48000, .5); *x = *y; x->setParams (v.data()); x->midiEvent (1, 1, 38, 90); y->midiEvent (1, 1, 38, 90); double o[8], q[8]; m = 0; for (int i = 0; i < 24000; ++i) { x->process (0, 0, o); y->process (0, 0, q); m = std::max (m, std::abs (o[0] - q[0])); } check (m == 0, "a restart (Lock random) plays like new", m);
}
static void roof()
{
    for (int p : { 11, 13, 14, 6, 4 })
    {
        auto v = preset (p); v[pShut] = 0; v[pYard] = 60; v[pYardTime] = 3;
        auto fall = [&] (auto&& how, double after = .1) { auto d = make (48000, v); d->midiEvent (1, 1, 39, 120); run (*d, 48000, .12); const double a = db (run (*d, 48000, .03)); how (*d); run (*d, 48000, after); return a - db (run (*d, 48000, .03)); };
        const double c0 = fall ([] (Dsp&) {}), c1 = fall ([] (Dsp& d) { d.midiEvent (1, 1, 41, 100); }), c2 = fall ([] (Dsp& d) { d.midiEvent (4, 1, 1, 127); }), c3 = fall ([] (Dsp& d) { d.event (Dsp::evDrop, 0, 0, 0); }), c4 = fall ([] (Dsp& d) { d.midiEvent (1, 1, 42, 100); });
        std::printf ("      %-12s dB lost in 0.1 s: open %.0f, key 41 %.0f, mod wheel %.0f, window %.0f, key 42 %.0f\n", presets()[(size_t) p].name, c0, c1, c2, c3, c4); check (std::min ({ c1, c2, c3, c4 }) > 60 && c0 < 40, "the roof cuts it off, the yard too (dB)", std::min ({ c1, c2, c3, c4 }));
    }
    {   auto v = preset (11); auto d = make (48000, v); d->midiEvent (1, 1, 42, 100); d->midiEvent (1, 1, 39, 120); run (*d, 48000, .05); const double under = db (run (*d, 48000, .1)); d->midiEvent (2, 1, 42, 0); d->midiEvent (1, 1, 39, 120); const double open = db (run (*d, 48000, .1)); check (under < -80 && open > -40, "held shut nothing is heard; let go, it opens", under);
        d->midiEvent (1, 1, 41, 100); run (*d, 48000, .2); d->midiEvent (1, 1, 39, 120); const double again = db (run (*d, 48000, .1)); check (again > -40, "a hit throws a fallen roof open", again); }
    for (float s : { 30.0f, 60.0f, 90.0f }) { auto v = preset (11); v[pShut] = s; v[pVary] = 0; auto d = make (48000, v); d->midiEvent (1, 1, 39, 127); double o[8]; int last = 0; for (int i = 0; i < 48000 * 3; ++i) { d->process (0, 0, o); if (std::abs (o[0]) > 1e-3) last = i; } const double want = shutSec (s / 100.0), got = last / 48000.0; char t[90]; std::snprintf (t, sizeof t, "Shut %.0f falls after %.0f ms (ms late)", s, want * 1000); check (got > want && got < want + .05, t, 1000 * (got - want)); }
}
static void handsTest()
{
    auto lands = [] (float n, float spread, std::vector<double>& t) { auto v = defaults(); every (v, oHands, n); every (v, oSpread, spread); v[pVary] = 0; auto d = make (48000, v); d->midiEvent (1, 1, 36, 127); double o[8]; std::uint32_t seen = 0; for (int i = 0; i < 48000 * 2; ++i) { d->process (0, 0, o); const auto& tr = d->motionTrace(); for (; seen != tr.evAt.load(); ++seen) if (tr.evKind[seen % Trace::kEvents].load() == evLand) t.push_back (i / 48.0); } };
    std::vector<double> t; lands (1, 50, t); check (t.size() == 1 && t[0] == 0, "one hand lands on the sample it is struck", t.empty() ? -1 : t[0]);
    t.clear(); lands (12, 100, t); double worst = 0; for (double x : t) worst = std::max (worst, x); check (t.size() == 12 && worst <= 140.1 && t[0] == 0, "twelve in a crowd land inside 140 ms", worst);
    t.clear(); lands (6, -100, t); worst = 0; for (size_t i = 0; i < t.size(); ++i) worst = std::max (worst, std::abs (t[i] - 110.0 * (double) i)); check (t.size() == 6 && worst < .1, "six in order land 110 ms apart", worst);
    t.clear(); { auto v = defaults(); auto d = make (48000, v); d->midiEvent (1, 1, 43, 127); double o[8]; for (int i = 0; i < 24000; ++i) d->process (0, 0, o); int n = 0; const auto& tr = d->motionTrace(); for (std::uint32_t i = 0; i < tr.evAt.load(); ++i) n += tr.evKind[i].load() == evLand; check (n == 1, "keys 43 to 47 strike with one hand", n); }
}
static void steps()
{
    // a pattern is the same as the MIDI notes it stands for
    auto v = preset (6); double worst = 0; auto a = make (48000, v, 3), b = make (48000, v, 3); auto& p = a->pattern(); for (int i = 0; i < 16; i += 2) { const int c = sk::steps::Pattern::cell (i / 2 % 5, i); p.on[c] = 1; p.velocity[c] = (std::uint8_t) (60 + 4 * i); }
    double o[8], q[8]; const double bpm = 125, per = bpm / 60 / 48000; int next = 0;
    for (int i = 0; i < 48000 * 4; ++i)
    {
        if (i % 256 == 0) { a->setTransport (bpm, i * per, true); b->setTransport (bpm, i * per, false); }
        if (i == (int) std::ceil (next * .25 / per - .01)) { const int s = next % 16; for (int l = 0; l < 5; ++l) if (const int q0 = sk::steps::Pattern::cell (l, s); p.on[q0]) b->midiEvent (1, 1, 36 + l, p.velocity[q0]); ++next; }
        a->process (0, 0, o); b->process (0, 0, q); worst = std::max (worst, std::abs (o[0] - q[0]));
    }
    check (worst == 0, "a pattern plays exactly what its MIDI notes play", worst); auto c = make (48000, v); c->loadExtra (a->saveExtra()); check (c->saveExtra() == a->saveExtra() && c->pattern().on[sk::steps::Pattern::cell (2, 4)] == 1, "it is saved with the project", (double) a->saveExtra().size());
    auto e = make (48000, v); e->setTransport (120, 0, true); double top = 0; run (*e, 48000, 1, &top); check (top == 0, "an empty pattern plays nothing", top);
    {   // Shut crash: a roof that falls on steps of its own
        auto w = preset (13); auto d = make (48000, w); showOff (d->pattern(), 13); d->setTransport (104, 0, true); double r[8]; std::vector<double> x; for (int i = 0; i < 60000; ++i) { if (i % 256 == 0) d->setTransport (104, i * 104.0 / 60 / 48000, true); d->process (0, 0, r); x.push_back (r[0]); }
        auto lv = [&] (double s, double len) { double m = 0; const int n0 = (int) (s * 48000), n = (int) (len * 48000); for (int i = n0; i < n0 + n; ++i) m += x[(size_t) i] * x[(size_t) i]; return db (m / n); }; const double st = 60.0 / 104 / 4; check (lv (1.6 * st, .03) > -40 && lv (2.7 * st, .03) < -80 && lv (6.2 * st, .03) > -40, "a marked step without a hand drops the roof, the next hit opens it", lv (2.7 * st, .03)); }
}
static void surround()
{
    for (int p : { 0, 4, 11 }) for (int f = 0; f < 3; ++f)
    {
        double e[8] {}, mono = 0; int nc = render::channelsOf (f); size_t n = 0;
        for (int sh = 0; sh < 5; ++sh) for (int t = 0; t < 4; ++t) { render::Job j; j.params = preset (p); j.shield = sh; j.format = f; auto a = render::take (j, t); n += a.size() / (size_t) nc; for (size_t i = 0; i < a.size() / (size_t) nc; ++i) { for (int c = 0; c < nc; ++c) { const double x = a[i * (size_t) nc + (size_t) c]; e[c] += x * x; } const double m = .5 * (a[i * (size_t) nc] + a[i * (size_t) nc + 1]); mono += m * m; } }
        std::printf ("      %-12s %-7s", presets()[(size_t) p].name, f == 0 ? "stereo" : f == 1 ? "5.1" : "7.1"); for (int c = 0; c < nc; ++c) std::printf (" %6.1f", db (e[c] / (double) n)); std::printf ("  dB, mono %.1f\n", db (mono / (double) n));
        if (p) check (std::abs (db (e[0]) - db (e[1])) < 2.5, "left and right are about as loud, over the five shields (dB apart)", db (e[0]) - db (e[1])); check (db (mono) > db (std::max (e[0], e[1])) - 4.5, "nothing is lost in mono (dB)", db (mono) - db (e[0])); bool all = true; for (int c = 0; c < nc; ++c) all = all && e[c] > 0; check (all, "every speaker is used", nc);
    }
}
static void cpu()
{
    for (double sr : { 48000.0, 96000.0 }) for (int p : { 0, 3, 6, 11, 14 })
    {
        auto v = preset (p); auto d = make (sr, v); double o[8]; const auto t0 = std::chrono::steady_clock::now(); const double S = 4; for (int i = 0; i < (int) (S * sr); ++i) { if (i % (int) (.144 * sr) == 0) d->midiEvent (1, 1, 36 + i / (int) (.144 * sr) % 5, 110); if (i % 128 == 0) d->setParams (v.data()); d->process (0, 0, o); }
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); char b[100]; std::snprintf (b, sizeof b, "%s, a hit every 1/16, at %.0f kHz (%% of one core)", presets()[(size_t) p].name, sr / 1000); check (100 * s / S < 40, b, 100 * s / S);
    }
    auto v = defaults(); auto d = make (48000, v); double o[8]; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 48000 * 20; ++i) d->process (0, 0, o); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); check (100 * s / 20 < .5, "waiting for a note (% of one core)", 100 * s / 20);
}
// the swell: how it grows, how fast the hands come, what ends it
static void swells()
{
    struct Got { std::vector<double> at, how; };
    auto play = [] (int kind, float time, float speed, double sr, double held, int how = 0)
    {   // how 0: a key; 1: the window; 2: a step, then the roof; 3: a key, then the roof's key
        auto v = defaults(); every (v, oWall, hide); every (v, oHands, 1); v[pVary] = 0; v[pSwell] = (float) kind; v[pSwellTime] = time; v[pSwellSpeed] = speed; auto d = make (sr, v, 7); Got g; double o[8]; std::uint32_t seen = 0; const int off = (int) (held * sr);
        if (how == 2) { auto& p = d->pattern(); p.on[64] = 1; p.velocity[64] = 127; p.mark[8] = 1; }
        for (int i = 0; i < (int) (sr * (held + 1.5)); ++i)
        {
            if (how == 2 && i % 256 == 0) d->setTransport (120, i * 2.0 / sr, i * 2.0 / sr < 3.9);
            if (i == 0 && (how == 0 || how == 3)) d->midiEvent (1, 1, 38, 127); if (i == 0 && how == 1) d->event (Dsp::evPress, 2, 1, 0);
            if (i == off) { if (how == 0) d->midiEvent (2, 1, 38, 0); if (how == 1) d->event (Dsp::evRelease, 0, 0, 0); if (how == 3) d->midiEvent (1, 1, 41, 100); }
            d->process (0, 0, o); const auto& t = d->motionTrace(); for (; seen < t.evAt.load(); ++seen) if (t.evKind[seen % 128].load() == evStruck) { g.at.push_back (i / sr); g.how.push_back (t.evValue[seen % 128].load()); }
        }
        return g;
    };
    char s[100]; for (int how = 0; how < 4; ++how) { const double held = how == 2 ? 1.0 : 1.5; const auto g = play (1, 1.0f, 20, 48000, held, how); bool up = true; for (size_t i = 1; i < g.how.size() && g.at[i] < .95; ++i) if (g.how[i] < g.how[i - 1] - .22) up = false;
        static const char* const n[4] = { "a key", "the window", "a step until the roof", "a key until the roof" }; const double rate = (double) g.at.size() / held; std::snprintf (s, sizeof s, "%s: 20 a second, growing (hands a second)", n[how]); check (rate > 18 && rate < 22 && up && g.how.front() < .15 && g.how.back() > .85, s, rate); std::snprintf (s, sizeof s, "%s: it ends when it is let go (last hand, s)", n[how]); check (g.at.back() < held + .002, s, g.at.back()); }
    { const auto g = play (3, 1.0f, 12, 48000, 3); check (g.how.front() > .95 && g.at.back() < 1.0 && g.how.back() < .3, "fading: it dies away by itself (last hand, s)", g.at.back()); }
    { const auto a = play (2, 1.0f, 30, 44100, 2), b = play (2, 1.0f, 30, 192000, 2); double off = a.at.size() == b.at.size() ? 0 : 9; for (size_t i = 0; i < std::min (a.at.size(), b.at.size()); ++i) off = std::max (off, std::abs (a.at[i] - b.at[i])); check (off < .002, "the same hands at 44.1 and 192 kHz (s apart)", off); }
    { const auto g = play (0, 1.0f, 30, 48000, 2); check (g.at.size() == 1, "off: a held key is one hit", (double) g.at.size()); }
    { auto v = preset (25); v[pSwellSpeed] = 40; auto d = make (48000, v); for (int k = 36; k <= 40; ++k) d->midiEvent (1, 1, k, 127); const auto t0 = std::chrono::steady_clock::now(); double top = 0; run (*d, 48000, 4, &top); const double c = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() * 25; check (c < 40 && top > .1 && top < .951, "five shields held at 40 a second (% of one core)", c); }
    { render::Job j; j.params = preset (24); j.shield = 3; const auto a = render::take (j, 0); check (a.size() > 2 * 48000 * 2 && a.size() < 19 * 48000 * 2, "a rendered take holds the whole swell (s)", (double) a.size() / 96000); }
}
static void presetTest (const char* dir)
{
    check ((int) presets().size() == kNumPresets, "presets", (double) presets().size()); { double off = 0; const auto d = defaults(); for (int i = 0; i < kShields; ++i) for (int w = 0; w < kNumOne; ++w) off = std::max (off, std::abs ((double) d[(size_t) at (i, w)] - valueOf (made()[0].one[i], w))); const auto& q = made()[0].all; for (auto s : { std::pair<int, float> { pSpot, q.spot }, { pSmooth, q.smooth }, { pDrive, q.drive }, { pShut, q.shut }, { pYard, q.yard }, { pYardTime, q.yardT }, { pVolume, q.volume }, { pWidth, q.width } }) off = std::max (off, std::abs ((double) d[(size_t) s.first] - s.second)); check (off < 1e-4, "the controls start at the first preset", off); }
    for (int i = 0; i < kNumPresets; ++i)
    {   // one bar of the preset's own pattern at 104, and the volume that would bring it to the level of the others
        auto v = preset (i); auto d = make (48000, v); showOff (d->pattern(), i); const int bar = (int) std::lround (48000 * 60.0 / 104 * 4), n = bar + 38400; std::vector<float> a; double o[8], pk = 0, best = 0, s = 0; const int W = 2400; std::vector<double> q;
        for (int k = 0; k < n; ++k) { if (k % 256 == 0) d->setTransport (104, k * 104.0 / 60 / 48000, k < bar); d->process (0, 0, o); a.push_back ((float) o[0]); a.push_back ((float) o[1]); pk = std::max (pk, std::max (std::abs (o[0]), std::abs (o[1]))); q.push_back (.5 * (o[0] * o[0] + o[1] * o[1])); s += q.back() - (k >= W ? q[(size_t) (k - W)] : 0.0); best = std::max (best, s / W); }
        const double rms = std::sqrt (best), want = std::min (.23 / rms, .84 / pk), now = v[pVolume], to = now + 20 * std::log10 (want); std::printf ("%2d %-15s peak %.2f  loudest 50 ms %.3f  volume %5.1f, would be level at %5.1f\n", i + 1, presets()[(size_t) i].name, pk, rms, now, to); if (pk < .3 || std::abs (to - now) > 1.5) { ++fails; std::printf ("FAIL level\n"); }
        if (dir != nullptr) { char f[300]; std::snprintf (f, sizeof f, "%s/%02d.f32", dir, i + 1); if (FILE* w = std::fopen (f, "wb")) { std::fwrite (a.data(), 4, a.size(), w); std::fclose (w); } }
    }
}
// every preset's own pattern: something plays, every value in range, and it comes back from the saved text
static void patterns()
{
    int silent = 0, out = 0, lost = 0; auto d = std::make_unique<Dsp>(), e = std::make_unique<Dsp>(); auto& p = d->pattern(); auto& q = e->pattern();
    for (int i = 0; i < kNumPresets; ++i)
    {
        showOff (p, i); if (p.empty()) ++silent;
        const int n = p.length.load(); if (n < 1 || n > sk::steps::kMax || p.note.load() < 0 || p.note.load() > 127 || p.swing.load() < 0 || p.swing.load() > 100) ++out;
        for (int c = 0; c < sk::steps::kCells; ++c) if (p.velocity[c] < 1 || p.velocity[c] > 127 || p.row[c] >= p.rows() || p.chance[c] > 100 || p.repeats[c] < 1 || p.repeats[c] > sk::steps::kRepeats) ++out;
        const auto s = p.save(); if (! q.load (s) || q.save() != s) ++lost;
    }
    check (silent == 0, "every preset's pattern has a step on", silent); check (out == 0, "every preset's pattern is in range", out); check (lost == 0, "every preset's pattern survives saving and loading", lost);
}
int main (int argc, char** argv)
{
    const std::string p = argc > 1 ? argv[1] : "all"; const bool all = p == "all";
    if (all || p == "keys") keys(); if (all || p == "swell") swells(); if (all || p == "random") random (argc > 2 ? std::atoi (argv[2]) : 1); if (all || p == "takes") takesTest(); if (all || p == "roof") roof(); if (all || p == "hands") handsTest(); if (all || p == "steps") steps(); if (all || p == "surround") surround(); if (all || p == "cpu") cpu(); if (all || p == "presets") presetTest (argc > 2 ? argv[2] : nullptr);
    if (argc < 2 || std::string (argv[1]) == "all" || std::string (argv[1]) == "patterns") patterns();
    std::printf ("%s: %d failed\n", p.c_str(), fails); return fails ? 1 : 0;
}
