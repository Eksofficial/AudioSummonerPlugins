// Farcall 3.7: Match levels holds the output at the loudness of the input, and is out of the way when off.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Farcall/Source plugins/cantrips2/Farcall/tests/t_fcl_match.cpp
#include "FarcallDsp.h"
#include <cstdio>
#include <memory>
#include <vector>
using namespace fcl;
static int fails = 0;
static void check (bool ok, const char* s) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", s); if (! ok) ++fails; }
struct Out { double inDb, outDb, peak, tailGain, startDb; bool bad; };
static Out run (std::vector<std::pair<int, float>> set, double sr, sk::OutMode mode = sk::OutMode::stereo)
{
    auto d = std::make_unique<Dsp>(); d->prepare (sr); d->setOutput (mode, 0.0);
    float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
    v[pMotion] = 0; for (auto& c : set) v[c.first] = c.second;
    d->setParams (v);
    // speech-like: noise through a gentle roll-off, in bursts with pauses
    sk::Rng r; sk::Biquad lp; lp.lowpass (sr, 2500.0, 0.6);
    sk::Biquad hi[10], sh[10]; for (int i = 0; i < 10; ++i) { hi[i].highpass (sr, 60.0, 0.5); sh[i].highShelf (sr, 1500.0, 4.0); }
    double pi = 0, po = 0, ps = 0, psi = 0, pk = 0, o[8] = {}, g0 = 0; bool bad = false; const int N = (int) (12 * sr);
    for (int i = 0; i < N; ++i)
    {
        const double t = i / sr, x = std::fmod (t, 1.6) < 1.1 && t < 10.0 ? 0.35 * lp.process (r.bip()) * (0.6 + 0.4 * std::sin (t * 25.0)) : 0.0;
        for (auto& z : o) z = 0.0;
        d->process (x, x, o);
        const double a = sh[0].process (hi[0].process (x)); double e = 0.0;
        for (int c = 0; c < 8; ++c) { if (! std::isfinite (o[c])) bad = true; const double y = sh[c + 1].process (hi[c + 1].process (o[c])); e += y * y; pk = std::max (pk, std::abs (o[c])); }
        if (t > 3.0 && t < 10.0) { pi += 2.0 * a * a; po += e; }
        if (t > 0.2 && t < 1.1) { psi += 2.0 * a * a; ps += e; }
        if (i == (int) (10.2 * sr)) g0 = d->matchGainDb();
    }
    return { 10 * std::log10 (pi), 10 * std::log10 (po), pk, d->matchGainDb() - g0, 10 * std::log10 (ps / psi), bad };
}
int main()
{
    double worst = 0, worstOff = 0, worstStart = 0; bool bad = false; double tail = 0, pk = 0;
    for (double sr : { 48000.0, 96000.0 })
        for (const auto& p : presets())
        {
            if (sr > 50000.0 && (&p - presets().data()) % 6) continue;
            std::vector<std::pair<int, float>> s; for (const auto& c : p.values) if (c.first != pMotion) s.push_back ({ c.first, (float) c.second });
            s.push_back ({ pOutput, 0.0f }); s.push_back ({ pMakeup, 0.0f });
            auto off = run (s, sr); s.push_back ({ pMatch, 1.0f }); auto on = run (s, sr);
            const double e = on.outDb - on.inDb; bad |= on.bad || off.bad; tail = std::max (tail, std::abs (on.tailGain)); pk = std::max (pk, on.peak);
            worst = std::max (worst, std::abs (e)); worstOff = std::max (worstOff, std::abs (off.outDb - off.inDb)); worstStart = std::max (worstStart, std::abs (on.startDb));
            if (sr < 50000.0) std::printf ("%-28s off %6.1f dB   on %5.1f dB   first second %5.1f dB\n", p.name, off.outDb - off.inDb, e, on.startDb);
        }
    std::printf ("worst off %.1f, on %.2f, first second %.1f dB; gain moved %.2f dB in the silence\n", worstOff, worst, worstStart, tail);
    check (! bad && pk <= 1.0, "finite, under the ceiling");
    check (worst < 2.0, "every preset lands within 2 dB of the input's loudness");
    check (tail < 0.3, "silence and tails do not move it");
    auto a = run ({ { pDistance, 60 }, { pMatch, 1 } }, 48000), b = run ({ { pDistance, 60 }, { pMatch, 1 }, { pOutput, -6 } }, 48000);
    check (std::abs ((a.outDb - b.outDb) - 6.0) < 0.3, "Output still turns it down");
    auto c = run ({ { pDistance, 60 }, { pMatch, 1 } }, 48000, sk::OutMode::surround71);
    std::printf ("7.1: %.2f dB\n", c.outDb - c.inDb); check (std::abs (c.outDb - c.inDb) < 2.0 && ! c.bad, "7.1 lands there too");
    std::printf (fails ? "FAILED %d\n" : "ALL OK\n", fails); return fails ? 1 : 0;
}
