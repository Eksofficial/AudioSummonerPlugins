#pragma once

// Shared by the Conflux engine files (plain C++, no JUCE).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "ConfluxParams.h"
#include "ConfluxClock.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace cfx
{
    using sk::clampd;
    using sk::dbToLin;

    // normalised (0..1, linear in the parameter's range) value of an effective parameter
    inline double nrm (const double* e, int p)
    {
        const auto& I = kParams[p];
        return clampd ((e[p] - I.lo) / (I.hi - I.lo), 0.0, 1.0);
    }
}
