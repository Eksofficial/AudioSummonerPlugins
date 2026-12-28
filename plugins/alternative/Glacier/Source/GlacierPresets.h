#pragma once

#include "GlacierParams.h"
#include <vector>

namespace glacier
{
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Glass Cavern", {} },
            { "First Frost", { { pIce, iceFrost }, { pMix, 35 }, { pStretch, 130 }, { pWidth, 90 } } },
            { "Crevasse", { { pIce, iceSlab }, { pMix, 45 }, { pStretch, 150 }, { pMode, 0 }, { pShift, -8 }, { pRange, 1 }, { pCurrent, 45 }, { pTide, 280 }, { pTone, 4000 } } },
            { "Calving", { { pIce, iceCrack }, { pMix, 55 }, { pStretch, 250 }, { pShift, -20 }, { pRange, 1 }, { pCurrent, 40 }, { pTide, 190 }, { pTone, 5000 }, { pDuck, 4 } } },
            { "Meltwater", { { pIce, iceDrip }, { pMix, 45 }, { pCurrent, 55 }, { pTide, 230 }, { pShift, 3 }, { pRange, 1 }, { pWidth, 80 } } },
            { "Endless Rise", { { pIce, iceGlass }, { pMix, 45 }, { pCurrent, 82 }, { pTide, 140 }, { pShift, 30 }, { pRange, 1 }, { pTone, 12000 }, { pLowCut, 120 } } },
            { "Endless Fall", { { pIce, iceGlass }, { pMix, 45 }, { pCurrent, 82 }, { pTide, 170 }, { pShift, -25 }, { pRange, 1 }, { pTone, 8000 } } },
            { "Slow Thaw", { { pIce, iceSlab }, { pMix, 40 }, { pCurrent, 70 }, { pTide, 600 }, { pShift, 15 }, { pRange, 0 }, { pSplit, 200 }, { pWidth, 90 } } },
            { "Ice Bells", { { pIce, iceGlass }, { pMix, 50 }, { pMode, 1 }, { pShift, 26 }, { pRange, 2 }, { pStretch, 80 }, { pCurrent, 25 }, { pTide, 90 } } },
            { "Frozen Machine", { { pIce, iceCrack }, { pMix, 55 }, { pMode, 1 }, { pShift, 9 }, { pRange, 2 }, { pStretch, 60 }, { pCurrent, 55 }, { pTide, 35 }, { pTone, 9000 } } },
            { "Backwards Winter", { { pIce, iceGlass }, { pMix, 55 }, { pReverse, 1 }, { pStretch, 80 }, { pMelt, 10 } } },
            { "Indrawn Crack", { { pIce, iceCrack }, { pMix, 60 }, { pReverse, 1 }, { pStretch, 300 }, { pShift, -6 }, { pRange, 1 } } },
            { "Short Shard", { { pIce, iceCrack }, { pMix, 40 }, { pLength, 30 }, { pMelt, 40 }, { pStretch, 80 }, { pWidth, 70 } } },
            { "Held Breath", { { pIce, iceGlass }, { pMix, 60 }, { pFreeze, 1 }, { pMoment, 12 }, { pDrift, 25 } } },
            { "Under The Glacier", { { pIce, iceSlab }, { pMix, 55 }, { pFreeze, 1 }, { pMoment, 30 }, { pDrift, 60 }, { pShift, -4 }, { pRange, 1 }, { pCurrent, 40 }, { pTide, 420 }, { pTone, 1800 } } },
            { "Aurora", { { pIce, iceFrost }, { pMix, 55 }, { pFreeze, 1 }, { pMoment, 40 }, { pDrift, 90 }, { pShift, 12 }, { pRange, 0 }, { pSplit, 200 }, { pCurrent, 60 }, { pTide, 330 }, { pWidth, 100 } } },
            { "Far Ridge", { { pIce, iceSlab }, { pMix, 70 }, { pDistance, 45 }, { pStretch, 200 }, { pTone, 3000 } } },
            { "Alien Voice", { { pIce, iceDrip }, { pMix, 65 }, { pLength, 25 }, { pShift, 45 }, { pRange, 1 }, { pSplit, 60 }, { pCurrent, 30 }, { pTide, 60 } } },
        };
        return p;
    }
}
