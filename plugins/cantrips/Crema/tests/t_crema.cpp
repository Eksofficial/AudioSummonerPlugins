// Crema offline tests (synthetic signals; no host).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips/Crema/Source plugins/cantrips/Crema/tests/t_crema.cpp
#include "CremaDsp.h"
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

using namespace crm;

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; }

static std::vector<float> fresh()      // a new instance
{
    std::vector<float> v (kNumParams);
    for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
    return v;
}
static std::vector<float> defaults()   // the lines at fixed levels (Follow Level off), as before 2.3.0: what the ratio tests need
{
    auto v = fresh(); v[pFollow] = 0;
    return v;
}
static std::vector<float> preset (int k)
{
    auto v = fresh();
    for (auto& pv : presets()[(size_t) k].values) v[(size_t) pv.first] = pv.second;
    return v;
}
static int named (const char* n) { for (int k = 0; k < (int) presets().size(); ++k) if (std::string (presets()[(size_t) k].name) == n) return k; std::printf ("no preset %s\n", n); ++fails; return 0; }
static double db (double x) { return 20.0 * std::log10 (std::max (1.0e-12, x)); }

// runs a stereo signal through a fresh Multi; returns the output (latency removed)
static void run (const std::vector<float>& v, double sr, const std::vector<double>& L, const std::vector<double>& R,
                 std::vector<double>& oL, std::vector<double>& oR, int block = 512, int numIn = 2)
{
    Multi m; m.prepare (sr); m.setParams (v.data());
    const int lat = m.getLatencySamples(), n = (int) L.size();
    oL.assign ((size_t) n, 0.0); oR.assign ((size_t) n, 0.0);
    double in[8] = {}, out[8];
    for (int i = 0; i < n + lat; ++i)
    {
        if (i % block == 0) m.setParams (v.data());
        in[0] = i < n ? L[(size_t) i] : 0.0; in[1] = i < n ? R[(size_t) i] : 0.0;
        m.processMulti (in, numIn, out);
        if (i >= lat) { oL[(size_t) (i - lat)] = out[0]; oR[(size_t) (i - lat)] = out[1]; }
    }
}
static double rms (const std::vector<double>& x, int from, int to)
{
    double s = 0.0; for (int i = from; i < to; ++i) s += x[(size_t) i] * x[(size_t) i];
    return std::sqrt (s / std::max (1, to - from));
}
static double peak (const std::vector<double>& x, int from, int to)
{
    double p = 0.0; for (int i = from; i < to; ++i) p = std::max (p, std::abs (x[(size_t) i])); return p;
}
static std::vector<double> sine (double f, double amp, double sr, int n)
{
    std::vector<double> x ((size_t) n); for (int i = 0; i < n; ++i) x[(size_t) i] = amp * std::sin (sk::twoPi * f * i / sr); return x;
}

int main()
{
    const double sr = 48000.0;

    // 1. Pull 0 = your sound (the three bands add back flat)
    {
        auto v = defaults(); v[pPull] = 0; v[pInput] = 12;   // Input drives only the squeezed part
        double worst = 0.0;
        for (double f : { 20.0, 40.0, 88.0, 150.0, 400.0, 1000.0, 2500.0, 5000.0, 10000.0, 18000.0 })
        {
            auto x = sine (f, 0.3, sr, 96000); std::vector<double> oL, oR;
            run (v, sr, x, x, oL, oR);
            worst = std::max (worst, std::abs (db (rms (oL, 48000, 96000) / rms (x, 48000, 96000))));
        }
        std::printf ("     Pull 0, Input +12: largest level change 20 Hz to 18 kHz %.4f dB\n", worst);
        check (worst < 0.1, "Pull 0 gives your sound back within 0.1 dB (bands add back flat)");
    }

    // 2. Down: 20:1 above -24 dBFS
    {
        auto v = defaults(); v[pPull] = 100; v[pUp] = 0; v[pDown] = 100; v[pMatch] = 0; v[pTime] = 20;
        auto x = sine (470.0, 0.5, sr, 96000); std::vector<double> oL, oR;   // the middle of the mid band
        run (v, sr, x, x, oL, oR);
        const double got = db (peak (oL, 72000, 96000)), want = -24.0 + 18.0 / 20.0;
        std::printf ("     Down 100, 470 Hz at -6 dBFS: out %.2f dBFS (want %.2f)\n", got, want);
        check (std::abs (got - want) < 0.5, "Down 100 is 20:1 above the line");
    }

    // 3. Up: 4:1 below -40 dBFS, nothing below Floor
    {
        auto v = defaults(); v[pPull] = 100; v[pUp] = 100; v[pDown] = 0; v[pMatch] = 0; v[pTime] = 20;
        auto x = sine (1000.0, sk::dbToLin (-50.0), sr, 96000); std::vector<double> oL, oR;
        run (v, sr, x, x, oL, oR);
        const double lift = db (peak (oL, 72000, 96000)) + 50.0;
        auto y = sine (1000.0, sk::dbToLin (-70.0), sr, 96000);
        run (v, sr, y, y, oL, oR);
        const double lift2 = db (peak (oL, 72000, 96000)) + 70.0;
        std::printf ("     Up 100: -50 dBFS lifted %.2f dB (want 7.5); -70 dBFS (under Floor -60) lifted %.2f dB\n", lift, lift2);
        check (std::abs (lift - 7.5) < 0.5, "Up 100 is 4:1 below the line");
        check (std::abs (lift2) < 0.1, "nothing under Floor is lifted");
    }

    // 4. silence in = silence out, every preset, Linked and Dual, every rate
    {
        bool ok = true;
        for (double r : { 44100.0, 48000.0, 96000.0, 192000.0 })
            for (int k = 0; k < (int) presets().size(); ++k)
                for (int link = 0; link < 2; ++link)
                {
                    auto v = preset (k); v[pLink] = (float) link;
                    std::vector<double> z (20000, 0.0), oL, oR;
                    run (v, r, z, z, oL, oR);
                    if (peak (oL, 0, 20000) != 0.0 || peak (oR, 0, 20000) != 0.0) ok = false;
                }
        check (ok, "silence in = silence out (all presets, Linked and Dual, 44.1 to 192 kHz)");
    }

    // 5. no clicks: a burst through every preset; largest sample step against the clean burst's
    {
        double worst = 0.0; const char* worstName = "";
        for (int k = 0; k < (int) presets().size(); ++k)
        {
            auto v = preset (k);
            std::vector<double> x (96000, 0.0);
            for (int i = 0; i < 96000; ++i)
            {
                const int j = i % 24000;
                const double env = j < 12000 ? std::min (1.0, std::min (j, 12000 - j) / 240.0) : 0.0;
                x[(size_t) i] = 0.25 * env * (std::sin (sk::twoPi * 220.0 * i / sr) + 0.3 * std::sin (sk::twoPi * 3300.0 * i / sr));
            }
            std::vector<double> oL, oR; run (v, sr, x, x, oL, oR);
            double sIn = 0.0, sOut = 0.0, pOut = peak (oL, 0, 96000), pIn = peak (x, 0, 96000);
            for (int i = 1; i < 96000; ++i) { sIn = std::max (sIn, std::abs (x[(size_t) i] - x[(size_t) i - 1])); sOut = std::max (sOut, std::abs (oL[(size_t) i] - oL[(size_t) i - 1])); }
            const double ratio = (sOut / std::max (1.0e-9, pOut)) / (sIn / pIn);   // step per unit of level
            if (ratio > worst) { worst = ratio; worstName = presets()[(size_t) k].name; }
        }
        std::printf ("     largest step per unit of level vs the clean burst: %.2fx (%s)\n", worst, worstName);
        check (worst < 2.0, "no clicks (steps stay near the clean burst's)");
    }

    // 6. attack and release follow Time (mid band, Time 50: 5 ms attack, 126 ms release after the 13 ms hold)
    {
        auto v = defaults(); v[pPull] = 100; v[pUp] = 0; v[pDown] = 100; v[pMatch] = 0; v[pTime] = 50;
        Dsp d; d.prepare (sr); d.setParams (v.data());
        double o[8]; const int n1 = 48000, n2 = 48000, n3 = 48000;
        for (int i = 0; i < n1; ++i) { const double s = 0.01 * std::sin (sk::twoPi * 1000.0 * i / sr); d.process (s, s, o); }
        double settled = 0.0; std::vector<double> g;
        for (int i = 0; i < n2; ++i) { const double s = 0.5 * std::sin (sk::twoPi * 1000.0 * i / sr); d.process (s, s, o); g.push_back (d.bandGainDb (1)); }
        settled = g.back();
        int ta = 0; while (ta < n2 && g[(size_t) ta] > settled * 0.632) ++ta;
        std::vector<double> h;
        for (int i = 0; i < n3; ++i) { const double s = 0.01 * std::sin (sk::twoPi * 1000.0 * i / sr); d.process (s, s, o); h.push_back (d.bandGainDb (1)); }
        int tr = 0; while (tr < n3 && h[(size_t) tr] < settled * 0.368) ++tr;
        const double atkMs = ta * 1000.0 / sr, relMs = tr * 1000.0 / sr - 13.0;
        std::printf ("     attack %.2f ms (want 5.0), release after hold %.1f ms (want 126.5)\n", atkMs, relMs);
        check (std::abs (atkMs - 5.0) < 0.5, "attack within 10% of Time's");
        check (std::abs (relMs - 126.5) < 12.65, "release within 10% of Time's");
    }

    // 7. Linked: both channels move together; Dual: each on its own
    {
        auto v = defaults(); v[pPull] = 100; v[pUp] = 0; v[pDown] = 100; v[pMatch] = 0;
        auto L = sine (1000.0, 0.5, sr, 96000), R = sine (1000.0, 0.02, sr, 96000);
        std::vector<double> oL, oR; run (v, sr, L, R, oL, oR);
        const double gl = db (rms (oL, 72000, 96000) / rms (L, 72000, 96000)), gr = db (rms (oR, 72000, 96000) / rms (R, 72000, 96000));
        v[pLink] = 1; run (v, sr, L, R, oL, oR);
        const double dl = db (rms (oL, 72000, 96000) / rms (L, 72000, 96000)), dr = db (rms (oR, 72000, 96000) / rms (R, 72000, 96000));
        std::printf ("     Linked: L %.2f dB, R %.2f dB; Dual: L %.2f dB, R %.2f dB\n", gl, gr, dl, dr);
        check (std::abs (gl - gr) < 0.05, "Linked: the quiet side is turned down with the loud side");
        check (std::abs (dr) < 0.1 && dl < -10.0, "Dual: each side on its own");
    }

    // 8. Level match keeps the squeezed sound about as loud as your sound
    {
        double worst = 0.0;
        for (int k = 0; k < (int) presets().size(); ++k)
            for (double lvl : { -30.0, -18.0, -10.0 })
            {
                auto v = preset (k); v[pPull] = 100; v[pLoLevel] = v[pMidLevel] = v[pHiLevel] = 0; v[pOutput] = 0; v[pCeiling] = 0; v[pMatch] = 1;
                std::vector<double> x (240000); sk::Rng rng { 7 };
                double b1 = 0.0, b2 = 0.0;
                for (auto& s : x) { const double w = rng.bip(); b1 = 0.99 * b1 + 0.1 * w; b2 = 0.6 * b2 + 0.4 * w; s = (b1 + b2) * sk::dbToLin (lvl) * 0.5; }
                std::vector<double> oL, oR; run (v, sr, x, x, oL, oR);
                const double by = db (rms (oL, 144000, 240000) / rms (x, 144000, 240000));
                if (std::abs (by) > 1.0)      // only where it has reached its 12 dB
                {
                    Dsp d; d.prepare (sr); d.setParams (v.data()); double o[8]; for (double q : x) d.process (q, q, o);
                    std::printf ("     %s at %.0f: %+.2f dB with the match at %.2f dB\n", presets()[(size_t) k].name, lvl, by, d.matchGainDb());
                    if (std::abs (d.matchGainDb()) > 11.9) continue;
                }
                worst = std::max (worst, std::abs (db (rms (oL, 144000, 240000) / rms (x, 144000, 240000))));
            }
        std::printf ("     Level match, Pull 100, every preset, noise at -30/-18/-10: largest difference %.2f dB\n", worst);
        check (worst < 1.0, "Level match within 1 dB");
    }

    // 9. PULL A SHOT
    {
        auto v = defaults(); v[pShot] = 1;
        Dsp d; d.prepare (sr); d.setParams (v.data()); double o[8]; Dsp::View w;
        for (int i = 0; i < (int) (0.15 * sr); ++i) d.process (0.1, 0.1, o);
        d.fillView (w); const double at150 = w.shot;
        v[pShot] = 0; d.setParams (v.data());
        for (int i = 0; i < (int) (0.4 * sr); ++i) d.process (0.1, 0.1, o);
        d.fillView (w);
        std::printf ("     shot: %.2f of the way after 150 ms, %.2f left 400 ms after letting go\n", at150, (double) w.shot);
        check (at150 > 0.9 && w.shot < 0.1, "PULL A SHOT goes to 100% and back");
    }

    // 10. block sizes 1 to 4096 give the same output
    {
        auto v = preset (named ("Thick and Dark")); std::vector<double> x (48000); sk::Rng rng { 3 };
        for (auto& s : x) s = 0.3 * rng.bip();
        std::vector<double> a, aR, b, bR; run (v, sr, x, x, a, aR, 512);
        double worst = 0.0;
        for (int bs : { 1, 7, 64, 333, 4096 }) { run (v, sr, x, x, b, bR, bs); for (int i = 0; i < 48000; ++i) worst = std::max (worst, std::abs (a[(size_t) i] - b[(size_t) i])); }
        check (worst == 0.0, "block sizes 1 to 4096 identical");
    }

    // 11. no denormals in a long tail
    {
        auto v = preset (named ("Crushed to Grit")); auto x = sine (60.0, 0.5, sr, 480000);
        for (int i = 24000; i < 480000; ++i) x[(size_t) i] = 0.0;
        std::vector<double> oL, oR; run (v, sr, x, x, oL, oR);
        int den = 0; for (double s : oL) if (s != 0.0 && std::abs (s) < 2.2250738585072014e-308) ++den;
        bool fin = true; for (double s : oL) if (! std::isfinite (s)) fin = false;
        std::printf ("     tail: %d denormal samples, finite %d\n", den, (int) fin);
        check (den == 0 && fin, "no denormals or NaN in a 10 s tail");
    }

    // 12. surround: 5.1 and 7.1 (LFE only delayed; unused channels silent)
    {
        auto v = preset (named ("Trailer Slab"));
        for (int nIn : { 6, 8 })
        {
            Multi m; m.prepare (sr); m.setParams (v.data()); const int lat = m.getLatencySamples();
            double in[8], out[8]; bool lfeOk = true, fin = true; std::vector<double> lfeIn;
            for (int i = 0; i < 48000; ++i)
            {
                for (int c = 0; c < 8; ++c) in[c] = 0.2 * std::sin (sk::twoPi * (100.0 + 50.0 * c) * i / sr);
                lfeIn.push_back (in[3]);
                m.processMulti (in, nIn, out);
                if (i >= lat && std::abs (out[3] - lfeIn[(size_t) (i - lat)]) > 1.0e-12) lfeOk = false;
                for (int c = 0; c < 8; ++c) if (! std::isfinite (out[c]) || (c >= nIn && out[c] != 0.0)) fin = false;
            }
            std::printf ("     %s: ", nIn == 6 ? "5.1" : "7.1");
            check (lfeOk && fin, "LFE delayed and untouched, every channel finite, unused channels silent");
        }
    }

    // 14. each band's own lines (2.0.0): moving one moves that band alone, by what the ratio says; an Up line over its Down line stops at it
    for (double r : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const double hzs[3] = { 40.0, 500.0, 9000.0 };
        auto level = [&] (std::vector<float> v, int b, double dBin)
        {
            v[pMatch] = 0; v[pPull] = 100; v[pSolo] = (float) (b + 1);   // (alone: a little of the tone passes the crossover into the next band)
            Multi m; m.prepare (r); m.setParams (v.data()); m.reset();
            const double a = std::pow (10.0, dBin / 20.0); double in[2], out[8], pk = 0; const int n = (int) (r * 1.6);
            for (int i = 0; i < n; ++i) { in[0] = in[1] = a * std::sin (sk::twoPi * hzs[b] * i / r); m.processMulti (in, 2, out); if (i > n * 3 / 4) pk = std::max (pk, std::abs (out[0])); }
            return db (pk);
        };
        bool own = true, others = true, press = true, lift = true;
        for (int b = 0; b < 3; ++b)
        {
            auto v = defaults(); v[pUp] = 0; v[pDown] = 100;
            const double ref = level (v, b, -10.0);
            v[(size_t) (pLoDownLine + b)] = -34.0f; const double moved = level (v, b, -10.0);
            if (r == 48000.0) std::printf ("     band %d: Down line -24: %.2f dB, -34: %.2f dB\n", b, ref, moved);
            press = press && std::abs ((ref - moved) - 9.5) < 0.35;                       // 20:1, the line 10 dB lower
            own = own && ref - moved > 6.0;
            for (int o = 0; o < 3; ++o) if (o != b) { auto w = defaults(); w[pUp] = 0; w[pDown] = 100; others = others && std::abs (level (w, o, -10.0) - level (v, o, -10.0)) < 0.2; }
            auto u = defaults(); u[pUp] = 100; u[pDown] = 0;
            const double q = level (u, b, -50.0); u[(size_t) (pLoUpLine + b)] = -32.0f;
            if (r == 48000.0) std::printf ("     band %d: Up line -40: %.2f dB, -32: %.2f dB\n", b, q, level (u, b, -50.0));
            lift = lift && std::abs ((level (u, b, -50.0) - q) - 6.0) < 0.35;             // 4:1, the line 8 dB higher
        }
        std::printf ("     %g Hz: ", r);
        check (own && others && press && lift, "a band's Up and Down lines move that band alone, by the ratio");
        auto x = defaults(); x[pMidUpLine] = -10; x[pMidDownLine] = -45; auto y = x; y[pMidUpLine] = -45;
        check (level (x, 1, -30.0) == level (y, 1, -30.0), "an Up line above the Down line counts as being on it");
    }

    // 15. every preset has its line; the names differ
    {
        bool ok = sizeof (kPresetLines) / sizeof (kPresetLines[0]) == presets().size();
        for (size_t a = 0; a < presets().size(); ++a) for (size_t b = a + 1; b < presets().size(); ++b) if (std::string (presets()[a].name) == presets()[b].name) ok = false;
        check (ok, "a line for every preset, no name twice");
    }

    // 16. Follow Level: a preset does the same to a sound 18 dB quieter; without it, not. Input still pushes. A quiet rear pair stays quiet
    {
        std::vector<double> x (240000); sk::Rng rng { 11 }; double lo = 0.0;
        for (int i = 0; i < 240000; ++i) { const int j = i % 12000; const double w = rng.bip(); lo = 0.98 * lo + 0.2 * w; x[(size_t) i] = (0.5 * std::sin (sk::twoPi * 70.0 * i / sr) * std::exp (-j / 3000.0) + 0.3 * (w + lo) * std::exp (-j / 900.0)) + 0.004 * w; }
        auto gains = [&] (std::vector<float> v, double g) { Dsp d; d.prepare (sr); d.setParams (v.data()); double o[8]; std::vector<double> r; for (int i = 0; i < 240000; ++i) { d.process (x[(size_t) i] * g, x[(size_t) i] * g, o); if (i > 96000 && i % 480 == 0) for (int b = 0; b < 3; ++b) r.push_back (d.bandGainDb (b)); } return r; };
        auto apart = [] (const std::vector<double>& a, const std::vector<double>& b) { double s = 0; for (size_t i = 0; i < a.size(); ++i) s += std::abs (a[i] - b[i]); return s / (double) a.size(); };
        auto v = preset (named ("Flatten the Hits")); auto off = v; off[pFollow] = 0;
        const double on18 = apart (gains (v, 1.0), gains (v, 0.126)), off18 = apart (gains (off, 1.0), gains (off, 0.126));
        auto push = v; push[pInput] = 12; const double inp = apart (gains (v, 0.3), gains (push, 0.3));
        std::printf ("     18 dB quieter moves the bands' gains by %.2f dB with Follow Level, %.2f without; Input +12 by %.2f\n", on18, off18, inp);
        check (on18 < 0.3 && off18 > 3.0 && inp > 3.0, "Follow Level: the same preset at any level, and Input still pushes");

        Multi m; m.prepare (sr); m.setParams (v.data()); double in[8] = {}, out[8]; double rear = 0.0; int nr = 0;
        for (int i = 0; i < 240000; ++i) { const double s = x[(size_t) i]; in[0] = in[1] = s; in[4] = in[5] = s * 0.01; m.processMulti (in, 6, out); if (i > 96000) { rear = std::min (rear, m.engine (2).bandGainDb (1)); ++nr; } }
        std::printf ("     rears 40 dB under the front: pressed by %.2f dB at most\n", -rear);
        check (rear > -0.5, "one memory for all the speakers: quiet rears are not squeezed as if they were loud");
    }

    // 17. reset() forgets everything: the same sound after a loud pass and a reset
    {
        bool same = true;
        for (int k = 0; k < (int) presets().size(); ++k)
        {
            auto v = preset (k); Multi a, b; a.prepare (sr); b.prepare (sr); a.setParams (v.data()); b.setParams (v.data());
            double in[8] = {}, o1[8], o2[8]; sk::Rng r1 { 5 };
            for (int i = 0; i < 24000; ++i) { in[0] = in[1] = 0.8 * r1.bip(); a.processMulti (in, 2, o1); }
            a.reset(); a.setParams (v.data());
            for (int i = 0; i < 24000; ++i) { in[0] = in[1] = 0.03 * r1.bip(); a.processMulti (in, 2, o1); b.processMulti (in, 2, o2); if (o1[0] != o2[0]) same = false; }
        }
        check (same, "reset() leaves nothing behind (every preset)");
    }

    // 18. Roast moves without clicks, adds no offset, and is gone at 0
    {
        auto x = sine (200.0, 0.3, sr, 96000); auto v = fresh(); v[pPull] = 100; Dsp d; d.prepare (sr); d.setParams (v.data()); double o[8], last = 0.0, step = 0.0, dc = 0.0;
        for (int i = 0; i < 96000; ++i)
        {
            if (i == 30000) v[pRoast] = 100; if (i == 50000) v[pRoast] = -100; if (i == 70000) v[pRoast] = 0;
            if (i % 64 == 0) d.setParams (v.data());
            d.process (x[(size_t) i], x[(size_t) i], o); if (i > 24000) step = std::max (step, std::abs (o[0] - last)); last = o[0]; if (i >= 40800 && i < 48000) dc += o[0] / 7200.0;
        }
        std::printf ("     Roast 0, 100, -100, 0 in steps: largest sample step %.4f; offset at 100: %.5f\n", step, dc);
        check (step < 0.06 && std::abs (dc) < 0.003, "Roast turns without clicks and without an offset");
        auto a = defaults(), b = defaults(); b[pRoast] = 60; Dsp p, q; p.prepare (sr); q.prepare (sr); p.setParams (a.data()); q.setParams (b.data());
        double u[8], w[8], worst = 0.0;
        for (int i = 0; i < 240000; ++i) { const double z = x[(size_t) (i % 96000)]; if (i == 100) q.setParams (a.data()); p.process (z, z, u); q.process (z, z, w); if (i > 230000) worst = std::max (worst, std::abs (u[0] - w[0])); }
        std::printf ("     difference %.2e\n", worst); check (worst < 1.0e-4, "Roast back at 0 is the plain squeeze");
    }

    // 13. CPU (dark Roast, the heaviest)
    {
        auto v = preset (named ("Thick and Dark")); Multi m; m.prepare (sr); m.setParams (v.data());
        double in[8] = {}, out[8]; sk::Rng rng { 9 };
        for (int nIn : { 2, 8 })
        {
            const int n = (int) sr * 10;
            auto t0 = std::chrono::high_resolution_clock::now();
            for (int i = 0; i < n; ++i) { for (int c = 0; c < 8; ++c) in[c] = 0.2 * rng.bip(); m.processMulti (in, nIn, out); }
            const double secs = std::chrono::duration<double> (std::chrono::high_resolution_clock::now() - t0).count();
            std::printf ("     CPU %s: %.2f%% of one core\n", nIn == 2 ? "stereo" : "7.1", secs / 10.0 * 100.0);
            if (nIn == 2) check (secs / 10.0 < 0.02, "stereo under 2% of one core");
        }
    }

    std::printf (fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails ? 1 : 0;
}
