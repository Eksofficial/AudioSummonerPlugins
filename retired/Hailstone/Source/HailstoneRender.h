#pragma once

// The game export: one variation of a sound through the plugin, offline, with its own copy of the engine. Plain C++.
#include "HailstoneDsp.h"

namespace hail
{
    // Humanise is raised to at least 30 % for a set, so that files with different seeds differ in time and level as well as in their shards.
    inline bool renderVariation (std::vector<float> p, unsigned int seed, double sr, double bpm, const std::vector<float>& sound, std::vector<float>& L, std::vector<float>& R, const std::atomic<bool>* cancel = nullptr)
    {
        L.clear(); R.clear(); if (sound.empty() || (int) p.size() < kNumParams) return false;
        p[pHuman] = std::max (30.0f, p[pHuman]);
        auto d = std::make_unique<Dsp>(); d->prepare (sr); d->regenerate (seed); d->setTransport (bpm, 0, true); d->setOutput (OutMode::stereo, 0); d->setParams (p.data());
        const int lat = d->getLatencySamples(), longest = (int) (sound.size() + 30.0 * sr);
        double run = 0;
        for (int i = 0; i < longest; ++i)
        {
            if ((i & 1023) == 0) { if (cancel != nullptr && cancel->load()) return false; d->setParams (p.data()); }
            const double x = i < (int) sound.size() ? sound[(size_t) i] : 0.0; double o[8]; d->process (x, x, o);
            if (i >= lat) { L.push_back ((float) o[0]); R.push_back ((float) o[1]); }
            run = std::max (std::abs (o[0]) + std::abs (o[1]), run * 0.9998);
            if (i > (int) sound.size() + lat && d->finished() && run < 3.0e-5) break;
        }
        size_t end = L.size(); while (end > 1 && std::abs (L[end - 1]) < 1.0e-4f && std::abs (R[end - 1]) < 1.0e-4f) --end;
        end = std::min (L.size(), end + (size_t) (0.01 * sr)); L.resize (end); R.resize (end);
        const size_t fade = std::min (end, (size_t) (0.008 * sr)); for (size_t i = 0; i < fade; ++i) { const float g = (float) i / (float) fade; L[end - 1 - i] *= g; R[end - 1 - i] *= g; }
        return end > 1;
    }
}
