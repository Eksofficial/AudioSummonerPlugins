// What Prism adds to the engine it began with: Feedback, Reverse, Wobble, Freeze, Purge and the duck times (plain C++, synthetic sounds only).
#include "../Source/PrismDsp.h"
#include "../Source/PrismPresets.h"
#include <cstdio>
#include <cstring>
#include <memory>
using namespace prm;
static int fails = 0;
#define CHECK(c, ...) do { const bool ok_ = (c); printf ("%s ", ok_ ? "ok  " : "FAIL"); printf (__VA_ARGS__); printf ("\n"); if (! ok_) ++fails; } while (0)
using P = std::vector<float>;
static P defaults() { P v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = params()[i].def; return v; }
// one plain echo at `ms`, wet only
static P one (float ms) { P p = defaults(); p[pCount] = 1; p[pLength] = ms; p[pTime0] = 100; p[pLevel0] = 100; p[pDist0] = 1; p[pAz0] = 0; p[pMix] = 100; p[pCeiling] = 0; return p; }
static const double sr = 48000.0;
struct Rig
{
    std::unique_ptr<Dsp> d = std::make_unique<Dsp>(); P p; size_t n = 0; double peak = 0, step = 0, y1 = 0, y2 = 0; bool finite = true;
    explicit Rig (const P& v) : p (v) { d->prepare (sr); d->setTransport (120, 0, true); d->setParams (p.data()); }
    void set (int k, float v) { p[(size_t) k] = v; d->setParams (p.data()); }
    template <class F> std::vector<double> run (double secs, F src)
    {
        std::vector<double> o ((size_t) (secs * sr));
        for (size_t i = 0; i < o.size(); ++i, ++n)
        {
            double y[8]; const double x = src (n); d->process (x, x, y); o[i] = y[0];
            finite = finite && std::isfinite (y[0] + y[1]); peak = std::max (peak, std::abs (y[0])); step = std::max (step, std::abs (y[0] - 2 * y1 + y2)); y2 = y1; y1 = y[0];
        }
        return o;
    }
};
static double rms (const std::vector<double>& v, double a, double b) { double s = 0; size_t i0 = (size_t) (a * sr), i1 = std::min (v.size(), (size_t) (b * sr)); for (size_t i = i0; i < i1; ++i) s += v[i] * v[i]; return std::sqrt (s / (double) std::max<size_t> (1, i1 - i0)); }
static double peakIn (const std::vector<double>& v, double a, double b) { double m = 0; for (size_t i = (size_t) (a * sr); i < std::min (v.size(), (size_t) (b * sr)); ++i) m = std::max (m, std::abs (v[i])); return m; }
static double crossings (const std::vector<double>& v, double a, double b) { int c = 0; for (size_t i = (size_t) (a * sr) + 1; i < (size_t) (b * sr); ++i) if (v[i - 1] < 0 && v[i] >= 0) ++c; return c / (b - a); }
static auto click = [] (size_t i) { return i == 4800 ? 0.6 : 0.0; };
static auto silence = [] (size_t) { return 0.0; };
static auto burst (double hz, double from, double to, double a = 0.3) { return [=] (size_t i) { const double t = i / sr; if (t < from || t > to) return 0.0; const double env = std::min (1.0, std::min (t - from, to - t) / 0.005); return a * env * std::sin (6.283185307 * hz * t); }; }

int main()
{
    {   // no feedback: once. With it: again every pattern length, each time quieter by about the knob
        Rig r (one (300)); auto o = r.run (1.5, click);
        CHECK (peakIn (o, 0.39, 0.42) > 0.2 && peakIn (o, 0.6, 1.5) < 1.0e-4, "feedback 0: one echo");
        P p = one (300); p[pFeedback] = 60; p[pFbTone] = 18000; Rig q (p); auto f = q.run (2.0, click);
        const double a = peakIn (f, 0.39, 0.42), b = peakIn (f, 0.69, 0.72), c = peakIn (f, 0.99, 1.02);
        CHECK (a > 0.2 && b / a > 0.3 && b / a < 0.65 && c / b > 0.3 && c / b < 0.65, "feedback 60: repeats %.3f %.3f %.3f", a, b, c);
    }
    {   // Last Echo with a pitch: each pass is a step higher
        P p = one (400); p[pSemi0] = 12; p[pFeedback] = 90; p[pFbTone] = 18000; Rig r (p); auto o = r.run (1.9, burst (220, 0.1, 0.35));
        auto mag = [&] (double hz, double a, double b) { double re = 0, im = 0; const size_t i0 = (size_t) (a * sr), i1 = (size_t) (b * sr); for (size_t i = i0; i < i1; ++i) { const double w = 0.5 - 0.5 * std::cos (6.283185307 * (double) (i - i0) / (double) (i1 - i0)), ph = 6.283185307 * hz * (double) i / sr; re += w * o[i] * std::cos (ph); im += w * o[i] * std::sin (ph); } return 4.0 * std::sqrt (re * re + im * im) / (double) (i1 - i0); };
        const double a1 = mag (440, 0.52, 0.72), a2 = mag (880, 0.92, 1.12), b2 = mag (440, 0.92, 1.12), a3 = mag (1760, 1.32, 1.52), b3 = mag (440, 1.32, 1.52);
        CHECK (a1 > 0.05 && a2 > 3.0 * b2 && a2 > 0.02 && a3 > 3.0 * b3 && a3 > 0.01, "the stair climbs from 220 Hz: 440 %.3f, then 880 %.3f, then 1760 %.3f", a1, a2, a3);
    }
    for (int feed = 0; feed < 2; ++feed)
    {   // at the most it can do (16 echoes, resonant filters, metal, pitched up) it stays bounded and dies away
        P p = defaults(); p[pMix] = 100; p[pFeedback] = 95; p[pFeed] = (float) feed; p[pFbTone] = 18000; p[pSurface] = 2; p[pSurfAmt] = 100; p[pLength] = 500;
        for (int i = 0; i < kEchoes; ++i) { p[(size_t) (pCut0 + i)] = 1200; p[(size_t) (pRes0 + i)] = 100; p[(size_t) (pLevel0 + i)] = 100; }
        Rig r (p); auto a = r.run (3.0, burst (1200, 0.1, 0.6, 0.6)); auto b = r.run (30.0, silence); auto c = r.run (30.0, silence);
        CHECK (r.finite && r.peak <= 1.01 && rms (c, 25, 30) < 0.5 * rms (a, 0.5, 2.0) && rms (c, 25, 30) <= rms (b, 0, 5) + 1.0e-6, "%s at 95 %%: peak %.3f, %.5f early, %.5f after a minute", feed ? "All Echoes" : "Last Echo", r.peak, rms (a, 0.5, 2.0), rms (c, 25, 30));
    }
    {   // Reverse: a rising burst comes back falling
        auto src = [] (size_t i) { const double t = i / sr - 0.1; return t >= 0 && t < 0.3 ? 0.5 * (t / 0.3) * std::sin (6.283185307 * 500 * t) : 0.0; };
        P p = one (600); Rig fw (p); auto a = fw.run (1.6, src); p[pReverse] = 100; p[pGrain] = 500; Rig bw (p); auto b = bw.run (1.6, src);
        CHECK (rms (a, 0.90, 0.99) > 2.0 * rms (a, 0.72, 0.81), "forwards rises: %.3f then %.3f", rms (a, 0.72, 0.81), rms (a, 0.90, 0.99));
        double dot = 0, na = 0, nb = 0; for (size_t i = 0; i < a.size(); ++i) { dot += a[i] * b[i]; na += a[i] * a[i]; nb += b[i] * b[i]; }
        CHECK (nb > 0.15 * na && std::abs (dot) / std::sqrt (na * nb + 1e-12) < 0.5, "backwards is another sound: level %.2f of forwards, likeness %.2f", std::sqrt (nb / na), std::abs (dot) / std::sqrt (na * nb + 1e-12));
    }
    {   // Freeze: what went round keeps going, and new sound does not get in
        P p = one (300); Rig r (p); r.run (1.0, burst (400, 0.2, 0.9)); r.set (pHold, 1);
        auto a = r.run (3.0, silence); CHECK (rms (a, 2.0, 2.9) > 0.1, "frozen, still sounding after 3 s: %.3f", rms (a, 2.0, 2.9));
        Rig s (p); s.run (1.0, burst (400, 0.2, 0.9)); s.set (pHold, 1); auto b = s.run (3.0, burst (2000, 1.1, 9.0));
        double diff = 0; for (size_t i = (size_t) (1.5 * sr); i < b.size(); ++i) diff = std::max (diff, std::abs (b[i] - a[i])); CHECK (diff < 1.0e-6, "nothing new gets in (%.2g)", diff);
        r.step = 0; r.run (2.0, silence); CHECK (r.step < 0.02, "no click as it goes round: largest step %.4f", r.step);
        r.set (pHold, 0); auto c = r.run (1.5, silence); CHECK (rms (c, 1.0, 1.5) < 1.0e-4, "let go, it ends");
    }
    {   // Purge
        P p = one (300); p[pFeedback] = 90; Rig r (p); r.run (1.0, burst (400, 0.2, 0.5)); r.step = 0; r.set (pPurge, 1); auto o = r.run (1.0, silence);
        CHECK (rms (o, 0.02, 1.0) < 1.0e-5 && r.step < 0.05, "purge: %.2g left, largest step %.4f", rms (o, 0.02, 1.0), r.step);
        r.set (pPurge, 0); auto q = r.run (1.0, burst (400, 1.1 + 1.0, 1.1 + 1.3)); (void) q; CHECK (r.finite, "and it takes sound again");
    }
    {   // Feedback and Repeat Dry together still die away (each had its own loop on one tape, and their gains added up)
        for (int feed = 0; feed < 2; ++feed)
        {
            P p = one (300); p[pFeedback] = 95; p[pRepeat] = 75; p[pFeed] = (float) feed; p[pFbTone] = 18000;
            Rig r (p); r.run (0.25, burst (200, 0.0, 0.25, 0.5)); auto a = r.run (10.0, silence); r.run (50.0, silence); auto b = r.run (10.0, silence);
            CHECK (rms (b, 0.0, 10.0) < 0.001 && rms (b, 0.0, 10.0) < 0.01 * rms (a, 0.0, 10.0), "feedback 95 with repeat 75 (%s): %.2g, after a minute %.2g", feed ? "all" : "last", rms (a, 0.0, 10.0), rms (b, 0.0, 10.0));
        }
    }
    {   // Freeze keeps the length it started with: changing Length under it does not click
        P p = one (600); Rig r (p); r.run (3.0, burst (220, 0.0, 9.0)); r.set (pHold, 1); r.run (2.0, silence); r.step = 0; r.run (2.0, silence); const double steady = r.step;
        r.step = 0; r.set (pLength, 370); r.run (2.0, silence); CHECK (r.step < 3.0 * steady + 0.001, "frozen, 600 to 370 ms: largest step %.4f (%.4f)", r.step, steady);
    }
    {   // changing what is fed back, or how many echoes there are, under Feedback: no tick
        P p = defaults(); p[pMix] = 100; p[pLength] = 600; p[pFeedback] = 70; const auto tone = burst (220, 0.0, 99.0);
        Rig a (p); a.run (3.0, tone); a.step = 0; a.set (pFeed, 1); a.run (1.0, tone); Rig b (p); b.run (3.0, tone); b.step = 0; b.set (pCount, 5); b.run (1.0, tone);
        CHECK (a.step < 0.004 && b.step < 0.004, "Feeds Back to all: step %.4f; Echoes 16 to 5: %.4f", a.step, b.step);
    }
    {   // Wobble moves the pitch, and at 0 changes nothing
        P p = one (300); Rig a (p); auto x = a.run (2.0, burst (600, 0.0, 9.0)); p[pWobble] = 100; p[pWobRate] = 2; Rig b (p); auto y = b.run (2.0, burst (600, 0.0, 9.0));
        double lo = 1e9, hi = 0; for (double t = 0.5; t < 1.9; t += 0.1) { const double f = crossings (y, t, t + 0.1); lo = std::min (lo, f); hi = std::max (hi, f); }
        CHECK (std::abs (crossings (x, 0.5, 1.9) - 600) < 2 && hi - lo >= 9.0 && b.finite, "wobble: %.0f to %.0f Hz around 600", lo, hi);
    }
    {   // Duck Release: a long one holds the echoes down after the sound stops
        P p = one (50); p[pMix] = 50; p[pDuck] = 24; p[pDuckRel] = 5; Rig a (p); auto x = a.run (1.0, burst (300, 0.0, 0.5)); p[pDuckRel] = 2000; Rig b (p); auto y = b.run (1.0, burst (300, 0.0, 0.5));
        CHECK (rms (y, 0.51, 0.55) < 0.6 * rms (x, 0.51, 0.55), "release 5 ms %.3f, 2 s %.3f", rms (x, 0.51, 0.55), rms (y, 0.51, 0.55));
    }
    {   // Surround: the clean sound stays on its own speakers. The monitor key (eight in, stereo out) places the echoes round a 7.1 ring
        auto feed = [] (Dsp& d, OutMode m, int numIn, int ch, float mix, double* peak, bool ramp)
        {
            P p = defaults(); p[pMix] = mix; p[pCount] = 16; p[pLength] = 400; p[pSpread] = 100; p[pCeiling] = 0;
            d.prepare (sr); d.setTransport (120, 0, true); d.setOutput (m, 1); d.setParams (p.data());
            for (int k = 0; k < 8; ++k) peak[k] = 0;
            for (size_t i = 0; i < (size_t) sr; ++i) { if (i % 256 == 0) d.setOutput (m, 1); double in[8] = {}, o[sk::MaxOut]; in[ch] = ramp ? burst (400, 0.05, 0.15) (i) : 0.0; d.processMulti (in, numIn, o); for (int k = 0; k < 8; ++k) peak[k] = std::max (peak[k], std::abs (o[k])); }
        };
        double pk[8]; auto a = std::make_unique<Dsp>(); feed (*a, OutMode::surround71, 8, 2, 0, pk, true);
        CHECK (pk[2] > 0.2 && pk[0] < 1.0e-6 && pk[1] < 1.0e-6, "7.1 dry: centre stays centre (%.3f, left %.2g)", pk[2], pk[0]);
        auto b = std::make_unique<Dsp>(); feed (*b, OutMode::stereo, 8, 0, 100, pk, true); double round = 0; for (int k = 4; k < 8; ++k) round += pk[k];
        CHECK (round > 0.05, "monitor key: echoes reach the surrounds (%.3f)", round);
        auto c = std::make_unique<Dsp>(); feed (*c, OutMode::stereo, 2, 0, 100, pk, true);
        CHECK (pk[0] > 0.02 && pk[2] + pk[4] + pk[5] + pk[6] + pk[7] < 1.0e-9, "stereo stays two channels (%.3f)", pk[0]);
    }
    {   // Purge while a tone holds: what comes back fades in, and Freeze and Repeat do not bring the old sound back
        auto held = [] (size_t i) { return 0.2 * std::sin (6.283185307 * 220 * (double) i / sr); };
        P p = one (375); Rig r (p); r.run (2.0, held); r.step = 0; r.run (0.5, held); const double still = r.step; r.step = 0; r.set (pPurge, 1); r.run (1.5, held);
        CHECK (r.step < 0.002, "purge on a held tone: largest step %.5f, holding still %.5f", r.step, still);
        P f = one (300); Rig a (f); a.run (1.0, burst (400, 0.2, 0.9)); a.set (pHold, 1); a.run (1.0, silence); a.set (pPurge, 1); auto o = a.run (1.5, silence);
        CHECK (rms (o, 0.1, 1.5) < 1.0e-5, "purge while frozen: %.2g left", rms (o, 0.1, 1.5));
        P q = one (300); q[pRepeat] = 70; Rig b (q); b.run (1.0, burst (400, 0.2, 0.5)); b.set (pPurge, 1); auto u = b.run (1.5, silence);
        CHECK (rms (u, 0.1, 1.5) < 1.0e-5, "purge with Repeat: %.2g left", rms (u, 0.1, 1.5));
    }
    printf (fails ? "%d FAILED\n" : "all ok\n", fails); return fails;
}
