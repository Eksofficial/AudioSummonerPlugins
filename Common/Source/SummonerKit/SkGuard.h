#pragma once

// A NaN or infinite sample from a plugin upstream (or from a bug in this one) stays in every filter, delay line and limiter state for
// good. These two helpers are for plugins with their own processor (not SkProcessor, which does this itself): zero the bad input
// samples, and tell whether the output holds a bad one so the engine can be restarted. Plain C++, no allocation.

#include <cmath>

namespace sk::guard
{
    inline bool clean (float* const* ch, int numCh, int n)   // true if anything had to be zeroed
    {
        bool any = false;
        for (int c = 0; c < numCh; ++c)
            for (int i = 0; i < n; ++i)
                if (! std::isfinite (ch[c][i])) { ch[c][i] = 0.0f; any = true; }
        return any;
    }

    inline bool bad (const float* const* ch, int numCh, int n)
    {
        for (int c = 0; c < numCh; ++c)
            for (int i = 0; i < n; ++i)
                if (! std::isfinite (ch[c][i])) return true;
        return false;
    }
}
