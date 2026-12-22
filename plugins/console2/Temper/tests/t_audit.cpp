// Temper audit test (synthetic sound). g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console2/Temper/Source plugins/console2/Temper/tests/t_audit.cpp
#include "TemperDsp.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
#include <new>
#include <string>
#if defined (__GNUC__) && ! defined (__clang__)
 #pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif
static long allocs = 0; static bool counting = false;
void* operator new (std::size_t n) { if (counting) ++allocs; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
using namespace tpr;
static int fails = 0, count = 0;
static void check (bool ok, const std::string& w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w.c_str()); ++count; if (! ok) ++fails; }
static const double kPi = 3.14159265358979323846;
static double noise (unsigned& s) { s = s * 1664525u + 1013904223u; return (s >> 9) / 4194304.0 - 1.0; }
static double now() { return std::chrono::duration<double> (std::chrono::steady_clock::now().time_since_epoch()).count(); }

struct Rig
{
    std::unique_ptr<Dsp> d = std::make_unique<Dsp>(); float v[kNumParams]; double in[8] {}, o[8] {};
    explicit Rig (double sr = 48000.0) { d->prepare (sr); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d->setParams (v); }
    Rig& put (int p, double x) { v[p] = (float) x; return *this; }
    void apply() { d->setParams (v); }
    void set (int p, double x) { put (p, x); apply(); }
    void run (double l, double r, int n = 2) { for (auto& x : in) x = 0.0; in[0] = l; in[1] = r; d->processMulti (in, n, o); }
};
static int solo (int s) { return streamParam (s, fSolo); }

int main()
{
    // 1. every stream at 0 dB is the input, delayed by the reported latency, at every rate, Quality and Overlap; the delay in ms is the one the window names
    {
        double worst = 0.0; bool ms = true, max = true; const double want[3] = { 21.3, 42.7, 85.3 };
        for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
            for (int q = 0; q < 3; ++q) for (int m = 0; m < 4; ++m)
            {
                Rig r (sr); r.put (pMode, m).put (pQuality, q).put (pOverlap, m & 1).apply();
                const int lat = r.d->getLatencySamples(), n = lat * 2 + 1000; unsigned s = 3; std::vector<double> a, b;
                if (std::abs (1000.0 * lat / sr / want[q] - 1.0) > 0.1) ms = false;
                if (lat > r.d->maxLatencySamples()) max = false;
                for (int i = 0; i < n; ++i)
                {
                    a.push_back (0.3 * noise (s)); b.push_back (0.3 * noise (s)); r.run (a.back(), b.back());
                    worst = std::max ({ worst, std::abs (r.o[0] - (i >= lat ? a[(size_t) (i - lat)] : 0.0)), std::abs (r.o[1] - (i >= lat ? b[(size_t) (i - lat)] : 0.0)) });
                }
            }
        check (worst < 1.0e-12, "neutral streams give the input back, late by the reported latency");
        check (ms, "the delay is 21, 43 and 85 ms at every sample rate"); check (max, "never above maxLatencySamples()");
    }
    // 2. the same sound is split the same way at every sample rate
    {
        double worst = 0.0;
        for (int m : { 0, 3 })
        {
            double ref = 0.0;
            for (double sr : { 48000.0, 96000.0, 192000.0 })
            {
                double e = 0.0, all = 0.0; Rig r (sr); r.put (pMode, m).put (pQuality, 0).put (solo (0), 1).apply(); const int n = (int) sr;
                for (int i = 0; i < n; ++i)
                {
                    const double t = i / sr, T = std::fmod (t, 0.25); double y = 0.4 * std::exp (-T * 60.0) * std::sin (2.0 * kPi * 1800.0 * t);
                    for (int h = 1; h <= 12; ++h) y += 0.15 / h * std::sin (2.0 * kPi * 82.0 * h * t);
                    r.run (y, y); e += r.o[0] * r.o[0]; all += y * y;
                }
                const double sh = e / all; std::printf ("     mode %d at %.0f: stream 1 has %.1f %%\n", m, sr, 100.0 * sh);
                if (ref == 0.0) ref = sh; else worst = std::max (worst, std::abs (sh - ref));
            }
        }
        check (worst < 0.02, "Transient and Harmonic split the same at 48, 96 and 192 kHz");
    }
    // 3. a sound at the very first sample does not come out a second time a frame later (the first moments of every exported stream)
    {
        auto go = [] (int pad) { Rig r; r.put (pMode, mFreq).put (pFqSpin, 0).put (solo (0), 1).apply(); std::vector<double> y; for (int i = 0; i < pad + 6000; ++i) { r.run (i == pad ? 1.0 : 0.0, 0.0); if (i >= pad + 2047) y.push_back (r.o[0]); } return y; };
        const auto a = go (0), b = go (8192); double e = 0.0; for (size_t i = 0; i < a.size(); ++i) e = std::max (e, std::abs (a[i] - b[i]));
        check (e < 1.0e-9, "no ghost of the first hit");
    }
    // 4. a reset gives the same render again
    {
        Rig r; r.put (pMode, mFreq).put (pMotion, 1).put (pMotionRate, 100).put (pIntensFollow, 100).put (pLayStart1, 60).put (streamParam (0, fMute), 1).put (pOutput, -6).apply();
        auto go = [&] { std::vector<double> y; unsigned s = 3; for (int i = 0; i < 30000; ++i) { const double x = 0.3 * noise (s); r.run (x, x); y.push_back (r.o[0]); } return y; };
        const auto a = go(); r.d->reset(); check (a == go(), "a reset gives the same render (Orbit, Follow, Spin)");
    }
    // 5. switching to Transient while a tone holds: the tone is a tone at once
    {
        Rig r; r.put (pMode, mFreq).put (pTrDecay, 500).put (solo (1), 1).apply(); int i = 0; double e = 0.0;
        auto x = [&] { return 0.3 * std::sin (2.0 * kPi * 440.0 * i / 48000.0); };
        for (; i < 24000; ++i) r.run (x(), x());
        r.set (pMode, mTransient); for (; i < 28800; ++i) r.run (x(), x());
        for (; i < 33600; ++i) { r.run (x(), x()); e += r.o[0] * r.o[0]; }
        check (std::sqrt (e / 4800.0) > 0.95 * 0.3 / std::sqrt (2.0), "Tones keeps a held tone after the mode changes");
    }
    // 6. no clicks and no gaps: Overlap, Mix, Quality, the monitor key
    {
        auto jump = [] (int what, double& silent)
        {
            Rig r; if (what == 1) r.put (streamParam (0, fMute), 1).put (streamParam (1, fMute), 1).apply();
            double prev = 0.0, big = 0.0; silent = 0.0; const int at = 48000 + 2047 + 120;
            for (int i = 0; i < 70000; ++i)
            {
                if (i == at) { if (what == 0) r.set (pOverlap, 0); if (what == 1) r.set (pMix, 0); if (what == 2) r.set (pQuality, 2); }
                const double x = 0.4 * std::sin (2.0 * kPi * 100.0 * i / 48000.0); r.run (x, x, 2);
                if (i > 6000) { big = std::max (big, std::abs (r.o[0] - prev)); if (i > at && r.o[0] == 0.0) silent += 1.0; } prev = r.o[0];
            }
            return big;
        };
        double sil; const double plain = 0.4 * 2.0 * kPi * 100.0 / 48000.0;
        check (jump (0, sil) < 1.2 * plain && sil < 1.0, "Overlap changes without a click or a gap");
        check (jump (1, sil) < 0.01, "Mix changes without a click"); check (jump (2, sil) < 1.3 * plain, "Quality changes without a click");
        double g = 0.0; { Rig r; unsigned s = 1; for (int i = 0; i < 9000; ++i) { const double x = 0.3 * noise (s); r.run (x, x, 2); } for (int i = 0; i < 20000; ++i) r.run (0, 0, 8); for (int i = 0; i < 5000; ++i) { r.run (0, 0, 2); g = std::max (g, std::abs (r.o[0])); } }
        check (g < 1.0e-9, "the monitor key off again does not play what was heard before it went on");
        double prev = 0.0, big = 0.0; { Rig r; for (int i = 0; i < 20000; ++i) { const double x = 0.4 * std::sin (2.0 * kPi * 100.0 * i / 48000.0); r.run (x, x, i < 11967 ? 2 : 8); if (i > 6000) big = std::max (big, std::abs (r.o[0] - prev)); prev = r.o[0]; } }
        check (big < 1.3 * plain, "the monitor key on is a crossfade");
    }
    // 7. no memory taken on the audio thread, and a moving parameter costs little with a Material on (Puppeteer sends new values every 32 samples)
    {
        Rig r (96000.0); for (int i = 0; i < 9000; ++i) r.run (0.1, 0.1);
        counting = true;
        for (auto p : { std::make_pair ((int) pQuality, 2.0), { pMaterial, 2.0 }, { pMatAmount, 60.0 }, { pOverlap, 0.0 }, { pMode, 3.0 }, { pBinSmooth, 50.0 }, { pQuality, 0.0 }, { pQuality, 1.0 } }) { r.set (p.first, p.second); for (int i = 0; i < 20000; ++i) r.run (0.1, 0.1); }
        counting = false; check (allocs == 0, "no allocation while playing");
        auto cost = [] (bool move) { Rig q; q.put (pMaterial, 2).put (pMatAmount, 80).apply(); unsigned s = 1; const int n = 24000; const double t = now(); static Dsp::View vw; for (int i = 0; i < n; ++i) { if (move && i % 32 == 0) q.set (pIntens, 50 + (i / 32) % 40); if (i % 400 == 0) q.d->fillView (vw); const double x = 0.3 * noise (s); q.run (x, x); } return (now() - t) / (n / 48000.0); };
        const double still = cost (false), moving = cost (true); std::printf ("     Material: %.1f %% of real time, Intensity moving %.1f %%\n", 100.0 * still, 100.0 * moving);
        check (moving < 5.0 * still, "a moving Intensity with a Material on is no dearer than a still one");
        Rig a; a.put (pMaterial, 2).put (pMatAmount, 80).put (pMatSize, 20).apply(); Rig b; b.put (pMaterial, 2).put (pMatAmount, 80).put (pMatSize, 20).put (pMatS1, 40).apply(); unsigned s = 2, t = 2; double e = 0.0;
        for (int i = 0; i < 20000; ++i) { if (i == 8000) b.set (pMatS1, 100); const double x = 0.3 * noise (s), y = 0.3 * noise (t); a.run (x, x); b.run (y, y); if (i > 14000) e = std::max (e, std::abs (a.o[0] - b.o[0])); }
        check (e < 1.0e-12, "a Material amount moved while playing ends where a fresh start is");
    }
    // 8. a bad sample leaves nothing behind
    {
        double worst = 0.0;
        for (double bad : { 1.0e30, -1.0e30, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), 1.0e300 })
            for (int m = 0; m < 4; ++m)
            {
                Rig a, b; for (Rig* r : { &a, &b }) r->put (pMode, m).put (pLdRel, 1).put (pIntensFollow, 100).put (pLayStart1, 60).put (pLayStart2, 60).put (pLdFall, 100).put (solo (0), 0).apply();
                unsigned s = 2; for (int i = 0; i < 96000; ++i) { const double x = 0.01 * noise (s), y = i == 9000 ? bad : x; a.run (x, x); b.run (y, y); if (i > 72000) worst = std::max (worst, std::abs (a.o[0] - b.o[0])); }
                Dsp::View v; b.d->fillView (v); for (auto& sh : v.share) for (float f : sh) if (! std::isfinite (f)) worst = 1.0;
            }
        std::printf ("     worst difference 1.3 s later: %.2g\n", worst); check (worst < 1.0e-3, "NaN, infinity and 1e30 are gone within 1.3 s");
    }
    // 9. a stream sent to a pair the track does not have is heard
    {
        double e[3] = {}; const int n[3] = { 2, 6, 8 };
        for (int k = 0; k < 3; ++k) { Rig r; r.put (pDest0 + 1, 3).apply(); for (int i = 0; i < 24000; ++i) { const double x = 0.3 * std::sin (0.05 * i); r.run (x, x, n[k]); if (i > 9000) for (double y : r.o) e[k] += y * y; } }
        check (e[1] > 0.5 * e[0] && e[2] > 0.5 * e[0], "Out 7-8 on 5.1 falls back to the Main Mix instead of vanishing");
    }
    // 10. a sound with one side turned over is split like the sound itself; a wide tone does not flicker between the streams
    {
        double h[2] = {}; for (int k = 0; k < 2; ++k) { Rig r; r.put (solo (0), 1).apply(); unsigned s = 4; for (int i = 0; i < 48000; ++i) { const double x = 0.8 * std::exp (-(i % 12000) / 600.0) * noise (s); r.run (x, k ? -x : x); h[k] += r.o[0] * r.o[0]; } }
        check (h[0] > 0.0 && std::abs (h[1] / h[0] - 1.0) < 1.0e-6, "Transients finds the hits of a sound with one side turned over");
        Rig r; r.put (solo (1), 1).apply(); double e = 0.0, lo = 1.0e9, hi = 0.0;
        for (int i = 0; i < 96000; ++i) { r.run (0.2 * std::sin (2.0 * kPi * 440.0 * i / 48000.0), 0.2 * std::sin (2.0 * kPi * 441.5 * i / 48000.0)); e += r.o[0] * r.o[0]; if (i % 1200 == 1199) { if (i > 12000) { lo = std::min (lo, e); hi = std::max (hi, e); } e = 0.0; } }
        std::printf ("     Tones alone on a wide held tone: %.1f dB of wobble\n", 10.0 * std::log10 (hi / lo)); check (10.0 * std::log10 (hi / lo) < 1.0, "Tones alone holds a wide tone still");
    }
    // 11. presets: Hits Out the Back sends them there, evenly, and not to the centre and LFE; all presets are finite and heard on 2, 6 and 8 channels
    {
        bool fine = true, seen = false;
        for (const auto& p : presets()) for (int n : { 2, 6, 8 })
        {
            Rig r; for (auto& kv : p.values) r.put (kv.first, kv.second); r.apply(); unsigned s = 6; double e[8] = {}, all = 0.0; bool fin = true;
            for (int i = 0; i < 24000; ++i) { const double x = 0.5 * std::exp (-(i % 9600) / 900.0) * noise (s) + 0.1 * std::sin (0.03 * i); r.run (x, x, n); for (int c = 0; c < 8; ++c) { if (! std::isfinite (r.o[c])) fin = false; e[c] += r.o[c] * r.o[c]; all += r.o[c] * r.o[c]; } }
            if (! fin || all / 24000.0 < 1.0e-7) { fine = false; std::printf ("     %s on %d\n", p.name, n); }
            if (n == 8 && std::string (p.name) == "Hits Out the Back") { std::printf ("     Hits Out the Back: C %.2g LFE %.2g Lsr %.3g Rsr %.3g\n", e[2], e[3], e[6], e[7]); seen = e[3] < 1.0e-20 && e[6] > 1.0 && std::abs (e[6] / e[7] - 1.0) < 1.0e-6; }
        }
        check (fine, "every preset is finite and heard on stereo, 5.1 and 7.1"); check (seen, "Hits Out the Back: the hits are in both rear speakers, nothing in the LFE");
    }
    std::printf ("%d checks, %d failed\n", count, fails);
    return fails ? 1 : 0;
}
