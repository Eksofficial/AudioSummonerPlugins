#pragma once

// Delve's exports (plain C++, no JUCE): for one place, four seamless loops of exactly the same length (Calm, Tense, Combat, and the
// bed alone) and the eight one-shots. A private copy of the engine runs in exact mode: one pass of Loop Length is thrown away (the
// tails of the events and the room settle), the next is the loop, so it repeats without a seam and the events in it repeat too.

#include "DelveDsp.h"
#include <atomic>
#include <memory>
#include <vector>

namespace dlv
{
    enum LoopState { loopCalm = 0, loopTense, loopCombat, loopBed, kLoopStates };
    inline const char* const kLoopNames[kLoopStates] = { "Calm loop", "Tense loop", "Combat loop", "Bed only loop" };

    inline bool renderLoop (std::vector<float> params, double sr, int loc, int state, const std::atomic<bool>& cancel,
                            std::vector<float>& L, std::vector<float>& R)
    {
        auto at = [&] (int k) -> float& { return params[(size_t) lp (loc, k)]; };
        params[(size_t) pLoc] = (float) (loc + 1);
        params[(size_t) pDry] = 0.0f; params[(size_t) pRun] = 1.0f; params[(size_t) pTension] = 0.0f; params[(size_t) pCombat] = 0.0f;
        params[(size_t) pRest] = 0.0f; params[(size_t) pBloodied] = 0.0f;   // (the loops are the place itself; the table's states stay out)
        switch (state)
        {
            case loopCalm:   at (lDread) = std::min (at (lDread), 12.0f); break;
            case loopTense:  at (lDread) = std::max (at (lDread), 70.0f); break;
            case loopCombat: at (lDread) = 100.0f; params[(size_t) pCombat] = 1.0f; break;
            default:         at (lEvRate) = 0.0f; at (lEnemy) = 0.0f; at (lDread) = std::min (at (lDread), 30.0f); break;
        }
        auto d = std::make_unique<Dsp>();
        d->prepare (sr);
        d->setOutput (sk::OutMode::stereo, 0.0);
        d->setExact (true);
        d->setParams (params.data());
        const int N = d->loopSamples(), lat = d->getLatencySamples();
        L.clear(); R.clear(); L.reserve ((size_t) N); R.reserve ((size_t) N);
        double o[8];
        for (int i = 0; i < 2 * N + lat; ++i)
        {
            if ((i & 4095) == 0 && cancel.load()) return false;
            d->process (0.0, 0.0, o);
            if (i >= N + lat) { L.push_back ((float) o[0]); R.push_back ((float) o[1]); }
        }
        return (int) L.size() == N;
    }

    inline bool renderPad (std::vector<float> params, double sr, int loc, int pad, const std::atomic<bool>& cancel,
                           std::vector<float>& L, std::vector<float>& R)
    {
        auto at = [&] (int k) -> float& { return params[(size_t) lp (loc, k)]; };
        params[(size_t) pLoc] = (float) (loc + 1);
        params[(size_t) pDry] = 0.0f; params[(size_t) pRun] = 1.0f; params[(size_t) pTension] = 0.0f; params[(size_t) pCombat] = 0.0f;
        at (lDrone) = 0.0f; at (lAir) = 0.0f; at (lWeight) = 0.0f; at (lEvRate) = 0.0f; at (lEnemy) = 0.0f; at (lDread) = 0.0f;   // an empty place: only the one-shot
        auto d = std::make_unique<Dsp>();
        d->prepare (sr);
        d->setOutput (sk::OutMode::stereo, 0.0);
        d->setExact (true);
        d->setParams (params.data());
        const int lat = d->getLatencySamples();
        double o[8];
        for (int i = 0; i < (int) (0.2 * sr); ++i) d->process (0.0, 0.0, o);
        d->command (cmdPad0 + pad);
        L.clear(); R.clear();
        const int maxN = (int) (12.0 * sr);
        int quiet = 0;
        for (int i = 0; i < maxN + lat; ++i)
        {
            if ((i & 4095) == 0 && cancel.load()) return false;
            d->process (0.0, 0.0, o);
            if (i >= lat)
            {
                L.push_back ((float) o[0]); R.push_back ((float) o[1]);
                quiet = (std::abs (o[0]) < 2.0e-5 && std::abs (o[1]) < 2.0e-5) ? quiet + 1 : 0;
                if (quiet > (int) (0.4 * sr) && i > (int) (0.5 * sr)) break;
            }
        }
        size_t end = L.size();
        while (end > 1 && std::abs (L[end - 1]) < 2.0e-5f && std::abs (R[end - 1]) < 2.0e-5f) --end;
        end = std::min (L.size(), end + (size_t) (0.05 * sr));
        L.resize (end); R.resize (end);
        const size_t fade = std::min (end, (size_t) (0.02 * sr));
        for (size_t i = 0; i < fade; ++i) { const float g = (float) i / (float) fade; L[end - 1 - i] *= g; R[end - 1 - i] *= g; }
        return ! L.empty();
    }
}
