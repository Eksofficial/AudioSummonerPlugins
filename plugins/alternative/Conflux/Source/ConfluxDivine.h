#pragma once

// Divination: a seed builds a Ritual. STUB for the contract: the engine agent replaces this.
//   divine (seed, current, out): both arrays hold kNumParams plain parameter values. 'out' gets 'current' with the
//   Ritual's parameters replaced (slots, lanes, Invocation controls inside musical ranges, Bindings, Sigil targets /
//   depths / shapes, macros, pad); the master row, Mix / Output / Ceiling, tempo and Sync To Host are left as they are.
//   The same seed always gives the same 'out'. Never returns an empty ring.

#include "ConfluxParams.h"
#include <cstdint>

namespace cfx
{
    inline void divine (uint32_t seed, const float* current, float* out)
    {
        (void) seed;
        for (int i = 0; i < kNumParams; ++i) out[i] = current[i];
    }
}
