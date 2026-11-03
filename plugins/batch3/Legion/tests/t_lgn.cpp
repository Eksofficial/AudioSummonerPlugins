// Offline test of the Legion engine (no JUCE):
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch3/Legion/Source plugins/batch3/Legion/tests/t_lgn.cpp -o t_lgn && ./t_lgn
// Legion makes no sounds of its own, so the test loads stand-in "user" sounds (short
// noise/tone bursts per bank). Renders every preset, each mood and environment, band sizes,
// speeds, walking vs fighting, an empty engine (must be silent); NaN, levels, CPU, seeds
// repeat, all output modes.
#include "LegionDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <vector>

using namespace lgn;
static const double SR = 48000.0;

struct Stats { double peak = 0, rms = 0, cpu = 0, hash = 0; bool bad = false; };

static void loadSounds (Dsp& d, bool all = true)
{
    auto& a = d.memAudio();
    auto& m = d.memMeta();
    const int cap = d.memSlotCap();
    sk::Rng r; r.seed (4321u);
    static const double lenS[kBanks] = { 0.25, 0.9, 0.4, 1.2, 0.6, 2.2 };
    static const double tone[kBanks] = { 90, 2800, 1500, 220, 70, 150 };
    for (int bk = 0; bk < kBanks; ++bk)
        for (int k = 0; k < kBankCount[bk]; ++k)
        {
            const int s = kBankFirst[bk] + k;
            if (! all) { m[(size_t) (s * 3)] = m[(size_t) (s * 3 + 1)] = m[(size_t) (s * 3 + 2)] = 0.0f; continue; }
            const int len = std::min (cap - 1, (int) ((lenS[bk] * (0.75 + 0.15 * k)) * SR));
            float pk = 0;
            for (int i = 0; i < len; ++i)
            {
                const double t = i / SR, f = tone[bk] * (1.0 + 0.25 * k);
                const double env = bk == 3 || bk == 5 ? std::min (1.0, t / 0.05) * std::min (1.0, (len - i) / (0.1 * SR)) : std::exp (-t / (lenS[bk] * 0.25));
                const double x = (0.6 * r.bip() + std::sin (6.2831853 * f * t)) * env;
                a[(size_t) s * (size_t) cap + (size_t) i] = (float) x;
                pk = std::max (pk, (float) std::abs (x));
            }
            m[(size_t) (s * 3)] = (float) len; m[(size_t) (s * 3 + 1)] = pk; m[(size_t) (s * 3 + 2)] = 1.0f;
        }
}

static Stats render (std::vector<float> v, double seconds, unsigned seed = 7u, sk::OutMode m = sk::OutMode::stereo, bool sounds = true)
{
    auto d = std::make_unique<Dsp>();
    d->prepare (SR);
    loadSounds (*d, sounds);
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
        d->process (0.0, 0.0, out);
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
    struct Case { const char* name; std::vector<std::pair<int, float>> set; };
    std::vector<Case> cases = {
        { "default (60, grim, 100/min)", {} },
        { "1 soldier",                   { { pSize, 1 } } },
        { "8 soldiers",                  { { pSize, 8 } } },
        { "500 soldiers",                { { pSize, 500 } } },
        { "standing still (speed 0)",    { { pSpeed, 0 } } },
        { "running (180/min)",           { { pSpeed, 180 } } },
        { "fighting 100%",               { { pFight, 100 } } },
        { "fighting 50%, fierce",        { { pFight, 50 }, { pMood, mFierce } } },
        { "drums 100%",                  { { pDrums, 100 } } },
        { "horns 100% + charge",         { { pHorns, 100 }, { pCharge, 1 } } },
        { "voices 100%, triumphant",     { { pVoices, 100 }, { pMood, mTriumphant } } },
        { "step to tempo",               { { pSync, 1 } } },
        { "ragged 100%",                 { { pRagged, 100 } } },
        { "ragged 0%",                   { { pRagged, 0 } } },
        { "spread 200%",                 { { pSpread, 200 } } },
        { "weight -9",                   { { pWeight, -9 } } },
    };
    for (int m = 0; m < kMoodCount; ++m) { static char nm[kMoodCount][24]; std::snprintf (nm[m], 24, "mood %s", kMoods[m]); cases.push_back ({ nm[m], { { pMood, (float) m } } }); }
    for (int e = 0; e < kEnvCount; ++e) { static char nm[kEnvCount][32]; std::snprintf (nm[e], 32, "env %s", kEnvironments[e]); cases.push_back ({ nm[e], { { pEnvironment, (float) e } } }); }

    std::printf ("%-30s %8s %8s %6s\n", "case", "rms dB", "peak", "cpu%");
    for (auto& c : cases)
    {
        auto v = defaults();
        for (auto& p : c.set) v[(size_t) p.first] = p.second;
        auto st = render (v, 12.0);
        std::printf ("%-30s %8.1f %8.3f %6.1f %s\n", c.name, st.rms, st.peak, st.cpu * 100.0, st.bad ? "NaN!" : "");
    }

    std::printf ("\n%-26s %8s %8s %6s\n", "preset", "rms dB", "peak", "cpu%");
    for (auto& pr : presets())
    {
        auto v = defaults();
        for (auto& pv : pr.values) v[(size_t) pv.first] = pv.second;
        v[pCeiling] = 0.0f;
        auto st = render (v, 12.0);
        std::printf ("%-26s %8.1f %8.3f %6.1f %s\n", pr.name, st.rms, st.peak, st.cpu * 100.0, st.bad ? "NaN!" : "");
    }

    {
        const auto e = render (defaults(), 10.0, 5u, sk::OutMode::stereo, false);
        std::printf ("\nno sounds loaded: peak %.6f %s\n", e.peak, e.peak < 1e-6 ? "(silent, as it must be)" : "NOT SILENT");
    }
    {   // listening: click a bank, play things, its empty slots fill, then it stops listening
        auto d = std::make_unique<Dsp>();
        d->prepare (SR); loadSounds (*d, false);
        auto v = defaults();
        d->setParams (v.data());
        d->command (cmdArm + bGear);
        double out[8]; Dsp::View vw;
        for (long i = 0; i < (long) (8 * SR); ++i)
        {
            const long k = i % (long) (0.8 * SR);
            const double x = k < 4000 ? std::sin (k * 0.05) * std::exp (-k / 1200.0) * 0.7 : 0.0;
            d->process (x, x, out);
        }
        d->fillView (vw);
        int n = 0, other = 0;
        for (int sl = 0; sl < kSlots; ++sl) if (vw.slotLen[(size_t) sl] > 0.0f) { if (sl >= kBankFirst[bGear] && sl < kBankFirst[bGear] + kBankCount[bGear]) ++n; else ++other; }
        std::printf ("\nlisten for Gear: %d of %d slots filled, %d elsewhere, armed=%d (%s)\n", n, kBankCount[bGear], other, vw.armed,
                     n == kBankCount[bGear] && other == 0 && vw.armed < 0 ? "ok" : "WRONG");
    }
    auto v = defaults();
    v[pVoices] = 80; v[pMood] = mTriumphant; v[pRagged] = 60;
    const auto a = render (v, 8.0, 11u), b = render (v, 8.0, 11u), c = render (v, 8.0, 12u);
    std::printf ("seed repeats: %s, new seed differs: %s\n", a.hash == b.hash ? "yes" : "NO", a.hash != c.hash ? "yes" : "NO");
    for (int m = 1; m <= 3; ++m)
    {
        auto st = render (v, 8.0, 3u, (sk::OutMode) m);
        std::printf ("out mode %d: peak %.3f cpu %.1f%% %s\n", m, st.peak, st.cpu * 100.0, st.bad ? "NaN!" : "ok");
    }
}
