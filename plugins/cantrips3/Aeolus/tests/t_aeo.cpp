// Offline test for the Aeolus engine (plain C++, no JUCE).
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Aeolus/Source plugins/cantrips3/Aeolus/tests/t_aeo.cpp -o t_aeo && ./t_aeo
// SYNTHETIC sounds only (sines, noise, a level ramp): this shows the maths and timing work, not how it sounds on a real
// mix or voice in a DAW.

#include "AeolusDsp.h"
#include <chrono>
#include <cstdio>

using namespace aeo;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; v[(size_t) pCeiling] = 0; return v; }
static std::vector<double> run (Dsp& d, const std::vector<double>& in, const std::vector<float>& p, std::vector<double>* outR = nullptr, const std::vector<double>* inR = nullptr)
{
    d.setParams (p.data()); std::vector<double> y (in.size()); if (outR) outR->assign (in.size(), 0.0); double o[sk::MaxOut];
    for (size_t i = 0; i < in.size(); ++i) { d.process (in[i], inR ? (*inR)[i] : in[i], o); y[i] = o[0]; if (outR) (*outR)[i] = o[1]; }
    return y;
}
static std::vector<double> sine (double sr, double len, double f, double amp) { std::vector<double> x ((size_t) (len * sr)); for (size_t i = 0; i < x.size(); ++i) x[i] = amp * std::sin (6.2831853 * f * (double) i / sr); return x; }
static double rmsDb (const std::vector<double>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < x.size(); ++i) s += x[i] * x[i]; return 10 * std::log10 (s / std::max<size_t> (1, b - a) + 1e-18); }
static bool finite (const std::vector<double>& x) { for (double v : x) if (! std::isfinite (v)) return false; return true; }
// the gain of the whole plugin at a frequency, for a sine at an amplitude (dB)
static double gainAt (double sr, double f, double amp, const std::vector<float>& p, double len = 3.0)
{
    const auto in = sine (sr, len, f, amp); Dsp d; d.prepare (sr); const auto y = run (d, in, p);
    return rmsDb (y, (size_t) (len * 0.6 * sr), in.size()) - rmsDb (in, (size_t) (len * 0.6 * sr), in.size());
}
static double ampOfDb (double dbfsRms) { return std::pow (10.0, dbfsRms / 20.0) * 1.41421356; }   // the amplitude of a sine with that RMS level

int main()
{
    const double sr = 48000.0;
    const double quietAmp = ampOfDb (-60.0), loudAmp = ampOfDb (-8.0), midAmp = ampOfDb (-32.5);   // below Calm (-50), above Gale (-15), halfway

    // 1. flat: the input, exactly (no latency but the limiter's), whatever the level
    {
        sk::Rng r; r.seed (3); std::vector<double> in ((size_t) (3 * sr)); for (size_t i = 0; i < in.size(); ++i) in[i] = 0.2 * r.bip() * (0.2 + 0.8 * (double) i / (double) in.size());
        Dsp d; d.prepare (sr); auto y = run (d, in, defaults());
        const int lat = d.getLatencySamples(); double md = 0;
        for (size_t i = (size_t) lat + 4800; i < in.size(); ++i) md = std::max (md, std::abs (y[i] - in[i - (size_t) lat]));
        std::printf ("flat: biggest difference from the delayed input %.2e (latency %d)\n", md, lat);
        CHECK (md < 1e-9, "not transparent when flat");
    }
    // 2. every band: a Calm +6 shows on a quiet sine at the band's target, and not on a loud one; a Gale -6 does the reverse
    for (int b = 0; b < kBands; ++b)
    {
        auto p = defaults(); p[(size_t) calmParam (b)] = 6.0f; p[(size_t) galeParam (b)] = -6.0f;
        const double hz = kTargetHz[b];
        const double q = gainAt (sr, hz, quietAmp, p), l = gainAt (sr, hz, loudAmp, p);
        if (b == 0 || b == 4 || b == 9) std::printf ("band %s Hz, Calm +6 / Gale -6: a quiet sine %+.2f dB, a loud one %+.2f dB\n", kBandNames[b], q, l);
        CHECK (std::abs (q - 6.0) < 0.7, "band %d: the Calm curve reads %+.2f dB when quiet", b, q);
        CHECK (std::abs (l + 6.0) < 0.7, "band %d: the Gale curve reads %+.2f dB when loud", b, l);
    }
    // 3. in between, the curve is in between
    {
        auto p = defaults(); p[(size_t) calmParam (4)] = 6.0f; p[(size_t) galeParam (4)] = -6.0f;
        const double mid = gainAt (sr, 800.0, midAmp, p);
        std::printf ("halfway between Calm Level and Gale Level: %+.2f dB (Calm +6, Gale -6)\n", mid);
        CHECK (std::abs (mid) < 1.5, "the morph is not halfway at the middle (%.2f dB)", mid);
    }
    // 4. Follow: a loud bass with a quiet 2.5 kHz tone: the whole sound morphs the tone to Gale, each band leaves it on Calm
    {
        auto bass = sine (sr, 4.0, 60.0, loudAmp * 0.3), tone = sine (sr, 4.0, 2500.0, ampOfDb (-45.0));
        std::vector<double> in (bass.size()); for (size_t i = 0; i < in.size(); ++i) in[i] = bass[i] + tone[i];
        auto p = defaults(); p[(size_t) calmParam (6)] = 6.0f; p[(size_t) galeParam (6)] = -6.0f;
        auto gainOfTone = [&] (int follow)
        {
            auto q = p; q[(size_t) pFollow] = (float) follow; q[(size_t) pCalmAt] = -50.0f; q[(size_t) pGaleAt] = follow == flBand ? -20.0f : -15.0f;
            Dsp d; d.prepare (sr); auto y = run (d, in, q);
            Dsp d0; d0.prepare (sr); auto y0 = run (d0, in, defaults());
            // the tone's level in the output: a narrow look at 2.5 kHz
            auto level = [&] (const std::vector<double>& x) { double re = 0, im = 0; for (size_t i = (size_t) (2.5 * sr); i < x.size(); ++i) { const double w = 6.2831853 * 2500.0 * (double) i / sr; re += x[i] * std::cos (w); im += x[i] * std::sin (w); } return 20 * std::log10 (std::hypot (re, im) / (double) (x.size() - (size_t) (2.5 * sr)) + 1e-12); };
            return level (y) - level (y0);
        };
        const double whole = gainOfTone (flWhole), band = gainOfTone (flBand);
        std::printf ("a quiet 2.5 kHz tone under a loud bass (-18 dB): Follow whole sound %+.1f dB (the Gale curve), Follow each band %+.1f dB (the Calm curve)\n", whole, band);
        CHECK (whole < -3.0, "Follow whole sound does not morph the tone to Gale (%.1f dB)", whole);
        CHECK (band > 3.0, "Follow each band does not keep the tone on Calm (%.1f dB)", band);
    }
    // 5. Gust: how fast the curve follows a step in level
    {
        std::vector<double> in ((size_t) (6 * sr)); const auto q = sine (sr, 6.0, 800.0, quietAmp), l = sine (sr, 6.0, 800.0, loudAmp);
        for (size_t i = 0; i < in.size(); ++i) in[i] = i < (size_t) (2 * sr) ? q[i] : l[i];
        auto settle = [&] (float gust)
        {
            auto p = defaults(); p[(size_t) calmParam (4)] = 6.0f; p[(size_t) galeParam (4)] = -6.0f; p[(size_t) pGust] = gust;
            Dsp d; d.prepare (sr); auto y = run (d, in, p);
            // the gain: |y| / |in| over 20 ms windows after the step; when has it fallen under 0 dB?
            for (size_t t = (size_t) (2 * sr); t + 960 < in.size(); t += 480)
                if (rmsDb (y, t, t + 960) - rmsDb (in, t, t + 960) < 0.0) return (double) (t - (size_t) (2 * sr)) / sr;
            return 9.9;
        };
        const double fast = settle (30.0f), slow = settle (1500.0f);
        std::printf ("the curve crosses 0 dB after a step to loud: Gust 30 ms %.3f s, Gust 1.5 s %.3f s\n", fast, slow);
        CHECK (slow > fast * 5.0, "Gust does not slow the morph");
    }
    // 6. Tilt, Width
    {
        auto p = defaults(); p[(size_t) pTilt] = 3.0f;
        const double lo = gainAt (sr, 250.0, 0.1, p), hi = gainAt (sr, 4000.0, 0.1, p);
        std::printf ("Tilt +3 dB/oct: %+.2f dB at 250 Hz, %+.2f dB at 4 kHz (expected %+.1f and %+.1f)\n", lo, hi, 3.0 * std::log2 (250.0 / 1000.0), 3.0 * std::log2 (4.0));
        CHECK (std::abs (lo + 6.0) < 1.5 && std::abs (hi - 6.0) < 1.5, "Tilt is off");
        // Width: the same +9 dB bell leaks more into the neighbour when wide
        auto narrow = defaults(), wide = defaults();
        narrow[(size_t) calmParam (4)] = wide[(size_t) calmParam (4)] = 9.0f; narrow[(size_t) pWidth] = 60.0f; wide[(size_t) pWidth] = 180.0f;
        const double nOff = gainAt (sr, 1100.0, quietAmp, narrow), wOff = gainAt (sr, 1100.0, quietAmp, wide);
        std::printf ("a +9 dB bell at 800 Hz, the response between the bands at 1.1 kHz: Width 60 %% %+.2f dB, Width 180 %% %+.2f dB\n", nOff, wOff);
        CHECK (wOff > nOff + 1.0, "Width does not widen the bell");
    }
    // 7. Process: Mid only leaves a side-only sound alone; Side only leaves a mid-only sound alone
    {
        const auto s = sine (sr, 3.0, 800.0, quietAmp); std::vector<double> neg (s.size()); for (size_t i = 0; i < s.size(); ++i) neg[i] = -s[i];
        auto p = defaults(); p[(size_t) calmParam (4)] = 6.0f;
        auto level = [&] (int mode, const std::vector<double>& l, const std::vector<double>& r)
        {
            auto q = p; q[(size_t) pProcess] = (float) mode; Dsp d; d.prepare (sr); std::vector<double> yr; auto yl = run (d, l, q, &yr, &r);
            return rmsDb (yl, (size_t) (2 * sr), yl.size()) - rmsDb (l, (size_t) (2 * sr), l.size());
        };
        const double midOnMid = level (prMid, s, s), midOnSide = level (prMid, s, neg), sideOnSide = level (prSide, s, neg), sideOnMid = level (prSide, s, s), both = level (prBoth, s, s);
        std::printf ("Calm +6 at 800 Hz: Mid on a mid sound %+.1f, Mid on a side sound %+.1f, Side on a side sound %+.1f, Side on a mid sound %+.1f, Both %+.1f dB\n", midOnMid, midOnSide, sideOnSide, sideOnMid, both);
        CHECK (midOnMid > 4.0 && std::abs (midOnSide) < 0.5 && sideOnSide > 4.0 && std::abs (sideOnMid) < 0.5 && both > 4.0, "Process does not pick the middle or the sides");
    }
    // 8. Match, Mix 0
    {
        auto p = defaults(); for (int b = 0; b < kBands; ++b) p[(size_t) calmParam (b)] = 9.0f;
        const auto in = sine (sr, 4.0, 900.0, quietAmp);
        Dsp a; a.prepare (sr); auto y = run (a, in, p);
        auto q = p; q[(size_t) pMatch] = 1; Dsp b2; b2.prepare (sr); auto ym = run (b2, in, q);
        const double lin = rmsDb (in, (size_t) (3 * sr), in.size());
        std::printf ("every Calm band +9 dB on a quiet sine: %+.1f dB without Match, %+.1f dB with Match\n", rmsDb (y, (size_t) (3 * sr), y.size()) - lin, rmsDb (ym, (size_t) (3 * sr), ym.size()) - lin);
        CHECK (std::abs (rmsDb (ym, (size_t) (3 * sr), ym.size()) - lin) < 1.0, "Match does not hold the level");
        auto m = p; m[(size_t) pMix] = 0; Dsp c; c.prepare (sr); auto y0 = run (c, in, m);
        double md = 0; const int lat = c.getLatencySamples(); for (size_t i = (size_t) lat + 4800; i < in.size(); ++i) md = std::max (md, std::abs (y0[i] - in[i - (size_t) lat]));
        CHECK (md < 1e-9, "Mix 0 is not the original (%.2e)", md);
    }
    // 9. every preset and the extremes: finite, bounded, repeatable; CPU; rates; silence; changing while running
    {
        sk::Rng r; r.seed (7); std::vector<double> mixed ((size_t) (4 * sr));
        for (size_t i = 0; i < mixed.size(); ++i) mixed[i] = (0.3 * std::sin (0.02 * (double) i) + 0.2 * std::sin (0.9 * (double) i) + 0.1 * r.bip()) * (0.1 + 0.9 * (0.5 + 0.5 * std::sin (0.00005 * (double) i)));
        std::vector<std::vector<float>> sets; std::vector<const char*> names;
        for (const auto& pr : presets()) { auto q = defaults(); for (auto& pv : pr.values) q[(size_t) pv.first] = pv.second; sets.push_back (q); names.push_back (pr.name); }
        for (int follow = 0; follow < 2; ++follow) { auto q = defaults(); for (int b = 0; b < kBands; ++b) { q[(size_t) calmParam (b)] = (b % 2 ? 18.0f : -18.0f); q[(size_t) galeParam (b)] = (b % 2 ? -18.0f : 18.0f); } q[(size_t) pFollow] = (float) follow; q[(size_t) pGust] = 10.0f; sets.push_back (q); names.push_back ("alternating +-18 dB"); }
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
        for (double rate : { 44100.0, 96000.0 }) { Dsp d; d.prepare (rate); std::vector<double> m2 ((size_t) (2 * rate)); for (size_t i = 0; i < m2.size(); ++i) m2[i] = 0.3 * std::sin (0.05 * (double) i); auto yy = run (d, m2, sets[sets.size() - 1]); CHECK (finite (yy), "not finite at %.0f", rate); }
        Dsp d; d.prepare (sr); double o[sk::MaxOut]; auto q = defaults(); sk::Rng rg; rg.seed (5);
        for (size_t i = 0; i < mixed.size(); ++i)
        {
            if (i % 6000 == 0) { for (int k = 0; k < kNumParams; ++k) q[(size_t) k] = (float) rg.range (kParams[k].lo, kParams[k].hi); q[(size_t) pFollow] = (float) rg.below (2); q[(size_t) pProcess] = (float) rg.below (3); d.setParams (q.data()); }
            d.process (mixed[i], mixed[i], o); CHECK (std::isfinite (o[0]), "not finite while the settings change");
        }
    }
    // 10. Delta Listen: the shaped sound minus the original; Speaker preview; distance presets; meters
    {
        sk::Rng r; r.seed (11); std::vector<double> in ((size_t) (3 * sr)); for (size_t i = 0; i < in.size(); ++i) in[i] = 0.15 * r.bip();
        auto p = defaults(); p[(size_t) calmParam (6)] = 6.0f; p[(size_t) calmParam (2)] = -4.0f; p[(size_t) galeParam (6)] = 6.0f; p[(size_t) galeParam (2)] = -4.0f;
        Dsp a; a.prepare (sr); auto wet = run (a, in, p);
        auto q = p; q[(size_t) pDelta] = 1; Dsp b; b.prepare (sr); auto del = run (b, in, q);
        const int lat = a.getLatencySamples(); double md = 0;
        for (size_t i = (size_t) lat + 9600; i < in.size(); ++i) md = std::max (md, std::abs (wet[i] - (in[i - (size_t) lat] + del[i])));
        std::printf ("Delta Listen: shaped minus (original + delta) differs by %.2e\n", md);
        CHECK (md < 1e-6, "delta is not shaped minus original (%.2e)", md);
        auto f = defaults(); f[(size_t) pDelta] = 1; Dsp c; c.prepare (sr); auto z = run (c, in, f);
        double pk = 0; for (size_t i = 9600; i < z.size(); ++i) pk = std::max (pk, std::abs (z[i]));
        CHECK (pk < 1e-9, "delta of a flat shaper is not silent (%.2e)", pk);
        // the speaker preview: Phone keeps the middle and drops the lows and highs
        auto sp = defaults(); sp[(size_t) pSpeaker] = (float) spPhone;
        const double lo = gainAt (sr, 100.0, 0.1, sp), mid = gainAt (sr, 2500.0, 0.1, sp), hi = gainAt (sr, 14000.0, 0.1, sp), off = gainAt (sr, 2500.0, 0.1, defaults());
        std::printf ("Phone preview: 100 Hz %+.1f dB, 2.5 kHz %+.1f dB, 14 kHz %+.1f dB (Off %+.1f dB)\n", lo, mid, hi, off);
        CHECK (lo < -15.0 && hi < -10.0 && mid > -1.0 && mid < 6.0 && std::abs (off) < 0.1, "phone preview shape");
        for (int k = 0; k < kNumSpeakers; ++k) { auto q2 = defaults(); q2[(size_t) pSpeaker] = (float) k; Dsp d; d.prepare (sr); auto y = run (d, in, q2); CHECK (finite (y), "speaker %d not finite", k); }
        // the distance presets take the highs down more as they get further, and the level with them
        double prev = 1e9; int found = 0;
        for (const auto& pr : presets())
            if (std::string (pr.name).rfind ("Distance ", 0) == 0)
            {
                auto q3 = defaults(); for (auto& pv : pr.values) q3[(size_t) pv.first] = pv.second;
                const double h = gainAt (sr, 8000.0, quietAmp * 1000.0, q3, 3.0);
                std::printf ("%s: 8 kHz %+.1f dB\n", pr.name, h); CHECK (h < prev + 0.01, "%s is not darker than the nearer one", pr.name); prev = h; ++found;
            }
        CHECK (found == 4, "four distance presets");
        // meters: a -20 dB RMS noise reads about its level, the crest of a sine is about 3 dB
        std::vector<double> sn = sine (sr, 14.0, 1000.0, 0.1); Dsp m; m.prepare (sr); run (m, sn, defaults());
        Dsp::View v; m.fillView (v);
        std::printf ("meters: -23 dBFS sine reads %.1f LUFS in, %.1f out, crest %.1f / %.1f dB\n", v.inLufs, v.outLufs, v.inCrest, v.outCrest);
        CHECK (std::abs (v.inLufs - v.outLufs) < 0.5 && v.inLufs > -28.0 && v.inLufs < -18.0, "meter level");
        CHECK (std::abs (v.inCrest - 3.0) < 1.0, "meter crest %.2f", v.inCrest);
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
