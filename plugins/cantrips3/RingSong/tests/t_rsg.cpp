// Offline test for the Ring-song engine (plain C++, no JUCE).
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/RingSong/Source plugins/cantrips3/RingSong/tests/t_rsg.cpp -o t_rsg && ./t_rsg
// SYNTHETIC input only (a buzz through formants with syllable swells, and noise): this shows the
// maths, levels and timing work, not how the choir sounds on a real voice in a DAW.

#include "RingSongDsp.h"
#include <chrono>
#include <cstdio>

using namespace rsg;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }

// a synthetic spoken line: saw buzz through three formants with ~4 Hz syllable swells, silence either side
static std::vector<double> voice (double sr, double len, double lead, double total, double f0 = 120.0)
{
    std::vector<double> y ((size_t) (total * sr), 0.0);
    sk::Biquad f1, f2, f3; f1.bandpass (sr, 600, 4); f2.bandpass (sr, 1500, 5); f3.bandpass (sr, 2600, 6);
    double ph = 0.0;
    for (size_t i = 0; i < y.size(); ++i)
    {
        const double t = (double) i / sr - lead;
        ph += f0 / sr; if (ph >= 1.0) ph -= 1.0;
        const double saw = 2.0 * ph - 1.0, s = f1.process (saw) + 0.7 * f2.process (saw) + 0.4 * f3.process (saw);
        if (t < 0.0 || t > len) continue;
        const double syl = 0.12 + 0.88 * std::pow (0.5 - 0.5 * std::cos (2.0 * 3.14159 * 3.6 * t), 1.5);
        y[i] = 0.12 * s * syl * std::min (1.0, std::min (t, len - t) / 0.03);
    }
    return y;
}
static std::vector<double> noise (double sr, double len, double amp)
{
    sk::Rng r; r.seed (5); std::vector<double> y ((size_t) (len * sr));
    for (auto& v : y) v = amp * r.bip() * 1.732;
    return y;
}
static void run (Dsp& d, const std::vector<double>& in, const std::vector<float>& p, std::vector<double>& oL, std::vector<double>& oR)
{
    d.setParams (p.data()); oL.assign (in.size(), 0.0); oR.assign (in.size(), 0.0); double o[sk::MaxOut];
    for (size_t i = 0; i < in.size(); ++i) { d.process (in[i], in[i], o); oL[i] = o[0]; oR[i] = o[1]; }
}
static double rmsDb (const std::vector<double>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < x.size(); ++i) s += x[i] * x[i]; return 10 * std::log10 (s / std::max<size_t> (1, b - a) + 1e-18); }
static bool finite (const std::vector<double>& x) { for (double v : x) if (! std::isfinite (v)) return false; return true; }

int main()
{
    const double sr = 48000.0;

    // 1. level: choir power = input power (Choir 0 dB, no dry, no duck, one voice, noise in)
    {
        const auto in = noise (sr, 6.0, 0.1);
        auto p = defaults(); p[pChorus] = 1; p[pChant] = 0; p[pTongue] = 0; p[pSwell] = 0; p[pStagger] = 0; p[pChoir] = 0; p[pDuck] = 0; p[pDry] = 0; p[pSpread] = 0; p[pCeiling] = 0;
        Dsp d; d.prepare (sr); std::vector<double> L, R; run (d, in, p, L, R);
        double pi = 0, po = 0; const size_t a = (size_t) (2 * sr);
        for (size_t i = a; i < in.size(); ++i) { pi += in[i] * in[i]; po += L[i] * L[i] + R[i] * R[i]; }
        std::printf ("level: choir power / input power = %.2f dB (kCal = %.3f)\n", 10 * std::log10 (po / pi), kCal);
        CHECK (std::abs (10 * std::log10 (po / pi)) < 1.5, "choir level off by %.2f dB: set kCal", 10 * std::log10 (po / pi));
    }
    // 2. the voice: choir follows the speech and goes quiet after it; Stagger delays it
    {
        const auto in = voice (sr, 1.5, 0.5, 6.0);
        auto p = defaults(); p[pDry] = 0; p[pDuck] = 0; p[pStagger] = 0; p[pSwell] = 0; p[pCeiling] = 0;
        Dsp d; d.prepare (sr); std::vector<double> L, R; run (d, in, p, L, R);
        const double during = rmsDb (L, (size_t) (0.8 * sr), (size_t) (1.8 * sr)), before = rmsDb (L, 0, (size_t) (0.4 * sr)), after = rmsDb (L, (size_t) (3.5 * sr), (size_t) (5.5 * sr));
        std::printf ("choir: before %.1f, during %.1f, 1.5 s after %.1f dB (the voice itself: %.1f dB; Choir is -6 dB here)\n", before, during, after, rmsDb (in, (size_t) (0.8 * sr), (size_t) (1.8 * sr)));
        CHECK (during > before + 25.0, "choir does not follow the voice");
        CHECK (after < during - 25.0, "choir does not fall silent after the voice");
        p[pStagger] = 100;
        Dsp d2; d2.prepare (sr); std::vector<double> L2, R2; run (d2, in, p, L2, R2);
        // the start of the choir moves later with Stagger: find first sample over a threshold
        auto first = [&] (const std::vector<double>& x) { for (size_t i = 0; i < x.size(); ++i) if (std::abs (x[i]) > 0.004) return (double) i / sr; return -1.0; };
        std::printf ("choir starts at %.3f s (Stagger 0), %.3f s (Stagger 100)\n", first (L), first (L2));
        CHECK (first (L2) > first (L) + 0.03, "Stagger does not delay the choir");
    }
    // 3. Swell: the choir hangs on after the voice
    {
        const auto in = voice (sr, 1.0, 0.3, 6.0);
        auto p = defaults(); p[pDry] = 0; p[pDuck] = 0; p[pStagger] = 0; p[pCeiling] = 0; p[pSwell] = 0;
        Dsp a; a.prepare (sr); std::vector<double> L0, R0; run (a, in, p, L0, R0);
        p[pSwell] = 100; Dsp b; b.prepare (sr); std::vector<double> L1, R1; run (b, in, p, L1, R1);
        const double t0 = rmsDb (L0, (size_t) (1.8 * sr), (size_t) (2.3 * sr)), t1 = rmsDb (L1, (size_t) (1.8 * sr), (size_t) (2.3 * sr));
        std::printf ("0.5 s to 1 s after the voice: Swell 0 %.1f, Swell 100 %.1f dB\n", t0, t1);
        CHECK (t1 > t0 + 10.0, "Swell does not linger");
    }
    // 4. Duck steps the choir back while the voice speaks; Dry 0 / Choir -30 are exact
    {
        const auto in = voice (sr, 1.5, 0.5, 4.0);
        auto p = defaults(); p[pCeiling] = 0; p[pDry] = 0; p[pStagger] = 0; p[pSwell] = 0; p[pDuck] = 0;
        Dsp a; a.prepare (sr); std::vector<double> L0, R0; run (a, in, p, L0, R0);
        p[pDuck] = 100; Dsp b; b.prepare (sr); std::vector<double> L1, R1; run (b, in, p, L1, R1);
        const double d0 = rmsDb (L0, (size_t) (1.0 * sr), (size_t) (1.8 * sr)), d1 = rmsDb (L1, (size_t) (1.0 * sr), (size_t) (1.8 * sr));
        std::printf ("Duck 0 -> 100 while speaking: %.1f -> %.1f dB\n", d0, d1);
        CHECK (d1 < d0 - 6.0, "Duck does nothing");
        // Choir at -30 dB and Dry 100: nearly the input
        auto q = defaults(); q[pChoir] = -30; q[pCeiling] = 0; q[pDuck] = 0;
        Dsp c; c.prepare (sr); std::vector<double> L2, R2; run (c, in, q, L2, R2);
        double md = 0; const int lat = c.getLatencySamples(); for (size_t i = (size_t) lat + 10; i < in.size(); ++i) md = std::max (md, std::abs (L2[i] - in[i - (size_t) lat]));
        std::printf ("Dry 100, Choir -30: biggest difference from the delayed input %.4f (input peak %.3f)\n", md, 0.4);
        CHECK (md < 0.02, "dry voice is changed");
    }
    // 5. Chant: a tone is added (same level), Tongue: different voices differ
    {
        const auto in = voice (sr, 1.5, 0.3, 3.0);
        auto p = defaults(); p[pDry] = 0; p[pCeiling] = 0; p[pDuck] = 0;
        p[pChant] = 0; Dsp a; a.prepare (sr); std::vector<double> L0, R0; run (a, in, p, L0, R0);
        p[pChant] = 100; Dsp b; b.prepare (sr); std::vector<double> L1, R1; run (b, in, p, L1, R1);
        const double a0 = rmsDb (L0, (size_t) (0.6 * sr), (size_t) (1.6 * sr)), a1 = rmsDb (L1, (size_t) (0.6 * sr), (size_t) (1.6 * sr));
        std::printf ("Chant 0 / 100 level: %.1f / %.1f dB\n", a0, a1);
        CHECK (std::abs (a0 - a1) < 4.0, "Chant changes the level by %.1f dB", a1 - a0);
        // L and R differ (the pans spread the voices)
        double dl = 0; for (size_t i = (size_t) (0.6 * sr); i < (size_t) (1.6 * sr); ++i) dl += std::abs (L0[i] - R0[i]);
        CHECK (dl > 1e-3, "no stereo spread");
    }
    // 6. silence in is silence out; every preset: finite, bounded, repeatable; CPU; sample rates; new seed differs
    {
        std::vector<double> sil ((size_t) (2 * sr), 0.0); auto p = defaults();
        Dsp d; d.prepare (sr); std::vector<double> L, R; run (d, sil, p, L, R);
        double pk = 0; for (double v : L) pk = std::max (pk, std::abs (v)); CHECK (pk < 1e-9, "silence in is not silence out (%.2e)", pk);

        const auto in = voice (sr, 3.0, 0.3, 5.0); double worst = 0;
        for (const auto& pr : presets())
        {
            auto q = defaults(); for (auto& pv : pr.values) q[(size_t) pv.first] = pv.second;
            Dsp a, b; a.prepare (sr); b.prepare (sr); std::vector<double> La, Ra, Lb, Rb;
            const auto t0 = std::chrono::steady_clock::now(); run (a, in, q, La, Ra); run (b, in, q, Lb, Rb);
            worst = std::max (worst, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 2 / (in.size() / sr) * 100.0);
            double m = 0; for (double v : La) m = std::max (m, std::abs (v));
            CHECK (finite (La) && finite (Ra), "preset %s not finite", pr.name);
            CHECK (m <= 1.0 + 1e-9, "preset %s peaks %.3f", pr.name, m);
            CHECK (La == Lb && Ra == Rb, "preset %s not repeatable", pr.name);
        }
        std::printf ("%zu presets ok; worst CPU %.2f %% of real time\n", presets().size(), worst);
        Dsp s1, s2; s1.prepare (sr); s2.prepare (sr); s2.regenerate (4242u);
        std::vector<double> L1, R1, L2, R2; run (s1, in, p, L1, R1); run (s2, in, p, L2, R2);
        CHECK (L1 != L2, "a new seed gives the same choir");
        for (double r : { 44100.0, 96000.0 }) { Dsp x; x.prepare (r); const auto i2 = voice (r, 1.0, 0.2, 2.0); std::vector<double> a, b; run (x, i2, p, a, b); CHECK (finite (a) && finite (b), "not finite at %.0f", r); }
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
