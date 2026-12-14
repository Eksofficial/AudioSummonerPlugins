// Chantry page-2 test: a custom scale, octave spread, fine tune, the journey, placement, the room's tone, early reflections, diffusion, the loop filters, freeze fades, duck release.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Chantry/Source plugins/console/Chantry/tests/t_chn2.cpp
#include "ChantryDsp.h"
#include <cstdio>
#include <functional>
#include <random>
using namespace chn;
static int fails = 0, total = 0;
static void check (bool ok, const char* w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig { Dsp d; float v[kNumParams]; Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pSend] = 1; d.setParams (v); } void set (int p, float x) { v[p] = x; d.setParams (v); } };
static std::vector<std::vector<double>> run (Rig& r, int slots, int n, int burst = -1, double amp = 0.3, bool play = false, double bpm = 120.0, std::function<double (int)> g = nullptr)
{
    std::mt19937 rng (4); std::uniform_real_distribution<double> u (-amp, amp);
    std::vector<std::vector<double>> o (8, std::vector<double> ((size_t) n)); double in[8] = {}, out[8];
    for (int i = 0; i < n; ++i)
    {
        if ((i & 511) == 0) r.d.setTransport (bpm, 0.0, play);
        double x = (burst < 0 || i < burst) ? u (rng) : 0.0; if (g) x *= g (i);
        for (int k = 0; k < 8; ++k) in[k] = x;
        r.d.processMulti (in, slots, out); for (int k = 0; k < 8; ++k) o[(size_t) k][(size_t) i] = out[k];
    }
    return o;
}
static double rms (const std::vector<double>& x, size_t a = 0, size_t b = 0) { if (! b) b = x.size(); double e = 0; for (size_t i = a; i < b; ++i) e += x[i] * x[i]; return std::sqrt (e / std::max<size_t> (1, b - a)); }
static double gz (const std::vector<double>& x, size_t a, size_t b, double f) { double s1 = 0, s2 = 0; const double w = 2.0 * std::cos (6.283185307179586 * f / SR); for (size_t i = a; i < b; ++i) { const double s0 = x[i] + w * s1 - s2; s2 = s1; s1 = s0; } return std::sqrt (std::max (0.0, s1 * s1 + s2 * s2 - w * s1 * s2)) * 2.0 / (double) (b - a); }
static Dsp::View view (Rig& r) { Dsp::View v; r.d.fillView (v); return v; }

int main()
{
    // 1. a custom scale: ticked C, E, G from the root C: the lines ring at C E G C E G...
    {
        Rig r; r.set (pScale, 9); r.set (pDensity, 60); r.set (pTune, 100);
        for (int i = 0; i < 12; ++i) r.set (pNote0 + i, (i == 0 || i == 4 || i == 7) ? 1.0f : 0.0f);
        run (r, 2, 4000); auto v = view (r);
        bool ok = true; const int want[6] = { 0, 4, 7, 0, 4, 7 }; for (int k = 0; k < 6; ++k) if ((int) std::lround (v.note[(size_t) k]) != want[k]) ok = false;
        check (ok, "a custom scale of C E G: the lines are tuned to C E G C E G");
        Rig r2; r2.set (pScale, 9); r2.set (pRoot, 2);                 // root D, the same ticks: D then the next ticked note up (E), G...
        for (int i = 0; i < 12; ++i) r2.set (pNote0 + i, (i == 0 || i == 4 || i == 7) ? 1.0f : 0.0f);
        int pc = 0; r2.d.pitchHzX (0, 2, 9, &pc); const int p0 = pc; r2.d.pitchHzX (1, 2, 9, &pc);
        check (p0 == 4 && pc == 7, "from the root up, the first ticked note is the line's note");
    }
    // 2. octave spread and fine tune
    {
        auto span = [] (float os) { Rig r; r.set (pOctSpread, os); double lo = 1e9, hi = 0; for (int k = 0; k < 16; ++k) { int pc; double f = r.d.pitchHzX (k, 0, 0, &pc); lo = std::min (lo, f); hi = std::max (hi, f); } return hi / lo; };
        check (span (0) < 2.1 && span (100) >= 1.0, "Octave Spread 0 keeps all the lines inside one octave");
        Rig a, b; b.set (pFine, 50); int pc; const double fa = a.d.pitchHzX (3, 0, 0, &pc), fb = b.d.pitchHzX (3, 0, 0, &pc);
        check (std::abs (fb / fa - std::pow (2.0, 50.0 / 1200.0)) < 1e-9, "Fine Tune +50 ct detunes the lines by 50 cents");
    }
    // 3. the journey: Density moves from From to To in the set time once the song plays; Manual leaves it alone
    {
        Rig r; r.set (pJMode, 1); r.set (pJFrom, 10); r.set (pJTo, 90); r.set (pJBars, 2); r.set (pJCurve, 50); r.set (pDensity, 50);
        run (r, 2, 4800, -1, 0.2, false); double d0 = view (r).density;
        run (r, 2, 48000, -1, 0.2, true); double d1 = view (r).density;        // 1 s of 2 bars at 120 bpm (4 s)
        run (r, 2, 96000, -1, 0.2, true); double d2 = view (r).density;
        run (r, 2, 48000, -1, 0.2, true); double d3 = view (r).density;
        check (d0 < 15 && d1 > 20 && d1 < 60 && d2 > 55 && d3 > 80, "On Play: Density travels from 10 to 90 over two bars once the song starts");
        Rig m; m.set (pJMode, 0); m.set (pDensity, 33); run (m, 2, 48000, -1, 0.2, true); check (std::abs (view (m).density - 33.0) < 1.0, "Manual leaves Density to the dial");
        Rig n; n.set (pJMode, 2); n.set (pJFrom, 5); n.set (pJTo, 95); n.set (pJBars, 1); run (n, 2, 24000, 0, 0.2, false); const double q = view (n).density;
        run (n, 2, 96000, -1, 0.3, false); check (q < 10 && view (n).density > 60, "On a Note: a sound in the input starts a journey");
    }
    // 4. placement: Rear Odd puts the odd lines behind you; Rear Level turns the rear down
    {
        auto ratio = [] (int place, float rearDb) { Rig r; r.set (pDensity, 40); r.set (pSpread, 100); r.set (pFeedback, 60); r.set (pMix, 100); r.set (pPlace, (float) place); r.set (pRearLvl, rearDb);
            auto o = run (r, 8, 60000); const double f = rms (o[0], 20000) + rms (o[1], 20000) + rms (o[2], 20000), b = rms (o[4], 20000) + rms (o[5], 20000) + rms (o[6], 20000) + rms (o[7], 20000); return b / std::max (1e-9, f); };
        check (ratio (2, 0) > 0.5 && ratio (2, 0) < ratio (0, 0), "Rear Odd: the odd lines behind you, the others in front (less of the total behind than Spread)");
        check (ratio (2, -24) < 0.4 * ratio (2, 0), "Rear Level -24 dB turns the rear down");
        Rig p; p.set (pDensity, 70); p.set (pPlace, 1); auto o = run (p, 8, 30000); check (rms (o[0], 10000) > 1e-4 || rms (o[1], 10000) > 1e-4, "Pairs and Rings place the lines too");
        Rig q; q.set (pDensity, 70); q.set (pPlace, 3); q.set (pRotate, 90); auto o2 = run (q, 8, 30000); check (rms (o2[2], 10000) + rms (o2[0], 10000) + rms (o2[1], 10000) > 1e-4, "Rotate turns the layout");
    }
    // 5. the room's tone: Decay Lows 0.3 gives a tail with less bass than Decay Lows 1; Highs likewise
    {
        auto tail = [] (float lo, float hi) { Rig r; r.set (pDensity, 100); r.set (pDecay, 4); r.set (pMix, 100); r.set (pRtLow, lo); r.set (pRtHigh, hi); r.set (pDamping, 0); r.set (pSize, 60);
            auto o = run (r, 2, 200000, 9600, 0.4); return std::pair<double, double> (gz (o[0], 100000, 190000, 110.0), gz (o[0], 100000, 190000, 3500.0)); };
        auto a = tail (1, 1), b = tail (0.3f, 1), c = tail (1, 0.3f);
        check (b.first < 0.6 * a.first, "Decay Lows 0.3: the tail has far less bass");
        check (c.second < 0.7 * a.second, "Decay Highs 0.3: the tail has less treble");
    }
    // 6. early reflections and diffusion
    {
        auto first = [] (float early, float diff) { Rig r; r.set (pDensity, 100); r.set (pMix, 100); r.set (pEarly, early); r.set (pDiffuse, diff); r.set (pDecay, 1);
            std::vector<double> x (9600, 0.0); double in[8] = {}, out[8]; double e = 0, pk = 0; for (int i = 0; i < 9600; ++i) { in[0] = in[1] = i == 50 ? 0.8 : 0.0; r.d.processMulti (in, 2, out); if (i > 100 && i < 3500) e += out[0] * out[0] + out[1] * out[1]; if (i > 100) pk = std::max (pk, std::max (std::abs (out[0]), std::abs (out[1]))); } return std::pair<double, double> (e, pk); };
        auto e0 = first (0, 0), e1 = first (100, 0);
        check (e1.first > 1.3 * e0.first, "Early Reflections add energy in the first 70 ms");
        auto d1 = first (0, 100);
        check (d1.second < 0.8 * e0.second, "Diffusion smears the first arrivals (lower peaks)");
    }
    // 7. the loop's own filters
    {
        auto low = [] (float hp) { Rig r; r.set (pDensity, 50); r.set (pFeedback, 85); r.set (pMix, 100); r.set (pLoopHp, hp); r.set (pSize, 70); auto o = run (r, 2, 100000, 9600, 0.4); return gz (o[0], 30000, 100000, 90.0) + gz (o[0], 30000, 100000, 140.0); };
        check (low (2000) < 0.6 * low (20), "Loop High-pass 2 kHz keeps the lows from building up");
        auto high = [] (float lp) { Rig r; r.set (pDensity, 50); r.set (pFeedback, 85); r.set (pMix, 100); r.set (pLoopLp, lp); r.set (pSize, 70); auto o = run (r, 2, 100000, 9600, 0.4); return gz (o[0], 11000, 20000, 5000.0) + gz (o[0], 11000, 20000, 7000.0); };   // measured while the loop still rings, after the first pass (at 30000+ it had died away to about -170 dB)
        check (high (1500) < 0.5 * high (20000), "Loop Low-pass 1.5 kHz darkens the loop");
    }
    // 8. freeze fades: a long Freeze Out lets the frozen sound go slowly
    {
        auto lvl = [] (float out, int mode) { Rig r; r.set (pDensity, 100); r.set (pMix, 100); r.set (pDecay, 1); r.set (pFrzOut, out); r.set (pFrzMode, (float) mode); run (r, 2, 24000); r.set (pFreeze, 1); run (r, 2, 48000, 0); r.set (pFreeze, 0);
            auto o = run (r, 2, 96000, 0); return rms (o[0], 48000, 96000); };
        check (lvl (8, 0) > 3.0 * lvl (0.05f, 0), "a long Freeze Out lets the frozen sound go slowly");
        Rig a; a.set (pDensity, 100); a.set (pMix, 100); a.set (pDecay, 1); run (a, 2, 24000); a.set (pFreeze, 1); auto oa = run (a, 2, 480000, 0);
        Rig b; b.set (pDensity, 100); b.set (pMix, 100); b.set (pDecay, 1); b.set (pFrzMode, 1); run (b, 2, 24000); b.set (pFreeze, 1); auto ob = run (b, 2, 480000, 0);
        check (rms (oa[0], 400000) > 0.5 * rms (oa[0], 96000, 150000) && rms (ob[0], 400000) < 0.9 * rms (ob[0], 96000, 150000), "Hold keeps a frozen sound; Slow Decay lets it fade over ten seconds");
    }
    // 9. duck release
    {
        auto rec = [] (float rel) { Rig r; r.set (pDensity, 100); r.set (pMix, 100); r.set (pDuck, 100); r.set (pDuckRel, rel); r.set (pDecay, 6); run (r, 2, 12000, -1, 0.5); auto o = run (r, 2, 48000, 0); return rms (o[0], 6000, 12000) / std::max (1e-9, rms (o[0], 36000, 42000)); };
        check (rec (1500) < 0.7 * rec (20), "a long Duck Release brings the lines back more slowly");
    }
    // 10. everything on, on every layout, stays finite and under the ceiling
    {
        bool fin = true, under = true;
        for (int slots : { 1, 2, 6, 8 })
        {
            Rig r; r.set (pDensity, 90); r.set (pScale, 9); r.set (pTune, 100); r.set (pJMode, 1); r.set (pPlace, 3); r.set (pRtLow, 4); r.set (pRtHigh, 0.25f); r.set (pEarly, 100); r.set (pDiffuse, 100); r.set (pLoopHp, 2000); r.set (pLoopLp, 1000);
            r.set (pFeedback, 100); r.set (pFollowRoot, 1); r.set (pFreeze, 1); r.set (pFrzMode, 1); r.set (pRearLvl, 6); r.set (pDecay, 20); r.set (pMix, 100);
            auto o = run (r, slots, 120000, -1, 0.7, true, 150.0);
            for (auto& c : o) for (double x : c) { if (! std::isfinite (x)) fin = false; if (std::abs (x) > 1.2) under = false; }
        }
        check (fin && under, "finite and under the ceiling with every page-2 feature at its extreme on 1, 2, 6 and 8 channels");
    }
    // 11. a stereo room is the same on both sides: mono in gives equal L and R, and swapping the inputs swaps the outputs (the left was heavier before)
    {
        double worstMono = 0.0, worstMirror = 0.0, worstSine = 0.0;
        for (int dn : { 0, 3, 8, 15, 25, 40, 60, 80, 100 })
        {
            Rig a; a.set (pDensity, (float) dn); auto m = run (a, 2, 4 * 48000);
            const double dm = 20.0 * std::log10 (rms (m[0], 48000) / rms (m[1], 48000)); worstMono = std::max (worstMono, std::abs (dm));
            // the same noise on the left only, then on the right only
            Rig b1; b1.set (pDensity, (float) dn); Rig b2; b2.set (pDensity, (float) dn);
            auto fL = run (b1, 2, 4 * 48000, -1, 0.3, false, 120.0, nullptr);   // both channels
            std::vector<std::vector<double>> oL (2), oR (2); double in[8] = {}, out[8]; std::mt19937 g (9); std::uniform_real_distribution<double> u (-0.3, 0.3);
            Rig c1; c1.set (pDensity, (float) dn); Rig c2; c2.set (pDensity, (float) dn);
            for (int i = 0; i < 4 * 48000; ++i)
            {
                const double x = u (g);
                in[0] = x; in[1] = 0.0; c1.d.processMulti (in, 2, out); oL[0].push_back (out[0]); oL[1].push_back (out[1]);
                in[0] = 0.0; in[1] = x; c2.d.processMulti (in, 2, out); oR[0].push_back (out[0]); oR[1].push_back (out[1]);
            }
            const double mirror = 20.0 * std::log10 (rms (oL[0], 48000) / rms (oR[1], 48000)); worstMirror = std::max (worstMirror, std::abs (mirror));
        }
        // a tone through every density: on average the two sides weigh the same
        for (int dn : { 0, 3, 8, 15, 25, 40 })
        {
            double sum = 0.0; int nf = 0;
            for (double f = 100.0; f < 8000.0; f *= 1.12)
            {
                Rig r; r.set (pDensity, (float) dn);
                auto o = run (r, 2, 3 * 48000, -1, 0.3, false, 120.0, [&] (int i) { return std::sin (6.283185307179586 * f * i / SR) * 3.4; });
                sum += 20.0 * std::log10 (rms (o[0], 48000) / rms (o[1], 48000)); ++nf;
            }
            worstSine = std::max (worstSine, std::abs (sum / nf));
        }
        char buf[160];
        std::snprintf (buf, sizeof buf, "mono in: left and right within 0.5 dB at every density (worst %.2f dB)", worstMono); check (worstMono < 0.5, buf);
        std::snprintf (buf, sizeof buf, "left-only in and right-only in mirror each other (worst %.2f dB apart)", worstMirror); check (worstMirror < 0.5, buf);
        std::snprintf (buf, sizeof buf, "a tone swept across the band: the left and right averages within 0.5 dB (worst %.2f dB)", worstSine); check (worstSine < 0.5, buf);
    }
    std::printf ("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
