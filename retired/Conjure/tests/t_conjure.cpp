// Offline test of the Conjure engine (no JUCE):
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Conjure/Source plugins/instruments/Conjure/tests/t_conjure.cpp -o t_conjure && ./t_conjure
// Renders every event, generator and FX type, gate mode, kit mode, choke groups and variation.
// Checks NaN/Inf, levels (limiter ceiling), silence, tails ending, seeds repeat, CPU.
#include "ConjureEngine.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif
using namespace conjure;
static const double SR = 48000.0;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { std::printf ("FAIL: " __VA_ARGS__); std::printf ("\n"); ++fails; } } while (0)

struct St { double peak = 0, rms = 0, len = 0, tailPeak = 0; bool bad = false; };
static St stats (const std::vector<float>& b)
{
    St s; double sum = 0; const size_t n = b.size() / 2;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const double v = b[i];
        if (! std::isfinite (v)) s.bad = true;
        s.peak = std::max (s.peak, std::abs (v)); sum += v * v;
    }
    s.rms = n ? std::sqrt (sum / (double) b.size()) : 0; s.len = (double) n / SR;
    for (size_t i = b.size() > 4800 ? b.size() - 4800 : 0; i < b.size(); ++i) s.tailPeak = std::max (s.tailPeak, (double) std::abs (b[i]));
    return s;
}
static double hashOf (const std::vector<float>& b) { double h = 0; for (size_t i = 0; i < b.size(); ++i) h += b[i] * (double) ((i % 977) + 1); return h; }

int main()
{
#if defined(__SSE__) || defined(__x86_64__)
    _mm_setcsr (_mm_getcsr() | 0x8040);   // flush denormals, as the host does
#endif
    Engine eng; eng.prepare (SR); eng.regenerate (1234);

    std::printf ("%-10s %8s %8s %7s\n", "event", "peak", "rms", "sec");
    for (int e = 0; e < evCount; ++e)
    {
        eng.reset(); eng.setPatch (0, makeEvent (e));
        const auto b = renderHit (eng, 0, 60, 1.0, 42, SR, 8.0);
        const auto s = stats (b);
        std::printf ("%-10s %8.3f %8.4f %7.2f\n", eventName (e), s.peak, s.rms, s.len);
        CHECK (! s.bad, "%s has NaN/Inf", eventName (e));
        CHECK (s.peak > 0.02, "%s is silent (peak %.4f)", eventName (e), s.peak);
        CHECK (s.peak <= 0.892, "%s over ceiling (%.3f)", eventName (e), s.peak);
        CHECK (s.tailPeak < 1.0e-3, "%s does not end (tail %.5f)", eventName (e), s.tailPeak);
        CHECK (s.len < 7.5, "%s runs too long", eventName (e));
        // notes, velocities
        for (int note : { 36, 60, 96 })
            for (double vel : { 0.1, 1.0 })
            {
                eng.reset();
                const auto s2 = stats (renderHit (eng, 0, note, vel, 7, SR, 8.0));
                CHECK (! s2.bad && s2.peak <= 0.892 && s2.peak > 0.0, "%s note %d vel %.1f", eventName (e), note, vel);
            }
    }

    // every generator alone, extreme controls
    for (int g = 1; g < gSynthCount; ++g)      // Feed (your own sample) is in t_v2.cpp
        for (float p : { 0.0f, 0.5f, 1.0f })
        {
            Patch pt; pt.layer[0] = mk (g, 0.9f, 0, 500, 1.5f, 0, 0, 60, p, 1.0f - p);
            eng.reset(); eng.setPatch (0, pt);
            const auto s = stats (renderHit (eng, 0, 60, 1.0, 5, SR, 3.0));
            CHECK (! s.bad, "gen %s p=%.1f NaN", genName (g), p);
            CHECK (s.peak > 0.0005, "gen %s p=%.1f silent (%.5f)", genName (g), p, s.peak);
            CHECK (s.peak <= 0.892, "gen %s over ceiling", genName (g));
        }

    // every FX alone, extreme settings, on a body layer
    for (int f = 1; f < fxCount; ++f)
        for (float a : { 0.0f, 0.5f, 1.0f })
        {
            Patch pt; pt.layer[1] = mk (gOsc, 0.9f, 0, 400, 2, 0, 0, 60, 0.66f, 0.3f);
            pt.layer[1].fx[2] = { f, a, 1.0f - a, 1.0f };
            eng.reset(); eng.setPatch (0, pt);
            const auto s = stats (renderHit (eng, 0, 60, 1.0, 9, SR, 3.0));
            CHECK (! s.bad, "fx %s a=%.1f NaN", fxName (f), a);
            CHECK (s.peak > 0.001, "fx %s a=%.1f silent", fxName (f), a);
            CHECK (s.tailPeak < 1.0e-3, "fx %s a=%.1f does not end", fxName (f), a);
        }

    // seeds: same seed identical, different seed different (with variation), no variation identical
    {
        Patch pt = makeEvent (evHit); pt.vPitch = pt.vTime = pt.vTone = pt.vLevel = 0.8f; pt.vSwap = 0.5f;
        eng.reset(); eng.setPatch (0, pt);
        const double a = hashOf (renderHit (eng, 0, 60, 0.9, 777, SR, 3.0));
        eng.reset(); const double b = hashOf (renderHit (eng, 0, 60, 0.9, 777, SR, 3.0));
        eng.reset(); const double c = hashOf (renderHit (eng, 0, 60, 0.9, 778, SR, 3.0));
        CHECK (a == b, "same seed differs");
        CHECK (a != c, "different seeds are identical");
        Patch flat = makeEvent (evHit);
        eng.reset(); eng.setPatch (0, flat);
        const double d = hashOf (renderHit (eng, 0, 60, 0.9, 1, SR, 3.0));
        eng.reset(); const double e2 = hashOf (renderHit (eng, 0, 60, 0.9, 1, SR, 3.0));
        CHECK (d == e2, "no-variation repeat differs");
        std::printf ("seeds: repeat ok=%d, differ ok=%d\n", a == b, a != c);
    }

    // MIDI path: chromatic one-shot, takes repeat after regenerate(seed)
    {
        Patch pt = makeEvent (evPickup); pt.vPitch = 0.6f; pt.vTone = 0.5f;
        eng.reset(); eng.setPatch (0, pt); eng.regenerate (99);
        auto run = [&]() { eng.reset(); eng.regenerate (99); std::vector<float> o;
                           eng.midiEvent (1, 1, 64, 100);
                           for (int i = 0; i < 24000; ++i) { double l, r; eng.process (l, r); o.push_back ((float) l); o.push_back ((float) r); if (i == 12000) eng.midiEvent (1, 1, 67, 90); }
                           return o; };
        const auto a = run(), b = run();
        CHECK (hashOf (a) == hashOf (b), "midi takes do not repeat");
        CHECK (! stats (a).bad && stats (a).peak > 0.01, "midi path silent/bad");
    }

    // kit mode: keys outside the map are ignored, different keys play different events
    {
        eng.reset(); eng.setKitMode (true, { 36, 10 }, 60);
        for (int e = 0; e < evCount; ++e) eng.setPatch (e, makeEvent (e));
        eng.midiEvent (1, 1, 20, 100);
        CHECK (eng.activeVoices() == 0, "key outside kit map started a voice");
        eng.midiEvent (1, 1, 36, 100);
        CHECK (eng.activeVoices() == 1, "kit key did not start");
        eng.reset(); eng.regenerate (3); eng.midiEvent (1, 1, 36, 100);
        std::vector<float> a, b;
        for (int i = 0; i < 9600; ++i) { double l, r; eng.process (l, r); a.push_back ((float) l); }
        eng.reset(); eng.regenerate (3); eng.midiEvent (1, 1, 41, 100);   // slot 5 = Door
        for (int i = 0; i < 9600; ++i) { double l, r; eng.process (l, r); b.push_back ((float) l); }
        CHECK (hashOf (a) != hashOf (b), "kit keys sound the same");
        eng.setKitMode (false);
    }

    // choke groups
    {
        Patch pt = makeEvent (evHit); pt.choke = 1; pt.layer[3] = {}; pt.layer[2].lengthMs = 3000;
        eng.reset(); eng.setPatch (0, pt);
        eng.trigger (0, 60, 1.0, 1); eng.trigger (0, 62, 1.0, 2);
        double l, r, pk = 0;
        for (int i = 0; i < 2400; ++i) eng.process (l, r);      // 50 ms
        CHECK (eng.activeVoices() == 1, "choke left %d voices", eng.activeVoices());
        for (int i = 0; i < 4800; ++i) { eng.process (l, r); pk = std::max (pk, std::abs (l)); }
        std::printf ("choke: voices after 50ms = %d\n", eng.activeVoices());
    }

    // gate mode: held sound sustains, release ends it
    {
        Patch pt; pt.gate = true; pt.layer[1] = mk (gOsc, 0.8f, 0, 400, 1.5f, 0, 0, 60, 0.66f, 0.3f);
        eng.reset(); eng.setPatch (0, pt); eng.midiEvent (1, 1, 60, 100);
        double l, r, pk1 = 0;
        for (int i = 0; i < (int) (SR * 2.0); ++i) { eng.process (l, r); if (i > (int) (SR * 1.5)) pk1 = std::max (pk1, std::abs (l)); }
        CHECK (pk1 > 0.05, "gate: not sustained (%.4f)", pk1);
        eng.midiEvent (2, 1, 60, 0);
        double pk2 = 0;
        for (int i = 0; i < (int) (SR * 1.5); ++i) { eng.process (l, r); if (i > (int) (SR * 1.2)) pk2 = std::max (pk2, std::abs (l)); }
        CHECK (pk2 < 1.0e-3 && eng.activeVoices() == 0, "gate: did not end after release (%.5f, %d)", pk2, eng.activeVoices());
        // one-shot ignores note-off
        eng.reset(); eng.setPatch (0, makeEvent (evHit)); eng.midiEvent (1, 1, 60, 100); eng.midiEvent (2, 1, 60, 0);
        CHECK (eng.activeVoices() == 1, "one-shot stopped by note-off");
    }

    // CPU: 8 simultaneous full voices (4 layers, 16 FX, reverb, master) vs real time
    {
        Patch pt = makeEvent (evExplosion);
        for (int i = 0; i < kLayers; ++i)
        {
            pt.layer[i].lengthMs = 4000; pt.layer[i].ftype = 1; pt.layer[i].cutoff = 6000; pt.layer[i].fenv = 1.0f;
            if (pt.layer[i].gen == gOff) pt.layer[i] = mk (gSparkle, 0.4f, 0, 4000, 1, 0, 0, 60, 0.5f, 0.5f);
            const int t[4] = { fxDrive, fxPitch, fxComb, fxSlap };
            for (int k = 0; k < kFx; ++k) pt.layer[i].fx[k] = { t[k], 0.5f, 0.5f, 0.5f };
        }
        pt.tilt = 3; pt.punch = 0.5f; pt.occlude = 0.4f; pt.width = 1.3f;
        eng.reset(); eng.setPatch (0, pt);
        for (int v = 0; v < kVoices; ++v) eng.trigger (0, 48 + v * 3, 1.0, 100 + v);
        const int n = (int) (SR * 3.0);
        const auto t0 = std::chrono::steady_clock::now();
        double l, r, pk = 0; bool bad = false;
        for (int i = 0; i < n; ++i) { eng.process (l, r); pk = std::max (pk, std::abs (l)); if (! std::isfinite (l)) bad = true; }
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("CPU worst case (8 voices, 16 FX each): %.1f%% of one core, peak %.3f\n", 100.0 * sec / 3.0, pk);
        CHECK (! bad && pk <= 0.892, "stress NaN or over ceiling");
        CHECK (sec / 3.0 < 0.6, "stress too heavy: %.1f%%", 100.0 * sec / 3.0);

        eng.reset(); eng.setPatch (0, makeEvent (evHit));
        const auto t1 = std::chrono::steady_clock::now();
        for (int i = 0; i < (int) (SR * 4.0); ++i) { if (i % 12000 == 0) eng.trigger (0, 60, 1.0, (uint32_t) i + 1); eng.process (l, r); }
        const double s2 = std::chrono::duration<double> (std::chrono::steady_clock::now() - t1).count();
        std::printf ("CPU typical (a Hit every 0.25 s): %.2f%%\n", 100.0 * s2 / 4.0);
    }

    std::printf (fails == 0 ? "t_conjure: all ok\n" : "t_conjure: %d failures\n", fails);
    return fails == 0 ? 0 : 1;
}
