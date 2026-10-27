#pragma once

// Bramble's game-ready export (plain C++, no JUCE): a private copy of the
// engine renders one variation, offline, in stereo.
//
//   Sway          a seamless loop of Loop Length seconds: the engine plays a few
//                 seconds in first (gusts and space settle), then the loop's
//                 first moments are crossfaded with what follows its end, so the
//                 last sample runs straight into the first.
//   Brush, Impact a one-shot from the trigger until it has gone quiet.
//
// Variation k (from 0) uses seed + k, so any variation can be made again by
// typing its seed back in.

#include "BrambleDsp.h"
#include <atomic>
#include <memory>
#include <vector>

namespace brm
{
    inline int variationSeed (int seed, int k) { return (seed - 1 + k) % 9999 + 1; }

    inline bool renderVariation (std::vector<float> params, double sr,
                                 const std::vector<float>& memAudio, const std::vector<float>& memMeta,
                                 int k, const std::atomic<bool>& cancel,
                                 std::vector<float>& L, std::vector<float>& R)
    {
        params[(size_t) pSeed] = (float) variationSeed ((int) std::lround (params[(size_t) pSeed]), k);
        params[(size_t) pDry] = 0.0f;       // only the bush
        params[(size_t) pTrigger] = 0.0f;   // the render triggers itself
        params[(size_t) pGo] = 0.0f;
        const int mode = (int) std::lround (params[(size_t) pMode]);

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

        if (mode == modeSway)
        {
            const int loop = (int) (std::max (2.0f, params[(size_t) pLoopLength]) * sr);
            const int xf = std::min (loop / 3, (int) (1.5 * sr));
            const int pre = (int) (4.0 * sr) + lat;
            std::vector<float> l ((size_t) (loop + xf)), r ((size_t) (loop + xf));
            for (int i = 0; i < pre + loop + xf; ++i)
            {
                if ((i & 4095) == 0 && cancel.load()) return false;
                d->process (0.0, 0.0, o);
                if (i >= pre) { l[(size_t) (i - pre)] = (float) o[0]; r[(size_t) (i - pre)] = (float) o[1]; }
            }
            // the start blends in from what follows the end (equal power)
            for (int i = 0; i < xf; ++i)
            {
                const double u = (double) i / xf;
                const double gi = std::sin (u * sk::pi * 0.5), go = std::cos (u * sk::pi * 0.5);
                l[(size_t) i] = (float) (l[(size_t) i] * gi + l[(size_t) (loop + i)] * go);
                r[(size_t) i] = (float) (r[(size_t) i] * gi + r[(size_t) (loop + i)] * go);
            }
            l.resize ((size_t) loop); r.resize ((size_t) loop);
            L = std::move (l); R = std::move (r);
            return true;
        }

        d->command (cmdGo);
        const int maxN = (int) (12.0 * sr);
        L.reserve ((size_t) (sr * 4)); R.reserve ((size_t) (sr * 4));
        for (int i = 0; i < maxN; ++i)
        {
            if ((i & 4095) == 0 && cancel.load()) return false;
            d->process (0.0, 0.0, o);
            if (i >= lat) { L.push_back ((float) o[0]); R.push_back ((float) o[1]); }
            if (i > lat + 256 && (i & 255) == 0 && d->finished()) break;
        }
        // trim the silent end, keep a breath, then a short fade
        size_t end = L.size();
        while (end > 1 && std::abs (L[end - 1]) < 3.0e-5f && std::abs (R[end - 1]) < 3.0e-5f) --end;
        end = std::min (L.size(), end + (size_t) (0.03 * sr));
        L.resize (end); R.resize (end);
        const size_t fade = std::min (end, (size_t) (0.02 * sr));
        for (size_t i = 0; i < fade; ++i) { const float g = (float) i / (float) fade; L[end - 1 - i] *= g; R[end - 1 - i] *= g; }
        return ! L.empty();
    }
}
