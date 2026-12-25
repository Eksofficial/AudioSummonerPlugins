// Caltrop's engine checks, no JUCE: caltrop_test <part> (keys, random, takes, lid, rolls, steps, surround, cpu, volts, hex, presets [outdir])
#include <memory>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include "CaltropRender.h"
using namespace clt;

static int fails = 0;
static void check (bool ok, const char* what, double got) { std::printf ("%s  %-72s %g\n", ok ? "pass" : "FAIL", what, got); if (! ok) ++fails; }
static std::vector<float> defaults() { std::vector<float> v; for (const auto& p : kParams) v.push_back (p.def); return v; }
static std::vector<float> preset (int i) { return sk::presetValues (presets()[(size_t) i], kParams, kNumParams); }
static std::uint32_t rs = 12345; static double R() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs / 4294967296.0; }
static double db (double x) { return 10.0 * std::log10 (x + 1e-14); }
static double run (Dsp& d, double sr, double s, double* top = nullptr) { double o[8], e = 0; const int n = (int) (s * sr); for (int i = 0; i < n; ++i) { d.process (0, 0, o); e += o[0] * o[0]; if (top) *top = std::max (*top, std::abs (o[0])); } return e / std::max (1, n); }

static void keys()
{
    int silent = 0; for (int note = 0; note < 128; ++note) { Dsp d; d.prepare (48000); auto v = preset (9); d.setParams (v.data()); if (note == 36 || note == 47) run (d, 48000, .01); d.midiEvent (1, 1, note, 100); if (db (run (d, 48000, .15)) < -60) { ++silent; std::printf ("      quiet key %d\n", note); } }
    check (silent == 0, "every key makes a sound", silent);
    // tuning: the first mode of the skin
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (int key : { 72, 79 })
    {
        Dsp d; d.prepare (sr); auto v = defaults(); v[pBend] = 0; v[pThings] = 0; v[pRing] = 100; v[pYard] = 0; v[pBody] = 100; v[pSpot] = 0; v[pTip] = 0; v[pGap] = 100; d.setParams (v.data()); d.midiEvent (1, 1, key, 127); run (d, sr, 1.0);
        double o[8], lp = 0, l2 = 0, was = 0, first = -1, last = -1; int cyc = 0; const int n = (int) sr; for (int i = 0; i < n; ++i) { d.process (0, 0, o); lp += (o[0] - lp) * (1 - std::exp (-kTau * 150 / sr)); l2 += (lp - l2) * (1 - std::exp (-kTau * 150 / sr)); if (was < 0 && l2 >= 0) { const double at = i - l2 / (l2 - was); if (first < 0) first = at; else ++cyc; last = at; } was = l2; }
        const double f = cyc / ((last - first) / sr), want = 182.0 * std::pow (2.0, (key - 72) / 12.0), c = 1200 * std::log2 (f / want); char s[90]; std::snprintf (s, sizeof s, "key %d at %.0f Hz is in tune (cents off)", key, sr); check (std::abs (c) < 12, s, c);
    }
    // the same sound at every rate
    for (int p : { 0, 8, 10, 15, 2 }) { double e[4]; int q = 0; for (double sr : { 48000.0, 44100.0, 96000.0, 192000.0 }) { double s = 0; for (int h = 0; h < 8; ++h) { Dsp d; d.prepare (sr); d.regenerate ((unsigned) h + 1); auto v = preset (p); d.setParams (v.data()); d.event (Dsp::evStrike, (float) presetExtra (p).pad, 1, 0); s += run (d, sr, .4); } e[q++] = db (s / 8); } const double worst = std::max ({ std::abs (e[1] - e[0]), std::abs (e[2] - e[0]), std::abs (e[3] - e[0]) }); char s[90]; std::snprintf (s, sizeof s, "%s is as loud at 44.1, 96 and 192 kHz (worst dB)", presets()[(size_t) p].name); check (worst < 2, s, worst); }
}
static std::vector<float> randomPatch() { std::vector<float> v; for (const auto& p : kParams) v.push_back (p.kind ? (float) (int) (R() * (p.hi + 0.999)) : p.lo + (float) R() * (p.hi - p.lo)); v[pVolume] = 0; if (R() < .5) v[pRoll] = 0; return v; }
static void random (int seed)
{
    rs = (std::uint32_t) seed * 7919u + 1u; int bad = 0, silent = 0, resets = 0, stuck = 0; const int N = 240;
    for (int q = 0; q < N; ++q)
    {
        const double sr = q % 4 == 0 ? 44100.0 : q % 4 == 1 ? 48000.0 : q % 4 == 2 ? 96000.0 : 192000.0; Dsp d; d.prepare (sr); d.setOutput (q % 3 == 0 ? sk::OutMode::surround71 : sk::OutMode::stereo, .3); d.regenerate ((unsigned) q + 1); auto v = randomPatch(), w = v; d.setParams (v.data());
        double o[8], pk = 0; const int n1 = 36 + (int) (R() * 60);
        for (int i = 0; i < (int) (sr * 1.6); ++i)
        {
            if (i == 0) d.midiEvent (1, 1, n1, 127);
            if (i == (int) (sr * .5)) d.midiEvent (1, 1, 24 + (int) (R() * 84), 1 + (int) (R() * 126));
            if (i == (int) (sr * .7)) d.midiEvent (4, 1, 1, (int) (R() * 127));
            if (i == (int) (sr * .9)) v = randomPatch();
            if (i == (int) (sr * 1.0)) d.midiEvent (1, 1, 24 + (int) (R() * 84), 100);
            if (i == (int) (sr * 1.3)) d.midiEvent (3, 1, 0, 0);
            if (i % 64 == 0) d.setParams (v.data());
            d.process (0, 0, o); for (double x : o) { if (! std::isfinite (x)) ++bad; pk = std::max (pk, std::abs (x)); } if (pk > .9501) ++bad;
        }
        if (pk < 3e-3) { ++silent; std::printf ("      quiet %d: under %g things %g tip %g tune %g pad %d peak %g\n", q, w[pUnder], w[pThings], w[pTip], w[pTune], padOf (n1).how, pk); }
        v[pYard] = 0; d.setParams (v.data()); for (int i = 0; i < (int) (sr * 20); ++i) { d.process (0, 0, o); if (! d.sounding()) break; } if (d.sounding()) { ++stuck; std::printf ("      still going %d: under %g ring %g rattle %g\n", q, v[pUnder], v[pRing], d.machine().rattle()); }
        resets += d.machine().resets;
    }
    check (bad == 0, "random patches: no bad samples, none over the ceiling", bad); check (silent == 0, "random patches: none silent", silent); check (stuck == 0, "random patches: all fall silent and sleep", stuck); check (resets == 0, "random patches: the model never ran away", resets);
}
constexpr int G = 48000;
static std::vector<double> hits (std::vector<float> v, int n, unsigned seed = 5, int block = 64)
{
    Dsp d; d.prepare (48000); d.regenerate (seed); d.setParams (v.data()); std::vector<double> a; double o[8];
    for (int h = 0; h < n; ++h) for (int i = 0; i < G; ++i) { if (i == 0) d.midiEvent (1, 1, 38, 110); if (i % block == 0) d.setParams (v.data()); d.process (0, 0, o); a.push_back (o[0] + .5 * o[1]); }
    return a;
}
static double apart (const std::vector<double>& a, int i, int j) { double m = 0, e = 0; for (int q = 0; q < G; ++q) { const double x = a[(size_t) (i * G + q)], d = x - a[(size_t) (j * G + q)]; m += d * d; e += x * x; } return db (m / e); }
static void takesTest()
{
    auto v = defaults(); v[pVary] = 60; v[pYard] = 0; auto a = hits (v, 12), b = hits (v, 12); double m = 0; for (size_t i = 0; i < a.size(); ++i) m = std::max (m, std::abs (a[i] - b[i])); check (m == 0, "the same seed plays the same takes", m);
    b = hits (v, 12, 5, 441); m = 0; for (size_t i = 0; i < a.size(); ++i) m = std::max (m, std::abs (a[i] - b[i])); check (m == 0, "the buffer size changes nothing", m);
    check (apart (a, 1, 4) > -12, "New each hit: hits differ (dB of the difference)", apart (a, 1, 4)); v[pTakes] = 2; a = hits (v, 12); check (apart (a, 1, 9) < -20 && apart (a, 1, 4) > -12, "Eight in turn: hit 2 is hit 10", apart (a, 1, 9)); v[pTakes] = 1; a = hits (v, 12); check (apart (a, 1, 4) < -20, "The same: hits match", apart (a, 1, 4));
    Dsp x, y; for (Dsp* d : { &x, &y }) { d->prepare (48000); d->regenerate (9); d->setParams (v.data()); } x.midiEvent (1, 1, 38, 90); run (x, 48000, .5); x = y; x.setParams (v.data()); x.midiEvent (1, 1, 38, 90); y.midiEvent (1, 1, 38, 90); double o[8], q[8]; m = 0; for (int i = 0; i < 24000; ++i) { x.process (0, 0, o); y.process (0, 0, q); m = std::max (m, std::abs (o[0] - q[0])); } check (m == 0, "a restart (Lock random) plays like new", m);
}
static void lid()
{
    for (int p : { 8, 9, 10, 11, 12 })
    {
        auto v = preset (p); v[pYard] = 0; auto level = [&] (int key, double from, double len) { Dsp d; d.prepare (48000); d.setParams (v.data()); d.midiEvent (1, 1, key, 110); run (d, 48000, from); return db (run (d, 48000, len)); };
        const double s = level (42, .15, .05), h = level (41, .15, .05), o = level (46, .15, .05); std::printf ("      %-12s 150 ms after the hit: shut %.0f, half %.0f, open %.0f dB\n", presets()[(size_t) p].name, s, h, o); check (o > s + 10 && h > s + 8, "open and half open ring on, shut is short (dB)", o - s);
        auto choke = [&] (auto&& how) { Dsp d; d.prepare (48000); d.setParams (v.data()); d.midiEvent (1, 1, 46, 110); run (d, 48000, .12); const double a = db (run (d, 48000, .03)); how (d); run (d, 48000, .1); return a - db (run (d, 48000, .03)); };
        const double c1 = choke ([] (Dsp& d) { d.midiEvent (1, 1, 44, 100); }), c2 = choke ([] (Dsp& d) { d.midiEvent (4, 1, 4, 127); }), c3 = choke ([] (Dsp& d) { d.event (Dsp::evLid, -1, 0, 0); }), c0 = choke ([] (Dsp&) {});
        check (c1 > 18 && c1 > c0 + 8, "the foot chokes it (dB in 0.1 s)", c1); check (c2 > 18, "so does a pedal on CC 4", c2); check (c3 > 18, "and the lever", c3);
    }
}
static void rolls()
{
    auto count = [] (int roll, int rate, double bpm, double hold, double secs) { Dsp d; d.prepare (48000); d.setTransport (bpm, 0, true); auto v = defaults(); v[pRoll] = (float) roll; v[pRate] = (float) rate; v[pVary] = 0; d.setParams (v.data()); d.midiEvent (1, 1, 38, 110); run (d, 48000, hold); d.midiEvent (2, 1, 38, 0); run (d, 48000, secs - hold); return (int) d.motionTrace().evAt.load(); };
    check (count (0, 3, 120, .1, 1) == 1, "Off: one hit", count (0, 3, 120, .1, 1)); check (count (1, 3, 120, .1, 1) == 2, "Flam: two", count (1, 3, 120, .1, 1)); check (count (2, 3, 120, .1, 1) == 3, "Drag: three", count (2, 3, 120, .1, 1));
    check (count (4, 3, 120, .99, 2) == 8, "Ratchet 1/16 at 120: eight in a second, then it stops with the key", count (4, 3, 120, .99, 2)); check (count (4, 5, 140, 59.9 / 140 * 4, 3) == 32, "Ratchet 1/32 at 140: thirty-two in a bar", count (4, 5, 140, 59.9 / 140 * 4, 3)); check (count (3, 1, 120, .1, 2) > 8, "Bounce: a falling stick", count (3, 1, 120, .1, 2));
    Dsp d; d.prepare (48000); auto v = preset (15); d.setParams (v.data()); d.midiEvent (1, 1, 38, 110); run (d, 48000, 2.0); const double on = db (run (d, 48000, .5)); d.midiEvent (2, 1, 38, 0); run (d, 48000, .5); const double off = db (run (d, 48000, .1)); check (on > -40 && off < on - 30, "Shake: goes on while the key is down, then stops", on - off);
}
static void steps()
{
    // a pattern is the same as the MIDI notes it stands for; the ring on a step opens the lid
    auto v = preset (8); double worst = 0; int opened = 0; Dsp a, b;
    for (Dsp* d : { &a, &b }) { d->prepare (48000); d->regenerate (3); d->setParams (v.data()); }
    auto& p = a.pattern(); p.note = 42; for (int i = 0; i < 16; i += 2) { p.on[i] = 1; p.velocity[i] = (std::uint8_t) (60 + 4 * i); } p.mark[6] = 1;
    double o[8], q[8]; const double bpm = 125, per = bpm / 60 / 48000; int next = 0;
    for (int i = 0; i < 48000 * 4; ++i)
    {
        if (i % 256 == 0) { a.setTransport (bpm, i * per, true); b.setTransport (bpm, i * per, false); }
        if (i == (int) std::ceil (next * .25 / per - .01)) { const int s = next % 16; if (p.on[s]) { b.midiEvent (1, 1, p.mark[s] ? 46 : 42, p.velocity[s]); if (p.mark[s]) ++opened; } ++next; }
        a.process (0, 0, o); b.process (0, 0, q); worst = std::max (worst, std::abs (o[0] - q[0]));
    }
    check (worst == 0 && opened > 0, "a pattern plays exactly what its MIDI notes play", worst); Dsp c; c.loadExtra (a.saveExtra()); check (c.saveExtra() == a.saveExtra() && c.pattern().mark[6] == 1, "it is saved with the project", (double) a.saveExtra().size());
    Dsp e; e.prepare (48000); e.setParams (v.data()); e.setTransport (120, 0, true); double top = 0; run (e, 48000, 1, &top); check (top == 0, "an empty pattern plays nothing", top);
}
static void surround()
{
    for (int p : { 0, 8, 15 }) for (int f = 0; f < 3; ++f)
    {
        double e[8] {}, mono = 0; render::Job j; j.params = preset (p); j.pad = presetExtra (p).pad; j.hold = .5; j.format = f; j.takes = 1; auto a = render::take (j, 0); const int nc = render::channelsOf (f); const size_t n = a.size() / (size_t) nc;
        for (size_t i = 0; i < n; ++i) { for (int c = 0; c < nc; ++c) { const double x = a[i * (size_t) nc + (size_t) c]; e[c] += x * x; } const double m = .5 * (a[i * (size_t) nc] + a[i * (size_t) nc + 1]); mono += m * m; }
        std::printf ("      %-12s %-7s", presets()[(size_t) p].name, f == 0 ? "stereo" : f == 1 ? "5.1" : "7.1"); for (int c = 0; c < nc; ++c) std::printf (" %6.1f", db (e[c] / (double) n)); std::printf ("  dB, mono %.1f, %.2f s\n", db (mono / (double) n), (double) n / 48000);
        check (std::abs (db (e[0]) - db (e[1])) < 1.5, "left and right are equally loud (dB apart)", db (e[0]) - db (e[1])); check (db (mono) > db (e[0]) - 3.0, "nothing is lost in mono (dB)", db (mono) - db (e[0])); bool all = true; for (int c = 0; c < nc; ++c) all = all && e[c] > 0; check (all, "every speaker is used", nc);
    }
}
static void cpu()
{
    for (double sr : { 48000.0, 96000.0 }) for (int p : { 0, 8, 9, 13, 20 })
    {
        Dsp d; d.prepare (sr); auto v = preset (p); d.setParams (v.data()); double o[8]; const auto t0 = std::chrono::steady_clock::now(); const double S = 5; for (int i = 0; i < (int) (S * sr); ++i) { if (i % (int) (.12 * sr) == 0) d.midiEvent (1, 1, i % (int) (.48 * sr) ? 42 : 46, 110); if (i % 128 == 0) d.setParams (v.data()); d.process (0, 0, o); }
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); char b[100]; std::snprintf (b, sizeof b, "%s at %.0f kHz (%% of one core)", presets()[(size_t) p].name, sr / 1000); check (100 * s / S < 30, b, 100 * s / S);
    }
    Dsp d; d.prepare (48000); auto v = defaults(); d.setParams (v.data()); double o[8]; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 48000 * 20; ++i) d.process (0, 0, o); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); check (100 * s / 20 < .5, "waiting for a note (% of one core)", 100 * s / 20);
}
static void presetTest (const char* dir)
{
    check ((int) presets().size() == kNumPresets, "presets", (double) presets().size());
    for (int i = 0; i < kNumPresets; ++i)
    {
        const auto x = presetExtra (i); render::Job j; j.params = preset (i); j.pad = x.pad; j.bpm = 104; j.hold = render::holdFor (j.params.data(), j.bpm); auto a = render::take (j, 0);
        double pk = 0, l = 0, best = 0, s = 0; const int W = 4800; std::vector<double> q; for (size_t k = 0; k + 1 < a.size(); k += 2) { const double m = .5 * (a[k] + a[k + 1]); pk = std::max (pk, std::max (std::abs ((double) a[k]), std::abs ((double) a[k + 1]))); l += (m - l) * .0104; const double y = m - .6 * l; q.push_back (y * y); s += y * y - (q.size() > (size_t) W ? q[q.size() - 1 - (size_t) W] : 0.0); best = std::max (best, s / W); }
        std::printf ("%2d %-15s %5.2f s  peak %.2f  loudness %6.1f\n", i + 1, presets()[(size_t) i].name, (double) q.size() / 48000, pk, db (best)); if (! (pk > .15)) { ++fails; std::printf ("FAIL quiet\n"); }
        if (dir != nullptr) { char f[300]; std::snprintf (f, sizeof f, "%s/%02d.f32", dir, i + 1); if (FILE* o = std::fopen (f, "wb")) { std::fwrite (a.data(), 4, a.size(), o); std::fclose (o); } }
    }
}
// the seven circuits: tune, seeds, rates, dials, lid
static double pitchOf (const std::vector<double>& a, double sr, double lo, double hi)
{
    double best = -1, at = 0; for (double f = lo; f < hi; f *= 1.0012) { double c = 0, s = 0; for (size_t i = 0; i < a.size(); ++i) { const double w = .5 - .5 * std::cos (kTau * (double) i / (double) a.size()), t = kTau * f * (double) i / sr; c += w * a[i] * std::cos (t); s += w * a[i] * std::sin (t); } const double e = c * c + s * s; if (e > best) { best = e; at = f; } } return at;
}
static double bright (const std::vector<double>& a) { double d = 0, e = 1e-12; for (size_t i = 1; i < a.size(); ++i) { const double x = a[i] - a[i - 1]; d += x * x; e += a[i] * a[i]; } return std::sqrt (d / e); }
static void volts()
{
    auto play = [] (std::vector<float> v, double sr, int key, double secs, unsigned seed = 3) { Dsp d; d.prepare (sr); d.regenerate (seed); d.setParams (v.data()); d.midiEvent (1, 1, key, 110); std::vector<double> a; double o[8]; for (int i = 0; i < (int) (secs * sr); ++i) { d.process (0, 0, o); a.push_back (o[0]); } return a; };
    auto patch = [] (int k) { auto v = defaults(); v[pUnder] = (float) (voltFirst + k); v[pThings] = 0; v[pYard] = 0; v[pBend] = 0; v[pVary] = 0; v[pDrive] = 0; return v; };
    auto level = [] (const std::vector<double>& a, size_t from, size_t n) { double e = 0; for (size_t i = from; i < from + n && i < a.size(); ++i) e += a[i] * a[i]; return db (e / (double) n); };
    for (int k = 0; k < kNumVolts; ++k)
    {
        const char* nm = kUnderNames[voltFirst + k]; char b[120]; auto say = [&] (const char* w) { std::snprintf (b, sizeof b, "%s: %s", nm, w); return b; }; auto v = patch (k);
        const auto a = play (v, 48000, 72, 1), c = play (v, 48000, 72, 1); double m = 0; for (size_t i = 0; i < a.size(); ++i) m = std::max (m, std::abs (a[i] - c[i])); check (m == 0, say ("the same seed plays the same"), m);
        double lo = 1e9, hi = -1e9; for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) { double e = 0; for (unsigned s = 1; s <= 6; ++s) { const auto q = play (v, sr, 72, .5, s); e += std::pow (10.0, level (q, 0, q.size()) / 10); } lo = std::min (lo, db (e / 6)); hi = std::max (hi, db (e / 6)); } check (hi - lo < 1.5, say ("as loud at every rate (dB apart)"), hi - lo);
        v[pTip] = 15; const double dark = bright (play (v, 48000, 72, .3)); v[pTip] = 90; const double light = bright (play (v, 48000, 72, .3)); check (light > dark * 1.25, say ("Tip makes it brighter (times)"), light / dark); v[pTip] = 55;
        v[pSpot] = 5; const auto s0 = play (v, 48000, 72, .4); v[pSpot] = 95; const auto s1 = play (v, 48000, 72, .4); double d = 0, e = 0; for (size_t i = 0; i < s0.size(); ++i) { d += (s0[i] - s1[i]) * (s0[i] - s1[i]); e += s0[i] * s0[i]; } check (db (d / e) > -6, say ("Spot changes its character (dB of the difference)"), db (d / e)); v[pSpot] = 40;
        v[pRing] = 15; const auto r0 = play (v, 48000, 72, 1); v[pRing] = 85; const auto r1 = play (v, 48000, 72, 1); const double g = level (r1, 12000, 9600) - level (r0, 12000, 9600); check (g > 10, say ("Ring makes it longer (dB more after 0.25 s)"), g);
        auto choke = [&] (bool shut) { Dsp x; x.prepare (48000); x.setParams (v.data()); x.midiEvent (1, 1, 72, 110); run (x, 48000, .1); const double was = db (run (x, 48000, .02)); if (shut) x.event (Dsp::evLid, -1, 0, 0); run (x, 48000, .1); return was - db (run (x, 48000, .02)); }; const double c1 = choke (true), c0 = choke (false); check (c1 > 18 && c1 > c0 + 8, say ("the lid chokes it (dB in 0.1 s)"), c1);
        if (k == vAnalog || k == vFm || k == vXor)
        {
            v = patch (k); v[pTip] = 0; v[pSpot] = k == vXor ? 0.0f : 5.0f; v[pRing] = 90; const auto lo1 = play (v, 48000, 72, .5), hi1 = play (v, 48000, 84, .5); auto cut = [] (const std::vector<double>& z) { return std::vector<double> (z.begin() + 4800, z.begin() + 16800); };
            const double f = pitchOf (cut (lo1), 48000, 60, 700), f2 = pitchOf (cut (hi1), 48000, 60, 1400), ct = 1200 * std::log2 (f2 / f) - 1200; check (std::abs (ct) < 12, say ("an octave up the keys is an octave (cents off)"), ct);
        }
        double top = 0; Dsp x; x.prepare (96000); auto w = patch (k); w[pTip] = w[pSpot] = 100; w[pRing] = 100; x.setParams (w.data()); double o[8]; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 96000 * 2; ++i) { if (i % 9600 == 0) x.midiEvent (1, 1, 72, 120); x.process (0, 0, o); top = std::max (top, std::abs (o[0])); }
        const double cpu1 = 50 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); check (cpu1 < 20 && top < .951, say ("everything up at 96 kHz (% of one core)"), cpu1);
    }
}
// the hex and the low cut: nothing when off, no jumps when moved, sleep
static void hexTest()
{
    Hex off; off.prepare (48000); off.set (hexOff, 1, 20, .9); double m = 0; for (int i = 0; i < 2000; ++i) { double x[3] = { R() - .5, R() - .5, R() - .5 }, y[3] = { x[0], x[1], x[2] }; off.process (x, 3); for (int c = 0; c < 3; ++c) m = std::max (m, std::abs (x[c] - y[c])); } check (m == 0 && off.idle(), "off, it lets every bit through", m);
    // a steady tone; the dials move under it: the second difference shows a click
    auto rough = [] (auto&& move, double* loud = nullptr) { Hex h; h.prepare (48000); double a = 0, b = 0, worst = 0, e = 0; for (int i = 0; i < 48000; ++i) { if (i % 64 == 0) move (h, i); double x[3] = { .3 * std::sin (kTau * 110 * i / 48000.0), 0, 0 }; h.process (x, 1); const double q = x[0] - 2 * a + b; b = a; a = x[0]; if (i > 200) worst = std::max (worst, std::abs (q)); if (i > 40000) e += x[0] * x[0]; } if (loud) *loud = db (e / 8000); return worst; };
    const char* nm[] = { "Off", "Ring", "Comb", "Shards" };
    for (int k : { (int) hexRing, (int) hexComb, (int) hexShards })
    {
        const double still = rough ([&] (Hex& h, int) { h.set (k, .4, 20, 0); }), sw = rough ([&] (Hex& h, int i) { h.set (i < 24000 ? k : k == hexRing ? hexComb : hexRing, .4, 20, 0); }), onOff = rough ([&] (Hex& h, int i) { h.set (i / 9600 % 2 ? k : 0, .4, 20, 0); });
        const double other = rough ([&] (Hex& h, int) { h.set (k == hexRing ? hexComb : hexRing, .4, 20, 0); }), lim = 1.6 * std::max (still, other) + .004; char b[120]; std::snprintf (b, sizeof b, "%s: changing the kind while it sounds does not click (times the limit)", nm[k]); check (sw < lim, b, sw / lim); std::snprintf (b, sizeof b, "%s: nor does turning it on and off", nm[k]); check (onOff < lim, b, onOff / lim);
    }
    { const double sweep = rough ([] (Hex& h, int i) { h.set (0, 0, i / 6000 % 2 ? 2000.0 : 20.0, .3); }); check (sweep < .004, "the low cut thrown up and down does not click", sweep); }
    { double a = 0, b = 0; rough ([] (Hex& h, int) { h.set (0, 0, 440, 0); }, &a); rough ([] (Hex& h, int) { h.set (0, 0, 110, 1); }, &b); check (a < -34 && a > -42, "the low cut two octaves above a tone takes about 24 dB (level)", a); check (b > -8 && b < 14, "the peak at its top sings but stays bounded (level)", b); }
    for (int k = 1; k < kNumHexes; ++k)
    {
        double top = 0; int bad = 0; for (double sr : { 44100.0, 192000.0 }) { Hex h; h.prepare (sr); for (int i = 0; i < (int) sr; ++i) { h.set (k, .5 + .5 * std::sin (i * .0003), i % 30000 < 15000 ? 20 : 3000, 1); double x[3] = { i < sr / 2 ? R() * 2 - 1 : 0, i < sr / 2 ? R() * 2 - 1 : 0, 0 }; h.process (x, 3); for (double y : x) { if (! std::isfinite (y)) ++bad; top = std::max (top, std::abs (y)); } } }
        char b[100]; std::snprintf (b, sizeof b, "kind %d with everything moving stays bounded (top)", k); check (bad == 0 && top < 9, b, top);
        Dsp d; d.prepare (48000); auto v = defaults(); v[pHexKind] = (float) k; v[pHex] = 100; v[pCut] = 400; v[pReso] = 100; v[pYard] = 0; d.setParams (v.data()); d.midiEvent (1, 1, 38, 120); double o[8]; int i = 0; for (; i < 48000 * 12 && (i < 100 || d.sounding()); ++i) d.process (0, 0, o); std::snprintf (b, sizeof b, "kind %d at its deepest falls silent (s)", k); check (i < 48000 * 10, b, i / 48000.0);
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
// the window's row tabs: row values are set, read and saved; the chosen row is the one struck and watched; row 1 sounds as before
static void rowsTest()
{
    Dsp d; d.prepare (48000); d.setRowValue (1, pTune, 5.0f); d.setRowValue (2, pRing, 900.0f); d.setRowValue (0, pTune, 9.0f);
    check (d.rowValue (1, pTune) == 5.0f && d.rowValue (2, pRing) == kParams[pRing].hi && d.rowPreset (1) == -1 && d.rowPreset (2) == -1, "row values are set and read back, in range", d.rowValue (1, pTune));
    d.pattern().laneKey[1].store (keyOf (2)); Dsp e; e.loadExtra (d.saveExtra());
    check (e.saveExtra() == d.saveExtra() && e.rowValue (1, pTune) == 5.0f && e.pattern().laneKey[1].load() == keyOf (2), "row values are saved and loaded", e.rowValue (1, pTune));
    auto v = preset (0); for (int row = 0; row < 3; ++row)
    {
        Dsp x; x.prepare (48000); x.setRowValue (2, pRoll, 0); x.setParams (v.data()); x.setFocus (row); x.setParams (v.data()); x.event (Dsp::evStrike, 2, .9f, 0); double o[8]; bool right = true; const auto was = x.motionTrace().evAt.load();
        for (int i = 0; i < 4800; ++i) { x.process (0, 0, o); }
        for (int r = 0; r < 3; ++r) right = right && x.machine (r).isAwake() == (r == row);
        char s[90]; std::snprintf (s, sizeof s, "row %d chosen: a hand strikes its core and it is watched", row + 1); check (right && x.motionTrace().evAt.load() > was, s, (double) x.motionTrace().evAt.load());
    }
    Dsp a, b; double o[8], q[8], worst = 0, top = 0; for (Dsp* z : { &a, &b }) { z->prepare (48000); z->setParams (v.data()); } b.setFocus (2); b.setFocus (0); b.setRowValue (1, pTune, -7.0f); b.setRowValue (2, pRing, 80.0f); b.setParams (v.data());
    for (Dsp* z : { &a, &b }) z->midiEvent (1, 1, 38, 100);
    for (int i = 0; i < 48000; ++i) { a.process (0, 0, o); b.process (0, 0, q); worst = std::max (worst, std::abs (o[0] - q[0])); top = std::max (top, std::abs (o[0])); }
    check (worst == 0 && top > 0.05, "row 1 sounds the same whatever the other rows hold", worst);
}
int main (int argc, char** argv)
{
    const std::string p = argc > 1 ? argv[1] : "all"; const bool all = p == "all";
    if (all || p == "keys") keys(); if (all || p == "random") random (argc > 2 ? std::atoi (argv[2]) : 1); if (all || p == "takes") takesTest(); if (all || p == "lid") lid(); if (all || p == "rolls") rolls(); if (all || p == "steps") steps(); if (all || p == "volts") volts(); if (all || p == "hex") hexTest(); if (all || p == "surround") surround(); if (all || p == "cpu") cpu(); if (all || p == "presets") presetTest (argc > 2 ? argv[2] : nullptr);
    if (argc < 2 || std::string (argv[1]) == "all" || std::string (argv[1]) == "patterns") patterns();
    if (all || p == "rows") rowsTest();
    std::printf ("%s: %d failed\n", p.c_str(), fails); return fails ? 1 : 0;
}
