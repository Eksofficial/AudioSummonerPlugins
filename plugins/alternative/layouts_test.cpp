// Channel layouts of the four per-channel engines (Exorcist, Herald, Masquerade, Coven), synthetic noise only.
// Build one engine at a time:  g++ -std=c++17 -O2 -DENG_EXO -I Common/Source/SummonerKit -I plugins/alternative/Exorcist/Source plugins/alternative/layouts_test.cpp
// (-DENG_HRL / -DENG_MUM / -DENG_COV with their Source folders; Masquerade's is retired/Masquerade/Source). Quad is L R Ls Rs: the kit gives it as 5.1 with the centre and LFE slots empty.
#if defined(ENG_EXO)
 #include "ExorcistDsp.h"
 using namespace exo;
#elif defined(ENG_HRL)
 #include "HeraldDsp.h"
 using namespace hrl;
#elif defined(ENG_MUM)
 #include "MasqueradeDsp.h"
 using namespace mum;
#else
 #include "CovenDsp.h"
 using namespace cov;
#endif
#include <cstdio>
#include <memory>
#include <random>
#include <vector>

#ifdef ENG_MUM
 #define SECONDS 12.0
#else
 #define SECONDS 4.0
#endif
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf ("FAIL %d: ", __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

struct Res { double rms[8] = {}; bool finite = true; };

// a voiced-ish noise burst train on the slots of 'mask' (kit order), through the engine like the kit does
static Res run (int mask, int numIn, bool tell, double sr = 48000.0, double seconds = SECONDS)
{
    auto dp = std::make_unique<Dsp>(); Dsp& d = *dp; d.prepare (sr);
    std::vector<float> p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    const int outCh = (mask & 0xC0) ? 8 : (mask & 0xFC) ? 6 : 2;
    d.setOutput (outCh >= 8 ? sk::OutMode::surround71 : outCh >= 6 ? sk::OutMode::surround51 : sk::OutMode::stereo, 0.0);
#ifdef ENG_MUM
    p[(size_t) pMode] = (float) kModeLive;
#endif
    d.setParams (p.data());
    if (tell) d.setLayoutMask (mask);
    std::mt19937 g (7); std::normal_distribution<double> nd (0.0, 1.0);
    Res r; const int n = (int) (seconds * sr); long long cnt = 0;
    for (int i = 0; i < n; ++i)
    {
        if (i % 4096 == 0) { d.setParams (p.data());
#ifdef ENG_HRL
            d.setPlayhead (i, true);
#endif
        }
        const double t = (double) i / sr, env = (std::fmod (t, 1.0) < 0.6) ? 0.15 : 0.002;
        double in[8] = {}, out[8] = {};
        for (int k = 0; k < 8; ++k) if (mask >> k & 1) in[k] = env * nd (g);
        d.processMulti (in, numIn, out);
        if (i > n / 2) { ++cnt; for (int k = 0; k < 8; ++k) { r.rms[k] += out[k] * out[k]; if (! std::isfinite (out[k])) r.finite = false; } }
    }
    for (auto& v : r.rms) v = std::sqrt (v / (double) cnt);
    return r;
}

int main()
{
    struct L { const char* name; int mask, numIn; };
    const L ls[] = { { "mono", 0x01, 1 }, { "stereo", 0x03, 2 }, { "quad", 0x33, 6 }, { "5.0", 0x37, 6 }, { "5.1", 0x3F, 6 }, { "7.1", 0xFF, 8 } };
    for (const auto& l : ls)
    {
        const Res r = run (l.mask, l.numIn, true);
        std::printf ("%-7s rms:", l.name); for (int k = 0; k < 8; ++k) std::printf (" %.4f", r.rms[k]); std::printf ("\n");
        CHECK (r.finite, "%s finite", l.name);
        for (int k = 0; k < 8; ++k)
        {
            const bool want = (l.mask >> k & 1) != 0;
            if (want && k != 3) CHECK (r.rms[k] > 1e-4, "%s: slot %d has signal", l.name, k);
            if (! want && ! (l.mask == 0x01 && k == 1)) CHECK (r.rms[k] < 1e-9, "%s: slot %d is silent (%.3g)", l.name, k, r.rms[k]);
        }
    }
    // the old way (never told): the same engine still works from numIn alone
    { const Res r = run (0x3F, 6, false); CHECK (r.finite && r.rms[2] > 1e-4, "untold 5.1 works"); }
    // quad, told: the pair levels match the same noise on stereo (the empty centre and LFE do not pull the detectors down)
    {
        const Res q = run (0x33, 6, true), s = run (0x03, 2, true);
        const double rq = q.rms[0], rs = s.rms[0];
        std::printf ("front-left rms: quad %.4f vs stereo %.4f\n", rq, rs);
        CHECK (rq > 0.25 * rs && rq < 4.0 * rs, "quad is processed like stereo (%.4f vs %.4f)", rq, rs);
    }
    std::printf (fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails ? 1 : 0;
}
