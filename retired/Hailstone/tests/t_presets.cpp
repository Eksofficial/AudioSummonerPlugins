// Every preset on three sounds, in the four layouts: level, peak, silence, clicks when switching. "t_presets cpu": the speed.
#include "../Source/HailstoneRender.h"
#include "../Source/HailstonePresets.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>

// this thread's own CPU time, so that other programs on the machine are not counted
static double threadSeconds() { timespec t; clock_gettime (CLOCK_THREAD_CPUTIME_ID, &t); return (double) t.tv_sec + 1.0e-9 * (double) t.tv_nsec; }
using namespace hail;
static int fails = 0;
#define CHECK(c, ...) do { const bool ok_ = (c); printf ("%s ", ok_ ? "ok  " : "FAIL"); printf (__VA_ARGS__); printf ("\n"); if (! ok_) ++fails; } while (0)
using V = std::vector<double>;
static V sound (int which, double sr)
{
    V v ((size_t) (sr * 6.5), 0.0); Roll r (7);
    if (which == 0) for (int h = 0; h < 2; ++h) for (int i = 0; i < 0.35 * sr; ++i) v[(size_t) (0.1 * sr + h * 2.9 * sr + i)] = 0.7 * (0.6 * r.bip() * std::exp (-i / (0.018 * sr)) + 0.6 * std::sin (6.2832 * 130 * i / sr) * std::exp (-i / (0.05 * sr)));   // a thud
    if (which == 1) for (int h = 0; h < 6; ++h) for (int i = 0; i < 0.2 * sr; ++i) v[(size_t) (0.1 * sr + h * 0.45 * sr + i)] = 0.6 * r.bip() * std::exp (-i / (0.006 * sr));                                                       // steps
    if (which == 2) for (int i = 0; i < 4 * sr; ++i) v[(size_t) i] = 0.2 * (std::sin (6.2832 * 220 * i / sr) + 0.5 * std::sin (6.2832 * 331 * i / sr)) * std::min (1.0, i / (0.2 * sr));                                                // a held tone
    return v;
}
int main (int argc, char** argv)
{
    const auto& ps = presets();
    if (argc > 1 && std::strcmp (argv[1], "cpu") == 0)
    {
        auto time = [&] (const std::vector<float>& p, double sr, OutMode m, int kind) { auto d = std::make_unique<Dsp>(); d->prepare (sr); d->setOutput (m, 1); d->setParams (p.data()); Roll r (3); const int n = (int) (sr * 3); double worst = 0, acc = 0; V in ((size_t) n); const int per = (int) (sr / 6); for (int i = 0; i < n; ++i) in[(size_t) i] = kind == 0 ? 0 : 0.5 * r.bip() * (kind == 1 ? std::exp (-(i % per) / (0.03 * sr)) : 1.0);
            for (int b = 0; b + 256 <= n; b += 256) { auto t0 = threadSeconds(); for (int i = 0; i < 256; ++i) { double y[8]; d->process (in[(size_t) (b + i)], in[(size_t) (b + i)], y); acc += y[0]; } const double t = (threadSeconds() - t0) / (256 / sr) * 100; if (b > sr) worst = std::max (worst, t); else worst = 0; (void) worst; static double sum = 0; static int cnt = 0; if (b == 0) { sum = 0; cnt = 0; } sum += t; ++cnt; if (b + 512 > n) { printf ("%5.1f %% of a core, worst block %5.1f %%", sum / cnt, worst); } } return acc; };
        std::vector<float> p = sk::presetValues ({ "x", {} }, params(), kNumParams); double s = 0;
        printf ("16 plain echoes, stereo, 48 kHz, hits:             "); s += time (p, 48000, OutMode::stereo, 1); puts ("");
        printf ("silence, 48 kHz:                                   "); s += time (p, 48000, OutMode::stereo, 0); puts ("");
        for (int i = 0; i < kEchoes; ++i) { p[(size_t) (pSemi0 + i)] = (float) (i - 8) * 2.3f + 0.5f; p[(size_t) (pCut0 + i)] = 3000; p[(size_t) (pRes0 + i)] = 50; } p[pLength] = 1200;
        printf ("16 pitched and filtered, 7.1, 48 kHz, hits:        "); s += time (p, 48000, OutMode::surround71, 1); puts ("");
        p[pShatter] = 100; p[pPieces] = 8; p[pScatter] = 600; p[pSurface] = 2; p[pRepeat] = 50; p[pHuman] = 50;
        for (double sr : { 48000.0, 96000.0 }) for (auto m : { OutMode::stereo, OutMode::binaural, OutMode::surround71 }) for (int k : { 1, 2 }) { printf ("+ metal, shatter at its most, %s, %.0f kHz, %s: ", m == OutMode::stereo ? "stereo  " : m == OutMode::binaural ? "binaural" : "7.1     ", sr / 1000, k == 1 ? "6 hits a second" : "held noise     "); s += time (p, sr, m, k); puts (""); }
        return s > 1e9;
    }
    const double sr = 48000; V snd[3] = { sound (0, sr), sound (1, sr), sound (2, sr) }; double lo = 1e9, hi = -1e9, wl = 1e9, wh = -1e9; bool finite = true; double top = 0;
    printf ("%-26s wet energy against dry, dB: thud  steps  tone | peak, limiter\n", "");
    for (auto& q : ps)
    {
        if (argc > 1) break;
        auto p = sk::presetValues (q, params(), kNumParams); double r[3], pk = 0; 
        for (int k = 0; k < 3; ++k)
        {
            auto pw = p; pw[pMix] = 100; auto d = std::make_unique<Dsp>(); d->prepare (sr); d->setParams (pw.data()); double e = 0, ed = 0;
            for (size_t i = 0; i < snd[k].size(); ++i) { double y[8]; d->process (snd[k][i], snd[k][i], y); e += y[0] * y[0] + y[1] * y[1]; ed += 2 * snd[k][i] * snd[k][i]; finite = finite && std::isfinite (y[0] + y[1]); pk = std::max ({ pk, std::abs (y[0]), std::abs (y[1]) }); }
            r[k] = 10 * std::log10 (e / ed + 1e-9);
        }
        for (int m = 1; m < 4; ++m) { auto d = std::make_unique<Dsp>(); d->prepare (sr); d->setOutput ((OutMode) m, 0.5); d->setParams (p.data()); for (size_t i = 0; i < 60000; ++i) { double y[8]; d->process (snd[1][i], snd[1][i], y); for (double z : y) { finite = finite && std::isfinite (z); top = std::max (top, std::abs (z)); } } }
        printf ("%-26s %26.1f %6.1f %5.1f | %.2f\n", q.name, r[0], r[1], r[2], pk);
        const double hit = 0.5 * (r[0] + r[1]); lo = std::min (lo, hit); hi = std::max (hi, hit); wl = std::min (wl, r[2]); wh = std::max (wh, r[2]); top = std::max (top, pk);
    }
    CHECK (finite && top <= 0.8914, "%d presets: finite, peak %.3f under the -1 dB ceiling", (int) ps.size(), top);
    CHECK (hi - lo < 7.0, "echoes on hits, against the dry sound: %.1f to %.1f dB", lo, hi); printf ("     on a held tone %.1f to %.1f dB\n", wl, wh);
    {   // switching presets while a tone plays: the largest jump in the slope (a click) against the largest in a steady preset
        auto d = std::make_unique<Dsp>(); d->prepare (sr); double worst = 0; const char* at = ""; double y1 = 0, y2 = 0; size_t n = 0;
        for (size_t k = 0; k < ps.size() * 2; ++k)
        {
            auto p = sk::presetValues (ps[k * 7 % ps.size()], params(), kNumParams); p[pMix] = 100; p[pShatter] = 0; if (k < ps.size()) p[pSurface] = 0; p[pOutput] = -12; d->setParams (p.data());
            for (int i = 0; i < 12000; ++i, ++n) { double y[8]; d->process (0.3 * std::sin (0.0288 * (double) n), 0.3 * std::sin (0.0288 * (double) n), y); const double j = std::abs (y[0] - 2 * y1 + y2); if (argc > 1 && n > 24000 && i < 3000 && j > 0.02) printf ("%zu %s +%d %.4f\n", k, ps[k * 7 % ps.size()].name, i, j); if (n > 24000 && i < 3000 && j > worst) { worst = j; at = ps[k * 7 % ps.size()].name; } y2 = y1; y1 = y[0]; }
        }
        CHECK (worst < 0.05, "switching presets under a 220 Hz tone: largest step %.4f (%s)", worst, at);
    }
    printf (fails ? "%d FAILED\n" : "all ok\n", fails); return fails;
}
