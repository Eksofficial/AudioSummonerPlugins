#pragma once

// Tank's game exports (plain C++, so the tests can run them): a sound through the tank, or a kick with no sound at all, rendered by a
// private engine. Take 1 is what you hear; the others change the seed (the springs' own lengths, how they slap) and, by Vary Takes, the
// stretch, the chirp, the heat and the force of the kick.

#include "TankDsp.h"
#include <atomic>
#include <memory>
#include <vector>

namespace tnk::render
{
    // the settings of take k (0 = yours)
    inline std::vector<float> variedParams (std::vector<float> p, unsigned int seed, int k)
    {
        p[(size_t) pKick] = 0.0f; p[(size_t) pPull] = 0.0f;
        if (k == 0) return p;
        const double v = p[(size_t) pVary] * 0.01;
        sk::Rng r; r.seed (seed * 40503u + (unsigned int) k * 9176u + 77u);
        auto move = [&] (int i, double by) { p[(size_t) i] = (float) sk::clampd (p[(size_t) i] + by, kParams[i].lo, kParams[i].hi); };
        move (pStretch, 45.0 * v * r.bip()); move (pChirp, 30.0 * v * r.bip()); move (pHeat, 12.0 * v * r.bip());
        move (pForce, 45.0 * v * r.bip()); if (p[(size_t) pForce] < 8.0f) p[(size_t) pForce] = 8.0f;
        p[(size_t) pDecay] = (float) sk::clampd (p[(size_t) pDecay] * std::pow (2.0, 0.5 * v * r.bip()), 0.2, 20.0);
        return p;
    }

    // src empty: a kick alone. The end is cut where it has fallen to -75 dB; a tank that howls on is faded out.
    inline bool renderTake (const std::vector<float>& params, const std::vector<float>& src, double rate, unsigned int seed, int k,
                            std::vector<float>& L, std::vector<float>& R, const std::atomic<bool>* cancel = nullptr)
    {
        if ((int) params.size() < kNumParams) return false;
        const auto p = variedParams (params, seed, k);
        auto d = std::make_unique<Dsp>();
        d->prepare (rate); d->regenerate (seed + (unsigned int) k * 101u); d->setOutput (sk::OutMode::stereo, 0.0); d->setParams (p.data());
        const int lat = d->getLatencySamples(), n = (int) src.size();
        const int total = n + (int) (std::min (14.0, 1.0 + 1.25 * p[(size_t) pDecay]) * rate);
        L.clear(); R.clear(); L.reserve ((size_t) total); R.reserve ((size_t) total);
        double out[8]; int last = 0;
        if (n == 0) d->command (cmdKick);
        for (int i = 0; i < total + lat; ++i)
        {
            if ((i & 2047) == 0 && cancel != nullptr && cancel->load()) return false;
            const double x = i < n ? (double) src[(size_t) i] : 0.0;
            d->process (x, x, out);
            if (i < lat) continue;
            L.push_back ((float) out[0]); R.push_back ((float) out[1]);
            if (std::max (std::abs (out[0]), std::abs (out[1])) > 1.8e-4) last = (int) L.size();
            else if (i > n + lat && (int) L.size() - last > (int) (0.75 * rate)) break;
        }
        if (last < 32) return false;
        const bool ringing = last >= (int) L.size() - 64;
        L.resize ((size_t) last); R.resize ((size_t) last);
        const int fade = std::min (last, (int) ((ringing ? 1.2 : 0.02) * rate));
        for (int i = 0; i < fade; ++i) { const float g = 0.5f - 0.5f * std::cos ((float) sk::pi * (float) i / (float) fade); L[(size_t) (last - 1 - i)] *= g; R[(size_t) (last - 1 - i)] *= g; }
        return true;
    }
}
