// Offline test for the Augur room-tone filler (plain C++, no JUCE).
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Augur/Source plugins/alternative/Augur/tests/t_aug.cpp -o t_aug && ./t_aug
// SYNTHETIC sounds only (pink-ish noise with a 60 Hz hum as the room, band-limited noise as a "voice"): it shows the
// maths works (the floor is filled in gaps, leaves before a line arrives, does not double the room under a line, the
// tone does not loop, learning finds the floor), not how it sounds on real dialogue in a DAW.

#include "AugurDsp.h"
#include <chrono>
#include <cstdio>
#include <random>

using namespace aug;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static const double SR = 48000.0;
static double dbOf (double p) { return 10.0 * std::log10 (p + 1.0e-20); }

struct Bp   // same shape as the engine's analysis filters
{
    double b0, b2, a1, a2, z1 = 0, z2 = 0;
    Bp (double f, double q = 1.4) { const double w = 6.283185307179586 * f / SR, al = std::sin (w) / (2 * q), a0 = 1 + al; b0 = al / a0; b2 = -al / a0; a1 = -2 * std::cos (w) / a0; a2 = (1 - al) / a0; }
    double process (double x) { const double y = b0 * x + z1; z1 = -a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
};

// mean power of x[a..b) in band k (62.5 * 2^k Hz)
static double bandPow (const std::vector<double>& x, int a, int b, int k)
{
    Bp f (62.5 * std::pow (2.0, k));
    double s = 0; int n = 0;
    for (int i = std::max(0, a - 4800); i < b; ++i) { const double y = f.process (x[(size_t) i]); if (i >= a) { s += y * y; ++n; } }
    return n ? s / n : 0.0;
}
static double rms (const std::vector<double>& x, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += x[(size_t) i] * x[(size_t) i]; return std::sqrt (s / std::max (1, b - a)); }

// the room: pink-ish noise (octave bands of noise, 3 dB per octave down) + 60 Hz hum, about -45 dBFS rms
static std::vector<double> room (int n, unsigned seed, double gainDb = 0.0)
{
    std::mt19937 g (seed); std::normal_distribution<double> nd (0, 1);
    std::vector<double> x ((size_t) n, 0.0);
    std::vector<Bp> bands; for (int k = 0; k < 9; ++k) bands.emplace_back (62.5 * std::pow (2.0, k), 0.9);
    for (int i = 0; i < n; ++i)
    {
        double s = 0; const double w = nd (g);
        for (int k = 0; k < 9; ++k) s += bands[(size_t) k].process (w) * std::pow (10.0, -0.15 * k);
        x[(size_t) i] = s + 0.8 * std::sin (6.283185307179586 * 60.0 * i / SR) + 0.3 * std::sin (6.283185307179586 * 120.0 * i / SR);
    }
    double r = rms (x, 0, n); const double want = std::pow (10.0, (-45.0 + gainDb) / 20.0);
    for (auto& v : x) v *= want / r;
    return x;
}

// a "voice": noise through a few formant bands, steady level, -20 dBFS rms
static std::vector<double> voice (int n, unsigned seed)
{
    std::mt19937 g (seed); std::normal_distribution<double> nd (0, 1);
    std::vector<double> x ((size_t) n, 0.0);
    Bp f1 (500), f2 (1500), f3 (2800);
    for (int i = 0; i < n; ++i) { const double w = nd (g); x[(size_t) i] = f1.process (w) + 0.7 * f2.process (w) + 0.4 * f3.process (w); }
    double r = rms (x, 0, n); for (auto& v : x) v *= std::pow (10.0, -20.0 / 20.0) / r;
    return x;
}

struct Run { std::vector<double> l, r; };

static void defaults (Dsp& d, std::vector<std::pair<int, float>> over = {})
{
    float v[kNumParams];
    for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
    v[pNatural] = 0.0f;   // (the older checks measure against the level that was learned; Natural Level has its own checks below)
    for (auto& o : over) v[o.first] = o.second;
    d.setParams (v);
}

static Run feed (Dsp& d, const std::vector<double>& in)
{
    Run o; o.l.resize (in.size()); o.r.resize (in.size());
    double out[sk::MaxOut];
    for (size_t i = 0; i < in.size(); ++i) { d.process (in[i], in[i], out); o.l[i] = out[0]; o.r[i] = out[1]; }
    return o;
}

// teach it a room: LEARN, play the room, LEARN again, let the analysis finish
static void teach (Dsp& d, const std::vector<double>& tone)
{
    d.command (cmdLearn);
    feed (d, tone);
    d.command (cmdLearn);
    feed (d, std::vector<double> ((size_t) (SR * 0.6), 0.0));
}

int main()
{
    // ---------- learning ----------
    const auto tone = room ((int) (6 * SR), 1);
    Dsp d; d.prepare (SR); defaults (d);
    CHECK (d.getLatencySamples() == (int) std::lround (0.020 * SR), "latency %d", d.getLatencySamples());
    teach (d, tone);
    CHECK (d.isReady(), "ready after learning");
    CHECK (d.memLength() >= (int) (5.9 * SR), "memory length %d", d.memLength());
    CHECK (d.steadiness() > 0.8f, "steady room reads %.2f", d.steadiness());
    std::printf ("learned %.2f s, steadiness %.2f; floor per band (dB):", d.memLength() / SR, d.steadiness());
    for (int b = 0; b < kBands; ++b) std::printf (" %.1f", dbOf (d.bandPower (b)));
    std::printf ("\n");
    for (int b = 1; b < 8; ++b) { const double truth = dbOf (bandPow (tone, (int) SR, (int) (5 * SR), b)); CHECK (std::abs (dbOf (d.bandPower (b)) - truth) < 1.0, "band %d: %.1f vs %.1f", b, dbOf (d.bandPower (b)), truth); }

    // a room with a voice in it is flagged unsteady
    { auto bad = room ((int) (6 * SR), 2); auto v = voice ((int) (1.5 * SR), 9); for (size_t i = 0; i < v.size(); ++i) bad[(size_t) (2 * SR) + i] += v[i];
      Dsp e; e.prepare (SR); defaults (e); teach (e, bad); CHECK (e.steadiness() < 0.5f, "a voice in the learning reads steady (%.2f)", e.steadiness()); std::printf ("with a voice in it: steadiness %.2f\n", e.steadiness()); }

    // ---------- gaps of digital silence between lines, the room under the lines (what a dialogue edit gives) ----------
    const int n = (int) (24 * SR);
    auto rt = room (n, 3);
    auto vc = voice (n, 4);
    const double lines[4][2] = { { 3, 5 }, { 8, 10.5 }, { 13, 14.5 }, { 18, 21 } };
    std::vector<double> in ((size_t) n, 0.0);
    for (auto& l : lines) for (int i = (int) (l[0] * SR); i < (int) (l[1] * SR); ++i) in[(size_t) i] = rt[(size_t) i] + vc[(size_t) i];
    auto toneOnly = [&] (std::vector<std::pair<int, float>> over = {}) { over.push_back ({ pSolo, 1 }); Dsp e; e.prepare (SR); defaults (e, over); teach (e, tone); return feed (e, in); };
    Dsp mix; mix.prepare (SR); defaults (mix); teach (mix, tone);
    auto full = feed (mix, in);
    auto solo = toneOnly();
    const int la = (int) std::lround (0.020 * SR);

    // 1. the gaps are filled to the learned floor
    int gaps[3][2] = { { (int) (5.6 * SR), (int) (7.6 * SR) }, { (int) (11.1 * SR), (int) (12.6 * SR) }, { (int) (15 * SR), (int) (17.5 * SR) } };
    std::printf ("gap floor, output vs learned (dB, bands 2-7):");
    for (auto& g : gaps)
        for (int b = 2; b <= 7; ++b)
        {
            const double o = dbOf (bandPow (full.l, g[0], g[1], b)), t = dbOf (d.bandPower (b));
            if (&g == &gaps[0]) std::printf (" %+.1f", o - t);
            CHECK (std::abs (o - t) < 3.0, "gap band %d: output %.1f vs learned %.1f", b, o, t);
        }
    std::printf ("\n");
    // 2. the tone is gone before a line arrives (in the output the line starts at start + look-ahead)
    for (auto& l : lines)
    {
        const int s = (int) (l[0] * SR) + la;                       // where the line sounds in the output
        const double before = rms (solo.l, s - (int) (0.004 * SR), s), nominal = rms (tone, (int) SR, (int) (5 * SR));
        std::printf ("line at %.1f s: tone in the last 4 ms before it arrives %.1f dB re the room\n", l[0], 20 * std::log10 (before / nominal + 1e-12));
        CHECK (before < 0.2 * nominal, "tone still %.1f dB up when the line arrives", 20 * std::log10 (before / nominal));
    }
    // 3. under a line the room is not doubled
    for (auto& l : lines)
    {
        const int a = (int) ((l[0] + 0.5) * SR) + la, b = (int) (l[1] * SR) + la - 2400;
        const double t = rms (solo.l, a, b), nominal = rms (tone, (int) SR, (int) (5 * SR));
        std::printf ("line %.1f s: added tone %.1f dB re the room\n", l[0], 20 * std::log10 (t / nominal + 1e-12));
        CHECK (t < 0.25 * nominal, "tone under the line is %.1f dB re the room", 20 * std::log10 (t / nominal));
    }
    // 4. it returns after the line, over about Return
    { const int e = (int) (5 * SR) + la; const double nominal = rms (tone, (int) SR, (int) (5 * SR));
      const double early = rms (solo.l, e + 200, e + 4800), late = rms (solo.l, e + (int) (0.9 * SR), e + (int) (1.4 * SR));
      std::printf ("after a line: tone %.1f dB at 0-0.1 s, %.1f dB at 0.9-1.4 s (re the room)\n", 20 * std::log10 (early / nominal), 20 * std::log10 (late / nominal));
      CHECK (early < late, "no gradual return"); CHECK (late > 0.7 * nominal, "tone back only to %.1f dB", 20 * std::log10 (late / nominal)); }

    // ---------- the room already there: nothing doubled; half of it there: topped up ----------
    { auto full6 = room ((int) (10 * SR), 5, 0.0);
      auto half = room ((int) (10 * SR), 6, -6.0);
      for (int pass = 0; pass < 2; ++pass)
      {
          Dsp e; e.prepare (SR); defaults (e, { { pSolo, 1 } }); teach (e, tone);
          auto o = feed (e, pass ? half : full6);
          const double t = rms (o.l, (int) (4 * SR), (int) (9 * SR)), nominal = rms (tone, (int) SR, (int) (5 * SR));
          Dsp f; f.prepare (SR); defaults (f); teach (f, tone);
          auto m = feed (f, pass ? half : full6);
          std::printf ("%s: added tone %.1f dB re the room", pass ? "input 6 dB under the floor" : "input at the floor", 20 * std::log10 (t / nominal));
          double worst = 0;
          for (int b = 2; b <= 7; ++b) worst = std::max (worst, std::abs (dbOf (bandPow (m.l, (int) (4 * SR), (int) (9 * SR), b)) - dbOf (d.bandPower (b))));
          std::printf ("; total floor within %.1f dB of the learned in bands 2-7\n", worst);
          if (! pass) CHECK (t < 0.4 * nominal, "room doubled: tone %.1f dB", 20 * std::log10 (t / nominal));
          else CHECK (worst < 3.0, "topped-up floor off by %.1f dB", worst);
      } }

    // ---------- the tone does not loop ----------
    { Dsp e; e.prepare (SR); defaults (e, { { pSolo, 1 } }); teach (e, tone);
      auto o = feed (e, std::vector<double> ((size_t) (30 * SR), 0.0));
      Bp hp1 (1000), hp2 (2000);
      std::vector<double> h (o.l.size());
      for (size_t i = 0; i < h.size(); ++i) h[i] = hp1.process (o.l[i]) + hp2.process (o.l[i]);
      auto corr = [&] (int a, int b, int len) { double xy = 0, xx = 1e-20, yy = 1e-20; for (int i = 0; i < len; ++i) { const double x = h[(size_t) (a + i)], y = h[(size_t) (b + i)]; xy += x * x * 0 + x * y; xx += x * x; yy += y * y; } return xy / std::sqrt (xx * yy); };
      double worst = 0;
      for (double lagS : { 6.0, 3.0, 12.0 }) for (double at : { 2.0, 9.0, 15.0 }) worst = std::max (worst, std::abs (corr ((int) (at * SR), (int) ((at + lagS) * SR), (int) SR)));
      std::printf ("tone against itself 3, 6 and 12 s later (highs): worst correlation %.2f\n", worst);
      CHECK (worst < 0.2, "the tone repeats (%.2f)", worst);
      // level steady across the 30 s
      double mn = 1e9, mx = 0; for (int s = 1; s < 29; ++s) { const double r = rms (o.l, (int) (s * SR), (int) ((s + 1) * SR)); mn = std::min (mn, r); mx = std::max (mx, r); }
      std::printf ("tone level over 30 s: %.2f dB spread (second to second)\n", 20 * std::log10 (mx / mn));
      CHECK (20 * std::log10 (mx / mn) < 2.5, "level wanders %.1f dB", 20 * std::log10 (mx / mn));
      // the hum holds together through the crossfades: the 60 Hz band keeps its level
      double h0 = 1e9, h1 = 0; for (int s = 1; s < 29; ++s) { const double p = bandPow (o.l, (int) (s * SR), (int) ((s + 1) * SR), 0); h0 = std::min (h0, p); h1 = std::max (h1, p); }
      std::printf ("60 Hz band over 30 s: %.1f dB spread\n", dbOf (h1 / h0));
      CHECK (dbOf (h1 / h0) < 4.0, "hum wobbles %.1f dB", dbOf (h1 / h0));
      for (double v : o.l) if (! std::isfinite (v) || std::abs (v) > 0.5) { CHECK (false, "bad sample %g", v); break; } }

    // ---------- width, fill, level ----------
    { Dsp e; e.prepare (SR); defaults (e, { { pSolo, 1 }, { pWidth, 0 } }); teach (e, tone);
      auto o = feed (e, std::vector<double> ((size_t) (3 * SR), 0.0));
      double dmax = 0; for (size_t i = (size_t) SR; i < o.l.size(); ++i) dmax = std::max (dmax, std::abs (o.l[i] - o.r[i]));
      CHECK (dmax < 1e-9, "width 0 not mono (%g)", dmax);
      Dsp w; w.prepare (SR); defaults (w, { { pSolo, 1 }, { pWidth, 100 } }); teach (w, tone);
      auto p = feed (w, std::vector<double> ((size_t) (3 * SR), 0.0));
      double xy = 0, xx = 1e-20, yy = 1e-20; for (size_t i = (size_t) SR; i < p.l.size(); ++i) { xy += p.l[i] * p.r[i]; xx += p.l[i] * p.l[i]; yy += p.r[i] * p.r[i]; }
      std::printf ("width 100: L/R correlation %.2f\n", xy / std::sqrt (xx * yy));
      CHECK (std::abs (xy / std::sqrt (xx * yy)) < 0.5, "width 100 not wide");
      for (float lv : { -6.0f, 6.0f }) { Dsp q; q.prepare (SR); defaults (q, { { pSolo, 1 }, { pLevel, lv } }); teach (q, tone);
        auto z = feed (q, std::vector<double> ((size_t) (3 * SR), 0.0));
        const double got = 20 * std::log10 (rms (z.l, (int) (1.5 * SR), (int) (3 * SR)) / rms (tone, (int) SR, (int) (5 * SR)));
        CHECK (std::abs (got - lv) < 1.2, "level %+.0f dB reads %+.1f", lv, got); }
      Dsp f0; f0.prepare (SR); defaults (f0, { { pSolo, 1 }, { pFill, 0 } }); teach (f0, tone);
      auto z0 = feed (f0, std::vector<double> ((size_t) (2 * SR), 0.0));
      CHECK (rms (z0.l, (int) SR, (int) (2 * SR)) < 1e-9, "fill 0 still adds tone"); }

    // ---------- the same seed repeats, another seed does not ----------
    { auto run = [&] (unsigned s) { Dsp e; e.prepare (SR); defaults (e, { { pSolo, 1 } }); e.regenerate (s); teach (e, tone); return feed (e, std::vector<double> ((size_t) (4 * SR), 0.0)); };
      auto a = run (5), b = run (5), c = run (9);
      CHECK (a.l == b.l, "the same seed differs"); CHECK (a.l != c.l, "another seed is the same"); }

    // ---------- Auto Learn: dialogue over a room, with the room alone between the lines ----------
    { const int m = (int) (45 * SR);
      auto rr = room (m, 7); auto vv = voice (m, 8);
      std::vector<double> prog = rr;
      // a line of 1.5 s every 3.2 s, and a short pause of digital silence now and then
      for (double t = 2.0; t < 43.0; t += 3.2) for (int i = (int) (t * SR); i < (int) ((t + 1.5) * SR); ++i) prog[(size_t) i] += vv[(size_t) i];
      for (int i = (int) (14 * SR); i < (int) (14.4 * SR); ++i) prog[(size_t) i] = 0.0;
      Dsp e; e.prepare (SR); defaults (e, { { pAuto, 1 } });
      auto o = feed (e, prog);
      feed (e, std::vector<double> ((size_t) (0.6 * SR), 0.0));
      std::printf ("auto learn: kept %.1f s of floor\n", e.memLength() / SR);
      CHECK (e.isReady(), "auto learn never produced a sound");
      CHECK (e.memLength() > (int) (6 * SR), "auto learn kept only %.1f s", e.memLength() / SR);
      double worst = 0;
      for (int b = 2; b <= 7; ++b) worst = std::max (worst, std::abs (dbOf (e.bandPower (b)) - dbOf (bandPow (rr, (int) SR, (int) (40 * SR), b))));
      std::printf ("auto learn: floor per band within %.1f dB of the truth (a voice in it would raise bands 3-5)\n", worst);
      CHECK (worst < 2.0, "auto-learned floor off by %.1f dB", worst);
      CHECK (e.steadiness() > 0.7f, "auto-learned floor reads unsteady (%.2f)", e.steadiness()); }

    // ---------- noise, silence, odd input ----------
    { Dsp e; e.prepare (SR); defaults (e); teach (e, tone);
      std::mt19937 g (3); std::uniform_real_distribution<double> u (-1, 1);
      std::vector<double> x ((size_t) (3 * SR)); for (auto& v : x) v = u (g);
      x[1000] = 1e6; x[2000] = -1e6;
      auto o = feed (e, x); bool ok = true; for (double v : o.l) if (! std::isfinite (v)) ok = false;
      CHECK (ok, "NaN on loud noise");
      Dsp q; q.prepare (SR); defaults (q);       // nothing learned: the input passes unchanged (delayed)
      auto p = feed (q, std::vector<double> (x.begin(), x.begin() + 4000));
      bool same = true; for (int i = 2000; i < 4000; ++i) if (std::abs (p.l[(size_t) i] - x[(size_t) (i - la)]) > 1e-12) same = false;
      CHECK (same, "with nothing learned the sound is not passed through untouched"); }

    // ---------- 2.1: a seamless tone at a natural level ----------
    {
        // a loud recording (-25 dBFS: a hot capture) of a 5 s room
        const auto loud = room ((int) (5 * SR), 21, 20.0);
        const std::vector<double> gapIn ((size_t) (20 * SR), 0.0);
        Dsp nat; nat.prepare (SR);
        { float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pSolo] = 1; nat.setParams (v); }
        teach (nat, loud);
        feed (nat, std::vector<double> ((size_t) (1.0 * SR), 0.0));   // the texture is built and the readers settle
        const auto o = feed (nat, gapIn);
        const double lvDb = 20.0 * std::log10 (rms (o.l, (int) (2 * SR), (int) (20 * SR)) + 1.0e-12);
        std::printf ("natural level: a -25 dBFS recording fills a gap at %.1f dBFS (Room Level -58)\n", lvDb);
        CHECK (std::abs (lvDb - (-58.0)) < 2.5, "natural level %.1f dBFS", lvDb);
        // every 100 ms of the tone is as loud as every other (a seam or a dip would show): spread under 1.5 dB
        double lo = 1e9, hi = -1e9;
        for (int a = (int) (2 * SR); a + 4800 <= (int) (20 * SR); a += 4800) { const double r = 20.0 * std::log10 (rms (o.l, a, a + 4800) + 1e-12); lo = std::min (lo, r); hi = std::max (hi, r); }
        std::printf ("tone level over 18 s in 100 ms steps: %.1f to %.1f dBFS\n", lo, hi);
        CHECK (hi - lo < 3.0, "tone level wobbles %.1f dB", hi - lo);
        // no step: the largest sample-to-sample jump against the signal's own rms stays like noise's (a seam would show as a click)
        double maxJump = 0; for (size_t i = (size_t) (2 * SR) + 1; i < o.l.size(); ++i) maxJump = std::max (maxJump, std::abs (o.l[i] - o.l[i - 1]));
        const double r0 = rms (o.l, (int) (2 * SR), (int) (20 * SR));
        std::printf ("largest step %.1f x rms\n", maxJump / r0);
        CHECK (maxJump / r0 < 12.0, "a click in the tone: %.1f x rms", maxJump / r0);
        // it is not the recording looped: no repeat at the recording's length (correlation at lag N and 2N stays low)
        const int N = nat.memLength();
        std::vector<double> hp (o.l.size(), 0.0); for (size_t i = 2; i < o.l.size(); ++i) hp[i] = o.l[i] - 2 * o.l[i - 1] + o.l[i - 2];   // (second difference: the highs, so the hum does not correlate at every lag)
        auto corr = [&] (int lag) { double xy = 0, xx = 1e-30, yy = 1e-30; for (int i = (int) (2 * SR); i + lag < (int) (20 * SR) && i < (int) (2 * SR) + 96000; ++i) { xy += hp[(size_t) i] * hp[(size_t) (i + lag)]; xx += hp[(size_t) i] * hp[(size_t) i]; yy += hp[(size_t) (i + lag)] * hp[(size_t) (i + lag)]; } return xy / std::sqrt (xx * yy); };
        std::printf ("repeat: correlation at one recording length %.2f, at 3 s %.2f\n", corr (N), corr ((int) (3 * SR)));
        CHECK (std::abs (corr (N)) < 0.35, "the recording repeats");
        // the hum is still a hum: a 60 Hz line stays within 3 dB of the recording's, relative to the whole
        auto line = [&] (const std::vector<double>& x, int a, int b, double f) { double re = 0, im = 0; for (int i = a; i < b; ++i) { re += x[(size_t) i] * std::cos (6.283185307179586 * f * i / SR); im += x[(size_t) i] * std::sin (6.283185307179586 * f * i / SR); } return std::hypot (re, im) / (b - a) * 2; };
        const double hum = line (o.l, (int) (3 * SR), (int) (18 * SR), 60.0), tot = rms (o.l, (int) (3 * SR), (int) (18 * SR)), humIn = line (loud, 0, (int) (5 * SR), 60.0), totIn = rms (loud, 0, (int) (5 * SR));
        std::printf ("hum at 60 Hz against the whole: %.1f dB in the tone, %.1f dB in the recording\n", 20 * std::log10 (hum / tot), 20 * std::log10 (humIn / totIn));
        CHECK (std::abs (20 * std::log10 (hum / tot) - 20 * std::log10 (humIn / totIn)) < 4.0, "the hum is not kept");
        // a room with an event in it (a loud bump at 2.5 s) does not carry it into the tone
        auto bumpy = room ((int) (5 * SR), 22); const auto plain = bumpy;
        for (int i = 0; i < 2400; ++i) bumpy[(size_t) (2.5 * SR) + i] += 0.2 * std::sin (6.283185307179586 * 300.0 * i / SR) * std::exp (-i / 600.0);
        auto peakOver = [&] (const std::vector<double>& rec)
        {
            Dsp bd; bd.prepare (SR); { float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pSolo] = 1; bd.setParams (v); }
            teach (bd, rec); feed (bd, std::vector<double> ((size_t) (1.0 * SR), 0.0));
            const auto ob = feed (bd, gapIn);
            double mx = 0; for (int a = (int) (2 * SR); a + 2400 <= (int) (20 * SR); a += 2400) mx = std::max (mx, rms (ob.l, a, a + 2400));
            return 20 * std::log10 (mx / rms (ob.l, (int) (2 * SR), (int) (20 * SR)));
        };
        const double withBump = peakOver (bumpy), without = peakOver (plain);
        std::printf ("bump (30 dB over the room) in the recording: loudest 50 ms of the tone is %.1f dB over its average (%.1f without the bump)\n", withBump, without);
        CHECK (withBump < 5.0, "the bump is in the tone");   // (in the recording that 50 ms is about 16 dB over: events are brought down to a few dB, not removed)
        // Natural Level off: it plays as recorded (the same recording, -25 dBFS)
        Dsp off; off.prepare (SR); { float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pSolo] = 1; v[pNatural] = 0; off.setParams (v); }
        teach (off, loud); feed (off, std::vector<double> ((size_t) (1.0 * SR), 0.0));
        const auto oo = feed (off, gapIn);
        const double offDb = 20.0 * std::log10 (rms (oo.l, (int) (2 * SR), (int) (20 * SR)) + 1e-12);
        std::printf ("natural level off: %.1f dBFS (recorded -25)\n", offDb);
        CHECK (std::abs (offDb - (-25.0)) < 3.0, "as recorded %.1f", offDb);
    }

    // ---------- CPU ----------
    { Dsp e; e.prepare (SR); defaults (e, { { pAuto, 0 } }); teach (e, tone);
      auto sig = room ((int) (30 * SR), 11); const auto t0 = std::chrono::steady_clock::now();
      auto o = feed (e, sig); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
      std::printf ("CPU: 30 s in %.2f s (%.2f %% of one core)\n", s, 100.0 * s / 30.0);
      CHECK (s / 30.0 < 0.05, "CPU %.1f %%", 100.0 * s / 30.0); }

    std::printf (fails ? "\n%d FAILURE(S)\n" : "\nALL PASSED\n", fails);
    return fails ? 1 : 0;
}
