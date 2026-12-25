// Deadfall's engine checks, no JUCE: deadfall_test <part> (tune, land, random, takes, play, surround, cpu, steps, presets [outdir])
#include <memory>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include "DeadfallRender.h"
using namespace dfl;

static int fails = 0;
static void check (bool ok, const char* what, double got) { std::printf ("%s  %-64s %g\n", ok ? "pass" : "FAIL", what, got); if (! ok) ++fails; }
static std::vector<float> defaults() { std::vector<float> v; for (const auto& p : kParams) v.push_back (p.def); return v; }
static std::uint32_t rs = 12345; static double U() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs / 4294967296.0; }

static double pitchOf (Dsp& d, double sr, double from, double secs)
{
    double o[8]; const int a = (int) (from * sr), n = (int) (secs * sr); std::vector<double> x;
    for (int i = 0; i < a + n; ++i) { d.process (0, 0, o); if (i >= a) x.push_back (o[0]); }
    double first = -1, last = -1; int cyc = 0;
    for (size_t i = 1; i < x.size(); ++i) if (x[i - 1] < 0 && x[i] >= 0) { const double at = (double) i - x[i] / (x[i] - x[i - 1]); if (first < 0) first = at; else ++cyc; last = at; }
    return cyc / ((last - first) / sr);
}

static void tune()
{
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int note : { 24, 36, 48, 60 })
        {
            Dsp d; d.prepare (sr); auto v = defaults(); v[pDecay] = 4; v[pSpring] = 0; v[pClick] = 0; v[pFrame] = 0; d.setParams (v.data()); d.midiEvent (1, 1, note, 127);
            const double hz = 440.0 * std::pow (2.0, (note - 69) / 12.0), got = pitchOf (d, sr, 1.0, 1.5), cents = 1200.0 * std::log2 (got / hz);
            char s[80]; std::snprintf (s, sizeof s, "note %d at %.0f Hz is in tune (cents off)", note, sr); check (std::abs (cents) < 1.5, s, cents);
        }
}
static void land()
{
    double worst = 0; int n = 0;
    for (double sr : { 44100.0, 48000.0, 96000.0 }) for (int kind = 1; kind <= 3; ++kind) for (int note : { 24, 31, 55 }) for (int sync = 0; sync < 4; ++sync)
    {
        Dsp d; d.prepare (sr); d.setTransport (97.0, 0, true); auto v = defaults(); v[pLetGo] = (float) kind; v[pFallSync] = (float) sync; v[pFallTime] = 433; d.setParams (v.data()); d.midiEvent (1, 1, note, 100);
        const double want = sync == 0 ? 0.433 : (sync == 1 ? 0.5 : sync == 2 ? 1.0 : 2.0) * 60.0 / 97.0; double o[8]; double got = -1;
        for (int i = 0; i < (int) (sr * 2.0) && got < 0; ++i) { d.process (0, 0, o); const auto& t = d.motionTrace(); for (std::uint32_t e = 0; e < t.evAt; ++e) if (t.evKind[e % 64] == 2) got = (i + 1) / sr; }
        worst = std::max (worst, std::abs (got - want)); ++n;
    }
    check (worst < 1.6e-4, "falls land on the beat (worst miss in ms)", worst * 1000.0); std::printf ("      %d falls\n", n);
}
static std::vector<float> randomPatch()
{
    std::vector<float> v; for (const auto& p : kParams) v.push_back (p.kind ? (float) (int) (U() * (p.hi + 0.999)) : p.lo + (float) U() * (p.hi - p.lo));
    v[pVolume] = 0; if (U() < 0.5) v[pGrowl] = 0; if (U() < 0.5) v[pHold] = 0; if (U() < 0.4) v[pFloor] = 0; if (U() < 0.4) v[pLetGo] = 0; if (v[pFallSync] == 4) v[pFallSync] = 2;
    return v;
}
static void random (int seed)
{
    rs = (std::uint32_t) seed * 7919u + 1u; int bad = 0, silent = 0, resets = 0; double top = 0; const int N = 90;
    for (int q = 0; q < N; ++q)
    {
        const double sr = q % 3 == 0 ? 44100.0 : q % 3 == 1 ? 48000.0 : 96000.0; Dsp d; d.prepare (sr); d.regenerate ((unsigned) q + 1); auto v = randomPatch(); d.setParams (v.data());
        double o[8], pk = 0; const int n1 = 12 + (int) (U() * 84);
        for (int i = 0; i < (int) (sr * 1.6); ++i)
        {
            if (i == 0) d.midiEvent (1, 1, n1, 127);
            if (i == (int) (sr * 0.7)) { d.midiEvent (1, 1, 12 + (int) (U() * 84), 1 + (int) (U() * 126)); }
            if (i == (int) (sr * 1.0)) { v = randomPatch(); }
            if (i == (int) (sr * 1.2)) d.midiEvent (2, 1, n1, 0);
            if (i % 64 == 0) d.setParams (v.data());
            d.process (0, 0, o); for (double x : o) { if (! std::isfinite (x)) ++bad; pk = std::max (pk, std::abs (x)); }
        }
        if (pk < 1.0e-3) { ++silent; } if (pk > 0.9501) ++bad; top = std::max (top, pk); for (int i = 0; i < Dsp::kVoices; ++i) resets += d.machine (i).resets;
    }
    check (bad == 0, "random patches: no bad samples, none over the ceiling", bad); check (silent == 0, "random patches: none silent", silent); check (resets == 0, "random patches: the model never ran away", resets); std::printf ("      loudest %.3f\n", top);
}
constexpr int G = 72000;
static std::vector<double> run (std::vector<float> v, int hits, unsigned seed = 5, int block = 64)
{
    Dsp d; d.prepare (48000); d.regenerate (seed); d.setParams (v.data()); std::vector<double> a; double o[8];
    for (int h = 0; h < hits; ++h) for (int i = 0; i < G; ++i) { if (i == 0) d.midiEvent (1, 1, 31, 110); if (i % block == 0) d.setParams (v.data()); d.process (0, 0, o); a.push_back (o[0] + 0.5 * o[1]); }
    return a;
}
static double apart (const std::vector<double>& a, int i, int j) { double m = 0; for (int q = 0; q < G; ++q) m = std::max (m, std::abs (a[(size_t) (i * G + q)] - a[(size_t) (j * G + q)])); return m; }
static void takesTest()
{
    auto v = defaults(); v[pDecay] = 0.12f; v[pFloor] = 70; v[pVary] = 60; v[pRubble] = 100;
    auto a = run (v, 12), b = run (v, 12); double m = 0; for (size_t i = 0; i < a.size(); ++i) m = std::max (m, std::abs (a[i] - b[i])); check (m == 0, "the same seed plays the same takes", m);
    auto c = run (v, 12, 5, 441); m = 0; for (size_t i = 0; i < a.size(); ++i) m = std::max (m, std::abs (a[i] - c[i])); check (m == 0, "the buffer size changes nothing", m);
    check (apart (a, 1, 4) > 0.02, "New each hit: hits differ", apart (a, 1, 4));
    v[pTakes] = 2; a = run (v, 12); check (apart (a, 1, 9) < 0.02 && apart (a, 1, 4) > 0.02, "Eight in turn: hit 2 is hit 10", apart (a, 1, 9));
    v[pTakes] = 1; a = run (v, 12); check (apart (a, 1, 4) < 0.02, "The same: hits match", apart (a, 1, 4));
}
static void play()
{
    double o[8]; auto v = defaults(); v[pHold] = 80; v[pDecay] = 0.4f; Dsp d; d.prepare (48000); d.setParams (v.data()); d.midiEvent (1, 1, 36, 110);
    auto lev = [&] (double s) { double e = 0; const int n = (int) (s * 48000); for (int i = 0; i < n; ++i) { d.process (0, 0, o); e += o[0] * o[0]; } return std::sqrt (e / n); };
    lev (3.0); const double on = lev (0.5); check (on > 0.1, "Hold: a held key is still sounding after 3 s", on); d.midiEvent (2, 1, 36, 0); lev (2.0); const double end = lev (0.3); check (end < 0.001, "and stops when it is let go", end);
    lev (6.0); check (! d.machine (0).isAwake(), "the machine goes to sleep", 0);
    v = defaults(); v[pGlide] = 80; v[pDecay] = 4; v[pSpring] = 0; Dsp g; g.prepare (48000); g.setParams (v.data()); g.midiEvent (1, 1, 36, 110); for (int i = 0; i < 24000; ++i) g.process (0, 0, o); g.midiEvent (1, 1, 43, 110);
    const double f = pitchOf (g, 48000, 0.6, 0.6), c = 1200 * std::log2 (f / 97.9989); check (std::abs (c) < 3 && g.motionTrace().evAt == 1, "Glide: slides to the new key without a new hit (cents off)", c); g.midiEvent (2, 1, 43, 0);
    const double f2 = pitchOf (g, 48000, 0.6, 0.6); check (std::abs (1200 * std::log2 (f2 / 65.4064)) < 3, "and back to the key still down", f2);
    v = defaults(); v[pVoices] = 1; v[pDecay] = 3; Dsp q; q.prepare (48000); q.setParams (v.data()); for (int n : { 31, 38, 43, 47, 50 }) { q.midiEvent (1, 1, n, 100); for (int i = 0; i < 900; ++i) q.process (0, 0, o); } int aw = 0; for (int i = 0; i < 4; ++i) aw += q.machine (i).isAwake(); check (aw == 4, "Four voices: a fifth note takes the oldest", aw);
    // a fall switched off while the weight is in the air must still come down
    v = defaults(); v[pLetGo] = 1; Dsp w; w.prepare (48000); w.setParams (v.data()); w.midiEvent (1, 1, 31, 100); for (int i = 0; i < 6000; ++i) w.process (0, 0, o); v[pLetGo] = 0; w.setParams (v.data()); for (int i = 0; i < 48000 * 6; ++i) w.process (0, 0, o); check (! w.machine (0).isAwake(), "a fall switched off in the air still lands and ends", 0);
    // the hand
    w.event (Dsp::evStrike, 31, 1, 0); for (int i = 0; i < 9000; ++i) w.process (0, 0, o); w.event (Dsp::evGrab, -2.0f, 0, 0); for (int i = 0; i < 9000; ++i) w.process (0, 0, o); const double at = w.machine (0).position (0); check (std::abs (at + 2.0) < 0.1, "the hand holds the weight where it is", at); w.event (Dsp::evLetGo, 0, 0, 0); double pk = 0; for (int i = 0; i < 9000; ++i) { w.process (0, 0, o); pk = std::max (pk, std::abs (o[0])); } check (pk > 0.05, "and it swings when let go", pk);
}
static void surround()
{
    for (int f = 0; f < 3; ++f)
    {
        double e[8] {}, mono = 0; auto v = sk::presetValues (presets()[5], kParams, kNumParams); render::Job j; j.params = v; j.note = 26; j.format = f; j.takes = 1; auto a = render::take (j, 0); const int nc = render::channelsOf (f);
        for (size_t i = 0; i + (size_t) nc <= a.size(); i += (size_t) nc) { double m = 0; for (int c = 0; c < nc; ++c) { e[c] += a[i + (size_t) c] * a[i + (size_t) c]; if (c < 2) m += 0.5 * a[i + (size_t) c]; } mono += m * m; }
        std::printf ("      %-7s", f == 0 ? "stereo" : f == 1 ? "5.1" : "7.1"); for (int c = 0; c < nc; ++c) std::printf (" %6.1f", 10 * std::log10 (e[c] / (double) (a.size() / (size_t) nc) + 1e-12)); std::printf ("  dB, %.2f s\n", (double) a.size() / nc / 48000);
        check (std::abs (10 * std::log10 (e[0] / e[1])) < 1.0, "left and right are equally loud (dB apart)", 10 * std::log10 (e[0] / e[1])); bool all = true; for (int c = 0; c < nc; ++c) all = all && e[c] > 0; check (all, "every speaker is used", nc);
    }
}
static void cpu()
{
    struct { const char* n; int preset; bool four; double sr; } T[] = { { "Tight kick", 0, false, 48000 }, { "Drowned bell", 8, false, 48000 }, { "The gate falls", 23, false, 48000 }, { "The gate falls, four voices", 23, true, 48000 }, { "The gate falls, four voices, 96 kHz", 23, true, 96000 } };
    for (auto& c : T)
    {
        Dsp d; d.prepare (c.sr); auto v = sk::presetValues (presets()[(size_t) c.preset], kParams, kNumParams); if (c.four) v[pVoices] = 1; d.setParams (v.data()); double o[8]; const auto t0 = std::chrono::steady_clock::now(); const double S = 6; int k = 0;
        for (int i = 0; i < (int) (S * c.sr); ++i) { if (i % (int) (0.5 * c.sr) == 0) { static const int ns[4] = { 24, 31, 36, 40 }; d.midiEvent (1, 1, ns[k++ % 4], 110); } d.process (0, 0, o); }
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); char b[100]; std::snprintf (b, sizeof b, "%s (%% of one core)", c.n); check (100 * s / S < 35, b, 100 * s / S);
    }
}
// fold, clip and the low cut: nothing when off, more with the dial, even at every rate, no clicks, no folding back
static void edges()
{
    auto play = [] (std::vector<float> v, double sr, double secs, int note = 33, int turn = -1) { Dsp d; d.prepare (sr); d.setParams (v.data()); d.midiEvent (1, 1, note, 110); std::vector<double> a; double o[8]; for (int i = 0; i < (int) (secs * sr); ++i) { if (turn >= 0 && i % 64 == 0) { v[(size_t) turn] = kParams[turn].lo + (kParams[turn].hi - kParams[turn].lo) * (float) (0.5 - 0.5 * std::cos (i / sr * 12.0)); d.setParams (v.data()); } d.process (0, 0, o); a.push_back (0.5 * (o[0] + o[1])); } return a; };
    auto power = [] (const std::vector<double>& a, double from, double to, double sr) { double e = 0; const size_t i0 = (size_t) (from * sr), i1 = (size_t) (to * sr); for (size_t i = i0; i < i1; ++i) e += a[i] * a[i]; return 10 * std::log10 (e / (double) (i1 - i0) + 1e-14); };
    auto tops = [] (const std::vector<double>& a, double sr) { double l[4] {}, h = 0, e = 1e-12; const double k = 1 - std::exp (-kTau * 400 / sr); for (size_t i = 0; i < (size_t) (sr * .5); ++i) { double x = a[i]; for (auto& q : l) { q += (x - q) * k; x -= q; } if (i > (size_t) (sr * .15)) { h += x * x; e += a[i] * a[i]; } } return 10 * std::log10 (h / e); };
    auto v = defaults(); v[pDecay] = 1.5f; v[pHammer] = 30; v[pClick] = 0; v[pFrame] = 0;
    for (int p : { (int) pFold, (int) pClip })
    {
        double was = -99, first = 0; bool up = true; char s[100]; for (float x : { 0.0f, 25.0f, 50.0f, 75.0f, 100.0f }) { v[(size_t) p] = x; const double t = tops (play (v, 48000, .6), 48000); if (x == 0.0f) first = t; if (t < was - (p == pFold ? 4.0 : 1.0)) up = false; std::printf ("      %.0f: %.1f dB\n", x, t); was = std::max (was, t); } std::snprintf (s, sizeof s, "%s: brighter as it is turned up (dB more over 400 Hz as it rings)", kParams[p].name); check (up && was - first > 20, s, was - first);
        v[(size_t) p] = 70; double lo = 99, hi = -99; for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) { const auto a = play (v, sr, .6); const double l = power (a, 0, .5, sr); lo = std::min (lo, l); hi = std::max (hi, l); } std::snprintf (s, sizeof s, "%s: the same level at every rate (dB apart)", kParams[p].name); check (hi - lo < .5, s, hi - lo); v[(size_t) p] = 0;
        const auto m = play (v, 48000, 1.0, 33, p); double jump = 0; for (size_t i = 6000; i < m.size(); ++i) jump = std::max (jump, std::abs (m[i] - m[i - 1])); std::snprintf (s, sizeof s, "%s: swept while it sounds (largest step)", kParams[p].name); check (jump < .5, s, jump);
    }
    auto low = v; const double a = power (play (low, 48000, 1.2, 24), .3, 1.0, 48000); low[pLowCut] = 130; const double b = power (play (low, 48000, 1.2, 24), .3, 1.0, 48000); check (a - b > 40 && a - b < 60, "the low cut two octaves over a note takes 48 dB (dB)", a - b);
    low[pLowCut] = 30; const double c = power (play (low, 48000, 1.2, 33), .3, 1.0, 48000), c0 = power (play (v, 48000, 1.2, 33), .3, 1.0, 48000); check (std::abs (c - c0) < .5, "at 30 Hz it leaves A1 alone (dB)", c - c0);
    const auto m = play (v, 48000, 1.0, 33, pLowCut); double jump = 0; for (size_t i = 6000; i < m.size(); ++i) jump = std::max (jump, std::abs (m[i] - m[i - 1])); check (jump < .05, "swept up, down and off, it does not click (largest step)", jump);
}
static void presetTest (const char* dir)
{
    check ((int) presets().size() == kNumPresets, "presets", (double) presets().size());
    for (int i = 0; i < kNumPresets; ++i)
    {
        const auto x = presetExtra (i); render::Job j; j.params = sk::presetValues (presets()[(size_t) i], kParams, kNumParams); j.note = x.note; j.hold = x.hold; j.bpm = 104; auto a = render::take (j, 0);
        double pk = 0, l = 0, best = 0, s = 0; const int W = 9600; std::vector<double> q; for (size_t k = 0; k + 1 < a.size(); k += 2) { const double m = 0.5 * (a[k] + a[k + 1]); pk = std::max (pk, std::abs (m)); l += (m - l) * 0.0104; const double y = m - 0.6 * l; q.push_back (y * y); s += y * y - (q.size() > (size_t) W ? q[q.size() - 1 - (size_t) W] : 0.0); best = std::max (best, s / W); }
        std::printf ("%2d %-15s %5.2f s  peak %.2f  loudness %6.1f\n", i + 1, presets()[(size_t) i].name, (double) q.size() / 48000, pk, 10 * std::log10 (best)); if (! (pk > 0.2)) { ++fails; std::printf ("FAIL quiet\n"); }
        if (dir != nullptr) { char f[300]; std::snprintf (f, sizeof f, "%s/%02d.f32", dir, i + 1); if (FILE* o = std::fopen (f, "wb")) { std::fwrite (a.data(), 4, a.size(), o); std::fclose (o); } }
    }
}
// the step sequencer inside the engine (its clock has a test of its own: Common/Source/SummonerKit/tests/steps_test.cpp)
static std::vector<double> bars (Dsp& d, const std::vector<float>& v, double bpm, int blocks, int block, double ppq = 0.0, bool playing = true)
{
    std::vector<double> out; double o[8]; for (int b = 0; b < blocks; ++b) { d.setTransport (bpm, ppq, playing); d.setParams (v.data()); for (int i = 0; i < block; ++i) { d.process (0, 0, o); out.push_back (o[0]); } ppq += block * bpm / 60.0 / 48000.0; } return out;
}
static void stepsTest()
{
    {   // a button that changes a setting and strikes: the kit hands over the hit before that block's settings
        auto v = defaults(); v[pTakes] = 1; auto w = v; w[pHang] = 1; w[pOver] = 2; w[pFloor] = 70; Dsp a, b; a.prepare (48000); b.prepare (48000); double o[8], q[8], m = 0; a.setParams (v.data()); b.setParams (w.data()); a.process (0, 0, o); b.process (0, 0, q);
        a.event (Dsp::evStrike, 31, 1, 0); a.setParams (w.data()); b.setParams (w.data()); b.event (Dsp::evStrike, 31, 1, 0); for (int i = 0; i < 24000; ++i) { a.process (0, 0, o); b.process (0, 0, q); m = std::max (m, std::abs (o[0] - q[0])); } check (m < 1e-9, "a hit from the window has the settings that came with it", m); }
    auto v = defaults(); v[pTakes] = 1;
    {   Dsp a, b; a.prepare (48000); b.prepare (48000); b.pattern().on[0] = b.pattern().on[6] = 1; b.pattern().velocity[6] = 40; b.pattern().note = 31;
        auto y = bars (b, v, 120, 400, 240); Dsp c; c.prepare (48000); std::vector<double> z; double o[8]; c.setParams (v.data());
        for (int i = 0; i < 96000; ++i) { if (i == 0) c.midiEvent (1, 1, 31, 100); if (i == 5400) c.midiEvent (2, 1, 31, 0); if (i == 36000) c.midiEvent (1, 1, 31, 40); if (i == 41400) c.midiEvent (2, 1, 31, 0); c.process (0, 0, o); z.push_back (o[0]); }
        double m = 0; for (size_t i = 0; i < z.size(); ++i) m = std::max (m, std::abs (z[i] - y[i])); check (m < 1e-9, "a pattern sounds exactly like the same notes over MIDI", m);
        auto e = bars (a, v, 120, 100, 480); m = 0; for (double q : e) m = std::max (m, std::abs (q)); check (m == 0, "an empty pattern is silent", m);
        const auto was = b.pattern().save(); Dsp clean; clean.prepare (48000); b = clean; check (b.pattern().save() == was, "Lock random's restart leaves the pattern", 0);
        Dsp k; k.loadExtra (b.saveExtra()); check (k.saveExtra() == was, "saved and loaded", 0);
        auto y1 = bars (b, v, 120, 1500, 64), y2 = [&] { b = clean; return bars (b, v, 120, 96, 1000); }(); m = 0; for (size_t i = 0; i < y1.size(); ++i) m = std::max (m, std::abs (y1[i] - y2[i])); check (m < 1e-6, "the buffer size changes nothing", m); }
    // falls land on their steps, however close together
    for (int kind : { 1, 2, 3 })
    {
        Dsp d; d.prepare (48000); auto w = v; w[pLetGo] = (float) kind; for (int i : { 4, 8, 11, 14 }) d.pattern().on[i] = 1; const auto& t = d.motionTrace(); std::uint32_t ev = 0; double worst = 0, o[8], ppq = 0; int landings = 0; bool up = false; const double bpm = 132;
        for (long i = 0; i < 48000 * 12; ++i)
        {
            if (i % 256 == 0) { d.setTransport (bpm, ppq, true); d.setParams (w.data()); }
            d.process (0, 0, o); ppq += bpm / 60 / 48000;
            for (; ev != t.evAt.load(); ++ev) { const int k = t.evKind[ev % 64].load(); if (k == 0) up = true; if (k == 2 && up && t.evValue[ev % 64].load() > 0.1f) { up = false; ++landings; const double at = ppq * 4 - 1.0 * bpm / 60 / 48000 * 4, near = std::round (at); worst = std::max (worst, std::abs (at - near) / 4 * 60 / bpm * 1000); const int st = ((int) near % 16 + 16) % 16; if (st != 4 && st != 8 && st != 11 && st != 14) worst = 999; } }
        }
        char n[80]; std::snprintf (n, sizeof n, "%s: %d falls land on their steps (worst miss in ms)", kLetGoNames[kind], landings); check (landings >= 22 && worst < 0.1, n, worst);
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
    if (all || p == "tune") tune(); if (all || p == "edges") edges(); if (all || p == "land") land(); if (all || p == "random") random (argc > 2 ? std::atoi (argv[2]) : 1); if (all || p == "takes") takesTest(); if (all || p == "play") play(); if (all || p == "surround") surround(); if (all || p == "cpu") cpu(); if (all || p == "steps") stepsTest(); if (all || p == "presets") presetTest (argc > 2 ? argv[2] : nullptr);
    if (argc < 2 || std::string (argv[1]) == "all" || std::string (argv[1]) == "patterns") patterns();
    std::printf ("%s: %d failed\n", p.c_str(), fails); return fails ? 1 : 0;
}
