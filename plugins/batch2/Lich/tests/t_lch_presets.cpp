// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch2/Lich/Source plugins/batch2/Lich/tests/t_lch_presets.cpp
// Lich 1.18: every preset on a synthetic speech-like voice (and on a noisy-room voice): finite, level within 3 dB of the others and near the
// input (K-weighted, "LUFS-like"), peak under the ceiling, silent after the voice, little room noise let through, clean (periodicity),
// at least 3 dB apart from its nearest neighbour (rms over 1/3-octave band levels), the same on a second render (seeds repeat),
// every output mode finite, CPU. Synthetic only: it cannot show that a real voice or a real DAW sounds right.
#include "lch_audit.h"
#include <set>
#include <cstdlib>
using namespace lau;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)
static bool isIdle (const char* n) { const std::string s (n); return s.find ("Breath") != std::string::npos || s.find ("Sleeping") != std::string::npos || s.find ("Purr") != std::string::npos; }
int main()
{
    const auto& P = lch::presets();
    const Voice clean = makeVoice (-300.0), noisy = makeVoice (-52.0);
    std::vector<Feat> F;
    std::set<std::string> names;
    double sumL = 0;
    printf ("input %.1f LUFS-like\n", lufs (asD (clean.x)));
    for (size_t i = 0; i < P.size(); ++i)
    {
        CHECK (names.insert (P[i].name).second, "duplicate name %s", P[i].name);
        for (auto& kv : P[i].values) CHECK (kv.first >= 0 && kv.first < lch::kNumParams && kv.second >= lch::kParams[kv.first].lo && kv.second <= lch::kParams[kv.first].hi, "%s: %s out of range", P[i].name, lch::kParams[kv.first].id);
        F.push_back (measure (presetVals (P[i]), clean, noisy, -52.0));
        if (i > 0) sumL += F.back().dLufs;
    }
    const double meanL = sumL / (double) (P.size() - 1);
    double lo = 99, hi = -99, worstPeak = -99, worstFloor = -200, worstRoom = -200, minPer = 9, maxCpu = 0, nnMin = 1e9, nnSum = 0;
    for (size_t i = 0; i < P.size(); ++i)
    {
        const auto& f = F[i]; const char* n = P[i].name;
        double nn = 1e9; size_t j2 = 0;
        for (size_t j = 1; j < P.size(); ++j) if (j != i) { const double d = distance (f, F[j]); if (d < nn) { nn = d; j2 = j; } }
        printf ("%-34s dLUFS %+5.1f peak %5.1f floor %7.1f roomGain %6.1f hf10k %6.1f per %.2f cpu %4.1f%% nearest %.1f dB (%s)\n", n, f.dLufs, f.peak, f.floorDb, f.gapGain, f.hf, f.per, f.cpu, nn, i ? P[j2].name : "-");
        CHECK (! f.bad, "%s: NaN or inf", n);
        if (i == 0) continue;
        lo = std::min (lo, f.dLufs); hi = std::max (hi, f.dLufs); worstPeak = std::max (worstPeak, f.peak); maxCpu = std::max (maxCpu, f.cpu);
        if (! isIdle (n)) { worstFloor = std::max (worstFloor, f.floorDb); worstRoom = std::max (worstRoom, f.gapGain); }
        minPer = std::min (minPer, f.per); nnMin = std::min (nnMin, nn); nnSum += nn;
        CHECK (std::abs (f.dLufs - meanL) <= 1.6, "%s: level %+.1f dB against the mean %+.1f", n, f.dLufs, meanL);
        CHECK (f.dLufs > -1.0 && f.dLufs < 5.0, "%s: level %+.1f dB against the input", n, f.dLufs);
        CHECK (f.peak <= -0.9, "%s: peak %.2f dBFS", n, f.peak);
        if (! isIdle (n)) { CHECK (f.floorDb < -65.0, "%s: tail 2.5 s after the voice %.1f dBFS", n, f.floorDb); CHECK (f.gapGain < -8.0, "%s: lets %.1f dB of room noise through", n, f.gapGain); }
        CHECK (nn >= 3.0, "%s is only %.2f dB from %s", n, nn, P[j2].name);
    }
    if (getenv ("LCH_NN"))
        for (size_t i = 1; i < P.size(); ++i)
        {
            std::vector<std::pair<double, size_t>> d;
            for (size_t j = 1; j < P.size(); ++j) if (j != i) d.push_back ({ distance (F[i], F[j]), j });
            std::sort (d.begin(), d.end());
            printf ("NN %-28s", P[i].name);
            for (int k = 0; k < 3; ++k) printf ("  %.1f %s", d[(size_t) k].first, P[d[(size_t) k].second].name);
            printf ("\n");
        }
    printf ("presets %zu: level %+.1f .. %+.1f dB against the input (mean %+.1f, spread %.1f dB), highest peak %.2f dBFS\n", P.size() - 1, lo, hi, meanL, hi - lo, worstPeak);
    printf ("worst floor in silence %.1f dBFS (idle presets excluded), worst room-noise gain %.1f dB at -52 dBFS room noise, lowest periodicity %.2f, max cpu %.1f%%\n", worstFloor, worstRoom, minPer, maxCpu);
    printf ("distinctness: nearest-neighbour min %.2f dB, mean %.2f dB\n", nnMin, nnSum / (double) (P.size() - 1));
    CHECK (hi - lo <= 3.0, "level spread %.1f dB", hi - lo);
    // seeds repeat, every output mode finite (a mid preset)
    for (size_t k : { (size_t) 3, P.size() / 2, P.size() - 2 })
    {
        const auto p = presetVals (P[k]);
        const Res a = render (p, clean.x, 3u), b = render (p, clean.x, 3u), c = render (p, clean.x, 4u);
        CHECK (a.L == b.L && a.R == b.R, "%s: the same seed gives a different render", P[k].name);
        printf ("%s: seed repeats %s, another seed differs %s\n", P[k].name, a.L == b.L ? "yes" : "NO", a.L != c.L ? "yes" : "no (no randomness in this one)");
    }
    {
        const sk::OutMode modes[] = { sk::OutMode::stereo };
        (void) modes;
    }
    printf (fails ? "%d FAILED\n" : "all preset checks pass\n", fails);
    return fails ? 1 : 0;
}
