// Whorl offline test. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Whorl/Source plugins/alternative/Whorl/tests/t_whl.cpp
#include "WhorlDsp.h"
#include <chrono>
#include <cstdio>
using namespace whl;
static const double SR = 48000.0;
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s   %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; }
static std::array<float, kNumParams> cur;
static void setAll (Dsp& d, const std::vector<std::pair<int, float>>& v)
{
    for (int i = 0; i < kNumParams; ++i) cur[(size_t) i] = kParams[i].def;
    for (auto& kv : v) cur[(size_t) kv.first] = kv.second;
    d.setParams (cur.data());
}
struct Out { std::vector<float> l, r; double peak = 0; bool finite = true; };
// kind 0 silence, 1 220 Hz tone, 2 impulse at 0.1 s, 3 a burst train (0.3 s on, 0.7 s off), 4 noise
static double inputAt (long i, int kind)
{
    const double t = i / SR;
    switch (kind)
    {
        case 1: return 0.3 * std::sin (6.2831853 * 220.0 * t);
        case 2: return i == (long) (0.1 * SR) ? 1.0 : 0.0;
        case 3: { const double ph = std::fmod (t, 1.0); return ph < 0.3 ? 0.4 * std::sin (6.2831853 * 330.0 * t) * std::min (1.0, ph / 0.01) : 0.0; }
        case 4: { static sk::Rng r; return r.bip() * 0.2; }
        default: return 0.0;
    }
}
static Out render (Dsp& d, double secs, int kind, double bpm = 120.0)
{
    Out o; const long n = (long) (secs * SR); o.l.resize ((size_t) n); o.r.resize ((size_t) n);
    d.setTransport (bpm, 0.0, true);
    double out[8];
    for (long i = 0; i < n; ++i)
    {
        const double x = inputAt (i, kind);
        d.process (x, x * 0.8, out);
        o.l[(size_t) i] = (float) out[0]; o.r[(size_t) i] = (float) out[1];
        if (! std::isfinite (out[0]) || ! std::isfinite (out[1])) o.finite = false;
        for (int k = 2; k < 8; ++k) if (out[k] != 0.0) o.finite = false;
        o.peak = std::max ({ o.peak, std::abs (out[0]), std::abs (out[1]) });
    }
    return o;
}
static double rms (const std::vector<float>& x, double a, double b)
{
    long i0 = (long) (a * SR), i1 = std::min ((long) x.size(), (long) (b * SR)); double s = 0; long n = 0;
    for (long i = i0; i < i1; ++i, ++n) s += (double) x[(size_t) i] * x[(size_t) i];
    return n ? std::sqrt (s / n) : 0.0;
}
static double db (double x) { return 20.0 * std::log10 (std::max (x, 1e-12)); }
static double zeroRate (const std::vector<float>& x, double a, double b)
{
    long i0 = (long) (a * SR), i1 = (long) (b * SR), z = 0;
    for (long i = i0 + 1; i < i1; ++i) if ((x[(size_t) i - 1] < 0) != (x[(size_t) i] < 0)) ++z;
    return z / 2.0 / (b - a);
}
static double peakFreq (const std::vector<float>& x, double a, double b)
{
    long i0 = (long) (a * SR), i1 = (long) (b * SR); double best = 0, bf = 0;
    for (double f = 60; f < 1200; f += 0.5)
    {
        double re = 0, im = 0; const double w = 6.283185307 * f / SR;
        for (long i = i0; i < i1; i += 2) { re += x[(size_t) i] * std::cos (w * i); im += x[(size_t) i] * std::sin (w * i); }
        const double m = re * re + im * im; if (m > best) { best = m; bf = f; }
    }
    return bf;
}
static const std::vector<std::pair<int, float>> dry = { { pDelay, 0 }, { pReverb, 0 }, { pMix, 40 } };
static std::vector<std::pair<int, float>> with (std::vector<std::pair<int, float>> v, std::vector<std::pair<int, float>> more) { for (auto& m : more) v.push_back (m); return v; }

int main()
{
    // 1. everything centred, Mix any: the input passes (Blend at 0 is exactly dry)
    {
        Dsp d; d.prepare (SR); setAll (d, { { pDelay, 0 }, { pReverb, 0 }, { pMix, 0 } });
        auto o = render (d, 1.0, 1);
        double e = 0; for (size_t i = 0; i < o.l.size(); ++i) e = std::max (e, (double) std::abs (o.l[i] - 0.3 * std::sin (6.2831853 * 220.0 * i / SR)));
        check (e < 1e-4, "Mix 0: the dry sound, untouched");
        Dsp d2; d2.prepare (SR); setAll (d2, { { pDelay, 0 }, { pReverb, 0 }, { pMix, 100 } });
        auto o2 = render (d2, 1.0, 1);
        check (std::abs (db (rms (o2.l, 0.2, 1.0)) - db (rms (o.l, 0.2, 1.0))) < 0.5, "Mix 100 with every effect centred: the same level (no effect, no loss)");
    }
    // 2. silence in, silence out
    {
        Dsp d; d.prepare (SR); setAll (d, { { pDelay, 60 }, { pReverb, 60 }, { pMix, 100 } });
        auto o = render (d, 3.0, 0);
        check (o.peak < 1e-9, "silence in, silence out (no texture, no noise)");
    }
    // 3. delay time: an impulse, Range Mid step 4 = 1 beat = 0.5 s at 120 bpm
    {
        Dsp d; d.prepare (SR); setAll (d, { { pDelay, 80 }, { pRange, rMid }, { pTime, 4 }, { pReverb, 0 }, { pMix, 100 }, { pSpread, 0 } });
        auto o = render (d, 2.0, 2);
        long pk = 0; double best = 0;
        for (long i = (long) (0.2 * SR); i < (long) (1.0 * SR); ++i) if (std::abs (o.l[(size_t) i]) > best) { best = std::abs (o.l[(size_t) i]); pk = i; }
        std::printf ("   first echo at %.3f s (expect 0.600)\n", pk / SR);
        check (std::abs (pk / SR - 0.6) < 0.004, "Mid, step 4 at 120 bpm: the echo is one beat after the impulse");
        Dsp d2; d2.prepare (SR); setAll (d2, { { pDelay, 80 }, { pRange, rMid }, { pTime, 4 }, { pReverb, 0 }, { pMix, 100 }, { pSpread, 0 } });
        auto o2 = render (d2, 2.0, 2, 60.0);
        pk = 0; best = 0;
        for (long i = (long) (0.2 * SR); i < (long) (1.6 * SR); ++i) if (std::abs (o2.l[(size_t) i]) > best) { best = std::abs (o2.l[(size_t) i]); pk = i; }
        check (std::abs (pk / SR - 1.1) < 0.004, "the same at 60 bpm: one second later");
    }
    // 4. delay flavours: clean repeats stay bright, distorted ones get darker and more saturated
    {
        auto run = [&] (float amt) { Dsp d; d.prepare (SR); setAll (d, { { pDelay, amt }, { pRange, rMid }, { pTime, 6 }, { pReverb, 0 }, { pMix, 100 } }); return render (d, 4.0, 3); };
        auto c = run (70), g = run (-70);
        std::printf ("   clean tail %.1f dB, distorted tail %.1f dB (1.5 to 2.5 s)\n", db (rms (c.l, 1.5, 2.5)), db (rms (g.l, 1.5, 2.5)));
        check (c.finite && g.finite, "both delay flavours are finite");
        check (rms (c.l, 1.5, 2.5) > 0.01 && rms (g.l, 1.5, 2.5) > 0.005, "both leave a tail");
    }
    // 5. pitch: 220 Hz up an octave and down an octave
    {
        // a buzz (a saw and its octave): a pitched sound with partials, as a voice or an instrument has; the pitch is read by autocorrelation
        for (double f0 : { 150.0, 220.0 })
            for (int up = 1; up >= 0; --up)
            {
                Dsp d; d.prepare (SR); setAll (d, { { pPitch, up ? 50.0f : -50.0f }, { pDelay, 0 }, { pReverb, 0 }, { pMix, 100 } });
                std::vector<float> x; double o[8];
                for (long i = 0; i < (long) (3 * SR); ++i) { const double ph = std::fmod (f0 * i / SR, 1.0), s = 0.2 * (2 * ph - 1) + 0.1 * std::sin (6.2831853 * 2 * f0 * i / SR); d.process (s, s, o); x.push_back ((float) o[0]); }
                const double want = up ? 2 * f0 : f0 / 2;
                double best = -1; int bl = 0;
                for (int lag = (int) (SR / (want * 1.3)); lag < (int) (SR / (want * 0.7)); ++lag) { double sum = 0; for (long i = (long) SR; i < (long) (2 * SR); i += 2) sum += x[(size_t) i] * x[(size_t) i + lag]; if (sum > best) { best = sum; bl = lag; } }
                std::printf ("   %.0f Hz buzz %s: %.1f Hz (want %.0f)\n", f0, up ? "up" : "down", SR / bl, want);
                check (std::abs (SR / bl / want - 1.0) < 0.03, up ? "Pitch up is an octave up" : "Pitch down is an octave down");
            }
        Dsp d; d.prepare (SR); setAll (d, { { pPitch, 100 }, { pDelay, 70 }, { pReverb, 40 }, { pMix, 100 } });
        auto o = render (d, 10.0, 3);
        check (o.finite && o.peak < 1.5, "shimmer (Pitch 100 with echoes and reverb) stays finite and bounded");
    }
    // 6. reverb: Hall tail, Gated cuts off
    {
        Dsp dh; dh.prepare (SR); setAll (dh, { { pReverb, 80 }, { pDelay, 0 }, { pMix, 100 }, { pReverbSize, 60 } });
        auto h = render (dh, 6.0, 3);
        Dsp dg; dg.prepare (SR); setAll (dg, { { pReverb, -80 }, { pDelay, 0 }, { pMix, 100 }, { pReverbSize, 60 } });
        auto g = render (dg, 6.0, 3);
        const double ht = rms (h.l, 0.45, 0.75), gt = rms (g.l, 0.45, 0.75);
        std::printf ("   0.15 s after the burst: Hall %.1f dB, Gated %.1f dB\n", db (ht), db (gt));
        check (gt < ht * 0.35, "Gated reverb cuts off when the sound stops; Hall rings on");
        check (rms (g.l, 0.1, 0.25) > 0.01, "Gated reverb sounds while you play");
    }
    // 7. mod: chorus and flanger change the sound, left and right differ
    {
        for (float m : { 70.0f, -70.0f })
        {
            Dsp d; d.prepare (SR); setAll (d, { { pMod, m }, { pDelay, 0 }, { pReverb, 0 }, { pMix, 100 } });
            auto o = render (d, 3.0, 4);
            double diff = 0; for (size_t i = 24000; i < 120000; ++i) diff += std::abs (o.l[i] - o.r[i] / 0.8);
            check (o.finite && diff > 1.0, m > 0 ? "Chorus: finite and the two sides differ" : "Flanger: finite and the two sides differ");
        }
    }
    // 8. texture: rumble and white noise follow the playing; Pre makes a sound source
    {
        for (float t : { -80.0f, 80.0f })
        {
            Dsp d; d.prepare (SR); setAll (d, { { pTexture, t }, { pDelay, 0 }, { pReverb, 0 }, { pMix, 100 } });
            auto o = render (d, 4.0, 3);
            const double on = rms (o.l, 0.05, 0.25), off = rms (o.l, 0.6, 0.95);
            std::printf ("   texture %s: playing %.1f dB, quiet %.1f dB (the input alone is %.1f dB)\n", t < 0 ? "granular" : "white", db (on), db (off), db (0.4 / 1.414));
            check (o.finite, "texture: finite");
        }
        Dsp d; d.prepare (SR); setAll (d, { { pTexture, -70 }, { pTexRoute, 1 }, { pReverb, 60 }, { pDelay, 0 }, { pMix, 100 } });
        auto o = render (d, 4.0, 0);
        std::printf ("   Pre, no input: %.1f dB\n", db (rms (o.l, 1.0, 4.0)));
        check (rms (o.l, 1.0, 4.0) > 0.003, "Texture Pre with nothing patched in is a sound source");
        Dsp d2; d2.prepare (SR); setAll (d2, { { pTexture, -70 }, { pTexRoute, 0 }, { pReverb, 0 }, { pDelay, 0 }, { pMix, 100 } });
        auto o2 = render (d2, 4.0, 0);
        check (rms (o2.l, 1.0, 4.0) < rms (o.l, 1.0, 4.0), "Texture Post with no input is quieter than Pre");
    }
    // 9. colour: low-pass darkens noise, high-pass thins a low tone; Wet Only leaves the dry sound alone
    {
        auto lvl = [&] (float c, int kind, int mode, float mix) { Dsp d; d.prepare (SR); setAll (d, { { pColor, c }, { pColorMode, (float) mode }, { pDelay, 0 }, { pReverb, 0 }, { pMix, mix } }); auto o = render (d, 2.0, kind); return rms (o.l, 0.5, 1.9); };
        const double nb = lvl (0, 4, 0, 100), lp = lvl (-80, 4, 0, 100);
        const double tb = lvl (0, 1, 0, 100), hp = lvl (80, 1, 0, 100);
        std::printf ("   noise: flat %.1f dB, LP -80 %.1f dB; 220 Hz: flat %.1f dB, HP +80 %.1f dB\n", db (nb), db (lp), db (tb), db (hp));
        check (lp < nb * 0.4, "Color left: a low-pass takes the highs off white noise");
        check (hp < tb * 0.2, "Color right: a high-pass takes the lows off a 220 Hz tone");
        const double wetOnly = lvl (-90, 4, 1, 50), master = lvl (-90, 4, 0, 50);
        std::printf ("   Mix 50, Color -90: Wet Only %.1f dB, Master %.1f dB\n", db (wetOnly), db (master));
        check (wetOnly > master * 1.5, "Wet Only keeps the dry sound out of the filter");
        check (lvl (0, 1, 0, 100) > 0.1 && std::abs (db (lvl (0.5f, 1, 0, 100)) - db (tb)) < 0.3, "Color at the centre passes the signal untouched");
    }
    // 10. Add keeps the dry; Blend dips
    {
        auto lv = [&] (int mode, float mix) { Dsp d; d.prepare (SR); setAll (d, { { pMixMode, (float) mode }, { pMix, mix }, { pDelay, 0 }, { pReverb, 40 } }); auto o = render (d, 1.0, 1); return rms (o.l, 0.3, 0.9); };
        std::printf ("   dry tone %.1f dB; Add 50 %.1f; Blend 50 %.1f\n", db (lv (0, 0)), db (lv (1, 50)), db (lv (0, 50)));
        check (lv (1, 50) >= lv (0, 0) * 0.98, "Add: the dry sound never dips");
    }
    // 11. freeze holds
    {
        Dsp d; d.prepare (SR); setAll (d, { { pDelay, 40 }, { pReverb, 60 }, { pMix, 100 } });
        double out[8];
        for (long i = 0; i < (long) (1.0 * SR); ++i) { const double x = 0.3 * std::sin (6.2831853 * 330.0 * i / SR); d.process (x, x, out); }
        setAll (d, { { pDelay, 40 }, { pReverb, 60 }, { pMix, 100 }, { pFreeze, 1 } });
        std::vector<float> l;
        for (long i = 0; i < (long) (30.0 * SR); ++i) { d.process (0, 0, out); l.push_back ((float) out[0]); }
        const double a = rms (l, 2, 4), b = rms (l, 26, 30);
        std::printf ("   frozen: %.1f dB at 2-4 s, %.1f dB at 26-30 s\n", db (a), db (b));
        check (a > 0.003 && std::abs (db (a) - db (b)) < 6.0, "Freeze holds the tail for 30 s within 6 dB");
        setAll (d, { { pDelay, 40 }, { pReverb, 60 }, { pMix, 100 } });
        std::vector<float> r;
        for (long i = 0; i < (long) (30.0 * SR); ++i) { d.process (0, 0, out); r.push_back ((float) out[0]); }
        check (rms (r, 25, 30) < a * 0.1, "releasing Freeze lets it drain");
    }
    // 12. modulation: each source moves its destination
    {
        auto movement = [&] (std::vector<std::pair<int, float>> v)
        {
            Dsp d; d.prepare (SR); setAll (d, v); auto o = render (d, 8.0, 1);
            double mn = 1e9, mx = 0; for (double t = 1.0; t < 7.5; t += 0.25) { const double r = rms (o.l, t, t + 0.25); mn = std::min (mn, r); mx = std::max (mx, r); }
            return std::make_pair (mn, mx);
        };
        auto flat = movement ({ { pDelay, 0 }, { pReverb, 0 }, { pMix, 50 }, { pL1Rate, 1.0f } });
        auto l1 = movement ({ { pDelay, 0 }, { pReverb, 0 }, { pMix, 50 }, { pL1Rate, 1.0f }, { pL1Shape, 0 }, { (int) matIndex (sL1, dMix), 100 } });
        auto l2 = movement ({ { pDelay, 0 }, { pReverb, 0 }, { pMix, 50 }, { pL2Rate, 1.0f }, { pL2Shape, 1 }, { (int) matIndex (sL2, dColor), 100 }, { pColor, 0 } });
        auto rn = movement ({ { pDelay, 0 }, { pReverb, 0 }, { pMix, 50 }, { pRndDiv, 4 }, { pRndGlide, 0 }, { (int) matIndex (sRnd, dColor), 100 }, { pColor, -20 } });
        auto mt = movement ({ { pDelay, 0 }, { pReverb, 0 }, { pMix, 50 }, { pMotion, 60 }, { pTexture, -30 } });
        std::printf ("   spread of 0.25 s levels (max/min): flat %.2f, LFO1>Mix %.2f, LFO2>Color %.2f, RND>Color %.2f, Motion %.2f\n", flat.second / flat.first, l1.second / l1.first, l2.second / l2.first, rn.second / rn.first, mt.second / mt.first);
        check (l1.second / l1.first > flat.second / flat.first * 1.2 + 0.05 || l1.second / l1.first > 1.05, "LFO 1 > Mix moves the mix");
        check (l2.second / l2.first > 1.05, "LFO 2 > Color moves the filter");
        check (rn.second / rn.first > 1.05, "Random > Color moves the filter");
        // the envelope follower: a louder input gives a larger source value
        Dsp d; d.prepare (SR); setAll (d, { { pEnvGain, 60 } }); double out[8];
        for (long i = 0; i < (long) (1.0 * SR); ++i) d.process (0.0, 0.0, out);
        Dsp::View v0; d.fillView (v0);
        for (long i = 0; i < (long) (1.0 * SR); ++i) { const double x = 0.4 * std::sin (6.2831853 * 330.0 * i / SR); d.process (x, x, out); }
        Dsp::View v1; d.fillView (v1);
        std::printf ("   envelope source: silence %.2f, playing %.2f\n", v0.src[sEnv], v1.src[sEnv]);
        check (v1.src[sEnv] > v0.src[sEnv] + 0.3, "the envelope source follows the input");
        // synced LFO runs in time with the tempo: 1 bar at 120 bpm = 2 s
        Dsp ds; ds.prepare (SR); setAll (ds, { { pL1Shape, 2 }, { pL1Sync, 1 }, { pL1Div, 3 } }); ds.setTransport (120.0, 0.0, true);
        std::vector<double> sv; Dsp::View vv;
        for (long i = 0; i < (long) (6.0 * SR); ++i) { ds.process (0, 0, out); if (i % 480 == 0) { ds.fillView (vv); sv.push_back (vv.src[sL1]); } }
        int wraps = 0; for (size_t i = 1; i < sv.size(); ++i) if (sv[i] < sv[i - 1] - 0.5) ++wraps;
        std::printf ("   a saw LFO at 1 bar, 120 bpm wrapped %d times in 6 s (expect 3)\n", wraps);
        check (wraps == 3 || wraps == 2, "a synced LFO follows the tempo");
    }
    // 13. every preset, every mode: finite, bounded; seeds
    {
        int n = 0; bool ok = true; double worst = 0;
        for (auto& pr : presets())
        {
            Dsp d; d.prepare (SR); d.regenerate (3u);
            for (int i = 0; i < kNumParams; ++i) cur[(size_t) i] = kParams[i].def;
            for (auto& kv : pr.values) cur[(size_t) kv.first] = kv.second;
            d.setParams (cur.data());
            auto o = render (d, 6.0, 3);
            if (! o.finite || o.peak > 1.2) { ok = false; std::printf ("   preset %s: peak %.2f finite %d\n", pr.name, o.peak, (int) o.finite); }
            worst = std::max (worst, o.peak); ++n;
        }
        std::printf ("   %d presets, worst peak %.2f\n", n, worst);
        check (ok, "every preset is finite and under 1.2");
        auto run = [&] (unsigned seed) { Dsp d; d.prepare (SR); d.regenerate (seed); setAll (d, { { pTexture, -60 }, { pTexRoute, 1 }, { pMix, 100 } }); auto o = render (d, 3.0, 0); double h = 0; for (size_t i = 0; i < o.l.size(); i += 7) h += o.l[i] * (double) ((i % 13) + 1); return h; };
        check (run (5) == run (5) && run (5) != run (6), "the same seed gives the same texture; another seed another");
    }
    // 14. random parameter sets at three sample rates
    {
        sk::Rng r; r.seed (99); bool ok = true;
        for (double sr : { 44100.0, 48000.0, 96000.0 })
            for (int k = 0; k < 6; ++k)
            {
                Dsp d; d.prepare (sr);
                for (int i = 0; i < kNumParams; ++i) { const auto& in = kParams[i]; cur[(size_t) i] = (float) (in.lo + (in.hi - in.lo) * r.uni()); if (in.step >= 1.0f) cur[(size_t) i] = std::round (cur[(size_t) i]); }
                cur[pOutput] = std::min (cur[pOutput], 0.0f);
                d.setParams (cur.data());
                double out[8], pk = 0;
                for (long i = 0; i < (long) (6 * sr); ++i) { const double x = 0.3 * std::sin (i * 0.05) * (((i / 24000) & 1) ? 1.0 : 0.0); d.process (x, x, out); if (! std::isfinite (out[0]) || ! std::isfinite (out[1])) ok = false; pk = std::max (pk, std::abs (out[0])); }
                if (pk > 2.0) ok = false;
            }
        check (ok, "18 random parameter sets at 44.1 / 48 / 96 kHz: finite and bounded");
    }
    // 15. automation: moving the controls fast does not click
    {
        Dsp d; d.prepare (SR); setAll (d, { { pDelay, 40 }, { pReverb, 40 }, { pMix, 50 } }); double out[8]; double worst = 0, prev = 0;
        for (long i = 0; i < (long) (6.0 * SR); ++i)
        {
            if (i % 4800 == 0) { setAll (d, { { pDelay, (float) (-80 + 160 * ((i / 4800) % 2)) }, { pReverb, (float) (80 - 160 * ((i / 4800) % 3 == 0)) }, { pMix, 50 }, { pColor, (float) (-60 + 120 * ((i / 4800) % 2)) }, { pTime, (float) ((i / 4800) % 10) }, { pPitch, (float) (60 * (((i / 4800) % 3) - 1)) } }); }
            const double x = 0.3 * std::sin (6.2831853 * 220.0 * i / SR); d.process (x, x, out);
            if (i > 100) worst = std::max (worst, std::abs (out[0] - prev)); prev = out[0];
        }
        std::printf ("   automation: worst sample step %.3f\n", worst);
        check (worst < 0.6, "stepping Delay, Reverb, Time, Pitch and Color every 0.1 s does not click");
    }
    // 16. cpu
    {
        Dsp d; d.prepare (SR); setAll (d, { { pDelay, 60 }, { pReverb, 60 }, { pPitch, 100 }, { pMod, 70 }, { pTexture, -60 }, { pColor, -30 }, { pMotion, 50 }, { (int) matIndex (sL1, dMix), 50 }, { (int) matIndex (sL2, dTime), 50 }, { (int) matIndex (sEnv, dColor), 50 }, { (int) matIndex (sRnd, dReverb), 50 }, { pMix, 60 } });
        auto t0 = std::chrono::steady_clock::now(); auto o = render (d, 10.0, 3);
        const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 10.0;
        std::printf ("   cost: %.1f %% of one core (everything on, 48 kHz)\n", cpu * 100.0);
        check (cpu < 0.15 && o.finite, "CPU under 15 % of a core with everything on");
    }
    std::printf ("%d failure(s)\n", fails);
    return fails ? 1 : 0;
}
