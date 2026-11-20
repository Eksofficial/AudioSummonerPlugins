// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch2/Lich/Source plugins/batch2/Lich/tests/t_lch_new.cpp
// Lich 1.13: Creature (0 bypasses the creature voice), Clarity (your own consonants back) and the Slam stage.
#include <cstdio>
#include <cmath>
#include <vector>
#include "LichDsp.h"
using namespace lch;
static const double sr = 48000;
static int fails = 0;
static void check (bool ok, const char* what, double a = 0, double b = 0) { printf ("%s %-66s %.4g %.4g\n", ok ? "ok  " : "FAIL", what, a, b); if (! ok) ++fails; }
static std::vector<float> defaults() { std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
// a voiced stretch with a noisy consonant ("s") and a "t" click every second
static double inputAt (int i)
{
    const double t = i / sr, ph = std::fmod (t, 1.5);
    double x = 0.0;
    if (ph < 0.7) x += 0.3 * (std::sin (6.2831853 * 150 * t) + 0.5 * std::sin (6.2831853 * 300 * t) + 0.3 * std::sin (6.2831853 * 450 * t));
    if (ph > 0.7 && ph < 0.95) x += 0.15 * std::sin (6.2831853 * (4500 + 900 * std::sin (t * 40)) * t) + 0.1 * std::sin (6.2831853 * 6100 * t);   // fricative
    return x;
}
struct R { std::vector<double> out, in; double rms = 0, peak = 0, hf = 0, hfIn = 0; bool bad = false; int lat = 0; };
static R run (std::vector<float> p)
{
    Dsp d; d.prepare (sr); d.regenerate (1u); d.setOutput (sk::OutMode::stereo, 0); d.setParams (p.data());
    R r; double o[8]; const int n = 6 * (int) sr; r.lat = d.getLatencySamples(); double ss = 0, h = 0, hi = 0, a1 = 0, b1 = 0;
    for (int i = 0; i < n; ++i)
    {
        const double x = inputAt (i); d.process (x, x, o);
        if (! std::isfinite (o[0])) r.bad = true;
        r.out.push_back (o[0]); r.in.push_back (x); r.peak = std::max (r.peak, std::abs (o[0])); ss += o[0] * o[0];
        const double d1 = o[0] - a1, d2 = x - b1; a1 = o[0]; b1 = x; h += d1 * d1; hi += d2 * d2;
    }
    r.rms = std::sqrt (ss / n); r.hf = h; r.hfIn = hi;
    return r;
}
int main()
{
    // Creature 0 bypasses the creature voice: with the layers off the output is your own voice, delayed (the best lag is searched)
    {
        auto bestNcc = [] (const R& r)
        {
            double best = -1.0;
            for (int lag = 0; lag < 6000; lag += 8)
            {
                double dot = 0, ea = 0, eb = 0;
                for (size_t i = (size_t) (2 * sr); i + 1 < r.out.size(); i += 2) { if (i < (size_t) lag) continue; const double a = r.out[i], c = r.in[i - (size_t) lag]; dot += a * c; ea += a * a; eb += c * c; }
                best = std::max (best, dot / std::sqrt (ea * eb + 1e-30));
            }
            return best;
        };
        auto p = defaults(); p[pRasp] = 0; p[pDead] = 0; p[pRot] = 0; p[pCreatureAmt] = 0; p[pCreature] = 5; p[pMix] = 100; p[pAutoLevel] = 0; p[pGate] = -90; p[pDeEss] = 0;
        auto r = run (p);
        const double ncc = bestNcc (r);
        check (! r.bad && ncc > 0.9, "Creature 0: your own voice comes through (best-lag correlation with the input)", ncc);
        auto q = p; q[pCreatureAmt] = 100; auto c = run (q);
        const double ncc2 = bestNcc (c);
        check (ncc2 < 0.8, "Creature 100: the creature is not your own voice", ncc2);
    }
    // Clarity brings the consonants back (more energy in the fricative window)
    {
        auto p = defaults(); p[pCreature] = 5; p[pAutoLevel] = 0;
        auto a = run (p); auto q = p; q[pClarity] = 100; auto b = run (q);
        auto fric = [] (const R& r) { double e = 0; for (int k = 0; k < 4; ++k) for (int i = (int) ((1.5 * k + 0.72) * sr + 40 * 48); i < (int) ((1.5 * k + 0.95) * sr + 40 * 48) && i < (int) r.out.size(); ++i) e += r.out[(size_t) i] * r.out[(size_t) i]; return e; };
        check (fric (b) > fric (a) * 1.2, "Clarity 100: more energy in the consonants (1.18: the creature keeps more of its own consonants, so a smaller step)", fric (b), fric (a));
        check (! b.bad && b.peak < 1.2, "Clarity 100: finite and bounded", b.peak);
    }
    // the slam stage: denser and louder, bounded
    {
        auto p = defaults(); p[pCreature] = 5; auto a = run (p); auto q = p; q[pSlam] = 100; auto b = run (q);
        check (! b.bad && b.peak < 1.2, "Slam 100: finite and bounded", b.peak);
        check (b.rms > a.rms * 1.3, "Slam 100: louder (rms)", b.rms, a.rms);
        check (b.peak / b.rms < a.peak / a.rms, "Slam 100: denser (crest factor)", b.peak / b.rms, a.peak / a.rms);
        auto z = defaults(); z[pCreature] = 5; auto zz = run (z); check (zz.out == a.out, "Slam 0 is exactly the plain creature");
    }
    // every creature at the extremes of the new controls
    for (int c = 0; c < kNumCreatures; ++c) { auto p = defaults(); p[pCreature] = (float) c; p[pCreatureAmt] = 40; p[pClarity] = 100; p[pSlam] = 100; auto r = run (p); if (r.bad || r.peak > 1.2) { printf ("FAIL creature %d extremes peak %.2f\n", c, r.peak); ++fails; } }
    printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
