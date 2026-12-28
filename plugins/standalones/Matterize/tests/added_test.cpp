// Matterize Added Only test (plain C++, generated sound only):
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I Common/Source -I plugins/standalones/Matterize/Source plugins/standalones/Matterize/tests/added_test.cpp
// In every preset: the normal output is bit for bit the same with Added Only running or not; the added sound is finite, under the ceiling, silent
// exactly where addsSound() says so, and mostly not the original (how much of it is the original at another level, in short pieces and four bands).
#include "MatterizeDsp.h"
#include <cstdio>

using namespace mz;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL line %d: ", __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static const double SR = 48000.0;
static const int kOs = 4;

static void program (int i, double& l, double& r)   // at the oversampled rate: hits with a tone and noise over a quiet bed
{
    const double t = (double) i / (SR * kOs), beat = std::fmod (t, 0.5);
    uint32_t s = (uint32_t) (i / 6) * 2654435761u + 12345u; s ^= s >> 15; s *= 2246822519u; s ^= s >> 13;
    const double n = (double) (s >> 8) / 8388608.0 - 1.0;
    const double hit = 0.5 * std::sin (6.2831853 * 180.0 * beat) * std::exp (-beat / 0.08) + 0.3 * n * std::exp (-beat / 0.03);
    const double bed = 0.06 * std::sin (6.2831853 * 523.0 * t) + 0.04 * std::sin (6.2831853 * 3100.0 * t);
    l = hit + bed; r = 0.8 * hit + 1.1 * bed;
}

struct Run { std::vector<double> out, added, dry; };

static Run render (const float* p, bool added, double seconds = 2.0)
{
    MatterizeCore core; MatterizeOutput o; Run x;
    core.prepare (SR * kOs, kOs); o.prepare (SR, 0);
    core.setAdded (added); o.setAdded (added);
    core.setParams (p); o.setParams (p);
    for (int i = 0; i < (int) (seconds * SR); ++i)
    {
        double wl = 0, wr = 0, al = 0, ar = 0, dl = 0, dr = 0;
        for (int k = 0; k < kOs; ++k)   // averaged down: crude, but the same for every signal
        {
            double l, r; program (i * kOs + k, l, r);
            dl += l / kOs; dr += r / kOs;
            core.process (l, r);
            wl += l / kOs; wr += r / kOs; al += core.addedL / kOs; ar += core.addedR / kOs;
        }
        o.addedL = al; o.addedR = ar;
        double ol, orr, adl, adr;
        o.process (wl, wr, dl, dr, ol, orr, adl, adr);
        x.out.push_back (ol); x.out.push_back (orr);
        x.added.push_back (o.addedL); x.added.push_back (o.addedR);
        x.dry.push_back (adl);
    }
    return x;
}

// the share of v (left) that is the original at another level: 20 ms pieces, four bands
static double shareOfOriginal (const std::vector<double>& v, int stride, const std::vector<double>& dry)
{
    double lpV[3] = {}, lpD[3] = {}, ex = 0, tot = 0, c[4] = {}, e[4] = {}, d[4] = {};
    const double fc[3] = { 150.0, 1000.0, 4000.0 };
    int n = 0;
    for (size_t i = 0; i < dry.size(); ++i)
    {
        double bv[4], bd[4], pv = 0, pd = 0;
        for (int b = 0; b < 3; ++b)
        {
            const double a = 1.0 - std::exp (-2.0 * kPi * fc[b] / SR);
            lpV[b] += (v[i * (size_t) stride] - lpV[b]) * a; lpD[b] += (dry[i] - lpD[b]) * a;
            bv[b] = lpV[b] - pv; bd[b] = lpD[b] - pd; pv = lpV[b]; pd = lpD[b];
        }
        bv[3] = v[i * (size_t) stride] - pv; bd[3] = dry[i] - pd;
        for (int b = 0; b < 4; ++b) { c[b] += bv[b] * bd[b]; e[b] += bv[b] * bv[b]; d[b] += bd[b] * bd[b]; }
        if (++n == 960)
        {
            for (int b = 0; b < 4; ++b) { ex += c[b] * c[b] / (d[b] + 1e-12); tot += e[b]; c[b] = e[b] = d[b] = 0; }
            n = 0;
        }
    }
    return tot > 1e-9 ? ex / tot : 0.0;
}

int main()
{
    int silent = 0;
    for (int q = 0; q < kNumPresets; ++q)
    {
        const float* p = kPresets[q].v;
        const Run a = render (p, false), b = render (p, true);
        bool same = true, finite = true; double peak = 0, eOut = 0, eAdd = 0;
        for (size_t i = 0; i < a.out.size(); ++i)
        {
            same = same && a.out[i] == b.out[i];
            finite = finite && std::isfinite (b.added[i]);
            peak = std::max (peak, std::abs (b.added[i])); eOut += b.out[i] * b.out[i]; eAdd += b.added[i] * b.added[i];
        }
        const double ceil = dbToGain (p[pCeiling]), left = shareOfOriginal (b.added, 2, b.dry), full = shareOfOriginal (b.out, 2, b.dry);
        CHECK (same, "%s: the normal output changed", kPresets[q].name);
        CHECK (finite, "%s: not finite", kPresets[q].name);
        CHECK (peak <= ceil * 1.0001, "%s: added peak %.3f over the ceiling %.3f", kPresets[q].name, peak, ceil);
        if (! addsSound (p)) { ++silent; CHECK (peak == 0.0, "%s: should be silent, peak %g", kPresets[q].name, peak); }
        else
        {
            CHECK (peak > 0.01, "%s: hardly anything added (%.4f)", kPresets[q].name, peak);
            CHECK (left < full, "%s: %.2f of the added sound is the original, %.2f of the full sound", kPresets[q].name, left, full);
        }
        std::printf ("%-20s added %6.1f dB under the full sound, original in it %.2f (full sound %.2f)\n", kPresets[q].name,
                     10.0 * std::log10 (eOut / (eAdd + 1e-20)), left, full);
    }
    CHECK (silent == 5, "%d presets add nothing (5 expected)", silent);

    // edges: every control at both ends
    for (int k = 0; k < 40; ++k)
    {
        float p[kNumParams]; uint32_t s = (uint32_t) k * 7919u + 17u;
        for (int i = 0; i < kNumParams; ++i) { s = s * 1664525u + 1013904223u; p[i] = (s >> 28) & 1 ? kParams[i].hi : (s >> 28) & 2 ? kParams[i].lo : kPresets[1].v[i]; }
        const Run b = render (p, true, 0.6); double peak = 0; bool finite = true;
        for (double x : b.added) { finite = finite && std::isfinite (x); peak = std::max (peak, std::abs (x)); }
        CHECK (finite && peak <= dbToGain (p[pCeiling]) * 1.0001, "random settings %d: peak %g", k, peak);
        CHECK (addsSound (p) || peak == 0.0, "random settings %d: says nothing is added, peak %g", k, peak);
    }
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails != 0;
}
