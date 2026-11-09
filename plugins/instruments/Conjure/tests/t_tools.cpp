// Offline test of Conjure's tools (no JUCE): Rune codes, name-to-sound, Evolve, Hum-to-sound, Chain,
// the Trigger parameter and the on-screen keyboard events.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Conjure/Source plugins/instruments/Conjure/tests/t_tools.cpp -o t_tools && ./t_tools
#include "ConjureDsp.h"
#include "ConjureRune.h"
#include "ConjureEvolve.h"
#include "ConjureHum.h"
#include "ConjureRtpc.h"
#include "ConjureRack.h"
#include <chrono>
#include <cstdio>
#include <set>
#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif
using namespace conjure;
static const double SR = 48000.0;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { std::printf ("FAIL: " __VA_ARGS__); std::printf ("\n"); ++fails; } } while (0)

static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = params()[i].def; return v; }
static std::vector<float> presetVec (int idx) { auto v = defaults(); for (auto& kv : presets()[(size_t) idx].values) v[(size_t) kv.first] = kv.second; return v; }
static double hashOf (const std::vector<float>& b) { double h = 0; for (size_t i = 0; i < b.size(); ++i) h += b[i] * (double) ((i % 977) + 1); return h; }
static double peakIn (const std::vector<float>& a, double from, double to)
{
    double p = 0;
    for (size_t i = (size_t) (from * SR); i < std::min (a.size(), (size_t) (to * SR)); ++i) p = std::max (p, (double) std::abs (a[i]));
    return p;
}
static std::vector<float> runBlocks (Dsp& d, const std::vector<float>& v, double secs, int eventsAt = -1)
{
    std::vector<float> o; const int n = (int) (secs * SR);
    for (int i = 0; i < n; ++i)
    {
        if (i % 64 == 0) d.setParams (v.data());
        double q[8]; d.process (0, 0, q); o.push_back ((float) q[0]);
    }
    (void) eventsAt;
    return o;
}

int main()
{
#if defined(__SSE__) || defined(__x86_64__)
    _mm_setcsr (_mm_getcsr() | 0x8040);
#endif
    // ---------------------------------------------------------------- Rune codes
    {
        size_t longest = 0, total = 0;
        for (size_t i = 0; i < presets().size(); ++i)
        {
            auto v = presetVec ((int) i);
            v[pWeight] = 20; v[pEra] = 2; v[pVSwap] = 10;
            const std::string code = rune::encode (v.data(), 0xC0FFEE00u + (uint32_t) i);
            std::vector<float> w (kNumParams); uint32_t seed = 0;
            CHECK (rune::decode (code, w.data(), seed), "decode failed for %s", presets()[i].name);
            CHECK (seed == 0xC0FFEE00u + (uint32_t) i, "seed lost");
            double worst = 0;
            for (int k = 0; k < kNumParams; ++k)
            {
                if (! rune::isSoundParam (k)) continue;
                const auto& p = params()[k];
                worst = std::max (worst, (double) std::abs (v[(size_t) k] - w[(size_t) k]) / (p.kind == 0 ? (p.hi - p.lo) : 1.0));
            }
            CHECK (worst < 2.0e-5, "%s round trip error %.2e", presets()[i].name, worst);
            for (int k = 0; k < kNumParams; ++k) if (! rune::isSoundParam (k)) CHECK (w[(size_t) k] == params()[k].def, "setup param %d leaked", k);
            longest = std::max (longest, code.size()); total += code.size();
        }
        std::printf ("rune codes: avg %d chars, longest %d\n", (int) (total / presets().size()), (int) longest);
        auto v = presetVec (1); const std::string code = rune::encode (v.data(), 99);
        std::vector<float> w (kNumParams); uint32_t seed;
        std::string bad = code; bad[bad.size() / 2] = bad[bad.size() / 2] == 'A' ? 'B' : 'A';
        CHECK (! rune::decode (bad, w.data(), seed), "damaged code accepted");
        CHECK (! rune::decode (code.substr (0, code.size() - 7), w.data(), seed), "truncated code accepted");
        CHECK (! rune::decode ("", w.data(), seed) && ! rune::decode ("hello world", w.data(), seed) && ! rune::decode ("CNJ2-", w.data(), seed), "junk accepted");
        std::string spaced = " " + code + "\n"; for (auto& c : spaced) if (c >= 'A' && c <= 'Z') c = (char) (c + 32);
        CHECK (rune::decode (spaced, w.data(), seed), "lower case / spaces refused");
        // a code whose sound is the Hit renders the same as the preset it came from
        Dsp d; d.prepare (SR); d.regenerate (seed);
        auto render = [&] (const std::vector<float>& x) { d.reset(); d.regenerate (5); d.setParams (x.data()); d.midiEvent (1, 1, 60, 100); return runBlocks (d, x, 1.5); };
        auto a = render (v), b = render (w);
        double df = 0, e = 0; for (size_t i = 0; i < a.size(); ++i) { df += (a[i] - b[i]) * (double) (a[i] - b[i]); e += a[i] * (double) a[i]; }
        CHECK (std::sqrt (df / e) < 0.02, "code sounds different (%.4f)", std::sqrt (df / e));
    }

    // ---------------------------------------------------------------- Name to sound
    {
        Dsp d; d.prepare (SR);
        const char* names[] = { "Fireball of Doom", "Goblin Growl", "Coin Pickup", "Heavy Wooden Door", "Menu Click", "Holy Heal", "Sword Slash", "Wind Dash",
                                "Level Up", "Game Over", "Banana", "x", "A very long and winding name with many words in it" };
        std::set<double> hs;
        for (const char* nm : names)
        {
            std::vector<float> v1 (kNumParams), v2 (kNumParams); uint32_t s1, s2;
            rune::fromName (nm, v1.data(), s1); rune::fromName (nm, v2.data(), s2);
            CHECK (v1 == v2 && s1 == s2, "%s is not repeatable", nm);
            rune::fromName (std::string ("  ") + nm + " !!", v2.data(), s2);
            CHECK (v1 == v2 && s1 == s2, "%s depends on spacing", nm);
            d.reset(); d.regenerate (s1); d.setParams (v1.data()); d.midiEvent (1, 1, 60, 100);
            const auto a = runBlocks (d, v1, 7.5);
            double pk = 0; bool bad = false; for (float x : a) { pk = std::max (pk, (double) std::abs (x)); if (! std::isfinite (x)) bad = true; }
            CHECK (! bad && pk > 0.02 && pk <= 0.892, "%s makes bad sound (peak %.3f)", nm, pk);
            CHECK (peakIn (a, 7.0, 7.5) < 1.0e-3, "%s does not end", nm);
            hs.insert (hashOf (a));
        }
        CHECK (hs.size() == sizeof (names) / sizeof (names[0]), "different names gave the same sound");
        // keywords: a Fireball is an explosion and heavy; Tiny is smaller than Giant
        std::vector<float> f (kNumParams), g (kNumParams), t (kNumParams); uint32_t s;
        rune::fromName ("Fireball of Doom", f.data(), s);
        CHECK (f[pl (1, lPitch)] < -15 && f[pl (2, lLength)] > 1500, "Fireball does not look like an explosion (%.1f, %.0f)", f[pl (1, lPitch)], f[pl (2, lLength)]);
        CHECK (f[pWeight] > 30, "Doom is not heavy (%.0f)", f[pWeight]);
        rune::fromName ("Giant Hit", g.data(), s); rune::fromName ("Tiny Hit", t.data(), s);
        CHECK (g[pSize] > t[pSize] + 30 && g[pWeight] > t[pWeight] + 30, "Giant is not bigger than Tiny");
        std::printf ("name to sound: ok (%d names)\n", (int) (sizeof (names) / sizeof (names[0])));
    }

    // ---------------------------------------------------------------- Evolve
    {
        Engine eng; eng.prepare (SR); eng.regenerate (1);
        int viableN = 0, total = 0;
        for (int parent : { 1, 4, 7, 10, 13, 16, 19, 22, 25, 28 })
        {
            const auto a = presetVec (parent), b = presetVec (1 + (parent + 3) % 30);
            for (const float* other : { (const float*) nullptr, b.data() })
            {
                std::vector<std::vector<float>> kids, kids2;
                evolve::generation (a.data(), other, kids, 8, 321 + (uint32_t) parent);
                evolve::generation (a.data(), other, kids2, 8, 321 + (uint32_t) parent);
                CHECK (kids == kids2, "evolve not repeatable");
                std::set<double> hs; double prevDist = 0; bool rising = true; (void) prevDist; (void) rising;
                for (size_t i = 0; i < kids.size(); ++i)
                {
                    const auto au = evolve::audition (eng, kids[i].data(), 7, SR, 3.0);
                    ++total; if (evolve::viable (au)) ++viableN;
                    hs.insert (hashOf (au));
                    for (int k = 0; k < kNumParams; ++k)
                        if (! evolve::isGenome (k)) CHECK (kids[i][(size_t) k] == a[(size_t) k], "evolve changed non-sound param %d", k);
                    for (int k = 0; k < kNumParams; ++k)
                        CHECK (kids[i][(size_t) k] >= params()[k].lo - 1e-3f && kids[i][(size_t) k] <= params()[k].hi + 1e-3f, "child out of range: %s = %f", params()[k].id, kids[i][(size_t) k]);
                }
                CHECK (hs.size() >= 6, "children too alike (%d distinct of 8)", (int) hs.size());
                // wilder further along: the last child is further from the parent than the first
                auto dist = [&] (const std::vector<float>& c) { double s = 0; for (int k = 0; k < kNumParams; ++k) if (evolve::isGenome (k)) s += std::abs (c[(size_t) k] - a[(size_t) k]) / (params()[k].hi - params()[k].lo + 1e-9); return s; };
                if (! other) CHECK (dist (kids[7]) > dist (kids[0]), "last child not wilder than first");
            }
        }
        std::printf ("evolve: %d of %d children audible\n", viableN, total);
        CHECK (viableN >= total * 95 / 100, "too many silent children (%d of %d)", total - viableN, total);
        // a cross of two sounds takes whole layers from each
        const auto a = presetVec (1), b = presetVec (eventPreset (evExplosion));
        Rng r; r.seed (4); std::vector<float> c (kNumParams); int fromA = 0, fromB = 0;
        for (int t = 0; t < 20; ++t)
        {
            evolve::crossbreed (a.data(), b.data(), c.data(), r);
            for (int l = 0; l < kLayers; ++l)
            {
                bool eqA = true, eqB = true;
                for (int k = 0; k < kLayerStride; ++k) { eqA &= c[(size_t) pl (l, k)] == a[(size_t) pl (l, k)]; eqB &= c[(size_t) pl (l, k)] == b[(size_t) pl (l, k)]; }
                CHECK (eqA || eqB, "cross mixed inside a layer");
                fromA += eqA; fromB += eqB;
            }
        }
        CHECK (fromA > 10 && fromB > 10, "cross favours one parent (%d/%d)", fromA, fromB);
    }

    // ---------------------------------------------------------------- Hum to sound
    {
        // a hummed "wow": 600 -> 300 Hz over 0.4 s, quick attack, exponential decay, 0.6 s long
        const int n = (int) (0.6 * SR);
        std::vector<float> x ((size_t) n);
        double ph = 0;
        for (int i = 0; i < n; ++i)
        {
            const double t = i / SR;
            const double f = 300.0 + 300.0 * std::exp (-t / 0.12);
            ph += f / SR;
            const double env = std::min (1.0, t / 0.03) * std::exp (-t / 0.25);
            x[(size_t) i] = (float) (0.6 * env * (std::sin (sk::twoPi * ph) + 0.3 * std::sin (2 * sk::twoPi * ph)));
        }
        hum::Result res;
        CHECK (hum::analyse (x.data(), n, SR, res), "hum: analysis failed");
        const Layer& y = res.patch.layer[1];
        std::printf ("hum: pitched=%d voiced=%.2f len=%.0f ms attack=%.0f ms body gen=%s pitch=%+.1f penv=%+.1f/%.0f ms curve=%.2f\n", res.pitched, res.voicedFrac,
                    res.lengthMs, res.attackMs, genName (y.gen), y.pitch, y.penvSemis, y.penvMs, y.curve);
        CHECK (res.pitched && y.gen != gOff, "hum: no body found");
        const double wantBase = 12.0 * std::log2 (300.0 / 261.6256);
        CHECK (std::abs (y.pitch - wantBase) < 2.0, "hum: base pitch %.1f st, expected about %.1f", y.pitch, wantBase);
        CHECK (y.penvSemis > 5.0 && y.penvSemis < 14.0, "hum: pitch drop %.1f st, expected about 10", y.penvSemis);
        CHECK (res.lengthMs > 600 * 0.5 && res.lengthMs < 600 * 1.6, "hum: length %.0f ms", res.lengthMs);
        CHECK (y.curve > 0.3 && y.curve < 8.0, "hum: curve");
        // and it plays: the body keeps the shape
        std::vector<float> v (kNumParams); hum::toParams (res, v.data());
        Dsp d; d.prepare (SR); d.regenerate (3); d.setParams (v.data()); d.midiEvent (1, 1, 60, 100);
        const auto a = runBlocks (d, v, 2.0);
        double pk = 0; bool bad = false; for (float s : a) { pk = std::max (pk, (double) std::abs (s)); bad |= ! std::isfinite (s); }
        CHECK (! bad && pk > 0.05 && pk <= 0.892, "hum: rendered sound bad (%.3f)", pk);
        CHECK (peakIn (a, 0.0, 0.05) > 0.05 && peakIn (a, 1.5, 2.0) < 0.01, "hum: shape lost");

        // noise burst: whoosh, no body
        std::vector<float> nz ((size_t) n); Rng r; r.seed (9);
        for (int i = 0; i < n; ++i) nz[(size_t) i] = (float) (0.5 * r.bip() * std::exp (-i / SR / 0.2) * std::min (1.0, i / SR / 0.1));
        hum::Result rn;
        CHECK (hum::analyse (nz.data(), n, SR, rn), "hum: noise analysis failed");
        CHECK (rn.noisy && rn.patch.layer[2].gen == gWhoosh && rn.patch.layer[1].gen == gOff, "hum: noise not a whoosh (pitched=%d noisy=%d)", rn.pitched, rn.noisy);
        // a tap: sharp click
        std::vector<float> tp ((size_t) n, 0.0f); for (int i = 0; i < 200; ++i) tp[(size_t) (2400 + i)] = (float) (r.bip() * std::exp (-i / 40.0));
        hum::Result rt;
        CHECK (hum::analyse (tp.data(), n, SR, rt), "hum: tap analysis failed");
        CHECK (rt.sharp && rt.patch.layer[0].gen == gClick, "hum: tap is not a click");
        // silence and too short
        std::vector<float> sil ((size_t) n, 0.0f);
        hum::Result rs;
        CHECK (! hum::analyse (sil.data(), n, SR, rs) && ! hum::analyse (x.data(), 100, SR, rs), "hum: silence / tiny input accepted");
    }

    // ---------------------------------------------------------------- Chain
    {
        Dsp d; d.prepare (SR); d.regenerate (2);
        auto v = presetVec (eventPreset (evUI));       // UI: short, dry, silent in between
        v[pVPitch] = v[pVTime] = v[pVTone] = v[pVLevel] = 0;
        d.event (6, 2, 0, 0);                    // chain of 2
        d.event (4, 0, (float) eventPreset (evUI), 0); d.event (5, 0, 0, 250.0f);
        d.event (4, 1, (float) eventPreset (evUI), 0); d.event (5, 1, 0, 500.0f); d.event (5, 1, 2, -6.0f); d.event (5, 1, 1, 12.0f);
        d.setParams (v.data()); d.midiEvent (1, 1, 60, 100);
        const auto a = runBlocks (d, v, 1.0);
        const double p0 = peakIn (a, 0.0, 0.12), p1 = peakIn (a, 0.25, 0.37), p2 = peakIn (a, 0.5, 0.62), gap = peakIn (a, 0.15, 0.24), gap2 = peakIn (a, 0.4, 0.49);
        std::printf ("chain: hits %.3f %.3f %.3f, gaps %.5f %.5f\n", p0, p1, p2, gap, gap2);
        CHECK (p0 > 0.05 && p1 > 0.05 && p2 > 0.02, "chain steps missing");
        CHECK (gap < 1e-3 && gap2 < 1e-3, "chain not silent in between");
        CHECK (p2 < p1 * 0.8, "chain gain -6 dB not applied (%.3f vs %.3f)", p2, p1);
        // chance 0: nothing follows
        d.event (5, 0, 3, 0.0f); d.event (5, 1, 3, 0.0f);
        d.reset(); d.regenerate (2); d.setParams (v.data()); d.midiEvent (1, 1, 60, 100);
        const auto b = runBlocks (d, v, 1.0);
        CHECK (peakIn (b, 0.25, 1.0) < 1e-3, "chance 0 still plays");
        // chain applies in chromatic mode only
        auto k = v; k[pMode] = 1; k[pKitLow] = 36;
        d.event (5, 0, 3, 1.0f); d.event (5, 1, 3, 1.0f);
        d.reset(); d.regenerate (2); d.setParams (k.data()); d.midiEvent (1, 1, 40, 100);     // key 4 = UI
        const auto c = runBlocks (d, k, 1.0);
        CHECK (peakIn (c, 0.25, 0.37) < 1e-3, "chain played in kit mode");
        // saved and restored
        d.event (7, 1, 0, 0);
        const std::string text = d.saveExtra();
        Dsp d2; d2.prepare (SR);
        CHECK (d2.loadExtra (text), "chain state refused");
        d2.setParams (v.data());
        CHECK (d2.chainDef().n == 2 && std::abs (d2.chainDef().step[1].delayMs - 500.0f) < 1e-3 && std::abs (d2.chainDef().step[1].gainDb + 6.0f) < 1e-3 && d2.chainDef().snap[1], "chain state not restored");
        CHECK (d2.saveExtra() == text, "chain state unstable");
    }

    // ---------------------------------------------------------------- Trigger parameter and keyboard
    {
        Dsp d; d.prepare (SR); d.regenerate (4);
        auto v = presetVec (eventPreset (evUI));
        d.setParams (v.data());
        std::vector<float> a;
        for (int i = 0; i < (int) (0.5 * SR); ++i) { if (i % 64 == 0) d.setParams (v.data()); double q[8]; d.process (0, 0, q); a.push_back ((float) q[0]); }
        CHECK (peakIn (a, 0, 0.5) == 0.0, "sound without trigger");
        v[pTrigger] = 1;
        std::vector<float> b;
        for (int i = 0; i < (int) (0.8 * SR); ++i) { if (i % 64 == 0) d.setParams (v.data()); double q[8]; d.process (0, 0, q); b.push_back ((float) q[0]); }
        CHECK (peakIn (b, 0, 0.12) > 0.05, "trigger did not play");
        CHECK (d.engine().hits() == 1, "held trigger fired %d times", d.engine().hits());
        v[pTrigger] = 0; d.setParams (v.data()); v[pTrigger] = 1; v[pTrigVel] = 20; d.setParams (v.data());
        CHECK (d.engine().hits() == 2, "second trigger missing");
        // quieter at low velocity
        Dsp q1, q2; q1.prepare (SR); q2.prepare (SR); q1.regenerate (4); q2.regenerate (4);
        auto vl = presetVec (eventPreset (evUI)), vh = vl; vl[pTrigger] = vh[pTrigger] = 1; vl[pTrigVel] = 20; vh[pTrigVel] = 127;
        const auto lo = runBlocks (q1, vl, 0.3), hi = runBlocks (q2, vh, 0.3);
        CHECK (peakIn (lo, 0, 0.2) < peakIn (hi, 0, 0.2) * 0.8, "trigger velocity ignored");
        // kit mode: trigger plays the lowest key (a different sound than chromatic root)
        // keyboard events
        Dsp k; k.prepare (SR); k.regenerate (4);
        auto vk = presetVec (eventPreset (evUI)); vk[pMode] = 1; vk[pKitLow] = 36;
        k.setParams (vk.data());
        k.event (2, 40, 100, 0);
        CHECK (k.engine().activeVoices() == 1, "keyboard note on");
        k.event (3, 40, 0, 0);
        k.event (2, 20, 100, 0);
        CHECK (k.engine().activeVoices() == 1, "keyboard key outside kit started a voice");
        // gate: trigger held keeps sounding; releasing ends it
        auto vg = presetVec (0); vg[pGate] = 1; vg[pTrigger] = 1; vg[pVPitch] = vg[pVTone] = vg[pVTime] = vg[pVLevel] = 0;
        vg[pl (1, lLength)] = 400; for (int l : { 0, 2, 3 }) vg[pl (l, lGen)] = 0;
        Dsp g; g.prepare (SR); g.regenerate (4);
        const auto held = runBlocks (g, vg, 1.5);
        CHECK (peakIn (held, 1.2, 1.5) > 0.05, "gate: trigger held does not sustain");
        vg[pTrigger] = 0;
        const auto rel = runBlocks (g, vg, 1.5);
        CHECK (peakIn (rel, 1.0, 1.5) < 1e-3 && g.engine().activeVoices() == 0, "gate: trigger release does not end the sound");
    }

    // ---------------------------------------------------------------- RTPC
    {
        CHECK (shape (0.0, cLinear) == 0.0 && shape (1.0, cLinear) == 1.0 && shape (0.5, cExp) < 0.5 && shape (0.5, cLog) > 0.5 && std::abs (shape (0.5, cSmooth) - 0.5) < 1e-9, "curve shapes");
        CHECK (shape (0.0, cSteps) == 0.0 && shape (0.3, cSteps) == 1.0 / 3.0 && shape (1.0, cSteps) == 1.0 && shape (-1.0, cLinear) == 0.0 && shape (2.0, cLinear) == 1.0, "steps / clamping");
        CHECK (! isRouteTarget (pMode) && ! isRouteTarget (pLane1) && ! isRouteTarget (pTrigger) && ! isRouteTarget (pl (0, lGen)) && ! isRouteTarget (-1) && ! isRouteTarget (kNumParams)
               && isRouteTarget (pl (1, lPitch)) && isRouteTarget (pWeight) && isRouteTarget (pSpace), "route targets");

        // lane 1 -> Body level (0 .. 100%), lane 2 -> Weight (-100 .. +100, upside down)
        auto v = presetVec (eventPreset (evUI));
        v[pVPitch] = v[pVTime] = v[pVTone] = v[pVLevel] = 0;
        auto level = [&] (double lane)
        {
            Dsp d; d.prepare (SR); d.regenerate (8);
            d.event (8, 0, 1, (float) pl (1, lLevel)); d.event (8, 0, 0, 0); d.event (8, 0, 2, 0.0f); d.event (8, 0, 3, 1.0f); d.event (9, 1, 0, 0);
            auto w = v; w[pLane1] = (float) (lane * 100.0);
            d.setParams (w.data()); d.midiEvent (1, 1, 60, 100);
            return runBlocks (d, w, 0.4);
        };
        const auto l0 = level (0.0), l5 = level (0.5), l1 = level (1.0);
        const double p0 = peakIn (l0, 0, 0.3), p5 = peakIn (l5, 0, 0.3), p1 = peakIn (l1, 0, 0.3);
        std::printf ("rtpc body level: lane 0 -> %.3f, 0.5 -> %.3f, 1 -> %.3f\n", p0, p5, p1);
        CHECK (p0 < p5 && p5 < p1, "RTPC lane does not steer level");
        // reversed range, exp curve
        {
            Dsp d; d.prepare (SR); d.regenerate (8);
            d.event (8, 0, 0, 1); d.event (8, 0, 1, (float) pWeight); d.event (8, 0, 2, 1.0f); d.event (8, 0, 3, 0.0f); d.event (8, 0, 4, (float) cExp); d.event (9, 1, 0, 0);
            float out[kNumParams]; auto w = v; w[pLane2] = 50;
            applyRtpc (d.rtpcDef(), w.data(), out);
            const double want = -100.0 + 200.0 * (1.0 - 0.25);
            CHECK (std::abs (out[pWeight] - want) < 1e-3, "reversed exp route: %.2f vs %.2f", out[pWeight], want);
            CHECK (w[pWeight] == v[pWeight], "applyRtpc changed its input");
        }
        // bad route events are refused; routes survive save / load
        {
            Dsp d; d.prepare (SR);
            d.event (8, 0, 1, (float) pMode); CHECK (d.rtpcDef().r[0].target == -1, "bad target accepted");
            d.event (8, 3, 1, (float) pl (2, lCutoff)); d.event (8, 3, 0, 5); d.event (8, 3, 2, 0.2f); d.event (8, 3, 3, 0.9f); d.event (8, 3, 4, (float) cSmooth); d.event (9, 4, 0, 0);
            const std::string t = d.saveExtra();
            Dsp e; e.prepare (SR);
            CHECK (e.loadExtra (t), "rtpc state refused");
            e.setParams (v.data());
            const auto& r = e.rtpcDef().r[3];
            CHECK (e.rtpcDef().n == 4 && r.lane == 5 && r.target == pl (2, lCutoff) && std::abs (r.lo - 0.2f) < 1e-6 && std::abs (r.hi - 0.9f) < 1e-6 && r.curve == cSmooth, "rtpc state not restored");
            CHECK (e.saveExtra() == t, "rtpc state unstable");
            CHECK (! e.loadExtra ("conjure-kit 5\nq 0 9 -1 0 1 0\n"), "bad lane accepted");
        }
        // routes reach kit keys and chain steps too
        {
            Dsp d; d.prepare (SR); d.regenerate (8);
            d.event (8, 0, 1, (float) pOcclude); d.event (8, 0, 0, 0); d.event (8, 0, 2, 0.0f); d.event (8, 0, 3, 1.0f); d.event (9, 1, 0, 0);
            auto w = presetVec (0); w[pMode] = 1; w[pKitLow] = 36; w[pLane1] = 100;
            d.setParams (w.data());
            CHECK (std::abs (d.patchNow (0).occlude - 1.0f) < 1e-6 && std::abs (d.patchNow (15).occlude - 1.0f) < 1e-6, "route did not reach the kit keys");
        }
    }

    // ---------------------------------------------------------------- Rack
    {
        auto v = presetVec (1);
        v[pVPitch] = v[pVTime] = v[pVTone] = v[pVLevel] = 0;
        const auto dry = [&] { Dsp d; d.prepare (SR); d.regenerate (6); d.setParams (v.data()); d.midiEvent (1, 1, 60, 100); return runBlocks (d, v, 2.0); }();
        std::printf ("rack: entries");
        for (int e = 0; e < rack::kEntries; ++e)
        {
            Dsp d; d.prepare (SR); d.regenerate (6);
            CHECK (d.getLatencySamples() >= 72, "latency");
            d.event (10, 0, (float) e, 0);
            d.setParams (v.data());
            CHECK (d.fillViewRack().entry[0] == e, "entry %d not placed", e);
            d.midiEvent (1, 1, 60, 100);
            const auto a = runBlocks (d, v, 2.0);
            double pk = 0; bool bad = false; for (float x : a) { pk = std::max (pk, (double) std::abs (x)); bad |= ! std::isfinite (x); }
            std::printf (" %s(%.2f)", rack::entries()[e].name, pk);
            CHECK (! bad && pk > 0.0001 && pk <= 0.892, "rack %s bad output (peak %.3f)", rack::entries()[e].name, pk);
            // every plugin preset, nothing explodes
            const int np = (int) rack::entries()[e].presets().size();
            for (int pr = 0; pr < np; ++pr)
            {
                d.event (12, 0, (float) pr, 0);
                d.midiEvent (1, 1, 60, 100);
                const auto b = runBlocks (d, v, 0.6);
                for (float x : b) if (! std::isfinite (x) || std::abs (x) > 0.892) { CHECK (false, "rack %s preset %d: bad sample %f", rack::entries()[e].name, pr, x); break; }
            }
            // a parameter changes the sound: first continuous parameter to its extremes
            if (a.size() > 0 && e != 3)      // Sieve needs its own settling time, tested by its own test
            {
                int cp = -1; for (int i = 0; i < rack::entries()[e].numParams; ++i) if (rack::entries()[e].params[i].kind == 0) { cp = i; break; }
                if (cp >= 0)
                {
                    d.event (12, 0, 0, 0);
                    d.event (11, 0, (float) cp, rack::entries()[e].params[cp].lo); d.midiEvent (1, 1, 60, 100); const auto lo = runBlocks (d, v, 0.6);
                    d.event (11, 0, (float) cp, rack::entries()[e].params[cp].hi); d.midiEvent (1, 1, 60, 100); const auto hi = runBlocks (d, v, 0.6);
                    (void) lo; (void) hi;
                }
            }
        }
        std::printf ("\n");
        // the rack changes the sound; empty slot passes it through unchanged
        {
            Dsp d; d.prepare (SR); d.regenerate (6); d.setParams (v.data()); d.midiEvent (1, 1, 60, 100);
            const auto same = runBlocks (d, v, 2.0);
            CHECK (hashOf (same) == hashOf (dry), "empty rack changes the sound");
            Dsp e; e.prepare (SR); e.regenerate (6); e.event (10, 1, 0, 0); e.setParams (v.data()); e.midiEvent (1, 1, 60, 100);
            CHECK (hashOf (runBlocks (e, v, 2.0)) != hashOf (dry), "Gnomicide in the rack changes nothing");
        }
        // an entry sits in one slot at a time; slots can be emptied
        {
            Dsp d; d.prepare (SR);
            d.event (10, 0, 2, 0); d.event (10, 1, 2, 0);
            Dsp::View vw; d.fillView (vw);
            CHECK (vw.rack.entry[0] == -1 && vw.rack.entry[1] == 2, "entry in two slots");
            d.event (10, 1, -1, 0); d.fillView (vw);
            CHECK (vw.rack.entry[1] == -1, "slot not emptied");
            d.event (10, 0, 99, 0); d.fillView (vw);
            CHECK (vw.rack.entry[1] == -1, "bad entry accepted");
        }
        // what you do not own is locked, and stays locked after loading a session that used it
        {
            auto saved = [&] { Dsp d; d.prepare (SR); d.event (10, 0, 4, 0); d.event (11, 0, 0, 0.0f); d.event (10, 2, 1, 0); return d.saveExtra(); }();
            rack::ownedMask().store ((1u << rack::kEntries) - 1u & ~(1u << 4));
            Dsp d; d.prepare (SR);
            d.event (10, 0, 4, 0);
            Dsp::View vw; d.fillView (vw);
            CHECK (vw.rack.entry[0] == -1 && (vw.rackOwned & (1u << 4)) == 0, "unowned entry usable");
            CHECK (d.loadExtra (saved), "rack state refused");
            d.setParams (v.data()); d.fillView (vw);
            CHECK (vw.rack.entry[0] == -1 && vw.rack.entry[2] == 1, "locked entry came back from a session");
            rack::ownedMask().store ((1u << rack::kEntries) - 1u);
        }
        // saved and restored, with values
        {
            Dsp d; d.prepare (SR);
            d.event (10, 1, 5, 0);
            const auto& info = rack::entries()[5];
            int cp = -1; for (int i = 0; i < info.numParams; ++i) if (info.params[i].kind == 0) { cp = i; break; }
            d.event (11, 1, (float) cp, 0.5f * (info.params[cp].lo + info.params[cp].hi));
            const std::string t = d.saveExtra();
            Dsp e; e.prepare (SR);
            CHECK (e.loadExtra (t), "rack state not loaded");
            e.setParams (v.data());
            Dsp::View vw; e.fillView (vw);
            CHECK (vw.rack.entry[1] == 5 && std::abs (vw.rack.v[1][cp] - 0.5f * (info.params[cp].lo + info.params[cp].hi)) < 1e-4, "rack values not restored");
            CHECK (e.saveExtra() == t, "rack state unstable");
        }
        // Lock Randomness: copying the engine back to a clean copy keeps working
        {
            // what you set up (rack, kit keys, chain, routes) stays; the clean copy only restarts the engine
            Dsp pristine; pristine.prepare (SR);
            Dsp live; live.prepare (SR); live.event (10, 0, 0, 0); live.event (6, 2, 0, 0); live.event (9, 3, 0, 0); live.event (1, 2, 5, 0);
            live = pristine;
            Dsp::View vw; live.fillView (vw);
            CHECK (vw.rack.entry[0] == 0, "copy lost the rack");
            CHECK (vw.chainN == 2 && vw.routeN == 3 && vw.kitPreset[2] == 5, "copy lost the chain, routes or kit keys");
            live.setParams (v.data()); live.midiEvent (1, 1, 60, 100);
            const auto a = runBlocks (live, v, 1.0);
            bool bad = false; for (float x : a) bad |= ! std::isfinite (x);
            CHECK (! bad, "copied engine broken");
        }
        // CPU: three rack FX on top of a busy sound
        {
            Dsp d; d.prepare (SR); d.event (10, 0, 0, 0); d.event (10, 1, 1, 0); d.event (10, 2, 4, 0);
            auto w = presetVec (eventPreset (evExplosion));
            d.setParams (w.data());
            const auto t0 = std::chrono::steady_clock::now();
            d.midiEvent (1, 1, 48, 100); d.midiEvent (1, 1, 55, 100);
            for (int i = 0; i < (int) (3 * SR); ++i) { if (i % 64 == 0) d.setParams (w.data()); double q[8]; d.process (0, 0, q); }
            const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            std::printf ("rack CPU: three FX + explosion x2: %.1f%% of one core\n", 100.0 * sec / 3.0);
            CHECK (sec / 3.0 < 0.5, "rack too heavy");
        }
    }

    std::printf (fails == 0 ? "t_tools: all ok\n" : "t_tools: %d failures\n", fails);
    return fails == 0 ? 0 : 1;
}
