// Fracture offline test (synthetic hits only: this cannot say a real crate or door sounds right).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Fracture/Source plugins/cantrips3/Fracture/tests/t_frc.cpp
#include "FractureDsp.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <random>
using namespace frc;
static const double SR = 48000.0;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

// a struck bar: a few decaying partials plus a noise click (a wood / metal block)
static void addHit (std::vector<float>& x, int at, double amp, unsigned seed)
{
    std::mt19937 g (seed); std::normal_distribution<double> nd (0, 1);
    const double f[5] = { 310, 780, 1330, 2150, 3400 }, a[5] = { 1.0, 0.7, 0.5, 0.35, 0.25 }, t[5] = { 0.30, 0.22, 0.16, 0.10, 0.06 };
    for (int i = 0; i < (int) (SR * 1.2) && at + i < (int) x.size(); ++i)
    {
        const double tt = i / SR; double s = 0;
        for (int k = 0; k < 5; ++k) s += a[k] * std::exp (-tt / t[k]) * std::sin (2 * 3.14159265358979 * f[k] * tt);
        s += 1.2 * nd (g) * std::exp (-tt / 0.004);
        x[(size_t) (at + i)] += (float) (0.25 * amp * s);
    }
}
struct Run { std::vector<float> L, R; Dsp::View v; bool bad = false; double cpu = 0; };
static Run render (const std::vector<float>& in, const std::vector<std::pair<int, float>>& set, const std::function<void (Dsp&, int)>& hook = nullptr)
{
    float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def;
    for (auto& kv : set) p[kv.first] = kv.second;
    Dsp d; d.prepare (SR); d.setParams (p);
    Run r; r.L.resize (in.size()); r.R.resize (in.size()); double o[8];
    const auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < in.size(); ++i)
    {
        if (hook && i % 4800 == 0) hook (d, (int) i);
        d.process (in[i], in[i], o);
        if (! std::isfinite (o[0]) || ! std::isfinite (o[1]) || std::abs (o[0]) > 4 || std::abs (o[1]) > 4) r.bad = true;
        r.L[i] = (float) o[0]; r.R[i] = (float) o[1];
    }
    r.cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / (in.size() / SR) * 100.0;
    d.fillView (r.v);
    return r;
}
static double rms (const std::vector<float>& x, double a, double b) { double s = 0; int n = 0; for (int i = (int) (a * SR); i < (int) (b * SR) && i < (int) x.size(); ++i, ++n) s += (double) x[(size_t) i] * x[(size_t) i]; return std::sqrt (s / std::max (1, n)); }
static double db (double x) { return 20 * std::log10 (std::max (x, 1e-12)); }
static double tone (const std::vector<float>& x, double a, double n, double f)
{ double re = 0, im = 0, ws = 0; const int N = (int) (n * SR), A = (int) (a * SR); for (int i = 0; i < N; ++i) { const double w = 0.5 - 0.5 * std::cos (2 * 3.14159265358979 * i / N), p = 2 * 3.14159265358979 * f * (A + i) / SR; re += w * x[(size_t) (A + i)] * std::cos (p); im -= w * x[(size_t) (A + i)] * std::sin (p); ws += w; } return 2 * std::hypot (re, im) / ws; }
// the spectral centroid of a stretch (a DFT on 40 log-spaced frequencies)
static double centroid (const std::vector<float>& x, double a, double n)
{ double num = 0, den = 0; for (double f = 100; f < 12000; f *= 1.12) { const double m = tone (x, a, n, f); num += f * m * m; den += m * m; } return num / std::max (den, 1e-18); }

int main()
{
    // a train of 12 hits, a second apart
    std::vector<float> in ((size_t) (SR * 14.0), 0.0f);
    for (int k = 0; k < 12; ++k) addHit (in, (int) (SR * (0.5 + k)), 0.9, 10 + (unsigned) k);

    // 0. whole object: the output is the input (delayed) at damage 0 and Wear 0
    {
        const auto r = render (in, { { pWear, 0 }, { pCeiling, 0 } });
        Dsp probe; probe.prepare (SR); const int lat = probe.getLatencySamples();
        double e = 0, s = 0; for (size_t i = 0; i + (size_t) lat < in.size(); ++i) { const double d = r.L[i + (size_t) lat] - in[i]; e += d * d; s += (double) in[i] * in[i]; }
        std::printf ("Wear 0, Damage 0: difference to the delayed input %.1f dB (latency %d samples)\n", 10 * std::log10 (e / s + 1e-20), lat);
        check (10 * std::log10 (e / s + 1e-20) < -60.0, "a whole object passes the sound untouched");
    }
    // 1. damage grows with the hits
    {
        const auto r = render (in, { { pWear, 40 }, { pScatter, 0 }, { pRadius, 50 } });
        std::printf ("12 hits, Wear 40: damage shown %.2f, broken %d, hits counted %d\n", r.v.damage, (int) r.v.broken, r.v.hits);
        check (r.v.hits >= 11 && r.v.hits <= 13, "every hit is counted once (11 to 13 of 12)");
        check (r.v.damage > 0.9, "the damage grows to the end");
        check (! r.bad, "no NaN or runaway");
        // each effect on its own, at Damage 90 against a whole object: a ring that dies sooner and a duller sound
        const auto w = render (in, { { pWear, 0 }, { pCeiling, 0 } });
        const auto b = render (in, { { pWear, 0 }, { pDamage, 90 }, { pHoles, 0 }, { pDetune, 0 }, { pRattle, 0 }, { pDebris, 0 }, { pBrittle, 100 }, { pCeiling, 0 } });
        const double tw = rms (w.L, 0.55 + 0.35, 0.55 + 0.9), tb = rms (b.L, 0.55 + 0.35, 0.55 + 0.9);
        std::printf ("Brittleness only, Damage 90: tail (0.35 to 0.9 s) %.1f dB against %.1f dB whole; centroid %.0f Hz against %.0f Hz\n", db (tb), db (tw), centroid (b.L, 0.55, 0.30), centroid (w.L, 0.55, 0.30));
        check (db (tb) < db (tw) - 6.0, "the ring is shorter after damage (6 dB or more less tail)");
        const auto h = render (in, { { pWear, 0 }, { pDamage, 90 }, { pHoles, 0 }, { pDetune, 0 }, { pRattle, 0 }, { pDebris, 0 }, { pBrittle, 100 }, { pMaterial, 1 }, { pCeiling, 0 } });
        const auto hw = render (in, { { pWear, 0 }, { pMaterial, 1 }, { pCeiling, 0 } });
        const double ch = tone (h.L, 0.6, 0.3, 3400.0), cw = tone (hw.L, 0.6, 0.3, 3400.0);
        std::printf ("Ceramic, Brittleness only: the 3.4 kHz partial %.1f dB against whole\n", db (ch / std::max (cw, 1e-9)));
        check (db (ch / std::max (cw, 1e-9)) < -3.0, "the damaged sound is duller (the highs fall)");
    }
    // 2. Damage by hand, no Wear: the holes
    {
        const auto w = render (in, { { pWear, 0 }, { pDamage, 0 }, { pMaterial, 2 } });
        const auto d = render (in, { { pWear, 0 }, { pDamage, 90 }, { pMaterial, 2 }, { pDetune, 0 }, { pRattle, 0 }, { pDebris, 0 }, { pBrittle, 0 } });
        // the deepest notch over 40 log-spaced frequencies, against the whole object
        double worst = 0, wf = 0;
        for (double f = 250; f < 5500; f *= 1.04) { const double a = tone (w.L, 0.6, 0.3, f), b = tone (d.L, 0.6, 0.3, f); const double r = db (b / std::max (a, 1e-9)); if (r < worst) { worst = r; wf = f; } }
        std::printf ("Metal, Damage 90, only Holes: the deepest hole %.1f dB at %.0f Hz\n", worst, wf);
        check (worst < -9.0, "Holes cut at least 9 dB somewhere");
    }
    // 2b. Detune: a sour copy beside a partial
    {
        const std::vector<std::pair<int, float>> base = { { pWear, 0 }, { pMaterial, 2 }, { pHoles, 0 }, { pRattle, 0 }, { pDebris, 0 }, { pBrittle, 0 }, { pCeiling, 0 } };
        auto d = base; d.push_back ({ pDamage, 90 }); d.push_back ({ pDetune, 100 });
        const auto w = render (in, base), x = render (in, d);
        auto side = [&] (const Run& r) { double m = 0; for (double f = 318; f <= 334; f += 2) m = std::max (m, tone (r.L, 0.65, 0.4, f)); return db (m / std::max (tone (r.L, 0.65, 0.4, 310.0), 1e-9)); };
        std::printf ("Metal, Detune only, Damage 90: a copy beside the 310 Hz partial at %.1f dB (whole object %.1f dB)\n", side (x), side (w));
        check (side (x) > side (w) + 8.0, "Detune puts a sour copy beside the partials");
    }
    // 3. same seed, same sound; another seed, another
    {
        const auto a = render (in, { { pWear, 50 } }), b = render (in, { { pWear, 50 } }), c = render (in, { { pWear, 50 }, { pSeed, 33 } });
        double dab = 0, dac = 0; for (size_t i = 0; i < in.size(); ++i) { dab += std::abs (a.L[i] - b.L[i]); dac += std::abs (a.L[i] - c.L[i]); }
        std::printf ("repeat: difference %.6f; another seed: %.2f\n", dab, dac);
        check (dab == 0.0, "the same seed gives the same sound, sample for sample");
        check (dac > 1.0, "another seed gives another");
    }
    // 4. the collapse fires once: the body falls away and fragments fall; Wear 100 breaks the spot on the third hit
    {
        const std::vector<std::pair<int, float>> base = { { pWear, 100 }, { pRadius, 100 }, { pScatter, 0 }, { pDebris, 100 }, { pCeiling, 0 } };
        auto a = base; auto n = base; n.push_back ({ pCollapse, 0 });
        float sh0 = -1, sh1 = -1;
        const auto r = render (in, a, [&] (Dsp& d, int i) { Dsp::View v; d.fillView (v); if (i == (int) (SR * 2.4)) sh0 = v.shatter; if (i == (int) (SR * 3.0)) sh1 = v.shatter; }), q = render (in, n);
        const double t3 = 2.5;
        const double frag = db (rms (r.L, t3 + 0.9, t3 + 1.5)), fragN = db (rms (q.L, t3 + 0.9, t3 + 1.5));
        std::printf ("hit 3, Wear 100: a collapse in play: %.2f before it, %.2f at 3.0 s; 0.9 to 1.5 s after it %.1f dB against %.1f dB without; broken %d\n", sh0, sh1, frag, fragN, (int) r.v.broken);
        check (r.v.broken && q.v.broken, "a smashing blow ends in a break");
        check (sh0 == 0.0f && sh1 > 0.0f, "the collapse begins at the third hit and not before");
        check (frag > fragN + 3.0, "fragments fall after it");
        check (! r.bad && ! q.bad, "no NaN");
    }
    // 5. repair mid-run: command and the whole sound comes back
    {
        const auto r = render (in, { { pWear, 100 }, { pRadius, 100 } }, [] (Dsp& d, int i) { if (i == (int) (SR * 11.0)) d.command (cmdRepair); });
        std::printf ("repaired at 11 s, one more hit at 11.5 s: damage at the end %.2f\n", r.v.damage);
        check (r.v.damage < 0.6, "REPAIR makes the object whole again (one hit afterwards shows a little damage, not the break)");
    }
    // 6. every material, every extreme, finite, CPU
    {
        bool bad = false; double cpu = 0;
        for (int m = 0; m < 7; ++m)
            for (int ex = 0; ex < 2; ++ex)
            {
                std::vector<std::pair<int, float>> s = { { pMaterial, (float) m }, { pWear, ex ? 100.f : 30.f }, { pHoles, ex ? 100.f : 50.f }, { pDetune, ex ? 100.f : 50.f }, { pBrittle, ex ? 100.f : 50.f }, { pRattle, ex ? 100.f : 50.f }, { pDebris, ex ? 100.f : 50.f }, { pDamage, ex ? 100.f : 0.f }, { pSens, ex ? 100.f : 55.f } };
                const auto r = render (in, s); bad = bad || r.bad; cpu = std::max (cpu, r.cpu);
            }
        std::printf ("all materials at moderate and extreme settings: finite %d, worst CPU %.1f %%\n", (int) ! bad, cpu);
        check (! bad, "every material and extreme setting is finite");
        check (cpu < 12.0, "CPU under 12 % of a core (offline, -O2)");
    }
    // 7. presets
    {
        bool bad = false; for (const auto& pr : presets()) { std::vector<std::pair<int, float>> s (pr.values.begin(), pr.values.end()); bad = bad || render (in, s).bad; }
        check (! bad, "every preset renders clean");
    }
    // 8. silence stays silent, and a steady tone does not count as hits
    {
        std::vector<float> z ((size_t) (SR * 3), 0.0f), t (z.size());
        for (size_t i = 0; i < t.size(); ++i) t[i] = (float) (0.3 * std::sin (2 * 3.14159265358979 * 440 * (double) i / SR) * std::min (1.0, i / 24000.0));
        const auto rz = render (z, {}), rt = render (t, { { pWear, 100 } });
        std::printf ("silence peak %.1e; a steady tone: hits counted %d\n", (double) *std::max_element (rz.L.begin(), rz.L.end()), rt.v.hits);
        check (*std::max_element (rz.L.begin(), rz.L.end()) < 1e-6, "silence is silent");
        check (rt.v.hits <= 1, "a steady tone does not count as hits");
    }
    std::printf (fails ? "FAILED %d\n" : "ALL OK\n", fails);
    return fails ? 1 : 0;
}
