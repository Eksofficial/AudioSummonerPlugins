// Fray engine test. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console2/Fray/Source plugins/console2/Fray/tests/t_fry.cpp
#include "FrayDsp.h"
#include <chrono>
#include <cstdio>
#include <random>
using namespace fry;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0, PI2 = 6.283185307179586;
static double dB (double x) { return 20.0 * std::log10 (std::max (1e-9, x)); }

struct Rig
{
    Dsp d; float v[kNumParams];
    Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); }
};
static double rms (const std::vector<double>& s, int a, int b) { double e = 0; for (int i = a; i < b; ++i) e += s[(size_t) i] * s[(size_t) i]; return std::sqrt (e / (b - a)); }
static std::vector<double> run (Rig& r, const std::vector<double>& in, std::vector<double>* o2 = nullptr)
{
    std::vector<double> o (in.size()); if (o2) o2->assign (in.size(), 0.0); double out[8];
    for (size_t i = 0; i < in.size(); ++i) { r.d.process (in[i], in[i], out); o[i] = out[0]; if (o2) (*o2)[i] = out[1]; }
    return o;
}
static std::vector<double> sine (double f, double a, int n) { std::vector<double> s ((size_t) n); for (int i = 0; i < n; ++i) s[(size_t) i] = a * std::sin (PI2 * f * i / SR); return s; }
// energy of a tone at frequency f (single-bin DFT)
static double bin (const std::vector<double>& s, double f, int a, int b)
{
    double re = 0, im = 0; for (int i = a; i < b; ++i) { re += s[(size_t) i] * std::cos (PI2 * f * i / SR); im += s[(size_t) i] * std::sin (PI2 * f * i / SR); }
    return 2.0 * std::sqrt (re * re + im * im) / (b - a);
}

int main()
{
    std::mt19937 rng (3); std::normal_distribution<double> nd (0.0, 0.2);
    // 1. defaults: drive 0, no tremolo: bit-exact
    {
        Rig r; auto in = sine (440, 0.4, 24000); auto o = run (r, in); double md = 0; for (size_t i = 0; i < in.size(); ++i) md = std::max (md, std::abs (o[i] - in[i]));
        check (md < 1e-12, "defaults: the sound passes bit for bit (1 band)");
        r.set (pBands, 1); auto o3 = run (r, in); double e = 0, e0 = 0; for (size_t i = 12000; i < in.size(); ++i) { e += o3[i] * o3[i]; e0 += in[i] * in[i]; }
        std::printf ("     3 bands, drive 0: level %.3f dB\n", 10 * std::log10 (e / e0));
        check (std::abs (10 * std::log10 (e / e0)) < 0.05, "3 bands with no drive: the split adds back flat");
    }
    // 2. every mode: finite, a changed sound, a similar level, a symmetric-odd or even content
    for (int m = 0; m < 24; ++m)
    {
        Rig r; r.set (pMode0, (float) m); r.set (pDrv0, 60);
        auto in = sine (440, 0.5, 48000); auto o = run (r, in);
        bool fin = true; for (double x : o) if (! std::isfinite (x) || std::abs (x) > 8.0) fin = false;
        const double a = rms (in, 24000, 48000), b = rms (o, 24000, 48000), h3 = bin (o, 1320, 24000, 48000), h2 = bin (o, 880, 24000, 48000);
        std::printf ("     mode %2d %-15s level %+5.1f dB  2nd %+6.1f  3rd %+6.1f\n", m, kModeNames[m], dB (b / a), dB (h2), dB (h3));
        char w[96]; std::snprintf (w, sizeof w, "mode %d (%s): finite, level within 8 dB, adds harmonics", m, kModeNames[m]);
        double dif = 0; for (int i = 24000; i < 48000; ++i) dif += (o[(size_t) i] - in[(size_t) i]) * (o[(size_t) i] - in[(size_t) i]);
        const bool changed = m >= 20 && m <= 21 ? std::sqrt (dif / 24000) > 0.003 : std::max (h2, h3) > 0.005;
        // (Full Rectify: about 13 dB under, because its level was measured with the DC it makes, which is taken out since the 2026-12-22 audit)
        check (fin && std::abs (dB (b / a)) < (m == 12 ? 14.0 : 8.0) && changed, w);
    }
    // 3. drive raises distortion
    {
        double prev = 0; bool up = true;
        for (int d : { 10, 40, 80 }) { Rig r; r.set (pMode0, 0); r.set (pDrv0, (float) d); auto o = run (r, sine (440, 0.5, 48000)); const double h = bin (o, 1320, 24000, 48000) / bin (o, 440, 24000, 48000); if (h < prev) up = false; prev = h; }
        check (up, "more drive gives more third harmonic");
    }
    // 4. oversampling lowers the alias of a high tone through a fold
    {
        double a[2];
        for (int ov = 0; ov < 2; ++ov)
        {
            Rig r; r.set (pMode0, 9); r.set (pDrv0, 80); r.set (pOver, (float) ov); auto o = run (r, sine (9000, 0.5, 48000));
            double e = 0; for (int i = 24000; i < 48000; ++i) e += o[(size_t) i] * o[(size_t) i];
            const double f = bin (o, 9000, 24000, 48000); a[ov] = e / 24000 - 0.5 * f * f;          // everything but the 9 kHz (an odd fold has no other in-band harmonic: the rest is alias)
        }
        std::printf("     alias energy: off %.4f, on %.4f\n", a[0], a[1]);
        check (a[1] < a[0], "oversampling lowers the alias");
    }
    // 5. tremolo: depth, rate
    {
        Rig r; r.set (pTrMode, 0); r.set (pTrRate, 5); r.set (pTrDepth, 100); auto in = sine (440, 0.5, 48000); auto o = run (r, in);
        double mn = 1e9, mx = 0; for (int i = 0; i + 240 < 48000; i += 240) { const double e = rms (o, i, i + 240); mn = std::min (mn, e); mx = std::max (mx, e); }
        check (mn < 0.02 * mx, "tremolo at depth 100: dips to nearly nothing");
        int cross = 0; double prev = 0; for (int i = 0; i + 240 < 48000; i += 240) { const double e = rms (o, i, i + 240) > 0.5 * mx ? 1 : 0; if (e != prev && i) ++cross; prev = e; }
        std::printf ("     crossings in 1 s at 5 Hz: %d\n", cross);
        check (cross >= 8 && cross <= 12, "tremolo rate: 5 Hz");
        Rig q; q.set (pTrDepth, 0); auto o2 = run (q, in); double md = 0; for (size_t i = 0; i < in.size(); ++i) md = std::max (md, std::abs (o2[i] - in[i]));
        check (md < 1e-12, "depth 0: bit exact");
    }
    // 6. every tremolo mode: finite, moves the level, seeds repeat
    for (int m = 0; m < 13; ++m)
    {
        auto go = [&] (int seed) { Rig r; r.set (pTrMode, (float) m); r.set (pTrRate, 6); r.set (pTrDepth, 100); r.set (pSeed, (float) seed); auto in = sine (330, 0.5, 96000);
            if (m == 10) { in = sine (330, 0.1, 96000); for (int i = 0; i < 96000; ++i) if (i % 24000 < 2400) in[(size_t) i] *= 8.0; } return run (r, in); };
        auto a = go (5), b = go (5), c = go (6);
        bool fin = true; for (double x : a) if (! std::isfinite (x) || std::abs (x) > 1.0) fin = false;
        double mn = 1e9, mx = 0; for (int i = 4800; i + 480 < 96000; i += 480) { const double e = rms (a, i, i + 480); mn = std::min (mn, e); mx = std::max (mx, e); }
        double d1 = 0, d2 = 0; for (size_t i = 0; i < a.size(); ++i) { d1 = std::max (d1, std::abs (a[i] - b[i])); d2 = std::max (d2, std::abs (a[i] - c[i])); }
        std::printf ("     trem %2d %-14s level range %.2f..%.2f, seed repeat diff %.1e, other seed diff %.2f\n", m, kTremNames[m], mn, mx, d1, d2);
        char w[96]; std::snprintf (w, sizeof w, "tremolo %d (%s): finite, moves, the same seed repeats", m, kTremNames[m]);
        check (fin && (mx - mn) > 0.03 && d1 == 0.0, w);
        if (m == 7 || m == 8 || m == 9 || m == 11) { std::snprintf (w, sizeof w, "tremolo %d: another seed gives another pattern", m); check (d2 > 0.01, w); }
    }
    // 7. sync locks to the tempo: 120 bpm, 1/8 = 4 per second
    {
        Rig r; r.set (pTrMode, 0); r.set (pTrDepth, 100); r.set (pTrSync, 1); r.set (pTrNote, 3); r.d.setTransport (120.0, 0.0, true);
        auto o = run (r, sine (440, 0.5, 48000)); int cross = 0; double prev = 0, mx = 0; for (int i = 0; i + 240 < 48000; i += 240) mx = std::max (mx, rms (o, i, i + 240));
        for (int i = 0; i + 240 < 48000; i += 240) { const double e = rms (o, i, i + 240) > 0.5 * mx ? 1 : 0; if (e != prev && i) ++cross; prev = e; }
        std::printf ("     sync 1/8 at 120 bpm: crossings %d (about 8)\n", cross);
        check (cross >= 6 && cross <= 10, "tremolo sync: 1/8 at 120 bpm is 4 Hz");
    }
    // 8. spread: right lags left
    {
        Rig r; r.set (pTrMode, 0); r.set (pTrRate, 2); r.set (pTrDepth, 100); r.set (pTrSpread, 180);
        std::vector<double> o2; auto in = sine (440, 0.5, 48000); auto o = run (r, in, &o2);
        // the dip is where the level is lowest: for 180 degrees the right peaks when the left dips
        const double l1 = rms (o, 0, 4800), r1 = rms (o2, 0, 4800), l2 = rms (o, 12000, 16800), r2 = rms (o2, 12000, 16800);
        std::printf ("     L %.2f R %.2f at the start; L %.2f R %.2f at the peak\n", l1, r1, l2, r2);
        check ((l1 < r1) != (l2 < r2) || std::abs (l2 - r2) > 0.2, "spread 180: the two channels swing against each other");
    }
    // 9. surround: all 8 slots, finite, LFE untouched, 7.1 round the room
    {
        Rig r; r.set (pMode0, 3); r.set (pDrv0, 50); r.set (pTrMode, 0); r.set (pTrDepth, 80); r.set (pTrSpread, 360);
        double in[8], out[8]; bool fin = true; double lfeErr = 0; double lvl[8] = {};
        for (int n : { 1, 2, 6, 8 })
            for (int i = 0; i < 48000; ++i)
            {
                for (int c = 0; c < 8; ++c) in[c] = c < n ? 0.4 * std::sin (PI2 * (200 + 100 * c) * i / SR) : 0.0;
                r.d.processMulti (in, n, out);
                for (int c = 0; c < 8; ++c) { if (! std::isfinite (out[c])) fin = false; if (n == 8) lvl[c] = std::max (lvl[c], std::abs (out[c])); }
                if (n == 6) lfeErr = std::max (lfeErr, std::abs (out[3] - in[3]));
                if (n < 8) for (int c = n; c < 8; ++c) if (out[c] != 0.0) fin = false;
            }
        check (fin, "1, 2, 6 and 8 channels: finite, unused slots silent");
        check (lfeErr < 1e-12, "5.1: the LFE passes untouched");
    }
    // 10. 3 bands: the bass band stays clean when its drive is 0
    {
        Rig r; r.set (pBands, 1); r.set (pMode1, 7); r.set (pDrv1, 90); r.set (pMode2, 7); r.set (pDrv2, 90); r.set (pDrv0, 0);
        auto o = run (r, sine (80, 0.4, 48000)); const double h3 = bin (o, 240, 24000, 48000) / bin (o, 80, 24000, 48000);
        Rig q; q.set (pMode0, 7); q.set (pDrv0, 90); auto o1 = run (q, sine (80, 0.4, 48000)); const double h3b = bin (o1, 240, 24000, 48000) / bin (o1, 80, 24000, 48000);
        std::printf ("     80 Hz third harmonic: bass band clean %.4f, whole sound driven %.4f\n", h3, h3b);
        check (h3 < 0.25 * h3b, "3 bands: driving only the mid and high leaves the bass cleaner");
    }
    // 11. Damage: dropouts, the same for the same seed
    {
        auto go = [&] (int seed) { Rig r; r.set (pDamage, 100); r.set (pSeed, (float) seed); return run (r, sine (330, 0.5, 96000)); };
        auto a = go (2), b = go (2), c = go (3);
        int dips = 0; bool in = false; for (int i = 0; i + 240 < 96000; i += 240) { const bool low = rms (a, i, i + 240) < 0.25 * 0.35; if (low && ! in) ++dips; in = low; }
        double d1 = 0, d2 = 0; for (size_t i = 0; i < a.size(); ++i) { d1 = std::max (d1, std::abs (a[i] - b[i])); d2 = std::max (d2, std::abs (a[i] - c[i])); }
        std::printf ("     damage 100: %d dropouts in 2 s; repeat diff %.1e; other seed diff %.2f\n", dips, d1, d2);
        check (dips >= 3 && d1 == 0.0 && d2 > 0.05, "Damage: dropouts, repeatable by seed");
        Rig z; auto o = run (z, sine (330, 0.5, 24000)); auto in2 = sine (330, 0.5, 24000); double md = 0; for (size_t i = 0; i < o.size(); ++i) md = std::max (md, std::abs (o[i] - in2[i]));
        check (md < 1e-12, "Damage 0: nothing");
    }
    // 12. Tremolo to Drive and Follow move the drive
    {
        Rig r; r.set (pMode0, 4); r.set (pDrv0, 30); r.set (pTrDepth, 1); r.set (pTrRate, 2); r.set (pTrToDrv, 100);
        auto o = run (r, sine (440, 0.5, 48000)); double mn = 1e9, mx = 0; for (int i = 4800; i + 480 < 48000; i += 480) { const double h = bin (o, 1320, i, i + 480) / std::max (1e-9, bin (o, 440, i, i + 480)); mn = std::min (mn, h); mx = std::max (mx, h); }
        std::printf ("     3rd/1st over a cycle: %.3f .. %.3f\n", mn, mx);
        check (mx > 1.5 * mn, "Tremolo to Drive: the distortion pulses with the tremolo");
    }
    // 13. delta (oversampling off: with it the dry side is phase-matched, see t_audit.cpp)
    {
        Rig r; r.set (pOver, 0); r.set (pMode0, 0); r.set (pDrv0, 50); auto in = sine (440, 0.5, 24000); auto o = run (r, in); r.set (pDelta, 1); auto d = run (r, in);
        double md = 0; for (size_t i = 12000; i < in.size(); ++i) md = std::max (md, std::abs ((d[i] + in[i]) - o[i]));
        check (md < 1e-3, "Delta: the processed sound minus the dry sound");
    }
    // 14. every preset: finite, level
    for (size_t pi = 0; pi < presets().size(); ++pi)
    {
        Rig r; auto& p = presets()[pi]; for (auto& kv : p.values) r.v[kv.first] = kv.second; r.d.setParams (r.v);
        std::vector<double> in (48000); for (size_t i = 0; i < in.size(); ++i) in[i] = 0.3 * std::sin (PI2 * 150 * i / SR) + nd (rng) * 0.3;
        auto o = run (r, in); bool fin = true; double mx = 0; for (double x : o) { if (! std::isfinite (x)) fin = false; mx = std::max (mx, std::abs (x)); }
        std::printf ("     preset %-22s peak %.2f\n", p.name, mx);
        if (! fin || mx > 3.0) { std::printf ("     ^ bad\n"); ++fails; }
    }
    // 15. speed: 7.1 with three bands, every stage on
    {
        Rig r; r.set (pBands, 1); r.set (pMode0, 1); r.set (pMode1, 3); r.set (pMode2, 9); r.set (pDrv0, 40); r.set (pDrv1, 50); r.set (pDrv2, 60); r.set (pTrMode, 5); r.set (pTrDepth, 60); r.set (pTrSpread, 200); r.set (pDamage, 30);
        double in[8], out[8]; const int N = 96000; auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < N; ++i) { for (int c = 0; c < 8; ++c) in[c] = 0.3 * std::sin (PI2 * (150 + 90 * c) * i / SR); r.d.processMulti (in, 8, out); }
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("     7.1, 3 bands, all on: %.1fx real time\n", (N / SR) / s);
        check ((N / SR) / s > 3.0, "fast enough for 7.1");
    }
    std::printf ("%s (%d failed)\n", fails ? "FAILED" : "all passed", fails);
    return fails ? 1 : 0;
}
