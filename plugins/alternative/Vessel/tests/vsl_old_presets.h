#pragma once
// The 19 presets of Vessel 1.5.x, kept only so the preset audit can compare before and after.
#include "VesselParams.h"
namespace vsl
{
    inline const std::vector<sk::Preset>& oldPresets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Vessel",             {} },
            // each job on its own
            { "Just EQ: Tame Harshness", { { pAmount, -70 }, { pFocus, 75 }, { pThreshold, 4 }, { pRange, 9 }, { pSpeed, 40 } } },
            { "Just EQ: Ring Remover",   { { pAmount, -85 }, { pFocus, 95 }, { pThreshold, 6 }, { pRange, 15 }, { pSpeed, 55 }, { pWalls, 0 }, { pLiquid, 5 } } },
            { "Just EQ: Even Out Bus",   { { pAmount, -35 }, { pFocus, 15 }, { pThreshold, 2 }, { pRange, 6 }, { pSpeed, 15 }, { pLift, 1 } } },
            { "Just Comp: Glue",         { { pAmount, 0 }, { pSquash, 30 }, { pDynThresh, -20 }, { pLiquid, 2 } } },
            { "Just Comp: Level It",     { { pAmount, 0 }, { pSquash, 65 }, { pDynThresh, -24 }, { pLoudness, 25 }, { pLiquid, 1 } } },
            { "Just Transients: Snap",   { { pAmount, 0 }, { pSplash, 70 }, { pPool, -25 }, { pLiquid, 3 } } },
            { "Just Transients: Sustain",{ { pAmount, 0 }, { pSplash, -20 }, { pPool, 65 }, { pLiquid, 0 } } },
            // loudness, in the Uberloud manner
            { "Loud Voice",              { { pAmount, -25 }, { pFocus, 70 }, { pLoudness, 55 }, { pSquash, 35 }, { pDynThresh, -22 }, { pHush, 25 }, { pHeat, 12 }, { pSizzle, 18 }, { pLiquid, 1 } } },
            { "Loud Guitar Solo",        { { pAmount, -20 }, { pLoudness, 65 }, { pSquash, 45 }, { pDynThresh, -24 }, { pHeat, 30 }, { pHeatStyle, 2 }, { pLow, -3 }, { pHigh, 2 }, { pLiquid, 0 } } },
            { "Quicksilver Slam",            { { pAmount, 0 }, { pLoudness, 70 }, { pSquash, 70 }, { pDynThresh, -26 }, { pSplash, 30 }, { pHeat, 35 }, { pHeatStyle, 1 }, { pLiquid, 3 } } },
            { "Mead Bus",               { { pAmount, -30 }, { pFocus, 20 }, { pLoudness, 30 }, { pSquash, 40 }, { pDynThresh, -20 }, { pLiquid, 2 }, { pSpeed, 15 } } },
            // playing with it
            { "Elixir Air",                { { pAmount, 35 }, { pFocus, 60 }, { pSplash, 40 }, { pSizzle, 45 }, { pHigh, 2 }, { pLiquid, 4 }, { pSpeed, 60 } } },
            { "Living Pad",              { { pAmount, 45 }, { pFocus, 30 }, { pThreshold, 2 }, { pSpeed, 18 }, { pWallLeak, 25 }, { pLiquid, 1 } } },
            { "The Pitch",                 { { pAmount, -50 }, { pFocus, 40 }, { pSquash, 30 }, { pLiquid, 6 }, { pSpeed, 10 } } },
            { "Storm Front",             { { pAmount, 20 }, { pStorm, 55 }, { pLiquid, 0 }, { pLoudness, 25 }, { pSquash, 25 } } },
            { "The Vessel Overflows",              { { pAmount, 0 }, { pStorm, 100 }, { pLiquid, 3 }, { pHeat, 20 } } },
            // the master Remove / Add on its own
            { "Take Away",               { { pAmount, 0 }, { pTake, -60 }, { pFocus, 70 }, { pLiquid, 1 } } },
            { "Give Life",               { { pAmount, 0 }, { pTake, 55 }, { pFocus, 55 }, { pLiquid, 4 }, { pSpeed, 40 } } },
        };
        return p;
    }
}
