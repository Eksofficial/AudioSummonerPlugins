// The new stone inside the engine: every landing is an echo to the sample, slices change nothing, old settings keep the old stone, moving a dial is safe, and what it costs.
#include "../Source/PrismPresets.h"
#include "../Source/PrismRender.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
using namespace prm;
static double threadSeconds() { timespec t; clock_gettime (CLOCK_THREAD_CPUTIME_ID, &t); return (double) t.tv_sec + 1.0e-9 * (double) t.tv_nsec; }
static int fails = 0;
#define CHECK(c, ...) do { const bool ok_ = (c); printf ("%s ", ok_ ? "ok  " : "FAIL"); printf (__VA_ARGS__); printf ("\n"); if (! ok_) ++fails; } while (0)
using P = std::vector<float>;
int main()
{
    std::vector<P> stones; std::vector<const char*> names;
    for (auto& q : presets()) { auto p = sk::presetValues (q, params(), kNumParams); if (newStone (p.data())) { stones.push_back (p); names.push_back (q.name); } }
    CHECK (stones.size() == 8, "%d presets use the stone", (int) stones.size());
    for (double sr : { 48000.0, 96000.0 })
    {   // a click: each echo comes when the stone lands, to the sample
        double worst = 0; int n = 0;
        for (auto p : stones)
        {
            p[pHuman] = 0; p[pMix] = 100; p[pShatter] = 0; p[pSurface] = 0; p[pHard] = 100; p[pSize] = 0; p[pRepeat] = 0; p[pPitchAmt] = 0; p[pPitch] = 0; p[pSpread] = 0; p[pDistance] = 0; for (int i = 0; i < kEchoes; ++i) p[(size_t) (pCut0 + i)] = 18000;
            auto d = std::make_unique<Dsp>(); d->prepare (sr); d->setParams (p.data()); std::vector<double> o; const int at = 3000; for (int i = 0; i < (int) (6.3 * sr); ++i) { double y[8]; d->process (i == at ? 0.8 : 0, i == at ? 0.8 : 0, y); o.push_back (std::abs (y[0])); }
            Flyer f; f.start (stoneThrow (p.data(), 1, 0)); f.finish(); Landings l; l.choose (f, echoCount (p.data()), p[pSkip] > 0.5f);
            for (int i = 0; i < l.n; ++i)
            {
                const double t = l.hit[i].t - l.skipped; if (t < kMinDelay || (i && l.hit[i].t - l.hit[i - 1].t < 0.0085)) continue;
                const int k = at + d->getLatencySamples() + (int) std::lround (t * sr); int bj = 0; double b = 0; for (int j = -60; j <= 60; ++j) if (o[(size_t) (k + j)] > b) { b = o[(size_t) (k + j)]; bj = j; } if (b < 1e-4) continue; ++n; worst = std::max (worst, (double) std::abs (bj));
            }
        }
        CHECK (n > 60 && worst <= 2, "%.0f kHz: %d landings heard, worst %.0f samples off", sr / 1000, n, worst);
    }
    {   // the next throw worked out ahead is the one that would be worked out at once; and the size of the host's blocks changes nothing
        int differ = 0; double most = 0;
        for (auto p : stones)
        {
            p[pHuman] = std::max (20.0f, p[pHuman]); auto d = std::make_unique<Dsp>(), e = std::make_unique<Dsp>(); for (auto* q : { d.get(), e.get() }) { q->prepare (48000); q->regenerate (5); q->setParams (p.data()); }
            Roll r (4); for (int i = 0; i < 160000; ++i) { if (i % 64 == 0) d->setParams (p.data()); if (i % 1999 == 0) e->setParams (p.data()); const double x = (i % 21000) < 2500 ? 0.6 * r.bip() * std::exp (-(i % 21000) / 400.0) : 0; double a[8], b[8]; d->process (x, x, a); e->process (x, x, b); most = std::max (most, std::abs (a[0] - b[0])); }
            for (uint32_t v = 1; v < 7; ++v) { static Flight fl; Pattern q; makePattern (p.data(), 120, 5, v, q, fl); const auto& g = d->patternOf (v); for (int i = 0; i < kEchoes; ++i) differ += g.e[i].on != q.e[i].on || std::abs (g.e[i].t - q.e[i].t) > 0 || std::abs (g.e[i].gain - q.e[i].gain) > 0; }
        }
        CHECK (differ == 0 && most == 0, "worked out ahead or at once, in any block size: the same echoes (%d differ, %.1e)", differ, most);
    }
    {   // Old Stone: the pattern of 4.1
        P p = stones[0]; p[pHuman] = 0; p[pOldStone] = 1; static Flight f; Pattern q; makePattern (p.data(), 120, 1, 0, q, f); Roll r (1); Flight g; fly (throwOf (p.data(), r, 0), g); int n = 0; double w = 0; for (int i = 0; i + 1 < g.hits; ++i) if (q.e[i].on) { ++n; w = std::max (w, std::abs (q.e[i].t - std::max (kMinDelay, g.hit[i + 1].t - g.hit[0].t))); }
        CHECK (n > 8 && w < 1e-12, "Old Stone on: %d landings of the 4.1 stone", n);
    }
    {   // a dial of the throw dragged while sound plays: finite, and no sharper than the 4.1 stone
        double top = 0, jump = 0, own = 0; bool ok = true; for (int dragged = 0; dragged < 2; ++dragged) for (auto p : stones)
        {
            p[pMix] = 100; p[pEcho] = -12; p[pOldStone] = dragged ? 0.0f : 1.0f; auto d = std::make_unique<Dsp>(); d->prepare (48000); d->setParams (p.data()); double y1 = 0, y2 = 0;
            for (int i = 0; i < 100000; ++i)
            {
                if (i % 128 == 0 && i > 30000 && i < 80000) { p[pBounce] = (float) (60 + 30 * std::sin (i * 0.0003)); p[pStartX] = (float) (30 + 20 * std::sin (i * 0.0002)); p[pShape] = (float) (50 + 50 * std::sin (i * 0.0001)); d->setParams (p.data()); }
                const double x = 0.25 * std::sin (i * 0.0288) * std::min (1.0, i / 3000.0); double y[8]; d->process (x, x, y); ok = ok && std::isfinite (y[0] + y[1]); top = std::max (top, std::abs (y[0])); const double k = std::abs (y[0] - 2 * y1 + y2); y2 = y1; y1 = y[0]; if (i > 20000) (dragged ? jump : own) = std::max (dragged ? jump : own, k);
            }
        }
        CHECK (ok && top < 0.8914, "Bounce, Shape and the throw dragged under a tone: finite, peak %.2f", top); CHECK (jump < 1.5 * own, "no click: the sharpest bend %.4f, against %.4f with the old stone", jump, own);
    }
    for (double sr : { 48000.0, 96000.0 })
    {   // the dearest block of 64 while hits come and a dial moves, as a share of its own length
        double worst[2] = {}, mean[2] = {}; int blocks = 0;
        for (int old = 0; old < 2; ++old) for (auto p : stones)
        {
            p[pOldStone] = (float) old; auto d = std::make_unique<Dsp>(); d->prepare (sr); d->setParams (p.data()); Roll r (6); std::vector<double> t; const int n = (int) (1.6 * sr) / 64;
            for (int b = 0; b < n; ++b) { if (b % 7 == 0 && b > n / 2) p[pBounce] = (float) (60 + b % 30); double x[64]; for (int i = 0; i < 64; ++i) { const int k = (b * 64 + i) % (int) (0.11 * sr); x[i] = 0.5 * r.bip() * std::exp (-k / 300.0); } const double a = threadSeconds(); d->setParams (p.data()); for (double q : x) { double y[8]; d->process (q, q, y); } t.push_back (threadSeconds() - a); }
            double s = 0; for (double q : t) s += q; mean[old] += s / n; std::sort (t.begin() + 5, t.end()); worst[old] = std::max (worst[old], t[t.size() - 4]); blocks += n;
        }
        const double len = 64 / sr; printf ("     %.0f kHz, blocks of 64, hits and a moving dial: new stone %.0f %% on average, %.0f %% at worst; old %.0f %%, %.0f %%\n", sr / 1000, 100 * mean[0] / 8 / len, 100 * worst[0] / len, 100 * mean[1] / 8 / len, 100 * worst[1] / len);
        CHECK (worst[0] < len, "the dearest block fits");
    }
    printf (fails ? "%d FAILED\n" : "all ok\n", fails); return fails;
}
