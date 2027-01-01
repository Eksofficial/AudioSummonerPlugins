// Every control, in every factory preset, on a stereo and on a 7.1 track: it changes the sound, or the window greys it (VaneWords.h, idle()).
// And the other way round: a greyed control really does nothing. Synthetic sound only.
// g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/console/Vane/Source plugins/console/Vane/tests/t_controls.cpp
#include "../Source/VaneDsp.h"
#include "../Source/VaneWords.h"
#include <atomic>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
using namespace vne;
static const double SR = 48000.0;

// 1 s (3 s where the Orbit wanders: its first step can take two) of plucks and noise, different on every speaker; a flight is fired at the start where the preset has one
static std::vector<float> render (const std::vector<float>& p, int n, bool fire)
{
    const int N = (int) (SR * (p[pPath] > 2.5f && p[pOrbit] > 0.0f ? 3.0 : 1.0));
    auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (p.data()); d->setTransport (120.0, 0.0, false);
    if (fire) d->command (1);
    std::vector<float> out ((size_t) (N * n)); unsigned s = 12345u;
    for (int i = 0; i < N; ++i)
    {
        double in[8] = {}, o[8] = {}; const double t = i / SR, env = 0.15 + std::exp (-6.0 * std::fmod (t, 0.25));
        for (int c = 0; c < n; ++c)
        {
            s = s * 1664525u + 1013904223u; const double noise = (double) (s >> 8) / 8388608.0 - 1.0;
            in[c] = env * (0.12 * std::sin (6.283185307 * (c == 3 ? 55.0 : 180.0 + 37.0 * c) * t) + 0.12 * noise);
        }
        d->processMulti (in, n, o);
        for (int c = 0; c < n; ++c) out[(size_t) (i * n + c)] = (float) o[c];
    }
    return out;
}
// the change beside the sound itself in dB, in the speaker it changes most
static double change (const std::vector<float>& a, const std::vector<float>& b, int n)
{
    double most = -200.0;
    for (int c = 0; c < n; ++c)
    {
        double da = 0.0, aa = 1.0e-9;
        for (size_t i = (size_t) c; i < a.size(); i += (size_t) n) { da += (double) (a[i] - b[i]) * (a[i] - b[i]); aa += (double) a[i] * a[i]; }
        most = std::max (most, 10.0 * std::log10 (da / aa + 1.0e-20));
    }
    return most;
}

int main()
{
    static const int all[] = { pKind, pMode, pCut, pReso, pDrive, pPhase, pOrbit, pRate, pDiv, pFrontBack, pLeftRight, pOrbAngle, pSync, pOrbHold, pLfe,      // MAIN
                               pS0, pS1, pS2, pS3, pS4, pS5, pS6, pS7, pMix, pOutput,
                               pResoFB, pPhaseSpread, pFolAmt, pFolAtk, pFolRel, pFolWho, pLfeFollow, pLfeMute, pPath,                                       // EXTRAS
                               pOcc, pOccSide, pOccWidth, pOccLeak, pFlyTime, pFlyDist, pFlyReach, pFlyDopp, pFlyAxis, pFlyPos };                            // GAME
    struct Job { std::string name; std::vector<float> v; int n; };
    std::vector<Job> jobs; std::vector<float> def (kNumParams); for (int i = 0; i < kNumParams; ++i) def[(size_t) i] = kParams[i].def;
    auto add = [&] (const std::string& nm, const std::vector<std::pair<int, float>>& set, int n) { auto v = def; for (auto& q : set) v[(size_t) q.first] = q.second; jobs.push_back ({ nm, v, n }); };
    for (const auto& pr : presets()) for (int n : { 2, 8 }) { auto v = def; for (const auto& kv : pr.values) v[(size_t) kv.first] = kv.second; jobs.push_back ({ pr.name, v, n }); }
    for (int k = 0; k < 4; ++k) for (int m = 0; m < 4; ++m) for (int n : { 1, 6 })
        add (std::string (kKindNames[k]) + " " + kModeNames[m], { { pKind, (float) k }, { pMode, (float) m }, { pOrbit, 2 }, { pFolAmt, 1 }, { pFolWho, (float) (m % 3) }, { pLfe, (float) (k % 2) }, { pStereo, (float) (m == 3) } }, n);

    std::atomic<size_t> next { 0 }; std::mutex mu; int dead = 0, wrong = 0, greyed = 0, tried = 0; double weakest = 200.0; std::string weakestIs;
    auto work = [&]
    {
        for (size_t j; (j = next++) < jobs.size();)
        {
            const Job& jb = jobs[j]; const bool flies = jb.v[pFly] > 0.5f && jb.v[pFlyAuto] > 0.5f;
            const auto base = render (jb.v, jb.n, flies);
            for (int p : all)
            {
                const bool flight = p == pFlyTime || p == pFlyDist || p == pFlyReach || p == pFlyDopp || p == pFlyAxis;
                auto from = jb.v; bool fire = flies; const std::vector<float>* b = &base; std::vector<float> own;
                if (flies && p >= pS0 && p <= pS7) { fire = false; own = render (from, jb.n, false); b = &own; }      // heard before and after the flight
                if (p == pLfeFollow) { from[pS3] = -2.0f; own = render (from, jb.n, fire); b = &own; }                   // the LFE on its own, or as the room
                if (flight && ! (jb.v[pFly] > 0.5f)) { if (j > 1) continue; from[pFly] = 1.0f; fire = true; own = render (from, jb.n, true); b = &own; }     // the next FIRE: once is enough
                const bool grey = idle (p, [&] (int i) { return from[(size_t) i]; }, jb.n);
                const auto& pi = kParams[p]; const float was = from[(size_t) p], span = pi.hi - pi.lo; double db = -200.0;
                std::vector<float> to;                                                                                // tried in turn until one is heard (a filter that is wide open only closes)
                if (pi.numChoices > 0) for (int c = 1; c < pi.numChoices; ++c) to.push_back ((float) (((int) (was + 0.5f) + c) % pi.numChoices));
                else if (span <= 1.0f) to = { was > 0.5f ? 0.0f : 1.0f };                                             // a switch
                else if (p == pCut) to = { 500.0f, 6000.0f };
                else { to = { pi.lo + 0.9f * span, pi.lo + 0.1f * span, pi.lo + 0.5f * span }; if (was > pi.lo + 0.5f * span) std::swap (to[0], to[1]); }
                for (float t : to) { auto v = from; v[(size_t) p] = t; db = std::max (db, change (*b, render (v, jb.n, fire), jb.n)); if (db > -30.0) break; }
                const std::lock_guard<std::mutex> lock (mu);
                ++tried;
                if (grey) { ++greyed; if (db > -80.0) { ++wrong; std::printf ("FAIL %s (%d channels): %s is greyed but changes the sound (%.0f dB)\n", jb.name.c_str(), jb.n, pi.name, db); } continue; }
                if (db < weakest) { weakest = db; weakestIs = jb.name + ", " + pi.name; }
                if (db < -40.0) { ++dead; std::printf ("FAIL %s (%d channels): %s does nothing (%.0f dB)\n", jb.name.c_str(), jb.n, pi.name, db); }
            }
        }
    };
    std::vector<std::thread> th; for (unsigned i = 0; i < std::max (2u, std::min (8u, std::thread::hardware_concurrency())); ++i) th.emplace_back (work);
    for (auto& t : th) t.join();
    std::printf ("%d turns in %d presets and settings: %d greyed, %d dead but not greyed, %d greyed but working. Smallest change: %.0f dB beside the sound (%s)\n",
                 tried, (int) jobs.size(), greyed, dead, wrong, weakest, weakestIs.c_str());
    // the words: every kind and mode has its own, and the vowels run from A to U
    int fails = dead + wrong;
    for (int k = 0; k < 4; ++k) for (int m = 1; m < 4; ++m) if (std::string (modeWord (k, m).big) == modeWord (k, m - 1).big) ++fails;
    if (vowelAt (80.0) != "A" || vowelAt (20000.0) != "U") { ++fails; std::printf ("FAIL the vowels\n"); }
    std::printf ("%d failed\n", fails);
    return fails == 0 ? 0 : 1;
}
