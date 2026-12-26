#pragma once
// Cabal's two rooms are Vault's (plugins/console2/Vault): the Reverb effect (FxSpace.h) and the room after Impact's parts (ImpactEngine.h).
// Here: Vault's dials for each of Cabal's five rooms, and the decay by pitch for the window.
#include "../../../console2/Vault/Source/VaultDsp.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace cnc { namespace room
{
    enum { hall, roomy, plate, cave, spring };
    struct Kind
    {
        int algo;                      // Vault's: 0 Hall, 1 Plate, 2 Chamber
        float perMetre;                // the mean delay line against Size / 343 m/s
        float diffusion, highCut, lowCut, early;   // early: against the dial
        float seed;                    // Vault's Room Seed
        float level;                   // set by measurement, so the tail is about as loud as Cabal's own reverb was
    };
    inline const Kind& kind (int k)
    {
        static const Kind r[5] = { { 0, 0.70f, 76, 20000, 20,  1.0f, 11, 1.0f },     // Hall
                                   { 2, 0.45f, 66, 15000, 20,  1.5f, 11, 1.0f },     // Room
                                   { 1, 0.22f, 95, 20000, 20,  0.0f, 11, 0.84f },    // Plate
                                   { 0, 1.15f, 35, 7000,  20,  1.6f, 10, 1.0f },     // Cave
                                   { 1, 0.45f, 20, 4400,  120, 0.0f, 11, 2.8f } };   // Spring
        return r[std::clamp (k, 0, 4)];
    }
    // Vault's line lengths by algorithm (ms at Size multiplier 1): shortest and span
    inline double meanMs (int algo) { static const double m[3] = { 49.0, 16.0, 24.0 }; return m[std::clamp (algo, 0, 2)]; }
    // the Size dial of Vault (0..100) that gives lines of the right mean length for a room `metres` across
    inline float sizeDial (const Kind& K, float metres)
    {
        const double want = K.perMetre * metres / 343.0 * 1000.0 / meanMs (K.algo);
        return (float) (100.0 * std::pow (std::clamp ((want - 0.25) / 2.75, 0.0, 1.0), 1.0 / 1.4));
    }
    inline double meanSeconds (const Kind& K, float metres) { return meanMs (K.algo) * 0.001 * (0.25 + 2.75 * std::pow (sizeDial (K, metres) * 0.01, 1.4)); }

    // every dial of Vault for one of the rooms, wet only
    inline void dials (float* v, int k, float metres, float decay, float preMs, float earlyDb, float motion)
    {
        const Kind& K = kind (k);
        for (int i = 0; i < vlt::kNumParams; ++i) v[i] = vlt::kParams[i].def;
        v[vlt::pAlgo] = (float) K.algo; v[vlt::pSize] = sizeDial (K, metres); v[vlt::pDecay] = std::clamp (decay, 0.1f, 30.0f); v[vlt::pPre] = preMs; v[vlt::pDiff] = K.diffusion;
        v[vlt::pMod] = motion; v[vlt::pHighCut] = K.highCut; v[vlt::pLowCut] = K.lowCut; v[vlt::pSeed] = K.seed; v[vlt::pMix] = 100.0f; v[vlt::pWetOnly] = 1.0f;
        v[vlt::pEarly] = earlyDb <= -59.95f ? 0.0f : std::clamp (125.0f * std::pow (10.0f, earlyDb * 0.05f) * K.early, 0.0f, 100.0f);
    }

    // the decay time at a pitch (seconds): one pass round the room through Vault's three splits (250, 1000 and 4000 Hz)
    inline float decayAt (float hz, float decay, float low, float high, float metres)
    {
        const double pass = std::max (0.004, meanSeconds (kind (hall), metres));
        const double t[4] = { decay * low, decay * std::sqrt ((double) low), decay * std::sqrt ((double) high), decay * high }; double g[4];
        for (int b = 0; b < 4; ++b) g[b] = std::pow (10.0, -3.0 * pass / std::max (0.02, t[b]));
        const double fc[3] = { 250.0, 1000.0, 4000.0 }; double re = g[3], im = 0;
        for (int i = 0; i < 3; ++i) { const double u = hz / fc[i], d = (g[i] - g[i + 1]) / (1.0 + u * u); re += d; im -= d * u; }
        return (float) std::min (120.0, -3.0 * pass / std::log10 (std::min (0.99999, std::sqrt (re * re + im * im))));
    }

    // Impact's room, offline: `x` (stereo, interleaved) comes back as its tail alone, as long as x. It dies by 60 dB in `secs`; the seed is the room.
    inline void tail (std::vector<float>& x, double sr, float secs, std::uint32_t seed)
    {
        auto d = std::make_unique<vlt::Dsp>(); d->prepare (sr);
        float v[vlt::kNumParams]; dials (v, hall, std::clamp (6.0f + 9.0f * secs, 8.0f, 60.0f), secs, 12.0f, -6.0f, 20.0f);
        v[vlt::pHighCut] = 5000.0f; v[vlt::pLowCut] = 120.0f; v[vlt::pSeed] = (float) (1u + seed % 999u);
        d->setBandTimes (1.0, 0.6); d->setParams (v);
        for (size_t i = 0; i + 1 < x.size(); i += 2) { double out[8]; const double in[2] = { x[i], x[i + 1] }; d->processMulti (in, 2, out); x[i] = (float) out[0]; x[i + 1] = (float) out[1]; }
    }
} }
