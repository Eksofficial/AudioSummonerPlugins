// Gallows offline test. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Gallows/Source plugins/alternative/Gallows/tests/t_gallows.cpp
#include "GallowsDsp.h"
#include <chrono>
#include <cstdio>
using namespace gal;
static const double SR = 48000.0;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

// a bright, noisy, sustained sound (a saw stack with noise)
static std::vector<float> makeSound (double secs)
{
    std::vector<float> x ((size_t) (secs * SR));
    sk::Rng r; r.seed (7);
    double ph = 0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        ph += 220.0 / SR; if (ph > 1) ph -= 1;
        x[i] = (float) (0.35 * (2 * ph - 1) + 0.12 * r.bip());
    }
    return x;
}
static double rms (const std::vector<float>& x, double a, double b)
{
    double s = 0; int n = 0;
    for (int i = std::max (0, (int) (a * SR)); i < (int) (b * SR) && i < (int) x.size(); ++i) { s += (double) x[(size_t) i] * x[(size_t) i]; ++n; }
    return n ? std::sqrt (s / n) : 0.0;
}
static double hfRatio (const std::vector<float>& x, double a, double b)   // energy of the first difference over energy
{
    double d = 0, e = 1e-12;
    for (int i = std::max (1, (int) (a * SR)); i < (int) (b * SR) && i < (int) x.size(); ++i) { const double v = x[(size_t) i] - x[(size_t) i - 1]; d += v * v; e += (double) x[(size_t) i] * x[(size_t) i]; }
    return d / e;
}
static double zeroRate (const std::vector<float>& x, double a, double b)
{
    int z = 0, n = 0;
    for (int i = std::max (1, (int) (a * SR)); i < (int) (b * SR) && i < (int) x.size(); ++i) { if ((x[(size_t) i - 1] < 0) != (x[(size_t) i] < 0)) ++z; ++n; }
    return n ? (double) z / n * SR / 2.0 : 0.0;
}
static bool finiteAll (const std::vector<float>& x) { for (float v : x) if (! std::isfinite (v)) return false; return true; }
static double peakOf (const std::vector<float>& x) { double p = 0; for (float v : x) p = std::max (p, (double) std::abs (v)); return p; }

int main()
{
    float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
    const auto sound = makeSound (1.5);

    // 1. take lengths and where the blow sits
    {
        v[pLength] = 4; v[pHush] = 500; v[pAfter] = 2;
        std::vector<float> W, WR, B, BR, H, HR;
        check (renderTake (sound.data(), (int) sound.size(), SR, v, 1, partWhole, W, WR), "whole renders");
        check (renderTake (sound.data(), (int) sound.size(), SR, v, 1, partBuild, B, BR), "build renders");
        check (renderTake (sound.data(), (int) sound.size(), SR, v, 1, partBlow, H, HR), "blow renders");
        const int Ls = (int) (4 * SR);
        check ((int) B.size() == Ls, "build only is exactly Length long");
        check ((int) H.size() + Ls == (int) W.size(), "whole = build + blow");
        // the blow take equals the tail of the whole take (same code, same seed)
        double dmax = 0; for (size_t i = 0; i < H.size(); ++i) dmax = std::max (dmax, (double) std::abs (H[i] - W[(size_t) Ls + i]));
        check (dmax < 1e-6, "the blow only is the same as the end of the whole");
        double dm2 = 0; for (size_t i = 0; i < B.size(); ++i) dm2 = std::max (dm2, (double) std::abs (B[i] - W[i]));
        check (dm2 < 1e-6, "the build only is the same as the start of the whole");
        // hush: silence for the last part of the hush
        const double hushStart = 4.0 - 0.5;
        check (rms (W, hushStart + 0.30, 3.99) < 1e-4, "the Hush is silent");
        check (rms (W, 1.0, 3.0) > 0.01, "the build is audible");
        check (rms (W, 4.0, 4.1) > 1.5 * rms (W, 1.0, 1.5), "the blow is louder than the build");
        check (finiteAll (W) && peakOf (W) <= 1.0, "no NaN, no overs");
    }

    // 2. the build changes the way it should
    {
        v[pLength] = 6; v[pHush] = 400; v[pClosed] = 300; v[pSag] = -7; v[pPulseDepth] = 0; v[pShape] = 50;
        std::vector<float> B, BR; renderTake (sound.data(), (int) sound.size(), SR, v, 1, partBuild, B, BR);
        const double h0 = hfRatio (B, 0.3, 0.8), h1 = hfRatio (B, 4.8, 5.4);
        check (h1 < 0.3 * h0, "the filter closes over the build (highs fall)");
        const double z0 = zeroRate (B, 0.3, 0.8), z1 = zeroRate (B, 5.0, 5.5);
        check (z1 < z0, "the pitch sags over the build (sound is darker and slower)");
    }

    // 3. the pulse deepens
    {
        v[pPulseDepth] = 100; v[pSag] = 0; v[pClosed] = 10000; v[pOpen] = 18000; v[pPulse] = 12; v[pLength] = 6; v[pHush] = 0;
        std::vector<float> B, BR; renderTake (sound.data(), (int) sound.size(), SR, v, 1, partBuild, B, BR);
        auto dip = [&] (double a, double b)
        {
            double mn = 1e9, mx = 0;
            for (double t = a; t < b; t += 0.01) { const double e = rms (B, t, t + 0.01); mn = std::min (mn, e); mx = std::max (mx, e); }
            return mn / std::max (1e-9, mx);
        };
        check (dip (5.2, 6.0) < dip (0.2, 1.0) * 0.8, "the pulse cuts deeper toward the end");
    }

    // 4. arc monotonic, and Shape moves it early or late
    {
        auto arcAt = [&] (float shape, double frac)
        {
            float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def;
            p[pShape] = shape; p[pLength] = 5; p[pHush] = 0;
            Voice vo; vo.prepare (SR); vo.begin (sound.data(), (int) sound.size(), Settings::from (p), 1, partWhole);
            const int target = (int) (frac * 5 * SR); double l, r, a = 0, prev = -1; bool mono = true;
            for (int i = 0; i < target; ++i) { vo.next (l, r); a = vo.arc(); if (a < prev - 1e-12) mono = false; prev = a; }
            return std::make_pair (a, mono);
        };
        const auto lo = arcAt (0, 0.5), mid = arcAt (50, 0.5), hi = arcAt (100, 0.5);
        check (lo.second && mid.second && hi.second, "the arc never goes backwards");
        check (lo.first > mid.first && mid.first > hi.first, "low Shape rises early, high Shape rises late");
        check (std::abs (mid.first - 0.5) < 0.02, "Shape 50 is a straight arc");
    }

    // 5. seeds repeat; different seeds differ
    {
        float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def;
        std::vector<float> A, AR, B2, BR2, C, CR;
        renderTake (sound.data(), (int) sound.size(), SR, p, 5, partBlow, A, AR);
        renderTake (sound.data(), (int) sound.size(), SR, p, 5, partBlow, B2, BR2);
        renderTake (sound.data(), (int) sound.size(), SR, p, 6, partBlow, C, CR);
        check (A == B2, "the same seed repeats exactly");
        check (A != C, "another seed gives another blow");
    }

    // 6. every preset, every part, extreme settings: finite and not clipping
    {
        bool ok = true; double worst = 0;
        auto sounds = std::vector<std::vector<float>> { makeSound (0.05), makeSound (0.5), makeSound (3.0) };
        for (auto& pr : presets())
        {
            float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def;
            for (auto& e : pr.values) p[e.first] = e.second;
            p[pLength] = std::min (p[pLength], 5.0f);   // keep the test short
            for (int part = 0; part < 3; ++part)
                for (auto& snd : sounds)
                {
                    std::vector<float> L, R;
                    const bool r = renderTake (snd.data(), (int) snd.size(), SR, p, 3, part, L, R);
                    if (snd.size() < 256) continue;
                    if (! r || ! finiteAll (L) || ! finiteAll (R) || peakOf (L) > 1.0 || peakOf (R) > 1.0) ok = false;
                    worst = std::max (worst, std::max (peakOf (L), peakOf (R)));
                }
        }
        check (ok, "every preset, every part, a short, medium and long sound: finite and within range");
        std::printf ("     loudest preset peak %.3f\n", worst);
        std::vector<float> L, R;
        check (! renderTake (makeSound (0.002).data(), 96, SR, v, 1, partWhole, L, R), "a sound that is too short is refused, not crashed on");
    }

    // 7. extremes of every parameter
    {
        bool ok = true;
        for (int i = 0; i < kNumParams; ++i)
            for (int e = 0; e < 2; ++e)
            {
                float p[kNumParams]; for (int j = 0; j < kNumParams; ++j) p[j] = kParams[j].def;
                p[i] = e ? kParams[i].hi : kParams[i].lo; p[pLength] = std::min (p[pLength], 4.0f);
                std::vector<float> L, R;
                if (! renderTake (sound.data(), (int) sound.size(), SR, p, 1, partWhole, L, R) || ! finiteAll (L) || peakOf (L) > 1.0) { ok = false; std::printf ("     bad: %s %s\n", kParams[i].id, e ? "max" : "min"); }
            }
        check (ok, "every parameter at its minimum and maximum is finite and within range");
    }

    // 8. the engine in the plugin: capture, audition, snap, passthrough
    {
        Dsp d; d.prepare (SR);
        float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def; p[pLength] = 2; p[pHush] = 200; p[pAfter] = 1;
        d.setParams (p);
        double out[8];
        // pass-through
        d.process (0.25, -0.25, out);
        check (std::abs (out[0] - 0.25) < 1e-9 && std::abs (out[1] + 0.25) < 1e-9 && out[2] == 0.0, "the track passes straight through when idle");
        // capture
        d.command (cmdArm);
        const auto snd = makeSound (1.0);
        for (size_t i = 0; i < snd.size(); ++i) d.process (snd[i], snd[i], out);
        for (int i = 0; i < (int) (SR * 1.0); ++i) d.process (0.0, 0.0, out);
        Dsp::View vw; d.fillView (vw);
        check (vw.hasSound, "a sound was captured");
        d.command (cmdPlay); d.fillView (vw);
        check (vw.playing, "the audition starts");
        double peak = 0; int n = 0;
        while (vw.playing && n < (int) (SR * 10))
        {
            d.process (0.0, 0.0, out); peak = std::max (peak, std::abs (out[0])); ++n; if ((n & 1023) == 0) d.fillView (vw);
            if (n == (int) (0.5 * SR)) d.command (cmdSnap);
        }
        check (n < (int) (SR * 5) && peak > 0.05, "the audition ends by itself, and the SNAP button jumps to the blow");
    }

    // 9. speed
    {
        float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def;
        Voice vo; vo.prepare (SR); vo.begin (sound.data(), (int) sound.size(), Settings::from (p), 1, partWhole);
        const auto t0 = std::chrono::steady_clock::now(); long n = 0; double l, r;
        while (! vo.done()) { vo.next (l, r); ++n; }
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf("     %.1f s of sound in %.3f s (%.0fx real time)\n", n / SR, sec, n / SR / sec);
        check (n / SR / sec > 20.0, "renders much faster than real time");
    }

    std::printf ("%d failed\n", fails);
    return fails ? 1 : 0;
}
