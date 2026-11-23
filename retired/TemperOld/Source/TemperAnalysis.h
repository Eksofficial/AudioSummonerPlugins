#pragma once

// Temper's hit report, template match and variations (plain C++, no JUCE).
//
//   analyze ()        a sound's report: the length of its attack (10 % to 90 % of the main peak, 1 ms envelope), its crest factor over
//                     the hit, its tail (peak to -40 dB), and per band (Low, Mid, High): how sharp its attack is (the band's rise time, as
//                     20 log10 (10 ms / rise): 1 ms is +20, 10 ms is 0) and how far its tail has fallen from the body (its level 150 to
//                     250 ms after the peak against 30 to 80 ms after it, dB). All relative: nothing depends on how loud the sound is.
//   matchToTemplate ()  sets the six Attack and Sustain dials so that the shaped sound's report comes as close as it can to a
//                     template's. It renders the sound through Temper's own engine and moves one dial at a time (steps of 40, 16, 6
//                     and 2 points, two rounds), keeping what lowers the distance. Run it on a background thread (about 100 renders).
//   jitterParams ()   a variation: the same settings with each band's Attack and Sustain moved by up to 40 points x Variance and its
//                     Level by up to 4 dB x Variance, from a seed (the same seed gives the same variation).
// Test: tests/t_tpr2.cpp.

#include "TemperDsp.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <vector>

namespace tpr
{
    struct Report
    {
        bool valid = false;
        double durationS = 0, peakDb = -120, rmsDb = -120, crestDb = 0, attackMs = 0, tailMs = 0;
        std::array<double, kBands> attackDb {}, sustainDb {}, levelDb {};
        int startSample = 0, peakSample = 0;
    };

    inline Report analyze (const float* x, int n, double sr, double xLow, double xHigh, double atkMs, double susMs)   // (atkMs and susMs are kept for the signature the plugin uses)
    {
        (void) atkMs; (void) susMs;
        Report r;
        if (n < 256) return r;
        r.durationS = (double) n / sr;
        float pk = 0.0f; for (int i = 0; i < n; ++i) pk = std::max (pk, std::abs (x[i]));
        if (pk < 1.0e-4f) return r;

        // the broadband envelope (1 ms, the same both ways)
        std::vector<double> e ((size_t) n);
        {
            const double a = 1.0 - std::exp (-1.0 / (0.001 * sr)); double v = 0.0;
            for (int i = 0; i < n; ++i) { v += (std::abs ((double) x[i]) - v) * a; e[(size_t) i] = v; }
        }
        int pe = 0; double emax = 0.0; for (int i = 0; i < n; ++i) if (e[(size_t) i] > emax) { emax = e[(size_t) i]; pe = i; }
        int iStart = pe; while (iStart > 0 && e[(size_t) iStart] > 0.1 * emax) --iStart;
        int t10 = iStart; while (t10 < pe && e[(size_t) t10] < 0.1 * emax) ++t10;
        int t90 = t10; while (t90 < pe && e[(size_t) t90] < 0.9 * emax) ++t90;
        r.attackMs = std::max (0.1, (double) (t90 - t10) * 1000.0 / sr);
        int iEnd = pe; while (iEnd < n && e[(size_t) iEnd] > 0.01 * emax) ++iEnd;
        r.tailMs = (double) (iEnd - pe) * 1000.0 / sr;
        iEnd = std::min (n, iEnd);
        r.startSample = iStart; r.peakSample = pe;

        double ss = 0.0, pw = 0.0; for (int i = iStart; i < iEnd; ++i) { ss += (double) x[i] * x[i]; pw = std::max (pw, (double) std::abs (x[i])); }
        const double rms = std::sqrt (ss / std::max (1, iEnd - iStart));
        r.peakDb = 20.0 * std::log10 (pw + 1.0e-9); r.rmsDb = 20.0 * std::log10 (rms + 1.0e-9);
        r.crestDb = std::max (0.0, r.peakDb - r.rmsDb);

        // the three bands (the plain Linkwitz-Riley split, as in the plugin)
        const double x2 = std::max (xHigh, xLow * 1.5);
        std::array<std::vector<double>, kBands> b;
        for (auto& v : b) v.assign ((size_t) n, 0.0);
        {
            sk::Biquad lp1[2], hp1[2], lp2[2], hp2[2];
            for (int s = 0; s < 2; ++s) { lp1[s].lowpass (sr, xLow, 0.7071); hp1[s].highpass (sr, xLow, 0.7071); lp2[s].lowpass (sr, x2, 0.7071); hp2[s].highpass (sr, x2, 0.7071); }
            for (int i = 0; i < n; ++i)
            {
                const double in = x[i];
                const double low = lp1[1].process (lp1[0].process (in)), rest = hp1[1].process (hp1[0].process (in));
                b[0][(size_t) i] = low; b[1][(size_t) i] = lp2[1].process (lp2[0].process (rest)); b[2][(size_t) i] = hp2[1].process (hp2[0].process (rest));
            }
        }
        static const double tau0[kBands] = { 0.008, 0.0025, 0.001 };
        for (int k = 0; k < kBands; ++k)
        {
            std::vector<double> e0 ((size_t) n);
            const double a0 = 1.0 - std::exp (-1.0 / (tau0[k] * sr)); double v = 0.0, pkEnv = 0.0, bs = 0.0; int pb = iStart;
            for (int i = 0; i < n; ++i)
            {
                v += (std::abs (b[(size_t) k][(size_t) i]) - v) * a0; e0[(size_t) i] = v;
                if (i >= iStart && i < iEnd)
                {
                    if (v > pkEnv) { pkEnv = v; pb = i; }
                    bs += b[(size_t) k][(size_t) i] * b[(size_t) k][(size_t) i];
                }
            }
            r.levelDb[(size_t) k] = 10.0 * std::log10 (bs / std::max (1, iEnd - iStart) + 1.0e-18);
            if (pkEnv < 1.0e-4) { r.attackDb[(size_t) k] = 0.0; r.sustainDb[(size_t) k] = -60.0; continue; }
            auto meanEnv = [&] (int from, int to) { from = std::min (from, n - 1); to = std::max (from + 1, std::min (n, to)); double m = 0.0; for (int i = from; i < to; ++i) m += e0[(size_t) i]; return m / (double) (to - from); };
            const double body = std::max (1.0e-9, meanEnv (pb + (int) (0.03 * sr), pb + (int) (0.08 * sr)));
            {   // how sharp the attack is: the band's rise time (10 % to 90 % of its peak, a short envelope), as 20 log10 (10 ms / rise): 1 ms is +20 dB, 10 ms is 0, 20 ms is -6
                static const double tauR[kBands] = { 0.002, 0.0004, 0.0002 };
                const double ar = 1.0 - std::exp (-1.0 / (tauR[k] * sr)); double w = 0.0, wpk = 0.0; int wp = iStart;
                std::vector<double> er ((size_t) (iEnd - iStart + 1));
                for (int i = std::max (0, iStart - 2000); i < iEnd; ++i) { w += (std::abs (b[(size_t) k][(size_t) i]) - w) * ar; if (i >= iStart) { er[(size_t) (i - iStart)] = w; if (w > wpk) { wpk = w; wp = i; } } }
                int i10 = iStart, i90 = iStart;
                while (i10 < wp && er[(size_t) (i10 - iStart)] < 0.1 * wpk) ++i10;
                i90 = i10; while (i90 < wp && er[(size_t) (i90 - iStart)] < 0.9 * wpk) ++i90;
                const double riseMs = std::max (0.05, (double) (i90 - i10) * 1000.0 / sr);
                r.attackDb[(size_t) k] = std::max (-20.0, std::min (40.0, 20.0 * std::log10 (10.0 / riseMs)));
            }
            if (pb + (int) (0.15 * sr) + (int) (0.02 * sr) > n) { r.sustainDb[(size_t) k] = -60.0; continue; }
            const double tail = meanEnv (pb + (int) (0.15 * sr), pb + (int) (0.25 * sr));
            r.sustainDb[(size_t) k] = std::max (-80.0, std::min (0.0, 20.0 * std::log10 (tail / body + 1.0e-9)));   // how far the tail has fallen from the body
        }
        r.valid = true;
        return r;
    }

    // the shaped sound: the part of the sound around its main hit, through Temper's engine with these parameters (mono)
    inline std::vector<float> renderSegment (const std::vector<float>& audio, int from, int to, double sr, const std::vector<float>& params)
    {
        Dsp d; d.prepare (sr);
        d.setParams (params.data());
        const int lat = d.getLatencySamples();
        std::vector<float> out; out.reserve ((size_t) (to - from));
        double o[sk::MaxOut];
        for (int i = from; i < to + lat; ++i)
        {
            const double x = i < to ? (double) audio[(size_t) i] : 0.0;
            d.process (x, x, o);
            if (i - from >= lat) out.push_back ((float) o[0]);
        }
        return out;
    }

    inline double reportDistance (const Report& got, const Report& tmpl)
    {
        if (! got.valid) return 1.0e9;
        double wmax = -200.0; for (int k = 0; k < kBands; ++k) wmax = std::max (wmax, tmpl.levelDb[(size_t) k]);
        double c = 0.0;
        for (int k = 0; k < kBands; ++k)
        {
            const double w = std::max (0.1, std::min (1.0, 1.0 - (wmax - tmpl.levelDb[(size_t) k]) / 30.0));
            const double da = (got.attackDb[(size_t) k] - tmpl.attackDb[(size_t) k]) / 3.0, ds = (got.sustainDb[(size_t) k] - tmpl.sustainDb[(size_t) k]) / 4.0;
            c += w * (da * da + ds * ds);
        }
        return c;
    }

    struct MatchResult { std::array<float, 6> dials {}; double costBefore = 0, costAfter = 0; bool ok = false; };

    // progress (fraction) returns false to cancel
    inline MatchResult matchToTemplate (const Report& tmpl, const std::vector<float>& audio, double sr, const std::vector<float>& baseParams, const std::function<bool (double)>& progress = {})
    {
        MatchResult res;
        const int n = (int) audio.size();
        const auto base = analyze (audio.data(), n, sr, baseParams[(size_t) pXLow], baseParams[(size_t) pXHigh], baseParams[(size_t) pAtkTime], baseParams[(size_t) pSusTime]);
        if (! base.valid || ! tmpl.valid) return res;
        const int from = std::max (0, base.startSample - (int) (0.05 * sr)), to = std::min (n, base.peakSample + (int) (1.5 * sr));
        std::vector<float> p = baseParams;
        auto dialIdx = [] (int d) { return bandParam (d / 2, d % 2 == 0 ? fAttack : fSustain); };
        auto cost = [&] (const std::vector<float>& q)
        {
            const auto y = renderSegment (audio, from, to, sr, q);
            return reportDistance (analyze (y.data(), (int) y.size(), sr, q[(size_t) pXLow], q[(size_t) pXHigh], q[(size_t) pAtkTime], q[(size_t) pSusTime]), tmpl);
        };
        auto reg = [&] (const std::vector<float>& q) { double s = 0.0; for (int d = 0; d < 6; ++d) s += (double) q[(size_t) dialIdx (d)] * q[(size_t) dialIdx (d)]; return 1.0e-6 * s; };
        double best = cost (p) + reg (p); res.costBefore = best;
        static const float steps[4] = { 40.0f, 16.0f, 6.0f, 2.0f };
        const double total = 2.0 * 6.0 * 4.0 * 2.0 + 1.0; double done = 1.0;
        for (int round = 0; round < 2; ++round)
            for (int d = 0; d < 6; ++d)
                for (float st : steps)
                    for (int sgn = -1; sgn <= 1; sgn += 2)
                    {
                        if (progress && ! progress (done / total)) return res;
                        done += 1.0;
                        auto q = p; float& v = q[(size_t) dialIdx (d)]; v = std::max (-100.0f, std::min (100.0f, v + (float) sgn * st));
                        if (v == p[(size_t) dialIdx (d)]) continue;
                        const double c = cost (q) + reg (q);
                        if (c < best) { best = c; p = q; }
                    }
        for (int d = 0; d < 6; ++d) res.dials[(size_t) d] = p[(size_t) dialIdx (d)];
        res.costAfter = best; res.ok = true;
        return res;
    }

    inline std::vector<float> jitterParams (const std::vector<float>& base, unsigned seed, int k, double variance01)
    {
        sk::Rng r; r.seed (seed * 2654435761u + (unsigned) k * 977u + 13u);
        auto q = base;
        for (int b = 0; b < kBands; ++b)
        {
            auto move = [&] (int i, double amount) { const auto& in = kParams[i]; q[(size_t) i] = (float) std::max ((double) in.lo, std::min ((double) in.hi, (double) q[(size_t) i] + r.bip() * amount)); };
            move (bandParam (b, fAttack), 40.0 * variance01); move (bandParam (b, fSustain), 40.0 * variance01); move (bandParam (b, fLevel), 4.0 * variance01);
        }
        return q;
    }
}
