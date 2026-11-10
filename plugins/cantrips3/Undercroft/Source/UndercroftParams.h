#pragma once

// Undercroft parameter table and presets.

#include "SkParams.h"

namespace ucr
{
    enum ParamIndex
    {
        pChamber, pSlipTo, pSlip, pSlipTime,
        pHall, pDim, pDrone, pWrong,
        pPresence, pNear, pCreep, pActivity,
        pSteps, pDoors, pDrag, pMurmur,
        pWidth, pSeed, pDry, pOutput, pCeiling,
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
        sk::cont   ("drone",    "Drone",       0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("wrong",    "Wrongness",   0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::cont   ("presence", "Presence",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("near",     "Nearness",    0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont   ("creep",    "Creep",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("activity", "Activity",    0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("steps",    "Footsteps",   0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("doors",    "Doors",       0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("drag",     "Dragging",    0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("murmur",   "Murmur",      0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont   ("width",    "Width",       0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("seed",     "Seed",        1.0f, 9999.0f, 1.0f, 1.0f, 0, ""),
        sk::cont   ("dry",      "Dry",         0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",   "Output",      -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",     -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Empty Crypt",           { { pChamber, cCrypt }, { pPresence, 0 }, { pWrong, 5 } } },
            { "Processional Nave",     { { pChamber, cNave }, { pHall, 70 }, { pDrone, 35 }, { pPresence, 30 }, { pMurmur, 70 }, { pSteps, 50 } } },
            { "Drowned Cistern",       { { pChamber, cCistern }, { pHall, 75 }, { pDim, 65 }, { pDrone, 55 }, { pPresence, 25 } } },
            { "Catacomb Watch",        { { pChamber, cCatacomb }, { pPresence, 55 }, { pActivity, 45 }, { pNear, 25 } } },
            { "Ossuary Hush",          { { pChamber, cOssuary }, { pHall, 45 }, { pDrone, 30 }, { pPresence, 40 }, { pDrag, 70 }, { pDoors, 15 } } },
            { "The Between",           { { pChamber, cBetween }, { pHall, 70 }, { pDrone, 70 }, { pWrong, 30 }, { pPresence, 10 }, { pDry, 70 } } },
            { "Something Follows",     { { pChamber, cCatacomb }, { pPresence, 75 }, { pSteps, 100 }, { pDoors, 10 }, { pDrag, 30 }, { pMurmur, 10 }, { pNear, 15 }, { pCreep, 55 }, { pActivity, 60 } } },
            { "Behind the Door",       { { pChamber, cCrypt }, { pPresence, 65 }, { pDoors, 100 }, { pSteps, 40 }, { pNear, 55 }, { pActivity, 50 } } },
            { "Chanting Through Stone", { { pChamber, cNave }, { pPresence, 75 }, { pMurmur, 100 }, { pSteps, 5 }, { pDoors, 5 }, { pDrag, 10 }, { pNear, 40 }, { pHall, 70 } } },
            { "They Know You're Here", { { pChamber, cCatacomb }, { pPresence, 70 }, { pNear, 55 }, { pCreep, 70 }, { pWrong, 60 }, { pActivity, 70 }, { pDrone, 55 } } },
            { "Wrong Hall",            { { pChamber, cNave }, { pWrong, 85 }, { pDrone, 60 }, { pPresence, 20 }, { pDim, 55 } } },
            { "Slip Into the Between", { { pChamber, cCrypt }, { pSlipTo, cBetween }, { pSlip, 1 }, { pSlipTime, 5 }, { pPresence, 30 } } },
            { "Slip Into the Cistern", { { pChamber, cOssuary }, { pSlipTo, cCistern }, { pSlip, 1 }, { pSlipTime, 3 }, { pPresence, 30 } } },
            { "Vigil",                 { { pChamber, cCrypt }, { pHall, 55 }, { pDrone, 25 }, { pPresence, 35 }, { pCreep, 20 }, { pActivity, 30 }, { pWrong, 20 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pChamber: return "The place you are in: a crypt, a long nave, a drowned cistern, catacombs, a bone-lined ossuary, or the Between, a vast dim emptiness with a hum. Each has its own size, tail, tone and drone.";
            case pSlipTo: return "The chamber you slip into when Slip is turned on.";
            case pSlip: return "Turn on to slip through the floor into the Slip To chamber, and off to slip back. The sound dives, muffled, under a swelling pressure, pops, and comes up somewhere else. Automate it for a scene cut.";
            case pSlipTime: return "How long a slip takes, in seconds.";
            case pHall: return "How much of the chamber's reverb there is, for your sound and for the presences.";
            case pDim: return "Light to dark: the chamber's walls swallow more of the high end as this goes up.";
            case pDrone: return "The cold air of the place: a low, slowly shifting drone with a dim hum.";
            case pWrong: return "How wrong the place feels: the reverb wobbles, the drone beats against itself a hair out of tune, and now and then the air goes missing.";
            case pPresence: return "How loud the unseen presences are: footsteps, doors, dragging, murmuring, somewhere else in the dark. Zero is an empty place.";
            case pNear: return "How close they are. Far is faint, dull and mostly echo; close is clear and dry. They never quite arrive.";
            case pCreep: return "They slowly get closer, then fall back. Higher is faster; zero is off.";
            case pActivity: return "How often something happens.";
            case pSteps: return "How much of what happens is footsteps on stone.";
            case pDoors: return "How much is doors: a slow creak, then a thud.";
            case pDrag: return "How much is something heavy being dragged: robes, chains, a body.";
            case pMurmur: return "How much is chanting through the walls: a few hushed voices that never become words.";
            case pWidth: return "How wide the presences and the drone spread.";
            case pSeed: return "The random seed. The same seed and settings always make the same happenings.";
            case pDry: return "Level of your own sound.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
