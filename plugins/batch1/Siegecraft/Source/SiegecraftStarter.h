#pragma once

// Siegecraft 2.14.0: STARTER SOUNDS. Siegecraft plays your sounds; with none loaded and nothing played into its
// track it is silent. The starter kit is made the same way Build From Input makes its sounds: a short take of
// plain synthetic material (struck metal, thumps, low drums, a brassy swell, wind, whooshes, hoof-like triplets)
// is played into a private copy of the engine, whose forge turns what it hears into the eight banks.
// Plain C++ (no JUCE): the editor runs it on a background thread, the offline test runs it as is.

#include "SiegecraftDsp.h"
#include <cmath>
#include <memory>
#include <vector>

namespace sgc::starter
{
    // the take: about 30 s of material, the same every time (a fixed seed)
    inline std::vector<float> take (double sr)
    {
        sk::Rng r; r.seed (20261221u);
        const double tau = 6.283185307179586;
        const int n = (int) (30.0 * sr);
        std::vector<float> x ((size_t) n, 0.0f);
        auto add = [&] (double at, double len, auto&& f)
        {
            const int a = (int) (at * sr), e = std::min (n, a + (int) (len * sr));
            for (int i = std::max (0, a); i < e; ++i) x[(size_t) i] += (float) f ((i - a) / sr);
        };
        // 0-6 s: struck metal (a sharp noise burst and inharmonic partials that ring)
        for (int k = 0; k < 9; ++k)
        {
            const double f0 = r.range (900.0, 2400.0), g = r.range (0.35, 0.6), d = r.range (0.12, 0.35);
            add (0.3 + k * 0.62 + r.range (0.0, 0.1), 1.2, [&, f0, g, d] (double t)
            {
                const double e = std::exp (-t / d), c = std::exp (-t / 0.004);
                return g * (e * (0.5 * std::sin (tau * f0 * t) + 0.3 * std::sin (tau * f0 * 2.76 * t) + 0.2 * std::sin (tau * f0 * 5.4 * t)) + 0.8 * c * r.bip());
            });
        }
        // 6-10 s: thumps and booms (a falling sine under noise)
        for (int k = 0; k < 5; ++k)
        {
            const double f0 = r.range (55.0, 90.0), g = r.range (0.5, 0.7), d = k % 2 ? 0.25 : 0.7;
            add (6.2 + k * 0.8, 2.0, [&, f0, g, d] (double t)
            {
                const double f = f0 * (1.0 + 1.5 * std::exp (-t / 0.03));
                return g * std::exp (-t / d) * (std::sin (tau * f * t) + 0.35 * r.bip() * std::exp (-t / 0.05));
            });
        }
        // 10-13 s: low drums (a tuned skin with a slap)
        for (int k = 0; k < 6; ++k)
            add (10.2 + k * 0.45, 0.9, [&] (double t)
            {
                const double f = 110.0 * (1.0 + 0.4 * std::exp (-t / 0.02));
                return 0.55 * std::exp (-t / 0.18) * (std::sin (tau * f * t) + 0.25 * std::sin (tau * 1.6 * f * t)) + 0.2 * std::exp (-t / 0.01) * r.bip();
            });
        // 13-17 s: a brassy swell (a few detuned saw-like harmonics)
        add (13.2, 3.6, [&] (double t)
        {
            const double env = std::min (1.0, t / 0.4) * std::min (1.0, (3.6 - t) / 0.5);
            double s = 0.0;
            for (int h = 1; h <= 8; ++h) s += std::sin (tau * 146.8 * h * t * (1.0 + 0.002 * std::sin (tau * 5.0 * t))) / h;
            return 0.22 * env * s;
        });
        // 17-22 s: wind and a far crowd (slow-swelling noise)
        {
            double lp = 0.0, lp2 = 0.0;
            add (17.2, 4.6, [&] (double t)
            {
                const double env = std::min (1.0, t / 0.8) * std::min (1.0, (4.6 - t) / 0.8) * (0.6 + 0.4 * std::sin (tau * 0.4 * t));
                lp += 0.06 * (r.bip() - lp); lp2 += 0.02 * (lp - lp2);
                return 0.9 * env * (lp + 2.0 * lp2);
            });
        }
        // 22-26 s: whooshes (noise through a sweeping band)
        for (int k = 0; k < 4; ++k)
        {
            double y1 = 0.0, y2 = 0.0;
            add (22.2 + k * 0.95, 0.8, [&, y1, y2] (double t) mutable
            {
                const double fc = 400.0 + 3000.0 * std::sin (3.14159 * t / 0.8), q = 4.0;
                const double w = tau * fc / sr, al = std::sin (w) / (2.0 * q);
                const double in = r.bip();
                const double y = (al * in + 2.0 * std::cos (w) * y1 - (1.0 - al) * y2) / (1.0 + al);
                y2 = y1; y1 = y;
                return 2.5 * std::sin (3.14159 * t / 0.8) * y;
            });
        }
        // 26-30 s: hoof-like triplets (short dull knocks in threes)
        for (int k = 0; k < 6; ++k)
            for (int j = 0; j < 3; ++j)
                add (26.2 + k * 0.6 + j * 0.09, 0.15, [&] (double t)
                {
                    return 0.5 * std::exp (-t / 0.02) * (std::sin (tau * 320.0 * t) + 0.6 * r.bip());
                });
        // keep the peak at about -3 dBFS
        float pk = 1.0e-6f;
        for (auto v : x) pk = std::max (pk, std::abs (v));
        for (auto& v : x) v *= 0.7f / pk;
        return x;
    }

    struct Kit { double rate = 48000.0; std::vector<std::vector<float>> audio; std::vector<float> peak; };

    // Plays the take into a private engine with Build From Input on and returns every slot it built
    // (an empty vector where it built none). `cancel` is polled now and then.
    template <class Cancel>
    inline bool build (double sr, Kit& kit, Cancel&& cancelled)
    {
        auto d = std::make_unique<Dsp>();
        d->prepare (sr);
        d->regenerate (7u);
        d->setOutput (sk::OutMode::stereo, 0.0);
        std::vector<float> v (kNumParams);
        for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
        for (int p : { (int) pWall, (int) pArchers, (int) pCavalry, (int) pSiege, (int) pMurmur, (int) pRoar, (int) pDrums, (int) pHorns }) v[(size_t) p] = 0.0f;   // only the forge runs
        v[pFromInput] = 1.0f;
        d->setParams (v.data());
        const auto x = take (sr);
        double out[8];
        for (size_t i = 0; i < x.size() + (size_t) (2.0 * sr); ++i)
        {
            if ((i & 4095) == 0 && cancelled()) return false;
            const double s = i < x.size() ? (double) x[i] : 0.0;
            d->process (s, s, out);
        }
        const int cap = d->memSlotCap();
        auto& a = d->memAudio();
        auto& m = d->memMeta();
        kit.rate = sr;
        kit.audio.assign ((size_t) Dsp::SLOTS, {});
        kit.peak.assign ((size_t) Dsp::SLOTS, 0.0f);
        int made = 0;
        for (int s = 0; s < Dsp::SLOTS && (int) m.size() >= (s + 1) * 3; ++s)
        {
            const int len = std::min (cap, (int) m[(size_t) (s * 3)]);
            if (len <= 64) continue;
            kit.audio[(size_t) s].assign (a.begin() + (long) s * cap, a.begin() + (long) s * cap + len);
            kit.peak[(size_t) s] = m[(size_t) (s * 3 + 1)];
            ++made;
        }
        return made > 0;
    }
}
