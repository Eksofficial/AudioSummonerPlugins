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

    // your sounds, as the processor keeps them (packed: rate, slots, then length / peak / flag per slot; the audio slot after slot),
    // into a private engine at its own rate
    inline void loadPackedMemory (Dsp& d, double sr, const std::vector<float>& audio, const std::vector<float>& meta)
    {
        if (meta.size() < 5) return;
        const double ratio = (meta[0] > 1000.0f ? meta[0] : 48000.0) / sr;
        const int inSlots = std::min ((int) meta[1], (int) (meta.size() - 2) / 3), cap = d.memSlotCap();
        auto& A = d.memAudio(); auto& M = d.memMeta();
        size_t off = 0;
        for (int s = 0; s < inSlots; ++s)
        {
            const int len = (int) meta[(size_t) (2 + s * 3)];
            if (s < kSampleSlots && off + (size_t) len <= audio.size() && len > 0)
            {
                const int outLen = std::min (cap, (int) (len / ratio));
                sk::resampleSinc (audio.data() + off, len, ratio, A.data() + (size_t) s * (size_t) cap, outLen);
                M[(size_t) (s * 3)] = (float) outLen; M[(size_t) (s * 3 + 1)] = meta[(size_t) (3 + s * 3)]; M[(size_t) (s * 3 + 2)] = meta[(size_t) (4 + s * 3)];
            }
            off += (size_t) std::max (0, len);
        }
        d.memorySwapped();
    }

    inline bool renderVariation (std::vector<float> params, double sr, int k, const std::atomic<bool>& cancel,
                                 std::vector<float>& L, std::vector<float>& R,
                                 const std::vector<float>& memAudio = {}, const std::vector<float>& memMeta = {})
    {
        params[(size_t) pSeed] = (float) variationSeed ((int) std::lround (params[(size_t) pSeed]), k);
        params[(size_t) pDry] = 0.0f;          // only the movement
        params[(size_t) pTrigger] = (float) tMove;
        params[(size_t) pStep] = 0.0f;
        params[(size_t) pMoveOn] = 1.0f;

        auto d = std::make_unique<Dsp>();
        d->prepare (sr);
        d->regenerate (1u);
        loadPackedMemory (*d, sr, memAudio, memMeta);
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
