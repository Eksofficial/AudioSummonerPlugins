// Offline test for the Temper engine (plain C++, no JUCE).
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Temper/Source plugins/cantrips3/Temper/tests/t_tpr.cpp -o t_tpr && ./t_tpr
// SYNTHETIC sounds only (decaying tone bursts, noise-burst hits, sines): this shows the maths and timing work, not how it
// sounds on real drums, foley or a mix in a DAW.

#include "TemperDsp.h"
#include <chrono>
#include <cstdio>

using namespace tpr;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; v[(size_t) pCeiling] = 0; return v; }
static void setBand (std::vector<float>& p, int b, float atk, float sus, float lvl = 0.0f) { p[(size_t) bandParam (b, fAttack)] = atk; p[(size_t) bandParam (b, fSustain)] = sus; p[(size_t) bandParam (b, fLevel)] = lvl; }
static std::vector<double> run (Dsp& d, const std::vector<double>& in, const std::vector<float>& p, std::vector<double>* outR = nullptr, const std::vector<double>* inR = nullptr)
{
    d.setParams (p.data()); std::vector<double> y (in.size()); if (outR) outR->assign (in.size(), 0.0); double o[sk::MaxOut];
    for (size_t i = 0; i < in.size(); ++i) { d.process (in[i], inR ? (*inR)[i] : in[i], o); y[i] = o[0]; if (outR) (*outR)[i] = o[1]; }
    return y;
}
static double peakDb (const std::vector<double>& x, size_t a, size_t b) { double m = 0; for (size_t i = a; i < b && i < x.size(); ++i) m = std::max (m, std::abs (x[i])); return 20 * std::log10 (m + 1e-12); }
static double rmsDb (const std::vector<double>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < x.size(); ++i) s += x[i] * x[i]; return 10 * std::log10 (s / std::max<size_t> (1, b - a) + 1e-18); }
static bool finite (const std::vector<double>& x) { for (double v : x) if (! std::isfinite (v)) return false; return true; }
static std::vector<double> sine (double sr, double len, double f, double amp) { std::vector<double> x ((size_t) (len * sr)); for (size_t i = 0; i < x.size(); ++i) x[i] = amp * std::sin (6.2831853 * f * (double) i / sr); return x; }
// a tone burst with a fast attack and an exponential decay (tau seconds), at times t0, t0 + 1, ...; each lasts 0.6 s
static std::vector<double> bursts (double sr, double len, double f, double amp, double tau = 0.08)
{
    std::vector<double> x ((size_t) (len * sr), 0.0);
    for (double t0 = 0.5; t0 + 0.7 < len; t0 += 1.0)
        for (size_t i = (size_t) (t0 * sr); i < (size_t) ((t0 + 0.6) * sr); ++i)
        { const double t = (double) i / sr - t0; x[i] = amp * std::sin (6.2831853 * f * t) * std::exp (-t / tau) * std::min (1.0, t / 0.0005); }
    return x;
}
[[maybe_unused]] static double goertzel (const std::vector<double>& x, size_t a, size_t b, double f, double sr)
{
    double re = 0, im = 0; for (size_t i = a; i < b && i < x.size(); ++i) { const double w = 6.2831853 * f * (double) i / sr; re += x[i] * std::cos (w); im += x[i] * std::sin (w); }
    return 20 * std::log10 (std::sqrt (re * re + im * im) / std::max<size_t> (1, b - a) + 1e-12);
}

int main()
{
    const double sr = 48000.0; const double len = 4.5;
    const auto mid = bursts (sr, len, 1000.0, 0.3), low = bursts (sr, len, 70.0, 0.3), high = bursts (sr, len, 6000.0, 0.3);

    // 1. flat: the input, delayed, exactly (and Mix 0 and a Match with everything flat)
    {
        std::vector<double> in = mid; const auto s = sine (sr, len, 300.0, 0.05); for (size_t i = 0; i < in.size(); ++i) in[i] += s[i];
        Dsp d; d.prepare (sr); auto y = run (d, in, defaults());
        const int lat = d.getLatencySamples(); double md = 0;
        for (size_t i = (size_t) lat + 4800; i < in.size(); ++i) md = std::max (md, std::abs (y[i] - in[i - (size_t) lat]));
        std::printf ("flat: biggest difference from the delayed input %.2e (latency %d)\n", md, lat);
        CHECK (md < 1e-9, "not transparent when flat");
    }
    // 2. Attack: lifts the first moments of a burst in its band; steady sound is untouched
    {
        auto flat = defaults(); Dsp a; a.prepare (sr); auto y0 = run (a, mid, flat);
        auto up = defaults(); setBand (up, bMid, 100, 0); Dsp b; b.prepare (sr); auto y1 = run (b, mid, up);
        auto dn = defaults(); setBand (dn, bMid, -100, 0); Dsp c; c.prepare (sr); auto y2 = run (c, mid, dn);
        const size_t t0 = (size_t) (2.5 * sr) + (size_t) a.getLatencySamples(), t1 = t0 + (size_t) (0.015 * sr);
        const double p0 = peakDb (y0, t0, t1), p1 = peakDb (y1, t0, t1), p2 = peakDb (y2, t0, t1);
        std::printf ("a 1 kHz burst, Attack on the Mid band: first 15 ms peak %.1f dB flat, %.1f dB (+100 %%), %.1f dB (-100 %%)\n", p0, p1, p2);
        CHECK (p1 > p0 + 4.0, "Attack +100 does not lift the attack (%.1f dB)", p1 - p0);
        CHECK (p2 < p0 - 4.0, "Attack -100 does not soften the attack (%.1f dB)", p2 - p0);
        // a steady sine is the same with or without Attack
        const auto st = sine (sr, 3.0, 1000.0, 0.1); Dsp e, f2; e.prepare (sr); f2.prepare (sr); auto s0 = run (e, st, flat), s1 = run (f2, st, up);
        const double dd = rmsDb (s1, (size_t) (2 * sr), st.size()) - rmsDb (s0, (size_t) (2 * sr), st.size());
        std::printf ("a steady sine with Attack +100: %+.2f dB\n", dd);
        CHECK (std::abs (dd) < 0.3, "Attack changes a steady sound by %.2f dB", dd);
    }
    // 3. Sustain: lifts or shortens the tail
    {
        auto flat = defaults(); Dsp a; a.prepare (sr); auto y0 = run (a, mid, flat);
        auto up = defaults(); setBand (up, bMid, 0, 100); Dsp b; b.prepare (sr); auto y1 = run (b, mid, up);
        auto dn = defaults(); setBand (dn, bMid, 0, -100); Dsp c; c.prepare (sr); auto y2 = run (c, mid, dn);
        const size_t lat = (size_t) a.getLatencySamples();
        const size_t t0 = (size_t) (2.5 * sr) + lat + (size_t) (0.15 * sr), t1 = t0 + (size_t) (0.15 * sr);   // the decay, 150 to 300 ms after the attack
        const double r0 = rmsDb (y0, t0, t1), r1 = rmsDb (y1, t0, t1), r2 = rmsDb (y2, t0, t1);
        std::printf ("the tail 150 to 300 ms after the attack, Sustain on the Mid band: %.1f dB flat, %.1f dB (+100 %%), %.1f dB (-100 %%)\n", r0, r1, r2);
        CHECK (r1 > r0 + 3.0, "Sustain +100 does not lift the tail");
        CHECK (r2 < r0 - 3.0, "Sustain -100 does not shorten the tail");
    }
    // 4. no threshold: a quiet hit and a loud one are shaped alike
    {
        auto up = defaults(); setBand (up, bMid, 100, 0);
        double d[2]; int k = 0;
        for (double amp : { 0.01, 0.06 })
        {
            const auto in = bursts (sr, len, 1000.0, amp);
            Dsp a, b; a.prepare (sr); b.prepare (sr); auto y0 = run (a, in, defaults()), y1 = run (b, in, up);
            const size_t t0 = (size_t) (2.5 * sr) + (size_t) a.getLatencySamples(), t1 = t0 + (size_t) (0.015 * sr);
            d[k++] = peakDb (y1, t0, t1) - peakDb (y0, t0, t1);
        }
        std::printf ("Attack +100 on a hit at 0.01 and at 0.06: %+.1f dB and %+.1f dB\n", d[0], d[1]);
        CHECK (std::abs (d[0] - d[1]) < 2.0, "the shaping depends on the level (%.1f against %.1f)", d[0], d[1]);
    }
    // 5. the bands are independent: a hit in the Low band is only shaped by the Low band
    {
        auto lowUp = defaults(); setBand (lowUp, bLow, 100, 0);
        auto highUp = defaults(); setBand (highUp, bHigh, 100, 0);
        Dsp a, b, c; a.prepare (sr); b.prepare (sr); c.prepare (sr);
        auto y0 = run (a, low, defaults()), yl = run (b, low, lowUp), yh = run (c, low, highUp);
        const size_t t0 = (size_t) (2.5 * sr) + (size_t) a.getLatencySamples(), t1 = t0 + (size_t) (0.04 * sr);
        std::printf ("a 70 Hz hit: Attack on Low %+.1f dB, Attack on High %+.1f dB\n", peakDb (yl, t0, t1) - peakDb (y0, t0, t1), peakDb (yh, t0, t1) - peakDb (y0, t0, t1));
        CHECK (peakDb (yl, t0, t1) - peakDb (y0, t0, t1) > 3.0, "the Low band does not shape a low hit");
        CHECK (std::abs (peakDb (yh, t0, t1) - peakDb (y0, t0, t1)) < 1.0, "the High band shapes a low hit");
    }
    // 6. the split adds back flat: Level 0.1 dB turns the bands on; a sweep of sines keeps its level
    {
        auto p = defaults(); setBand (p, bMid, 0, 0, 0.1f);
        double worst = 0;
        for (double f : { 40.0, 100.0, 150.0, 300.0, 1000.0, 2500.0, 3000.0, 4000.0, 9000.0, 15000.0 })
        {
            const auto in = sine (sr, 1.5, f, 0.1); Dsp d; d.prepare (sr); auto y = run (d, in, p);
            worst = std::max (worst, std::abs (rmsDb (y, (size_t) (0.8 * sr), in.size()) - rmsDb (in, (size_t) (0.8 * sr), in.size()) - (f > 400 && f < 2500 ? 0.1 : 0.0)));
        }
        std::printf ("the three bands summed: worst level error across 40 Hz to 15 kHz %.2f dB\n", worst);
        CHECK (worst < 0.5, "the split does not add back flat (%.2f dB)", worst);
    }
    // 7. Solo, Delta Listen and Floor
    {
        const auto in = sine (sr, 2.0, 12000.0, 0.1);
        auto p = defaults(); p[(size_t) bandParam (bMid, fSolo)] = 1;
        Dsp d; d.prepare (sr); auto y = run (d, in, p);
        std::printf ("a 12 kHz sine with only Mid soloed: %.1f dB\n", rmsDb (y, (size_t) (1 * sr), in.size()));
        CHECK (rmsDb (y, (size_t) (1 * sr), in.size()) < -55.0, "Solo lets another band through");
        auto q = defaults(); q[(size_t) pDelta] = 1;
        Dsp e; e.prepare (sr); auto yd = run (e, mid, q);
        CHECK (rmsDb (yd, 0, yd.size()) < -120.0, "Delta Listen is not silent when everything is flat (%.1f dB)", rmsDb (yd, 0, yd.size()));
        std::vector<double> mq (mid.size()); for (size_t i = 0; i < mid.size(); ++i) mq[i] = mid[i] * 0.1;
        auto q2 = q; setBand (q2, bMid, 100, 0); Dsp f; f.prepare (sr); auto yd2 = run (f, mq, q2);
        const size_t t0 = (size_t) (2.5 * sr) + (size_t) f.getLatencySamples();
        const double during = peakDb (yd2, t0, t0 + (size_t) (0.02 * sr)), between = peakDb (yd2, (size_t) (3.5 * sr) + (size_t) (0.9 * sr), (size_t) (3.5 * sr) + (size_t) (0.99 * sr));
        std::printf ("Delta Listen with Attack +100: %.1f dB during the attack, %.1f dB in the silence\n", during, between);
        CHECK (during > -40.0 && between < -90.0, "Delta Listen does not show just the change");
        // Floor: noise under the floor is not boosted by Sustain +100
        sk::Rng r; r.seed (4); std::vector<double> nz ((size_t) (3 * sr)); for (auto& v : nz) v = 0.0003 * r.bip();   // about -70 dB
        auto u = defaults(); setBand (u, bMid, 0, 100); setBand (u, bHigh, 0, 100); setBand (u, bLow, 0, 100);
        Dsp g; g.prepare (sr); auto yn = run (g, nz, u);
        std::printf ("-70 dB noise with Sustain +100 and Floor -60: %+.2f dB\n", rmsDb (yn, (size_t) sr, nz.size()) - rmsDb (nz, (size_t) sr, nz.size()));
        CHECK (std::abs (rmsDb (yn, (size_t) sr, nz.size()) - rmsDb (nz, (size_t) sr, nz.size())) < 1.0, "Floor does not hold the noise");
    }
    // 8. stereo: Linked gives both channels the same gain; Dual shapes a hit in one channel only; Mid-Side shapes the sides on their own
    {
        const auto z = std::vector<double> (mid.size(), 0.0);
        auto p = defaults(); setBand (p, bMid, 100, 0);
        auto peakL = [&] (int mode, const std::vector<double>& l, const std::vector<double>& r, int ch)
        {
            auto q = p; q[(size_t) pStereo] = (float) mode; Dsp d, d0; d.prepare (sr); d0.prepare (sr); std::vector<double> yr, y0r;
            auto yl = run (d, l, q, &yr, &r); auto zl = run (d0, l, defaults(), &y0r, &r);
            const size_t t0 = (size_t) (2.5 * sr) + (size_t) d.getLatencySamples(), t1 = t0 + (size_t) (0.015 * sr);
            return ch == 0 ? peakDb (yl, t0, t1) - peakDb (zl, t0, t1) : peakDb (yr, t0, t1) - peakDb (y0r, t0, t1);
        };
        // a hit in the left only
        const double linkedR = peakL (smLinked, mid, z, 1), dualR = peakL (smDual, mid, z, 1), dualL = peakL (smDual, mid, z, 0);
        std::printf ("a hit in the left only, Attack +100: Dual shapes the left %+.1f dB; Linked gives the (silent) right %+.0f dB of gain\n", dualL, linkedR);
        CHECK (dualL > 4.0, "Dual does not shape the hit");
        (void) dualR;
        // a hit that is only in the sides (L = -R): Mid-Side shapes it, Linked also (the louder channel), both lift it
        std::vector<double> negMid (mid.size()); for (size_t i = 0; i < mid.size(); ++i) negMid[i] = -mid[i];
        const double ms = peakL (smMidSide, mid, negMid, 0), lk = peakL (smLinked, mid, negMid, 0);
        std::printf ("a hit only in the sides (L = -R): Mid-Side %+.1f dB, Linked %+.1f dB\n", ms, lk);
        CHECK (ms > 4.0 && lk > 4.0, "a side-only hit is not shaped");
        // Mid-Side shapes a middle-only hit just as Linked does
        const double msMid = peakL (smMidSide, mid, mid, 0);
        CHECK (msMid > 4.0, "Mid-Side does not shape a middle hit");
    }
    // 9. Match, Mix 0
    {
        const auto in = sine (sr, 4.0, 900.0, 0.1);
        auto p = defaults(); setBand (p, bMid, 0, 0, 9.0f);
        Dsp a; a.prepare (sr); auto y = run (a, in, p);
        auto q = p; q[(size_t) pMatch] = 1; Dsp b; b.prepare (sr); auto ym = run (b, in, q);
        const double lin = rmsDb (in, (size_t) (3 * sr), in.size());
        std::printf ("Mid level +9 dB: %+.1f dB without Match, %+.1f dB with Match\n", rmsDb (y, (size_t) (3 * sr), y.size()) - lin, rmsDb (ym, (size_t) (3 * sr), ym.size()) - lin);
        CHECK (std::abs (rmsDb (ym, (size_t) (3 * sr), ym.size()) - lin) < 1.0, "Match does not hold the level");
        auto m = p; m[(size_t) pMix] = 0; Dsp c; c.prepare (sr); auto y0 = run (c, in, m);
        double md = 0; const int lat = c.getLatencySamples(); for (size_t i = (size_t) lat + 4800; i < in.size(); ++i) md = std::max (md, std::abs (y0[i] - in[i - (size_t) lat]));
        CHECK (md < 1e-9, "Mix 0 is not the original (%.2e)", md);
    }
    // 10. stems: the three shaped bands add up to what the plugin plays (before the limiter); the parts add up to the sound
    {
        std::vector<double> in = mid; for (size_t i = 0; i < in.size(); ++i) in[i] = 0.2 * (mid[i] + low[i] + 0.3 * high[i]);
        auto p = defaults(); setBand (p, bLow, 40, -20); setBand (p, bMid, 60, -30, 1.0f); setBand (p, bHigh, 50, 20);
        Dsp a; a.prepare (sr); auto out = run (a, in, p);
        Dsp b; b.prepare (sr); b.setStemMode (true); b.setParams (p.data());
        std::vector<double> sumB (in.size()), sumP (in.size()); double o[sk::MaxOut];
        for (size_t i = 0; i < in.size(); ++i) { b.process (in[i], in[i], o); sumB[i] = b.stem (0, 0) + b.stem (1, 0) + b.stem (2, 0); sumP[i] = b.stem (3, 0) + b.stem (4, 0) + b.stem (5, 0); }
        const int shift = a.getLatencySamples() - b.stemLatency();
        double md = 0; for (size_t i = (size_t) shift + 4800; i < in.size(); ++i) md = std::max (md, std::abs (out[i] - sumB[i - (size_t) shift]));
        std::printf ("the band stems add up to the plugin's sound: biggest difference %.2e\n", md);
        CHECK (md < 1e-6, "the band stems do not add up to the output");
        const double rp = rmsDb (sumP, (size_t) sr, in.size()), ri = rmsDb (in, (size_t) sr, in.size());
        std::printf ("the three parts: %.2f dB rms against %.2f dB for the sound\n", rp, ri);
        CHECK (std::abs (rp - ri) < 0.3, "the parts are not the same sound");
    }
    // 11. ARM INPUT
    {
        Dsp d; d.prepare (sr); auto p = defaults(); d.setParams (p.data()); d.command (0);
        double o[sk::MaxOut]; const size_t N = (size_t) (3 * sr);
        for (size_t i = 0; i < N; ++i)
        {
            const double t = (double) i / sr; double x = 0.0;
            if (t > 0.4 && t < 0.9) x = 0.4 * std::sin (6.2831853 * 330.0 * t) * std::min (1.0, (t - 0.4) / 0.005) * std::exp (-(t - 0.4) * 2.0);
            d.process (x, x, o);
        }
        Dsp::View v; d.fillView (v); const float len2 = d.memMeta()[0];
        CHECK (v.captures == 1 && len2 > 0.45 * sr && len2 < 1.2 * sr, "the capture is wrong (%d captures, %.2f s)", v.captures, len2 / sr);
    }
    // 12. every preset and the extremes: finite, bounded, repeatable; CPU; rates; silence; changing while running
    {
        std::vector<double> mixed (mid.size()); for (size_t i = 0; i < mixed.size(); ++i) mixed[i] = mid[i] + low[i] + 0.5 * high[i] + 0.02 * std::sin (0.04 * (double) i);
        std::vector<std::vector<float>> sets; std::vector<const char*> names;
        for (const auto& pr : presets()) { auto q = defaults(); for (auto& pv : pr.values) q[(size_t) pv.first] = pv.second; sets.push_back (q); names.push_back (pr.name); }
        for (int mode = 0; mode < 3; ++mode) { auto q = defaults(); for (int b2 = 0; b2 < kBands; ++b2) setBand (q, b2, 100, 100, 18.0f); q[(size_t) pStereo] = (float) mode; sets.push_back (q); names.push_back ("everything +100, +18 dB"); }
        { auto q = defaults(); for (int b2 = 0; b2 < kBands; ++b2) setBand (q, b2, -100, -100, -18.0f); sets.push_back (q); names.push_back ("everything -100, -18 dB"); }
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
        for (double r : { 44100.0, 96000.0 }) { Dsp d; d.prepare (r); auto yy = run (d, bursts (r, 3.0, 1000.0, 0.3), sets[sets.size() - 2]); CHECK (finite (yy), "not finite at %.0f", r); }
        Dsp d; d.prepare (sr); double o[sk::MaxOut]; auto q = defaults(); sk::Rng rg; rg.seed (5);
        for (size_t i = 0; i < mixed.size(); ++i)
        {
            if (i % 6000 == 0) { for (int k = 0; k < kNumParams; ++k) q[(size_t) k] = (float) rg.range (kParams[k].lo, kParams[k].hi); q[(size_t) pStereo] = (float) rg.below (3); d.setParams (q.data()); }
            d.process (mixed[i], mixed[i], o); CHECK (std::isfinite (o[0]), "not finite while the settings change");
        }
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
