// Offline test of the Legion engine (no JUCE):
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch3/Legion/Source plugins/batch3/Legion/tests/t_lgn.cpp -o t_lgn && ./t_lgn
// Every preset on a footstep every 0.5 s, Keep Marching with no input and from one hit,
// the battle cry, Answer; NaN, levels, CPU, seeds repeat, all output modes.
#include "LegionDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <vector>

using namespace lgn;
static const double SR = 48000.0;
enum Input { none, steps, oneHit };

struct Stats { double peak = 0, rms = 0, cpu = 0, hash = 0; bool bad = false; };

static double footstep (long i)
{
    const long k = i % 24000;
    if (k > 6000) return 0.0;
    const double t = k / SR;
    return (std::sin (6.2831853 * 80.0 * t) * std::exp (-t / 0.05) + 0.4 * std::sin (k * 1.7) * std::exp (-t / 0.01)) * 0.6;
}

static Stats render (std::vector<float> v, double seconds, Input in, unsigned seed = 7u, sk::OutMode m = sk::OutMode::stereo)
{
    auto d = std::make_unique<Dsp>();
    d->prepare (SR);
    d->regenerate (seed);
    d->reset();
    d->setOutput (m, 0.5);
    d->setTransport (120.0, 0.0, true);
    Stats st;
    const long n = (long) (seconds * SR);
    double out[8], acc = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (long i = 0; i < n; ++i)
    {
        if ((i & 511) == 0) d->setParams (v.data());
        double x = 0.0;
        if (in == steps) x = footstep (i);
        else if (in == oneHit && i < 6000) x = footstep (i) * 1.3;
        d->process (x, x, out);
        for (int c = 0; c < 8; ++c)
        {
            if (! std::isfinite (out[c])) st.bad = true;
            st.peak = std::max (st.peak, std::abs (out[c]));
            if (c < 2) { acc += out[c] * out[c]; st.hash += out[c] * (double) ((i % 89) + 1); }
        }
    }
    st.cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / seconds;
    st.rms = 10.0 * std::log10 (acc / (2.0 * n) + 1e-20);
    return st;
}

static std::vector<float> defaults()
{
    std::vector<float> v (kNumParams);
    for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
    v[pCeiling] = 0.0f;
    return v;
}

int main()
{
    struct Case { const char* name; Input in; std::vector<std::pair<int, float>> set; };
    const std::vector<Case> cases = {
        { "steps (Init)",            steps,  {} },
        { "steps, chaos 100",        steps,  { { pChaos, 100 } } },
        { "march steady, no input",  none,   { { pMarch, 1 } } },
        { "march L-R from one hit",  oneHit, { { pMarch, 2 } } },
        { "march double",            none,   { { pMarch, 3 } } },
        { "march halt + cry Ha",     none,   { { pMarch, 4 }, { pCry, 80 }, { pCryVoice, 1 } } },
        { "march shout (Hu)",        none,   { { pMarch, 5 } } },
        { "steps + cry Roar 100",    steps,  { { pCry, 100 }, { pCryVoice, 2 } } },
        { "steps + cry Howl 100",    steps,  { { pCry, 100 }, { pCryVoice, 3 } } },
        { "steps + cry Grunt 100",   steps,  { { pCry, 100 }, { pCryVoice, 4 } } },
        { "steps, answer 1.5 s",     steps,  { { pAnswer, 1500 } } },
        { "steps, answer 4 s, sync", steps,  { { pAnswer, 4000 }, { pSync, 1 } } },
        { "32 ranks, shout, weight -9", none, { { pRanks, 32 }, { pMarch, 5 }, { pWeight, -9 } } },
    };
    std::printf ("%-30s %8s %8s %6s\n", "case", "rms dB", "peak", "cpu%");
    for (auto& c : cases)
    {
        auto v = defaults();
        for (auto& p : c.set) v[(size_t) p.first] = p.second;
        auto st = render (v, 20.0, c.in);
        std::printf ("%-30s %8.1f %8.3f %6.1f %s\n", c.name, st.rms, st.peak, st.cpu * 100.0, st.bad ? "NaN!" : "");
    }

    std::printf ("\n%-24s %8s %8s %6s\n", "preset", "rms dB", "peak", "cpu%");
    for (auto& pr : presets())
    {
        auto v = defaults();
        for (auto& pv : pr.values) v[(size_t) pv.first] = pv.second;
        v[pCeiling] = 0.0f;
        auto st = render (v, 12.0, steps);
        std::printf ("%-24s %8.1f %8.3f %6.1f %s\n", pr.name, st.rms, st.peak, st.cpu * 100.0, st.bad ? "NaN!" : "");
    }

    auto v = defaults();
    v[pMarch] = 5; v[pChaos] = 60;
    const auto a = render (v, 8.0, steps, 11u), b = render (v, 8.0, steps, 11u), c = render (v, 8.0, steps, 12u);
    std::printf ("\nseed repeats: %s, new seed differs: %s\n", a.hash == b.hash ? "yes" : "NO", a.hash != c.hash ? "yes" : "NO");
    for (int m = 1; m <= 3; ++m)
    {
        auto st = render (v, 8.0, steps, 3u, (sk::OutMode) m);
        std::printf ("out mode %d: peak %.3f cpu %.1f%% %s\n", m, st.peak, st.cpu * 100.0, st.bad ? "NaN!" : "ok");
    }
}
