#pragma once

// Undercroft parameter table and presets.

#include "SkParams.h"

namespace ucr
{
    enum ParamIndex
    {
        pChamber, pSlipTo, pSlip, pSlipTime,
        pHall, pDim, pWrong,
        pDry, pOutput, pCeiling,
        pGhosts, pBack, pWarp, pStuck,   // 1.5: the weird ones (all 0 = the old Undercroft)
        kNumParams
    };

    enum Chamber { cCrypt = 0, cNave, cCistern, cCatacomb, cOssuary, cBetween, kNumChambers };
    enum Kind { kSteps = 0, kDoors, kDrag, kMurmur, kNumKinds };

    inline const char* const kChambers[] = { "Crypt", "Nave", "Cistern", "Catacomb", "Ossuary", "The Between" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("chamber",  "Chamber",     kChambers, 0),
        sk::choice ("slipTo",   "Slip To",     kChambers, 5),
        sk::toggle ("slip",     "Slip", false),
        sk::cont   ("slipTime", "Slip Time",   1.0f, 12.0f, 0.1f, 4.0f, 1, "s", 4.0f),
        sk::cont   ("hall",     "Hall",        0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("dim",      "Dim",         0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("wrong",    "Wrongness",   0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::cont   ("dry",      "Dry",         0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",   "Output",      -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",     -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("ghosts",   "Ghost Choir", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("back",     "Backwards",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("warp",     "Warp",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("stuck",    "Stuck",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Empty Crypt",           { { pChamber, cCrypt }, { pWrong, 5 } } },
            { "Processional Nave",     { { pChamber, cNave }, { pHall, 70 } } },
            { "Drowned Cistern",       { { pChamber, cCistern }, { pHall, 75 }, { pDim, 65 } } },
            { "Catacomb Watch",        { { pChamber, cCatacomb }, { pDim, 55 }, { pHall, 65 } } },
            { "Ossuary Hush",          { { pChamber, cOssuary }, { pHall, 45 } } },
            { "The Between",           { { pChamber, cBetween }, { pHall, 70 }, { pWrong, 30 }, { pDry, 70 } } },
            { "Wrong Catacomb", { { pChamber, cCatacomb }, { pWrong, 60 } } },
            { "Wrong Hall",            { { pChamber, cNave }, { pWrong, 85 }, { pDim, 55 } } },
            { "Slip Into the Between", { { pChamber, cCrypt }, { pSlipTo, cBetween }, { pSlip, 1 }, { pSlipTime, 5 } } },
            { "Slip Into the Cistern", { { pChamber, cOssuary }, { pSlipTo, cCistern }, { pSlip, 1 }, { pSlipTime, 3 } } },
            { "Vigil",                 { { pChamber, cCrypt }, { pHall, 55 }, { pWrong, 20 } } },
            { "Ghost Nave",            { { pChamber, cNave }, { pHall, 80 }, { pGhosts, 70 }, { pWrong, 25 } } },
            { "Backwards Crypt",       { { pChamber, cCrypt }, { pHall, 70 }, { pBack, 75 }, { pDim, 50 } } },
            { "Warped Cistern",        { { pChamber, cCistern }, { pHall, 80 }, { pWarp, 80 }, { pWrong, 50 }, { pDim, 60 } } },
            { "Stuck in the Between",  { { pChamber, cBetween }, { pHall, 85 }, { pStuck, 80 }, { pGhosts, 30 }, { pDry, 60 } } },
            { "Choir in the Walls",    { { pChamber, cOssuary }, { pHall, 60 }, { pGhosts, 100 }, { pDim, 30 } } },
            { "Everything Is Wrong",   { { pChamber, cCatacomb }, { pHall, 80 }, { pGhosts, 60 }, { pBack, 55 }, { pWarp, 70 }, { pStuck, 55 }, { pWrong, 85 }, { pDim, 55 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pChamber: return "The place you are in: a crypt, a long nave, a drowned cistern, catacombs, a bone-lined ossuary, or the Between, a vast dim emptiness with a hum. Each has its own size, tail, tone and drone.";
            case pSlipTo: return "The chamber you slip into when Slip is turned on.";
            case pSlip: return "Turn on to slip through the floor into the Slip To chamber, and off to slip back. The sound dives, muffled, under a swelling dive, and comes up somewhere else. Automate it for a scene cut.";
            case pSlipTime: return "How long a slip takes, in seconds.";
            case pHall: return "How much of the chamber's reverb there is, for your sound and for the presences.";
            case pDim: return "Light to dark: the chamber's walls swallow more of the high end as this goes up.";
            case pWrong: return "How wrong the place feels: the reverb wobbles, the drone beats against itself a hair out of tune, and now and then the air goes missing.";
            case pGhosts: return "Two ghosts of your sound, a fifth above and an octave below, drifting out of tune, sung into the walls.";
            case pBack: return "Your sound comes back backwards: swells that rise out of the walls before the echo.";
            case pWarp: return "The place bends: your sound drifts and bends in pitch on its way into the hall, slowly, like a tape of the room that is not quite flat.";
            case pStuck: return "Now and then the hall sticks: the tail refuses to die for a few seconds and swells, then lets go.";
            case pDry: return "Level of your own sound.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
