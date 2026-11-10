#pragma once

// Plate's game-ready export (plain C++, no JUCE): a private copy of the engine
// moves for Length seconds offline in stereo, then stops and the last contacts
// are left to ring out. Variation k (from 0) uses seed + k, so any variation can
// be made again by typing its seed back in.

#include "PlateDsp.h"
#include <atomic>
#include <memory>
#include <vector>

namespace plt
{
    inline int variationSeed (int seed, int k) { return (seed - 1 + k) % 9999 + 1; }

    inline bool renderVariation (std::vector<float> params, double sr, int k, const std::atomic<bool>& cancel,
                                 std::vector<float>& L, std::vector<float>& R)
    {
        params[(size_t) pSeed] = (float) variationSeed ((int) std::lround (params[(size_t) pSeed]), k);
        params[(size_t) pDry] = 0.0f;          // only the movement
        params[(size_t) pTrigger] = (float) tMove;
        params[(size_t) pStep] = 0.0f;
        params[(size_t) pMoveOn] = 1.0f;

        auto d = std::make_unique<Dsp>();
        d->prepare (sr);
        d->regenerate (1u);
        d->setOutput (sk::OutMode::stereo, 0.0);
        d->setParams (params.data());
        d->setTransport (120.0, 0.0, true);
        const int lat = d->getLatencySamples();

        const int walkN = (int) (std::max (2.0f, params[(size_t) pLength]) * sr);
        const int maxN = walkN + (int) (4.0 * sr);
        L.clear(); R.clear();
        L.reserve ((size_t) maxN); R.reserve ((size_t) maxN);
        double o[8];
        for (int i = 0; i < maxN + lat; ++i)
        {
            if ((i & 4095) == 0 && cancel.load()) return false;
            if (i == walkN) { params[(size_t) pMoveOn] = 0.0f; d->setParams (params.data()); d->setTransport (120.0, 0.0, false); }   // the last contacts ring out
            d->process (0.0, 0.0, o);
            if (i >= lat) { L.push_back ((float) o[0]); R.push_back ((float) o[1]); }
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
