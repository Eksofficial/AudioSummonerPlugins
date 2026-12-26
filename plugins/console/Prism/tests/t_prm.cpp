// Prism 3.0 engine tests (plain C++, synthetic sounds only):
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Prism/Source plugins/console/Prism/tests/t_prm.cpp
#include "PrismDsp.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <random>
#if defined(__SSE2__)
 #include <xmmintrin.h>
 #include <pmmintrin.h>
#endif

using namespace prm;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL line %d: ", __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static double SR = 48000.0;
using P = std::vector<float>;
static P defaults() { P p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
static P plain() { P p = defaults(); p[pDepth] = 0; p[pWobble] = 0; p[pMix] = 100; p[pWidth] = 0; p[pFeedback] = 0; return p; }
static double db (double x) { return 20.0 * std::log10 (std::max (1e-12, x)); }
using Src = std::function<double (int)>;

struct Rig
{
    std::unique_ptr<Dsp> d = std::make_unique<Dsp>(); P p; int i = 0, ch = 2; bool finite = true; double peak = 0, maxStep = 0, was = 0;
    Rig (const P& v, int channels = 2) : p (v), ch (channels) { d->prepare (SR); d->setTransport (120, 0, true); d->setParams (p.data()); }
    void set (int k, float v) { p[(size_t) k] = v; d->setParams (p.data()); }
    std::vector<std::vector<float>> run (double seconds, const Src& src)
    {
        const int n = (int) (seconds * SR);
        std::vector<std::vector<float>> o (8, std::vector<float> ((size_t) n));
        for (int k = 0; k < n; ++k, ++i)
        {
            double in[8] = {}, out[sk::MaxOut] = {};
            const double x = src ? src (i) : 0.0;
            in[0] = in[1] = x; if (ch > 2) in[2] = x;
            d->processMulti (in, ch, out);
            for (int c = 0; c < ch; ++c) { if (! std::isfinite (out[c])) finite = false; peak = std::max (peak, std::abs (out[c])); o[(size_t) c][(size_t) k] = (float) out[c]; }
            maxStep = std::max (maxStep, std::abs (out[0] - was)); was = out[0];
        }
        return o;
    }
};
static double rms (const std::vector<float>& v, double a, double b) { size_t i0 = (size_t) (a * SR), i1 = std::min (v.size(), (size_t) (b * SR)); double s = 0; for (size_t i = i0; i < i1; ++i) s += (double) v[i] * v[i]; return i1 > i0 ? std::sqrt (s / (double) (i1 - i0)) : 0; }
static double peakIn (const std::vector<float>& v, double a, double b, double* at = nullptr)
{
    double m = 0; size_t w = 0;
    for (size_t i = (size_t) (a * SR); i < std::min (v.size(), (size_t) (b * SR)); ++i) if (std::abs (v[i]) > m) { m = std::abs (v[i]); w = i; }
    if (at) *at = (double) w / SR; return m;
}
// the strongest frequency near `guess` (a Hann-windowed DFT searched on a fine grid)
static double freqNear (const std::vector<float>& v, double a, double b, double guess)
{
    const size_t i0 = (size_t) (a * SR), i1 = std::min (v.size(), (size_t) (b * SR)); const double N = (double) (i1 - i0);
    auto mag = [&] (double f) { double re = 0, im = 0; for (size_t i = i0; i < i1; ++i) { const double w = 0.5 - 0.5 * std::cos (6.283185307 * (double) (i - i0) / N), ph = 6.283185307 * f * (double) (i - i0) / SR; re += w * v[i] * std::cos (ph); im += w * v[i] * std::sin (ph); } return re * re + im * im; };
    double best = guess, bm = 0;
    for (double f = guess * 0.96; f <= guess * 1.04; f += guess * 0.001) { const double m = mag (f); if (m > bm) { bm = m; best = f; } }
    const double c = best;
    for (double f = c - guess * 0.001; f <= c + guess * 0.001; f += guess * 0.00005) { const double m = mag (f); if (m > bm) { bm = m; best = f; } }
    return best;
}
static Src click() { return [] (int i) { return i == 100 ? 0.5 : 0.0; }; }
static Src sine (double hz, double until, double a = 0.3) { return [=] (int i) { return i < (int) (until * SR) ? a * std::sin (6.283185307 * hz * i / SR) : 0.0; }; }
// a voice-like sound: a buzz through two resonances, in syllables
static Src voice (unsigned seed, double until)
{
    auto ph = std::make_shared<double> (0.0); auto y = std::make_shared<std::array<double, 4>>(); y->fill (0); auto rng = std::make_shared<std::mt19937> (seed);
    return [=] (int i)
    {
        if (i >= (int) (until * SR)) return 0.0;
        const double t = i / SR, f0 = 130.0 + 25.0 * std::sin (2.3 * t), env = std::pow (std::max (0.0, std::sin (3.14159 * std::fmod (t, 0.32) / 0.32)), 1.5);
        *ph += f0 / SR; if (*ph >= 1.0) *ph -= 1.0;
        const double x = (2.0 * *ph - 1.0) + 0.05 * ((double) (*rng)() / 4294967295.0 - 0.5);
        double out = 0; const double hz[2] = { 650.0, 1700.0 };
        for (int k = 0; k < 2; ++k)
        {
            const double r = std::exp (-3.14159 * 110.0 / SR), c = 2 * r * std::cos (6.283185307 * hz[k] / SR);
            const double v = (1 - r) * x + c * (*y)[(size_t) (2 * k)] - r * r * (*y)[(size_t) (2 * k + 1)];
            (*y)[(size_t) (2 * k + 1)] = (*y)[(size_t) (2 * k)]; (*y)[(size_t) (2 * k)] = v; out += v;
        }
        return out * env * 2.0;
    };
}

int main (int argc, char** argv)
{
#if defined(__SSE2__)
    _MM_SET_FLUSH_ZERO_MODE (_MM_FLUSH_ZERO_ON); _MM_SET_DENORMALS_ZERO_MODE (_MM_DENORMALS_ZERO_ON);      // as the plugin does (ScopedNoDenormals)
#endif
    const bool cpuOnly = argc > 1 && ! std::strcmp (argv[1], "cpu");
    if (! cpuOnly)
    {
        // ---- the echoes land where the pattern says
        for (float pat : { 0.0f, 50.0f, 100.0f })
            for (int n : { 1, 4, 8 })
            {
                P p = plain(); p[pEchoes] = (float) n; p[pPattern] = pat; p[pTime] = 800;
                Rig r (p); auto o = r.run (1.2, click());
                for (int i = 0; i < n; ++i)
                {
                    const double t = echoPos (i, n, pat * 0.01, 0.0) * 0.8 + 100.0 / SR + 0.0015; double at = 0;
                    const double m = peakIn (o[0], t - 0.004, t + 0.004, &at);
                    CHECK (m > 0.05 && std::abs (at - t) < 0.0005, "pattern %g n %d echo %d at %.2f ms, wanted %.2f (%.3f)", pat, n, i, at * 1000, t * 1000, m);
                }
            }
        // ---- the whole pattern comes round again
        {
            P p = plain(); p[pFeedback] = 50; p[pTime] = 400;
            Rig r (p); auto o = r.run (2.0, click());
            const double a = peakIn (o[0], 0.09, 0.11), b = peakIn (o[0], 0.49, 0.51), c = peakIn (o[0], 0.89, 0.91);
            std::printf ("pattern repeats %.3f %.3f %.3f (feedback 50 %%)\n", a, b, c);
            CHECK (a > 0.1 && b / a > 0.4 && b / a < 0.6 && c / b > 0.4 && c / b < 0.6, "repeat %f %f %f", a, b, c);
        }
        // ---- pitch: a steady tone comes out at the asked pitch
        for (float st : { 12.0f, 7.0f, 3.0f, -5.0f, -12.0f, 19.0f })
            for (double hz : { 220.0, 523.25 })
            {
                P p = plain(); p[pEchoes] = 1; p[pTime] = 100; p[pPitch0] = st;
                Rig r (p); auto o = r.run (3.0, sine (hz, 3.0));
                const double want = hz * std::pow (2.0, st / 12.0), got = freqNear (o[0], 0.5, 3.0, want), cents = 1200.0 * std::log2 (got / want);
                std::printf ("pitch %+3.0f st on %.0f Hz: %.2f Hz, %+.2f cents, rms %.3f\n", st, hz, got, cents, rms (o[0], 0.5, 3.0));
                CHECK (std::abs (cents) < 4.0, "pitch %g on %g: %.2f cents", st, hz, cents);
                CHECK (rms (o[0], 0.5, 3.0) > 0.15, "pitch %g on %g is thin: %f", st, hz, rms (o[0], 0.5, 3.0));
            }
        // ---- shimmer: each repeat one interval further
        {
            P p = plain(); p[pEchoes] = 1; p[pTime] = 1000; p[pFeedback] = 80; p[pMode] = mShimmer;
            Rig r (p); auto o = r.run (4.0, sine (220.0, 0.9));
            for (int k = 1; k <= 3; ++k)
            {
                const double want = 220.0 * std::pow (2.0, k - 1), got = freqNear (o[0], k + 0.1, k + 0.8, want), cents = 1200.0 * std::log2 (got / want);
                std::printf ("shimmer repeat %d: %.1f Hz, %+.1f cents, %.1f dB\n", k, got, cents, db (rms (o[0], k + 0.1, k + 0.8)));
                CHECK (std::abs (cents) < 8.0, "shimmer repeat %d: %.1f cents", k, cents);
            }
        }
        // ---- cascade: the steps add up
        {
            P p = plain(); p[pEchoes] = 3; p[pTime] = 3000; p[pRouting] = rCascade; p[pPitch0] = p[pPitch0 + 1] = p[pPitch0 + 2] = 4;
            Rig r (p); auto o = r.run (4.2, sine (220.0, 0.8));
            for (int k = 1; k <= 3; ++k)
            {
                const double want = 220.0 * std::pow (2.0, 4.0 * k / 12.0), got = freqNear (o[0], k + 0.15, k + 0.7, want), cents = 1200.0 * std::log2 (got / want);
                std::printf ("cascade echo %d: %.1f Hz (%+.1f cents from %d semitones up)\n", k, got, cents, 4 * k);
                CHECK (std::abs (cents) < 10.0 && rms (o[0], k + 0.15, k + 0.7) > 0.03, "cascade echo %d", k);
            }
        }
        // ---- reverse: the grains carry the sound
        {
            P p = plain(); p[pEchoes] = 2; p[pReverse] = 100; p[pTime] = 600;
            Rig r (p); auto o = r.run (2.0, sine (330.0, 1.0));
            CHECK (rms (o[0], 0.5, 1.2) > 0.05 && r.finite, "reverse is silent: %f", rms (o[0], 0.5, 1.2));
        }
        // ---- the loop never runs away, whatever the colour and routing; and dies below 100
        {
            std::mt19937 rng (5); std::uniform_real_distribution<double> u (-0.9, 0.9);
            double worst = 0, tail = -200;
            for (int c = 0; c < kColours; ++c)
                for (int route = 0; route < 4; ++route)
                {
                    P p = plain(); p[pColour] = (float) c; p[pDepth] = 100; p[pRouting] = (float) route; p[pFeedback] = 100; p[pTime] = 130; p[pCeiling] = 0; p[pMode] = (float) (c % 4);
                    Rig r (p); r.run (1.0, [&] (int) { return u (rng); }); auto o = r.run (6.0, nullptr);
                    worst = std::max (worst, peakIn (o[0], 0.0, 6.0));
                    CHECK (r.finite && r.peak <= 1.001, "colour %d route %d: peak %f", c, route, r.peak);
                    p[pFeedback] = 60; p[pMode] = 0;
                    Rig q (p); q.run (1.0, [&] (int) { return u (rng); }); auto o2 = q.run (8.0, nullptr);
                    const double t = db (rms (o2[0], 7.0, 8.0));
                    tail = std::max (tail, t);
                    CHECK (t < -70.0, "colour %d route %d at 60 %%: %.1f dB after 7 s", c, route, t);
                }
            std::printf ("feedback 100: highest peak %.3f; feedback 60: loudest tail after 7 s %.1f dB\n", worst, tail);
        }
        // ---- freeze holds, and purge empties
        {
            P p = plain(); p[pFeedback] = 40; p[pTime] = 500;
            Rig r (p); r.run (1.5, voice (9, 1.5)); r.set (pFreeze, 1); auto o = r.run (10.0, nullptr);
            const double a = db (rms (o[0], 0.5, 1.5)), b = db (rms (o[0], 9.0, 10.0));
            std::printf ("freeze: %.1f dB, ten seconds later %.1f dB\n", a, b);
            CHECK (a > -30.0 && std::abs (a - b) < 1.5, "freeze %f %f", a, b);
            r.set (pTime, 125); auto o2 = r.run (2.0, nullptr);
            CHECK (db (rms (o2[0], 1.0, 2.0)) > -30.0, "freeze with a shorter time");
            r.set (pPurge, 1); auto o3 = r.run (1.0, nullptr);
            CHECK (db (rms (o3[0], 0.1, 1.0)) < -80.0, "purge left %.1f dB", db (rms (o3[0], 0.1, 1.0)));
        }
        // ---- changes while a tone plays do not click
        {
            P p = plain(); p[pFeedback] = 30; p[pTime] = 500;
            const double step = 0.3 * 6.283185307 * 200.0 / SR;
            const std::pair<int, float> moves[] = { { pTime, 320 }, { pEchoes, 7 }, { pEchoes, 2 }, { pPattern, 0 }, { pRouting, rCascade }, { pRouting, rParallel },
                                                    { pPitch0, 7 }, { pPitch0, 0 }, { pReverse, 100 }, { pReverse, 0 }, { pColour, cMetal }, { pDepth, 80 }, { pFreeze, 1 }, { pFreeze, 0 } };
            Rig r (p); r.run (1.0, sine (200.0, 100.0));
            for (const auto& m : moves)
            {
                r.maxStep = 0; r.set (m.first, m.second); r.run (0.7, sine (200.0, 100.0));
                CHECK (r.maxStep < step * 14.0, "%s to %g: a step of %.3f (the tone's own is %.4f)", kParams[m.first].name, m.second, r.maxStep, step);
            }
        }
        // ---- every preset: finite, under the ceiling, audible echoes, the same twice
        {
            double lo = 100, hi = -100; int k = 0;
            for (const auto& pre : presets())
            {
                const P p = sk::presetValues (pre, kParams, kNumParams);
                Rig r (p), r2 (p); auto o = r.run (6.0, voice (3, 2.0)), o2 = r2.run (6.0, voice (3, 2.0));
                P w = p; w[pMix] = 100; w[pDuck] = 0; Rig rw (w); auto ow = rw.run (6.0, voice (3, 2.0));
                auto dryIn = voice (3, 2.0); std::vector<float> dry ((size_t) (6.0 * SR)); for (size_t i = 0; i < dry.size(); ++i) dry[i] = (float) dryIn ((int) i);
                const double rel = db (rms (ow[0], 0.0, 4.0) + rms (ow[1], 0.0, 4.0)) - db (2.0 * rms (dry, 0.0, 4.0));
                if (k > 0) { lo = std::min (lo, rel); hi = std::max (hi, rel); }
                CHECK (r.finite && r.peak <= 1.0, "%s: peak %f", pre.name, r.peak);
                CHECK (o[0] == o2[0] && o[1] == o2[1], "%s does not repeat", pre.name);
                CHECK (rel > -16.0 && rel < 6.0, "%s: echoes %.1f dB against the dry sound", pre.name, rel);
                ++k;
            }
            std::printf ("%d presets: echoes alone %.1f to %.1f dB against the dry voice\n", k, lo, hi);
        }
        // ---- 5.1 and 7.1: finite, the rears hear an echo placed behind
        for (int ch : { 6, 8 })
        {
            P p = plain(); p[pWidth] = 100; p[pEchoes] = 1; p[pPlace0] = 180; p[pFeedback] = 30;
            Rig r (p, ch); auto o = r.run (2.0, voice (4, 1.0));
            double rear = 0, front = 0; for (int c = 4; c < ch; ++c) rear += rms (o[(size_t) c], 0.55, 1.4);
            front = rms (o[2], 1.55, 2.0);
            CHECK (r.finite && rear > 0.02 && rms (o[3], 0.0, 2.0) < 1e-6, "%d channels: rear %f lfe %f", ch, rear, rms (o[3], 0, 2)); (void) front;
        }
        // ---- other sample rates
        for (double sr : { 44100.0, 96000.0, 192000.0 })
        {
            SR = sr; P p = plain(); p[pEchoes] = 1; p[pTime] = 100; p[pPitch0] = 12;
            Rig r (p); auto o = r.run (2.0, sine (220.0, 2.0));
            const double cents = 1200.0 * std::log2 (freqNear (o[0], 0.5, 2.0, 440.0) / 440.0);
            CHECK (r.finite && std::abs (cents) < 4.0, "%g Hz: %.2f cents", sr, cents);
            SR = 48000.0;
        }
    }
    // ---- speed: eight pitched echoes, a surface, shimmer
    for (double sr : { 48000.0, 96000.0 })
    {
        SR = sr;
        for (int route : { (int) rParallel, (int) rCascade })
        {
            P p = defaults(); p[pEchoes] = 8; p[pColour] = cMetal; p[pDepth] = 80; p[pRouting] = (float) route; p[pMode] = mShimmer; p[pFeedback] = 70; p[pReverse] = 40; p[pPath] = 1;
            for (int i = 0; i < 8; ++i) { p[(size_t) (pPitch0 + i)] = (float) (i % 2 ? 7 : -5); p[(size_t) (pFilter0 + i)] = -20; }
            Rig r (p, 8); auto src = voice (7, 20.0);
            r.run (1.0, src);
            double worst = 0, total = 0; const int blocks = (int) (4.0 * SR / 256);
            for (int b = 0; b < blocks; ++b)
            {
                const auto t0 = std::chrono::steady_clock::now(); r.run (256.0 / SR, src); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
                total += s; worst = std::max (worst, s);
            }
            std::printf ("CPU %.0f Hz %s, 8 channels: %.1f %% of real time, worst block of 256 %.0f %%\n", sr, kRouteNames[route], 100.0 * total / (blocks * 256.0 / SR), 100.0 * worst / (256.0 / SR));
        }
    }
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
