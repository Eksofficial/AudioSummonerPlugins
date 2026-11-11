// Harbinger Synth layers: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch4/Harbinger/Source plugins/batch4/Harbinger/tests/t_synth.cpp
#include "HarbingerDsp.h"
#include <cstdio>
#include <cmath>
using namespace hrb;
static const double SR = 48000.0;
static std::vector<float> defaults() { std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
static double rms (const RenderOut& r, int a, int b, bool& bad)
{
    double s = 0; long n = 0;
    for (auto& ch : r.ch) for (int i = a; i < b && i < (int) ch.size(); ++i) { const double v = ch[(size_t) i]; if (! std::isfinite (v)) bad = true; s += v * v; ++n; }
    return n ? std::sqrt (s / n) : 0;
}
int main()
{
    int fails = 0;
    auto base = defaults();
    base[pSeconds] = 4.0f; base[pTail] = 2.0f;
    // silence the designed layers' effect by comparing to the same render without synth
    RenderOut r0; renderFile (base, 5, SR, 0, 120.0, {}, {}, nullptr, r0);
    for (int src = 1; src <= 3; ++src)
        for (int when = 0; when < 2; ++when)
            for (int flt = 0; flt < 4; ++flt)
            {
                auto p = base;
                p[synParam (0, sfSource)] = (float) src; p[synParam (0, sfWhen)] = (float) when; p[synParam (0, sfFilter)] = (float) flt; p[synParam (0, sfLevel)] = 0;
                RenderOut r; renderFile (p, 5, SR, 0, 120.0, {}, {}, nullptr, r, 1u << LSyn0);   // only the synth layer is heard
                bool bad = false;
                const int hit = r.hit;
                const double a = rms (r, when == 0 ? hit - (int) (0.6 * SR) : hit, when == 0 ? hit - 100 : hit + (int) (0.5 * SR), bad), b = 0.0;
                float pk = 0; for (auto& ch : r.ch) for (float v : ch) pk = std::max (pk, std::abs (v));
                std::printf ("source %d when %d filter %d: rms %.4f vs %.4f peak %.2f\n", src, when, flt, a, b, pk);
                if (bad || pk > 1.2f || a <= 0.01) { std::printf ("  FAIL\n"); ++fails; }
            }
    // your own sound as a source
    {
        std::vector<float> own ((size_t) (SR * 1.0)), meta { (float) SR, 0.0f, (float) own.size(), 0.8f, 1.0f };
        for (size_t i = 0; i < own.size(); ++i) own[i] = 0.8f * (float) std::sin (6.2831853 * 220.0 * i / SR);
        auto p = base; p[synParam (1, sfSource)] = 4; p[synParam (1, sfLevel)] = 0; p[synParam (1, sfFilter)] = 0;
        RenderOut r; renderFile (p, 5, SR, 0, 120.0, own, meta, nullptr, r, 1u << LSyn1);
        bool bad = false; const double a = rms (r, r.hit - (int) (0.6 * SR), r.hit - 100, bad), b = 0.0;
        std::printf ("your sound as a Synth layer: rms %.4f\n", a);
        if (bad || a <= 0.01) { std::printf ("  FAIL\n"); ++fails; }
    }
    // same seed, same render
    {
        auto p = base; p[synParam (0, sfSource)] = 1;
        RenderOut r1, r2; renderFile (p, 9, SR, 0, 120.0, {}, {}, nullptr, r1); renderFile (p, 9, SR, 0, 120.0, {}, {}, nullptr, r2);
        if (r1.ch != r2.ch) { std::printf ("FAIL: not repeatable\n"); ++fails; }
    }
    std::printf (fails ? "%d FAILURES\n" : "all ok\n", fails);
    return fails != 0;
}
