// Slumber offline test of the bed itself (Old Sound on: what sessions from before 1.0.0 use; the dreams have t_dream.cpp). g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips/Slumber/Source plugins/cantrips/Slumber/tests/t_slumber.cpp
#include "SlumberDsp.h"
#include <chrono>
#include <cstdio>
using namespace slm;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

std::array<float, kNumParams> cur;
struct Out { std::vector<float> l, r; double peak = 0; bool finite = true; };

// input: a vowel-ish buzz burst at t0 for secs, plus a short footstep-like click burst; silence otherwise
static double inputAt (long i, double sr, int kind)
{
    const double t = i / sr;
    if (kind == 0) return 0.0;
    if (kind == 1) // a 0.6 s buzzy phrase at 0.2 s
    {
        if (t < 0.2 || t > 0.8) return 0.0;
        const double ph = (t - 0.2) * 140.0, e = std::sin ((t - 0.2) / 0.6 * 3.14159);
        return e * 0.4 * ((ph - std::floor (ph)) * 2.0 - 1.0);
    }
    // kind 2: a steady pink-ish 220 Hz tone
    return 0.2 * std::sin (6.2831853 * 220.0 * t);
}

static Out render (Dsp& d, double sr, double secs, int kind, const std::vector<std::pair<double, std::pair<int, float>>>& autom = {})
{
    Out o; const long n = (long) (secs * sr); o.l.resize ((size_t) n); o.r.resize ((size_t) n);
    std::array<float, kNumParams> p; for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = oldDefault (i);
    // (the caller's values are set through d.setParams before; autom changes them at a time)
    double out8[8]; size_t ai = 0;
    for (long i = 0; i < n; ++i)
    {
        while (ai < autom.size() && i >= (long) (autom[ai].first * sr)) { cur[(size_t) autom[ai].second.first] = autom[ai].second.second; d.setParams (cur.data()); ++ai; }
        const double x = inputAt (i, sr, kind);
        d.process (x, x * 0.9, out8);
        o.l[(size_t) i] = (float) out8[0]; o.r[(size_t) i] = (float) out8[1];
        for (int k = 2; k < 8; ++k) if (out8[k] != 0.0) o.finite = false;
        if (! std::isfinite (out8[0]) || ! std::isfinite (out8[1])) o.finite = false;
        o.peak = std::max ({ o.peak, std::abs (out8[0]), std::abs (out8[1]) });
    }
    return o;
}

static void setAll (Dsp& d, const std::vector<std::pair<int, float>>& v)
{
    for (int i = 0; i < kNumParams; ++i) cur[(size_t) i] = oldDefault (i);
    cur[pClassic] = 1.0f;
    for (auto& kv : v) cur[(size_t) kv.first] = kv.second;
    d.setParams (cur.data());
}
static double rms (const std::vector<float>& x, double a, double b, double sr)
{
    double s = 0; long i0 = (long) (a * sr), i1 = std::min ((long) x.size(), (long) (b * sr)), n = 0;
    for (long i = i0; i < i1; ++i, ++n) s += (double) x[(size_t) i] * x[(size_t) i];
    return n ? std::sqrt (s / n) : 0.0;
}
static double db (double x) { return 20.0 * std::log10 (std::max (x, 1.0e-12)); }

int main()
{
    const double SR = 48000.0;
    // 1. every preset x every model: finite, bounded, audible
    {
        bool allOk = true; double worst = 0;
        for (auto& pr : presets())
            for (int m = 0; m < 3; ++m)
            {
                Dsp d; d.prepare (SR);
                std::vector<std::pair<int, float>> v = pr.values; v.push_back ({ pModel, (float) m }); v.push_back ({ pClassic, 1.0f });
                // the preset's own model wins if it set one and m is the same; otherwise force the loop through all three
                setAll (d, v);
                auto o = render (d, SR, 6.0, 1);
                const double r = rms (o.l, 0.3, 6.0, SR);
                if (! o.finite || o.peak > 1.0 || r < 1.0e-5) { allOk = false; std::printf ("   %s model %d: finite %d peak %.3f rms %.1f dB\n", pr.name, m, (int) o.finite, o.peak, db (r)); }
                worst = std::max (worst, o.peak);
                if (o.peak > 0.95) std::printf ("   hot: %s model %d peak %.3f\n", pr.name, m, o.peak);
            }
        check (allOk, "every preset x every model: finite, peak <= 1, audible");
        std::printf ("   worst peak %.3f\n", worst);
    }
    // 2. every spread, filter mode and wobble shape
    {
        bool allOk = true;
        for (int s = 0; s < 3; ++s) for (int f = 0; f < 5; ++f) for (int w = 0; w < 6; ++w)
        {
            Dsp d; d.prepare (SR);
            setAll (d, { { pSpread, (float) s }, { pFilter, (float) f }, { pWobble, (float) w }, { pWobbleDepth, 80 }, { pEcho, 70 }, { pDrone, 30 }, { pResMix, 30 }, { pReso, 70 }, { pNoise, 20 } });
            auto o = render (d, SR, 3.0, 1);
            if (! o.finite || o.peak > 1.0) { allOk = false; std::printf ("   spread %d filter %d wobble %d: finite %d peak %.3f\n", s, f, w, (int) o.finite, o.peak); }
        }
        check (allOk, "every spread x filter mode x wobble shape: finite, bounded");
    }
    // 3. Mix 0 is the dry sound exactly (at Output 0 dB)
    {
        Dsp d; d.prepare (SR); setAll (d, { { pMix, 0 }, { pDrone, 50 }, { pEcho, 80 }, { pFog, 80 } });
        auto o = render (d, SR, 1.5, 1);
        double err = 0; for (long i = (long) (0.5 * SR); i < (long) o.l.size(); ++i) err = std::max (err, (double) std::abs (o.l[(size_t) i] - (float) inputAt (i, SR, 1)));
        check (err < 1.0e-6, "Mix 0 passes the input untouched");
    }
    // 4. silence in and no drone: silence out, and a drained tail
    {
        Dsp d; d.prepare (SR); setAll (d, { { pEcho, 60 }, { pFog, 60 } });
        auto o = render (d, SR, 40.0, 0);
        check (o.peak < 1.0e-9, "silence in, silence out (no self-oscillation, no noise)");
        Dsp d2; d2.prepare (SR); setAll (d2, { { pEcho, 60 }, { pFog, 60 } });
        auto o2 = render (d2, SR, 40.0, 1);
        const double tail = db (rms (o2.l, 36.0, 40.0, SR));
        std::printf ("   tail level 36-40 s after a phrase: %.1f dB\n", tail);
        check (tail < -80.0, "a phrase's tail drains (echo 60, fog 60) below -80 dB within 36 s");
    }
    // 5. drone pitch (zero-crossing rate) follows Pitch; drone alone with sine only is steady
    {
        const double want[3] = { 130.81, 261.63, 65.41 }; const float semi[3] = { 0, 12, -12 };
        bool ok = true;
        for (int k = 0; k < 3; ++k)
        {
            Dsp d; d.prepare (SR); setAll (d, { { pDrone, 80 }, { pPitch, semi[k] }, { pMix, 100 }, { pEcho, 0 }, { pFog, 0 }, { pDrift, 0 }, { pTone, 50 } });
            auto o = render (d, SR, 3.0, 0);
            // autocorrelation: the shortest lag that is nearly as strong as the best
            const long a0 = (long) (1.0 * SR), N = (long) (0.4 * SR);
            std::vector<double> ac; const int lo = (int) (SR / 600.0), hi = (int) (SR / 40.0);
            double best = 0; ac.assign ((size_t) hi + 1, 0.0);
            for (int lag = lo; lag <= hi; ++lag) { double sum = 0; for (long i = a0; i < a0 + N; i += 2) sum += (double) o.l[(size_t) i] * o.l[(size_t) (i + lag)]; ac[(size_t) lag] = sum; best = std::max (best, sum); }
            int lagBest = lo; for (int lag = lo + 1; lag < hi; ++lag) if (ac[(size_t) lag] >= 0.9 * best && ac[(size_t) lag] >= ac[(size_t) lag - 1] && ac[(size_t) lag] >= ac[(size_t) lag + 1]) { lagBest = lag; break; }
            const double f = SR / lagBest;
            if (std::abs (f / want[k] - 1.0) > 0.04) { ok = false; std::printf ("   pitch %.0f st: got %.1f Hz want %.1f\n", (double) semi[k], f, want[k]); }
        }
        check (ok, "drone pitch follows Pitch (C3, +12, -12) within 4 %");
        Dsp d; d.prepare (SR); setAll (d, { { pDrone, 100 }, { pMix, 100 }, { pEcho, 0 }, { pFog, 0 } });
        auto o = render (d, SR, 3.0, 0);
        std::printf ("   drone at 100 %%: peak %.3f, rms %.1f dB\n", o.peak, db (rms (o.l, 1, 3, SR)));
    }
    // 5b. the drone follows the input's level, slowly
    {
        Dsp d1; d1.prepare (SR); setAll (d1, { { pDrone, 100 }, { pFollow, 100 }, { pMix, 100 }, { pEcho, 0 }, { pFog, 0 } });
        auto o1 = render (d1, SR, 16.0, 1);
        Dsp d0; d0.prepare (SR); setAll (d0, { { pDrone, 100 }, { pFollow, 0 }, { pMix, 100 }, { pEcho, 0 }, { pFog, 0 } });
        auto o0 = render (d0, SR, 16.0, 1);
        const double fall1 = db (rms (o1.l, 2, 3, SR)) - db (rms (o1.l, 14, 15, SR)), fall0 = db (rms (o0.l, 2, 3, SR)) - db (rms (o0.l, 14, 15, SR));
        std::printf ("   drone after a phrase, 2.5 s vs 14.5 s: Follow 100 falls %.1f dB, Follow 0 falls %.1f dB\n", fall1, fall0);
        check (fall1 > 6.0 && std::abs (fall0) < 0.5, "Drone Follow: the drone fades slowly after the sound and 0 keeps it steady");
        // it rises with the sound but not within one cycle of a note (slow)
        const double rise = db (rms (o1.l, 0.9, 1.0, SR)) - db (rms (o1.l, 0.0, 0.1, SR));
        std::printf ("   rise over the phrase (0.95 s vs 0.05 s): %.1f dB\n", rise);
    }
    // 6. Freeze holds the tail steady, and without Freeze the same tail decays
    {
        auto run = [&] (bool frz, double& r1, double& r2, double& r3)
        {
            Dsp d; d.prepare (SR); setAll (d, { { pEcho, 50 }, { pFog, 50 }, { pMix, 100 } });
            auto o = render (d, SR, 22.0, 1, { { 1.0, { pFreeze, frz ? 1.0f : 0.0f } } });
            r1 = rms (o.l, 4.0, 6.0, SR); r2 = rms (o.l, 12.0, 14.0, SR); r3 = rms (o.l, 20.0, 22.0, SR);
        };
        double a1, a2, a3, b1, b2, b3; run (true, a1, a2, a3); run (false, b1, b2, b3);
        std::printf ("   frozen: %.1f / %.1f / %.1f dB   free: %.1f / %.1f / %.1f dB (at 4, 12, 20 s)\n", db (a1), db (a2), db (a3), db (b1), db (b2), db (b3));
        check (a1 > 1.0e-4 && db (a3) - db (a1) > -3.0 && db (a3) - db (a1) < 3.0, "Freeze: the tail holds within 3 dB over 16 s");
        check (db (b3) < db (a3) - 20.0, "without Freeze the same tail has decayed 20 dB further");
        // releasing Freeze lets it go
        Dsp d; d.prepare (SR); setAll (d, { { pEcho, 50 }, { pFog, 50 }, { pMix, 100 } });
        auto o = render (d, SR, 70.0, 1, { { 1.0, { pFreeze, 1.0f } }, { 10.0, { pFreeze, 0.0f } } });
        check (o.finite && db (rms (o.l, 66.0, 70.0, SR)) < -70.0, "releasing Freeze lets the tail drain");
        // Freeze with Echo and Fog at 0 still holds something
        Dsp d3; d3.prepare (SR); setAll (d3, { { pEcho, 0 }, { pFog, 0 }, { pMix, 100 } });
        auto o3 = render (d3, SR, 6.0, 1, { { 1.0, { pFreeze, 1.0f } } });
        check (o3.finite && o3.peak <= 1.0, "Freeze with Echo 0 and Fog 0 is finite and bounded");
    }
    // 7. looper: record 1 s of a tone, play it back, check it is periodic, click-free, stops at speed 0
    {
        Dsp d; d.prepare (SR); setAll (d, { { pLoop, 100 }, { pMix, 100 }, { pEcho, 0 }, { pFog, 0 }, { pTone, 50 } });
        auto o = render (d, SR, 8.0, 2, { { 0.5, { pLoopRec, 1.0f } }, { 1.5, { pLoopRec, 0.0f } } });
        // the input is a steady tone throughout so the wet = input + loop; the loop adds a periodic 1 s amplitude dip at the seam
        double worstStep = 0; for (size_t i = 1; i < o.l.size(); ++i) worstStep = std::max (worstStep, (double) std::abs (o.l[i] - o.l[i - 1]));
        std::printf("   looper worst sample step %.3f (a 220 Hz tone at 0.2 steps %.3f)\n", worstStep, 0.2 * 6.2831853 * 220.0 / SR * 2);
        check (o.finite && o.peak <= 1.0, "looper: finite and bounded");
        check (worstStep < 0.2, "looper: no clicks at the seam");
        // silent input, then loop only: a loop recorded from a phrase plays on after the phrase ends
        Dsp d2; d2.prepare (SR); setAll (d2, { { pLoop, 100 }, { pMix, 100 }, { pEcho, 0 }, { pFog, 0 } });
        auto o2 = render (d2, SR, 6.0, 1, { { 0.1, { pLoopRec, 1.0f } }, { 1.0, { pLoopRec, 0.0f } } });
        check (rms (o2.l, 3.0, 5.5, SR) > 0.02, "looper: the recorded phrase repeats after the input has stopped");
        Dsp d3; d3.prepare (SR); setAll (d3, { { pLoop, 100 }, { pMix, 100 }, { pEcho, 0 }, { pFog, 0 }, { pSpeed, 0.0f } });
        auto o3 = render (d3, SR, 6.0, 1, { { 0.1, { pLoopRec, 1.0f } }, { 1.0, { pLoopRec, 0.0f } } });
        check (rms (o3.l, 3.0, 5.5, SR) < 1.0e-4, "looper: Speed 0 stops it");
        Dsp d4; d4.prepare (SR); setAll (d4, { { pLoop, 100 }, { pMix, 100 }, { pEcho, 0 }, { pFog, 0 }, { pSpeed, -1.0f } });
        auto o4 = render (d4, SR, 6.0, 1, { { 0.1, { pLoopRec, 1.0f } }, { 1.0, { pLoopRec, 0.0f } } });
        check (rms (o4.l, 3.0, 5.5, SR) > 0.02, "looper: backwards plays too");
    }
    // 8. seeds repeat; another seed differs (Drift and wobble)
    {
        auto run = [&] (unsigned seed) { Dsp d; d.prepare (SR); d.regenerate (seed); setAll (d, { { pDrift, 100 }, { pWobble, 2 }, { pWobbleDepth, 80 }, { pEcho, 60 }, { pDrone, 40 } }); return render (d, SR, 4.0, 1); };
        auto a = run (7), b = run (7), c = run (8);
        check (a.l == b.l, "the same seed gives the same sound");
        check (a.l != c.l, "another seed gives another sound");
    }
    // 9. fuzz: random parameters, three sample rates, finite and bounded, others silent
    {
        const double rates[3] = { 44100.0, 48000.0, 96000.0 };
        bool ok = true; unsigned s = 12345u;
        auto rnd = [&] { s = s * 1664525u + 1013904223u; return (s >> 8) * (1.0 / 16777216.0); };
        for (int t = 0; t < 30; ++t)
        {
            Dsp d; d.prepare (rates[t % 3]);
            for (int i = 0; i < kNumParams; ++i)
            {
                const auto& p = kParams[i];
                float v = (float) (p.lo + rnd() * (p.hi - p.lo));
                if (p.kind == 2) v = (float) (int) std::lround (v);
                if (p.kind == 1) v = rnd() > 0.5 ? 1.0f : 0.0f;
                cur[(size_t) i] = v;
            }
            d.setParams (cur.data());
            auto o = render (d, rates[t % 3], 4.0, t % 2 ? 1 : 2);
            if (! o.finite || o.peak > 1.0) { ok = false; std::printf ("   fuzz %d (%.0f Hz): finite %d peak %.3f\n", t, rates[t % 3], (int) o.finite, o.peak); }
        }
        check (ok, "30 random parameter sets at 44.1 / 48 / 96 kHz: finite, bounded");
    }
    // 10. parameter changes while playing (zipper): a tone through, sweep Tone, Pitch, Time, no huge steps
    {
        Dsp d; d.prepare (SR); setAll (d, { { pDrone, 60 }, { pMix, 100 }, { pEcho, 50 }, { pFog, 30 } });
        std::vector<std::pair<double, std::pair<int, float>>> au;
        for (int k = 0; k < 40; ++k) { au.push_back ({ 1.0 + k * 0.1, { pTone, (float) (10 + k * 2) } }); au.push_back ({ 1.0 + k * 0.1, { pTime, (float) (200 + k * 20) } }); au.push_back ({ 1.0 + k * 0.1, { pPitch, (float) (k % 5) } }); }
        auto o = render (d, SR, 6.0, 2, au);
        double worst = 0; for (size_t i = 1; i < o.l.size(); ++i) worst = std::max (worst, (double) std::abs (o.l[i] - o.l[i - 1]));
        std::printf ("   automation: worst sample step %.3f\n", worst);
        check (o.finite && worst < 0.35, "automating Tone, Time and Pitch does not click");
    }
    // 11. cost
    {
        Dsp d; d.prepare (SR); setAll (d, { { pDrone, 50 }, { pLoop, 50 }, { pEcho, 70 }, { pFog, 70 }, { pResMix, 40 }, { pModel, 1 }, { pNoise, 20 }, { pWobbleDepth, 60 } });
        const auto t0 = std::chrono::steady_clock::now();
        auto o = render (d, SR, 20.0, 1);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("   cost: %.1f %% of one core (heavy settings, 48 kHz)\n", sec / 20.0 * 100.0);
        check (sec / 20.0 < 0.15 && o.finite, "CPU under 15 % of a core at heavy settings");
    }
    // 0.10.0: Whorl as a second stage: transparent at its default Mix of 0, an echo tail laid over the bed at Mix 60, finite, and its presets render
    {
        auto run = [&] (float wMix, float wDelay, float wReverb, bool freezeShared) -> Out
        {
            std::array<float, kNumParams> q; for (int i = 0; i < kNumParams; ++i) q[(size_t) i] = oldDefault (i); q[pClassic] = 1.0f;
            q[pEcho] = 0; q[pFog] = 0; q[pMix] = 0; q[pFollow] = 0;     // the bed passes the input
            q[pW0 + whl::pMix] = wMix; q[pW0 + whl::pDelay] = wDelay; q[pW0 + whl::pReverb] = wReverb;
            if (freezeShared) q[pFreeze] = 1;
            cur = q; Dsp d; d.prepare (48000.0); d.setParams (cur.data());
            return render (d, 48000.0, 3.0, 1);
        };
        const Out off = run (0, 35, 30, false), on = run (60, 70, 40, false);
        auto tail = [] (const Out& o) { double e = 0; for (size_t i = (size_t) (1.4 * 48000); i < o.l.size(); ++i) e += o.l[i] * o.l[i]; return e; };
        std::printf ("Whorl stage: tail energy after the phrase %.2e off, %.2e at Mix 60\n", tail (off), tail (on));
        check (tail (on) > 20.0 * tail (off) + 1.0e-9 && on.finite, "Whorl's echo and reverb ring after the phrase when its Mix is up");
        check (off.finite && tail (off) < 1.0e-6, "Whorl at Mix 0 adds nothing");
        const Out fr = run (60, 50, 60, true);
        check (fr.finite, "the shared Freeze with Whorl on is finite");
        bool ok = true;
        for (size_t k = 0; k < presets().size(); ++k)
        {
            std::array<float, kNumParams> q; for (int i = 0; i < kNumParams; ++i) q[(size_t) i] = oldDefault (i); q[pClassic] = 1.0f;
            for (auto& kv : presets()[k].values) q[(size_t) kv.first] = kv.second;
            cur = q; Dsp d; d.prepare (48000.0); d.setParams (cur.data());
            const Out o = render (d, 48000.0, 2.0, 2);
            if (! o.finite || o.peak > 4.0) { std::printf ("  preset %zu (%s) bad: finite %d peak %.2f\n", k, presets()[k].name, (int) o.finite, o.peak); ok = false; }
        }
        check (ok, "every preset (the bed's and Whorl's) renders finite and bounded");
    }

    std::printf ("%d failure(s)\n", fails);
    return fails ? 1 : 0;
}
