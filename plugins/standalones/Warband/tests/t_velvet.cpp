// Warband 2.2: Velvet Spread (velvet-noise decorrelation of voice groups) (offline, no JUCE).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I Common/Source -I plugins/standalones/Warband/Source plugins/standalones/Warband/tests/t_velvet.cpp
#include "WarbandDsp.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <cstring>
using namespace wb;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static const double SR = 48000.0;
static double db (double x) { return 20 * std::log10 (x + 1e-12); }

struct Out { std::vector<double> l, r; double cpu = 0; bool finite = true; };
static Out run (const float* preset, sk::OutMode m, bool velvet, const std::vector<double>& in, const float* tweak = nullptr)
{
    WarbandDsp d; d.prepare (SR); d.regenerate (5);
    float pre[3] = {}, post[3] = {}; d.setTone (pre, post, 0.0, 6.0); d.setOutput (m, 0.3, 0.3);
    float lay[20] = {}; d.setLayers (lay); d.setVelvet (velvet);
    float v[kNumParams]; std::memcpy (v, preset, sizeof v);
    if (tweak) std::memcpy (v, tweak, sizeof v);
    d.setParams (v);
    Out o; o.l.resize (in.size()); o.r.resize (in.size()); double x[sk::MaxOut];
    const auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < in.size(); ++i)
    {
        d.process (in[i], in[i], x);
        double s = 0; for (double q : x) s += q; if (! std::isfinite (s)) o.finite = false;
        o.l[i] = x[0]; o.r[i] = x[1];
    }
    o.cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / (in.size() / SR) * 100.0;
    return o;
}
static double rms (const std::vector<double>& x, size_t a) { double s = 0; for (size_t i = a; i < x.size(); ++i) s += x[i] * x[i]; return std::sqrt (s / (x.size() - a)); }
static double corr (const std::vector<double>& a, const std::vector<double>& b, size_t s0)
{
    double ab = 0, aa = 0, bb = 0;
    for (size_t i = s0; i < a.size(); ++i) { ab += a[i] * b[i]; aa += a[i] * a[i]; bb += b[i] * b[i]; }
    return ab / std::sqrt (aa * bb + 1e-30);
}
// how uneven the spectrum is (the comb): spread in dB of 1/3-octave-smoothed... here: the std of 64-bin band energies, 300 Hz to 6 kHz
static double ripple (const std::vector<double>& x, size_t s0)
{
    const int N = 4096; std::vector<double> acc (N / 2, 0.0); int frames = 0;
    for (size_t st = s0; st + N <= x.size(); st += N / 2, ++frames)
        for (int k = 25; k < 520; ++k)
        {
            std::complex<double> s (0, 0);
            for (int n = 0; n < N; n += 1) { const double w = 0.5 - 0.5 * std::cos (2 * M_PI * n / N); s += x[st + n] * w * std::polar (1.0, -2 * M_PI * k * n / N); }
            acc[(size_t) k] += std::norm (s);
        }
    std::vector<double> d; for (int k = 26; k < 512; ++k) d.push_back (10 * std::log10 (acc[(size_t) k] / frames + 1e-20));
    double m = 0; for (double q : d) m += q; m /= d.size();
    double v = 0; for (double q : d) v += (q - m) * (q - m);
    return std::sqrt (v / d.size());
}

int main()
{
    std::mt19937 r (2); std::normal_distribution<double> g (0, 0.15);
    std::vector<double> noise ((size_t) (SR * 3)); for (auto& x : noise) x = g (r);
    const size_t s0 = (size_t) (SR * 1.0);

    // a unison army: no pitch spread or wobble (pure delays: the worst comb), no reverb or echo
    float uni[kNumParams]; std::memcpy (uni, kPresets[0].v, sizeof uni);
    uni[pSize] = 64; uni[pPitch] = 0; uni[pWobble] = 0; uni[pTone] = 0; uni[pGrit] = 0; uni[pTiming] = 0; uni[pDepth] = 0; uni[pChant] = 1; uni[pChantLock] = 100;   // locked ranks: voices a few ms apart, the comb at its worst uni[pReverb] = 0; uni[pEcho] = 0; uni[pDry] = 0; uni[pSwarm] = 0;
    std::vector<double> shortN (noise.begin(), noise.begin() + (size_t) (SR * 1.5));
    {
        auto a = run (kPresets[0].v, sk::OutMode::stereo, false, noise, uni), b = run (kPresets[0].v, sk::OutMode::stereo, true, noise, uni);
        const double c0 = corr (a.l, a.r, s0), c1 = corr (b.l, b.r, s0);
        std::printf ("unison army, 64 voices: L/R correlation %.2f -> %.2f; level %+.1f dB; spectral ripple %.2f -> %.2f dB\n",
                     c0, c1, db (rms (b.l, s0) / rms (a.l, s0)), ripple (a.l, s0), ripple (b.l, s0));
        CHECK (std::abs (c1 - c0) < 0.25, "Velvet Spread moves the stereo image (correlation %.2f -> %.2f)", c0, c1);
        CHECK (std::abs (db (rms (b.l, s0) / rms (a.l, s0))) < 2.0, "Velvet Spread changes the level by %.1f dB", db (rms (b.l, s0) / rms (a.l, s0)));
        CHECK (ripple (b.l, s0) < ripple (a.l, s0) - 0.3, "Velvet Spread does not even out the comb");
        // mono fold: what L + R loses against L and R apart
        auto mono = [&] (const Out& o) { std::vector<double> m (o.l.size()); for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5 * (o.l[i] + o.r[i]); return db (rms (m, s0) / (0.5 * (rms (o.l, s0) + rms (o.r, s0)))); };
        std::printf ("mono fold: %.1f dB (off), %.1f dB (on)\n", mono (a), mono (b));
        CHECK (mono (b) > mono (a) - 1.0, "mono fold loses more with Velvet Spread: %.1f dB", mono (b));
    }
    // every preset, every output: finite and about the same level
    {
        double worst = 0; int n = 0, wp = 0, wm = 0; double c0 = 0, c1 = 0;
        for (int pi = 0; pi < kNumPresets; pi += 2)
            for (int m = 0; m < 3; ++m)
            {
                const auto mode = m == 0 ? sk::OutMode::stereo : (m == 1 ? sk::OutMode::surround71 : sk::OutMode::binaural);
                auto a = run (kPresets[pi].v, mode, false, shortN), b = run (kPresets[pi].v, mode, true, shortN);
                CHECK (b.finite, "NaN with Velvet Spread: preset %d mode %d", pi, m);
                const double d = std::abs (db (rms (b.l, (size_t) (SR * 0.5)) / std::max (1e-9, rms (a.l, (size_t) (SR * 0.5)))));
                if (d > worst) { worst = d; wp = pi; wm = m; }
                ++n;
                c0 += a.cpu; c1 += b.cpu;
            }
        std::printf ("largest level change: %s, output %d\n", kPresets[wp].name, wm);
        std::printf ("%d preset x output runs: level change at most %.1f dB; CPU %.1f %% -> %.1f %% (average of the runs)\n", n, worst, c0 / n, c1 / n);
        CHECK (worst < 4.0, "a preset changes level by %.1f dB with Velvet Spread", worst);
        CHECK (c1 / n < c0 / n * 1.25 + 1.0, "Velvet Spread costs too much: %.1f -> %.1f %%", c0 / n, c1 / n);
    }
    // repeatable
    {
        auto a = run (kPresets[5].v, sk::OutMode::stereo, true, shortN), b = run (kPresets[5].v, sk::OutMode::stereo, true, shortN);
        CHECK (a.l == b.l, "two runs with Velvet Spread differ");
    }
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
