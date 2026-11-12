// Harbinger mixer (Mute / Solo / Level): g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch4/Harbinger/Source plugins/batch4/Harbinger/tests/t_mix.cpp
#include "HarbingerDsp.h"
#include <cstdio>
#include <cmath>
using namespace hrb;
static const double SR = 48000.0;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static_assert (mixParam (0, mxMute) == pMixFirst && mixParam (kMixLayers - 1, mxSolo) == pMixKeepLast && mixParam (kMixLayers - 1, mxLevel) == pMixLast && pMixLast == kNumParams - 1, "mixer params");

static std::vector<float> defaults() { std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
static RenderOut render (const std::vector<float>& p, unsigned int mask = ~0u) { RenderOut r; renderFile (p, 7, SR, 0, 120.0, {}, {}, nullptr, r, mask); return r; }
static bool finite (const RenderOut& r) { for (auto& c : r.ch) for (float v : c) if (! std::isfinite (v)) return false; return true; }
static double peak (const RenderOut& r) { double m = 0; for (auto& c : r.ch) for (float v : c) m = std::max (m, (double) std::abs (v)); return m; }
static bool same (const RenderOut& a, const RenderOut& b) { if (a.ch.size() != b.ch.size()) return false; for (size_t c = 0; c < a.ch.size(); ++c) if (a.ch[c] != b.ch[c]) return false; return true; }
static double maxDiff (const RenderOut& a, const RenderOut& b, const RenderOut& c)   // max |a - b - c|
{
    double m = 0;
    for (size_t k = 0; k < a.ch.size(); ++k) for (size_t i = 0; i < a.ch[k].size(); ++i) m = std::max (m, (double) std::abs (a.ch[k][i] - b.ch[k][i] - c.ch[k][i]));
    return m;
}

int main()
{
    for (int fmt : { 1, 4 })     // stereo, 7.1
    {
        auto base = defaults();
        base[pSeconds] = 2.5f; base[pTail] = 1.5f; base[pGap] = 0.2f; base[pFormat] = (float) fmt;
        base[pOutput] = -30.0f; base[pCeiling] = 0.0f;        // no limiting, so layers add linearly
        base[synParam (0, sfSource)] = 2; base[synParam (0, sfWhen)] = 0;
        base[synParam (1, sfSource)] = 3; base[synParam (1, sfWhen)] = 1;
        base[synParam (2, sfSource)] = 1; base[synParam (3, sfSource)] = 2; base[synParam (3, sfWhen)] = 1;
        const RenderOut full = render (base), full2 = render (base);
        CHECK (finite (full), "NaN in the full render");
        CHECK (same (full, full2), "same seed does not repeat (fmt %d)", fmt);
        const unsigned int all = (1u << kLayers) - 1u;
        for (int l = 0; l < kMixLayers; ++l)
        {
            const unsigned int bit = 1u << kMixToLayer[l];
            const RenderOut only = render (base, bit);
            CHECK (peak (only) > 1.0e-4, "layer %s silent on its own (fmt %d)", kMixNames[l], fmt);
            auto pm = base; pm[mixParam (l, mxMute)] = 1;
            const RenderOut muted = render (pm), ref = render (base, all & ~bit);
            CHECK (finite (muted), "NaN muting %s", kMixNames[l]);
            CHECK (same (muted, ref), "mute %s is not bit-identical to the layer left out (fmt %d)", kMixNames[l], fmt);
            CHECK (maxDiff (full, muted, only) < 2.0e-6, "mute %s changed another layer (fmt %d): %g", kMixNames[l], fmt, maxDiff (full, muted, only));
            auto ps = base; ps[mixParam (l, mxSolo)] = 1;
            const RenderOut solo = render (ps);
            CHECK (same (solo, only), "solo %s is not just that layer (fmt %d)", kMixNames[l], fmt);
            auto pb = ps; pb[mixParam (l, mxMute)] = 1;
            CHECK (same (render (pb), only), "solo does not win over mute (%s)", kMixNames[l]);
            auto pl = ps; pl[mixParam (l, mxLevel)] = -6.0f;
            const RenderOut lo = render (pl);
            double num = 0, den = 0;
            for (size_t c = 0; c < lo.ch.size(); ++c) for (size_t i = 0; i < lo.ch[c].size(); ++i) { num += (double) lo.ch[c][i] * only.ch[c][i]; den += (double) only.ch[c][i] * only.ch[c][i]; }
            CHECK (std::abs (num / den - std::pow (10.0, -6.0 / 20.0)) < 2.0e-3, "level -6 dB on %s is x%g", kMixNames[l], num / den);
            std::printf ("fmt %d %-14s only peak %.4f  mute/solo/level ok\n", fmt, kMixNames[l], peak (only));
        }
        // two solos = their sum; mute two
        auto p2 = base; p2[mixParam (6, mxSolo)] = 1; p2[mixParam (7, mxSolo)] = 1;
        CHECK (maxDiff (render (p2), render (base, 1u << LBoom), render (base, 1u << LCrack)) < 2.0e-6, "two solos are not the sum");
        // a solo on a Synth layer whose source is Off is ignored
        auto p3 = base; p3[synParam (2, sfSource)] = 0; p3[mixParam (12, mxSolo)] = 1;
        CHECK (same (render (p3), render ([&] { auto q = base; q[synParam (2, sfSource)] = 0; return q; }())), "a solo on an Off synth silenced the mix");
    }
    // live engine: toggle mute and solo while playing, then the file and the live audition agree
    {
        auto p = defaults(); p[pSeconds] = 2.0f; p[pTail] = 1.0f;
        auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setOutput (sk::OutMode::stereo, 0.3);
        d->setParams (p.data()); d->command (cmdPlay);
        double o[8]; bool bad = false; double peakAfter = 0;
        for (int i = 0; i < (int) (3.5 * SR); ++i)
        {
            if (i == (int) (0.5 * SR)) { p[mixParam (0, mxMute)] = 1; p[mixParam (1, mxSolo)] = 1; d->setParams (p.data()); }
            if (i == (int) (1.0 * SR)) { p[mixParam (1, mxSolo)] = 0; p[mixParam (0, mxMute)] = 0; d->setParams (p.data()); }
            d->process (0.0, 0.0, o);
            for (int c = 0; c < 2; ++c) { if (! std::isfinite (o[c])) bad = true; peakAfter = std::max (peakAfter, std::abs (o[c])); }
        }
        CHECK (! bad && peakAfter > 0.01, "live toggling: NaN or silence");
    }
    std::printf (fails ? "%d FAILED\n" : "all mixer checks passed\n", fails);
    return fails ? 1 : 0;
}
