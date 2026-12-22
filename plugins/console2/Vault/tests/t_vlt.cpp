// Vault engine test. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console2/Vault/Source plugins/console2/Vault/tests/t_vlt.cpp
#include "VaultDsp.h"
#include <chrono>
#include <cstdio>
#include <random>
using namespace vlt;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0, PI2 = 6.283185307179586;
static double dB (double x) { return 20.0 * std::log10 (std::max (1e-12, x)); }

struct Rig
{
    Dsp d; float v[kNumParams]; bool playing = false;      // before the first sample a dial is simply where it is set; later it glides
    Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pMix] = 100; v[pEarly] = 0; v[pMod] = 0; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); if (! playing) d.reset(); }
};
// run n samples of input (a lambda) and collect the two outputs
template <class F> static void run (Rig& r, int n, F in, std::vector<double>& L, std::vector<double>* R = nullptr)
{
    r.playing = true; L.assign ((size_t) n, 0.0); if (R) R->assign ((size_t) n, 0.0); double o[8];
    for (int i = 0; i < n; ++i) { const double x = in (i); r.d.process (x, x, o); L[(size_t) i] = o[0]; if (R) (*R)[(size_t) i] = o[1]; }
}
// T60 from a Schroeder integral (the time the energy takes to fall from -5 to -35 dB, times 2)
static double t60 (const std::vector<double>& h)
{
    std::vector<double> e (h.size()); double s = 0; for (size_t i = h.size(); i-- > 0;) { s += h[i] * h[i]; e[i] = s; }
    const double e0 = e[0]; int a = -1, b = -1;
    for (size_t i = 0; i < e.size(); ++i) { const double d = 10 * std::log10 (e[i] / e0 + 1e-30); if (a < 0 && d < -5) a = (int) i; if (b < 0 && d < -35) { b = (int) i; break; } }
    if (a < 0 || b < 0) return 1e9; return 2.0 * (b - a) / SR;
}
static double rms (const std::vector<double>& s, int a, int b) { double e = 0; for (int i = a; i < b; ++i) e += s[(size_t) i] * s[(size_t) i]; return std::sqrt (e / std::max (1, b - a)); }
static double bin (const std::vector<double>& s, double f, int a, int b)
{ double re = 0, im = 0; for (int i = a; i < b; ++i) { re += s[(size_t) i] * std::cos (PI2 * f * i / SR); im += s[(size_t) i] * std::sin (PI2 * f * i / SR); } return 2 * std::sqrt (re * re + im * im) / (b - a); }
static std::vector<double> bandpassed (const std::vector<double>& x, double f0, double f1)
{
    sk::Biquad hp, lp; hp.highpass (SR, f0, 0.7071); lp.lowpass (SR, f1, 0.7071); std::vector<double> y (x.size());
    for (size_t i = 0; i < x.size(); ++i) y[i] = lp.process (hp.process (lp.process (hp.process (x[i])))); return y;
}

int main()
{
    std::mt19937 rng (5); std::normal_distribution<double> nd (0.0, 0.25);
    std::vector<double> L, R;
    // 1. mix 0: the dry sound, bit for bit
    {
        Rig r; r.set (pMix, 0); std::vector<double> in (24000); for (size_t i = 0; i < in.size(); ++i) in[i] = 0.4 * std::sin (PI2 * 330 * i / SR);
        run (r, (int) in.size(), [&] (int i) { return in[(size_t) i]; }, L);
        double md = 0; for (size_t i = 0; i < in.size(); ++i) md = std::max (md, std::abs (L[i] - in[i]));
        check (md < 1e-12, "mix 0: the dry sound passes bit for bit");
    }
    // 2. decay time follows Decay (damping 0, bass 50: all four bands equal)
    for (double dc : { 1.0, 2.5, 5.0 })
    {
        Rig r; r.set (pDamp, 0); r.set (pDecay, (float) dc); r.set (pDiff, 100); r.set (pPre, 0);
        run (r, (int) (SR * (dc * 1.4 + 1.0)), [] (int i) { return i == 0 ? 1.0 : 0.0; }, L);
        const double t = t60 (L); std::printf ("     Decay %.1f s -> measured T60 %.2f s\n", dc, t);
        char w[80]; std::snprintf (w, sizeof w, "Decay %.1f s: the measured T60 is within 25 %%", dc); check (std::abs (t / dc - 1.0) < 0.25, w);
    }
    // 3. damping: the highs die faster than the lows; bass decay lengthens the lows
    {
        auto bandT = [&] (float damp, float bass, double f0, double f1)
        {
            Rig r; r.set (pDamp, damp); r.set (pBass, bass); r.set (pDecay, 3.0f); r.set (pDiff, 100); r.set (pPre, 0);
            run (r, (int) (SR * 6.0), [] (int i) { return i == 0 ? 1.0 : 0.0; }, L); return t60 (bandpassed (L, f0, f1));
        };
        const double lo = bandT (80, 50, 100, 200), hi = bandT (80, 50, 5000, 9000);
        std::printf ("     damping 80: low band T60 %.2f s, high band %.2f s\n", lo, hi);
        check (hi < 0.5 * lo, "Damping: the highs fall much faster than the lows");
        const double b1 = bandT (0, 50, 100, 200), b2 = bandT (0, 100, 100, 200), b3 = bandT (0, 0, 100, 200);
        std::printf ("     bass decay 0/50/100: %.2f / %.2f / %.2f s\n", b3, b1, b2);
        check (b2 > 1.5 * b1 && b3 < 0.6 * b1, "Bass Decay: lengthens and shortens the low band");
    }
    // 4. the wet level on noise is about the input level; stable on every preset, bounded
    {
        Rig r; r.set (pMix, 100); r.set (pEarly, 50); std::vector<double> in (96000); for (auto& x : in) x = nd (rng);
        run (r, (int) in.size(), [&] (int i) { return in[(size_t) i]; }, L);
        const double a = rms (in, 48000, 96000), b = rms (L, 48000, 96000); std::printf ("     wet / dry level on noise: %+.1f dB\n", dB (b / a));
        check (std::abs (dB (b / a)) < 6.0, "wet level within 6 dB of the input on noise");
    }
    for (size_t pi = 0; pi < presets().size(); ++pi)
    {
        Rig r; auto& p = presets()[pi]; for (auto& kv : p.values) r.v[kv.first] = kv.second; r.d.setParams (r.v);
        std::vector<double> in (96000); for (size_t i = 0; i < in.size(); ++i) in[i] = (i % 24000 < 6000 ? 0.4 : 0.0) * nd (rng) * 2.0;
        run (r, (int) in.size(), [&] (int i) { return in[(size_t) i]; }, L, &R);
        bool fin = true; double mx = 0; for (size_t i = 0; i < L.size(); ++i) { if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) fin = false; mx = std::max ({ mx, std::abs (L[i]), std::abs (R[i]) }); }
        std::printf ("     preset %-18s peak %.2f\n", p.name, mx);
        if (! fin || mx > 4.0) { std::printf ("     ^ bad\n"); ++fails; }
    }
    // 5. seeds: the same seed repeats, another is another room
    {
        auto go = [&] (int seed) { Rig r; r.set (pSeed, (float) seed); std::vector<double> h; run (r, 24000, [] (int i) { return i == 0 ? 1.0 : 0.0; }, h); return h; };
        auto a = go (3), b = go (3), c = go (4); double d1 = 0, d2 = 0; for (size_t i = 0; i < a.size(); ++i) { d1 = std::max (d1, std::abs (a[i] - b[i])); d2 = std::max (d2, std::abs (a[i] - c[i])); }
        check (d1 == 0.0 && d2 > 0.01, "Room Seed: the same room repeats, another number is another room");
    }
    // 6. the two channels of the tail are decorrelated from a mono input
    {
        Rig r; r.set (pEarly, 60); run (r, 96000, [&] (int i) { return i < 4800 ? nd (rng) : 0.0; }, L, &R);
        double lr = 0, ll = 0, rr = 0; for (int i = 4800; i < 96000; ++i) { lr += L[(size_t) i] * R[(size_t) i]; ll += L[(size_t) i] * L[(size_t) i]; rr += R[(size_t) i] * R[(size_t) i]; }
        const double c = lr / std::sqrt (ll * rr); std::printf ("     L/R correlation of the tail: %.2f\n", c);
        check (std::abs (c) < 0.3, "the left and right tails are decorrelated");
        Rig w; w.set (pWidth, 0); run (w, 48000, [&] (int i) { return i < 2400 ? nd (rng) : 0.0; }, L, &R);
        double md = 0; for (size_t i = 0; i < L.size(); ++i) md = std::max (md, std::abs (L[i] - R[i]));
        check (md < 1e-9, "Width 0: the tail is mono");
    }
    // 7. freeze holds the tail
    {
        Rig r; std::vector<double> in (SR * 8); for (size_t i = 0; i < in.size(); ++i) in[i] = i < 24000 ? nd (rng) : 0.0;
        r.set (pDecay, 1.0f); r.playing = true;
        std::vector<double> a; double o[8]; a.assign (in.size(), 0.0);
        for (size_t i = 0; i < in.size(); ++i) { if (i == 24000) r.set (pFreeze, 1); r.d.process (in[i], in[i], o); a[i] = o[0]; }
        const double e1 = rms (a, 48000, 72000), e2 = rms (a, 340000, 364000); std::printf ("     frozen tail at 1 s %.4f, at 7 s %.4f (%.1f dB)\n", e1, e2, dB (e2 / e1));
        check (e1 > 0.003 && dB (e2 / e1) > -6.0, "Freeze: the tail holds for seconds");
        Rig q; q.set (pDecay, 1.0f); run (q, (int) in.size(), [&] (int i) { return in[(size_t) i]; }, L);
        check (rms (L, 340000, 364000) < 0.001 * rms (L, 0, 24000), "without Freeze the same tail has died by then");
    }
    // 8. Bloom: the swell is slower; Cut: gated
    {
        auto onset = [&] (float bloom) { Rig r; r.set (pBloom, bloom); r.set (pDecay, 3.0f); r.set (pPre, 0);
            run (r, 96000, [&] (int i) { return i < 48000 ? nd (rng) : 0.0; }, L); return rms (L, 2400, 7200); };
        const double a = onset (0), b = onset (80); std::printf ("     first 100 ms of a burst: bloom 0 %.4f, bloom 80 %.4f\n", a, b);
        check (b < 0.4 * a, "Bloom: the tail swells in slowly");
        auto tail = [&] (float cut) { Rig r; r.set (pGateLen, cut); r.set (pDecay, 3.0f); run (r, 96000, [&] (int i) { return i < 24000 ? nd (rng) : 0.0; }, L); return rms (L, 24000 + 24000, 24000 + 36000); };
        const double c0 = tail (0), c1 = tail (200); std::printf ("     0.5 s after the end: free %.4f, cut at 200 ms %.5f\n", c0, c1);
        check (c1 < 0.05 * c0, "Cut: the tail is gated off");
    }
    // 9. duck, place
    {
        auto lev = [&] (float duck) { Rig r; r.set (pDuck, duck); r.set (pMix, 100); run (r, 48000, [&] (int) { return nd (rng) * 1.5; }, L); return rms (L, 24000, 48000); };
        const double a = lev (0), b = lev (100); check (b < 0.5 * a, "Duck: the reverb is turned down while sound plays");
        Rig n; n.set (pMix, 30); Rig f; f.set (pMix, 30); f.set (pPlace, 100);
        std::vector<double> in (24000); for (auto& x : in) x = nd (rng);
        run (n, 24000, [&] (int i) { return in[(size_t) i]; }, L); const double ln = rms (L, 12000, 24000);
        run (f, 24000, [&] (int i) { return in[(size_t) i]; }, L); const double lf = rms (L, 12000, 24000);
        std::printf ("     place 0 -> 100: %.1f dB\n", dB (lf / ln));
        check (lf < 0.8 * ln, "Place: the far sound is quieter");
    }
    // 10. shimmer: an octave above appears in the tail
    {
        auto oct = [&] (float sh) { Rig r; r.set (pShim, sh); r.set (pDecay, 6.0f); r.set (pMix, 100); r.set (pDamp, 0);
            run (r, SR * 4, [&] (int i) { return i < 48000 ? 0.4 * std::sin (PI2 * 440 * i / SR) : 0.0; }, L);
            auto hi = bandpassed (L, 700.0, 1500.0); return rms (hi, 60000, 120000) / std::max (1e-9, rms (L, 60000, 120000)); };
        const double a = oct (0), b = oct (60); std::printf ("     share of the tail above 700 Hz (the input is 440 Hz): shimmer 0 %.3f, shimmer 60 %.3f\n", a, b);
        check (b > 1.7 * a && b > 0.08, "Shimmer: an octave above appears in the tail");
    }
    // 11. surround
    {
        Rig r; r.set (pEarly, 60); double in[8], o[8]; double e[8] = {}; bool fin = true; double lfeDry = 0;
        for (int n : { 1, 2, 6, 8 })
            for (int i = 0; i < 96000; ++i)
            {
                for (int c = 0; c < 8; ++c) in[c] = c < n ? (i < 2400 ? nd (rng) : 0.0) : 0.0;
                r.d.processMulti (in, n, o);
                for (int c = 0; c < 8; ++c) { if (! std::isfinite (o[c])) fin = false; if (n == 8 && i > 2400) e[c] += o[c] * o[c]; if (c >= n && o[c] != 0.0) fin = false; }
                if (n == 6) lfeDry = std::max (lfeDry, std::abs (o[3] - in[3] * (r.v[pMix] < 50 ? 1 : 1)));
            }
        bool all = true; for (int c = 0; c < 8; ++c) if (c != 3 && e[c] < 1e-6) all = false;
        std::printf ("     7.1 tail energy per slot:"); for (int c = 0; c < 8; ++c) std::printf (" %.4f", e[c]); std::printf ("\n");
        check (fin, "1, 2, 6 and 8 channels: finite, unused slots silent");
        check (all && e[3] < 1e-9, "7.1: every speaker has a tail, the LFE has none");
    }
    // 12. changing the size while playing stays finite and bounded
    {
        Rig r; r.playing = true; double mx = 0; bool fin = true; double o[8];
        for (int i = 0; i < 480000; ++i) { if (i % 4800 == 0) r.set (pSize, (float) (10 + 80 * (0.5 + 0.5 * std::sin (i * 0.0001)))); const double x = nd (rng); r.d.process (x, x, o); if (! std::isfinite (o[0])) fin = false; mx = std::max (mx, std::abs (o[0])); }
        check (fin && mx < 4.0, "Size swept while playing: finite and bounded");
    }
    // 13. speed: 7.1, shimmer, early reflections
    {
        Rig r; r.set (pShim, 40); r.set (pEarly, 50); r.set (pMod, 50); r.set (pMix, 50); double in[8], o[8]; const int N = 96000; auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < N; ++i) { for (int c = 0; c < 8; ++c) in[c] = 0.2 * nd (rng); r.d.processMulti (in, 8, o); }
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); std::printf ("     7.1 with everything on: %.1fx real time\n", (N / SR) / s);
        check ((N / SR) / s > 2.5, "fast enough for 7.1");
    }
    // 15. four shimmer voices at once, each with its own mix; the old Shimmer Pitch choice is the same sound as the matching voice; the ducker's times
    {
        auto tailOf = [&] (std::initializer_list<std::pair<int, float>> set, std::vector<double>& L)
        {
            Rig r; r.set (pShim, 80); r.set (pDecay, 6.0f); r.set (pMix, 100); r.set (pDamp, 0);
            for (auto& kv : set) r.set (kv.first, kv.second);
            run (r, SR * 4, [&] (int i) { return i < 48000 ? 0.4 * std::sin (PI2 * 440 * i / SR) : 0.0; }, L);
        };
        std::vector<double> a, b, c, d, all, leg, v0;
        tailOf ({ { pVoiceUp12, 100 } }, a); tailOf ({ { pVoiceUp12, 0 }, { pVoiceUp7, 100 } }, b); tailOf ({ { pVoiceUp12, 0 }, { pVoiceDn12, 100 } }, c); tailOf ({ { pVoiceUp12, 0 }, { pVoiceDn7, 100 } }, d);
        tailOf ({ { pVoiceUp12, 100 }, { pVoiceUp7, 100 }, { pVoiceDn12, 100 }, { pVoiceDn7, 100 } }, all);
        const double f[4] = { 880.0, 659.26, 220.0, 293.66 };
        std::vector<double>* one[4] = { &a, &b, &c, &d };
        for (int k = 0; k < 4; ++k)
        {
            const double inK = bin (*one[k], f[k], 60000, 120000), other = bin (*one[(k + 1) % 4], f[k], 60000, 120000);
            std::printf ("     voice %d alone: %.4f at its pitch, %.4f in the next voice's tail\n", k, inK, other);
            check (inK > 1.5 * other && inK > 0.0003, "each voice makes its own pitch");
            // over eight rooms: in one room a single pitch can fall in a dip
            double al = 0, on = 0; std::vector<double> q;
            for (int seed = 1; seed <= 8; ++seed)
                for (int every = 0; every < 2; ++every)
                {
                    Rig r; for (auto kv : { std::pair<int, float> { pShim, 80 }, { pDecay, 6 }, { pDamp, 0 }, { pSeed, (float) seed } }) r.set (kv.first, kv.second);
                    for (int j = 0; j < 4; ++j) r.set (pVoiceUp12 + j, every || j == k ? 100.0f : 0.0f);
                    run (r, 120000, [&] (int i) { return i < 48000 ? 0.4 * std::sin (PI2 * 440 * i / SR) : 0.0; }, q); const double b = bin (q, f[k], 60000, 120000); (every ? al : on) += b * b;
                }
            check (al > 0.35 * 0.35 * on, "with all four on, each pitch is still there");
        }
        double pk = 0; for (double x : all) pk = std::max (pk, std::abs (x));
        std::printf("     all four at 100, shimmer 80, decay 6 s: peak %.2f\n", pk);
        check (std::isfinite (pk) && pk < 4.0, "four voices at full do not run away");
        Rig q; q.set (pShim, 80); q.set (pDecay, 30.0f); q.set (pMix, 100); q.set (pDamp, 0);
        for (int p : { pVoiceUp12, pVoiceUp7, pVoiceDn12, pVoiceDn7 }) q.set (p, 100);
        std::vector<double> big; run (q, SR * 20, [&] (int i) { return i < 24000 ? 0.8 * std::sin (PI2 * 330 * i / SR) : 0.0; }, big);
        double pk2 = 0; for (double x : big) pk2 = std::max (pk2, std::abs (x));
        std::printf ("     30 s decay, all voices: peak %.2f, rms 2-5 s %.4f, 17-20 s %.4f\n", pk2, rms (big, 2 * 48000, 5 * 48000), rms (big, 17 * 48000, 20 * 48000));
        check (std::isfinite (pk2) && pk2 < 6.0 && rms (big, 17 * 48000, 20 * 48000) < rms (big, 2 * 48000, 5 * 48000), "30 s decay, all voices at full: stable and decaying");
        // 1.9.0: a voice at 0 is silent: all four at 0 with Shimmer up is the same as Shimmer 0 (the old Shimmer Pitch choice no longer adds a voice)
        tailOf ({ { pVoiceUp12, 0 }, { pShimPitch, 1 } }, leg); tailOf ({ { pVoiceUp12, 0 }, { pShim, 0 } }, v0);
        double md = 0; for (size_t i = 0; i < leg.size(); ++i) md = std::max (md, std::abs (leg[i] - v0[i]));
        check (md < 1.0e-12, "every voice at 0: no shimmer at all, whatever Shimmer Pitch says");
        // the ducker: a longer release keeps the tail down for longer after the sound stops
        auto duckRun = [&] (float rel) { Rig r; r.set (pDuck, 100); r.set (pDuckRel, rel); r.set (pMix, 100); r.set (pDecay, 8.0f);
            std::vector<double> L; run (r, SR * 3, [&] (int i) { return i < 48000 ? 0.5 * std::sin (PI2 * 300 * i / SR) + 0.1 * std::sin (PI2 * 1100 * i / SR) : 0.0; }, L); return rms (L, 50000, 60000) / std::max (1e-9, rms (L, 100000, 110000)); };
        const double fast = duckRun (30.0f), slow = duckRun (1500.0f);
        std::printf ("     tail just after the sound / later, release 30 ms %.2f, 1500 ms %.2f\n", fast, slow);
        check (slow < 0.7 * fast, "Duck Release: a long release holds the tail down after the sound stops");
    }
    // 16. the shimmer guard (1.1.0): the old single voice at Shimmer 100 and a long decay used to grow without end; now it decays
    {
        for (float dec : { 6.0f, 20.0f })
        {
            Rig r; r.set (pShim, 100); r.set (pDecay, dec); r.set (pMix, 100); r.set (pDamp, 0); std::vector<double> L;
            run (r, SR * 40, [&] (int i) { return i < 24000 ? 0.8 * std::sin (PI2 * 330 * i / SR) : 0.0; }, L);
            const double e = rms (L, 35 * 48000, 40 * 48000); std::printf ("     shimmer 100, decay %.0f s: rms at 35-40 s %.2e\n", dec, e);
            check (e < 0.01, "Shimmer 100 with a long decay no longer grows");
        }
    }
    std::printf ("%s (%d failed)\n", fails ? "FAILED" : "all passed", fails);
    return fails ? 1 : 0;
}
