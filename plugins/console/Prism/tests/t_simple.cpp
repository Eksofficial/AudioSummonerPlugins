// No dead control. For every factory preset: each of the simple page's five dials (PrismSimple.h), and each control of the two full pages that idle() does
// not grey, changes what comes out; and what idle() greys changes nothing. Then the same five dials drawn and with the stone, in time with the song,
// fused and frozen. Synthetic sounds only.
// g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/console/Prism/Source plugins/console/Prism/tests/t_simple.cpp
#include "../Source/PrismDsp.h"
#include "../Source/PrismPresets.h"
#include "../Source/PrismSimple.h"
#include <atomic>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
using namespace prm;
using V = std::vector<float>;
static const double SR = 48000.0;

// a struck note and noise, then as long as the pattern and one more round of it take; with freeze, Freeze goes on at 2 s and the dial is turned a moment later
static V render (V p, double secs, bool freeze, int turn = -1, float value = 0.0f)
{
    auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setOutput (OutMode::stereo, 0);
    p[pMix] = 100.0f; if (turn >= 0 && ! freeze) p[(size_t) turn] = value;
    const int n = (int) (secs * SR); V out ((size_t) n * 2); Roll r (11);
    for (int i = 0; i < n; ++i)
    {
        if (i % 256 == 0) { if (freeze && i >= (int) (2.0 * SR)) p[pHold] = 1.0f; if (freeze && turn >= 0 && i >= (int) (2.3 * SR)) p[(size_t) turn] = value; d->setParams (p.data()); }
        const double t = i / SR, at = std::fmod (t, 0.8), x = t > (freeze ? 3.4 : 0.7) ? 0.0 : std::exp (-9.0 * at) * (0.3 * std::sin (6.283185307 * (220.0 + 55.0 * (int) (t / 0.8)) * t) + 0.2 * r.bip());
        double o[8] = {}; d->process (x, x, o); out[(size_t) i * 2] = (float) o[0]; out[(size_t) i * 2 + 1] = (float) o[1];
    }
    return out;
}
static double change (const V& a, const V& b, size_t from = 0)          // beside the sound itself, in dB
{
    double da = 0.0, aa = 1.0e-20; for (size_t i = from; i < a.size(); ++i) { da += (double) (a[i] - b[i]) * (a[i] - b[i]); aa += (double) a[i] * a[i]; }
    return 10.0 * std::log10 (da / aa + 1.0e-20);
}
static std::vector<float> turns (int param, float was)                   // where to turn it: a quarter of the way up or down, or half down, or to another choice
{
    const auto& i = params()[param]; std::vector<float> to;
    if (i.numChoices > 0) { for (int k = 1; k < i.numChoices; ++k) for (float x : { was + (float) k, was - (float) k }) if (x >= 0.0f && x < (float) i.numChoices) to.push_back (x); return to; }
    if (i.hi - i.lo <= 1.0f) return { was > 0.5f ? 0.0f : 1.0f };
    if (param == pCount) { for (float x : { 12.0f, 8.0f, 4.0f, 2.0f, 1.0f }) if (x != was) to.push_back (x); return to; }
    const float span = (i.hi - i.lo) * (param == pPitch || param == pShards ? 0.15f : 0.25f);
    for (float x : { was + span, was - span, was - 2.0f * span }) { x = std::max (i.lo, std::min (i.hi, x)); if (std::abs (x - was) > 1.0e-3f) to.push_back (x); }
    return to;
}

struct Job { std::string what; V p; bool freeze; };
static std::mutex lock; static std::atomic<int> dead { 0 }, lively { 0 }, tried { 0 }; static double weakest = 0.0; static std::string weakestAt;
static void one (const Job& j)
{
    Pattern pt; Flight f; makePattern (j.p.data(), 120.0, 1, 0, pt, f); const double secs = j.freeze ? 5.0 : std::min (20.0, 1.2 + 1.7 * pt.period);
    const auto base = render (j.p, secs, j.freeze); const size_t from = j.freeze ? (size_t) (2.5 * SR) * 2 : 0;
    std::vector<std::pair<int, std::string>> list;
    for (int s = 0; s < kSimpleDials; ++s) { const auto d = simpleDial (s, j.p.data()); list.push_back ({ d.param, std::string ("simple page, ") + d.name }); }
    if (! j.freeze) for (int q : { (int) pGrid, (int) pTighten, (int) pTone, (int) pRepeat, (int) pPitchAmt, (int) pSet, (int) pFilter, (int) pReverse, (int) pGrain, (int) pWobble, (int) pWobRate, (int) pFeed, (int) pFbTone,
                                   (int) pShape, (int) pGravity, (int) pBounce, (int) pSize, (int) pHard, (int) pWalls, (int) pSkip, (int) pLaunch, (int) pShatter, (int) pPieces, (int) pScatter, (int) pShards, (int) pSurface, (int) pSurfAmt,
                                   (int) pSpread, (int) pRotate, (int) pDistance }) list.push_back ({ q, params()[q].name });
    for (auto& q : list)
    {
        const bool grey = idle (q.first, j.p.data()) || (q.first == simpleDial (3, j.p.data()).param && j.freeze), simple = q.second.find ("simple page") == 0; double best = -200.0; ++tried;
        for (float to : turns (q.first, j.p[(size_t) q.first])) { best = std::max (best, change (base, render (j.p, secs, j.freeze, q.first, to), from)); if (best > -30.0 || grey) break; }
        std::lock_guard<std::mutex> g (lock);
        if (q.first == pWalls && ! grey && best < -40.0) continue;              // (this throw never reaches a wall; another would)
        if ((! grey || (simple && ! j.freeze)) && best < -40.0) { ++dead; std::printf ("DEAD   %-26s %s (%.0f dB)\n", j.what.c_str(), q.second.c_str(), best); }
        else if (grey && best > -100.0) { ++lively; std::printf ("GREYED BUT WORKS  %-26s %s (%.0f dB)\n", j.what.c_str(), q.second.c_str(), best); }
        if (simple && ! grey && best < weakest) { weakest = best; weakestAt = j.what + ", " + q.second; }
    }
}
int main()
{
    std::vector<Job> jobs; V def (kNumParams); for (int i = 0; i < kNumParams; ++i) def[(size_t) i] = params()[i].def;
    // the fourth dial does not turn into the other one under the hand, or when what it shows is turned to zero
    {
        V v = def; v[pCount] = 4.0f; int wrong = 0;                                                // both at zero, few echoes: Feedback by itself
        wrong += simpleDial (3, v.data()).param != pFeedback;
        wrong += simpleDial (3, v.data(), staysOn (v.data(), pRepeat, false, false)).param != pRepeat;     // Repeat turned to zero and let go
        wrong += simpleDial (3, v.data(), staysOn (v.data(), pRepeat, false, true)).param != pFeedback;    // another preset, or the echoes moved on
        v[pRepeat] = 40.0f; wrong += simpleDial (3, v.data(), staysOn (v.data(), pFeedback, true, false)).param != pFeedback;   // Feedback held at zero while Repeat is up
        wrong += simpleDial (3, v.data(), staysOn (v.data(), pFeedback, false, false)).param != pRepeat;   // let go: whichever is up
        v[pCount] = 16.0f; v[pRepeat] = 0.0f; wrong += simpleDial (3, v.data(), staysOn (v.data(), pFeedback, false, false)).param != pFeedback;   // many echoes, Feedback turned to zero
        if (wrong) { std::printf ("FAILED: the fourth dial changed hands (%d)\n", wrong); return 1; }
    }
    for (const auto& pr : presets()) { V v = def; for (const auto& kv : pr.values) v[(size_t) kv.first] = kv.second; jobs.push_back ({ pr.name, v, false }); }
    const int nPresets = (int) jobs.size();
    for (int st : { 0, 1 }) for (int sy : { 0, 1 }) for (int fu : { 0, 1 }) for (bool fz : { false, true })
    {
        V v = def; v[pSource] = (float) st; v[pSync] = (float) sy; v[pTighten] = fu ? 100.0f : 0.0f;
        jobs.push_back ({ std::string (st ? "stone" : "drawn") + (sy ? ", in sync" : "") + (fu ? ", fused" : "") + (fz ? ", frozen" : ""), v, fz });
    }
    for (int c : { 1, 2, 4, 5 }) for (int st : { 0, 1 }) { V v = def; v[pCount] = (float) c; v[pSource] = (float) st; jobs.push_back ({ std::to_string (c) + (st ? " echoes, stone" : " echoes, drawn"), v, false }); }
    std::atomic<size_t> next { 0 }; std::vector<std::thread> ts;
    for (unsigned k = 0; k < std::max (1u, std::thread::hardware_concurrency() * 3 / 4); ++k) ts.emplace_back ([&] { for (size_t i; (i = next++) < jobs.size();) one (jobs[i]); });
    for (auto& t : ts) t.join();
    std::printf ("%d presets and %d states, %d controls tried: %d dead, %d greyed that work; the weakest simple dial changes the sound by %.0f dB (%s)\n", nPresets, (int) jobs.size() - nPresets, tried.load(), dead.load(), lively.load(), weakest, weakestAt.c_str());
    std::printf (dead + lively ? "FAILED\n" : "all ok\n"); return dead + lively ? 1 : 0;
}
