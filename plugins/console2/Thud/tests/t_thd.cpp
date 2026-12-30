// Thud offline test: detection, the thump (pitch, length, attack), Swell, the shapes, Low-End Lock, Make Room, Phase Align, routing, presets, CPU.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console2/Thud/Source plugins/console2/Thud/tests/t_thd.cpp
#include "ThudDsp.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <random>
using namespace thd;
static int fails = 0, total = 0;
static void check (bool ok, const char* w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig
{
    Dsp d; float v[kNumParams];
    explicit Rig (double sr = SR) { d.prepare (sr); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); }
    void preset (int k) { for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; for (auto& kv : presets()[(size_t) k].values) v[kv.first] = kv.second; d.setParams (v); }
};
using Sig = std::function<double (int)>;
struct Out { std::vector<std::vector<double>> ch; };
static Out render (Rig& r, int slots, int n, Sig sig, std::function<void (int)> each = nullptr)
{
    Out o; o.ch.assign (8, std::vector<double> ((size_t) n)); double in[8], out[8];
    for (int i = 0; i < n; ++i) { if (each) each (i); const double x = sig ? sig (i) : 0.0; for (int k = 0; k < 8; ++k) in[k] = x; r.d.processMulti (in, slots, out); for (int k = 0; k < 8; ++k) o.ch[(size_t) k][(size_t) i] = out[k]; }
    return o;
}
// a hit: a decaying burst of noise and a tone, with an onset at sample at
static Sig hits (std::vector<double> times, double amp = 0.5, double f = 1200.0)
{
    return [=] (int i) { double s = 0.0; for (double t : times) { const double u = (i - t * SR) / SR; if (u >= 0 && u < 0.05) s += amp * std::exp (-u / 0.006) * (std::sin (6.2831853 * f * u) * 0.7 + 0.3 * std::sin (6.2831853 * 3100.0 * u)); } return s; };
}
static double rms (const std::vector<double>& x, size_t a, size_t b) { double e = 0; for (size_t i = a; i < b; ++i) e += x[i] * x[i]; return std::sqrt (e / (double) std::max<size_t> (1, b - a)); }
static double goertzel (const std::vector<double>& x, size_t a, size_t b, double f) { double s1 = 0, s2 = 0; const double w = 2.0 * std::cos (6.283185307179586 * f / SR); for (size_t i = a; i < b; ++i) { const double s0 = x[i] + w * s1 - s2; s2 = s1; s1 = s0; } return std::sqrt (std::max (0.0, s1 * s1 + s2 * s2 - w * s1 * s2)) * 2.0 / (double) (b - a); }
static double zeroFreq (const std::vector<double>& x, size_t a, size_t b) { int z = 0; for (size_t i = a + 1; i < b; ++i) if ((x[i - 1] < 0) != (x[i] < 0)) ++z; return 0.5 * z / ((double) (b - a) / SR); }
static double db (double x) { return 20.0 * std::log10 (x + 1.0e-12); }
static void thumpOnly (Rig& r) { r.set (pListen, 1); r.set (pMix, 100); }

int main()
{
    // 1. detection
    {
        Rig r; r.set (pListen, 1); render (r, 2, (int) (2.0 * SR), hits ({ 0.3, 0.8, 1.3 }));
        Dsp::View v; r.d.fillView (v); check (v.hits == 3, "three hits give three thumps");
        Rig q; q.set (pListen, 1); render (q, 2, (int) (1.0 * SR), hits ({ 0.3, 0.33 })); q.d.fillView (v); check (v.hits == 1, "two hits closer than Retrigger give one thump");
        Rig w; auto ring = [] (int i) { const double t = i / SR; return 0.4 * std::exp (-t / 0.1) * std::sin (6.2831853 * 200.0 * t); };
        render (w, 2, (int) (1.0 * SR), ring); w.d.fillView (v); check (v.hits <= 1, "a ring-out does not double trigger");
        Rig b; std::mt19937 g (3); std::uniform_real_distribution<double> u (-0.1, 0.1); std::vector<double> nz ((size_t) (3 * SR)); for (auto& x : nz) x = u (g);
        render (b, 2, (int) (1.0 * SR), [&] (int i) { return nz[(size_t) i]; }); b.d.fillView (v); const unsigned h0 = v.hits;
        render (b, 2, (int) (2.0 * SR), [&] (int i) { return nz[(size_t) (i + (int) SR)]; }); b.d.fillView (v); check (v.hits == h0, "a steady noise bed gives no thump");
    }
    // 2. the thump: pitch, sweep, length, shape
    {
        Rig r; thumpOnly (r); r.set (pDrop, 0); r.set (pPitch, 55); r.set (pLength, 400); r.set (pShape, 0); r.set (pHuman, 0);
        auto o = render (r, 2, (int) (0.6 * SR), nullptr, [&] (int i) { if (i == 100) r.d.command (Dsp::cmdFireStrong); });
        double best = 0, bf = 0; for (double f = 45; f <= 66; f += 0.1) { const double g = goertzel (o.ch[0], 2400, 14400, f); if (g > best) { best = g; bf = f; } }
        std::printf ("pitch %.2f Hz\n", bf); check (std::abs (bf - 55.0) < 0.55, "the thump is at Pitch (within 1 percent)");
        const double early = rms (o.ch[0], 300, 1300), late = rms (o.ch[0], (size_t) (0.4 * SR) - 480, (size_t) (0.4 * SR));
        std::printf ("decay at Length: %.1f dB\n", db (late / early)); check (db (late / early) < -45.0 && db (late / early) > -75.0, "it falls by about 60 dB at Length");
    }
    {
        Rig r; thumpOnly (r); r.set (pDrop, 12); r.set (pPitch, 55); r.set (pLength, 400); r.set (pHuman, 0);
        auto o = render (r, 2, (int) (0.6 * SR), nullptr, [&] (int i) { if (i == 100) r.d.command (Dsp::cmdFireStrong); });
        const double f0 = zeroFreq (o.ch[0], 300, 1900), f1 = zeroFreq (o.ch[0], (size_t) (0.2 * SR), (size_t) (0.3 * SR));
        std::printf ("sweep %.1f -> %.1f Hz\n", f0, f1); check (f0 > 80.0 && f1 < 62.0 && f1 > 50.0, "Drop +12 starts about an octave up and falls into Pitch");
    }
    {
        Rig r; thumpOnly (r); r.set (pDrop, -12); r.set (pAttack, 300); r.set (pLength, 400); r.set (pPitch, 55); r.set (pHuman, 0);
        auto o = render (r, 2, (int) (1.2 * SR), nullptr, [&] (int i) { if (i == 100) r.d.command (Dsp::cmdFireStrong); });
        const double f0 = zeroFreq (o.ch[0], (size_t) (0.06 * SR), (size_t) (0.16 * SR)), f1 = zeroFreq (o.ch[0], (size_t) (0.5 * SR), (size_t) (0.75 * SR));
        std::printf ("rise %.1f -> %.1f Hz\n", f0, f1); check (f1 > f0 * 1.2, "a negative Drop rises into Pitch");
    }
    // 3. attack
    for (double att : { 100.0, 400.0 })
    {
        Rig r; thumpOnly (r); r.set (pDrop, 0); r.set (pAttack, (float) att); r.set (pLength, 1000); r.set (pPitch, 55); r.set (pHuman, 0); r.set (pAlign, 0);
        auto o = render (r, 2, (int) (1.3 * SR), nullptr, [&] (int i) { if (i == 100) r.d.command (Dsp::cmdFireStrong); });
        const size_t win = (size_t) (0.012 * SR); std::vector<double> env; for (size_t i = 0; i + win < o.ch[0].size(); i += 240) { double m = 0; for (size_t k = i; k < i + win; ++k) m = std::max (m, std::abs (o.ch[0][k])); env.push_back (m); }
        double pk = 0; for (double e : env) pk = std::max (pk, e); size_t i10 = 0, i90 = 0; for (size_t i = 0; i < env.size(); ++i) { if (! i10 && env[i] >= 0.1 * pk) i10 = i; if (! i90 && env[i] >= 0.9 * pk) i90 = i; }
        const double rise = (double) (i90 - i10) * 240.0 / SR * 1000.0, want = 0.59 * att; std::printf ("attack %.0f: rise %.0f ms (want %.0f)\n", att, rise, want);
        check (std::abs (rise - want) < 0.2 * want + 15.0, "the 10 to 90 percent rise follows Attack");
        double mxd = 0; for (size_t i = 1; i < o.ch[0].size(); ++i) mxd = std::max (mxd, std::abs (o.ch[0][i] - o.ch[0][i - 1]));
        check (mxd < pk * 6.2831853 * 80.0 / SR * 1.5, "a soft attack has no click");
    }
    // 4. Swell follows a whoosh
    {
        Rig r; thumpOnly (r); r.set (pMode, 1); r.set (pAttack, 150); r.set (pLength, 200); r.set (pDrop, -12); r.set (pPitch, 55); r.set (pHuman, 0); r.set (pAlign, 0);
        std::vector<double> inSig ((size_t) (2.6 * SR));
        Rig probe; probe.set (pListen, 0); // the whoosh itself, heard through a dry-only copy
        probe.set (pMix, 0); probe.set (pRoom, 0);
        auto o = render (r, 2, (int) (2.6 * SR), nullptr, [&] (int i) { if (i == 100) r.d.command (Dsp::cmdWhoosh); });
        auto dry = render (probe, 2, (int) (2.6 * SR), nullptr, [&] (int i) { if (i == 100) probe.d.command (Dsp::cmdWhoosh); });
        // thump envelope vs the whoosh envelope, per 40 ms
        std::vector<double> a, b; for (int k = 0; k < 50; ++k) { const size_t s0 = (size_t) (0.1 * SR) + (size_t) (k * 0.04 * SR), s1 = s0 + (size_t) (0.04 * SR); a.push_back (rms (o.ch[0], s0, s1)); b.push_back (rms (dry.ch[0], s0, s1)); }
        double ma = 0, mb = 0; for (int k = 0; k < 50; ++k) { ma += a[(size_t) k]; mb += b[(size_t) k]; } ma /= 50; mb /= 50; double sab = 0, saa = 0, sbb = 0;
        for (int k = 0; k < 50; ++k) { sab += (a[(size_t) k] - ma) * (b[(size_t) k] - mb); saa += (a[(size_t) k] - ma) * (a[(size_t) k] - ma); sbb += (b[(size_t) k] - mb) * (b[(size_t) k] - mb); }
        const double corr = sab / std::sqrt (saa * sbb + 1.0e-30); std::printf ("swell vs whoosh correlation %.3f\n", corr);
        check (corr > 0.8, "Swell follows the level of a whoosh");
        const double fA = zeroFreq (o.ch[0], (size_t) (0.5 * SR), (size_t) (0.8 * SR)), fB = zeroFreq (o.ch[0], (size_t) (1.7 * SR), (size_t) (1.95 * SR));
        std::printf ("swell pitch %.1f -> %.1f\n", fA, fB); check (fB > fA * 1.15, "with a negative Drop the swell rises as the whoosh builds");
        Dsp::View v; r.d.fillView (v); check (v.hits == 0, "Swell alone does not fire hit thumps");
    }
    {
        Rig r; thumpOnly (r); r.set (pMode, 2); r.set (pPreroll, 50); r.set (pAlign, 0);
        render (r, 2, (int) (2.8 * SR), hits ({ 2.4 }, 0.6), [&] (int i) { if (i == 100) r.d.command (Dsp::cmdWhoosh); }); Dsp::View v; r.d.fillView (v);
        check (v.hits >= 1, "Swell + Hit adds a hit thump on the whoosh's impact");
        Rig g; thumpOnly (g); g.set (pMode, 1); g.set (pSwell, 100); g.set (pAttack, 20); auto o = render (g, 2, (int) (0.6 * SR), nullptr);
        check (rms (o.ch[0], (size_t) (0.4 * SR), (size_t) (0.6 * SR)) < 1.0e-5, "a game Swell value makes no tone with no input (1.13.0)");
        Rig g2; thumpOnly (g2); g2.set (pMode, 1); g2.set (pSwell, 100); g2.set (pAttack, 20);
        auto o2 = render (g2, 2, (int) (0.6 * SR), [] (int i) { return 0.2 * std::sin (6.2831853 * 300.0 * i / SR); });
        check (rms (o2.ch[0], (size_t) (0.4 * SR), (size_t) (0.6 * SR)) > 0.02, "a game Swell value sets the whoosh level while there is input");
    }
    // 5. latency: the dry sound arrives exactly when reported (Mix 0, Make Room 0)
    {
        Rig r; r.set (pMix, 0); r.set (pRoom, 0); r.set (pCeiling, 0); r.set (pMode, 1); r.set (pPreroll, 50); r.set (pLook, 3);
        auto o = render (r, 2, 20000, [] (int i) { return i == 500 ? 0.3 : 0.0; });
        size_t pk = 0; for (size_t i = 0; i < o.ch[0].size(); ++i) if (std::abs (o.ch[0][i]) > std::abs (o.ch[0][pk])) pk = i;
        std::printf ("impulse at %zu, latency %d\n", pk, r.d.getLatencySamples()); check ((int) pk - 500 == r.d.getLatencySamples(), "the dry sound is delayed by exactly the reported latency");
        check (std::abs (o.ch[0][pk] - 0.3) < 1.0e-9, "Mix 0 and Room 0 leave the dry sound bit for bit");
    }
    // 6. shapes
    {
        auto run1 = [&] (int shape, float pw, float det, float seed, float lock = 4.0f) { Rig r; thumpOnly (r); r.set (pShape, (float) shape); r.set (pPWidth, pw); r.set (pDetune, det); r.set (pSeed, seed); r.set (pLock, lock); r.set (pSawSpread, 100); r.set (pDrop, 0); r.set (pLength, 1000); r.set (pPitch, 55); r.set (pHuman, 0); r.set (pAlign, 0);
            return render (r, 2, (int) (0.8 * SR), nullptr, [&] (int i) { if (i == 100) r.d.command (Dsp::cmdFireStrong); }); };
        auto sq = run1 (3, 50, 25, 1), pw = run1 (3, 25, 25, 1);
        const double f1 = goertzel (sq.ch[0], 2400, 24000, 55.0), f2 = goertzel (sq.ch[0], 2400, 24000, 110.0), g2 = goertzel (pw.ch[0], 2400, 24000, 110.0);
        std::printf ("pulse 50%%: 2nd harmonic %.1f dB; 25%%: %.1f dB\n", db (f2 / f1), db (g2 / goertzel (pw.ch[0], 2400, 24000, 55.0)));
        check (db (f2 / f1) < -30.0, "a 50 percent pulse has no even harmonics");
        check (db (g2 / goertzel (pw.ch[0], 2400, 24000, 55.0)) > -20.0, "a 25 percent pulse has them");
        auto s0 = run1 (4, 50, 0, 1), s1 = run1 (4, 50, 100, 1), s1b = run1 (4, 50, 100, 1), s2 = run1 (4, 50, 100, 7);
        // the voices beat against each other when they are detuned: the height of each cycle wanders (against the fall of the note)
        auto beat = [&] (const Out& o) { std::vector<double> r; for (int k = 8; k < 36; ++k) { const size_t a = (size_t) (k * 0.0182 * SR), b = a + (size_t) (0.0182 * SR); double m = 0; for (size_t i = a; i < b; ++i) m = std::max (m, std::abs (o.ch[0][i])); r.push_back (m / std::exp (-6.907755 * (a / SR))); }
            double mean = 0, sd = 0; for (double x : r) mean += x; mean /= (double) r.size(); for (double x : r) sd += (x - mean) * (x - mean); return std::sqrt (sd / (double) r.size()) / mean; };
        std::printf ("super saw beating (cycle height wander): detune 0 %.3f, detune 100 %.3f\n", beat (s0), beat (s1));
        check (beat (s1) > 2.0 * beat (s0) + 0.02, "Detune makes the super saw voices beat against each other");
        check (s1.ch[0] == s1b.ch[0], "the same Seed gives the same super saw bit for bit");
        check (s1.ch[0] != s2.ch[0], "another Seed gives a different one");
    }
    // 7. Low-End Lock: nothing above 3 x Lock x note, for every shape and every preset without Click and Air
    {
        auto hf = [&] (Rig& r, double cutoff) { thumpOnly (r); r.set (pHuman, 0);
            auto o = render (r, 2, (int) (1.0 * SR), hits ({ 0.2, 0.5 }, 0.5), nullptr);
            sk::Biquad h[2]; h[0].highpass (SR, cutoff, 0.7071); h[1].highpass (SR, cutoff, 0.7071); double eh = 0, et = 0;
            for (double x : o.ch[0]) { const double y = h[1].process (h[0].process (x)); eh += y * y; et += x * x; }
            return et < 1.0e-12 ? -200.0 : 10.0 * std::log10 (eh / et + 1.0e-20); };
        bool ok = true; double worst = -200;
        for (int shp = 0; shp < 5; ++shp) { Rig r; r.set (pShape, (float) shp); r.set (pDetune, 60); const double lv = hf (r, 4.0 * 4.0 * 62.0); std::printf ("  shape %d: %.1f dB\n", shp, lv); worst = std::max (worst, lv); if (lv > -45.0) ok = false; }
        std::printf ("every shape, energy above 4 x Lock: worst %.1f dB\n", worst); check (ok, "no shape has energy above 4 x Lock");
        ok = true; worst = -200; int cnt = 0; double worstP = -200;
        for (size_t k = 0; k < presets().size(); ++k) { Rig r; r.preset ((int) k); if (r.v[pClick] > 0 || r.v[pAir] > 0 || r.v[pMode] == 1) continue; r.set (pSize, 0);   /* the thump alone: Size's layers go higher on purpose */ const double punched = hf (r, 1200.0); Rig q; q.preset ((int) k); q.set (pPunch, 0); q.set (pSize, 0); const double lv = hf (q, 1200.0); ++cnt; worst = std::max (worst, lv); worstP = std::max (worstP, punched);
            // Punch (1.7.0) opens the lock up to 1.6 kHz for the first moment of a hit, on purpose: the tone itself is judged with Punch at 0
            if (lv > -45.0 || punched > -40.0) { ok = false; std::printf ("  preset %zu %s: %.1f dB\n", k, presets()[k].name, lv); } }
        std::printf ("%d presets without Click and Air, above 1.2 kHz: worst %.1f dB with Punch 0, %.1f dB with its own Punch\n", cnt, worst, worstP); check (ok, "no preset without Click and Air has energy above 1.2 kHz (-45 dB; -40 dB with its Punch)");
    }
    // 8. velocity
    {
        auto lv = [&] (int vel, double amp) { Rig r; thumpOnly (r); r.set (pVelocity, (float) vel); r.set (pHuman, 0); r.set (pAlign, 0); auto o = render (r, 2, (int) (0.5 * SR), hits ({ 0.1 }, amp)); return rms (o.ch[0], 3000, (size_t) (0.4 * SR)); };
        check (lv (0, 0.03) / lv (0, 0.5) > lv (2, 0.03) / lv (2, 0.5), "Soft keeps a quiet hit's thump louder than Hard does");
        check (std::abs (db (lv (3, 0.03)) - db (lv (3, 0.5))) < 1.0, "Fixed gives the same thump for every hit");
    }
    // 9. Make Room
    {
        Rig r; r.set (pMix, 100); r.set (pRoom, 12); r.set (pLength, 300); r.set (pPitch, 110); r.set (pDrop, 0); r.set (pLock, 2); r.set (pHuman, 0);   // 1.7.0: Mix 0 has no duck, so the thump sits an octave up, out of the 60 Hz bin
        auto o = render (r, 2, (int) (1.5 * SR), [] (int i) { return 0.1 * std::sin (6.2831853 * 60.0 * i / SR) + hits ({ 0.5 }, 0.8)(i); });
        const size_t lat = (size_t) r.d.getLatencySamples();
        const double before = goertzel (o.ch[0], lat + (size_t) (0.37 * SR), lat + (size_t) (0.47 * SR), 60.0), during = goertzel (o.ch[0], lat + (size_t) (0.53 * SR), lat + (size_t) (0.63 * SR), 60.0), after = goertzel (o.ch[0], lat + (size_t) (1.2 * SR), lat + (size_t) (1.4 * SR), 60.0);
        std::printf ("60 Hz dry: before %.4f during %.4f after %.4f\n", before, during, after);
        check (during < 0.5 * before, "the dry lows go down while a thump plays"); check (std::abs (db (after / before)) < 1.5, "and come back after it");
        Rig z; z.set (pMix, 0); z.set (pRoom, 12); z.set (pHuman, 0);
        auto oz = render (z, 2, (int) (1.0 * SR), [] (int i) { return 0.1 * std::sin (6.2831853 * 60.0 * i / SR) + hits ({ 0.5 }, 0.8)(i); });
        const size_t lz = (size_t) z.d.getLatencySamples();
        check (goertzel (oz.ch[0], lz + (size_t) (0.53 * SR), lz + (size_t) (0.63 * SR), 60.0) > 0.097, "Mix 0: no thump and no duck");
    }
    // 10. Phase Align
    {
        auto neg = [&] (int align) { Rig r; thumpOnly (r); r.set (pAlign, (float) align); r.set (pHuman, 0); r.set (pDrop, 0); r.set (pAttack, 1);
            auto sig = [] (int i) { const double u = (i - 0.3 * SR) / SR; return (u >= 0 && u < 0.03) ? -0.5 * std::sin (6.2831853 * 100.0 * u) * std::exp (-u / 0.01) : 0.0; };
            auto o = render (r, 2, (int) (0.6 * SR), sig); double s = 0; const size_t a = (size_t) (0.3 * SR) + 200, b = a + 400; for (size_t i = a; i < b; ++i) s += o.ch[0][i]; return s; };
        check (neg (1) < 0.0 && neg (0) > 0.0, "Phase Align turns the thump over to match a hit that starts downward");
    }
    // 11. routing
    {
        auto run6 = [&] (int route) { Rig r; thumpOnly (r); r.set (pRoute, (float) route); r.set (pHuman, 0); return render (r, 6, (int) (0.6 * SR), nullptr, [&] (int i) { if (i == 100) r.d.command (Dsp::cmdFireStrong); }); };
        auto l = run6 (3), f = run6 (0), c = run6 (1);
        check (rms (l.ch[3], 0, 28800) > 0.01 && rms (l.ch[0], 0, 28800) < 1.0e-9 && rms (l.ch[2], 0, 28800) < 1.0e-9, "LFE Only sends the thump to the LFE and nowhere else");
        check (rms (f.ch[0], 0, 28800) > 0.01 && rms (f.ch[4], 0, 28800) < 1.0e-9 && rms (f.ch[3], 0, 28800) > 0.001, "Front keeps it in the front pair, with the LFE Send");
        check (rms (c.ch[2], 0, 28800) > 0.01 && rms (c.ch[0], 0, 28800) < 1.0e-9, "Centre sends it to the centre");
    }
    // 12. every preset renders finite and under its ceiling, and the same twice
    {
        bool fin = true, cap = true, rep = true; double worstPk = 0;
        auto drums = [] (int i) { const double t = i / SR; double s = 0; for (double h : { 0.1, 0.5, 0.9 }) { const double u = t - h; if (u >= 0 && u < 0.2) s += 0.8 * std::exp (-u / 0.03) * std::sin (6.2831853 * 90.0 * u) + 0.4 * std::exp (-u / 0.01) * std::sin (6.2831853 * 2500.0 * u); } return s; };
        for (size_t k = 0; k < presets().size(); ++k)
        {
            Rig a, b; a.preset ((int) k); b.preset ((int) k);
            auto oa = render (a, 2, (int) (1.5 * SR), drums, [&] (int i) { if (a.v[pMode] >= 1 && i == 20000) a.d.command (Dsp::cmdWhoosh); });
            auto ob = render (b, 2, (int) (1.5 * SR), drums, [&] (int i) { if (b.v[pMode] >= 1 && i == 20000) b.d.command (Dsp::cmdWhoosh); });
            const double ceil = std::pow (10.0, a.v[pCeiling] / 20.0) * 1.02 * std::pow (10.0, a.v[pOutput] / 20.0) * 0 + 0;
            (void) ceil; double pk = 0; for (int c = 0; c < 2; ++c) for (double x : oa.ch[(size_t) c]) { if (! std::isfinite (x)) fin = false; pk = std::max (pk, std::abs (x)); }
            worstPk = std::max (worstPk, pk / std::pow (10.0, a.v[pCeiling] / 20.0)); if (pk > std::pow (10.0, a.v[pCeiling] / 20.0) * 1.05) { cap = false; std::printf ("  preset %zu %s peak %.3f\n", k, presets()[k].name, pk); }
            if (oa.ch[0] != ob.ch[0]) rep = false;
        }
        std::printf ("%zu presets, worst peak against its ceiling %.3f\n", presets().size(), worstPk);
        check (presets().size() >= 30 && presets().size() <= 110, "30 to 110 presets"); check (fin, "every preset renders finite"); check (cap, "every preset stays under its ceiling"); check (rep, "every preset repeats bit for bit");
    }
    // 13. CPU: super saw, 8 voices, 96 kHz
    {
        Rig r (96000.0); r.set (pShape, 4); r.set (pLength, 1000); r.set (pRetrig, 10); r.set (pSens, 100);
        const int n = 96000 * 4; double in[2] = { 0, 0 }, out[8]; std::mt19937 g (1); std::uniform_real_distribution<double> u (-0.8, 0.8);
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < n; ++i) { in[0] = in[1] = (i % 9000) < 400 ? u (g) : 0.0; r.d.processMulti (in, 2, out); }
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); std::printf ("4 s of 96 kHz in %.2f s (%.1f percent of a core)\n", sec, 100.0 * sec / 4.0);
        check (sec / 4.0 < 0.15, "a super saw with many voices at 96 kHz takes under 15 percent of a core");
    }
    // 20. FIRE is a typical hit, FIRE HARD a different sound (lower, deeper, saturated), not only louder; Hard Hits for real hits; WET ONLY
    {
        auto fireOf = [&] (int cmd, float hardAmt, std::function<void (Rig&)> setup = nullptr)
        {
            Rig r; thumpOnly (r); r.set (pHuman, 0); r.set (pHardHit, hardAmt); if (setup) setup (r);
            return render (r, 2, (int) (0.9 * SR), nullptr, [&] (int i) { if (i == 100) r.d.command (cmd); }).ch[0];
        };
        auto typical = fireOf (Dsp::cmdFire, 0.0f), hard = fireOf (Dsp::cmdFireHard, 0.0f), strong = fireOf (Dsp::cmdFireStrong, 0.0f);
        const size_t a0 = 400, a1 = (size_t) (0.45 * SR);
        const double rt = rms (typical, a0, a1), rh = rms (hard, a0, a1), rs = rms (strong, a0, a1);
        std::printf ("     thump rms: FIRE %.3f, FIRE STRONG %.3f, FIRE HARD %.3f\n", rt, rs, rh);
        check (rh > rt * 1.2 && rs > rt, "FIRE HARD is louder than FIRE");
        // the shape of the sound, not its level: scale each to the same rms and compare the waveforms
        double d = 0.0, e2 = 0.0; for (size_t i = a0; i < a1; ++i) { const double u = typical[i] / rt - hard[i] / rh; d += u * u; e2 += (typical[i] / rt) * (typical[i] / rt); }
        std::printf ("     waveform difference after matching level: %.2f of the signal\n", std::sqrt (d / e2));
        check (std::sqrt (d / e2) > 0.5, "FIRE and FIRE HARD differ in shape, not just in level");
        // lower at the end of the fall
        const double ft = zeroFreq (typical, (size_t) (0.08 * SR), (size_t) (0.2 * SR)), fh = zeroFreq (hard, (size_t) (0.08 * SR), (size_t) (0.2 * SR));
        std::printf ("     frequency at 80-200 ms: FIRE %.1f Hz, FIRE HARD %.1f Hz\n", ft, fh);
        check (fh < ft * 0.93, "FIRE HARD is lower in pitch once the fall is done");
        // more harmonics: the third harmonic against the fundamental at the end of the fall
        auto h3 = [&] (const std::vector<double>& x, double f) { return goertzel (x, (size_t) (0.08 * SR), (size_t) (0.2 * SR), 3.0 * f) / std::max (1e-9, goertzel (x, (size_t) (0.08 * SR), (size_t) (0.2 * SR), f)); };
        std::printf ("     3rd harmonic / fundamental: FIRE %.3f, FIRE HARD %.3f\n", h3 (typical, ft), h3 (hard, fh));
        check (h3 (hard, fh) > 1.5 * h3 (typical, ft) + 0.01, "FIRE HARD has a saturated edge (more harmonics)");
        // Hard Hits = 0: a full-strength hit is exactly the old one, and Hard Hits > 0 changes a loud hit but not a quiet one
        auto strongHH = fireOf (Dsp::cmdFireStrong, 60.0f), typHH = fireOf (Dsp::cmdFire, 60.0f);
        double dd = 0; for (size_t i = 0; i < typical.size(); ++i) dd = std::max (dd, std::abs (typical[i] - typHH[i]) );
        double ds = 0; for (size_t i = 0; i < strong.size(); ++i) ds = std::max (ds, std::abs (strong[i] - strongHH[i]));
        std::printf ("     Hard Hits 60: change in FIRE %.3f, in FIRE STRONG %.3f\n", dd, ds);
        check (ds > 0.02 && ds > 1.5 * dd, "Hard Hits changes loud hits much more than typical ones");
        // WET ONLY: the dry sound is gone and the thump stays; off, the dry sound is there
        auto wet = [&] (bool on) { Rig r; r.set (pMix, 100); r.set (pWetOnly, on ? 1.0f : 0.0f); r.set (pHuman, 0);
            auto o = render (r, 2, (int) (0.6 * SR), hits ({ 0.1 }, 0.6), [&] (int i) { if (i == 100) r.d.command (Dsp::cmdFireStrong); });
            return std::make_pair (rms (o.ch[0], (size_t) (0.1 * SR), (size_t) (0.2 * SR)), rms (o.ch[0], (size_t) (0.45 * SR), (size_t) (0.55 * SR))); };
        const auto on = wet (true), off = wet (false);
        std::printf ("     WET ONLY on: %.3f / %.3f, off: %.3f / %.3f\n", on.first, on.second, off.first, off.second);
        check (on.first > 0.01 && off.first > on.first * 1.05, "WET ONLY removes the dry sound and keeps the thump");
        // WET ONLY is the same sound as Listen > Thump Only
        Rig la; la.set (pListen, 1); la.set (pHuman, 0); Rig lb; lb.set (pWetOnly, 1); lb.set (pHuman, 0);
        auto oa = render (la, 2, 24000, hits ({ 0.1 }, 0.6)), ob = render (lb, 2, 24000, hits ({ 0.1 }, 0.6));
        double md = 0; for (size_t i = 0; i < oa.ch[0].size(); ++i) md = std::max (md, std::abs (oa.ch[0][i] - ob.ch[0][i]));
        check (md == 0.0, "WET ONLY is the same as Listen > Thump Only");
    }
    // 1.7.0: the level follows the hit, Punch, Gate, Whoosh Floor / Top
    {
        auto thumpFor = [&] (double amp, int vel) { Rig r; thumpOnly (r); r.set (pHuman, 0); r.set (pVelocity, (float) vel); auto o = render (r, 2, (int) (0.5 * SR), hits ({ 0.1 }, amp)); double p = 0; for (auto x : o.ch[0]) p = std::max (p, std::abs (x)); return p; };
        const double q = thumpFor (0.05, 1) / 0.05, l = thumpFor (0.5, 1) / 0.5;
        std::printf ("     Linear: thump / hit peak %.2f (quiet) %.2f (loud)\n", q, l);
        check (std::abs (db (q / l)) < 1.5, "Linear: the thump keeps the same level against quiet and loud hits");
        check (db (l) > -3.0 && db (l) < 3.0, "Level 0 dB: the thump peaks about as high as the hit");
        auto early = [&] (float punch) { Rig r; thumpOnly (r); r.set (pHuman, 0); r.set (pPunch, punch); auto o = render (r, 2, (int) (0.4 * SR), nullptr, [&] (int i) { if (i == 100) r.d.command (Dsp::cmdFire); });
            const size_t a = 100 + (size_t) r.d.getLatencySamples() * 0, b = a + (size_t) (0.012 * SR); return zeroFreq (o.ch[0], a, b); };
        std::printf ("     first 12 ms: Punch 0 %.0f Hz, Punch 100 %.0f Hz\n", early (0), early (100));
        check (early (100) > 1.6 * early (0), "Punch starts the thump much higher");
        Rig g; g.set (pListen, 1); g.set (pGate, -30); render (g, 2, (int) (1.0 * SR), hits ({ 0.3 }, 0.01)); Dsp::View v; g.d.fillView (v); check (v.hits == 0, "Gate -30 dB ignores a -40 dB hit");
        Rig h; h.set (pListen, 1); h.set (pGate, -60); render (h, 2, (int) (1.0 * SR), hits ({ 0.3 }, 0.01)); h.d.fillView (v); check (v.hits == 1, "Gate -60 dB takes it");
        auto sw = [&] (float floorDb, float topDb) { Rig r; thumpOnly (r); r.set (pMode, 1); r.set (pSwFloor, floorDb); r.set (pSwTop, topDb); r.set (pAttack, 20);
            auto o = render (r, 2, (int) (1.0 * SR), [] (int i) { return 0.03 * std::sin (6.2831853 * 900.0 * i / SR); }); Dsp::View w; r.d.fillView (w); return (double) w.swellLvl; };
        std::printf ("     a steady -30 dB tone: swell %.2f (floor -54, top -6), %.2f (floor -40, top -30)\n", sw (-54, -6), sw (-40, -30));
        check (sw (-40, -30) > 1.5 * sw (-54, -6) && sw (-54, -6) > 0.2 && sw (-20, -6) < 0.01, "Whoosh Floor and Top set where the swell starts and where it is full");
    }

    std::printf ("%d checks, %d failed\n", total, fails);
    return fails != 0;
}
