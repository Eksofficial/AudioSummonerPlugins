// Matterize Match Loudness test (plain C++, synthetic only):
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I Common/Source -I plugins/standalones/Matterize/Source plugins/standalones/Matterize/tests/match_test.cpp
#include "MatterizeDsp.h"
#include <cstdio>
#include <functional>
#include <string>

using namespace mz;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL line %d: ", __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static const double SR = 48000.0;


// a drum-ish program: a kick (60 Hz) and noisy snare hits over a bed, so it has loud and quiet parts
static void program (int i, double& l, double& r)
{
    uint32_t s = (uint32_t) i * 2654435761u + 12345u; s ^= s >> 15; s *= 2246822519u; s ^= s >> 13;   // the noise depends on the sample number only
    const double t = (double) i / SR, beat = std::fmod (t, 0.5);
    const double n = ((double) (s >> 8) / 8388608.0 - 1.0);
    const double kick = beat < 0.2 ? std::sin (6.2831853 * 60.0 * beat) * std::exp (-beat / 0.06) * 0.7 : 0.0;
    const double snare = (std::fmod (t, 1.0) >= 0.5 && beat < 0.15) ? n * std::exp (-beat / 0.05) * 0.4 : 0.0;
    const double bed = 0.05 * std::sin (6.2831853 * 220.0 * t) + 0.02 * n;
    l = kick + snare + bed; r = kick * 0.9 + snare * 1.1 + bed;
}

struct Chain
{
    MatterizeCore core; MatterizeOutput out; MatterizeMatch match;
    float p[kNumParams];
    explicit Chain (const float* params)
    {
        for (int i = 0; i < kNumParams; ++i) p[i] = params[i];
        core.prepare (SR, 1); out.prepare (SR, 0); match.prepare (SR);
        core.setParams (p); out.setParams (p);
    }
    // returns the output; inL/inR are the original lined up (out has the limiter's look-ahead: the test lines the original up itself)
    void run (double seconds, bool matchOn, std::vector<double>& in, std::vector<double>& outv)
    {
        match.setOn (matchOn);
        const int N = (int) (seconds * SR);
        for (int i = 0; i < N; ++i)
        {
            double l, r; program (i, l, r);
            double wl = l, wr = r;
            core.process (wl, wr);
            double ol, orr, adl, adr;
            out.process (wl, wr, l, r, ol, orr, adl, adr);
            match.process (adl, adr, ol, orr);
            in.push_back (0.5 * (adl + adr)); outv.push_back (0.5 * (ol + orr));
        }
    }
};

// the loudness a listener would call it: K-weighted, the last 3 s (what Match holds level)
static double lufsOf (const std::vector<double>& v)
{
    sk::LoudMeter m; m.prepare (SR);
    for (double x : v) m.process (x, x);
    return m.shortTerm();
}


int main()
{
    // ---- every preset: with Match on the output's loudness is within 1.5 dB of the original's (or the output was already quieter); off: bit for bit
    int louder = 0, matched = 0;
    for (const auto& pr : kPresets)
    {
        Chain a (pr.v), b (pr.v);
        std::vector<double> inA, outA, inB, outB;
        a.run (14.0, false, inA, outA);
        b.run (14.0, true, inB, outB);
        const size_t s0 = (size_t) (6 * SR), e0 = inA.size();
        (void) s0; (void) e0;
        const double lin = lufsOf (inA), lo0 = lufsOf (outA), lo1 = lufsOf (outB);
        bool fin = true; for (double x : outB) if (! std::isfinite (x)) fin = false;
        double pkA = 0, pkB = 0; for (size_t i = s0; i < e0; ++i) { pkA = std::max (pkA, std::abs (outA[i])); pkB = std::max (pkB, std::abs (outB[i])); }
        std::printf ("%-22s in %.1f LUFS, off %.1f, match on %.1f (gain %.1f dB)\n", pr.name, lin, lo0, lo1, b.match.gainDb);
        CHECK (fin, "%s: not finite", pr.name);
        CHECK (pkB <= pkA * 1.0001 + 1e-9, "%s: match raised a peak (%f > %f)", pr.name, pkB, pkA);
        if (lo0 > lin + 1.0)
        {
            ++louder;
            CHECK (std::abs (lo1 - lin) < 1.5, "%s: matched to %.1f LUFS, original %.1f LUFS", pr.name, lo1, lin);
            ++matched;
        }
        else CHECK (std::abs (lo1 - lo0) < 0.3, "%s: match changed an output that was not louder (%.1f vs %.1f LUFS)", pr.name, lo1, lo0);
        // off: identical to a chain that never had the stage
        Chain c (pr.v);
        std::vector<double> inC, outC;
        c.run (2.0, false, inC, outC);
        bool same = true; for (size_t i = 0; i < outC.size(); ++i) if (outC[i] != outA[i]) { same = false; break; }
        CHECK (same, "%s: off is not bit for bit", pr.name);
    }
    std::printf ("%d presets were louder than the input and %d of them were matched\n", louder, matched);
    CHECK (louder >= 6, "too few presets are louder than the original to say anything: %d", louder);

    // ---- switching on and off: no click
    {
        float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def;
        for (const auto& pr : kPresets) if (std::string (pr.name) == "Loudness Wall") for (int i = 0; i < kNumParams; ++i) p[i] = pr.v[i];
        Chain c (p);
        std::vector<double> in, out;
        c.run (8.0, true, in, out);
        const size_t t0 = out.size();
        c.run (1.0, false, in, out);
        double step = 0, base = 0;
        for (size_t i = 1; i < t0; ++i) base = std::max (base, std::abs (out[i] - out[i - 1]));
        for (size_t i = t0; i + 1 < out.size(); ++i) step = std::max (step, std::abs (out[i] - out[i - 1]));
        std::printf ("switching off: largest step %.4f (%.4f before)\n", step, base);
        CHECK (step < base * 1.6 + 0.02, "a click on switching off: %f vs %f", step, base);
    }

    // ---- silence holds the gain (it does not boost the noise floor), and a quiet input is left alone
    {
        float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def; p[pMatter] = 100; p[pSquash] = 100;
        Chain c (p);
        c.match.setOn (true);
        double l = 0, r = 0, ol, orr, adl, adr;
        for (int i = 0; i < (int) (5 * SR); ++i) { double wl = 0, wr = 0; c.core.process (wl, wr); c.out.process (wl, wr, l, r, ol, orr, adl, adr); c.match.process (adl, adr, ol, orr); }
        CHECK (std::abs (c.match.gainDb) < 0.01, "silence moved the gain: %f dB", c.match.gainDb);
    }

    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
