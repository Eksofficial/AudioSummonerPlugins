// No dead control that looks alive (1.23.0), and none greyed that works: for every factory preset, and for the plain start with each saturator, every control
// of MAIN and of EXTRAS (the stereo ones) is turned. One the window shows as live must change the sound; a greyed one must not. Synthetic sounds only.
// g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/console/Anvil/Source plugins/console/Anvil/tests/t_live.cpp
#include "../Source/AnvilDsp.h"
#include "../Source/AnvilLive.h"
#include <atomic>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
using namespace anv;
typedef std::vector<float> V;
static const double SR = 48000.0;
static constexpr int N = 28800;

// 0.6 s of hits with a low, two middle and a high part, over a quiet bed, with a gap of near silence; the sides differ a little
static const std::vector<double>& input()
{
    static const std::vector<double> x = []
    {
        std::vector<double> o ((size_t) N * 2); unsigned s = 12345u;
        for (int i = 0; i < N; ++i)
        {
            const double t = i / SR, u = std::fmod (t, 0.24), w = 6.283185307179586 * t;
            s = s * 1664525u + 1013904223u; const double nz = (double) (s >> 8) / 8388608.0 - 1.0;
            const double a = 0.55 * std::sin (w * 60.0) * std::exp (-9.0 * u) + 0.3 * std::sin (w * 400.0) * std::exp (-14.0 * u) + 0.25 * std::sin (w * 2200.0) * std::exp (-20.0 * u) + 0.22 * nz * std::exp (-16.0 * u);
            const double bed = 0.002 * (std::sin (w * 70.0) + std::sin (w * 350.0) + std::sin (w * 2500.0) + nz);
            o[(size_t) i * 2] = a + bed; o[(size_t) i * 2 + 1] = 0.7 * a + 0.05 * std::sin (w * 900.0) * std::exp (-3.0 * u) + bed;
        }
        return o;
    }();
    return x;
}
static std::vector<float> render (const V& v)
{
    auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (v.data());
    const auto& x = input(); std::vector<float> y ((size_t) N * 2); double o[8];
    for (int i = 0; i < N; ++i) { d->processMulti (&x[(size_t) i * 2], 2, o); y[(size_t) i * 2] = (float) o[0]; y[(size_t) i * 2 + 1] = (float) o[1]; }
    return y;
}
static double change (const std::vector<float>& a, const std::vector<float>& b)
{
    double da = 0.0, aa = 1.0e-20; for (size_t i = 0; i < a.size(); ++i) { const double e = (double) a[i] - b[i]; da += e * e; aa += (double) a[i] * a[i]; }
    return 10.0 * std::log10 (da / aa + 1.0e-20);
}
static double level (const std::vector<float>& a) { double e = 1.0e-20; for (float x : a) e += (double) x * x; return 10.0 * std::log10 (e); }
static float turned (int p, float was)
{
    const auto& k = kParams[p];
    if (p >= pType0 && p < pType0 + 4) return was == 4.0f ? 1.0f : 4.0f;
    if (k.numChoices > 0 || p == pOver || p == pDelta) return was > 0.5f ? 0.0f : 1.0f;
    if (p == pCeiling) return -12.0f;
    if (p == pFloor) return -32.0f;
    if (p == pStMode) return was > 0.5f ? 0.0f : 2.0f;
    const float mid = 0.5f * (k.lo + k.hi); return p >= pX1 && p <= pX3 ? was * (was < 1.5f * k.lo ? 1.6f : 0.65f) : (was < mid ? k.lo + 0.85f * (k.hi - k.lo) : k.lo + 0.15f * (k.hi - k.lo));
}

int main()
{
    std::vector<int> turn; for (int p = pAtk0; p <= pCeiling; ++p) turn.push_back (p);
    for (int p = pType0; p < pType0 + 4; ++p) turn.push_back (p);
    for (int p = pDepth0; p <= pStMode; ++p) turn.push_back (p);
    turn.push_back (pDrvAll); turn.push_back (pDelta);
    struct Case { std::string name; V v; }; std::vector<Case> cases;
    V def ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) def[(size_t) i] = kParams[i].def;
    for (const auto& pr : presets()) { V v = def; for (const auto& kv : pr.values) v[(size_t) kv.first] = kv.second; cases.push_back ({ pr.name, v }); }
    const int numPresets = (int) cases.size();
    for (int t = 0; t < kTypes; ++t) { V v = def; for (int b = 0; b < 4; ++b) { v[(size_t) (pType0 + b)] = (float) t; v[(size_t) (pDrv0 + b)] = 40; v[(size_t) (pAtk0 + b)] = 30; } cases.push_back ({ std::string ("all ") + kTypeNames[t], v }); }
    auto add = [&] (const char* n, std::initializer_list<std::pair<int, float>> s) { V v = cases[1].v; for (auto& q : s) v[(size_t) q.first] = q.second; cases.push_back ({ n, v }); };      // from Punch Drums
    add ("Mix 0", { { pMix, 0 } }); add ("Saturator Mix 0", { { pSatMix, 0 } }); add ("a band muted", { { pMute1, 1 } }); add ("Amount 0", { { pDepth2, 0 } }); add ("Mute all", { { pMute0, 1 }, { pMute1, 1 }, { pMute2, 1 }, { pMute3, 1 } });

    std::atomic<int> next { 0 }, dead { 0 }, wrong { 0 }, liveN { 0 }, greyN { 0 }; std::mutex m; double weakest = 0.0, loudestGrey = -200.0; std::string weakName;
    auto work = [&]
    {
        for (int c; (c = next++) < (int) cases.size();)
        {
            const auto& v = cases[(size_t) c].v; const auto base = render (v); const auto live = liveNow ([&] (int i) { return v[(size_t) i]; });
            for (const int p : turn)
            {
                V w = v; w[(size_t) p] = turned (p, v[(size_t) p]); const auto y = render (w); double db = change (base, y); const bool can = live.can (p);
                const std::lock_guard<std::mutex> g (m); const auto nm = cases[(size_t) c].name + ": " + kParams[p].name;
                if (can && p == pMix && db < -70.0) continue;           // Mix stays lit with nothing set (AnvilLive.h)
                if (can) { ++liveN; if (db < weakest) { weakest = db; weakName = nm; } if (db < (p == pOver ? -90.0 : -70.0)) { ++dead; std::printf ("FAIL %s looks live and does nothing (%.0f dB)\n", nm.c_str(), db); } }
                else
                {
                    ++greyN;
                    // a split between two bands that say nothing only turns the phase, and the saturator's place with no drive only moves the gain by a part of a millisecond: the level tells
                    if ((p >= pX1 && p <= pX3) || p == pSatPos) { if (std::abs (level (y) - level (base)) < 0.2) continue; }
                    loudestGrey = std::max (loudestGrey, db);
                    if (db > -90.0) { ++wrong; std::printf ("FAIL %s is greyed and changes the sound (%.0f dB)\n", nm.c_str(), db); }
                }
            }
        }
    };
    input(); std::vector<std::thread> th; for (int i = 0; i < 4; ++i) th.emplace_back (work); for (auto& t : th) t.join();
    std::printf ("%d presets and %d settings, %d controls each: %d live, %d greyed\n", numPresets, (int) cases.size() - numPresets, (int) turn.size(), liveN.load(), greyN.load());
    std::printf ("the smallest change a live control made: %.0f dB (%s); the largest a greyed one made: %.0f dB\n", weakest, weakName.c_str(), loudestGrey);
    std::printf ("%d dead, %d wrongly greyed\n", dead.load(), wrong.load()); return dead + wrong == 0 ? 0 : 1;
}
