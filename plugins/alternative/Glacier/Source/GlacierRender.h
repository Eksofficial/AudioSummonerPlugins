#pragma once

// The game export: one variation of a sound through the plugin, offline, with its own copy of the engine. Plain C++.
#include "GlacierDsp.h"
#include <atomic>
#include <memory>

namespace glacier
{
    // ice: the "Your sound" ice (may be empty). Each seed also moves the start, the stretch, the shift and the frozen moment a little.
    inline bool renderVariation (std::vector<float> p, unsigned int seed, double sr, const std::vector<float>& ice, const std::vector<float>& sound,
                                 std::vector<float>& L, std::vector<float>& R, const std::atomic<bool>* cancel = nullptr)
    {
        L.clear(); R.clear(); if (sound.empty() || (int) p.size() < kNumParams) return false;
        sk::Rng r; r.seed (seed * 2654435761u + 7u);
        p[pStart] = (float) sk::clampd (p[pStart] + 4.0 * r.uni(), 0.0, 95.0);
        p[pStretch] = (float) sk::clampd (p[pStretch] * (1.0 + 0.07 * r.bip()), 25.0, 400.0);
        p[pShift] = (float) sk::clampd (p[pShift] * (1.0 + 0.10 * r.bip()), -100.0, 100.0);
        p[pMoment] = (float) sk::clampd (p[pMoment] + 8.0 * r.bip(), 0.0, 100.0);
        p[pTide] = (float) sk::clampd (p[pTide] * (1.0 + 0.08 * r.bip()), 10.0, 1000.0);
        auto d = std::make_unique<Dsp>(); d->prepare (sr); d->regenerate (seed); d->setOutput (sk::OutMode::stereo, 0);
        if (! ice.empty())
        {
            const size_t n = std::min (ice.size(), (size_t) d->memSlotCap());
            std::copy (ice.begin(), ice.begin() + (long) n, d->memAudio().begin()); d->memMeta()[0] = (float) n; d->memorySwapped();
        }
        d->setParams (p.data());
        const int lat = d->getLatencySamples(), longest = (int) (sound.size() + 24.0 * sr), quietFor = (int) (0.5 * sr);
        int quiet = 0;
        for (int i = 0; i < longest; ++i)
        {
            if ((i & 1023) == 0 && cancel != nullptr && cancel->load()) return false;
            if (i == (int) sound.size() + (int) (0.5 * sr) && p[pFreeze] > 0.5f) { p[pFreeze] = 0.0f; d->setParams (p.data()); }   // a frozen ring is let go, so the file ends
            const double x = i < (int) sound.size() ? sound[(size_t) i] : 0.0; double o[8]; d->process (x, x, o);
            if (i >= lat) { L.push_back ((float) o[0]); R.push_back ((float) o[1]); }
            quiet = std::abs (o[0]) + std::abs (o[1]) < 2.0e-4 ? quiet + 1 : 0;
            if (i > (int) sound.size() + lat && quiet > quietFor) break;
        }
        size_t end = L.size(); while (end > 1 && std::abs (L[end - 1]) < 1.0e-4f && std::abs (R[end - 1]) < 1.0e-4f) --end;
        end = std::min (L.size(), end + (size_t) (0.01 * sr)); L.resize (end); R.resize (end);
        const size_t fade = std::min (end, (size_t) (0.01 * sr)); for (size_t i = 0; i < fade; ++i) { const float g = (float) i / (float) fade; L[end - 1 - i] *= g; R[end - 1 - i] *= g; }
        return end > 1;
    }
}
