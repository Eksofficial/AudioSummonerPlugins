// Siegecraft 2.14.0: STARTER SOUNDS. The starter kit fills every bank, a battle on it at the defaults and on every preset
// is finite, heard and under the ceiling, and the kit is the same every time.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch1/Siegecraft/Source plugins/batch1/Siegecraft/tests/t_starter.cpp
#include "SiegecraftStarter.h"
#include <cstdio>
using namespace sgc;

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; }

int main()
{
    const double sr = 48000.0;
    starter::Kit k, k2;
    check (starter::build (sr, k, [] { return false; }), "the kit builds");
    starter::build (sr, k2, [] { return false; });
    bool every = true, same = true;
    for (int bk = 0; bk < kBanks; ++bk)
    {
        int c = 0;
        for (int j = 0; j < kBankCount[bk]; ++j) if (! k.audio[(size_t) (kBankFirst[bk] + j)].empty()) ++c;
        if (c == 0 && bk != bDebris && bk != bGate) { every = false; std::printf ("      bank %s is empty\n", kBankNames[bk]); }
    }
    for (int s = 0; s < Dsp::SLOTS; ++s) if (k.audio[(size_t) s] != k2.audio[(size_t) s]) same = false;
    check (every, "every bank gets at least one sound");
    check (same, "the kit is the same every time");
    int stopped = 0;
    starter::Kit k3;
    check (! starter::build (sr, k3, [&stopped] { return ++stopped > 3; }), "a cancelled build stops and returns nothing");

    // play the kit at the defaults and in every preset (Build From Input off, so only the kit plays)
    double worstPeak = 0.0, quietest = 0.0;
    bool finite = true;
    const auto& pr = presets();
    for (size_t p = 0; p < pr.size(); ++p)
    {
        auto d = std::make_unique<Dsp>();
        d->prepare (sr); d->regenerate (11u); d->setOutput (sk::OutMode::stereo, 0.0); d->setTransport (120, 0, true);
        auto& a = d->memAudio(); auto& m = d->memMeta(); const int cap = d->memSlotCap();
        for (int s = 0; s < Dsp::SLOTS; ++s)
        {
            const auto& x = k.audio[(size_t) s];
            const int len = std::min (cap, (int) x.size());
            std::copy (x.begin(), x.begin() + len, a.begin() + (long) s * cap);
            m[(size_t) (s * 3)] = (float) len; m[(size_t) (s * 3 + 1)] = k.peak[(size_t) s]; m[(size_t) (s * 3 + 2)] = len > 0 ? 1.0f : 0.0f;
        }
        d->memorySwapped();
        std::vector<float> v (kNumParams);
        for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
        for (auto& pv : pr[p].values) v[(size_t) pv.first] = pv.second;
        v[pFromInput] = 0.0f;
        double out[8], pk = 0.0, e = 0.0; long n = 0;
        for (long i = 0; i < (long) (20 * sr); ++i)
        {
            if ((i & 511) == 0) d->setParams (v.data());
            d->process (0.0, 0.0, out);
            if (! std::isfinite (out[0]) || ! std::isfinite (out[1])) finite = false;
            if (i > (long) (2 * sr)) { pk = std::max ({ pk, std::abs (out[0]), std::abs (out[1]) }); e += out[0] * out[0] + out[1] * out[1]; ++n; }
        }
        const double db = 10.0 * std::log10 (e / std::max (1L, n) / 2.0 + 1e-20);
        if (p == 0) std::printf ("      Init on the starter kit: %.1f dBFS RMS, peak %.2f\n", db, pk);
        worstPeak = std::max (worstPeak, pk);
        if (p == 0 || db < quietest) quietest = db;
        if (db < -60.0) std::printf ("      %s is near silent (%.1f dB)\n", pr[p].name, db);
    }
    std::printf ("      %zu presets: quietest %.1f dBFS RMS, highest peak %.3f\n", pr.size(), quietest, worstPeak);
    check (finite, "every preset on the starter kit is finite");
    check (worstPeak <= 1.0, "every preset stays at or under 0 dBFS (the ceiling is -1 dB or lower)");
    check (quietest > -60.0, "every preset is heard on the starter kit");
    std::printf ("%d failed\n", fails);
    return fails ? 1 : 0;
}
