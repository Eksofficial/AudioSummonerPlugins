// Offline test for the Shroom engine (plain C++, no JUCE).
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Shroom/Source plugins/cantrips3/Shroom/tests/t_shr.cpp -o t_shr && ./t_shr
// SYNTHETIC sounds only (noise-burst hits, sines, a tremolo): this shows the maths and timing work, not how it sounds
// on real drums, voices or a mix in a DAW.

#include "ShroomDsp.h"
#include <chrono>
#include <cstdio>

using namespace shr;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; v[(size_t) pCeiling] = 0; return v; }
static void setCell (std::vector<float>& p, int ph, int b, float g, float s = 0.0f) { p[(size_t) cellParam (ph, b, fGain)] = g; p[(size_t) cellParam (ph, b, fSqueeze)] = s; }
static std::vector<double> run (Dsp& d, const std::vector<double>& in, const std::vector<float>& p)
{
    d.setParams (p.data()); std::vector<double> y (in.size()); double o[sk::MaxOut];
    for (size_t i = 0; i < in.size(); ++i) { d.process (in[i], in[i], o); y[i] = o[0]; }
    return y;
}
static std::vector<double> sine (double sr, double len, double f, double amp) { std::vector<double> x ((size_t) (len * sr)); for (size_t i = 0; i < x.size(); ++i) x[i] = amp * std::sin (6.2831853 * f * (double) i / sr); return x; }
static double rmsDb (const std::vector<double>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < x.size(); ++i) s += x[i] * x[i]; return 10 * std::log10 (s / std::max<size_t> (1, b - a) + 1e-18); }
static double peakDb (const std::vector<double>& x, size_t a, size_t b) { double m = 0; for (size_t i = a; i < b && i < x.size(); ++i) m = std::max (m, std::abs (x[i])); return 20 * std::log10 (m + 1e-12); }
static bool finite (const std::vector<double>& x) { for (double v : x) if (! std::isfinite (v)) return false; return true; }
// noise-burst hits every 0.5 s from 0.2 s
static std::vector<double> hits (double sr, double len, double amp = 0.3)
{
    sk::Rng r; r.seed (11); std::vector<double> x ((size_t) (len * sr), 0.0);
    for (double t0 = 0.2; t0 < len - 0.5; t0 += 0.5)
        for (size_t i = (size_t) (t0 * sr); i < (size_t) ((t0 + 0.02) * sr) && i < x.size(); ++i)
            x[i] = amp * r.bip() * std::exp (-(double) (i - (size_t) (t0 * sr)) / (0.002 * sr));
    return x;
}
// gain at a frequency of the whole plugin, in dB, for one setting
static double responseDb (double sr, double f, const std::vector<float>& p)
{
    const auto in = sine (sr, 1.5, f, 0.1); Dsp d; d.prepare (sr); const auto y = run (d, in, p);
    return rmsDb (y, (size_t) (0.8 * sr), in.size()) - rmsDb (in, (size_t) (0.8 * sr), in.size());
}

int main()
{
    const double sr = 48000.0;

    // 1. flat: the input, delayed
    {
        std::vector<double> in = hits (sr, 3.0); const auto s = sine (sr, 3.0, 300.0, 0.1); for (size_t i = 0; i < in.size(); ++i) in[i] += s[i];
        Dsp d; d.prepare (sr); auto y = run (d, in, defaults());
        const int lat = d.getLatencySamples(); double md = 0;
        for (size_t i = (size_t) lat + 4800; i < in.size(); ++i) md = std::max (md, std::abs (y[i] - in[i - (size_t) lat]));
        std::printf ("flat: biggest difference from the delayed input %.2e (latency %d)\n", md, lat);
        CHECK (md < 1e-9, "not transparent when flat");
    }
    // 2. every band: a Tail cell of +/-6 dB moves its own frequency and not the far ones
    for (int b = 0; b < kBands; ++b)
        for (float g : { 6.0f, -6.0f })
        {
            auto p = defaults(); setCell (p, phTail, b, g);
            const double hz = kTargetHz[b];
            const double own = responseDb (sr, hz, p);
            const double far = responseDb (sr, b >= 4 ? 400.0 : 6400.0, p);   // (a bell's leak into the far side; the shelf ends reach one end)
            if (g > 0 && (b == 0 || b == 3 || b == 7)) std::printf ("band %d (%s Hz) %+0.0f dB: at its own frequency %+.2f dB, 3 octaves away %+.2f dB\n", b, kBandNames[b], g, own, far);
            CHECK (std::abs (own - g) < 1.0, "band %d %+.0f dB reads %+.2f dB at its own frequency", b, g, own);
            if (b >= 2 && b <= 5) CHECK (std::abs (far) < 1.2, "band %d leaks %+.2f dB far away", b, far);
        }
    // 3. phases: an Attack cell changes the hit and leaves a steady sound alone; a Tail cell the other way
    {
        const double f = 1600.0;
        // a steady sine with a 1.6 kHz burst hit on top: build hits of a sine burst
        std::vector<double> in ((size_t) (4 * sr), 0.0); const auto pad = sine (sr, 4.0, 1000.0, 0.02);
        for (size_t i = 0; i < in.size(); ++i) in[i] = pad[i];
        for (double t0 : { 1.0, 2.0, 3.0 }) for (size_t i = (size_t) (t0 * sr); i < (size_t) ((t0 + 0.05) * sr); ++i) in[i] += 0.3 * std::sin (6.2831853 * f * (double) i / sr) * std::exp (-(double) (i - (size_t) (t0 * sr)) / (0.01 * sr));
        auto flat = defaults(); Dsp a; a.prepare (sr); auto y0 = run (a, in, flat);
        auto p = defaults(); setCell (p, phAttack, 4, 9.0f);
        Dsp b; b.prepare (sr); auto y1 = run (b, in, p);
        const int lat = a.getLatencySamples();
        const size_t t0 = (size_t) (2.0 * sr) + (size_t) lat;
        const double hit0 = peakDb (y0, t0, t0 + (size_t) (0.01 * sr)), hit1 = peakDb (y1, t0, t0 + (size_t) (0.01 * sr));
        std::printf ("Attack 1.6k +9 dB: the hit's first 10 ms peak %.1f -> %.1f dB\n", hit0, hit1);
        CHECK (hit1 > hit0 + 3.0, "an Attack cell does not lift the hit");
        const double pad0 = rmsDb (y0, (size_t) (1.5 * sr), (size_t) (1.9 * sr)), pad1 = rmsDb (y1, (size_t) (1.5 * sr), (size_t) (1.9 * sr));
        CHECK (std::abs (pad1 - pad0) < 0.3, "an Attack cell changes steady sound by %.2f dB", pad1 - pad0);
        // a Tail cell at 1 kHz moves the steady sound
        auto q = defaults(); setCell (q, phTail, 3, -6.0f); Dsp c; c.prepare (sr); auto y2 = run (c, in, q);
        const double pad2 = rmsDb (y2, (size_t) (1.5 * sr), (size_t) (1.9 * sr));
        std::printf ("Tail 800 -6 dB on a steady 1 kHz sine: %+.2f dB\n", pad2 - pad0);
        CHECK (pad2 < pad0 - 3.0, "a Tail cell does not move steady sound");
    }
    // 4. squeeze: compress holds a fluctuating band toward its average, expand pushes it away
    {
        // 1 kHz with a 2 Hz tremolo 12 dB deep
        std::vector<double> in ((size_t) (8 * sr)); for (size_t i = 0; i < in.size(); ++i) { const double t = (double) i / sr; const double a = std::pow (10.0, (-6.0 - 12.0 * (0.5 + 0.5 * std::sin (6.2831853 * 2.0 * t))) / 20.0); in[i] = a * std::sin (6.2831853 * 1000.0 * t); }
        auto depth = [&] (float squeeze)
        {
            auto p = defaults(); setCell (p, phTail, 3, 0.0f, squeeze); setCell (p, phTail, 4, 0.0f, squeeze);
            Dsp d; d.prepare (sr); auto y = run (d, in, p);
            double lo = 1e9, hi = -1e9; const size_t w = (size_t) (0.02 * sr);
            for (size_t i = (size_t) (4 * sr); i + w < y.size(); i += w) { const double r = rmsDb (y, i, i + w); lo = std::min (lo, r); hi = std::max (hi, r); }
            return hi - lo;
        };
        const double d0 = depth (0.0f), dc = depth (100.0f), de = depth (-100.0f);
        std::printf ("a 12 dB tremolo through Tail 800 and 1.6k: depth %.1f dB (squeeze 0), %.1f dB (+100 %%), %.1f dB (-100 %%)\n", d0, dc, de);
        CHECK (std::abs (d0 - 12.0) < 1.5, "the tremolo is not what was fed (%.1f dB)", d0);
        CHECK (dc < d0 - 5.0, "squeeze +100 does not compress");
        CHECK (de > d0 + 5.0, "squeeze -100 does not expand");
    }
    // 5. the squeeze by phase: compressing the Attack of a band turns a hit in it down, expanding turns it up
    {
        std::vector<double> in ((size_t) (4 * sr), 0.0); const double f = 1600.0;
        for (double t0 : { 0.5, 1.5, 2.5, 3.5 }) for (size_t i = (size_t) (t0 * sr); i < (size_t) ((t0 + 0.05) * sr); ++i) in[i] = 0.3 * std::sin (6.2831853 * f * (double) i / sr) * std::exp (-(double) (i - (size_t) (t0 * sr)) / (0.01 * sr));
        auto peak = [&] (float sq)
        {
            auto p = defaults(); setCell (p, phAttack, 4, 0.0f, sq);
            Dsp d; d.prepare (sr); auto y = run (d, in, p); const size_t t0 = (size_t) (2.5 * sr) + (size_t) d.getLatencySamples();
            return peakDb (y, t0, t0 + (size_t) (0.02 * sr));
        };
        const double p0 = peak (0.0f), pc = peak (100.0f), pe = peak (-100.0f);
        std::printf ("a 1.6 kHz hit with the Attack 1.6k cell squeezed: peak %.1f dB flat, %.1f dB (+100 %%), %.1f dB (-100 %%)\n", p0, pc, pe);
        CHECK (pc < p0 - 2.5 && pe > p0 + 3.0, "the squeeze by phase does not shape the hit");
    }
    // 6. Match keeps the level; Mix 0 is the original
    {
        const auto in = sine (sr, 4.0, 900.0, 0.1);
        auto p = defaults(); for (int b = 0; b < kBands; ++b) setCell (p, phTail, b, 9.0f);
        Dsp a; a.prepare (sr); auto y = run (a, in, p);
        auto q = p; q[(size_t) pMatch] = 1; Dsp b2; b2.prepare (sr); auto ym = run (b2, in, q);
        const double lin = rmsDb (in, (size_t) (3 * sr), in.size());
        std::printf ("all Tail +9 dB: level change %+.1f dB without Match, %+.1f dB with Match\n", rmsDb (y, (size_t) (3 * sr), y.size()) - lin, rmsDb (ym, (size_t) (3 * sr), ym.size()) - lin);
        CHECK (std::abs (rmsDb (ym, (size_t) (3 * sr), ym.size()) - lin) < 1.0, "Match does not hold the level");
        auto m = p; m[(size_t) pMix] = 0; Dsp c; c.prepare (sr); auto ym0 = run (c, in, m);
        double md = 0; const int lat = c.getLatencySamples(); for (size_t i = (size_t) lat + 4800; i < in.size(); ++i) md = std::max (md, std::abs (ym0[i] - in[i - (size_t) lat]));
        CHECK (md < 1e-9, "Mix 0 is not the original (%.2e)", md);
    }
    // 7. extremes, every preset, repeatable, CPU, sample rates, silence, retuning while running
    {
        const auto in = hits (sr, 4.0); std::vector<double> mixed (in.size()); const auto pad = sine (sr, 4.0, 700.0, 0.05); for (size_t i = 0; i < in.size(); ++i) mixed[i] = in[i] + pad[i];
        std::vector<std::vector<float>> sets; std::vector<const char*> names;
        for (const auto& pr : presets()) { auto q = defaults(); for (auto& pv : pr.values) q[(size_t) pv.first] = pv.second; sets.push_back (q); names.push_back (pr.name); }
        { auto q = defaults(); for (int p2 = 0; p2 < kPhases; ++p2) for (int b = 0; b < kBands; ++b) setCell (q, p2, b, 18.0f, 100.0f); sets.push_back (q); names.push_back ("all +18 dB, squeeze 100"); }
        { auto q = defaults(); for (int p2 = 0; p2 < kPhases; ++p2) for (int b = 0; b < kBands; ++b) setCell (q, p2, b, -18.0f, -100.0f); sets.push_back (q); names.push_back ("all -18 dB, squeeze -100"); }
        double worst = 0;
        for (size_t k = 0; k < sets.size(); ++k)
        {
            Dsp a, b; a.prepare (sr); b.prepare (sr);
            const auto t0 = std::chrono::steady_clock::now(); auto ya = run (a, mixed, sets[k]); auto yb = run (b, mixed, sets[k]);
            worst = std::max (worst, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 2 / (mixed.size() / sr) * 100.0);
            double pk = 0; for (double v : ya) pk = std::max (pk, std::abs (v));
            CHECK (finite (ya), "%s not finite", names[k]); CHECK (pk <= 1.0 + 1e-9, "%s peaks %.3f", names[k], pk); CHECK (ya == yb, "%s not repeatable", names[k]);
        }
        std::printf ("%zu settings ok; worst CPU %.2f %% of real time\n", sets.size(), worst);
        std::vector<double> sil ((size_t) (2 * sr), 0.0); Dsp s; s.prepare (sr); auto ys = run (s, sil, sets.back());
        double pk = 0; for (double v : ys) pk = std::max (pk, std::abs (v)); CHECK (pk < 1e-12, "silence in is not silence out");
        for (double r : { 44100.0, 96000.0 }) { Dsp d; d.prepare (r); auto yy = run (d, hits (r, 2.0), sets[sets.size() - 2]); CHECK (finite (yy), "not finite at %.0f", r); }
        Dsp d; d.prepare (sr); double o[sk::MaxOut]; auto q = defaults(); sk::Rng rg; rg.seed (5);
        for (size_t i = 0; i < mixed.size(); ++i)
        {
            if (i % 6000 == 0) { for (int k = 0; k < kCells * 2; ++k) q[(size_t) k] = (float) rg.range (k % 2 ? -100 : -18, k % 2 ? 100 : 18); d.setParams (q.data()); }
            d.process (mixed[i], mixed[i], o); CHECK (std::isfinite (o[0]), "not finite while the grid changes");
        }
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
