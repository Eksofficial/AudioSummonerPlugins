// No dead control on the main page (ChantryUse.h): in every factory preset, and for each of the ten effects alone with each Move, a control the
// window shows as working changes what comes out, and one it greys changes nothing at all. Synthetic sounds only.
// g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/console/Chantry2/Source plugins/console/Chantry2/tests/t_use.cpp -o t && ./t
#include "ChantryDsp.h"
#include "ChantryDice.h"
#include "ChantryPresets.h"
#include "ChantryUse.h"
#include "TestSounds.h"
#include <atomic>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
using namespace chy;
static const double SR = 48000.0;
static std::vector<float> in;

static std::vector<float> render (const std::vector<float>& v)
{
    auto e = std::make_unique<Stage>(); e->prepare (SR); e->regenerate (1); e->setParams (v.data()); e->reset();
    const int N = (int) in.size() / 2; std::vector<float> o ((size_t) N * 2);
    for (int i = 0; i < N; ++i)
    {
        if (i % 512 == 0) e->setTransport (120.0, i / SR * 2.0, true);
        const double q[2] = { in[(size_t) i * 2], in[(size_t) i * 2 + 1] }; double y[8]; e->processMulti (q, 2, y);
        o[(size_t) i * 2] = (float) y[0]; o[(size_t) i * 2 + 1] = (float) y[1];
    }
    return o;
}
// how big the change is beside the sound itself, in dB (-200: none)
static double change (const std::vector<float>& a, const std::vector<float>& b) { double d = 0, r = 1e-20; for (size_t i = 0; i < a.size(); ++i) { d += ((double) a[i] - b[i]) * ((double) a[i] - b[i]); r += (double) a[i] * a[i]; } return 10.0 * std::log10 (d / r + 1.0e-20); }

static std::mutex mx; static int fails = 0, lives = 0, greys = 0; static double weakest[2] { 0.0, 0.0 }; static std::string weakName[2];   // the dials and choices of the main page; the Moves and EXTRAS
static void checkAll (const std::string& what, const std::vector<float>& v)
{
    const auto base = render (v); const auto u = use ([&] (int i) { return v[(size_t) i]; });
    auto turn = [&] (int prm, bool works, float to = -1.0f)
    {
        const auto& p = params()[prm]; auto w = v; const float was = v[(size_t) prm];
        if (to >= 0.0f) w[(size_t) prm] = to;
        else if (p.kind == 2) { const int n = p.numChoices, by = n > 5 ? 2 : 1; w[(size_t) prm] = was + by < n ? was + by : was - by; }
        else { const double t = dice::toTravel (p, was); w[(size_t) prm] = dice::fromTravel (p, t < 0.5 ? 0.9 : 0.1); }
        const double db = change (base, render (w));
        std::lock_guard<std::mutex> g (mx); ++(works ? lives : greys);
        const bool fx = prm >= pFx0 && prm < pFx0 + kNumFx * kFxParams; const int o = (prm - pFx0) % kFxParams;
        const int kind = prm >= pLowCut || (fx && o >= oMove) ? 1 : 0;      // a Move only holds an Amount back and EXTRAS only shapes what is added, so behind a small Amount they are small too
        if (works && db > -199.0 && db < weakest[kind]) { weakest[kind] = db; weakName[kind] = what + ", " + p.name; }
        if (works ? db < (kind == 0 ? -40.0 : -55.0) : db > -199.0) { ++fails; std::printf ("FAIL %s: %s is shown as %s, turning it changes %.0f dB\n", what.c_str(), p.name, works ? "working" : "greyed", db); }
    };
    turn (pLowCut, u.tone()); turn (pHighCut, u.tone()); turn (pDiffuse, u.anyPlays()); turn (pEarly, true); turn (pDuckRel, u.duckRelease());      // EXTRAS
    turn (pIntensity, u.intensity()); turn (pDuck, u.duck()); turn (pKey, u.key()); turn (pScale, u.scale()); turn (pBreath, u.breath());
    for (int k = 0; k < kPlaces; ++k)
    {
        const int f = u.fxAt (k); if (f < 0) continue;
        turn (fxParam (f, oAmount), u.amount (k));
        for (int o : { oA, oB }) turn (fxParam (f, o), u.plays (k));
        turn (fxParam (f, oMoveAmt), u.moves (k));
        for (int m = 0; m < 4; ++m)      // each other Move on its menu; with no effect before it, Answers is not offered and is shown as Follows
        {
            const int was = u.move (k); if (m == was) continue;
            const bool same = (! u.before (k) && m >= mFollows && was >= mFollows) || v[(size_t) fxParam (f, oMoveAmt)] <= 0.0f;      // (at 0 % no Move moves anything: the window beside the key says 0 %)
            turn (fxParam (f, oMove), u.plays (k) && ! same, (float) m);
        }
    }
}

int main()
{
    // 3 s: the voice, with the hits under it
    const auto s = tst::sounds (SR, 3.0); in = s[0]; for (size_t i = 0; i < in.size(); ++i) in[i] += 0.5f * s[1][i];
    std::vector<float> def ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) def[(size_t) i] = params()[i].def;
    std::vector<std::pair<std::string, std::vector<float>>> jobs;
    for (const auto& p : presets()) { const auto pv = sk::presetValues (p, params(), kNumParams); jobs.push_back ({ p.name, std::vector<float> (pv.begin(), pv.end()) }); }
    for (int f = 0; f < kNumFx; ++f) for (int m = 0; m < 4; ++m)
    {
        auto v = def; for (int k = 0; k < kPlaces; ++k) v[(size_t) (pPlace0 + k)] = 0.0f;
        v[pPlace0 + 1] = (float) (f + 1); v[(size_t) fxParam (f, oMove)] = (float) m; jobs.push_back ({ std::string (kFxNames[f]) + " alone, " + kMoveNames[m], v });
    }
    auto odd = [&] (const char* n, std::vector<std::pair<int, float>> set) { auto v = def; v[(size_t) fxParam (fChoir, oMove)] = mBreathes; v[(size_t) fxParam (fChoir, oB)] = 50.0f; v[pPlace0 + 2] = fStrings + 1; for (auto& q : set) v[(size_t) q.first] = q.second; jobs.push_back ({ n, v }); };
    odd ("Intensity at 0", { { pIntensity, 0.0f } });
    odd ("the Strings' Amount at 0", { { fxParam (fStrings, oAmount), 0.0f } });
    odd ("the Strings and the Choir off", { { pOn0 + 1, 0.0f }, { pOn0 + 2, 0.0f } });
    odd ("a journey on Play", { { pJMode, 1.0f }, { pJBars, 1.0f } });
    odd ("one voice in the Choir", { { fxParam (fChoir, oA), 1.0f } });
    odd ("the breath's amount at 0", { { fxParam (fChoir, oMoveAmt), 0.0f } });
    odd ("every place off", { { pOn0, 0.0f }, { pOn0 + 1, 0.0f }, { pOn0 + 2, 0.0f }, { pOn0 + 3, 0.0f } });
    std::atomic<size_t> next { 0 }; std::vector<std::thread> th;
    for (int t = 0; t < 4; ++t) th.emplace_back ([&] { for (size_t j; (j = next++) < jobs.size();) checkAll (jobs[j].first, jobs[j].second); });
    for (auto& t : th) t.join();
    std::printf ("%d presets and %d other settings: %d working controls and %d greyed ones turned\n", (int) presets().size(), (int) (jobs.size() - presets().size()), lives, greys);
    std::printf ("smallest change, beside the sound: %.0f dB for a main dial or choice (%s), %.0f dB for a Move or an EXTRAS control (%s)\n%d failed\n", weakest[0], weakName[0].c_str(), weakest[1], weakName[1].c_str(), fails);
    return fails == 0 ? 0 : 1;
}
