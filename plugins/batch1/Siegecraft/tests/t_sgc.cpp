// Offline test of the Siegecraft engine (no JUCE):
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch1/Siegecraft/Source plugins/batch1/Siegecraft/tests/t_sgc.cpp -o t_sgc && ./t_sgc
// Siegecraft makes no sounds of its own, so the test loads stand-in "user" sounds (decaying
// noise and tone bursts, different in each bank and slot). Renders every preset (Waves and
// Endless), each element of the host alone, and an empty engine (must be silent); checks NaN,
// levels, CPU and that a seed repeats.
#include "SiegecraftDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <vector>

using namespace sgc;
static const double SR = 48000.0;

// stand-in user sounds: a burst per slot, its length, pitch and decay depending on the bank
static void loadSounds (Dsp& d, bool all = true)
{
    auto& a = d.memAudio();
    auto& m = d.memMeta();
    const int cap = d.memSlotCap();
    sk::Rng r; r.seed (1234u);
    static const double lenS[kBanks] = { 0.5, 0.9, 0.3, 0.2, 1.6, 0.8, 0.7, 2.0, 2.5 };
    static const double tone[kBanks] = { 1800, 3200, 400, 120, 70, 300, 90, 140, 250 };
    for (int bk = 0; bk < kBanks; ++bk)
        for (int k = 0; k < kBankCount[bk]; ++k)
        {
            const int s = kBankFirst[bk] + k;
            if (! all) { m[(size_t) (s * 3)] = m[(size_t) (s * 3 + 1)] = m[(size_t) (s * 3 + 2)] = 0.0f; continue; }
            const int len = std::min (cap - 1, (int) ((lenS[bk] * (0.7 + 0.3 * k)) * SR));
            float pk = 0;
            for (int i = 0; i < len; ++i)
            {
                const double t = i / SR, f = tone[bk] * (1.0 + 0.3 * k);
                const double env = bk >= 5 && bk != 6 ? std::min (1.0, t / 0.08) * std::min (1.0, (len - i) / (0.1 * SR)) : std::exp (-t / (lenS[bk] * 0.25));
                const double x = (0.6 * r.bip() + std::sin (6.2831853 * f * t)) * env;
                a[(size_t) s * (size_t) cap + (size_t) i] = (float) x;
                pk = std::max (pk, (float) std::abs (x));
            }
            m[(size_t) (s * 3)] = (float) len; m[(size_t) (s * 3 + 1)] = pk; m[(size_t) (s * 3 + 2)] = 1.0f;
        }
}

struct Stats { double peak = 0, rms = 0, cpu = 0; bool bad = false; double hash = 0; std::vector<double> sec; };

static Stats render (std::vector<float> v, double seconds, unsigned seed = 7u, bool input = false, bool sounds = true)
{
    auto d = std::make_unique<Dsp>();
    d->prepare (SR);
    loadSounds (*d, sounds);
    d->regenerate (seed);
    d->setOutput (sk::OutMode::stereo, 0.0);
    d->setTransport (120.0, 0.0, true);
    Stats st;
    const long n = (long) (seconds * SR);
    double out[8], acc = 0, secAcc = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (long i = 0; i < n; ++i)
    {
        if ((i & 511) == 0) d->setParams (v.data());
        double x = 0.0;
        if (input && (i % 24000) < 400) x = std::sin (i * 0.3) * (1.0 - (i % 24000) / 400.0) * 0.8;
        d->process (x, x, out);
        for (int c = 0; c < 2; ++c)
        {
            if (! std::isfinite (out[c])) st.bad = true;
            st.peak = std::max (st.peak, std::abs (out[c]));
            acc += out[c] * out[c];
            secAcc += out[c] * out[c];
            st.hash += out[c] * (double) ((i % 97) + 1);
        }
        if ((i + 1) % (long) SR == 0) { st.sec.push_back (10.0 * std::log10 (secAcc / (2.0 * SR) + 1e-20)); secAcc = 0; }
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
    // each element alone (Endless, Fury 70), against the forged steel of the Shield Wall
    struct Solo { const char* name; std::vector<std::pair<int, float>> set; };
    const std::vector<std::pair<int, float>> none = { { pWall, 0 }, { pArchers, 0 }, { pCavalry, 0 }, { pSiege, 0 }, { pCries, 0 }, { pRoar, 0 }, { pDrums, 0 }, { pHorns, 0 },
                                                      { pFlow, 0 }, { pFury, 70 }, { pReverb, 0 } };
    const std::vector<Solo> solos = {
        { "wall (steel)",    { { pWall, 100 } } },
        { "wall + cries",    { { pWall, 100 }, { pCries, 100 } } },
        { "roar",            { { pRoar, 100 } } },
        { "drums",           { { pDrums, 100 } } },
        { "horns",           { { pHorns, 100 } } },
        { "archers",         { { pArchers, 100 } } },
        { "archers + cries", { { pArchers, 100 }, { pCries, 100 } } },
        { "cavalry",         { { pCavalry, 100 } } },
        { "siege",           { { pSiege, 100 } } },
    };
    std::printf ("%-18s %8s %8s %6s\n", "solo", "rms dB", "peak", "cpu%");
    for (auto& s : solos)
    {
        auto v = defaults();
        for (auto& p : none) v[(size_t) p.first] = p.second;
        for (auto& p : s.set) v[(size_t) p.first] = p.second;
        auto st = render (v, 30.0);
        std::printf ("%-18s %8.1f %8.3f %6.1f %s\n", s.name, st.rms, st.peak, st.cpu * 100.0, st.bad ? "NaN!" : "");
    }

    std::printf ("\n%-26s %6s %8s %8s %6s  per-10s dB (Waves arc)\n", "preset", "flow", "rms dB", "peak", "cpu%");
    for (auto& pr : presets())
    {
        auto v = defaults();
        for (auto& pv : pr.values) v[(size_t) pv.first] = pv.second;
        v[pCeiling] = 0.0f;
        auto st = render (v, 60.0, 7u, true);
        std::printf ("%-26s %6s %8.1f %8.3f %6.1f %s ", pr.name, v[pFlow] > 0.5f ? "waves" : "endls", st.rms, st.peak, st.cpu * 100.0, st.bad ? "NaN!" : "");
        for (size_t k = 0; k < st.sec.size(); k += 10) std::printf (" %5.0f", st.sec[k]);
        std::printf ("\n");
    }

    {
        auto v = defaults();
        const auto e = render (v, 20.0, 5u, false, false);
        std::printf ("\nno sounds loaded: peak %.6f %s\n", e.peak, e.peak < 1e-6 ? "(silent, as it must be)" : "NOT SILENT");
    }
    {   // listening: click a bank, play things, its empty slots fill, then it stops listening
        auto d = std::make_unique<Dsp>();
        d->prepare (SR); loadSounds (*d, false);
        auto v = defaults();
        d->setParams (v.data());
        d->command (cmdArm + bHoof);
        double out[8]; Dsp::View vw;
        for (long i = 0; i < (long) (8 * SR); ++i)
        {
            const long k = i % (long) (0.8 * SR);
            const double x = k < 4000 ? std::sin (k * 0.05) * std::exp (-k / 1200.0) * 0.7 : 0.0;
            d->process (x, x, out);
        }
        d->fillView (vw);
        int n = 0, other = 0;
        for (int sl = 0; sl < kSlots; ++sl) if (vw.slotLen[(size_t) sl] > 0.0f) { if (sl >= kBankFirst[bHoof] && sl < kBankFirst[bHoof] + kBankCount[bHoof]) ++n; else ++other; }
        std::printf ("\nlisten for Hooves: %d of %d slots filled, %d elsewhere, armed=%d (%s)\n", n, kBankCount[bHoof], other, vw.armed,
                     n == kBankCount[bHoof] && other == 0 && vw.armed < 0 ? "ok" : "WRONG");
    }
    auto v = defaults();
    const auto a = render (v, 20.0, 11u), b = render (v, 20.0, 11u), c = render (v, 20.0, 12u);
    std::printf ("\nseed repeats: %s, new seed differs: %s\n", a.hash == b.hash ? "yes" : "NO", a.hash != c.hash ? "yes" : "NO");
    for (int m = 1; m <= 3; ++m)
    {
        auto d = std::make_unique<Dsp>();
        d->prepare (SR); loadSounds (*d); d->regenerate (3u); d->setOutput ((sk::OutMode) m, 0.5);
        double out[8]; bool bad = false; double pk = 0;
        for (long i = 0; i < (long) (30 * SR); ++i)
        {
            if ((i & 511) == 0) d->setParams (v.data());
            d->process (0, 0, out);
            for (int ch = 0; ch < 8; ++ch) { if (! std::isfinite (out[ch])) bad = true; pk = std::max (pk, std::abs (out[ch])); }
        }
        std::printf ("out mode %d: peak %.3f %s\n", m, pk, bad ? "NaN!" : "ok");
    }
}
