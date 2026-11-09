#pragma once

// Wayfarer's game-ready export (plain C++, no JUCE): a private copy of the
// engine walks for Length seconds, offline, in stereo, and the last steps are
// left to ring out. Variation k (from 0) uses seed + k, so any variation can be
// made again by typing its seed back in.

#include "WayfarerDsp.h"
#include <atomic>
#include <memory>
#include <vector>

namespace wyf
{
    inline int variationSeed (int seed, int k) { return (seed - 1 + k) % 9999 + 1; }

    inline bool renderVariation (std::vector<float> params, double sr,
                                 const std::vector<float>& memAudio, const std::vector<float>& memMeta,
                                 int k, const std::atomic<bool>& cancel,
                                 std::vector<float>& L, std::vector<float>& R)
    {
        params[(size_t) pSeed] = (float) variationSeed ((int) std::lround (params[(size_t) pSeed]), k);
        params[(size_t) pDry] = 0.0f;       // only the steps
        params[(size_t) pTrigger] = 0.0f;   // the render walks by itself
        params[(size_t) pStep] = 0.0f;
        params[(size_t) pWalk] = 1.0f;

        auto d = std::make_unique<Dsp>();
        d->prepare (sr);
        d->regenerate (1u);
        if (memMeta.size() >= 5 && memMeta[2] > 0.0f)
        {
            auto& a = d->memAudio();
            auto& m = d->memMeta();
            const int cap = d->memSlotCap();
            const double ratio = memMeta[0] > 1000.0f ? memMeta[0] / sr : 1.0;
            const int srcLen = std::min ((int) memMeta[2], (int) memAudio.size());
            const int len = std::min (cap, (int) (srcLen / ratio));
            sk::resampleSinc (memAudio.data(), srcLen, ratio, a.data(), len);
            m[0] = (float) len; m[1] = memMeta[3]; m[2] = memMeta[4];
            d->memorySwapped();
        }
        d->setOutput (sk::OutMode::stereo, 0.0);
        d->setParams (params.data());
        const int lat = d->getLatencySamples();
        L.clear(); R.clear();
        double o[8];

        const int walkN = (int) (std::max (2.0f, params[(size_t) pLength]) * sr);
        const int maxN = walkN + (int) (6.0 * sr);
        L.reserve ((size_t) maxN); R.reserve ((size_t) maxN);
        for (int i = 0; i < maxN; ++i)
        {
            if ((i & 4095) == 0 && cancel.load()) return false;
            if (i == walkN) { params[(size_t) pWalk] = 0.0f; d->setParams (params.data()); }   // the last step rings out
            d->process (0.0, 0.0, o);
            if (i >= lat) { L.push_back ((float) o[0]); R.push_back ((float) o[1]); }
            if (i > walkN + lat + 256 && (i & 255) == 0 && d->finished()) break;
        }
        size_t end = L.size();
        while (end > 1 && std::abs (L[end - 1]) < 3.0e-5f && std::abs (R[end - 1]) < 3.0e-5f) --end;
        end = std::min (L.size(), end + (size_t) (0.03 * sr));
        L.resize (end); R.resize (end);
        const size_t fade = std::min (end, (size_t) (0.02 * sr));
        for (size_t i = 0; i < fade; ++i) { const float g = (float) i / (float) fade; L[end - 1 - i] *= g; R[end - 1 - i] *= g; }
        return ! L.empty();
    }
}
