#pragma once

// Conflux engine. STUB for the contract: passes audio through and fills an empty View.
// The engine agent replaces this file (see the build brief).

#include "ConfluxCommon.h"
#include "ConfluxView.h"
#include "InvCore.h"
#include "InvTime.h"
#include "InvMore.h"

namespace cfx
{
    class Dsp
    {
    public:
        using View = cfx::View;
        void prepare (double) {}
        void reset() {}
        int getLatencySamples() const { return 0; }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}
        void command (int) {}
        void setParams (const float*) {}
        void setTransport (double, double, bool) {}
        inline void process (double inL, double inR, double* out)
        {
            for (int i = 0; i < 8; ++i) out[i] = 0.0;
            out[0] = inL; out[1] = inR;
        }
        void fillView (View& v) const { v = View(); for (auto& s : v.slot) s = -1; for (auto& s : v.lane) s = -1; }
    };
}
