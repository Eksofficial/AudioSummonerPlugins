// Offline test of Conjure's parameters and kit wrapper (no JUCE):
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Conjure/Source plugins/instruments/Conjure/tests/t_params.cpp -o t_params && ./t_params
// Parameter table, patch <-> params round trip, every preset through the wrapper with MIDI, macros at
// the extremes, Era, take modes, kit mode, saved kit state, view.
#include "ConjureDsp.h"
#include <cstdio>
#include <cstring>
#include <set>
#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif
using namespace conjure;
static const double SR = 48000.0;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { std::printf ("FAIL: " __VA_ARGS__); std::printf ("\n"); ++fails; } } while (0)

static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = params()[i].def; return v; }
static std::vector<float> presetVec (int idx)
{
    auto v = defaults();
    for (auto& kv : presets()[(size_t) idx].values) v[(size_t) kv.first] = kv.second;
    return v;
}
struct R { double peak = 0, rms = 0, tail = 0; bool bad = false; std::vector<float> l; };
static R run (Dsp& d, const std::vector<float>& v, int note, double secs, int vel = 100)
{
    R r; double sum = 0; const int n = (int) (secs * SR);
    d.setParams (v.data());
    d.midiEvent (1, 1, note, vel);
    const bool loop = v[pLoop] > 0.5f;
    for (int i = 0; i < n; ++i)
    {
        if (loop && i == (int) (2.0 * SR)) d.midiEvent (1, 1, note, vel);      // a Loop sound: the same key again stops it
        double o[8]; d.process (0, 0, o);
        if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) r.bad = true;
        r.peak = std::max (r.peak, std::max (std::abs (o[0]), std::abs (o[1]))); sum += o[0] * o[0];
        if (i > n - 2400) r.tail = std::max (r.tail, std::abs (o[0]));
        r.l.push_back ((float) o[0]);
    }
    r.rms = std::sqrt (sum / n);
    return r;
}
// relative RMS difference of two renders (reverb wobble carries over between hits, so repeats match to ~1e-3, not bit for bit)
static double diffOf (const std::vector<float>& a, const std::vector<float>& b)
{
    double d = 0, e = 0;
    for (size_t i = 0; i < std::min (a.size(), b.size()); ++i) { d += (a[i] - b[i]) * (double) (a[i] - b[i]); e += a[i] * (double) a[i]; }
    return std::sqrt (d / (e + 1e-12));
}
static double hashOf (const std::vector<float>& b) { double h = 0; for (size_t i = 0; i < b.size(); ++i) h += b[i] * (double) ((i % 977) + 1); return h; }

int main()
{
#if defined(__SSE__) || defined(__x86_64__)
    _mm_setcsr (_mm_getcsr() | 0x8040);
#endif
    // ---- parameter table
    const auto* P = params();
    std::set<std::string> ids;
    int automatable = 0;
    for (int i = 0; i < kNumParams; ++i)
    {
        CHECK (P[i].id && P[i].name && *P[i].id, "param %d has no id/name", i);
        CHECK (ids.insert (P[i].id).second, "duplicate id %s", P[i].id);
        CHECK (P[i].def >= P[i].lo && P[i].def <= P[i].hi, "%s default out of range", P[i].id);
        if (P[i].kind == 2) CHECK (P[i].choices != nullptr && P[i].numChoices == (int) P[i].hi + 1, "%s choices", P[i].id);
        automatable += P[i].automatable ? 1 : 0;
    }
    std::printf ("params: %d total, %d automatable, %d presets\n", kNumParams, automatable, (int) presets().size());
    CHECK (kNumParams == 190, "param count changed (%d)", kNumParams);
    CHECK (presets().size() == 66, "preset count %d", (int) presets().size());
    CHECK (std::string (presets()[0].name) == "Init", "first preset is Init");
    std::set<std::string> pn;
    for (const auto& p : presets()) { CHECK (pn.insert (p.name).second, "duplicate preset %s", p.name); for (auto& kv : p.values) CHECK (kv.first != pCeiling, "%s sets the ceiling", p.name); }

    // ---- patch <-> params round trip
    for (int e = 0; e < evCount; ++e)
    {
        auto v = defaults();
        const Patch a = makeEvent (e);
        paramsFromPatch (a, v.data());
        const Patch b = patchFromParams (v.data());
        auto w = defaults(); paramsFromPatch (b, w.data());
        double worst = 0;
        for (int i = 0; i < kNumParams; ++i) worst = std::max (worst, (double) std::abs (v[(size_t) i] - w[(size_t) i]) / (1.0 + std::abs (v[(size_t) i])));
        CHECK (worst < 1e-5, "%s round trip (%.2e)", eventName (e), worst);
        for (int l = 0; l < kLayers; ++l)
            CHECK (a.layer[l].gen == b.layer[l].gen && std::abs (a.layer[l].lengthMs - b.layer[l].lengthMs) < 1e-3, "%s layer %d", eventName (e), l);
    }

    // ---- every preset through the wrapper
    Dsp d; d.prepare (SR); d.regenerate (555);
    std::printf ("%-18s %7s %7s\n", "preset", "peak", "rms");
    for (int i = 0; i < (int) presets().size(); ++i)
    {
        d.reset(); d.regenerate (555);
        const auto r = run (d, presetVec (i), 60, 7.5);
        std::printf ("%-18s %7.3f %7.4f\n", presets()[(size_t) i].name, r.peak, r.rms);
        CHECK (! r.bad, "%s NaN", presets()[(size_t) i].name);
        CHECK (r.peak > 0.02, "%s silent (%.4f)", presets()[(size_t) i].name, r.peak);
        CHECK (r.peak <= 0.892, "%s over ceiling (%.3f)", presets()[(size_t) i].name, r.peak);
        CHECK (r.tail < 1e-3, "%s does not end", presets()[(size_t) i].name);
    }

    // ---- macros at the extremes on every event preset, and each has an audible effect
    const int macroIdx[6] = { pWeight, pSparkle, pGrit, pSize, pDecay, pMagic };
    for (int i = 1; i < eventPreset (evCount); i += kPresetsPerEvent)
        for (int m = 0; m < 6; ++m)
            for (float x : { -100.0f, 100.0f })
            {
                auto v = presetVec (i); v[(size_t) macroIdx[m]] = x;
                d.reset(); d.regenerate (7);
                const auto r = run (d, v, 60, 14.0);
                CHECK (! r.bad && r.peak <= 0.892 && r.tail < 1e-3, "%s macro %s %+.0f (peak %.3f, tail %.5f)", presets()[(size_t) i].name, P[macroIdx[m]].name, x, r.peak, r.tail);
            }
    {
        for (int m = 0; m < 6; ++m)
        {
            auto v = presetVec (1);
            d.reset(); d.regenerate (7); const double a = hashOf (run (d, v, 60, 3.0).l);
            v[(size_t) macroIdx[m]] = 80;
            d.reset(); d.regenerate (7); const double b = hashOf (run (d, v, 60, 3.0).l);
            CHECK (a != b, "macro %s changes nothing on Hit", P[macroIdx[m]].name);
        }
    }

    // ---- eras: each changes the sound, all stay clean and end
    {
        double h[6];
        for (int e = 0; e < 6; ++e)
        {
            auto v = presetVec (eventPreset (evCast)); v[pEra] = (float) e;
            d.reset(); d.regenerate (9);
            const auto r = run (d, v, 60, 7.5);
            h[e] = hashOf (r.l);
            CHECK (! r.bad && r.peak > 0.02 && r.peak <= 0.892 && r.tail < 1e-3, "era %s (peak %.3f, tail %.5f)", kEras[e], r.peak, r.tail);
            if (e > 0) for (int f = 0; f < e; ++f) CHECK (h[e] != h[f], "era %s sounds like %s", kEras[e], kEras[f]);
        }
        // 8-bit is mono
        auto v = presetVec (eventPreset (evPickup)); v[pEra] = 1;
        d.reset(); d.regenerate (9); d.setParams (v.data()); d.midiEvent (1, 1, 60, 100);
        double maxDiff = 0;
        for (int i = 0; i < 24000; ++i) { double o[8]; d.process (0, 0, o); maxDiff = std::max (maxDiff, std::abs (o[0] - o[1])); }
        CHECK (maxDiff < 1e-6, "8-Bit is not mono (%.6f)", maxDiff);
    }

    // ---- take modes
    {
        auto base = presetVec (1);
        base[pVPitch] = 60; base[pVTone] = 60; base[pVTime] = 40;
        auto takes = [&] (int mode, int K, int lock, int count)
        {
            auto v = base; v[pTakeMode] = (float) mode; v[pTakes] = (float) K; v[pTake] = (float) lock;
            d.reset(); d.regenerate (21); d.setParams (v.data());
            std::vector<int> t; std::vector<double> hs;
            for (int i = 0; i < count; ++i)
            {
                d.engine().reset(); d.engine().regenerate (21);   // keep the take sequence going: reset only voices
                (void) 0;
            }
            return t;
        };
        (void) takes;
        // sequence: K distinct takes in order, then wraps
        auto v = base; v[pTakeMode] = 2; v[pTakes] = 4;
        d.reset(); d.regenerate (21); d.setParams (v.data());
        std::vector<int> seq; std::vector<std::vector<float>> hs;
        for (int i = 0; i < 8; ++i)
        {
            d.midiEvent (1, 1, 60, 100);
            seq.push_back (d.engine().lastTake());
            std::vector<float> o; for (int s = 0; s < 4800; ++s) { double q[8]; d.process (0, 0, q); o.push_back ((float) q[0]); }
            hs.push_back (o);
            d.midiEvent (2, 1, 60, 0);
            for (int s = 0; s < 96000; ++s) { double q[8]; d.process (0, 0, q); }   // let it end
        }
        std::printf ("sequence takes: "); for (int t : seq) std::printf ("%d ", t); std::printf ("\n");
        CHECK (seq[0] == 1 && seq[1] == 2 && seq[2] == 3 && seq[3] == 4 && seq[4] == 1 && seq[7] == 4, "sequence order");
        CHECK (diffOf (hs[0], hs[1]) > 0.1 && diffOf (hs[1], hs[2]) > 0.1 && diffOf (hs[2], hs[3]) > 0.01, "sequence takes sound the same");
        CHECK (diffOf (hs[0], hs[4]) < 0.03 && diffOf (hs[3], hs[7]) < 0.03, "sequence does not repeat after K (%.4f, %.4f)", diffOf (hs[0], hs[4]), diffOf (hs[3], hs[7]));

        // locked: always the same, and the same as the matching sequence take
        v = base; v[pTakeMode] = 3; v[pTakes] = 8; v[pTake] = 3;
        d.reset(); d.regenerate (21); d.setParams (v.data());
        std::vector<std::vector<float>> lk;
        for (int i = 0; i < 3; ++i)
        {
            d.midiEvent (1, 1, 60, 100);
            std::vector<float> o; for (int s = 0; s < 4800; ++s) { double q[8]; d.process (0, 0, q); o.push_back ((float) q[0]); }
            lk.push_back (o);
            for (int s = 0; s < 96000; ++s) { double q[8]; d.process (0, 0, q); }
        }
        CHECK (diffOf (lk[0], lk[1]) < 0.03 && diffOf (lk[1], lk[2]) < 0.03, "locked take varies (%.4f %.4f)", diffOf (lk[0], lk[1]), diffOf (lk[1], lk[2]));
        CHECK (diffOf (lk[0], hs[2]) < 0.03, "locked take 3 is not sequence take 3 (%.4f)", diffOf (lk[0], hs[2]));

        // no-repeat: never the same take twice in a row (K = 6, many hits)
        v = base; v[pTakeMode] = 1; v[pTakes] = 6;
        d.reset(); d.regenerate (33); d.setParams (v.data());
        int prev = -1, same = 0; std::set<int> used;
        for (int i = 0; i < 300; ++i)
        {
            d.midiEvent (1, 1, 60, 100); const int t = d.engine().lastTake(); used.insert (t);
            same += (t == prev); prev = t;
            for (int s = 0; s < 64; ++s) { double q[8]; d.process (0, 0, q); }
            d.midiEvent (2, 1, 60, 0);
        }
        CHECK (same == 0, "no-repeat repeated %d times", same);
        CHECK (used.size() == 6, "no-repeat used only %d of 6 takes", (int) used.size());
    }

    // ---- kit mode: 16 keys, each its own sound; outside the range silent
    {
        auto v = presetVec (0); v[pMode] = 1; v[pKitLow] = 36; v[pVPitch] = v[pVTime] = v[pVTone] = v[pVLevel] = 0;
        std::set<double> hs;
        for (int k = 0; k < 16; ++k)
        {
            d.reset(); d.regenerate (5);
            const auto r = run (d, v, 36 + k, 3.0);
            CHECK (! r.bad && r.peak > 0.02 && r.peak <= 0.892, "kit key %d (peak %.3f)", k, r.peak);
            hs.insert (hashOf (r.l));
        }
        CHECK (hs.size() == 16, "kit keys not all different (%d)", (int) hs.size());
        d.reset(); d.setParams (v.data());
        d.midiEvent (1, 1, 35, 100); d.midiEvent (1, 1, 52, 100);
        CHECK (d.engine().activeVoices() == 0, "keys outside the kit start voices");

        // assign the current sound to key 3, save, load into a fresh engine
        auto cur = presetVec (eventPreset (evExplosion)); cur[pMode] = 1; cur[pKitLow] = 36;
        d.reset(); d.regenerate (5); d.setParams (cur.data()); d.command (100 + 3);
        d.event (1, 4, 2, 0);                                  // key 4 = factory preset 2
        d.setParams (v.data());
        CHECK (d.kitMap().snap[3] && ! d.kitMap().snap[4] && d.kitMap().idx[4] == 2, "assign");
        const std::string text = d.saveExtra();
        Dsp d2; d2.prepare (SR); d2.regenerate (5);
        CHECK (d2.loadExtra (text), "loadExtra refused");
        d2.setParams (v.data());
        CHECK (d2.kitMap().snap[3] && d2.kitMap().idx[4] == 2, "state not restored");
        CHECK (d2.saveExtra() == text, "saved state not stable");
        CHECK (! d2.loadExtra ("garbage"), "garbage accepted");
        CHECK (! d2.loadExtra ("conjure-kit 5\nk 99 p 1\n"), "bad key accepted");
        d.reset(); d.regenerate (5); const auto a = run (d, v, 39, 2.0);
        d2.reset(); d2.regenerate (5); const auto b = run (d2, v, 39, 2.0);
        CHECK (hashOf (a.l) == hashOf (b.l), "restored kit key 3 sounds different");
        std::printf ("kit state: %d bytes\n", (int) text.size());
    }

    // ---- view
    {
        d.reset(); d.regenerate (5);
        run (d, presetVec (1), 60, 1.0);
        Dsp::View vw; d.fillView (vw);
        double s = 0; for (float x : vw.wave) s += x;
        CHECK (vw.hits == 1 && s > 0.1 && vw.take >= 1, "view not filled (hits %d, sum %.3f)", vw.hits, s);
    }

    std::printf (fails == 0 ? "t_params: all ok\n" : "t_params: %d failures\n", fails);
    return fails == 0 ? 0 : 1;
}
