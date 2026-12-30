// Revenant offline test. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Revenant/Source plugins/alternative/Revenant/tests/t_revenant.cpp
#include "RevenantDsp.h"
#include <chrono>
#include <cstdio>
#include <string>
using namespace rev;
static const double SR = 48000.0;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

// a "voice": a vowel-ish buzz with an envelope
static void phrase (std::vector<float>& x, double at, double secs, double f0)
{
    for (int i = 0; i < (int) (secs * SR); ++i)
    {
        const double t = i / SR, env = std::min (1.0, t * 30.0) * std::min (1.0, (secs - t) * 20.0);
        double s = 0; for (int h = 1; h < 30; ++h) s += std::sin (sk::twoPi * f0 * h * t) * std::exp (-std::pow ((f0 * h - 700.0) / 500.0, 2) * 0.5) / h;
        const size_t k = (size_t) (at * SR) + (size_t) i; if (k < x.size()) x[k] += (float) (0.3 * env * s);
    }
}
static double rms (const std::vector<float>& x, double a, double b)
{
    double s = 0; int n = 0; for (int i = std::max (0, (int) (a * SR)); i < (int) (b * SR) && i < (int) x.size(); ++i) { s += (double) x[(size_t) i] * x[(size_t) i]; ++n; }
    return n ? std::sqrt (s / n) : 0.0;
}
static double peakOf (const std::vector<float>& x) { double p = 0; for (float v : x) p = std::max (p, (double) std::abs (v)); return p; }

int main()
{
    float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
    std::vector<float> sound ((size_t) (SR * 1.2), 0.0f); phrase (sound, 0.0, 1.2, 140.0);

    // 1. the classic: reverse -> reverb -> reverse, done independently, must match the Reverser
    {
        v[pPitch] = 0; v[pShimmer] = 0; v[pCurve] = 0; v[pGap] = 0; v[pWidth] = 100;
        std::vector<float> L, R; int start = 0;
        check (renderWet (sound.data(), (int) sound.size(), SR, v, L, R, start), "renderWet runs");
        const int n = (int) sound.size(), T = (int) (v[pSwell] * SR);
        check ((int) L.size() == n + T && start == T, "the wet is Sound + Tail long, and the sound belongs at Tail");
        // independent classic
        std::vector<float> rev (sound.rbegin(), sound.rend());
        for (int i = 0; i < std::min (n / 4, (int) (0.01 * SR)); ++i) rev[(size_t) i] *= 1.0f;   // (the edge fade is on the sound's tail end: below)
        std::vector<float> x2 (sound);
        const int f = std::min (n / 4, (int) (0.01 * SR)); for (int i = 0; i < f; ++i) x2[(size_t) (n - 1 - i)] *= (float) i / (float) f;
        sk::Fdn8 fdn; fdn.prepare (SR, 2.5, 9001u); fdn.set (0.5 + v[pSize] * 0.01 * 1.9, std::max (0.3, (double) T / SR), std::min (v[pDark] * 1.4, 14000.0), 1.0);
        const double lpC = sk::lpCoef (v[pDark], SR); double lpL = 0, lpR = 0; std::vector<float> wl ((size_t) (n + T)), wr ((size_t) (n + T)); double pk = 1e-9;
        for (int k = 0; k < n + T; ++k) { const double x = k < n ? x2[(size_t) (n - 1 - k)] : 0.0; double l, r; fdn.process (x, l, r); lpL = lpC * lpL + (1 - lpC) * l; lpR = lpC * lpR + (1 - lpC) * r; wl[(size_t) k] = (float) lpL; wr[(size_t) k] = (float) lpR; pk = std::max (pk, std::max (std::abs (lpL), std::abs (lpR))); }
        double srcPk = 0; for (float s : x2) srcPk = std::max (srcPk, (double) std::abs (s));
        const double sc = srcPk / pk * sk::dbToLin (v[pLevel]);
        double num = 0, da = 0, db = 0;
        for (int m = (int) (0.05 * SR); m < n + T - (int) (0.05 * SR); ++m)
        {
            const double a = wl[(size_t) (n + T - 1 - m)] * sc, b = L[(size_t) m];   // width 100 %: no mid/side change
            num += a * b; da += a * a; db += b * b;
        }
        const double corr = num / std::sqrt (da * db + 1e-30);
        std::printf ("classic vs Reverser: correlation %.5f, ratio %.4f\n", corr, std::sqrt (db / (da + 1e-30)));
        check (corr > 0.9999 && std::abs (std::sqrt (db / da) - 1.0) < 0.01, "the render IS reverse -> reverb -> reverse");
        // shape of it: builds up to the sound
        const double t0 = T / SR;
        const double a1 = rms (L, 0.0, 0.4), a2 = rms (L, t0 - 0.5, t0 - 0.1), a3 = rms (L, t0, t0 + 0.8), a4 = rms (L, t0 + n / SR * 0.9, (n + T) / SR);
        std::printf ("wet rms: start %.4f, just before the sound %.4f, under the sound %.4f, end %.4f; peak %.3f (sound peak %.3f)\n", a1, a2, a3, a4, peakOf (L), peakOf (sound));
        check (a2 > a1 * 3.0, "it builds toward the start of the sound");
        check (a3 > a2 * 0.3, "it carries on under the whole sound, it does not stop where the dry starts");
        check (peakOf (L) < peakOf (sound) * 1.05 && peakOf (L) > peakOf (sound) * 0.7, "100 % wet is as loud as the sound at 0 dB Swell Level");
        v[pLevel] = 6.0f; renderWet (sound.data(), n, SR, v, L, R, start); check (peakOf (L) > peakOf (sound) * 1.6, "Swell Level +6 dB is louder"); v[pLevel] = 0.0f;
        bool fin = true; for (float s : L) if (! std::isfinite (s)) fin = false; check (fin, "render has no NaN");
        // pitch and shimmer
        v[pPitch] = -12; v[pShimmer] = 50; std::vector<float> L2, R2; check (renderWet (sound.data(), n, SR, v, L2, R2, start) && peakOf (L2) > 0.05, "pitched and shimmered render works");
        v[pPitch] = 0; v[pShimmer] = 0;
    }

    // 2. Live: whole phrases, in the output timeline
    {
        float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def; w[pMode] = mLive; w[pLook] = 1; w[pSwell] = 1.6f; w[pSource] = 3.0f; w[pPause] = 400;
        Dsp d; d.prepare (SR); d.setParams (w);
        const int lat = d.getLatencySamples();
        const int N = (int) (SR * 16.0);
        std::vector<float> in ((size_t) N, 0.0f); phrase (in, 3.0, 1.1, 140.0); phrase (in, 9.0, 1.6, 110.0);
        std::vector<float> L ((size_t) N), R ((size_t) N); double out[8]; double worst = 0; bool bad = false;
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < N; ++i)
        {
            const auto a = std::chrono::steady_clock::now();
            d.process (in[(size_t) i], in[(size_t) i], out);
            worst = std::max (worst, std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - a).count());
            if (! std::isfinite (out[0]) || std::abs (out[0]) > 1.0) bad = true;
            L[(size_t) i] = (float) out[0]; R[(size_t) i] = (float) out[1];
        }
        const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 16.0 * 100;
        std::printf ("latency %.2f s, tail %.2f s, CPU %.2f %%, worst single call %.0f us\n", lat / SR, d.effectiveSwellSamples() / SR, cpu, worst);
        const double v1 = 3.0 + lat / SR;                                // where phrase 1 now is (the voice comes out late)
        const double before = rms (L, v1 - 3.5, v1 - 3.0), build = rms (L, v1 - 0.5, v1 - 0.05), under = rms (L, v1 + 0.3, v1 + 0.9), after = rms (L, v1 + 1.1 + 0.2, v1 + 1.1 + 1.2);
        std::printf ("before %.4f, just before the voice %.4f, under the voice %.4f, after %.4f\n", before, build, under, after);
        check (! bad, "no NaN, runaway or clipping past 1.0");
        check (build > 10.0 * std::max (before, 1e-5), "a swell builds before the phrase, nothing before that");
        check (under > 0.02, "the voice and its reverse reverb play on through the whole phrase");
        check (rms (L, v1 - 1.2, v1 - 0.9) < build, "it grows toward the phrase");
        const double v2 = 9.0 + lat / SR;
        check (rms (L, v2 - 0.5, v2 - 0.05) > 10.0 * std::max (before, 1e-5), "the second phrase gets its own");
        check (worst < 1500.0, "no single call takes over 1.5 ms");
        check (cpu < 8.0, "CPU under 8% of a core");
        // Swell Only removes the voice
        w[pSolo] = 1; Dsp e; e.prepare (SR); e.setParams (w); double solo = 0, normal = 0;
        for (int i = 0; i < N; ++i) { e.process (in[(size_t) i], in[(size_t) i], out); if (i > (int) ((3.0 + 0.3) * SR) + lat && i < (int) ((3.0 + 0.9) * SR) + lat) solo += out[0] * out[0]; }
        for (int i = (int) ((3.0 + 0.3) * SR) + lat; i < (int) ((3.0 + 0.9) * SR) + lat; ++i) normal += (double) L[(size_t) i] * L[(size_t) i];
        check (solo < normal * 0.6, "Swell Only: the voice is gone, the swell stays");
    }
    // 3. every preset and every look-ahead, in Live: clean
    {
        const int N = (int) (SR * 16.0); std::vector<float> in ((size_t) N, 0.0f); phrase (in, 2.0, 1.4, 140.0); phrase (in, 8.0, 4.5, 110.0);
        bool pbad = false; double out[8];
        for (const auto& pr : presets())
        {
            float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def;
            for (const auto& c : pr.values) w[c.first] = c.second;
            w[pMode] = mLive; Dsp f; f.prepare (SR); f.setParams (w);
            for (int i = 0; i < N; ++i) { f.process (in[(size_t) i], in[(size_t) i], out); if (! std::isfinite (out[0]) || std::abs (out[0]) > 1.0 || std::abs (out[1]) > 1.0) pbad = true; }
        }
        check (! pbad, "every preset renders clean in Live");
        for (int lk = 0; lk < 4; ++lk)
        {
            float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def; w[pMode] = mLive; w[pLook] = (float) lk; w[pSwell] = 6.0f; w[pSource] = 6.0f; w[pPause] = 3000;
            Dsp f; f.prepare (SR); f.setParams (w); bool b = false;
            for (int i = 0; i < N; ++i) { f.process (in[(size_t) i], in[(size_t) i], out); if (! std::isfinite (out[0]) || std::abs (out[0]) > 1.0) b = true; }
            std::printf ("look %d: tail shortened to %.2f s\n", lk, f.effectiveSwellSamples() / SR); if (b) pbad = true;
        }
        check (! pbad, "every look-ahead holds the tail it was asked for, or shortens it, cleanly");
    }
    // 4. Render mode: arm, record, audition
    {
        float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def;
        Dsp r; r.prepare (SR); r.setParams (w); double out[8];
        check (r.getLatencySamples() == 0, "Render mode adds no latency to the track");
        r.command (cmdArm);
        std::vector<float> in ((size_t) (SR * 6.0), 0.0f); phrase (in, 0.4, 1.2, 140.0);
        int recorded = 0;
        for (int i = 0; i < (int) in.size(); ++i) { r.process (in[(size_t) i], in[(size_t) i], out); Dsp::View vw; r.fillView (vw); recorded = std::max (recorded, vw.captures); }
        check (recorded == 1 && r.memMeta()[0] > SR * 0.5, "ARM INPUT records the played phrase");
        r.command (cmdPlay);
        std::vector<float> a; for (int i = 0; i < (int) (SR * 9.0); ++i) { r.process (0.0, 0.0, out); a.push_back ((float) out[0]); }
        int firstSwell = -1, lastLoud = -1; double mx = 0;
        for (int i = 0; i < (int) a.size(); ++i) { const double e = std::abs (a[(size_t) i]); mx = std::max (mx, e); if (firstSwell < 0 && e > 0.003) firstSwell = i; if (e > 0.01) lastLoud = i; }
        std::printf ("audition: swell starts %.2f s, last sound at %.2f s, peak %.2f\n", firstSwell / SR, lastLoud / SR, mx);
        check (firstSwell >= 0 && firstSwell < (int) (2.0 * SR), "the audition starts at once (the swell rises from silence over the tail)");
        check (lastLoud > (int) ((2.0 + 1.2) * SR) && mx <= 1.0, "it plays the whole thing, through the sound, without clipping");
    }
    // 5. AUDITION plays the whole of what you drag out, with the voice on top; without a render it still plays all it can hold
    {
        auto ok = [&] (double secs, bool withTake, double wantHeard, const char* what)
        {
            float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def;
            auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (w); d->memorySwapped();
            const int n = (int) (secs * SR); sk::Rng r; for (int i = 0; i < n; ++i) d->memAudio()[(size_t) i] = 0.2f * (float) r.bip();
            d->memMeta()[0] = (float) n; d->memMeta()[1] = 0.2f; d->memMeta()[2] = 1.0f;
            auto t = std::make_shared<Take>();
            if (withTake)
            {
                renderWet (d->memAudio().data(), n, SR, w, t->L, t->R, t->start); t->len = n; t->rate = SR; t->mark = Take::markOf (d->memAudio().data(), n);
                d->offerTake (t);
            }
            d->command (cmdPlay);
            double o[8], worst = 0.0; int last = -1; bool bad = false; const int N = (int) ((secs + 10.0) * SR);
            for (int i = 0; i < N; ++i)
            {
                d->process (0.0, 0.0, o);
                if (! std::isfinite (o[0]) || std::abs (o[0]) > 1.0) bad = true;
                if (std::abs (o[0]) > 0.02) last = i;
                if (withTake && i < (int) t->L.size())
                {
                    const int k = i - t->start; const double v = k >= 0 && k < n ? d->memAudio()[(size_t) k] : 0.0, y = v + t->L[(size_t) i];
                    if (std::abs (y) < 0.8) worst = std::max (worst, std::abs (y - o[0]));
                }
            }
            Dsp::View vw; d->fillView (vw);
            std::printf ("audition of %.0f s (%s): heard to %.2f s, off the file by %.1e\n", secs, withTake ? "render" : "engine", last / SR, worst);
            check (! bad && last >= (int) (wantHeard * SR) && worst < 1.0e-5 && ! vw.playing, what);
        };
        const double tail = kParams[pSwell].def;
        ok (2.0, true, tail + 1.9, "audition: 2 s, the whole render");
        ok (8.0, true, tail + 7.9, "audition: 8 s, the whole render");
        ok (55.0, true, tail + 54.9, "audition: 55 s, the whole render");
        ok (4.0, false, tail + 3.9, "audition without a render: 4 s, not cut");
        ok (20.0, false, 9.0, "audition without a render: a very long sound plays what the engine holds");
        // a take made from another sound is not played, and a knob turned while it plays does no harm
        float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def;
        auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (w); d->memorySwapped();
        const int n = (int) SR; for (int i = 0; i < n; ++i) d->memAudio()[(size_t) i] = 0.2f * (float) std::sin (i * 0.05);
        d->memMeta()[0] = (float) n; d->memMeta()[1] = 0.2f; d->memMeta()[2] = 1.0f;
        auto t = std::make_shared<Take>(); t->L.assign ((size_t) n, 0.77f); t->R = t->L; t->len = n; t->rate = SR; t->mark = 1; d->offerTake (t);
        d->command (cmdPlay); double o[8]; bool wrong = false, fin = true; int last = 0;
        for (int i = 0; i < (int) (SR * 9.0); ++i) { if (i % 4800 == 0) { w[pVoice] = -(float) (i / 48000); d->setParams (w); } d->process (0, 0, o); wrong |= std::abs (o[0] - 0.77) < 1.0e-4 && i < 1000; fin = fin && std::isfinite (o[0]); if (std::abs (o[0]) > 0.02) last = i; }
        check (! wrong && fin && last > (int) ((tail + 0.8) * SR), "another sound's render is not played; turning a knob does not break the audition");
        t.reset(); d->offerTake (nullptr);
    }
    // 6. the preset list without Tension (2.9.0), and where a number from the 25 before it stands now
    {
        bool none = presets().size() == 16;
        for (const auto& pr : presets()) for (const auto& c : pr.values) none = none && c.first <= pOutput;
        check (none, "16 presets, none of them in Tension or setting a control of it");
        auto is = [] (int old, const char* name) { const int i = presetFromList1 (old); return i >= 0 && std::string (presets()[(size_t) i].name) == name; };
        check (is (0, "Classic Reverse Reverb") && is (12, "Swell Only (Layer)") && is (21, "Gentle Reverse Verb") && is (22, "Sensitive Whisper Swell") && is (24, "Long Phrases, Live"), "an old preset number finds its preset");
        bool gone = presetFromList1 (23) == -1 && presetFromList1 (-1) == -1 && presetFromList1 (99) == -1; for (int i = 13; i <= 20; ++i) gone = gone && presetFromList1 (i) == -1;
        check (gone, "a removed preset's number finds none");
    }
    std::printf (fails ? "FAILED %d\n" : "ALL OK\n", fails);
    return fails ? 1 : 0;
}
