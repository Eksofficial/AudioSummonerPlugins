// Reckoner multiband compressor test (1.10.0). g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Reckoner/Source plugins/console/Reckoner/tests/t_mb.cpp
#include "ReckonerDsp.h"
#include <cstdio>
using namespace rkn;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;

struct Rig
{
    Dsp d; float v[kNumParams];
    Rig (int mode)
    {
        d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
        v[pCompOn] = 1; v[pAuto] = 0; v[pMakeup] = 0; v[pCompMix] = 100; v[pCharacter] = 0; v[pKnee] = 0; v[pOrder] = 0; v[pMbMode] = (float) mode; d.setParams (v);
    }
    void set (int p, float x) { v[p] = x; d.setParams (v); }
    // two sines together (a, b at fa, fb in dB): the output's level at each of the two frequencies (single-bin DFT over the last second)
    void run (double fa, double da, double fb, double db, double& oa, double& ob, int n = 96000)
    {
        double ca = 0, sa = 0, cb = 0, sb = 0, out[8]; const double aa = std::pow (10.0, da / 20.0), ab = std::pow (10.0, db / 20.0); int cnt = 0;
        for (int i = 0; i < n; ++i)
        {
            const double t = (double) i / SR, x = aa * std::sin (6.283185307179586 * fa * t) + ab * std::sin (6.283185307179586 * fb * t);
            d.process (x, x, out);
            if (i >= n / 2)
            {
                ca += out[0] * std::cos (6.283185307179586 * fa * t); sa += out[0] * std::sin (6.283185307179586 * fa * t);
                cb += out[0] * std::cos (6.283185307179586 * fb * t); sb += out[0] * std::sin (6.283185307179586 * fb * t); ++cnt;
            }
        }
        oa = 20.0 * std::log10 (2.0 * std::sqrt (ca * ca + sa * sa) / cnt + 1e-12); ob = 20.0 * std::log10 (2.0 * std::sqrt (cb * cb + sb * sb) / cnt + 1e-12);
    }
};

int main()
{
    for (int mode : { 1, 2 })
    {
        const char* nm = mode == 1 ? "3 bands" : "4 bands";
        // 1. nothing over the thresholds: the bands add back flat
        {
            Rig r (mode); for (int b = 0; b < 4; ++b) r.set (pMbB (b, 0), 0.0f);          // thresholds at 0 dB: nothing is turned down
            bool flat = true; double worst = 0.0;
            for (double f : { 60.0, 150.0, 400.0, 1200.0, 3000.0, 5000.0, 9000.0, 15000.0 })
            {
                double a, b; Rig q (mode); for (int k = 0; k < 4; ++k) q.set (pMbB (k, 0), 0.0f);
                q.run (f, -20, f * 1.37, -80, a, b); worst = std::max (worst, std::abs (a + 20.0)); if (std::abs (a + 20.0) > 0.35) flat = false;
            }
            std::printf ("     %s flat: worst %.2f dB\n", nm, worst); check (flat, (std::string (nm) + " add back flat when nothing is turned down").c_str());
        }
        // 2. a loud low band is turned down, a quiet high band is left alone (a single compressor would pull both)
        {
            Rig r (mode); for (int b = 0; b < 4; ++b) { r.set (pMbB (b, 0), -24.0f); r.set (pMbB (b, 1), 8.0f); r.set (pMbB (b, 2), 2.0f); r.set (pMbB (b, 3), 60.0f); }
            double lo, hi; r.run (80, -6, 7000, -40, lo, hi);
            Rig one (0); one.set (pCompThresh, -24); one.set (pRatio, 8); one.set (pAttack, 2); one.set (pRelease, 60);
            double lo1, hi1; one.run (80, -6, 7000, -40, lo1, hi1);
            std::printf("     %s: 80 Hz at -6 in -> %.1f, 7 kHz at -40 in -> %.1f; one band: %.1f and %.1f\n", nm, lo, hi, lo1, hi1);
            check (lo < -6.0 - 8.0, (std::string (nm) + ": the loud low band is turned down").c_str());
            check (hi > -40.0 - 1.0, (std::string (nm) + ": the quiet high band is left alone").c_str());
            check (hi1 < hi - 3.0, (std::string (nm) + ": a single compressor pulls the highs too (so it was not the same thing)").c_str());
        }
        // 3. gain on one band; solo
        {
            Rig r (mode); for (int b = 0; b < 4; ++b) r.set (pMbB (b, 0), 0.0f);
            r.set (pMbB (mode == 1 ? 2 : 3, 4), 6.0f);
            double a, b; r.run (200, -20, 9000, -20, a, b);
            check (std::abs (a + 20.0) < 0.5 && std::abs (b + 14.0) < 0.6, (std::string (nm) + ": a band's Gain lifts only that band").c_str());
            Rig s (mode); for (int k = 0; k < 4; ++k) s.set (pMbB (k, 0), 0.0f); s.set (pMbSolo, 1.0f);
            double c, e; s.run (100, -20, 9000, -20, c, e);
            check (c > -23.0 && e < -50.0, (std::string (nm) + ": Solo 1 plays only the lowest band").c_str());
        }
    }
    // 4. the view shows what each band takes off; a mono pair and an off compressor are fine; no NaN
    {
        Rig r (2); for (int b = 0; b < 4; ++b) r.set (pMbB (b, 0), -30.0f);
        double out[8], mx = 0; bool nan = false;
        for (int i = 0; i < 96000; ++i) { const double x = 0.5 * std::sin (6.283185307179586 * 90.0 * i / SR); r.d.process (x, x, out); if (std::isnan (out[0]) || std::isnan (out[1])) nan = true; mx = std::max (mx, std::abs (out[0])); }
        Dsp::View vw; r.d.fillView (vw);
        std::printf ("     band 1 takes off %.1f dB, band 4 %.1f dB\n", vw.mbGr[0], vw.mbGr[3]);
        check (! nan && vw.mbBands == 4 && vw.mbGr[0] > 3.0 && vw.mbGr[3] < 0.5, "the view reports a loud low band and a quiet top");
        r.set (pCompOn, 0.0f); for (int i = 0; i < 4800; ++i) { r.d.process (0.3, 0.3, out); if (std::isnan (out[0])) nan = true; }
        check (! nan, "compressor off: no NaN");
    }
    // 5. 1 Band is untouched (the old compressor): same output as a rig whose multiband params are ignored
    {
        Rig a (0), b (0); b.set (pMbX1, 700.0f); b.set (pMbB (0, 0), -50.0f);
        double oa[8], ob[8], diff = 0;
        for (int i = 0; i < 48000; ++i) { const double x = 0.4 * std::sin (6.283185307179586 * 220.0 * i / SR); a.d.process (x, x, oa); b.d.process (x, x, ob); diff = std::max (diff, std::abs (oa[0] - ob[0])); }
        check (diff == 0.0, "1 Band ignores every multiband setting (bit for bit)");
    }
    // 6. Comp Mix below 100 % blends each band with itself, so nothing cancels at the crossovers (it was a -33 dB hole at 50 %)
    for (int mode : { 1, 2 })
        for (float mix : { 50.0f, 25.0f })
        {
            double worst = 0.0;
            for (double f = 40.0; f < 16000.0; f *= 1.12)
            {
                Rig q (mode); q.set (pCompMix, mix); for (int k = 0; k < 4; ++k) q.set (pMbB (k, 0), 0.0f);
                double a, b; q.run (f, -20, f * 1.37, -90, a, b, 24000); worst = std::max (worst, std::abs (a + 20.0));
            }
            std::printf ("     %s, Comp Mix %.0f %%: worst %.2f dB\n", mode == 1 ? "3 bands" : "4 bands", mix, worst);
            check (worst < 0.35, "Comp Mix below 100 % stays flat (no notches at the crossovers)");
        }
    // 7. the pair link: a pair switched Off pushes nobody (and gets no Output or Trim); the link reaches the bands in multiband
    for (int mb : { 0, 2 })
        for (int off : { 0, 1 })
        {
            Multi m; float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
            v[pCompOn] = 1; v[pAuto] = 0; v[pMbMode] = (float) mb; v[pChOn0 + 3] = off ? 0.0f : 1.0f; v[pChTrim0 + 3] = 6.0f;
            m.prepare (SR); m.setParams (v); double ef = 0, es = 0, ei = 0, ej = 0;
            for (int i = 0; i < 96000; ++i)
            {
                double in[8] = {}, out[8] = {}; const double s0 = std::sin (6.283185307179586 * 500.0 * i / SR);
                in[0] = in[1] = 0.02 * s0; in[4] = in[5] = 0.3 * s0; m.processMulti (in, 6, out);
                if (i >= 48000) { ef += out[0] * out[0]; ei += in[0] * in[0]; es += out[4] * out[4]; ej += in[4] * in[4]; }
            }
            const double front = 10.0 * std::log10 (ef / ei), surr = 10.0 * std::log10 (es / ej);
            Multi::View mv; m.fillView (mv); const double ap = mv.pairGr[0];
            std::printf ("     %s, Ls Rs %s: front %.2f dB (applied GR %.1f), surrounds %.2f dB\n", mb ? "4 bands" : "1 band", off ? "Off" : "on ", front, ap, surr);
            if (off) check (std::abs (front) < 0.1 && std::abs (surr) < 0.1 && ap < 0.05, "an Off pair passes untouched and does not push the linked pairs");
            else check (front < -3.0 && std::abs (front + ap) < 1.0 && std::abs (mv.gr - ap) < 0.05, "a linked loud pair turns the quiet one down, and the meters show it");
        }
    std::printf ("%s (%d failed)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
}
