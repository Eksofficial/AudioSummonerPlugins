#pragma once
// Cabal: plays the swell before the hit (made by CabalSwell.h): a stereo recording that each new note starts, beside the eight layers and after
// their effects, into the front pair. It keeps its length on every key. Plain C++, no allocation, no JUCE.
#include "CabalSpirit.h"
#include <algorithm>
#include <array>

namespace cnc
{
    struct SwellPlay
    {
        void reset() { for (auto& p : play) p = {}; }
        // sample: the note's place in the block that process() gets next; keys struck together share one
        void hit (int sample, float velocity)
        {
            const float g = 0.45f + 0.55f * std::min (1.0f, std::max (0.0f, velocity));
            One* free = &play[0];
            for (auto& p : play) { if (p.at == 0 && p.wait == sample) return; if (p.at < 0) { free = &p; break; } if (p.at > free->at) free = &p; }
            *free = { 0, sample, g };
        }
        void process (float* const ch[8], const Recording* r, float gain, double sr, int n)
        {
            for (auto& p : play)
            {
                if (p.at < 0) continue;
                if (r == nullptr || r->L.size() < 2) { p.at = -1; continue; }
                const double step = r->sr / sr; const size_t len = r->L.size(); const float* L = r->L.data(); const float* R = r->R.size() == len ? r->R.data() : L; const float g = gain * p.g;
                for (int i = p.wait; i < n; ++i)
                {
                    const size_t k = (size_t) p.at; if (k + 1 >= len) { p.at = -1; break; }
                    const float f = (float) (p.at - (double) k); ch[0][i] += g * (L[k] + f * (L[k + 1] - L[k])); ch[1][i] += g * (R[k] + f * (R[k + 1] - R[k])); p.at += step;
                }
                p.wait = 0;
            }
        }
    private:
        struct One { double at = -1; int wait = 0; float g = 0; };
        std::array<One, 4> play {};
    };
}
