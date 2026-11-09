// Offline test for sk::Delta and its use in Sieve, Behemoth and Corruption.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips/Sieve/Source -I plugins/cantrips/Behemoth/Source \
//     -I plugins/cantrips2/Corruption/Source Common/Source/SummonerKit/tests/delta_test.cpp -o delta_test
// (the three engines share names, so each is included inside its own translation unit via -DWHICH=1|2|3)
#include "SkDelta.h"
#include <cstdio>
#include <cmath>
#include <random>
#if WHICH == 1
 #include "SieveDsp.h"
 namespace E = siv;
#elif WHICH == 2
 #include "BehemothDsp.h"
 namespace E = bhm;
#elif WHICH == 3
 #include "CorruptionDsp.h"
 namespace E = cor;
#endif

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; }

int main()
{
    const double sr = 48000.0;
#if WHICH == 0
    // the helper alone: a "plugin" that only delays by L (changes nothing) must give silence; one that adds 0.5x gives 0.5x
    for (int L : { 0, 1, 37, 4095 })
        for (double g : { 1.0, 0.5 })
        {
            sk::Delta d; d.prepare (sr); d.set (true);
            std::mt19937 rng (1); std::uniform_real_distribution<double> u (-1, 1);
            std::vector<double> x (48000);
            for (auto& v : x) v = u (rng);
            double worst = 0, worst2 = 0;
            for (int n = 0; n < 48000; ++n)
            {
                double wl = (n >= L ? x[(size_t) (n - L)] : 0.0) * g, wr = wl;
                d.process (x[(size_t) n], x[(size_t) n], L, g, wl, wr);
                if (n > 20000) worst = std::max (worst, std::abs (wl));
                (void) worst2;
            }
            check (worst < 1e-12, "delay-only plugin gives silence");
        }
    {   // 0.5x extra signal comes out as 0.5x
        sk::Delta d; d.prepare (sr); d.set (true);
        double worst = 0; std::vector<double> x (48000); std::mt19937 rng (2); std::uniform_real_distribution<double> u (-1, 1);
        for (auto& v : x) v = u (rng);
        for (int n = 0; n < 48000; ++n)
        {
            double wl = 1.5 * (n >= 10 ? x[(size_t) (n - 10)] : 0.0), wr = wl;
            d.process (x[(size_t) n], x[(size_t) n], 10, 1.0, wl, wr);
            if (n > 20000) worst = std::max (worst, std::abs (wl - 0.5 * x[(size_t) (n - 10)]));
        }
        check (worst < 1e-12, "a plugin that adds 0.5x gives exactly 0.5x");
    }
    return fails ? 1 : 0;
#else
    E::Dsp dsp; dsp.prepare (sr); dsp.setOutput (sk::OutMode::stereo, 0.0); dsp.reset();
    float v[E::kNumParams];
    for (int i = 0; i < E::kNumParams; ++i) v[i] = E::kParams[i].def;
    const int lat = dsp.getLatencySamples();
    std::printf ("latency %d samples\n", lat);
    std::mt19937 rng (7); std::uniform_real_distribution<double> u (-1, 1);
    const int N = (int) (sr * 6);
    std::vector<double> x (N);
    for (int n = 0; n < N; ++n) { const double t = n / sr; x[(size_t) n] = 0.3 * std::sin (6.2831853 * 220.0 * t * (1 + 0.05 * std::sin (t))) + 0.1 * u (rng); }
    double out[sk::MaxOut];
    for (int pass = 0; pass < 2; ++pass)   // pass 0: Delta off (normal), pass 1: Delta on
    {
        dsp.reset();
        v[E::pDelta] = pass ? 1.0f : 0.0f;
        double eWet = 0, eDry = 0, eDelta = 0; bool bad = false;
        for (int n = 0; n < N; ++n)
        {
            if (n % 64 == 0) dsp.setParams (v);
            dsp.process (x[(size_t) n], x[(size_t) n], out);
            if (! std::isfinite (out[0]) || ! std::isfinite (out[1])) bad = true;
            if (n > N / 2) { (pass ? eDelta : eWet) += out[0] * out[0]; eDry += x[(size_t) n] * x[(size_t) n]; }
        }
        std::printf ("pass %d: rms out %.4f (dry %.4f)\n", pass, std::sqrt ((pass ? eDelta : eWet) / (N / 2)), std::sqrt (eDry / (N / 2)));
        check (! bad, pass ? "delta on: finite" : "delta off: finite");
    }
    // neutral settings: delta should be much quieter than the input
    #if WHICH == 1
    v[E::pClean] = 0; v[E::pPunch] = 0; v[E::pPresence] = 0; v[E::pHeat] = 0; v[E::pMonoBelow] = 0; v[E::pNarrow] = 0; v[E::pMatch] = 0;
    #elif WHICH == 2
    v[E::pWeight] = 0; v[E::pSub] = 0; v[E::pDeep] = 0; v[E::pUp] = 0; v[E::pBite] = 0; v[E::pGrit] = 0;
    #elif WHICH == 3
    v[E::pCorruption] = 0; v[E::pBleed] = 100;
    #endif
    dsp.reset(); v[E::pDelta] = 1.0f;
    double eD = 0, eX = 0;
    for (int n = 0; n < N; ++n)
    {
        if (n % 64 == 0) dsp.setParams (v);
        dsp.process (x[(size_t) n], x[(size_t) n], out);
        if (n > N / 2) { eD += out[0] * out[0]; eX += x[(size_t) n] * x[(size_t) n]; }
    }
    const double ratioDb = 10 * std::log10 (eD / eX + 1e-30);
    std::printf ("neutral settings: delta is %.1f dB relative to the input\n", ratioDb);
    check (ratioDb < -20.0, "neutral settings give a delta at least 20 dB below the input (Corruption keeps a little of its own DC filtering and pan law)");
    return fails ? 1 : 0;
#endif
}
