// Sanctum 2, the checks. g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/rack/Sanctum2/Source plugins/rack/Sanctum2/tests/t_sanctum2.cpp
//   all zero = bit for bit; every preset and card at 44.1 / 48 / 96 kHz, mono to 7.1: finite, not runaway, repeats; the level held;
//   no clicks while turning, swapping and switching; one level or another gives the same result; CPU; Listen's numbers
#include "Sanctum2Listen.h"
#include "Sanctum2Presets.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <atomic>
#include <mutex>
using namespace snc; using V = std::vector<float>;
static std::atomic<int> bad { 0 }, ran { 0 }; static std::mutex mx;
static void check (bool ok, const std::string& what) { ++ran; if (! ok) { ++bad; std::lock_guard<std::mutex> l (mx); printf ("FAIL %s\n", what.c_str()); } }
static V def() { V v ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }
static V of (const sk::Preset& p) { V v = def(); for (auto& k : p.values) v[(size_t) k.first] = k.second; return v; }
static void par (int n, const std::function<void (int)>& f) { std::atomic<int> j { 0 }; std::vector<std::thread> t; for (int k = 0; k < 4; ++k) t.emplace_back ([&] { int i; while ((i = j++) < n) f (i); }); for (auto& q : t) q.join(); }
struct Src { an::Rng r; double t = 0, sr, a = 0, lp = 0; explicit Src (double s) : sr (s) { r.seed (77); }   // a hit every half second over a hummed note and a breath of noise
    double next (int c) { if (c == 0) t += 1 / sr; const double h = std::fmod (t, 0.5), e = std::exp (-h * 14); lp += 0.2 * (r.next() - lp); return 0.32 * e * (std::sin (2 * an::kPi * 70 * h) + lp) + 0.10 * std::sin (2 * an::kPi * (180 + c) * t) + 0.05 * std::sin (2 * an::kPi * 1860 * t) + 0.012 * r.next(); } };
struct Out { std::vector<double> x; double peak = 0; bool fin = true; };
static Out run (const V& v, double sr, int ch, double sec, double gain = 1, const std::function<void (Dsp&, V&, int)>& each = {})
{
    auto d = std::make_unique<Dsp>(); d->prepare (sr); d->regenerate (5); V q = v; d->setParams (q.data()); Src s (sr); Out o; const int n = (int) (sec * sr); double in[8] {}, y[8] {};
    for (int i = 0; i < n; ++i) { if (i % 256 == 0) { if (each) each (*d, q, i); d->setParams (q.data()); } for (int c = 0; c < ch; ++c) in[c] = gain * s.next (c); d->processMulti (in, ch, y); for (int c = 0; c < ch; ++c) { o.fin &= std::isfinite (y[c]); o.peak = std::max (o.peak, std::abs (y[c])); } o.x.push_back (y[0]); }
    return o;
}
static double rms (const std::vector<double>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += x[i] * x[i]; return 10 * std::log10 (s / (double) (b - a) + 1e-14); }
int main()
{
    // nothing on: the same samples come out
    for (int ch : { 1, 2, 6, 8 }) for (int dirt : { 0, 1 })
    {
        auto d = std::make_unique<Dsp>(); d->prepare (48000); V v = def(); v[pCard3] = (float) dirt; d->setParams (v.data()); const int L = d->getLatencySamples(); Src s (48000); std::vector<double> x; bool same = true; double in[8] {}, y[8] {};
        for (int i = 0; i < 20000; ++i) { for (int c = 0; c < ch; ++c) in[c] = s.next (c); x.push_back (in[0]); d->processMulti (in, ch, y); if (i >= L) same &= y[0] == x[(size_t) (i - L)]; }
        check (same, "zero is bit for bit, channels " + std::to_string (ch) + (dirt ? " with Scroll" : ""));
    }
    // presets and single cards
    struct J { std::string n; V v; double sr; int ch; bool twice; }; std::vector<J> js;
    for (auto& p : presets()) { js.push_back ({ p.name, of (p), 48000, 2, true }); }
    for (int d = 0; d < kNumDials; ++d) for (size_t k = 0; k < cardsOf (d).size(); ++k) for (float x : { -100.0f, 100.0f }) if (x > 0 || twoWay (d))
        for (auto sc : { std::pair<double, int> { 44100, 1 }, { 96000, 2 }, { 48000, 8 }, { 48000, 6 } }) { V v = def(); v[(size_t) (pDial0 + d)] = x; v[(size_t) (pCard0 + d)] = (float) k; js.push_back ({ std::string (kModule[cardsOf (d)[k]]) + (x < 0 ? " -100" : " +100"), v, sc.first, sc.second, false }); }
    par ((int) js.size(), [&] (int i)
    {
        auto& j = js[(size_t) i]; const auto tag = j.n + " @" + std::to_string ((int) j.sr) + " x" + std::to_string (j.ch); auto o = run (j.v, j.sr, j.ch, 2.0);
        check (o.fin, tag + " finite"); check (o.peak < 2.2, tag + " peak " + std::to_string (o.peak)); check (rms (o.x, o.x.size() / 2, o.x.size()) > -60, tag + " silent");
        if (j.twice) check (run (j.v, j.sr, j.ch, 1.0).x == std::vector<double> (o.x.begin(), o.x.begin() + (long) (j.sr)), tag + " repeats");
    });
    // the same result at another level of the track (within a dB once it has settled)
    std::vector<std::string> lines ((size_t) (kNumDials + 1) * 5);
    par (20, [&] (int q)
    {
        int d = 0; while (q >= (int) cardsOf (d).size()) q -= (int) cardsOf (d++).size();
        V v = def(); v[(size_t) (pDial0 + d)] = 80; v[(size_t) (pCard0 + d)] = (float) q; const auto nm = std::string (kModule[cardsOf (d)[(size_t) q]]);
        auto a = run (v, 48000, 2, 5), b = run (v, 48000, 2, 5, 0.1); double e = 0, s = 0; for (size_t i = 144000; i < a.x.size(); ++i) { e += std::pow (a.x[i] - 10 * b.x[i], 2); s += a.x[i] * a.x[i]; }
        const double la = rms (a.x, 144000, a.x.size()), lb = rms (b.x, 144000, b.x.size()) + 20;
        check (std::abs (la - lb) < 1.5, nm + " differs on a quiet track: " + std::to_string (la - lb) + " dB, rest " + std::to_string (10 * std::log10 (e / s)));
    });
    // turning a dial, swapping a card and the switches: no step in the sound bigger than the sound's own
    auto step = [] (const std::vector<double>& x, size_t a, size_t b) { double m = 0; for (size_t i = a + 2; i < b; ++i) m = std::max (m, std::abs (x[i] - 2 * x[i - 1] + x[i - 2])); return m; };
    {
        auto tone = [&] (const V& v, const std::function<void (V&, int)>& f) { auto d = std::make_unique<Dsp>(); d->prepare (48000); V q = v; d->setParams (q.data()); std::vector<double> o; double y[8]; for (int i = 0; i < 144000; ++i) { if (i % 256 == 0) { f (q, i); d->setParams (q.data()); } const double s = 0.3 * std::sin (2 * an::kPi * 110 * i / 48000.0); d->process (s, s, y); o.push_back (y[0]); } return o; };
        for (int d = 0; d < kNumDials; ++d) for (size_t k = 0; k < cardsOf (d).size(); ++k)
        {
            if (cardsOf (d)[k] == mVeil || cardsOf (d)[k] == mShear || cardsOf (d)[k] == mBrand) continue;   // (these make edges of their own on a sine)
            V v = def(); v[(size_t) (pCard0 + d)] = (float) k; auto o = tone (v, [&] (V& q, int i) { q[(size_t) (pDial0 + d)] = i < 48000 ? 0.0f : i < 60000 ? 40.0f * (float) (i - 48000) / 12000.0f : i < 96000 ? 40.0f : 0.0f; });
            const double on = step (o, 46000, 60000), held = step (o, 80000, 95000), off = step (o, 95900, 100000);
            check (std::max (on, off) < 0.004 + 3 * held, std::string (kModule[cardsOf (d)[k]]) + " clicks when turned: " + std::to_string (on) + " / " + std::to_string (off) + " against " + std::to_string (held));
        }
        V v = def(); v[pDial0] = 40; v[pDial5] = 30; auto o = tone (v, [&] (V& q, int i) { if (i >= 48000) q[pCard5] = 2; if (i >= 72000) q[pLimit] = 1; if (i >= 96000) q[pLimCard] = 1; if (i >= 120000) q[pDelta] = 1; });
        check (step (o, 47000, 119000) < 0.02, "a swap clicks: " + std::to_string (step (o, 47000, 119000)));
    }
    // the limiter's ceiling
    for (float k : { 0.0f, 1.0f }) { V v = def(); v[pLimit] = 1; v[pLimCard] = k; v[seGain] = 18; v[lmGain] = 18; auto o = run (v, 48000, 2, 3); check (o.peak < 0.93, "ceiling passed: " + std::to_string (o.peak)); }
    // the order: every order runs, another order changes the sound, a swap of places does not click
    {
        auto put = [] (V v, std::initializer_list<int> o) { int i = 0; for (int d : o) v[(size_t) (pPlace0 + d)] = (float) i++; return v; };
        V v = def(); for (int d = 0; d < 6; ++d) v[(size_t) (pDial0 + d)] = 60; auto a = run (v, 48000, 2, 2), b = run (put (v, { 5, 3, 4, 0, 1, 2 }), 48000, 2, 2); double e = 0, s = 0;
        for (size_t i = 48000; i < a.x.size(); ++i) { e += std::pow (a.x[i] - b.x[i], 2); s += a.x[i] * a.x[i]; }
        check (b.fin && b.peak < 2.2 && e > 0.02 * s, "another order: " + std::to_string (e / s) + " peak " + std::to_string (b.peak));
        V z = def(); z[pDial0] = 40; z[pDial5] = 30; auto d = std::make_unique<Dsp>(); d->prepare (48000); d->setParams (z.data()); std::vector<double> o; double y[8];
        for (int i = 0; i < 96000; ++i) { if (i == 48000) { z = put (z, { 1, 5, 0, 2, 3, 4 }); d->setParams (z.data()); } const double q = 0.3 * std::sin (2 * an::kPi * 110 * i / 48000.0); d->process (q, q, y); o.push_back (y[0]); }
        check (step (o, 47000, 96000) < 0.02, "a new order clicks: " + std::to_string (step (o, 47000, 96000)));
        Dsp::View w; d->fillView (w); check (w.order[0] == 1 && w.order[1] == 5 && w.order[2] == 0, "the view's order");
    }
    // Movement: each kind on each dial and every knob of every card: finite, not runaway, no clicks on a tone, repeats; in time with the project
    {
        struct T { int kind, shape, to, card, dial; }; std::vector<T> ts;
        for (int d = 0; d < kNumDials; ++d) { for (int sh = 0; sh < 6; ++sh) ts.push_back ({ kWave, sh, pDial0 + d, 0, d }); ts.push_back ({ kFollow, 0, pDial0 + d, 0, d }); ts.push_back ({ kDraw, 0, pDial0 + d, 0, d }); ts.push_back ({ kDraw, shSquare, pDial0 + d, 0, d });
            for (size_t k = 0; k < cardsOf (d).size(); ++k) for (int q : moduleParams (cardsOf (d)[k])) if (movable (q)) ts.push_back ({ kWave, shSine, q, (int) k, d }); }
        par ((int) ts.size(), [&] (int i)
        {
            const auto& t = ts[(size_t) i]; V v = def(); v[(size_t) (pDial0 + t.dial)] = cardsOf (t.dial)[(size_t) t.card] == mVigil ? 40 : 30; v[stAnvil] = 60; v[vgThr] = t.to == vgRel ? -30 : -38; v[(size_t) (pCard0 + t.dial)] = (float) t.card; auto m = [&v] (int k, float x) { v[(size_t) moveParam (2, k)] = x; };
            m (mvKind, (float) t.kind); m (mvShape, (float) t.shape); m (mvRate, 3); m (mvTo0, (float) (t.to + 1)); m (mvAmt0, 100);
            const auto tag = std::string (kMoveKind[t.kind]) + " " + kMoveShape[t.shape] + " on " + kParams[t.to].name; auto a = run (v, 48000, 2, 1.5), b = run (v, 48000, 2, 1.5);
            check (a.fin && a.peak < 2.6, tag + " peak " + std::to_string (a.peak)); check (a.x == b.x, tag + " repeats"); V w = v; w[(size_t) moveParam (2, mvAmt0)] = 0; check (run (w, 48000, 2, 1.5).x != a.x, tag + " moves nothing");
        });
        // a slow wave on a dial must not be rougher than the dial standing at its ends
        for (int d = 0; d < kNumDials; ++d) for (size_t k = 0; k < cardsOf (d).size(); ++k)
        {
            auto tone = [&] (float x, bool mv) { V v = def(); v[(size_t) (pDial0 + d)] = x; v[(size_t) (pCard0 + d)] = (float) k; if (mv) { v[(size_t) moveParam (0, mvKind)] = kWave; v[(size_t) moveParam (0, mvRate)] = 2; v[(size_t) moveParam (0, mvTo0)] = (float) (d + 1); v[(size_t) moveParam (0, mvAmt0)] = 60; }
                auto e = std::make_unique<Dsp>(); e->prepare (48000); e->setParams (v.data()); double y[8], m = 0; std::vector<double> o; for (int i = 0; i < 96000; ++i) { const double q = 0.3 * std::sin (2 * an::kPi * 110 * i / 48000.0); e->process (q, q, y); o.push_back (y[0]); } for (size_t i = 30000; i < o.size(); ++i) m = std::max (m, std::abs (o[i] - 2 * o[i - 1] + o[i - 2])); return m; };
            const float c = twoWay (d) ? 0.0f : 50.0f, w = twoWay (d) ? 60.0f : 30.0f; const double a = std::max (tone (c - w, false), std::max (tone (c, false), tone (c + w, false))), b = tone (c, true);
            check (b < 0.004 + 1.6 * a, std::string (kModule[cardsOf (d)[k]]) + " is rough while a wave moves it: " + std::to_string (b) + " against " + std::to_string (a));
        }
        V v = def(); v[(size_t) moveParam (0, mvKind)] = kWave; v[(size_t) moveParam (0, mvShape)] = shUp; v[(size_t) moveParam (0, mvSync)] = 7; v[(size_t) moveParam (0, mvTo0)] = pOutput + 1; v[(size_t) moveParam (0, mvAmt0)] = 20;
        auto d = std::make_unique<Dsp>(); d->prepare (48000); d->setParams (v.data()); double y[8]; Dsp::View w; double worst = 0;
        for (int i = 0; i < 96000; i += 256) { const double q = 3.0 + i / 48000.0 * 2.0; d->setTransport (120, q, true); for (int k = 0; k < 256; ++k) d->process (0.1, 0.1, y); d->fillView (w); double e = std::fmod (q + 256 / 24000.0, 1.0) - w.phase[0]; e -= std::round (e); worst = std::max (worst, std::abs (e)); }
        check (worst < 0.003, "in time: " + std::to_string (worst));
    }
    // Listen
    { auto d = std::make_unique<Dsp>(); d->prepare (48000); V v = def(); d->setParams (v.data()); d->command (1); Src s (48000); double y[8]; for (int i = 0; i < 48000 * 4; ++i) { double a = s.next (0), b = s.next (1); d->process (a, b, y); } Dsp::View w; d->fillView (w); check (w.heardSec > 2.5, "Listen heard " + std::to_string (w.heardSec)); auto h = heard (w); printf ("Listen: low %.1f high %.1f crest %.1f, Hit ->", h.low, h.high, h.crest); for (float x : suggest (2, w)) printf (" %.0f", x); printf ("\n"); }
    // CPU: one second of sound, everything on
    for (auto sc : { std::pair<double, int> { 48000, 2 }, { 48000, 8 }, { 96000, 2 } }) { V v = def(); for (int d = 0; d < 6; ++d) v[(size_t) (pDial0 + d)] = 60; v[pLimit] = 1; const auto t = std::chrono::steady_clock::now(); run (v, sc.first, sc.second, 3); printf ("CPU, all six dials and the limiter, %d Hz x %d: %.1f %% of real time\n", (int) sc.first, sc.second, std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() / 3 * 100); }
    { V v = def(); for (int d = 0; d < 6; ++d) { v[(size_t) (pDial0 + d)] = 60; v[(size_t) moveParam (d, mvKind)] = 1 + d % 3; v[(size_t) moveParam (d, mvTo0)] = (float) (d + 1); v[(size_t) moveParam (d, mvAmt0)] = 40; } const auto t = std::chrono::steady_clock::now(); run (v, 48000, 2, 3); printf ("CPU, all six dials moving, 48000 Hz x 2: %.1f %% of real time\n", std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() / 3 * 100); }
    printf ("%d checks, %d failed, %d parameters, %zu presets\n", ran.load(), bad.load(), (int) kNumParams, presets().size());
    return bad.load() != 0;
}
