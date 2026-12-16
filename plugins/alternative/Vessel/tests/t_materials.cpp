// Materials (Vessel 2.4.0). g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Vessel/Source plugins/alternative/Vessel/tests/t_materials.cpp
#include <memory>
#include <cstdio>
#include <chrono>
#include <vector>
#include <cmath>
#include <initializer_list>
#include <utility>
#include <string>
#include "VesselDsp.h"

using namespace vsl;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)
static const double sr = 48000;

// "neutral": every control at its no-op value
static std::vector<float> neutral()
{
    std::vector<float> p ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    p[pAmount] = 0;
    return p;
}
static std::vector<float> with (std::initializer_list<std::pair<int, float>> kv, std::vector<float> p = neutral())
{
    for (auto& k : kv) p[(size_t) k.first] = k.second;
    return p;
}
static std::unique_ptr<Dsp> make (const std::vector<float>& p, double rate = sr)
{
    auto d = std::make_unique<Dsp>(); d->prepare (rate); d->setOutput (sk::OutMode::stereo, 0); d->setParams (p.data()); return d;
}
struct Pink
{
    sk::Rng r; double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    Pink (uint32_t s = 3) { r.seed (s); }
    double next()
    {
        const double w = r.bip();
        b0 = .99886 * b0 + w * .0555179; b1 = .99332 * b1 + w * .0750759; b2 = .969 * b2 + w * .153852;
        b3 = .8665 * b3 + w * .3104856; b4 = .55 * b4 + w * .5329522; b5 = -.7616 * b5 - w * .016898;
        const double y = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * .5362) * .11; b6 = w * .115926; return y;
    }
};
static double amp (const std::vector<double>& v, double f, double rate, int a, int b)
{
    double c = 0, s = 0;
    for (int i = a; i < b; ++i) { const double ph = 2 * M_PI * f * i / rate; c += v[(size_t) i] * std::cos (ph); s += v[(size_t) i] * std::sin (ph); }
    return 2.0 * std::sqrt (c * c + s * s) / (b - a);
}
static double dbOf (double x) { return 20.0 * std::log10 (std::max (x, 1e-12)); }
static double rmsOf (const std::vector<double>& v, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += v[(size_t) i] * v[(size_t) i]; return std::sqrt (s / std::max (1, b - a)); }


struct Run { std::vector<double> in, L; bool bad = false; };
// a 1 kHz tone whose level swells and falls (-34 to -8 dB, a 0.8 s cycle) with a few hits: the squash has something to chase
static Run render (const std::vector<float>& p, int n = 96000, uint32_t seed = 5)
{
    auto d = make (p);
    Pink pk (seed); Run o; o.in.resize ((size_t) n); o.L.resize ((size_t) n); double b[8];
    const int lat = d->getLatencySamples();
    std::vector<double> raw ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        double env = std::pow (10.0, (-21.0 + 13.0 * std::sin (2 * M_PI * t / 0.8)) / 20.0);
        if (std::fmod (t, 0.5) < 0.02) env *= 3.0;
        const double x = 0.5 * std::sin (2 * M_PI * 1000.0 * t) * env + 1e-5 * pk.next(); raw[(size_t) i] = x;
        o.in[(size_t) i] = i >= lat ? raw[(size_t) (i - lat)] : 0.0;
        d->process (x, x, b); o.L[(size_t) i] = b[0];
        if (! std::isfinite (b[0]) || ! std::isfinite (b[1])) o.bad = true;
    }
    return o;
}
// the gain the squash applied, in dB per 2 ms window
static std::vector<double> gainTrace (const Run& r)
{
    const int W = 96; std::vector<double> g;
    for (int a = 9600; a + W <= (int) r.L.size(); a += W) g.push_back (dbOf (rmsOf (r.L, a, a + W) / std::max (1e-9, rmsOf (r.in, a, a + W))));
    return g;
}
static double rough (const std::vector<double>& g) { double s = 0; for (size_t i = 2; i < g.size(); ++i) s += std::abs (g[i] - 2 * g[i - 1] + g[i - 2]); return s / (double) g.size(); }
static int jumps (const std::vector<double>& g, double th) { int n = 0; for (size_t i = 1; i < g.size(); ++i) if (std::abs (g[i] - g[i - 1]) > th) ++n; return n; }
static double diffRms (const Run& a, const Run& b) { double s = 0, e = 0; for (size_t i = 9600; i < a.L.size(); ++i) { const double d = a.L[i] - b.L[i]; s += d * d; e += a.L[i] * a.L[i]; } return std::sqrt (s / std::max (e, 1e-18)); }

int main()
{
    std::vector<float> sq = with ({ { pAmount, 0 }, { pSquash, 80 }, { pDynThresh, -30 }, { pLoudness, 40 } });
    static const char* names[kNumMaterials] = { "Sand", "Dirt", "Gravel", "Clay", "Rock", "Iron filings" };

    // 1. a liquid is untouched: Materials off, whatever Material says, is bit for bit the same
    {
        const auto a = render (sq);
        const auto b = render (with ({ { pMaterial, 4 } }, sq));
        CHECK (a.L == b.L, "Materials off ignores the Material choice");
        std::printf ("ok   Materials off: bit for bit the liquid\n");
    }
    // 2. neutral with a material on is the input (no dynamics, no tone)
    for (int m = 0; m < kNumMaterials; ++m)
    {
        const auto r = render (with ({ { pMaterials, 1 }, { pMaterial, (float) m } }));
        double worst = 0; for (size_t i = 9600; i < r.L.size(); ++i) worst = std::max (worst, std::abs (r.L[i] - r.in[i]));
        CHECK (worst < 1e-6, "%s neutral is the input (worst %g)", names[m], worst);
    }
    std::printf ("ok   neutral settings pass the input through under every material\n");

    // 3. every material runs clean (also at the extremes) and the same seed repeats
    for (int m = 0; m < kNumMaterials; ++m)
    {
        const auto hard = render (with ({ { pMaterials, 1 }, { pMaterial, (float) m }, { pSquash, 100 }, { pLoudness, 100 }, { pSplash, 100 }, { pStorm, 100 }, { pHeat, 60 } }, sq));
        CHECK (! hard.bad, "%s is finite at the extremes", names[m]);
        const auto a = render (with ({ { pMaterials, 1 }, { pMaterial, (float) m } }, sq)), b = render (with ({ { pMaterials, 1 }, { pMaterial, (float) m } }, sq));
        CHECK (! a.bad && a.L == b.L, "%s repeats exactly", names[m]);
    }
    std::printf ("ok   finite at the extremes; renders repeat\n");

    // 4. each material sounds different from every liquid and from each other
    std::vector<Run> mat, liq;
    for (int m = 0; m < kNumMaterials; ++m) mat.push_back (render (with ({ { pMaterials, 1 }, { pMaterial, (float) m } }, sq)));
    for (int l = 0; l < kNumLiquids; ++l) liq.push_back (render (with ({ { pLiquid, (float) l } }, sq)));
    double minD = 1e9;
    for (int m = 0; m < kNumMaterials; ++m)
    {
        for (int l = 0; l < kNumLiquids; ++l) minD = std::min (minD, diffRms (mat[(size_t) m], liq[(size_t) l]));
        for (int k = m + 1; k < kNumMaterials; ++k) minD = std::min (minD, diffRms (mat[(size_t) m], mat[(size_t) k]));
    }
    CHECK (minD > 0.01, "every material differs from every liquid and from each other (closest pair %.4f of the signal)", minD);
    std::printf ("     closest pair of the 6 materials and 7 liquids differs by %.3f of the signal\n", minD);

    // 5. what makes them materials: friction (steps), grain (roughness), repose
    std::printf ("     %-13s gain jumps >0.3 dB per 2 ms   roughness (2nd difference, dB)\n", "");
    std::vector<double> J, R;
    for (int m = 0; m < kNumMaterials; ++m) { const auto g = gainTrace (mat[(size_t) m]); J.push_back (jumps (g, 0.3)); R.push_back (rough (g)); std::printf ("     %-13s %6.0f                              %.3f\n", names[m], J.back(), R.back()); }
    for (int l : { 0, 2, 3 }) { const auto g = gainTrace (liq[(size_t) l]); std::printf ("     %-13s %6d                              %.3f\n", kLiquidNames[l], jumps (g, 0.3), rough (g)); }
    CHECK (R[2] > 2.0 * R[3] + 0.01 && R[5] > 2.0 * R[4], "grain: Gravel and Iron are rougher than Clay and Rock (%.3f %.3f vs %.3f %.3f)", R[2], R[5], R[3], R[4]);
    {   // friction: Rock holds the gain still between slips (long flat stretches, then a jump); a liquid of a similar speed (Quicksilver) glides
        auto flat = [] (const std::vector<double>& g) { int n = 0; for (size_t i = 1; i < g.size(); ++i) if (std::abs (g[i] - g[i - 1]) < 0.02) ++n; return (double) n / (double) g.size(); };
        const double fr = flat (gainTrace (mat[4])), fq = flat (gainTrace (liq[3]));
        CHECK (fr > fq + 0.1, "friction: Rock holds still %.0f %% of the time, Quicksilver %.0f %%", fr * 100, fq * 100);
        std::printf ("     gain held still (under 0.02 dB per 2 ms): Rock %.0f %%, Quicksilver %.0f %%\n", fr * 100, fq * 100);
    }

    // 6. the tank (Tone) still works under a material: Tame cuts a +12 dB tone out of pink noise
    {
        auto p = with ({ { pAmount, -80 }, { pMaterials, 1 }, { pMaterial, 4 } });
        auto d = make (p); Pink pk (9); std::vector<double> in, out; double b[8];
        const int n = 48000 * 4;
        for (int i = 0; i < n; ++i) { const double x = pk.next() * 0.5 + 0.1 * std::sin (2 * M_PI * 1000.0 * i / sr); d->process (x, x, b); in.push_back (x); out.push_back (b[0]); }
        const double a = dbOf (amp (out, 1000.0, sr, 96000, n) / amp (in, 1000.0, sr, 96000, n));
        CHECK (a < -2.0, "Tame still cuts a hump under Rock (%.1f dB)", a);
        std::printf ("     Tame under Rock: a 1 kHz hump moves %.1f dB\n", a);
    }

    // 7. CPU
    {
        auto d = make (with ({ { pMaterials, 1 }, { pMaterial, 2 } }, sq)), e = make (sq); Pink pk (1); double b[8];
        auto cost = [&] (Dsp& x) { const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 480000; ++i) { const double v = pk.next() * 0.3; x.process (v, v, b); } return std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); };
        const double cm = cost (*d), cl = cost (*e);
        CHECK (cm < 1.5 * cl + 0.05, "a material costs about what a liquid does (%.0f ms against %.0f ms for 10 s)", cm * 1000, cl * 1000);
        std::printf ("     10 s: material %.0f ms, liquid %.0f ms\n", cm * 1000, cl * 1000);
    }
    std::printf (fails ? "%d FAILED\n" : "all checks pass\n", fails);
    return fails ? 1 : 0;
}
