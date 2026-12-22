// Chantry audit test (synthetic sound). g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Chantry/Source plugins/console/Chantry/tests/t_audit.cpp
#include "ChantryDsp.h"
#include <cstdio>
#include <limits>
#include <memory>
#include <random>
#include <string>
using namespace chn;
static int fails = 0, count = 0;
static void check (bool ok, const std::string& w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w.c_str()); ++count; if (! ok) ++fails; }
static const double kPi = 3.14159265358979323846;

struct Rig
{
    std::unique_ptr<Dsp> d = std::make_unique<Dsp>(); float v[kNumParams]; double in[8] {}, o[8] {};
    explicit Rig (double sr = 48000.0) { d->prepare (sr); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d->setParams (v); }
    void set (int p, double x) { v[p] = (float) x; d->setParams (v); }
    void run (double x, int n = 2) { for (int c = 0; c < 8; ++c) in[c] = c < n && c != 3 ? x : 0.0; d->processMulti (in, n, o); }
};
static double powerAt (const std::vector<double>& y, double w)
{
    double a = 0, b = 0; const double n = (double) y.size();
    for (size_t i = 0; i < y.size(); ++i) { const double h = 0.5 - 0.5 * std::cos (2.0 * kPi * (double) i / n); a += h * y[i] * std::cos (w * (double) i); b += h * y[i] * std::sin (w * (double) i); }
    return a * a + b * b;
}
static double dB (double a, double b) { return 10.0 * std::log10 ((a + 1.0e-15) / (b + 1.0e-15)); }

int main()
{
    // 1. Tune 100: the lines ring at their note, at every sample rate and Damping
    {
        double worst = 0.0;
        for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
            for (int damp : { 0, 40, 80 })
            {
                Rig r (sr); r.set (pDensity, 50); r.set (pFeedback, 95); r.set (pTune, 100); r.set (pScale, 3); r.set (pRoot, 9); r.set (pOctSpread, 0); r.set (pMix, 100); r.set (pModDepth, 0); r.set (pDamping, damp);
                std::vector<double> y; const int from = (int) (0.2 * sr), to = (int) (0.8 * sr);
                for (int i = 0; i < to; ++i) { r.run (i == 0 ? 0.5 : 0.0); if (i >= from) y.push_back (r.o[0]); }
                double best = 0.0, at = 0.0;
                for (double c = -40.0; c <= 40.0; c += 0.5) { const double p = powerAt (y, 2.0 * kPi * 220.0 * std::pow (2.0, c / 1200.0) / sr); if (p > best) { best = p; at = c; } }
                worst = std::max (worst, std::abs (at));
            }
        char s[160]; std::snprintf (s, sizeof s, "a tuned comb rings within 1 cent of A at 44.1 to 192 kHz and Damping 0 to 80 (worst %.1f)", worst); check (worst <= 1.0, s);
    }
    // 2. Glide takes the time it says
    {
        bool ok = true;
        for (double ms : { 30.0, 250.0 })
        {
            Dsp::View v; auto len = [&v] (Rig& r) { r.d->fillView (v); return (double) v.lengthMs[0]; };
            Rig a, b; a.set (pDensity, 50); a.set (pModDepth, 0); a.set (pGlide, ms); a.set (pSize, 40); b.set (pDensity, 50); b.set (pModDepth, 0); b.set (pSize, 60);
            for (int i = 0; i < 64; ++i) { a.run (0); b.run (0); }
            const double l0 = len (a), l1 = len (b); a.set (pSize, 60); int n = 0;
            while (n < 96000 && (len (a) - l0) / (l1 - l0) < 0.632) { a.run (0); ++n; }
            std::printf ("     Glide %.0f ms: %.1f ms\n", ms, n / 48.0); if (std::abs (n / 48.0 - ms) > 0.1 * ms) ok = false;
        }
        check (ok, "Glide is the time constant of the slide");
    }
    // 3. Tempo Sync: the longest line is the note
    {
        bool ok = true;
        for (auto c : { std::array<double, 3> { 60, 9, 2000 }, { 60, 8, 1500 }, { 80, 9, 1500 }, { 120, 9, 1000 }, { 40, 9, 1500 } })
        {
            Rig r; r.d->setTransport (c[0], 0, false); r.set (pSync, 1); r.set (pSizeNote, c[1]); r.set (pDensity, 0); r.set (pModDepth, 0); r.set (pMix, 100);
            double pk = 0; int at = 0; for (int i = 0; i < 48000 * 3; ++i) { r.run (i == 0 ? 0.5 : 0.0); if (std::abs (r.o[0]) > pk) { pk = std::abs (r.o[0]); at = i; } }
            const double got = (at - r.d->getLatencySamples()) / 48.0; if (std::abs (got - c[2]) > 0.1) { ok = false; std::printf ("     %.0f bpm %s: %.1f ms, should be %.1f\n", c[0], kNoteNames[(int) c[1]], got, c[2]); }
        }
        check (ok, "Tempo Sync: 1/2 and 1/4. at slow tempos (half the note under 60 bpm when it does not fit)");
    }
    // 4. a bad sample does not stay
    for (double bad : { (double) std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<double>::infinity(), 3.0e38 })
    {
        double e[2] = {}; bool fin = true;
        for (int t = 0; t < 2; ++t)
        {
            Rig r; r.set (pDensity, 100); r.set (pMix, 100); r.set (pDiffuse, 60); r.set (pEarly, 30); r.set (pLowCut, 100); r.set (pCrowd, 4);
            std::mt19937 g (5); std::uniform_real_distribution<double> u (-0.1, 0.1);
            for (int i = 0; i < 48000 * 6; ++i) { double x = u (g); if (t == 1 && i == 4800) x = bad; r.run (x, 8); for (double y : r.o) if (! std::isfinite (y)) fin = false; if (i > 48000 * 5) e[t] += r.o[0] * r.o[0]; }
        }
        char s[160]; std::snprintf (s, sizeof s, "one input sample of %g: finite, and the lines come back (%.2f dB from clean)", bad, dB (e[1], e[0])); check (fin && std::abs (dB (e[1], e[0])) < 0.5, s);
    }
    // 5. settings that jump do not click: the step left by a jump on a steady tone, against the peak
    {
        struct J { int p; double a, b, dens; const char* n; };
        for (const J& j : { J { pModDepth, 0, 100, 25, "Mod Depth" }, { pFeedback, 100, -100, 25, "Feedback" }, { pLoopLp, 20000, 1000, 75, "Loop Low-pass" }, { pLoopHp, 2000, 20, 50, "Loop High-pass" }, { pDecay, 20, 0.1, 100, "Decay" },
                            { pDamping, 100, 0, 50, "Damping" }, { pDensity, 100, 3, 0, "Density" } })
        {
            Rig r; r.set (pDensity, j.dens); if (j.p != pFeedback) r.set (pFeedback, 60); r.set (pMix, 60); r.set (pOutput, -12); r.set (j.p, j.a);
            double h[3] {}, before = 0, after = 0, pk = 0; const double w = 2.0 * kPi * 330.0 / 48000.0;
            for (int i = 0; i < 108000; ++i)
            {
                if (i == 48000) r.set (j.p, j.b);
                r.run (0.3 * std::sin (w * i)); const double d3 = std::abs (r.o[0] - 3 * h[0] + 3 * h[1] - h[2]); h[2] = h[1]; h[1] = h[0]; h[0] = r.o[0]; pk = std::max (pk, std::abs (r.o[0]));
                if ((i > 24000 && i < 48000) || i >= 96000) before = std::max (before, d3); else if (i >= 48000) after = std::max (after, d3);
            }
            const double step = std::max (0.0, after - before) / 3.0 / pk; char s[160]; std::snprintf (s, sizeof s, "%s jumps without a click (step %.3f of the peak)", j.n, step); check (step < (j.p == pDensity ? 0.05 : 0.025), s);
        }
    }
    // 6. left and right: the early reflections, and a lone line turned straight behind the listener
    {
        auto lean = [] (int n, double early, double rot, int place, double dens)
        {
            Rig r; r.set (pDensity, dens); r.set (pMix, 100); r.set (pEarly, early); r.set (pRotate, rot); r.set (pPlace, place); r.set (pModDepth, 0);
            std::mt19937 g (5); std::uniform_real_distribution<double> u (-0.1, 0.1); double l = 0, ri = 0;
            for (int i = 0; i < 48000 * 3; ++i) { r.run (u (g), n); if (i > 24000) { l += r.o[0] * r.o[0] + r.o[4] * r.o[4] + r.o[6] * r.o[6]; ri += r.o[1] * r.o[1] + r.o[5] * r.o[5] + r.o[7] * r.o[7]; } }
            return dB (l, ri);
        };
        double a = 0, b = 0; for (int n : { 2, 6, 8 }) a = std::max (a, std::abs (lean (n, 100, 0, 0, 0)));
        for (int n : { 6, 8 }) for (int pl : { 0, 3 }) for (double de : { 0.0, 25.0 }) b = std::max (b, std::abs (lean (n, 0, 180, pl, de)));
        char s[160]; std::snprintf (s, sizeof s, "Early 100: left and right level on 2, 6 and 8 channels (worst %.2f dB)", a); check (a < 0.2, s);
        std::snprintf (s, sizeof s, "Rotate 180 on 5.1 and 7.1: a lone line does not fall to one side (worst %.2f dB)", b); check (b < 0.3, s);
    }
    // 7. a mono track into a stereo output has a right side
    { Rig r; double e = 0, x = 0; for (int i = 0; i < 9600; ++i) { r.run (0.2 * std::sin (0.05 * i), 1); e += r.o[1] * r.o[1]; x = std::max (x, std::abs (r.o[0] - r.o[1])); } check (e > 1.0 && x == 0.0, "one channel in: both sides of the output carry it"); }
    // 8. the crowd comes in at the same speed at every sample rate
    {
        double t[2] = {}; int k = 0;
        for (double sr : { 48000.0, 192000.0 }) { Rig r (sr); r.set (pMix, 0); for (int i = 0; i < (int) sr; ++i) r.run (0.01 * std::sin (2 * kPi * 1000.0 * i / sr), 2); r.set (pCrowd, 1); r.set (pCrowdDetune, 0); r.set (pCrowdType, 2);
            Dsp::View v; std::vector<double> e; for (int i = 0; i < (int) (0.4 * sr); ++i) { r.run (0.01 * std::sin (2 * kPi * 1000.0 * i / sr), 2); r.d->fillView (v); e.push_back (v.crowdLvl[0]); }
            const double end = *std::max_element (e.begin(), e.end()); size_t i = 0; while (e[i] < 0.2 * end) ++i; size_t i2 = i; while (e[i2] < 0.6 * end) ++i2; t[k++] = (double) (i2 - i) / sr * 1000.0; }
        std::printf ("     rise at 48 kHz %.1f ms, at 192 kHz %.1f ms\n", t[0], t[1]); check (std::abs (t[1] / t[0] - 1.0) < 0.35, "a crowd voice fades in as fast at 192 kHz as at 48 kHz");
    }
    // 9. the presets with their own scale tick just the notes they are named for
    {
        struct S { const char* n; int mask; };
        for (const S& s : { S { "Pentatonic Hall", 0x295 }, { "Drone Fifths", 0x081 }, { "Blues Scale Choir", 0x4E9 }, { "Eb Lydian Cloud", 0x6AD } })
            for (const auto& p : presets()) if (std::string (p.name) == s.n)
            {
                float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; for (auto& kv : p.values) v[kv.first] = (float) kv.second;
                int m = 0; for (int i = 0; i < 12; ++i) if (v[pNote0 + i] > 0.5f) m |= 1 << i; check (m == s.mask, std::string (s.n) + ": its own notes only");
            }
    }
    // 10. a copy of a fresh engine over a used one is a fresh engine (the kit restarts this way); a reset too
    {
        auto play = [] (Dsp& d, const float* v) { d.setParams (v); std::mt19937 g (9); std::uniform_real_distribution<double> u (-0.2, 0.2); std::vector<double> y; double in[8] {}, o[8]; for (int i = 0; i < 48000; ++i) { in[0] = u (g); in[1] = u (g); d.processMulti (in, 2, o); y.push_back (o[0]); y.push_back (o[1]); } return y; };
        Rig a; a.set (pDensity, 100); a.set (pCrowd, 5); a.set (pEarly, 50); a.set (pDiffuse, 50); auto clean = std::make_unique<Dsp> (*a.d); clean->prepare (48000.0);
        auto fresh = std::make_unique<Dsp>(); fresh->prepare (48000.0); const auto y0 = play (*fresh, a.v); (void) play (*fresh, a.v); *fresh = *clean; check (play (*fresh, a.v) == y0, "restarted from a clean copy: the same render, bit for bit");
        auto half = std::make_unique<Dsp>(); half->prepare (48000.0); (void) play (*half, a.v); auto twin = std::make_unique<Dsp>(); twin->prepare (48000.0); *twin = *half; check (play (*twin, a.v) == play (*half, a.v), "a copy of a playing engine plays on the same");
    }
    // 11. the notes screen asks for the notes of a Custom scale
    { bool ok = true; for (int k = 0; k < kLines; ++k) { int pc = -1; const double f = Dsp::pitchHz (k, 0, 9, &pc); if (! (f > 20.0 && f <= 1800.0) || pc < 0 || pc > 11) ok = false; } check (ok, "pitchHz stays inside its table for Scale = Custom"); }
    std::printf ("%d checks, %d failed\n", count, fails);
    return fails ? 1 : 0;
}
