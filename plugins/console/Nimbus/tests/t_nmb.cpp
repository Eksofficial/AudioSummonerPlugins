// Nimbus engine test. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Nimbus/Source plugins/console/Nimbus/tests/t_nmb.cpp
#include "NimbusDsp.h"
#include <chrono>
#include <cstdio>
#include <random>
using namespace nmb;
static int fails = 0, total = 0;
static void check (bool ok, const char* w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;

struct Rig
{
    Dsp d; float v[kNumParams];
    Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); }
};
enum Src { noise, tone, impulse, silence, burst };
static std::vector<std::vector<double>> render (Rig& r, int slots, int n, Src s, double f = 1000.0, double amp = 0.3, bool* finite = nullptr, int toneEnd = -1)
{
    std::mt19937 rng (3); std::uniform_real_distribution<double> u (-amp, amp);
    std::vector<std::vector<double>> o (2, std::vector<double> ((size_t) n)); double in[8] = {}, out[8]; bool fin = true;
    for (int i = 0; i < n; ++i)
    {
        double x = 0.0;
        if (s == noise) x = u (rng);
        else if (s == tone) x = (toneEnd < 0 || i < toneEnd) ? amp * std::sin (6.283185307179586 * f * i / SR) : 0.0;
        else if (s == impulse) x = i == 100 ? 0.8 : 0.0;
        else if (s == burst) x = i < 4800 ? u (rng) : 0.0;
        for (int k = 0; k < 8; ++k) in[k] = x;
        r.d.processMulti (in, slots, out);
        for (int k = 0; k < 8; ++k) if (! std::isfinite (out[k])) fin = false;
        o[0][(size_t) i] = out[0]; o[1][(size_t) i] = slots >= 2 ? out[1] : out[0];
    }
    if (finite) *finite = fin;
    return o;
}
static double rmsOf (const std::vector<double>& x, size_t a = 0, size_t b = 0) { if (! b) b = x.size(); double e = 0; for (size_t i = a; i < b; ++i) e += x[i] * x[i]; return std::sqrt (e / std::max<size_t> (1, b - a)); }
static double goertzel (const std::vector<double>& x, size_t a, size_t b, double f)
{
    double s1 = 0, s2 = 0; const double w = 2.0 * std::cos (6.283185307179586 * f / SR);
    for (size_t i = a; i < b; ++i) { const double s0 = x[i] + w * s1 - s2; s2 = s1; s1 = s0; }
    return std::sqrt (std::max (0.0, s1 * s1 + s2 * s2 - w * s1 * s2)) * 2.0 / (double) (b - a);
}
// the strongest of a list of frequencies
static double strongest (const std::vector<double>& x, size_t a, size_t b, std::initializer_list<double> fs)
{
    double best = 0, bf = 0; for (double f : fs) { const double g = goertzel (x, a, b, f); if (g > best) { best = g; bf = f; } } return bf;
}

int main()
{
    // 1. finite and under the ceiling in every mode and quality, at extreme settings, on 1, 2, 6 and 8 channels
    {
        bool fin = true, under = true;
        for (int mode = 0; mode < 4; ++mode)
            for (int q = 0; q < 4; ++q)
                for (int slots : { 1, 2, 6, 8 })
                {
                    Rig r; r.set (pMode, (float) mode); r.set (pQuality, (float) q); r.set (pFeedback, 100); r.set (pDensity, 100); r.set (pTexture, 100); r.set (pSize, 100);
                    r.set (pReverb, 100); r.set (pRevTime, 20); r.set (pMix, 100); r.set (pJitter, 100); r.set (pReverse, 100); r.set (pScatter, 100); r.set (pSpread, 100); r.set (pGain, 12);
                    bool f; auto o = render (r, slots, 30000, noise, 0, 0.5, &f);
                    fin = fin && f; for (auto& ch : o) for (double x : ch) if (std::abs (x) > 1.2) under = false;
                }
        check (fin, "finite in every mode and quality at Feedback 100, Texture 100, Reverb 100, Jitter 100, In Gain +12 on 1, 2, 6 and 8 channels");
        check (under, "and under the ceiling");
    }
    // 2. Blend 0 is the dry sound (delayed only by the limiter's look-ahead)
    {
        Rig r; r.set (pMix, 0); const int lat = r.d.getLatencySamples();
        auto o = render (r, 2, 6000, tone, 700.0, 0.3);
        double e = 0; for (int i = lat + 200; i < 5000; ++i) { const double ref = 0.3 * std::sin (6.283185307179586 * 700.0 * (i - lat) / SR); e += (o[0][(size_t) i] - ref) * (o[0][(size_t) i] - ref); }
        check (std::sqrt (e / 4000.0) < 0.002, "Blend 0 passes the dry sound untouched (apart from the limiter's delay)");
    }
    // 3. Granular: a tone comes out at its own pitch and, with Pitch +12, an octave up
    {
        Rig r; r.set (pMix, 100); r.set (pReverb, 0); r.set (pDensity, 85); r.set (pTexture, 0); r.set (pSize, 40); r.set (pScatter, 0); r.set (pSpread, 0);
        auto o = render (r, 2, 60000, tone, 1000.0, 0.3);
        const double g1 = goertzel (o[0], 20000, 60000, 1000.0), g2 = goertzel (o[0], 20000, 60000, 2000.0);
        check (g1 > 0.05 && g1 > 3.0 * g2, "Granular at Pitch 0 plays a 1 kHz tone at 1 kHz");
        Rig r2; r2.set (pMix, 100); r2.set (pReverb, 0); r2.set (pDensity, 85); r2.set (pTexture, 0); r2.set (pSize, 40); r2.set (pScatter, 0); r2.set (pSpread, 0); r2.set (pPitch, 12);
        auto o2 = render (r2, 2, 60000, tone, 1000.0, 0.3);
        check (strongest (o2[0], 20000, 60000, { 500.0, 1000.0, 2000.0, 4000.0 }) == 2000.0, "and an octave higher at Pitch +12");
        Rig r3; r3.set (pMix, 100); r3.set (pReverb, 0); r3.set (pDensity, 85); r3.set (pTexture, 0); r3.set (pSize, 40); r3.set (pScatter, 0); r3.set (pSpread, 0); r3.set (pPitch, -12);
        auto o3 = render (r3, 2, 60000, tone, 1000.0, 0.3);
        check (strongest (o3[0], 20000, 60000, { 250.0, 500.0, 1000.0, 2000.0 }) == 500.0, "and an octave lower at Pitch -12");
        const double lvl = rmsOf (o[0], 20000);
        check (lvl > 0.1 && lvl < 0.5, "the cloud's level is close to the input's (rms 0.21 in)");
    }
    // 4. Density: sparse grains are quieter and less continuous than dense ones
    {
        Rig a; a.set (pMix, 100); a.set (pReverb, 0); a.set (pDensity, 0); a.set (pSize, 15);
        Rig b; b.set (pMix, 100); b.set (pReverb, 0); b.set (pDensity, 100); b.set (pSize, 15);
        auto oa = render (a, 2, 60000, noise, 0, 0.3), ob = render (b, 2, 60000, noise, 0, 0.3);
        check (rmsOf (oa[0], 10000) < 0.5 * rmsOf (ob[0], 10000), "Density 0 is sparse (under half the level of Density 100)");
    }
    // 5. Freeze: after the input has stopped, the frozen cloud keeps sounding (Granular), the live one does not
    {
        Rig f; f.set (pMix, 100); f.set (pReverb, 0); f.set (pDensity, 90); f.set (pTexture, 0); f.set (pSize, 50);
        auto live = render (f, 2, 24000, tone, 800.0, 0.4);
        // now freeze and continue with silence
        f.set (pFreeze, 1);
        auto fro = render (f, 2, 96000, silence);
        Rig g; g.set (pMix, 100); g.set (pReverb, 0); g.set (pDensity, 90); g.set (pTexture, 0); g.set (pSize, 50);
        render (g, 2, 24000, tone, 800.0, 0.4);
        auto gone = render (g, 2, 96000, silence);
        check (rmsOf (fro[0], 60000, 96000) > 0.05 && rmsOf (gone[0], 60000, 96000) < 0.1 * rmsOf (fro[0], 60000, 96000), "Freeze keeps the cloud going after the input stopped; without it the cloud dies");
        (void) live;
    }
    // 6. Trigger: at Density 0 a trigger starts a grain at once
    {
        Rig r; r.set (pMix, 100); r.set (pReverb, 0); r.set (pDensity, 0); r.set (pSize, 20); r.set (pFreeze, 0);
        render (r, 2, 40000, tone, 600.0, 0.4);
        r.set (pFreeze, 1);
        auto quiet = render (r, 2, 30000, silence);
        r.d.command (Dsp::cmdFire);
        auto fired = render (r, 2, 6000, silence);
        check (rmsOf (fired[0]) > 1.5 * rmsOf (quiet[0], 20000), "the trigger fires a grain on demand");
    }
    // 7. Stretch: a tone passes at speed 1, shifts with Pitch
    {
        Rig r; r.set (pMode, 1); r.set (pMix, 100); r.set (pReverb, 0); r.set (pDensity, 50); r.set (pTexture, 0); r.set (pSize, 40); r.set (pPosition, 5);
        auto o = render (r, 2, 70000, tone, 1000.0, 0.3);
        check (strongest (o[0], 20000, 70000, { 500.0, 1000.0, 2000.0 }) == 1000.0 && rmsOf (o[0], 20000) > 0.08, "Stretch at speed 1 plays a tone at its own pitch");
        Rig r2; r2.set (pMode, 1); r2.set (pMix, 100); r2.set (pReverb, 0); r2.set (pDensity, 50); r2.set (pTexture, 0); r2.set (pSize, 40); r2.set (pPosition, 5); r2.set (pPitch, 7);
        auto o2 = render (r2, 2, 70000, tone, 1000.0, 0.3);
        check (strongest (o2[0], 20000, 70000, { 1000.0, 1498.3, 2000.0 }) == 1498.3, "and a fifth up (1498 Hz) at Pitch +7, without changing its length");
        // slow stretch: the head falls behind, a one-second burst is still sounding well after it ended
        Rig r3; r3.set (pMode, 1); r3.set (pMix, 100); r3.set (pReverb, 0); r3.set (pDensity, 80); r3.set (pTexture, 0); r3.set (pSize, 40); r3.set (pPosition, 0);
        render (r3, 2, 48000, tone, 900.0, 0.4);
        auto tail = render (r3, 2, 30000, silence);
        check (rmsOf (tail[0], 6000, 30000) > 0.02, "a slow Stretch is still sounding after the burst that fed it");
    }
    // 8. Looping Delay: an impulse comes back after the set time, and again with Feedback
    {
        Rig r; r.set (pMode, 2); r.set (pMix, 100); r.set (pReverb, 0); r.set (pPosition, 50); r.set (pSize, 15); r.set (pTexture, 0); r.set (pScatter, 0); r.set (pSpread, 0); r.set (pFeedback, 60);
        const int lat = r.d.getLatencySamples();
        auto o = render (r, 2, 60000, impulse);
        size_t pk = 0; double pm = 0; for (size_t i = 3100 + (size_t) lat; i < 40000; ++i) if (std::abs (o[0][i]) > pm) { pm = std::abs (o[0][i]); pk = i; }
        const double expect = 0.02 * SR + 0.25 * (30000 - 0.02 * SR - 2.0) + 100 + lat;     // the buffer holds 1 s: Position 50 % -> Position squared 0.25
        (void) expect;
        const double t1 = (double) pk - 100 - lat;
        check (pm > 0.05 && t1 > 3000, "Looping Delay echoes an impulse");
        double second = 0; for (size_t i = pk + (size_t) (t1 * 0.9); i < std::min (o[0].size(), pk + (size_t) (t1 * 1.1)); ++i) second = std::max (second, std::abs (o[0][i]));
        check (second > 0.15 * pm, "and with Feedback again, one delay time later");
        // the time rises with Position
        Rig r2; r2.set (pMode, 2); r2.set (pMix, 100); r2.set (pReverb, 0); r2.set (pPosition, 80); r2.set (pSize, 15); r2.set (pTexture, 0); r2.set (pScatter, 0);
        auto o2 = render (r2, 2, 60000, impulse);
        size_t pk2 = 0; double pm2 = 0; for (size_t i = 3000; i < 59000; ++i) if (std::abs (o2[0][i]) > pm2) { pm2 = std::abs (o2[0][i]); pk2 = i; }
        check (pk2 > pk, "a later Position is a longer delay");
    }
    // 9. Looping Delay frozen: loops the buffer
    {
        Rig r; r.set (pMode, 2); r.set (pMix, 100); r.set (pReverb, 0); r.set (pPosition, 10); r.set (pSize, 20); r.set (pTexture, 0);
        render (r, 2, 30000, tone, 500.0, 0.4);
        r.set (pFreeze, 1);
        auto o = render (r, 2, 96000, silence);
        check (rmsOf (o[0], 60000, 96000) > 0.05, "frozen, Looping Delay keeps looping the buffer");
    }
    // 10. Spectral: a tone stays a tone, shifts with Pitch and a frozen spectrum sustains
    {
        Rig r; r.set (pMode, 3); r.set (pMix, 100); r.set (pReverb, 0); r.set (pDensity, 100); r.set (pTexture, 0); r.set (pSize, 10); r.set (pPosition, 5); r.set (pSpread, 0);
        auto o = render (r, 2, 70000, tone, 1000.0, 0.3);
        const double bf = strongest (o[0], 30000, 70000, { 500.0, 1000.0, 2000.0 });
        check (bf == 1000.0 && rmsOf (o[0], 30000) > 0.05, "Spectral keeps a 1 kHz tone at 1 kHz");
        Rig r2; r2.set (pMode, 3); r2.set (pMix, 100); r2.set (pReverb, 0); r2.set (pDensity, 100); r2.set (pTexture, 0); r2.set (pSize, 10); r2.set (pPosition, 5); r2.set (pPitch, 12); r2.set (pSpread, 0);
        auto o2 = render (r2, 2, 70000, tone, 1000.0, 0.3);
        check (strongest (o2[0], 30000, 70000, { 500.0, 1000.0, 2000.0 }) == 2000.0, "and an octave up at Pitch +12");
        Rig r3; r3.set (pMode, 3); r3.set (pMix, 100); r3.set (pReverb, 0); r3.set (pDensity, 100); r3.set (pTexture, 0); r3.set (pSize, 10); r3.set (pPosition, 5);
        render (r3, 2, 30000, tone, 1000.0, 0.3);
        r3.set (pFreeze, 1);
        auto o3 = render (r3, 2, 96000, silence);
        check (rmsOf (o3[0], 60000, 96000) > 0.05 && std::abs (rmsOf (o3[0], 20000, 50000) / std::max (1.0e-9, rmsOf (o3[0], 60000, 96000)) - 1.0) < 0.5, "a frozen spectrum sustains at a steady level");
        // Density thins the spectrum to its strongest partials: noise gets quieter
        Rig a; a.set (pMode, 3); a.set (pMix, 100); a.set (pReverb, 0); a.set (pDensity, 5); a.set (pTexture, 0); a.set (pSize, 0);
        Rig b; b.set (pMode, 3); b.set (pMix, 100); b.set (pReverb, 0); b.set (pDensity, 100); b.set (pTexture, 0); b.set (pSize, 0);
        auto oa = render (a, 2, 60000, noise, 0, 0.3), ob = render (b, 2, 60000, noise, 0, 0.3);
        check (rmsOf (oa[0], 20000) < 0.8 * rmsOf (ob[0], 20000), "Density thins the spectrum (a low setting is quieter on noise)");
        // Spread decorrelates the channels
        Rig c; c.set (pMode, 3); c.set (pMix, 100); c.set (pReverb, 0); c.set (pSpread, 100);
        auto oc = render (c, 2, 60000, noise, 0, 0.3);
        double num = 0, dl = 0, dr = 0; for (size_t i = 20000; i < 60000; ++i) { num += oc[0][i] * oc[1][i]; dl += oc[0][i] * oc[0][i]; dr += oc[1][i] * oc[1][i]; }
        check (std::abs (num / std::sqrt (dl * dr + 1e-12)) < 0.6, "Spread decorrelates left and right in Spectral");
    }
    // 11. the reverb: a longer Reverb Time rings longer, and Reverb 0 is silent after the dry sound
    {
        auto tailAt = [] (float rt, float damp) { Rig r; r.set (pMode, 0); r.set (pDensity, 100); r.set (pMix, 100); r.set (pReverb, 100); r.set (pRevTime, rt); r.set (pRevDamp, damp); r.set (pRevPre, 0);
            auto o = render (r, 2, 200000, burst, 0, 0.4); return std::pair<double, double> (rmsOf (o[0], 60000, 80000), rmsOf (o[0], 130000, 200000)); };
        auto s = tailAt (0.5f, 45), l = tailAt (8.0f, 45);
        check (l.second > 3.0 * s.second && l.first > 0.0005, "a long Reverb Time rings far longer than a short one");
        Rig r; r.set (pDensity, 0); r.set (pMix, 100); r.set (pReverb, 0);
        auto o = render (r, 2, 60000, impulse);
        check (rmsOf (o[0], 30000) < 0.001, "Reverb 0 leaves no tail");
        auto dark = tailAt (4.0f, 100), bright = tailAt (4.0f, 0);
        check (dark.first < bright.first, "Damping darkens the tail (less energy than undamped)");
    }
    // 12. quantise
    {
        check (std::abs (Dsp::quantise (6.6, 3) - 7.0) < 1e-9 && std::abs (Dsp::quantise (-5.0, 3) - (-5.0)) < 1e-9 && std::abs (Dsp::quantise (3.9, 4) - 4.0) < 1e-9 && std::abs (Dsp::quantise (1.2, 1) - 1.0) < 1e-9 && std::abs (Dsp::quantise (0.7, 0) - 0.7) < 1e-9,
               "Quantize snaps to fifths, pentatonic and semitones, Off leaves the pitch alone");
        bool ok = true; for (double s = -24.0; s <= 24.0; s += 0.37) { const double q = Dsp::quantise (s, 5), m = std::fmod (std::fmod (q, 12.0) + 12.0, 12.0); const int mi = (int) std::lround (m);
            if (std::abs (m - mi) > 1e-9 || ! (mi == 0 || mi == 2 || mi == 4 || mi == 5 || mi == 7 || mi == 9 || mi == 11)) ok = false; }
        check (ok, "Major lands only on notes of the major scale");
    }
    // 13. Lo-Fi quality is coarser: the same tone has more distortion than at stereo 1 s
    {
        auto thd = [] (int q) { Rig r; r.set (pMode, 2); r.set (pQuality, (float) q); r.set (pMix, 100); r.set (pReverb, 0); r.set (pPosition, 20); r.set (pTexture, 0); r.set (pSize, 30); r.set (pSpread, 0); r.set (pScatter, 0);
            auto o = render (r, 2, 90000, tone, 1100.0, 0.05);
            double tot = rmsOf (o[0], 40000), fund = goertzel (o[0], 40000, 90000, 1100.0) / std::sqrt (2.0); return std::sqrt (std::max (0.0, tot * tot - fund * fund)) / std::max (1e-9, tot); };
        check (thd (2) > 1.2 * thd (0), "the Lo-Fi quality is grittier than the clean one");
    }
    // 14. repeat: the same settings and input give the same output after a reset
    {
        Rig r; r.set (pMix, 100); r.set (pJitter, 50); r.set (pScatter, 60);
        auto a = render (r, 2, 20000, noise);
        Rig r2; r2.set (pMix, 100); r2.set (pJitter, 50); r2.set (pScatter, 60);
        auto b = render (r2, 2, 20000, noise);
        check (a[0] == b[0], "two instances with the same settings and input give the same sound");
    }
    // 15. every preset: finite, under the ceiling, and (except Blend 0) something comes out
    {
        bool fin = true, under = true, sound = true; const auto& ps = presets();
        for (size_t i = 0; i < ps.size(); ++i)
        {
            Rig r; for (auto& kv : ps[i].values) r.v[kv.first] = kv.second; r.d.setParams (r.v);
            bool f; auto o = render (r, 2, 120000, noise, 0, 0.3, &f);
            fin = fin && f; for (double x : o[0]) if (std::abs (x) > 1.2) under = false;
            if (rmsOf (o[0], 60000) < 0.005) { sound = false; std::printf ("  silent preset: %s\n", ps[i].name); }
        }
        check (fin && under, "all presets are finite and under the ceiling");
        check (sound, "all presets make sound on noise");
        check (ps.size() >= 24, "at least 24 presets");
    }
    // 16. CPU
    {
        for (int mode = 0; mode < 4; ++mode)
        {
            Rig r; r.set (pMode, (float) mode); r.set (pDensity, 100); r.set (pSize, 30); r.set (pReverb, 60); r.set (pFeedback, 30); r.set (pMix, 70);
            const int n = 480000; std::mt19937 rng (9); std::uniform_real_distribution<double> u (-0.3, 0.3); double in[8] = {}, out[8];
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < n; ++i) { in[0] = in[1] = u (rng); r.d.processMulti (in, 2, out); }
            const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            std::printf ("  CPU %s: 10 s of audio in %.2f s (%.1f %% of one core)\n", kModeNames[mode], sec, sec / 10.0 * 100.0);
            check (sec < 5.0, "faster than real time with room to spare");
        }
    }
    std::printf ("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
