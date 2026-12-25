// Springald's engine checks, no JUCE: springald_test <part> (tune, tune2, tune3, circuits, own, twist, random [seed], takes, play, surround, cpu, steps, loop, presets [outdir])
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Springald/Source plugins/instruments/Springald/tests/springald_test.cpp -o /tmp/spr
#include <memory>
#include <chrono>
#include <complex>
#include <cstdio>
#include <cstring>
#include <string>
#include "SpringaldRender.h"
using namespace spr;

static int fails = 0;
static void check (bool ok, const char* what, double got) { std::printf ("%s  %-72s %g\n", ok ? "pass" : "FAIL", what, got); if (! ok) ++fails; }
static std::vector<float> defaults() { std::vector<float> v; for (const auto& p : kParams) v.push_back (p.def); return v; }
static std::vector<float> valuesOf (int i) { return sk::presetValues (presets()[(size_t) i], kParams, kNumParams); }
static std::uint32_t rs = 12345; static double U() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs / 4294967296.0; }

using C = std::complex<double>;
static void fft (std::vector<C>& a)
{
    const size_t n = a.size(); for (size_t i = 1, j = 0; i < n; ++i) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap (a[i], a[j]); }
    for (size_t l = 2; l <= n; l <<= 1) { const C w = std::polar (1.0, -kTau / (double) l); for (size_t i = 0; i < n; i += l) { C q = 1; for (size_t k = 0; k < l / 2; ++k, q *= w) { const C u = a[i + k], t = a[i + k + l / 2] * q; a[i + k] = u + t; a[i + k + l / 2] = u - t; } } }
}
// how far off the loudest tone near hz is, in cents, from 0.4 s on
static double centsOff (Dsp& d, double sr, double hz, double from = 0.4)
{
    size_t n = 65536; while ((double) n < sr * 1.2) n *= 2; std::vector<C> a (n); double o[8]; for (int i = 0; i < (int) (from * sr); ++i) d.process (0, 0, o);
    for (size_t i = 0; i < n; ++i) { d.process (0, 0, o); a[i] = (o[0] + o[1]) * (.5 - .5 * std::cos (kTau * (double) i / (double) n)); }
    fft (a); const double k = (double) n / sr; double m = 0; size_t mi = 0; for (size_t i = (size_t) (hz * std::pow (2.0, -90 / 1200.0) * k); i <= (size_t) (hz * std::pow (2.0, 90 / 1200.0) * k) + 1; ++i) if (std::abs (a[i]) > m) { m = std::abs (a[i]); mi = i; }
    const double x = std::log (std::abs (a[mi - 1])), y = std::log (m), z = std::log (std::abs (a[mi + 1])); return 1200.0 * std::log2 (((double) mi + .5 * (x - z) / (x - 2 * y + z)) / k / hz);
}
static std::vector<float> plain (int kind) { auto v = defaults(); v[pString] = (float) kind; v[pRange] = 100; v[pVary] = 0; v[pDrift] = 0; v[pKnock] = 0; v[pDrive] = 0; v[pBright] = 100; v[pSwoop] = 0; v[pBite] = 0; if (kind == skein) v[pSpot] = 12; if (kind > glass) v[pSpot] = 0; return v; }
static void tune (int from, int to)
{
    for (int kind = from; kind < to; ++kind)
    {
        double worst = 0, worst2 = 0; char s[100];
        for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (int note : { 33, 45, 57, 69, 81 })
        {
            Dsp d; d.prepare (sr); auto v = plain (kind); d.setParams (v.data()); d.midiEvent (1, 1, note, 110); worst = std::max (worst, std::abs (centsOff (d, sr, 440.0 * std::pow (2.0, (note - 69) / 12.0))));
            if (sr != 48000.0 || kind > 1) continue;
            Dsp e; e.prepare (sr); v[pBuzz] = 60; e.setParams (v.data()); e.midiEvent (1, 1, note, 110); worst2 = std::max (worst2, std::abs (centsOff (e, sr, 440.0 * std::pow (2.0, (note - 69) / 12.0))));
        }
        std::snprintf (s, sizeof s, "%s: A1 to A5 in tune at 44.1 to 192 kHz (worst, cents)", kStringNames[kind]); check (worst < (kind == supersaw || kind == hardsync ? 5.0 : 1.0), s, worst);
        if (kind < 2) { std::snprintf (s, sizeof s, "%s: and with Buzz at 60", kStringNames[kind]); check (worst2 < 15.0, s, worst2); }
    }
    Dsp d; d.prepare (48000); auto v = plain (3); v[pTune] = 3; d.setParams (v.data()); d.midiEvent (1, 1, 45, 110); d.midiEvent (5, 1, 16383, 0); check (std::abs (centsOff (d, 48000, 110.0 * std::pow (2.0, 5 / 12.0))) < 1.5, "Tune and the pitch wheel move it by 3 + 2 semitones", 0);
}
static void twist()
{
    for (int kind = 0; kind < 12; ++kind)
    {
        double worst = 0; for (int chord : { 3, 4 }) for (float t : { 30.0f, 50.0f }) for (int k = 0; k < kChords[chord].n; ++k) { Dsp d; d.prepare (48000); auto v = plain (kind); v[pChord] = (float) chord; v[pTwist] = t; d.setParams (v.data()); d.midiEvent (1, 1, 45, 110); worst = std::max (worst, std::abs (centsOff (d, 48000, 110.0 * std::pow (2.0, kChords[chord].note[k] / 12.0)))); }
        char s[100]; std::snprintf (s, sizeof s, "%s: Twist at 30 and 50 leaves a chord in tune (worst, cents)", kStringNames[kind]); check (worst < 15.0, s, worst);
    }
}
static std::vector<float> randomPatch()
{
    std::vector<float> v; for (const auto& p : kParams) v.push_back (p.kind ? (float) (int) (U() * (p.hi + 0.999)) : p.lo + (float) U() * (p.hi - p.lo));
    v[pVolume] = 0; if (U() < 0.5) v[pTwist] = 0; if (U() < 0.4) v[pBuzz] = 0; if (U() < 0.6) v[pGlide] = 0; if (U() < 0.2) v[pRange] = 100; v[pAttack] = U() < .7 ? 0.0f : (float) U() * 400.0f; if (U() < .5) v[pEnvTo] = 0; return v;
}
static double level (Dsp& d, int n) { double e = 0, o[8]; for (int i = 0; i < n; ++i) { d.process (0, 0, o); e += .5 * (o[0] * o[0] + o[1] * o[1]); } return 10 * std::log10 (e / n + 1e-14); }
// what stands between the partials of a high note, in dB under the note: what folded back
static double folded (int kind, float spot, int note)
{
    Dsp d; d.prepare (48000); auto v = plain (kind); v[pSpot] = spot; v[pDraw] = 80; d.setParams (v.data()); d.midiEvent (1, 1, note, 110); double o[8]; for (int i = 0; i < 24000; ++i) d.process (0, 0, o);
    const size_t n = 65536; std::vector<C> a (n); for (size_t i = 0; i < n; ++i) { d.process (0, 0, o); const double t = kTau * (double) i / (double) n; a[i] = (o[0] + o[1]) * (.35875 - .48829 * std::cos (t) + .14128 * std::cos (2 * t) - .01168 * std::cos (3 * t)); }
    fft (a); const double f = 440.0 * std::pow (2.0, (note - 69) / 12.0) * (double) n / 48000.0; double in = 0, out = 0; for (size_t i = 20; i < n / 2; ++i) { const double q = (double) i / f, e = std::norm (a[i]); (std::abs (q - std::round (q)) * f < 9 ? in : out) += e; } return 10 * std::log10 (out / in);
}
static void circuits()
{
    auto name = [] (int k, const char* w) { static char s[120]; std::snprintf (s, sizeof s, "%s: %s", kStringNames[k], w); return s; };
    double saw = 0; { Dsp d; d.prepare (48000); auto v = plain (sinew); v[pBright] = 70; d.setParams (v.data()); d.midiEvent (1, 1, 45, 110); saw = level (d, 48000); }
    for (int k = sCircuits; k < sOwn; ++k)
    {
        double lo = 99, hi = -99; for (float spot : { 0.0f, 50.0f, 100.0f }) for (float draw : { 10.0f, 90.0f }) { Dsp d; d.prepare (48000); auto v = plain (k); v[pSpot] = spot; v[pDraw] = draw; v[pBright] = 70; d.setParams (v.data()); d.midiEvent (1, 1, 45, 110); const double l = level (d, 48000) - saw; lo = std::min (lo, l); hi = std::max (hi, l); }
        check (lo > -7 && hi < 5, name (k, "about as loud as Sinew wherever Spot and Draw stand (lowest)"), lo); std::printf ("      highest %.1f\n", hi);
        if (k != fmBell && k != supersaw) { double w = -99; for (float spot : { k == fmRow ? 38.0f : 0.0f, 50.0f, 100.0f })   /* (at 0 the row's ratio is a half: partials between) */ for (int n : { 72, 88, 98 }) w = std::max (w, folded (k, spot, n)); check (w < (k == hardsync ? -25 : k == sTables + wvBeast ? -22 : -30), name (k, "what folds back, up to D7 (dB)"), w); }
        // Draw, Spot and Bright moved every block: no steps
        Dsp a, b; double o[8], e1 = 0, e2 = 0; for (Dsp* d : { &a, &b }) { d->prepare (48000); auto v = plain (k); v[pBright] = 45; d->setParams (v.data()); d->midiEvent (1, 1, 45, 110); double y1 = 0, y2 = 0, w = 0; for (int i = 0; i < 48000; ++i) { if (d == &b && i % 480 == 0) { v[pBright] = 45 + (float) ((i / 480) % 2); v[pWidth] = (float) ((i / 480) % 100); d->setParams (v.data()); } d->process (0, 0, o); const double q = std::abs (o[0] - 2 * y1 + y2); y2 = y1; y1 = o[0]; if (i > 2000) w = std::max (w, q); } (d == &a ? e1 : e2) = w; }
        check (e2 < e1 * 2.0 + .01, name (k, "moving the filter and Width adds no clicks (times)"), e2 / std::max (1e-9, e1));
    }
    printf ("      Sinew folds back %.1f dB\n", folded (sinew, 30, 98));
    // the attack swells evenly, the envelope gets to where it is sent, both without a click
    { Dsp d; d.prepare (48000); auto v = plain (sinew); v[pBright] = 40; v[pAttack] = 1000; d.setParams (v.data()); d.midiEvent (1, 1, 45, 110); const double a = level (d, 4800); level (d, 19200); const double b = level (d, 4800); level (d, 19200); const double c = level (d, 4800); check (a < -30 && b > a + 12 && c > b + 3 && c < b + 9, "Attack 1 s: silent, half way, all there (dB at half way)", b - c); }
    auto bright = [] (std::vector<float> v, double at) { Dsp d; d.prepare (48000); d.setParams (v.data()); d.midiEvent (1, 1, 45, 110); double o[8], y = 0, a = 0, e = 1e-12; const int n = (int) (at * 48000); for (int i = 0; i < n + 4800; ++i) { d.process (0, 0, o); if (i >= n) { a += (o[0] - y) * (o[0] - y); e += o[0] * o[0]; } y = o[0]; } return std::sqrt (a / e); };
    { auto v = plain (sinew); v[pBright] = 25; v[pEnvTo] = toBright; v[pEnvAmt] = 60; v[pEnvRise] = 200; v[pEnvFall] = 600; const double a = bright (v, .01), b = bright (v, .2), c = bright (v, 1.5); check (b > a * 1.5 && b > c * 1.8, "the envelope opens Bright and lets it fall (times)", b / c); }
    { auto v = plain (sinew); v[pEnvTo] = toPitch; v[pEnvAmt] = 50; v[pEnvRise] = 0; v[pEnvFall] = 8000; Dsp d; d.prepare (48000); v[pEnvTo2] = 0; d.setParams (v.data()); d.midiEvent (1, 1, 45, 110); v[pEnvAmt] = 0; d.setParams (v.data()); check (std::abs (centsOff (d, 48000, 110)) < 1, "taken away, it leaves the note in tune (cents)", 0); }
    for (int t = 1; t < kNumTargets; ++t) { Dsp a, b; double o[8], m = 0, pk = 0; auto v = defaults(); v[pString] = 2; v[pChord] = 4; v[pRange] = 80; a.prepare (48000); b.prepare (48000); a.setParams (v.data()); v[pEnvTo2] = (float) t; v[pEnvAmt2] = 40; b.setParams (v.data()); for (Dsp* d : { &a, &b }) d->midiEvent (1, 1, 45, 110); for (int i = 0; i < 24000; ++i) { a.process (0, 0, o); const double x = o[0]; b.process (0, 0, o); m += (x - o[0]) * (x - o[0]); pk += x * x; } char s[90]; std::snprintf (s, sizeof s, "the envelope reaches %s (dB of the difference)", kTargetNames[t]); check (10 * std::log10 (m / pk) > -40, s, 10 * std::log10 (m / pk)); }
}
// the player's own table: cut from a table file, a single cycle and a tone; saved and loaded; swapped while it sounds
static void ownTest()
{
    std::vector<float> file; for (int f = 0; f < 32; ++f) for (int i = 0; i < 2048; ++i) { double y = 0; for (int n = 1; n <= 1 + f; ++n) y += std::sin (kTau * n * i / 2048.0) / n; file.push_back ((float) (.5 * y)); }
    auto c = OwnWaves::cut (file, 44100); check (c.size() == 16 * 512, "a table file of 32 cycles gives sixteen", (double) c.size()); { double m = 0; for (int i = 0; i < 512; ++i) m = std::max (m, std::abs (c[(size_t) i] / 32000.0 - std::sin (kTau * (i + .4) / 512.0))); check (m < .03, "the first is the sine it was (largest error)", m); }
    std::vector<float> tone; for (int i = 0; i < 88200; ++i) tone.push_back ((float) (.3 * std::sin (kTau * 196.3 * i / 44100.0) + .15 * std::sin (kTau * 392.6 * i / 44100.0 + 1.0))); auto t = OwnWaves::cut (tone, 44100);
    { auto s = OwnWaves::spectrum (t); double bad = 0; for (int f = 0; f < 16; ++f) { const auto& a = s[(size_t) (f * 256)]; const auto& b = s[(size_t) (f * 256 + 1)]; double rest = 0; for (int n = 2; n < 250; ++n) { const auto& q = s[(size_t) (f * 256 + n)]; rest += q.re * q.re + q.im * q.im; } const double A = a.re * a.re + a.im * a.im; bad = std::max (bad, std::max (rest / A, std::abs ((b.re * b.re + b.im * b.im) / A - .25) * .1)); } check (bad < .004, "one cycle is found in a tone (what does not belong)", bad); }
    check (OwnWaves::cut (std::vector<float> (5000, 0.0f), 44100).empty() && OwnWaves::cut ({ 1, 2 }, 44100).empty(), "silence and scraps give nothing", 0); std::vector<float> hiss; for (int i = 0; i < 30000; ++i) hiss.push_back ((float) (U() - .5)); check (! OwnWaves::cut (hiss, 48000).empty(), "noise is taken as it is", 0);
    Dsp d; d.prepare (48000); d.setOwn (c); const auto text = d.saveExtra(); Dsp e; e.prepare (48000); e.loadExtra (text); check (e.hasOwn() && e.saveExtra() == text, "it is saved and loaded with the project (bytes)", (double) text.size()); e.loadExtra (d.pattern().save()); check (! e.hasOwn(), "a project without one has none", 0);
    auto v = plain (sOwn); v[pSpot] = 50; auto play = [&] (Dsp& x) { x.setParams (v.data()); x.midiEvent (1, 1, 45, 110); return level (x, 24000); }; Dsp none; none.prepare (48000); const double a = play (d), b = play (none); check (a > -30 && b > -30, "it sounds, and without one Horn stands in (dB)", a);
    check (std::abs (centsOff (d, 48000, 110)) < 1, "in tune (cents)", 0); double o[8], pk = 0; int bad = 0; for (int k = 0; k < 40; ++k) { d.setOwn (k & 1 ? c : t); for (int i = 0; i < 700; ++i) { d.process (0, 0, o); pk = std::max (pk, std::abs (o[0])); if (! std::isfinite (o[0])) ++bad; } } check (bad == 0 && pk < .96, "swapped forty times while it sounds (top)", pk);
}
static void random (int seed)
{
    rs = (std::uint32_t) seed * 7919u + 1u; int bad = 0, silent = 0, resets = 0; double top = 0, worstDc = 0; const int N = 60;
    for (int q = 0; q < N; ++q)
    {
        const double sr = q % 3 == 0 ? 44100.0 : q % 3 == 1 ? 48000.0 : 96000.0; Dsp d; d.prepare (sr); d.regenerate ((unsigned) q + 1); auto v = randomPatch(); if (v[pFilter] > 0.5f) v[pBright] = std::min (v[pBright], 50.0f); d.setParams (v.data());
        double o[8], pk = 0, dc = 0; const int n1 = 12 + (int) (U() * 84), n = (int) (sr * 1.6);
        for (int i = 0; i < n; ++i)
        {
            if (i == 0) d.midiEvent (1, 1, n1, 127);
            if (i > 0 && i < sr && i % (int) (sr * .09) == 0) d.midiEvent (1, 1, 12 + (int) (U() * 84), 1 + (int) (U() * 126));
            if (i == (int) (sr * 1.0)) v = randomPatch();
            if (i == (int) (sr * 1.2)) d.midiEvent (2, 1, n1, 0);
            if (i == (int) (sr * 0.5)) d.midiEvent (5, 1, (int) (U() * 16383), 0);
            if (i == (int) (sr * 0.6)) d.midiEvent (4, 1, 1, (int) (U() * 127));
            if (i % 64 == 0) d.setParams (v.data());
            d.process (0, 0, o); for (double x : o) { if (! std::isfinite (x)) ++bad; pk = std::max (pk, std::abs (x)); } dc += o[0];
        }
        if (pk < 1.0e-3) { ++silent; } if (pk > 0.9501) ++bad; top = std::max (top, pk); resets += d.engine().resets; worstDc = std::max (worstDc, std::abs (dc / n));
    }
    check (bad == 0, "random settings: no bad samples, none over the ceiling", bad); check (silent == 0, "random settings: none silent", silent); check (resets == 0, "random settings: the model never ran away", resets); check (worstDc < 0.02, "random settings: no offset", worstDc); std::printf ("      loudest %.3f\n", top);
}
constexpr int G = 24000;
static std::vector<double> run (std::vector<float> v, int shots, unsigned seed = 5, int block = 64)
{
    Dsp d; d.prepare (48000); d.regenerate (seed); d.setParams (v.data()); std::vector<double> a; double o[8];
    for (int h = 0; h < shots; ++h) for (int i = 0; i < G; ++i) { if (i % block == 0) d.setParams (v.data()); if (i == 0) d.midiEvent (1, 1, 45, 110); d.process (0, 0, o); a.push_back (o[0] + 0.5 * o[1]); }
    return a;
}
static double apart (const std::vector<double>& a, int i, int j) { double m = 0; for (int q = 0; q < G; ++q) m = std::max (m, std::abs (a[(size_t) (i * G + q)] - a[(size_t) (j * G + q)])); return m; }
static void takesTest()
{
    auto v = defaults(); v[pRange] = 25; v[pVary] = 80; v[pString] = 2; v[pLands] = 2;
    auto a = run (v, 12), b = run (v, 12); double m = 0; for (size_t i = 0; i < a.size(); ++i) m = std::max (m, std::abs (a[i] - b[i])); check (m == 0, "the same seed plays the same takes", m);
    auto c = run (v, 12, 5, 480); m = 0; for (size_t i = 0; i < a.size(); ++i) m = std::max (m, std::abs (a[i] - c[i])); check (m == 0, "the buffer size changes nothing", m);
    check (apart (a, 1, 4) > 0.02, "New each shot: shots differ", apart (a, 1, 4));
    v[pTakes] = 2; a = run (v, 12); check (apart (a, 1, 9) < 0.02 && apart (a, 1, 4) > 0.02, "Eight in turn: shot 2 is shot 10", apart (a, 1, 9));
    v[pTakes] = 1; a = run (v, 12); check (apart (a, 1, 4) < 0.02, "The same: shots match", apart (a, 1, 4));
}
static void play()
{
    double o[8]; auto lev = [&] (Dsp& d, double s) { double e = 0; const int n = (int) (s * 48000); for (int i = 0; i < n; ++i) { d.process (0, 0, o); e += o[0] * o[0]; } return std::sqrt (e / n); };
    auto v = defaults(); v[pString] = 2; v[pRange] = 100; { Dsp d; d.prepare (48000); d.setParams (v.data()); d.midiEvent (1, 1, 45, 110); lev (d, 4.0); const double on = lev (d, 0.5); check (on > 0.05, "Range up: a held key still sounds after 4 s", on); d.midiEvent (2, 1, 45, 0); lev (d, 1.0); const double end = lev (d, 0.3); check (end < 0.0005, "and stops when it is let go", end); check (! d.sounding(), "then the machine rests", 0);
        d.midiEvent (4, 1, 64, 127); d.midiEvent (1, 1, 45, 110); lev (d, 0.2); d.midiEvent (2, 1, 45, 0); lev (d, 1.0); const double p = lev (d, 0.3); check (p > 0.05, "the pedal holds it", p); d.midiEvent (4, 1, 64, 0); lev (d, 1.0); check (lev (d, 0.2) < 0.0005, "and lets it go", 0); }
    {   // length: from the shot to the landing
        double worst = 0; for (float r : { 0.0f, 30.0f, 55.0f, 70.0f }) { auto w = v; w[pRange] = r; w[pLands] = 2; Dsp d; d.prepare (48000); d.setParams (w.data()); d.midiEvent (1, 1, 45, 110); long i = 0; const auto& t = d.shots(); while (t.at.load() < 2 && i < 48000 * 6) { d.process (0, 0, o); ++i; } worst = std::max (worst, std::abs ((double) i / 48000 - rangeSec (r / 100.0))); } check (worst < 0.0005, "a bolt lands when Range says (worst miss in ms)", worst * 1000); }
    {   auto w = v; w[pString] = 0; w[pRange] = 85; w[pLands] = 4; w[pDraw] = 10; Dsp d; d.prepare (48000); d.setParams (w.data()); d.midiEvent (1, 1, 81, 60); for (int i = 0; i < 48000 * 6; ++i) d.process (0, 0, o); check (d.shots().at.load() == 2, "a string that has died away still lands", d.shots().at.load()); }
    {   auto w = plain (2); w[pGlide] = 60; Dsp d; d.prepare (48000); d.setParams (w.data()); d.midiEvent (1, 1, 45, 110); lev (d, 0.3); d.midiEvent (1, 1, 52, 110); const double c = centsOff (d, 48000, 164.8138); check (std::abs (c) < 2 && d.engine().count() == 1, "Glide: one voice, slides to the new key (cents off)", c); d.midiEvent (2, 1, 52, 0); const double c2 = centsOff (d, 48000, 110.0, 0.8); check (std::abs (c2) < 2, "and back to the key still down", c2); }
    {   Dsp d; d.prepare (48000); d.setParams (v.data()); for (int n : { 45, 48, 52, 57, 60 }) { d.midiEvent (1, 1, n, 100); lev (d, 0.02); } check (d.engine().count() == 4 && ! d.engine().isOn (45) && d.engine().isOn (60), "a fifth note takes the oldest", d.engine().count()); double jump = 0, was = 0; Dsp e; e.prepare (48000); auto w = v; w[pBright] = 20; w[pSwoop] = 0; w[pKnock] = 0; w[pDraw] = 0; e.setParams (w.data()); for (int i = 0; i < 48000 * 2; ++i) { if (i % 4801 == 0) e.midiEvent (1, 1, 33 + (i / 4801) % 11, 127); e.process (0, 0, o); if (i > 24000) jump = std::max (jump, std::abs (o[0] - was)); was = o[0]; } check (jump < 0.12, "taking a note over makes no click (largest step)", jump); }
}
static void surround()
{
    for (int f = 0; f < 3; ++f)
    {
        double e[8] {}; render::Job j; j.params = valuesOf (8); j.params[pYard] = 50; j.note = 45; j.format = f; j.takes = 1; auto a = render::take (j, 0); const int nc = render::channelsOf (f);
        for (size_t i = 0; i + (size_t) nc <= a.size(); i += (size_t) nc) for (int c = 0; c < nc; ++c) e[c] += a[i + (size_t) c] * a[i + (size_t) c];
        std::printf ("      %-7s", f == 0 ? "stereo" : f == 1 ? "5.1" : "7.1"); for (int c = 0; c < nc; ++c) std::printf (" %6.1f", 10 * std::log10 (e[c] / (double) (a.size() / (size_t) nc) + 1e-12)); std::printf ("  dB, %.2f s\n", (double) a.size() / nc / 48000);
        check (std::abs (10 * std::log10 (e[0] / e[1])) < 1.5, "left and right are about equally loud (dB apart)", 10 * std::log10 (e[0] / e[1])); bool all = true; for (int c = 0; c < nc; ++c) all = all && e[c] > 0; check (all, "every speaker is used", nc);
    }
}
static void cpu()
{
    struct { const char* n; int preset; double sr; } T[] = { { "Gut line", 0, 48000 }, { "Slow siege", 15, 48000 }, { "Bronze doors", 9, 48000 }, { "Hall keys", 10, 48000 }, { "Hall keys, 96 kHz", 10, 96000 }, { "Monks aloft", 12, 48000 }, { "Slow siege as Supersaw", -6, 48000 }, { "Slow siege as Supersaw, 96 kHz", -6, 96000 }, { "Slow siege as Sync", -7, 48000 }, { "Slow siege as FM, bell", -10, 48000 }, { "Slow siege as Horn, 96 kHz", -11, 96000 } };
    for (auto& c : T)
    {
        Dsp d; d.prepare (c.sr); auto v = valuesOf (c.preset < 0 ? 15 : c.preset); if (c.preset < 0) v[pString] = (float) -c.preset; d.setParams (v.data()); double o[8]; const auto t0 = std::chrono::steady_clock::now(); const double S = 5; int k = 0;
        for (int i = 0; i < (int) (S * c.sr); ++i) { if (i % (int) (0.2 * c.sr) == 0) { static const int ns[4] = { 45, 48, 52, 57 }; d.midiEvent (1, 1, ns[k++ % 4], 110); } d.process (0, 0, o); }
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); char b[100]; std::snprintf (b, sizeof b, "%s, four notes (%% of one core)", c.n); check (100 * s / S < 35, b, 100 * s / S);
    }
}
static std::vector<double> bars (Dsp& d, const std::vector<float>& v, double bpm, int blocks, int block)
{
    double ppq = 0; std::vector<double> out; double o[8]; for (int b = 0; b < blocks; ++b) { d.setTransport (bpm, ppq, true); d.setParams (v.data()); for (int i = 0; i < block; ++i) { d.process (0, 0, o); out.push_back (o[0]); } ppq += block * bpm / 60.0 / 48000.0; } return out;
}
static void stepsTest()
{
    auto v = defaults(); v[pTakes] = 1; v[pString] = 2; Dsp b; b.prepare (48000); auto& p = b.pattern(); p.note = 33; p.scale = 0; p.on[0] = p.on[6] = 1; p.velocity[6] = 40; p.row[6] = 9;
    auto y = bars (b, v, 120, 400, 240); Dsp c; c.prepare (48000); double o[8], m = 0; c.setParams (v.data());
    for (int i = 0; i < 96000; ++i) { if (i == 0) c.midiEvent (1, 1, 33, 100); if (i == 5400) c.midiEvent (2, 1, 33, 0); if (i == 36000) c.midiEvent (1, 1, 48, 40); if (i == 41400) c.midiEvent (2, 1, 48, 0); c.process (0, 0, o); m = std::max (m, std::abs (o[0] - y[(size_t) i])); }
    check (m < 1e-9, "a pattern sounds exactly like the same notes over MIDI", m);
    Dsp a; a.prepare (48000); auto e = bars (a, v, 120, 100, 480); m = 0; for (double q : e) m = std::max (m, std::abs (q)); check (m == 0, "an empty pattern is silent", m);
    const auto was = p.save(); Dsp clean; clean.prepare (48000); b = clean; check (p.save() == was, "Lock random's restart leaves the pattern", 0); Dsp k; k.loadExtra (b.saveExtra()); check (k.saveExtra() == was && k.pattern().noteOf (6) == 48, "saved and loaded, notes too", k.pattern().noteOf (6));
    auto y1 = bars (b, v, 120, 1500, 64); b = clean; auto y2 = bars (b, v, 120, 96, 1000); m = 0; for (size_t i = 0; i < y1.size(); ++i) m = std::max (m, std::abs (y1[i] - y2[i])); check (m < 1e-6, "the buffer size changes nothing", m);
    const auto& t = b.shots(); int wrong = 0; for (std::uint32_t i = 0; i < t.at.load(); ++i) if (t.kind[i % 64] == 0 && t.step[i % 64] != 0 && t.step[i % 64] != 6) ++wrong; check (wrong == 0, "the window is told which step was shot", wrong);
}
static void loopTest()
{
    render::Job j; j.params = valuesOf (8); j.bpm = 97.3; { Dsp d; showOff (d.pattern(), 8); j.pattern = d.saveExtra(); } const auto a = render::loop (j); const long n = (long) a.size() / 2; check (std::abs ((double) n - 4 * 60 / 97.3 * 48000) < 1, "the loop is one bar long (samples)", (double) n);
    double seam = std::abs (a[0] - a[(size_t) (2 * n - 2)]), pk = 0; for (float x : a) pk = std::max (pk, (double) std::abs (x)); check (pk > 0.2, "and it sounds", pk); std::printf ("      step at the seam %.3f\n", seam); j.pattern = "steps1;16;3;0;36;1;0;"; check (render::loop (j).empty(), "no pattern, no loop", 0);
    const auto w = render::wavBytes (a, 2, 48000); check (w.size() == 44 + a.size() * 3 + (a.size() & 1), "the WAV file has its size", (double) w.size());
}
// integrated loudness, BS.1770 without the gate
static double lufs (const std::vector<float>& a, double sr)
{
    double sum = 0; const size_t n = a.size() / 2;
    for (int c = 0; c < 2; ++c)
    {
        auto bq = [&] (double f, double q, double g, bool shelf) { const double K = std::tan (kTau * .5 * f / sr); struct { double b0, b1, b2, a1, a2; } r; if (shelf) { const double Vh = std::pow (10.0, g / 20), Vb = std::pow (Vh, .4996667741545416), a0 = 1 + K / q + K * K; r = { (Vh + Vb * K / q + K * K) / a0, 2 * (K * K - Vh) / a0, (Vh - Vb * K / q + K * K) / a0, 2 * (K * K - 1) / a0, (1 - K / q + K * K) / a0 }; } else { const double a0 = 1 + K / q + K * K; r = { 1, -2, 1, 2 * (K * K - 1) / a0, (1 - K / q + K * K) / a0 }; } return r; };
        const auto s = bq (1681.974450955533, .7071752369554196, 3.999843853973347, true); const auto h = bq (38.13547087602444, .5003270373238773, 0, false); double z1 = 0, z2 = 0, y1 = 0, y2 = 0;
        for (size_t i = 0; i < n; ++i) { const double x = a[2 * i + (size_t) c]; const double u = s.b0 * x + z1; z1 = s.b1 * x - s.a1 * u + z2; z2 = s.b2 * x - s.a2 * u; const double w = h.b0 * u + y1; y1 = h.b1 * u - h.a1 * w + y2; y2 = h.b2 * u - h.a2 * w; sum += w * w; }
    }
    return -0.691 + 10 * std::log10 (sum / (double) n + 1e-12);
}
static void presetTest (const char* dir)
{
    check ((int) presets().size() == kNumPresets, "presets", (double) presets().size()); double lo = 0, hi = -99;
    for (int i = 0; i < kNumPresets; ++i)
    {
        render::Job j; j.params = valuesOf (i); j.bpm = 104; { Dsp d; showOff (d.pattern(), i); j.pattern = d.saveExtra(); } const auto a = render::loop (j); double pk = 0; for (float x : a) pk = std::max (pk, (double) std::abs (x)); const double L = lufs (a, 48000); lo = std::min (lo, L); hi = std::max (hi, L);
        std::printf ("%2d %-15s peak %.2f  loudness %6.1f LUFS\n", i + 1, presets()[(size_t) i].name, pk, L);
        if (dir != nullptr) { char f[300]; std::snprintf (f, sizeof f, "%s/%02d.wav", dir, i + 1); const auto w = render::wavBytes (a, 2, 48000); if (FILE* o = std::fopen (f, "wb")) { std::fwrite (w.data(), 1, w.size(), o); std::fclose (o); } }
    }
    check (lo > -17 && hi < -10 , "their loudness is close together (LU from the softest to the loudest)", hi - lo);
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
    if (all || p == "tune") tune (0, 6); if (all || p == "tune2") tune (6, 12); if (all || p == "tune3") tune (12, 18); if (all || p == "circuits") circuits(); if (all || p == "own") ownTest(); if (all || p == "twist") twist(); if (all || p == "random") random (argc > 2 ? std::atoi (argv[2]) : 1); if (all || p == "takes") takesTest(); if (all || p == "play") play(); if (all || p == "surround") surround(); if (all || p == "cpu") cpu(); if (all || p == "steps") stepsTest(); if (all || p == "loop") loopTest(); if (all || p == "presets") presetTest (argc > 2 ? argv[2] : nullptr);
    if (argc < 2 || std::string (argv[1]) == "all" || std::string (argv[1]) == "patterns") patterns();
    std::printf ("%s: %d failed\n", p.c_str(), fails); return fails ? 1 : 0;
}
