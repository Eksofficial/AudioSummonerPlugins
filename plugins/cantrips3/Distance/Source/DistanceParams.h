#pragma once

// Distance parameter table and presets.

#include "SkParams.h"

namespace dst
{
    enum ParamIndex
    {
        pDistance, pClosest, pMotion, pTravel, pGo, pLoop, pPan,
        pDoppler, pAir, pRolloff, pRoom, pSize,
        pOccType, pOccAmt, pOccTime,
        pMix, pOutput, pCeiling,
        kNumParams
    };

    enum Command { cmdGo = 0 };
    enum Motion { mHold = 0, mApproach, mRecede, mPass, kNumMotions };
    enum Occ { oDoor = 0, oWall, oThick, oGlass, oWater, oMuffled, kNumOcc };

    inline const char* const kMotions[] = { "Hold", "Approach", "Recede", "Pass By" };
    inline const char* const kOccs[]    = { "Door", "Wall", "Thick Wall", "Glass", "Underwater", "Muffled" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("distance", "Distance",  1.0f, 300.0f, 0.1f, 20.0f, 1, "m", 30.0f),
        sk::cont   ("closest",  "Closest",   1.0f, 50.0f, 0.1f, 3.0f, 1, "m", 6.0f),
        sk::choice ("motion",   "Motion",    kMotions, 0),
        sk::cont   ("travel",   "Travel",    0.5f, 30.0f, 0.1f, 4.0f, 1, "s", 5.0f),
        sk::toggle ("go",       "Go", false),
        sk::toggle ("loop",     "Loop", false),
        sk::cont   ("pan",      "Pan",       -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("doppler",  "Doppler",   0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("air",      "Air",       0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("rolloff",  "Rolloff",   0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("room",     "Room",      0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("size",     "Room Size", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("occType",  "Barrier",   kOccs, 0),
        sk::cont   ("occAmt",   "Occlusion", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("occTime",  "Transition", 0.02f, 5.0f, 0.01f, 0.4f, 2, "s", 0.4f),
        sk::cont   ("mix",      "Mix",       0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",   "Output",    -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",   -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Across the Room",     { { pDistance, 8 }, { pRoom, 30 } } },
            { "Down the Street",     { { pDistance, 45 }, { pRoom, 20 }, { pAir, 55 } } },
            { "Far Off",             { { pDistance, 140 }, { pAir, 75 }, { pRoom, 15 } } },
            { "Next Room (Door)",    { { pDistance, 6 }, { pOccType, oDoor }, { pOccAmt, 80 }, { pRoom, 35 } } },
            { "Through the Wall",    { { pDistance, 8 }, { pOccType, oWall }, { pOccAmt, 90 }, { pRoom, 20 } } },
            { "Behind a Vault Door", { { pDistance, 5 }, { pOccType, oThick }, { pOccAmt, 100 }, { pRoom, 10 } } },
            { "Behind Glass",        { { pDistance, 4 }, { pOccType, oGlass }, { pOccAmt, 85 }, { pRoom, 10 } } },
            { "Underwater",          { { pDistance, 6 }, { pOccType, oWater }, { pOccAmt, 100 }, { pRoom, 45 }, { pSize, 60 } } },
            { "Under a Pillow",      { { pDistance, 3 }, { pOccType, oMuffled }, { pOccAmt, 90 }, { pRoom, 5 } } },
            { "Door Opens",          { { pDistance, 6 }, { pOccType, oDoor }, { pOccAmt, 0 }, { pOccTime, 0.6 }, { pRoom, 35 } } },
            { "Rider Approaches",    { { pDistance, 120 }, { pClosest, 4 }, { pMotion, mApproach }, { pTravel, 6 }, { pAir, 65 } } },
            { "Rider Leaves",        { { pDistance, 120 }, { pClosest, 4 }, { pMotion, mRecede }, { pTravel, 6 }, { pAir, 65 } } },
            { "Car Passing",         { { pDistance, 90 }, { pClosest, 5 }, { pMotion, mPass }, { pTravel, 5 }, { pDoppler, 100 } } },
            { "Sniper Distance",     { { pDistance, 220 }, { pAir, 85 }, { pRoom, 8 }, { pDoppler, 0 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pDistance: return "How far away the sound is, in metres. It gets quieter, duller (air soaks up highs) and later (sound takes time to travel), and the room tail stays while the direct sound fades, so far sounds feel far.";
            case pClosest: return "Approach, Recede and Pass By move between Distance and this closest distance. In Pass By it is how far to the side the sound goes past you.";
            case pMotion: return "Hold: stay at Distance. Approach: travel from Distance in to Closest. Recede: from Closest out to Distance. Pass By: from far, past you at Closest, and away again, moving across the stereo or surround image. Movement is at a steady speed, so the Doppler pitch change is true to life.";
            case pTravel: return "How long the move takes, in seconds.";
            case pGo: return "Start the move (it starts when this turns on). Automate it to start a pass-by at a set point in your song.";
            case pLoop: return "Repeat the move again and again.";
            case pPan: return "Where the sound sits, left to right (Pass By sweeps around this).";
            case pDoppler: return "The pitch change when the sound moves. 0 turns it off (and the travel-time delay with it).";
            case pAir: return "How much high frequency the air takes away with distance.";
            case pRolloff: return "How fast it gets quieter with distance. 100% is the real inverse-distance law (6 dB per doubling), 0% is no loss, 200% is a steep fall.";
            case pRoom: return "How much room sound there is. It does not fade with distance the way the direct sound does.";
            case pSize: return "Small, dry room to a big hall.";
            case pOccType: return "What is between you and the sound: a door, a wall, a thick wall, glass, water, or a muffling cloth.";
            case pOccAmt: return "How blocked it is. Automate this to open a door or step round a corner; the sound glides between the two states.";
            case pOccTime: return "How long Occlusion takes to change, so an opening door fades in rather than jumps.";
            case pMix: return "Dry to processed. At 100% it is all distance.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
