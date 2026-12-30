// Chantry 2 engine test (synthetic sound).
// g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/console/Chantry2/Source plugins/console/Chantry2/tests/t_chantry2.cpp -o t && ./t
#include "ChantryDsp.h"
#include "ChantryDice.h"
#include "SkPairMulti.h"
#include "TestSounds.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <atomic>
using namespace chy; using Eng = Stage;
static int fails = 0; static std::mutex mx;
static void check (bool ok, const std::string& w) { std::lock_guard<std::mutex> g (mx); std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w.c_str()); if (! ok) ++fails; }
struct Set { float v[kNumParams]; Set() { for (int i = 0; i < kNumParams; ++i) v[i] = params()[i].def; } float& operator[] (int i) { return v[i]; } void only (int f, float amt) { for (int k = 0; k < 4; ++k) v[k] = 0; v[0] = (float) (f + 1); v[fxParam (f, oAmount)] = amt; } };
using Hook = std::function<bool (Set&, int)>;       // called every 64 samples; true = the settings changed
static std::vector<double> render (Set s, const std::vector<float>& x, double sr, Hook h = {}, int n = 2, unsigned seed = 1, double tail = 0.0)
{
    auto e = std::make_unique<Eng>(); e->prepare (sr); e->regenerate (seed); e->setParams (s.v); e->reset();
    const int N = (int) x.size() / 2, T = N + (int) (tail * sr); std::vector<double> o ((size_t) T * 2); double in[8], y[8];
    for (int i = 0; i < T; ++i)
    {
        if (i % 64 == 0) { if (h && h (s, i)) e->setParams (s.v); if (i % 512 == 0) e->setTransport (120.0, i / sr * 2.0, true); }
        for (int c = 0; c < 8; ++c) in[c] = i < N && c < n ? x[(size_t) (2 * i + (c & 1))] : 0.0;
        if (n <= 2) { double t[8]; e->processMulti (in, 2, t); y[0] = t[0]; y[1] = t[1]; } else e->processMulti (in, n, y);
        o[(size_t) i * 2] = y[0]; o[(size_t) i * 2 + 1] = y[1];
    }
    return o;
}
// the sharpest corner in a run: the largest third difference (a click is far above what the settled sound makes)
static double corner (const std::vector<double>& o, size_t a, size_t b) { double m = 0; for (size_t i = std::max<size_t> (a, 3) * 2; i < b * 2; ++i) m = std::max (m, std::abs (o[i] - 3 * o[i - 2] + 3 * o[i - 4] - o[i - 6])); return m; }
int main()
{
    const double SR = 48000.0; const auto snd = tst::sounds (SR, 3.0); std::vector<std::function<void()>> jobs;
    // a smooth tone for the click tests
    std::vector<float> tone ((size_t) (3.0 * SR) * 2); for (size_t i = 0; i < tone.size() / 2; ++i) tone[2 * i] = tone[2 * i + 1] = (float) (0.2 * std::sin (sk::twoPi * 220.0 * i / SR) + 0.1 * std::sin (sk::twoPi * 330.0 * i / SR));

    jobs.push_back ([&] { bool ok = true; for (int m = 0; m < 5; ++m) for (int c = 0; c < 3; ++c) { Set s; if (c == 0) s[pIntensity] = 0; if (c == 1) for (int f = 0; f < kNumFx; ++f) s[fxParam (f, oAmount)] = 0; if (c == 2) for (int k = 0; k < 4; ++k) s[pOn0 + k] = 0;
            const auto o = render (s, snd[(size_t) m], SR); for (size_t i = 72 * 2; i < o.size(); ++i) if (std::abs (o[i] - snd[(size_t) m][i - 144]) > 1.0e-7) ok = false; } check (ok, "Intensity 0, Amounts 0 and every place off give the input back, 72 samples late"); });
    for (int f = 0; f < kNumFx; ++f) jobs.push_back ([&, f]
    {
        // each effect: heard at every step up, more each time; mono, stereo, finite; dies away
        double prev = 0.0; bool rises = true, fin = true; double d[4];
        for (int q = 0; q < 4; ++q) { double tot = 0.0; for (int m = 0; m < 5; ++m) { Set s; s.only (f, 25.0f * (q + 1)); s[pCeiling] = 0; const auto& x = snd[(size_t) m]; const auto o = render (s, x, SR); double e = 0, r = 0; for (size_t i = 144; i < o.size(); ++i) { if (! std::isfinite (o[i])) fin = false; const double z = o[i] - x[i - 144]; e += z * z; r += (double) x[i - 144] * x[i - 144]; } tot += std::sqrt (e / r) / 5.0; } d[q] = tot; if (tot < prev * 1.02) rises = false; prev = tot; }
        char b[200]; std::snprintf (b, sizeof b, "%s: finite, and changes more at every quarter (%.2f %.2f %.2f %.2f of the sound)", kFxNames[f], d[0], d[1], d[2], d[3]); check (fin && rises, b);
        Set s; s.only (f, 100); s[fxParam (fReverb, oA)] = 3; s[fxParam (fEcho, oB)] = 100; s[fxParam (fSweep, oB)] = 100; s[fxParam (fStrings, oA)] = 8; const auto o = render (s, snd[1], SR, {}, 2, 1, 40.0); double e = 0; for (size_t i = o.size() - 48000; i < o.size(); ++i) e = std::max (e, std::abs (o[i])); check (e < 1.0e-3, std::string (kFxNames[f]) + ": dies away after the sound stops");
    });
    // clicks: against the settled sound of the same effects
    auto click = [&] (const char* nm, std::function<void (Set&)> init, Hook h, double lim)
    { jobs.push_back ([&, nm, init, h, lim] { Set s; init (s); const auto a = render (s, tone, SR, h), b = render (s, tone, SR); Set z = s; h (z, 72000); const auto c = render (z, tone, SR); const double w = std::max ({ corner (b, 48000, 140000), corner (c, 48000, 140000), 2.0e-4 }), g = corner (a, 48000, 140000); char t[200]; std::snprintf (t, sizeof t, "no click: %s (x%.1f of the settled sound)", nm, g / w); check (g < lim * w, t); }); };
    auto quiet = [] (Set& s) { s[pPlace0] = fChoir + 1; s[pPlace0 + 1] = fEcho + 1; s[pPlace0 + 2] = fReverb + 1; s[pPlace0 + 3] = 0; };
    click ("two places swapped", quiet, [] (Set& s, int i) { if (i != 72000) return false; std::swap (s[pPlace0], s[pPlace0 + 2]); return true; }, 3.0);
    click ("a place switched off", quiet, [] (Set& s, int i) { if (i != 72000) return false; s[pOn0 + 1] = 0; return true; }, 3.0);
    click ("another effect in a place", quiet, [] (Set& s, int i) { if (i != 72000) return false; s[pPlace0 + 1] = fShimmer + 1; return true; }, 3.0);
    for (int f = 0; f < kNumFx; ++f) if (f != fStutter && f != fGrains && f != fDirt) { static std::vector<std::string> keep (kNumFx); keep[(size_t) f] = std::string (kFxNames[f]) + " Amount jumps 0 to 100"; click (keep[(size_t) f].c_str(), [f] (Set& s) { s.only (f, 0); }, [f] (Set& s, int i) { if (i != 72000) return false; s[fxParam (f, oAmount)] = 100; return true; }, 3.0); }
    click ("Intensity jumps 100 to 0", quiet, [] (Set& s, int i) { if (i != 72000) return false; s[pIntensity] = 0; return true; }, 3.0);
    click ("Filter kind and cutoff change", [] (Set& s) { s.only (fFilter, 80); }, [] (Set& s, int i) { if (i != 72000) return false; s[fxParam (fFilter, oB)] = 1; s[fxParam (fFilter, oA)] = 3000; return true; }, 3.0);
    jobs.push_back ([&] { Set s; const auto a = render (s, snd[0], SR, {}, 2, 5), b = render (s, snd[0], SR, {}, 2, 5), c = render (s, snd[0], SR, {}, 2, 6); check (a == b, "the same seed gives the same sound"); check (a != c, "another seed gives another"); });
    jobs.push_back ([&] { Set s; s[pDuck] = 100; const auto a = render (s, snd[0], SR, {}, 2, 1, 1.0); Set z; const auto b = render (z, snd[0], SR, {}, 2, 1, 1.0); double ea = 0, eb = 0, ta = 0, tb = 0; for (size_t i = 0; i < a.size(); ++i) { const double x = i >= 144 && i - 144 < snd[0].size() ? snd[0][i - 144] : 0; if (i < snd[0].size()) { ea += (a[i] - x) * (a[i] - x); eb += (b[i] - x) * (b[i] - x); } else if (i > snd[0].size() + 48000) /* half a second later */ { ta += a[i] * a[i]; tb += b[i] * b[i]; } } std::printf ("     duck: effects %.2f of before while it plays, tail %.2f\n", ea / eb, ta / tb); check (ea < 0.4 * eb && ta > 0.8 * tb, "Duck keeps the effects down while the voice plays and lets the tail up after it"); });
    jobs.push_back ([&] { Set s; const auto x = snd[1]; auto e = std::make_unique<Eng>(); e->prepare (SR); e->setParams (s.v); e->reset(); double in[8], y[8], lf = 0, md = 0, m2 = 0; std::vector<double> L; for (size_t i = 0; i < x.size() / 2; ++i) { for (int c = 0; c < 8; ++c) in[c] = x[2 * i]; e->processMulti (in, 8, y); L.push_back (x[2 * i]); if (i >= 72) lf = std::max (lf, std::abs (y[3] - L[i - 72])); md = std::max (md, std::abs (y[6])); m2 = std::max (m2, std::abs (y[2])); } check (lf < 1.0e-7 && md > 0.05 && m2 > 0.05, "7.1: every pair is worked, the LFE passes in line"); });
    // 200 rolls of the dice, over the rates and layouts
    static double cpu[200], lv[200];
    for (int j = 0; j < 8; ++j) jobs.push_back ([&, j] { static const double rates[3] = { 44100, 48000, 96000 }; bool ok = true, ceil = true;
        for (int r = j; r < 200; r += 8) { Set s, z; roll ((unsigned) r + 1, s.v, z.v); for (int f = 0; f < kNumFx; ++f) if (z[fxParam (f, oAmount)] < 0) ok = false; const double sr = rates[r % 3]; const auto& x = snd[(size_t) (r % 5)]; std::vector<float> y (x.begin(), x.begin() + 96000 * 2); const auto t0 = std::chrono::steady_clock::now(); const auto o = render (z, y, sr, {}, 2, (unsigned) r); cpu[r] = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / (96000 / sr) * 100.0; double e = 0, q = 0; for (double v : o) { if (! std::isfinite (v)) ok = false; if (std::abs (v) > 0.8915) ceil = false; e += v * v; } for (float v : y) q += v * v; lv[r] = 10 * std::log10 (e / q + 1e-12); }
        check (ok, "dice: 25 rolls finite"); check (ceil, "dice: 25 rolls under the ceiling"); });
    jobs.push_back ([&] { bool rep = true, lock = true, near = true; for (unsigned r = 1; r < 400; ++r) { Set s, a, b, n; s[pLock0 + 2] = 1; roll (r, s.v, a.v); roll (r, s.v, b.v); if (std::memcmp (a.v, b.v, sizeof a.v)) rep = false; if (a[pPlace0 + 2] != s[pPlace0 + 2] || a[fxParam (fEcho, oAmount)] != s[fxParam (fEcho, oAmount)]) lock = false; nudge (r, a.v, n.v); for (int k = 0; k < 4; ++k) if (n[k] != a[k]) near = false; for (int f = 0; f < kNumFx; ++f) if (std::abs (n[fxParam (f, oAmount)] - a[fxParam (f, oAmount)]) > 11) near = false;
            for (int i = 0; i < kNumParams; ++i) for (float v : { a[i], n[i] }) if (v < params()[i].lo - 1e-4f || v > params()[i].hi + 1e-4f) rep = false; } check (rep, "dice: the same number gives the same roll, all in range"); check (lock, "dice: a locked place stays"); check (near, "dice: Nudge keeps the effects and stays close"); });
    // EXTRAS and GAME
    auto diff = [] (const std::vector<double>& a, const std::vector<double>& b) { double e = 0, r = 0; for (size_t i = 0; i < a.size(); ++i) { e += (a[i] - b[i]) * (a[i] - b[i]); r += b[i] * b[i]; } return std::sqrt (e / (r + 1e-20)); };
    jobs.push_back ([&] { Set s; const auto a = render (s, snd[0], SR); for (int p : { (int) pLowCut, (int) pHighCut, (int) pEarly, (int) pDiffuse, (int) pCrowd })
        { Set z; z[p] = p == pLowCut ? 800.0f : (p == pHighCut ? 2000.0f : (p == pCrowd ? 8.0f : 80.0f)); const auto o = render (z, snd[0], SR); bool fin = true; for (double v : o) if (! std::isfinite (v) || std::abs (v) > 0.8915) fin = false; char t[120]; std::snprintf (t, sizeof t, "%s is heard, finite and under the ceiling (%.2f of the sound)", params()[p].name, diff (o, a)); check (fin && diff (o, a) > 0.02, t); }
        Set m; m[pMenace] = 100; m[pJFrom] = 70; m[pCrowdDetune] = 100; check (render (m, snd[0], SR) == a, "Menace, the journey's ends and the crowd's settings do nothing while Crowd is 0 and the journey is Manual");
        Set c; c[pCrowd] = 8; Set d = c; d[pMenace] = 90; check (diff (render (d, snd[0], SR), render (c, snd[0], SR)) > 0.02, "Menace changes the crowd");
        Set z; z[pIntensity] = 0; z[pLowCut] = 900; z[pHighCut] = 1500; z[pDiffuse] = 100; const auto o = render (z, snd[0], SR); bool ok = true; for (size_t i = 144; i < o.size(); ++i) if (std::abs (o[i] - snd[0][i - 144]) > 1.0e-6) ok = false; check (ok, "the tone and diffusion never touch the dry sound"); });
    jobs.push_back ([&] { auto near = [&] (const std::vector<double>& a, const std::vector<double>& b) { double e = 0, r = 0; for (size_t i = 2 * 48000; i < a.size(); ++i) { e += (a[i] - b[i]) * (a[i] - b[i]); r += b[i] * b[i]; } return std::sqrt (e / (r + 1e-20)); };
        Set s; s[pJMode] = 1; s[pJFrom] = 0; s[pJTo] = 100; s[pJBars] = 1; const auto a = render (s, tone, SR); Set full; const auto f = render (full, tone, SR); Set none; none[pIntensity] = 0; const auto z = render (none, tone, SR);
        double early = 0; for (size_t i = 200; i < 9600; ++i) early = std::max (early, std::abs (a[i] - z[i])); check (near (a, f) < near (a, z) && early < 0.05, "On Play: starts at From and has arrived at To after its bar");
        Set w = s; w[pJFrom] = 0; w[pJTo] = 100; w[pJMode] = 2; const auto b = render (w, tone, SR); check (diff (b, z) > 0.02, "On a Note: a note starts the journey"); });
    jobs.push_back ([&] { Set s; s[pJMode] = 1; s[pJBars] = 1; auto e = std::make_unique<Eng>(); e->prepare (SR); e->setTransport (120.0, 0.0, true); e->setParams (s.v); double in[8] = {}, y[8]; for (int i = 0; i < 24000; ++i) e->processMulti (in, 2, y); Dsp::View v; e->fillView (v); check (v.journeyOn && v.journey > 0.2f && v.intensity > 10.0f, "On Play starts when the render's first block is already playing"); });
    jobs.push_back ([&] { Set s; const auto x = snd[0]; double rear[2], front[2];
        for (int q = 0; q < 2; ++q) { Set z; z[pRearLvl] = q ? -24.0f : 0.0f; z[pCrowd] = 8; z[pIntensity] = 100; auto e = std::make_unique<Eng>(); e->prepare (SR); e->setParams (z.v); e->reset(); double in[8] = {}, y[8], er = 0, ef = 0; for (size_t i = 0; i < x.size() / 2; ++i) { in[0] = x[2 * i]; in[1] = x[2 * i + 1]; e->processMulti (in, 8, y); er += y[4] * y[4] + y[5] * y[5] + y[6] * y[6] + y[7] * y[7]; ef += y[0] * y[0] + y[1] * y[1]; } rear[q] = er; front[q] = ef; }
        check (rear[0] > 1.0e-4 && rear[1] < 0.05 * rear[0] && std::abs (front[1] / front[0] - 1.0) < 1.0e-6, "7.1: the crowd reaches the rear speakers, and Rear Level turns only them down"); });
    jobs.push_back ([&] { Set s; s[pCrowd] = 16; for (int p = pLowCut; p < kNumParams; ++p) if (p != pCrowd) s[p] = params()[p].def; s[pEarly] = 100; s[pDiffuse] = 100; s[pLowCut] = 200; s[pHighCut] = 8000; const auto x = snd[1]; const auto t0 = std::chrono::steady_clock::now(); const auto o = render (s, x, 96000.0); const double load = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / (x.size() / 2 / 96000.0) * 100.0; bool fin = true; for (double v : o) if (! std::isfinite (v)) fin = false; std::printf ("     16 voices with EXTRAS at 96 kHz: %.1f %% of a core\n", load); check (fin, "a full crowd stays finite at 96 kHz"); });
    click ("the crowd comes in", quiet, [] (Set& s, int i) { if (i != 72000) return false; s[pCrowd] = 8; return true; }, 3.0);
    click ("tone, early and diffusion switched on", quiet, [] (Set& s, int i) { if (i != 72000) return false; s[pLowCut] = 500; s[pHighCut] = 3000; s[pDiffuse] = 100; s[pEarly] = 60; return true; }, 3.0);
    std::vector<std::thread> th; std::atomic<size_t> next { 0 }; for (int t = 0; t < 4; ++t) th.emplace_back ([&] { for (size_t i; (i = next++) < jobs.size();) jobs[i](); }); for (auto& t : th) t.join();
    std::vector<double> c (cpu, cpu + 200), l (lv, lv + 200); std::sort (c.begin(), c.end()); std::sort (l.begin(), l.end());
    std::printf ("dice: CPU median %.1f %%, worst %.1f %% of a core (rates mixed, four at once); level against the input: 5th %.1f, median %.1f, 95th %.1f dB\n", c[100], c[199], l[10], l[100], l[190]);
    std::printf ("%d failed\n", fails); return fails != 0;
}
