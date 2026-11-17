// Offline test for the Ring-song 2.0 (Murmur) engine (plain C++, no JUCE).
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/RingSong/Source plugins/cantrips3/RingSong/tests/t_rsg.cpp -o t_rsg && ./t_rsg
// SYNTHETIC input only (a buzz through formants with syllable swells): it shows the maths, levels and
// timing work, not how the murmur sounds on a real voice in a DAW.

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


static double rmsOf (const std::vector<double>& x, double a, double b, double sr)
{
    size_t i0 = (size_t) (a * sr), i1 = std::min (x.size(), (size_t) (b * sr)); double s = 0; for (size_t i = i0; i < i1; ++i) s += x[i] * x[i];
    return std::sqrt (s / std::max<size_t> (1, i1 - i0));
}

struct Run { std::vector<double> L, R, in; bool finite = true; };
static Run run (double sr, const std::vector<double>& x, std::vector<float> p, unsigned seed = 7)
{
    Dsp d; d.prepare (sr); d.regenerate (seed); d.setParams (p.data());
    Run r; r.in = x; r.L.resize (x.size()); r.R.resize (x.size());
    double o[sk::MaxOut];
    for (size_t i = 0; i < x.size(); ++i) { d.process (x[i], x[i], o); r.L[i] = o[0]; r.R[i] = o[1]; if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) r.finite = false; }
    return r;
}

int main()
{
    const double sr = 48000.0;
    // a 2 s phrase from 0.5 s, then 14 s of quiet to hear the murmur
    const auto x = voice (sr, 2.0, 0.5, 16.0);
    auto p = defaults(); p[pDry] = 0;
    {
        auto r = run (sr, x, p);
        const double phrase = rmsOf (r.in, 0.5, 2.5, sr);
        const double before = rmsOf (r.L, 0.0, 2.9, sr);      // nothing before the pause is over (0.45 s after 2.5 s)
        const double after = rmsOf (r.L, 3.2, 12.0, sr);
        std::printf ("phrase rms %.4f | murmur before the pause ends %.5f, after %.4f (%.1f dB of the phrase)\n", phrase, before, after, 20 * std::log10 (after / phrase));
        CHECK (r.finite, "default finite");
        CHECK (before < phrase * 0.02, "quiet before the phrase is over");
        CHECK (after > phrase * 0.05 && after < phrase * 2.0, "murmur level near the phrase (%.4f)", after);
        // it stops: the tail after the room is gone
        std::printf ("at 15.5 s: %.6f\n", rmsOf (r.L, 15.0, 16.0, sr));
    }
    {   // the first echo starts soon, reversed ones swell the other way
        auto q = defaults(); q[pDry] = 0; q[pEchoes] = 1; q[pStretch] = 2.0f; q[pRoom] = 0.4f;
        q[pReverse] = 0; auto a = run (sr, x, q);
        q[pReverse] = 100; auto b = run (sr, x, q);
        double d = 0; for (size_t i = 0; i < a.L.size(); ++i) d += std::abs (a.L[i] - b.L[i]);
        std::printf ("forward vs reversed echo: summed difference %.1f\n", d);
        CHECK (d > 1.0, "reverse changes the sound");
    }
    {   // the same seed repeats, another seed differs
        auto a = run (sr, x, p, 7), b = run (sr, x, p, 7), c = run (sr, x, p, 8);
        double e1 = 0, e2 = 0; for (size_t i = 0; i < a.L.size(); ++i) { e1 += std::abs (a.L[i] - b.L[i]); e2 += std::abs (a.L[i] - c.L[i]); }
        std::printf ("same seed difference %.3g, other seed %.1f\n", e1, e2);
        CHECK (e1 == 0.0 && e2 > 1.0, "seeds");
    }
    {   // every preset, finite, bounded
        for (size_t k = 0; k < presets().size(); ++k)
        {
            auto q = defaults();
            for (const auto& pv : presets()[k].values) q[(size_t) pv.first] = pv.second;
            auto r = run (sr, x, q);
            double pk = 0; for (size_t i = 0; i < r.L.size(); ++i) pk = std::max (pk, std::max (std::abs (r.L[i]), std::abs (r.R[i])));
            CHECK (r.finite && pk < 1.0, "preset %s finite and under the ceiling (%.2f)", presets()[k].name, pk);
        }
        std::printf ("%zu presets ok\n", presets().size());
    }
    {   // a short click is not a phrase; a long drone is cut at 8 s
        std::vector<double> y ((size_t) (6 * sr), 0.0); for (size_t i = 0; i < (size_t) (0.05 * sr); ++i) y[(size_t) (sr + i)] = 0.3 * std::sin (i * 0.3);
        auto r = run (sr, y, p);
        CHECK (rmsOf (r.L, 1.5, 6.0, sr) < 1e-4, "a click starts nothing");
        std::vector<double> z ((size_t) (30 * sr)); sk::Rng g; g.seed (3); for (auto& v : z) v = 0.1 * g.bip();
        auto r2 = run (sr, z, p); CHECK (r2.finite, "a long drone is finite");
    }
    {   // CPU and the worst block
        auto q = defaults(); q[pEchoes] = 8;
        Dsp d; d.prepare (sr); d.setParams (q.data()); double o[sk::MaxOut];
        double worst = 0, tot = 0; const size_t n = x.size();
        for (size_t b = 0; b < n; b += 256)
        {
            const auto t0 = std::chrono::steady_clock::now();
            for (size_t i = b; i < std::min (n, b + 256); ++i) d.process (x[i], x[i], o);
            const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
            worst = std::max (worst, ms); tot += ms;
        }
        std::printf ("CPU %.2f %% of real time, worst 256-sample block %.3f ms (of %.2f ms)\n", 100.0 * tot / (1000.0 * n / sr), worst, 256000.0 / sr);
        CHECK (worst < 3.0, "worst block");
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
