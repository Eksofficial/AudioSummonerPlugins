#pragma once

// Legion parameter table and presets.

#include "SkParams.h"

namespace lgn
{
    enum ParamIndex
    {
        // the legion
        pRanks, pChaos, pSpread, pStagger,
        pFormation, pDistance, pDepth, pFrontage, pGlide, pWidth,
        pBanners, pBearing1, pBearing2, pBearing3, pWheel,
        // march
        pCharge, pChargeTime, pHalt, pPace,
        // keep time: the legion marches on by itself, and shouts
        pMarch, pCadence, pCry, pCryVoice,
        // walk: you move through the legion, the legion surges, everyone walks about
        pJourney, pRoute, pReach, pWalk, pTide, pEbb, pMilling,
        // drill
        pWeight, pStaggerMode, pStaggerTime, pSync, pDivision, pAnswer,
        // gear and ground
        pMail, pPlate, pGround, pBounce,
        // field
        pAir, pWind, pReverb, pDecay, pCliffs, pCliffDist,
        // output
        pLevel, pDry, pCeiling, pCrossover,
        kNumParams
    };

    inline const char* const kRoutes[]       = { "Advance", "Flank Left", "Flank Right" };
    inline const char* const kFormations[]   = { "Phalanx", "Wedge", "Flank", "Encircle", "Ring", "Column", "Skirmish", "Testudo" };
    inline const char* const kStaggerModes[] = { "Random", "Front to Back", "Back to Front", "Left to Right", "Ripple", "Volley" };
    inline const char* const kDivisions[]    = { "1/32", "1/16", "1/8", "1/4", "1/2" };
    inline const char* const kGrounds[]      = { "Stone", "Earth", "Grass", "Wood", "Mud", "Snow" };
    inline const char* const kCrossovers[]   = { "80 Hz", "120 Hz" };
    inline const char* const kMarches[]      = { "Off", "Steady", "L-R", "Double", "Halt", "Shout" };
    inline const char* const kCryVoices[]    = { "Hu!", "Ha!", "Roar", "Howl", "Grunt" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont (  "ranks",      "Ranks",            1.0f,   32.0f, 1.0f,   12.0f, 0, ""),
        sk::cont (  "chaos",      "Chaos",            0.0f,  100.0f, 1.0f,   35.0f, 0, "%"),
        sk::cont (  "spread",     "Spread",           0.0f,  200.0f, 1.0f,   40.0f, 0, "%"),
        sk::cont (  "stagger",    "Stagger",          0.0f,  100.0f, 1.0f,    0.0f, 0, "%"),
        sk::choice ("formation",  "Formation",        kFormations, 0),
        sk::cont (  "distance",   "Distance",         1.0f,  120.0f, 0.5f,   15.0f, 1, "m", 30.0f),
        sk::cont (  "depth",      "Depth of Ranks",   0.0f,   60.0f, 0.5f,   10.0f, 1, "m"),
        sk::cont (  "frontage",   "Frontage",        10.0f,  180.0f, 1.0f,   70.0f, 0, "deg"),
        sk::cont (  "glide",      "Move Time",        0.0f,   10.0f, 0.05f,   1.0f, 2, "s", 2.0f),
        sk::cont (  "width",      "Stereo Width",     0.0f,  100.0f, 1.0f,  100.0f, 0, "%"),
        sk::cont (  "banners",    "Banners",          1.0f,    3.0f, 1.0f,    1.0f, 0, ""),
        sk::cont (  "bearing1",   "Banner I",      -180.0f,  180.0f, 1.0f,    0.0f, 0, "deg"),
        sk::cont (  "bearing2",   "Banner II",     -180.0f,  180.0f, 1.0f,  -90.0f, 0, "deg"),
        sk::cont (  "bearing3",   "Banner III",    -180.0f,  180.0f, 1.0f,   90.0f, 0, "deg"),
        sk::cont (  "wheel",      "Wheel",          -60.0f,   60.0f, 0.5f,    0.0f, 1, "deg/s"),
        sk::toggle ("charge",     "Charge",           false),
        sk::cont (  "chargeTime", "Charge Time",      0.5f,   30.0f, 0.1f,    6.0f, 1, "s", 6.0f),
        sk::cont (  "halt",       "Halt At",          1.0f,  120.0f, 0.5f,    3.0f, 1, "m", 20.0f),
        sk::cont (  "pace",       "Pace",             0.0f,  100.0f, 1.0f,   40.0f, 0, "%"),
        sk::choice ("march",      "Keep Marching",    kMarches, 0),
        sk::cont (  "cadence",    "Cadence",         40.0f,  200.0f, 1.0f,  104.0f, 0, "/min"),
        sk::cont (  "cry",        "Battle Cry",       0.0f,  100.0f, 1.0f,    0.0f, 0, "%"),
        sk::choice ("cryVoice",   "Cry",              kCryVoices, 0),
        sk::cont (  "journey",    "Journey",          0.0f,  100.0f, 1.0f,    0.0f, 0, "%"),
        sk::choice ("route",      "Route",            kRoutes, 0),
        sk::cont (  "reach",      "Route Length",     5.0f,  200.0f, 1.0f,   40.0f, 0, "m", 40.0f),
        sk::cont (  "walk",       "Walk Time",        0.0f,  120.0f, 1.0f,    0.0f, 0, "s"),
        sk::cont (  "tide",       "Tide",          -100.0f,  100.0f, 1.0f,    0.0f, 0, "%"),
        sk::cont (  "ebb",        "Ebb and Flow",     0.0f,  100.0f, 1.0f,   25.0f, 0, "%"),
        sk::cont (  "milling",    "Milling",          0.0f,  100.0f, 1.0f,   30.0f, 0, "%"),
        sk::cont (  "weight",     "Weight",         -12.0f,   12.0f, 0.1f,    0.0f, 1, "st"),
        sk::choice ("staggerMode","Stagger Order",    kStaggerModes, 0),
        sk::cont (  "staggerTime","Stagger Time",    10.0f, 1000.0f, 1.0f,  250.0f, 0, "ms", 200.0f),
        sk::toggle ("sync",       "Sync to Tempo",    false),
        sk::choice ("division",   "Division",         kDivisions, 1),
        sk::cont (  "answer",     "Answer",           0.0f, 4000.0f, 10.0f,   0.0f, 0, "ms", 900.0f),
        sk::cont (  "mail",       "Mail",             0.0f,  100.0f, 1.0f,    0.0f, 0, "%"),
        sk::cont (  "plate",      "Plate",            0.0f,  100.0f, 1.0f,    0.0f, 0, "%"),
        sk::choice ("ground",     "Ground",           kGrounds, 1),
        sk::cont (  "bounce",     "Ground Bounce",    0.0f,  100.0f, 1.0f,   50.0f, 0, "%"),
        sk::cont (  "air",        "Air",              0.0f,  100.0f, 1.0f,   50.0f, 0, "%"),
        sk::cont (  "wind",       "Wind",             0.0f,  100.0f, 1.0f,    0.0f, 0, "%"),
        sk::cont (  "reverb",     "Reverb",           0.0f,  100.0f, 1.0f,   15.0f, 0, "%"),
        sk::cont (  "decay",      "Reverb Decay",     0.3f,    6.0f, 0.1f,    1.6f, 1, "s", 1.6f),
        sk::cont (  "cliffs",     "Cliffs",           0.0f,  100.0f, 1.0f,    0.0f, 0, "%"),
        sk::cont (  "cliffDist",  "Cliff Distance",  20.0f,  400.0f, 1.0f,  120.0f, 0, "m", 120.0f),
        sk::cont (  "level",      "Legion Level",   -24.0f,   12.0f, 0.1f,    0.0f, 1, "dB"),
        sk::cont (  "dry",        "Dry",              0.0f,  100.0f, 1.0f,    0.0f, 0, "%"),
        sk::cont (  "ceiling",    "Ceiling",        -12.0f,    0.0f, 0.1f,   -1.0f, 1, "dB"),
        sk::choice ("crossover",  "LFE Crossover",    kCrossovers, 0),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Drill Line",        { { pMilling, 5 }, { pRanks, 16 }, { pChaos, 8 }, { pSpread, 20 }, { pFormation, 0 }, { pDistance, 12 }, { pDepth, 4 },
                                     { pFrontage, 80 }, { pGround, 0 }, { pBounce, 60 }, { pReverb, 18 }, { pMail, 15 } } },
            { "Marching Column",   { { pRanks, 24 }, { pChaos, 20 }, { pSpread, 30 }, { pFormation, 5 }, { pDistance, 9 }, { pDepth, 40 },
                                     { pPace, 45 }, { pStagger, 30 }, { pStaggerMode, 5 }, { pMail, 25 }, { pGround, 1 }, { pReverb, 15 } } },
            { "Ambush Ring",       { { pRanks, 20 }, { pChaos, 45 }, { pSpread, 60 }, { pFormation, 4 }, { pDistance, 8 }, { pDepth, 6 },
                                     { pWheel, 6 }, { pStagger, 40 }, { pStaggerMode, 4 }, { pStaggerTime, 400 }, { pGround, 2 }, { pReverb, 20 } } },
            { "Flanking Cavalry",  { { pRanks, 14 }, { pChaos, 40 }, { pSpread, 40 }, { pFormation, 2 }, { pDistance, 25 }, { pDepth, 14 },
                                     { pCharge, 1 }, { pChargeTime, 5 }, { pHalt, 6 }, { pGround, 1 }, { pBounce, 40 }, { pPlate, 20 }, { pReverb, 15 } } },
            { "Shield Wall",       { { pMilling, 5 }, { pRanks, 18 }, { pChaos, 12 }, { pSpread, 25 }, { pFormation, 7 }, { pDistance, 7 }, { pDepth, 3 },
                                     { pPlate, 55 }, { pMail, 20 }, { pWeight, -2 }, { pGround, 0 }, { pReverb, 22 }, { pDecay, 1.2f } } },
            { "Distant Host",      { { pRanks, 32 }, { pChaos, 60 }, { pSpread, 140 }, { pFormation, 0 }, { pDistance, 90 }, { pDepth, 50 },
                                     { pFrontage, 150 }, { pAir, 70 }, { pWind, 40 }, { pReverb, 45 }, { pDecay, 3.5f }, { pCliffs, 30 }, { pLevel, 12 } } },
            { "Rabble",            { { pRanks, 22 }, { pChaos, 90 }, { pSpread, 80 }, { pFormation, 6 }, { pDistance, 10 }, { pDepth, 15 },
                                     { pPace, 60 }, { pStagger, 50 }, { pStaggerTime, 600 }, { pGround, 4 }, { pReverb, 12 } } },
            { "Swarm of Feet",     { { pRanks, 32 }, { pChaos, 70 }, { pSpread, 110 }, { pFormation, 6 }, { pDistance, 5 }, { pDepth, 12 },
                                     { pPace, 75 }, { pStagger, 70 }, { pStaggerTime, 300 }, { pGround, 2 }, { pReverb, 8 } } },
            { "Hall of Echoes",    { { pRanks, 10 }, { pChaos, 30 }, { pSpread, 160 }, { pFormation, 4 }, { pDistance, 18 }, { pDepth, 8 },
                                     { pReverb, 60 }, { pDecay, 4.5f }, { pCliffs, 45 }, { pCliffDist, 60 }, { pGround, 0 }, { pBounce, 80 } } },
            { "One Giant",         { { pMilling, 5 }, { pRanks, 3 }, { pChaos, 10 }, { pSpread, 120 }, { pFormation, 7 }, { pDistance, 14 }, { pDepth, 1 },
                                     { pWeight, -9 }, { pGround, 1 }, { pBounce, 70 }, { pReverb, 30 }, { pDecay, 2.4f }, { pLevel, 3 } } },
            { "Three Banners",     { { pRanks, 24 }, { pChaos, 35 }, { pSpread, 45 }, { pFormation, 0 }, { pBanners, 3 }, { pBearing1, 0 },
                                     { pBearing2, -120 }, { pBearing3, 120 }, { pDistance, 20 }, { pDepth, 8 }, { pFrontage, 40 }, { pReverb, 20 } } },
            { "Charge of the Host",{ { pRanks, 28 }, { pChaos, 50 }, { pSpread, 50 }, { pFormation, 1 }, { pDistance, 100 }, { pDepth, 25 },
                                     { pCharge, 1 }, { pChargeTime, 12 }, { pHalt, 5 }, { pMail, 30 }, { pPlate, 25 }, { pAir, 60 }, { pReverb, 25 }, { pLevel, 4 } } },
            { "Volley Drums",      { { pMilling, 5 }, { pRanks, 12 }, { pChaos, 15 }, { pSpread, 35 }, { pFormation, 0 }, { pDistance, 16 }, { pDepth, 10 },
                                     { pStagger, 100 }, { pStaggerMode, 1 }, { pSync, 1 }, { pDivision, 1 }, { pReverb, 25 }, { pDecay, 2.0f } } },
            { "Valley Watch",      { { pRanks, 16 }, { pChaos, 40 }, { pSpread, 70 }, { pFormation, 3 }, { pDistance, 45 }, { pDepth, 20 },
                                     { pCliffs, 70 }, { pCliffDist, 220 }, { pWind, 55 }, { pAir, 60 }, { pReverb, 20 }, { pLevel, 4 } } },
            { "Snowbound Patrol",  { { pRanks, 8 }, { pChaos, 30 }, { pSpread, 30 }, { pFormation, 5 }, { pDistance, 12 }, { pDepth, 18 },
                                     { pPace, 25 }, { pGround, 5 }, { pBounce, 10 }, { pWind, 60 }, { pMail, 10 }, { pReverb, 10 }, { pLevel, 10 } } },
            { "Bog March",         { { pRanks, 14 }, { pChaos, 45 }, { pSpread, 40 }, { pFormation, 5 }, { pDistance, 10 }, { pDepth, 25 },
                                     { pPace, 30 }, { pGround, 4 }, { pWeight, -1.5f }, { pReverb, 14 }, { pLevel, 8 } } },
            { "Wooden Bridge",     { { pRanks, 10 }, { pChaos, 25 }, { pSpread, 25 }, { pFormation, 5 }, { pDistance, 6 }, { pDepth, 14 },
                                     { pPace, 40 }, { pGround, 3 }, { pBounce, 75 }, { pMail, 20 }, { pReverb, 18 } } },
            { "Surrounded",        { { pRanks, 32 }, { pChaos, 55 }, { pSpread, 200 }, { pFormation, 4 }, { pDistance, 12 }, { pDepth, 20 },
                                     { pWheel, -4 }, { pStagger, 35 }, { pReverb, 30 }, { pDecay, 2.5f } } },
            { "Walk the Ranks",    { { pRanks, 24 }, { pChaos, 35 }, { pSpread, 35 }, { pFormation, 0 }, { pDistance, 14 }, { pDepth, 18 }, { pFrontage, 100 },
                                     { pWalk, 30 }, { pReach, 30 }, { pMilling, 40 }, { pGround, 1 }, { pMail, 15 }, { pReverb, 18 } } },
            { "Through the Camp",  { { pRanks, 22 }, { pChaos, 55 }, { pSpread, 60 }, { pFormation, 6 }, { pDistance, 20 }, { pDepth, 25 }, { pRoute, 1 },
                                     { pWalk, 40 }, { pReach, 45 }, { pPace, 45 }, { pMilling, 55 }, { pGround, 2 }, { pReverb, 15 } } },
            { "Ebbing Host",       { { pRanks, 28 }, { pChaos, 50 }, { pSpread, 80 }, { pFormation, 0 }, { pDistance, 60 }, { pDepth, 30 }, { pEbb, 90 },
                                     { pAir, 60 }, { pReverb, 30 }, { pDecay, 2.6f }, { pLevel, 4 } } },
            { "Closing In",        { { pRanks, 20 }, { pChaos, 40 }, { pSpread, 45 }, { pFormation, 1 }, { pDistance, 55 }, { pDepth, 20 }, { pTide, 65 }, { pEbb, 20 },
                                     { pMail, 20 }, { pReverb, 20 } } },
            { "Passing Column",    { { pRanks, 24 }, { pChaos, 25 }, { pSpread, 30 }, { pFormation, 5 }, { pDistance, 8 }, { pDepth, 36 }, { pPace, 55 },
                                     { pRoute, 2 }, { pWalk, 25 }, { pReach, 20 }, { pMilling, 25 }, { pGround, 1 }, { pMail, 20 }, { pReverb, 12 } } },
            { "Retreat",           { { pRanks, 20 }, { pChaos, 45 }, { pSpread, 50 }, { pFormation, 0 }, { pDistance, 6 }, { pDepth, 10 },
                                     { pCharge, 1 }, { pChargeTime, 10 }, { pHalt, 90 }, { pAir, 60 }, { pReverb, 25 } } },
            { "Legion Marches On", { { pMarch, 1 }, { pCadence, 108 }, { pRanks, 24 }, { pChaos, 25 }, { pSpread, 40 }, { pFormation, 0 }, { pDistance, 15 },
                                     { pDepth, 15 }, { pMail, 25 }, { pGround, 1 }, { pReverb, 18 } } },
            { "Left, Right",       { { pMarch, 2 }, { pCadence, 116 }, { pRanks, 16 }, { pChaos, 20 }, { pFormation, 5 }, { pPace, 35 }, { pDistance, 8 }, { pDepth, 30 },
                                     { pMail, 20 }, { pGround, 0 }, { pReverb, 15 } } },
            { "Spartan Chant",     { { pMarch, 5 }, { pCryVoice, 0 }, { pCadence, 84 }, { pRanks, 32 }, { pChaos, 15 }, { pSpread, 50 }, { pFormation, 7 }, { pDistance, 9 },
                                     { pPlate, 40 }, { pWeight, -2 }, { pGround, 1 }, { pReverb, 30 }, { pDecay, 2.4f } } },
            { "Haka",              { { pMarch, 4 }, { pCry, 90 }, { pCryVoice, 1 }, { pCadence, 96 }, { pRanks, 20 }, { pChaos, 30 }, { pFormation, 0 }, { pDistance, 6 },
                                     { pDepth, 4 }, { pGround, 1 }, { pBounce, 60 }, { pReverb, 15 } } },
            { "Call and Answer",   { { pAnswer, 1200 }, { pCry, 80 }, { pCryVoice, 1 }, { pRanks, 28 }, { pChaos, 40 }, { pSpread, 70 }, { pDistance, 20 }, { pDepth, 20 },
                                     { pReverb, 30 }, { pCliffs, 30 } } },
            { "Drill Sergeant",    { { pAnswer, 1000 }, { pSync, 1 }, { pCry, 70 }, { pCryVoice, 0 }, { pFormation, 7 }, { pChaos, 10 }, { pRanks, 16 }, { pDistance, 10 },
                                     { pMilling, 5 }, { pReverb, 20 } } },
            { "Roaring Host",      { { pCry, 100 }, { pCryVoice, 2 }, { pRanks, 32 }, { pChaos, 60 }, { pSpread, 120 }, { pDistance, 30 }, { pDepth, 30 }, { pFrontage, 120 },
                                     { pReverb, 35 }, { pDecay, 2.8f } } },
            { "Wolf Pack",         { { pCry, 90 }, { pCryVoice, 3 }, { pRanks, 10 }, { pFormation, 4 }, { pDistance, 35 }, { pDepth, 25 }, { pChaos, 70 }, { pWheel, 4 },
                                     { pGround, 2 }, { pReverb, 45 }, { pDecay, 3.5f }, { pCliffs, 40 } } },
            { "Double Time Assault", { { pMarch, 3 }, { pCadence, 150 }, { pCharge, 1 }, { pChargeTime, 12 }, { pDistance, 80 }, { pHalt, 6 }, { pRanks, 28 },
                                     { pFormation, 1 }, { pCry, 60 }, { pCryVoice, 2 }, { pMail, 30 }, { pAir, 60 }, { pReverb, 22 } } },
        };
        return p;
    }

    // One line of help per parameter (hover tooltips).
    inline const char* help (int p)
    {
        switch (p)
        {
            case pRanks: return "How many copies of your sound stand on the field (1 to 32). Each has its own place, timing and colour.";
            case pChaos: return "How different each copy is: timing, a slow pitch drift, level, tone and the body of its sound (and its voice). Low is a drilled line, high is a rabble.";
            case pSpread: return "How big each copy is: 0% a point, 100% spills into the speakers either side, 200% a decorrelated wash all around you.";
            case pStagger: return "Spreads the copies' hits in time, in the Stagger Order: one stomp becomes a rank stamping down the line.";
            case pFormation: return "How the legion stands around each banner: a line, a wedge, two wings, behind you, a ring, a marching column, loose skirmishers or a tight shield block.";
            case pDistance: return "How far the front rank is. Level falls with distance (6 dB per doubling) and the sound arrives later.";
            case pDepth: return "How far back the ranks go behind the front one.";
            case pFrontage: return "How wide each formation is, in degrees around you.";
            case pGlide: return "How long Distance and Depth take to reach a new value: the legion walks there, with real doppler.";
            case pWidth: return "Stereo output only: how wide the field is left and right.";
            case pBanners: return "How many squads the legion splits into (1 to 3), each standing at its own banner.";
            case pBearing1: return "Where banner I stands around you (0 = in front, + = to the right). Drag it on the field.";
            case pBearing2: return "Where banner II stands around you (with Banners at 2 or 3).";
            case pBearing3: return "Where banner III stands around you (with Banners at 3).";
            case pWheel: return "Turns the whole legion around you, in degrees per second (minus is anticlockwise).";
            case pCharge: return "Turn on and the legion charges from Distance to Halt At, over Charge Time; turn off and it walks back. Set Halt At beyond Distance for a retreat.";
            case pChargeTime: return "How long the charge (or the walk back) takes.";
            case pHalt: return "Where the charge stops.";
            case pPace: return "How fast a Column marches past and how restlessly Skirmishers roam.";
            case pMarch: return "The legion keeps marching by itself, on its own feet: your last hit (or a boot on the ground until you play one) at the Cadence. Steady, L-R (left and right foot), Double (double time), Halt (three stamps and a rest) or Shout (three stamps and a battle cry).";
            case pCadence: return "Steps per minute of Keep Marching (with Sync to Tempo on, one step per beat of the host).";
            case pCry: return "Every copy shouts on your accents (or on the march's accent): a legion's battle cry, each voice its own, from its own place, at its own time.";
            case pCryVoice: return "What the legion shouts: Hu! and Ha! (drilled, short), Roar, Howl (rising and falling) or Grunt.";
            case pAnswer: return "The legion answers you: every copy repeats what you played this long after you (0 = with you). With Sync to Tempo on, it lands on a beat. Call, and the legion answers.";
            case pJourney: return "Where you stand on your route through the legion: 0 at the start, 100 at the end. The legion stays put and you walk past it. Automate it, or use Walk Time.";
            case pRoute: return "Advance: straight ahead through the ranks. Flank: an arc round the side, looking at the legion.";
            case pReach: return "How long the route is.";
            case pWalk: return "Walk the route by itself, there and back, in this many seconds each way. 0 = you place yourself with Journey.";
            case pTide: return "Pushes the whole legion toward you (+) or away from you (-). Automate it.";
            case pEbb: return "How much the legion surges closer and falls back on its own, slowly.";
            case pMilling: return "Every copy walks about its own patch, so nothing stands still: gentle doppler and a slow drift in the panning.";
            case pWeight: return "Transposes every copy: down for giants and heavy armour, up for small and light.";
            case pStaggerMode: return "Who hits first: at random, front rank first, back rank first, left to right, a ripple around you, or two alternating volleys.";
            case pStaggerTime: return "The longest stagger between the first and last copy.";
            case pSync: return "Locks the stagger to the host tempo (each copy lands on a step of the Division, up to 8 steps, set by Stagger), Keep Marching to one step per beat and Answer to whole beats.";
            case pDivision: return "The step size of the synced stagger.";
            case pMail: return "Chainmail: a jingle of rings on every hit of every copy, from its own place.";
            case pPlate: return "Plate armour: a metal clank on every hit of every copy, each tuned differently.";
            case pGround: return "What the legion stands on: it colours every copy and sets how much the ground reflects.";
            case pBounce: return "The reflection off the ground between each copy and you (a short comb that changes with distance).";
            case pAir: return "How much distance dulls the highs (air absorption).";
            case pWind: return "Gusts that push the far copies' level and brightness around, each on its own.";
            case pReverb: return "Amount of the field reverb (more for far copies).";
            case pDecay: return "Length of the field reverb.";
            case pCliffs: return "An echo of every copy off cliffs behind you, coming back from the opposite side.";
            case pCliffDist: return "How far the cliffs are (the echo time).";
            case pLevel: return "Level of the legion.";
            case pDry: return "Your original sound mixed in.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            case pCrossover: return "The low-pass of the input that feeds the LFE channel (5.1 / 7.1): the low end arrives once, tight, not smeared by the copies.";
            default: return "";
        }
    }
}
