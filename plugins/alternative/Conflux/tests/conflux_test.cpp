// Offline test for the Conflux engine (plain C++).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Conflux/Source plugins/alternative/Conflux/tests/conflux_test.cpp -o conflux_test
#include "ConfluxDsp.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace cfx;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

struct Src
{
    sk::Rng r; double ph = 0; long n = 0;
    explicit Src (unsigned s) { r.seed (s); }
    void next (double sr, double& l, double& rr)
    {
        // a pulse train of noisy hits over a low tone, with gaps
        const double t = (double) n++ / sr;
        const double beat = std::fmod (t, 0.5);
        const double env = std::exp (-beat * 14.0);
        ph += 110.0 * sk::twoPi / sr;
        const double s = 0.5 * env * (std::sin (ph) + 0.6 * r.bip());
        const bool gap = std::fmod (t, 6.0) > 4.5;
        l = gap ? 0.0 : s; rr = gap ? 0.0 : s * 0.9 + 0.05 * r.bip() * env;
    }
};

struct Result { double peak = 0, tail = 0, rms = 0; bool bad = false; double us = 0; };

static Result run (Dsp& d, double sr, double secs, unsigned seed, std::vector<float>* keep = nullptr)
{
    Src s (seed); Result R; double out[8];
    const long n = (long) (secs * sr);
    double acc = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (long i = 0; i < n; ++i)
    {
        double l, r; s.next (sr, l, r);
        d.process (l, r, out);
        for (int c = 0; c < 8; ++c) if (! std::isfinite (out[c])) R.bad = true;
        R.peak = std::max (R.peak, std::max (std::abs (out[0]), std::abs (out[1])));
        acc += out[0] * out[0];
        if (keep) keep->push_back ((float) out[0]);
    }
    auto t1 = std::chrono::steady_clock::now();
    R.us = std::chrono::duration<double, std::micro> (t1 - t0).count() / (double) n;
    R.rms = std::sqrt (acc / (double) n);
    return R;
}

static std::vector<float> defaults()
{
    std::vector<float> v (kNumParams);
    for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
    return v;
}
static void ring (std::vector<float>& v, std::initializer_list<int> inv)
{
    for (int s = 0; s < kSlots; ++s) v[(size_t) (pSlot0 + s)] = 0;
    int s = 0;
    for (int i : inv) v[(size_t) (pSlot0 + s++)] = (float) (i + 1);
}

int main()
{
    const double sr = 48000.0;
    const double ceil = dbToLin (-1.0) + 1e-6;

    // 1. each Invocation alone, defaults
    for (int inv = 0; inv < kNumInv; ++inv)
    {
        Dsp d; d.prepare (sr); auto v = defaults(); ring (v, { inv });
        d.setParams (v.data());
        const auto R = run (d, sr, 8.0, 1);
        std::printf ("%-14s peak %.3f rms %.3f  %.2f us/sample\n", kInvNames[inv], R.peak, R.rms, R.us);
        CHECK (! R.bad, "%s: NaN or Inf", kInvNames[inv]);
        CHECK (R.peak <= ceil, "%s: peak %.3f over ceiling", kInvNames[inv], R.peak);
        CHECK (R.rms > 0.005, "%s: silent", kInvNames[inv]);
    }

    // 2. all presets, 12 s each
    for (size_t p = 0; p < presets().size(); ++p)
    {
        Dsp d; d.prepare (sr);
        const auto v = sk::presetValues (presets()[p], kParams, kNumParams);
        d.setParams (v.data());
        const auto R = run (d, sr, 12.0, 2);
        std::printf ("preset %-24s peak %.3f rms %.3f  %.2f us/sample\n", presets()[p].name, R.peak, R.rms, R.us);
        CHECK (! R.bad, "preset %s: NaN or Inf", presets()[p].name);
        CHECK (R.peak <= ceil, "preset %s: peak %.3f", presets()[p].name, R.peak);
        CHECK (R.rms > 0.003, "preset %s: silent", presets()[p].name);
    }

    // 3. everything at maximum, everything at minimum, full ring
    for (int pass = 0; pass < 3; ++pass)
    {
        Dsp d; d.prepare (sr); auto v = defaults();
        ring (v, { iCorr, iEcho, iVoid, iMany, iDist, iDisp, iVeil, iFrag });
        for (int i = pVdDepth; i <= pSpRestraint; ++i)
            v[(size_t) i] = pass == 0 ? kParams[i].hi : (pass == 1 ? kParams[i].lo : kParams[i].def);
        if (pass == 2) { v[pSpTarget] = 3; for (int s = 0; s < kSigils; ++s) { v[(size_t) sigTargetParam (s)] = (float) (1 + s * 6); v[(size_t) sigDepthParam (s)] = 100; } }
        d.setParams (v.data());
        const auto R = run (d, sr, 12.0, 3);
        std::printf ("extreme pass %d peak %.3f rms %.3f  %.2f us/sample\n", pass, R.peak, R.rms, R.us);
        CHECK (! R.bad, "extreme %d: NaN or Inf", pass);
        CHECK (R.peak <= ceil, "extreme %d: peak %.3f", pass, R.peak);
    }

    // 4. random settings fuzz (rings, knobs, bindings, sigils)
    {
        sk::Rng rr; rr.seed (99);
        for (int k = 0; k < 40; ++k)
        {
            Dsp d; d.prepare (sr); std::vector<float> v (kNumParams);
            for (int i = 0; i < kNumParams; ++i)
            {
                const auto& I = kParams[i];
                float x = (float) (I.lo + (I.hi - I.lo) * rr.uni());
                if (I.kind == 1) x = rr.chance (0.5) ? 1.0f : 0.0f;
                if (I.kind == 2) x = (float) rr.below ((int) I.hi + 1);
                v[(size_t) i] = x;
            }
            v[pCeiling] = -1.0f;
            d.setParams (v.data());
            const auto R = run (d, sr, 6.0, 4 + (unsigned) k);
            CHECK (! R.bad, "fuzz %d: NaN or Inf", k);
            CHECK (R.peak <= ceil, "fuzz %d: peak %.3f", k, R.peak);
        }
        std::printf ("fuzz: 40 random Rituals done\n");
    }

    // 5. seeds repeat, and differ between seeds
    {
        auto v = defaults(); ring (v, { iCorr, iEcho, iMany, iFrag, iVoid });
        std::vector<float> a, b, c;
        { Dsp d; d.prepare (sr); d.regenerate (7); d.setParams (v.data()); run (d, sr, 3.0, 5, &a); }
        { Dsp d; d.prepare (sr); d.regenerate (7); d.setParams (v.data()); run (d, sr, 3.0, 5, &b); }
        { Dsp d; d.prepare (sr); d.regenerate (8); d.setParams (v.data()); run (d, sr, 3.0, 5, &c); }
        CHECK (a == b, "same seed gave different audio");
        CHECK (a != c, "different seeds gave identical audio");
        std::printf ("seeds: repeat %s, differ %s\n", a == b ? "ok" : "NO", a != c ? "ok" : "NO");
    }

    // 6. silence after sound: tails die away (no self-oscillation) in the full ring at defaults
    {
        Dsp d; d.prepare (sr); auto v = defaults(); ring (v, { iCorr, iEcho, iVoid, iMany, iVeil, iSupp });
        d.setParams (v.data());
        Src s (6); double out[8], l, r;
        for (long i = 0; i < (long) (4 * sr); ++i) { s.next (sr, l, r); d.process (l, r, out); }
        double tail = 0;
        for (long i = 0; i < (long) (40 * sr); ++i)
        {
            d.process (0.0, 0.0, out);
            if (i > (long) (30 * sr)) tail = std::max (tail, std::max (std::abs (out[0]), std::abs (out[1])));
        }
        std::printf ("tail 30-40 s after the sound: %.5f (%.1f dB)\n", tail, 20 * std::log10 (std::max (tail, 1e-9)));
        CHECK (tail < 0.01, "tail still %.4f after 30 s", tail);
    }

    // 7. Bindings: each one changes the sound when both Invocations stand in the ring, and not otherwise
    for (int b = 0; b < kBinds; ++b)
    {
        auto v = defaults(); ring (v, { kBindDefs[b].from, kBindDefs[b].to, iSupp, iVeil });
        for (int i = 0; i < kBinds; ++i) v[(size_t) (pBind0 + i)] = 0;
        std::vector<float> off, on;
        { Dsp d; d.prepare (sr); d.setParams (v.data()); run (d, sr, 8.0, 7, &off); }
        v[(size_t) (pBind0 + b)] = 1;
        { Dsp d; d.prepare (sr); d.setParams (v.data()); run (d, sr, 8.0, 7, &on); }
        double diff = 0, ref = 1e-9;
        for (size_t i = 0; i < on.size(); ++i) { diff += std::abs (on[i] - off[i]); ref += std::abs (off[i]); }
        std::printf ("binding %-26s changes the sound by %.2f %%\n", kBindDefs[b].name, 100.0 * diff / ref);
        CHECK (diff / ref > 0.001, "binding %s has no effect", kBindDefs[b].name);
    }
    // a Binding with one side missing does nothing
    {
        auto v = defaults(); ring (v, { iEcho, iSupp });
        std::vector<float> a, b;
        v[pBind0] = 0; { Dsp d; d.prepare (sr); d.setParams (v.data()); run (d, sr, 4.0, 8, &a); }
        v[pBind0] = 1; { Dsp d; d.prepare (sr); d.setParams (v.data()); run (d, sr, 4.0, 8, &b); }
        CHECK (a == b, "Echo to Void changed the sound with no Void");
    }

    // 8. Sigils move their control
    {
        auto v = defaults(); ring (v, { iVeil, iEcho });
        std::vector<float> a, b;
        { Dsp d; d.prepare (sr); d.setParams (v.data()); run (d, sr, 6.0, 9, &a); }
        v[pSg3Target] = (float) targetIndex (pVlAperture); v[pSg3Depth] = 100; v[pSg3Rate] = 80;
        { Dsp d; d.prepare (sr); d.setParams (v.data()); run (d, sr, 6.0, 9, &b); }
        CHECK (a != b, "Eclipse sigil did nothing");
        std::printf ("sigil: Eclipse on Veil Aperture %s\n", a != b ? "ok" : "NO");
    }

    // 9. Suppression holds one Invocation back
    {
        auto v = defaults(); ring (v, { iVoid, iSupp });
        v[pVdMix] = 100; v[pSpThresh] = -40; v[pSpRatio] = 20; v[pSpRestraint] = 100;
        std::vector<float> a, b;
        v[pSpTarget] = 0; { Dsp d; d.prepare (sr); d.setParams (v.data()); run (d, sr, 6.0, 10, &a); }
        v[pSpTarget] = 1; { Dsp d; d.prepare (sr); d.setParams (v.data()); run (d, sr, 6.0, 10, &b); }
        double ra = 0, rb = 0; for (float x : a) ra += x * x; for (float x : b) rb += x * x;
        std::printf ("suppression: whole ritual rms %.4f, void only rms %.4f\n", std::sqrt (ra / a.size()), std::sqrt (rb / b.size()));
        CHECK (a != b, "Suppression target made no difference");
    }

    // 11. 1.1.0: neighbour bleed, the parallel lane, the Eclipse gate
    {
        auto v = defaults(); ring (v, { iCorr, iEcho, iVoid, iMany });
        std::vector<float> a, b;
        v[pBleed] = 0; { Dsp d; d.prepare (sr); d.setParams (v.data()); run (d, sr, 8.0, 12, &a); }
        v[pBleed] = 100; { Dsp d; d.prepare (sr); d.setParams (v.data()); run (d, sr, 8.0, 12, &b); }
        CHECK (a != b, "neighbour bleed did nothing");
        std::printf ("bleed: 0 vs 100 %s\n", a != b ? "differ" : "SAME");

        auto w = defaults(); ring (w, { iEcho, iVoid });
        std::vector<float> n0, n1, n2;
        { Dsp d; d.prepare (sr); d.setParams (w.data()); run (d, sr, 6.0, 13, &n0); }
        w[pLane0] = (float) (iMany + 1); w[pLane1] = (float) (iDisp + 1);
        { Dsp d; d.prepare (sr); d.setParams (w.data()); const auto R = run (d, sr, 6.0, 13, &n1); CHECK (! R.bad && R.peak <= ceil, "lane: bad output"); }
        CHECK (n0 != n1, "the parallel lane did nothing");
        w[pLane0] = (float) (iEcho + 1); w[pLane1] = (float) (iVoid + 1);        // both already in the ring: ignored
        { Dsp d; d.prepare (sr); d.setParams (w.data()); run (d, sr, 6.0, 13, &n2); }
        CHECK (n0 == n2, "a lane Invocation already in the ring was not ignored");
        std::printf ("lane: adds sound %s, ring duplicates ignored %s\n", n0 != n1 ? "ok" : "NO", n0 == n2 ? "ok" : "NO");

        auto g = defaults(); ring (g, { iVeil, iEcho });
        g[pSg1Target] = (float) targetIndex (pVlHide); g[pSg1Depth] = 100; g[pSg1Rate] = 90;
        g[pSg3Rate] = 20;
        std::vector<float> e0, e1;
        g[pEclGate] = 0; { Dsp d; d.prepare (sr); d.setParams (g.data()); run (d, sr, 8.0, 14, &e0); }
        g[pEclGate] = 100; { Dsp d; d.prepare (sr); d.setParams (g.data()); run (d, sr, 8.0, 14, &e1); }
        CHECK (e0 != e1, "the Eclipse gate did nothing");
        std::printf ("eclipse gate: %s\n", e0 != e1 ? "ok" : "NO");
    }

    // 10. the full ring's CPU
    {
        Dsp d; d.prepare (sr); auto v = defaults();
        ring (v, { iCorr, iEcho, iVoid, iMany, iDist, iDisp, iVeil, iFrag });
        v[pSpTarget] = 0;
        d.setParams (v.data());
        const auto R = run (d, sr, 10.0, 11);
        const double pct = R.us * sr / 1.0e6 * 100.0;
        std::printf ("full ring (8 Invocations): %.2f us/sample = %.1f %% of one core at 48 kHz\n", R.us, pct);
    }

    std::printf (fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails ? 1 : 0;
}
