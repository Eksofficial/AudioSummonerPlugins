#pragma once

// Legion parameter table and presets.
// Legion makes no sounds of its own: you bring them (footsteps, gear, clashes, voices,
// drums, horns) and it simulates an army marching around you.

#include "SkParams.h"

namespace lgn
{
    enum ParamIndex
    {
        // the army
        pSize, pRagged, pSpread, pSpeed,
        pFight, pMood, pEnvironment,
        // where they stand
        pFormation, pDistance, pDepth, pFrontage, pGlide, pWidth,
        pBanners, pBearing1, pBearing2, pBearing3, pWheel,
        // march
        pSync, pCharge, pChargeTime, pHalt,
        // walk: you move through the army, the army surges, everyone walks about
        pJourney, pRoute, pReach, pWalk, pTide, pEbb, pMilling,
        // what you hear
        pSteps, pArmour, pVoices, pDrums, pHorns, pWeight, pPitchSpread, pVariation,
        // field
        pRoom, pWind,
        // output
        pLevel, pCeiling, pCrossover,
        // the scene, and the foe
        pScene, pSceneTime,
        pFoeSize, pFoeBearing, pFoeDist, pFoeApproach, pFoeMood, pFoePitch,
        // the camp
        pCampSounds, pBeds, pAmbience,
        // the campaign
        pArc, pLength, pClock, pTravel,
        // your input: the banks are built from what plays into the track
        pFromInput,
        kNumParams
    };

    // commands: Listen Folded on / off
    enum Command { cmdFoldOn = 0, cmdFoldOff = 1 };

    inline const char* const kRoutes[]       = { "Advance", "Flank Left", "Flank Right" };
    inline const char* const kFormations[]   = { "Phalanx", "Wedge", "Flank", "Encircle", "Ring", "Column", "Skirmish", "Testudo" };
    inline const char* const kMoods[]        = { "Calm", "Weary", "Grim", "Eager", "Fierce", "Triumphant", "Panicked" };
    inline const char* const kEnvironments[] = { "Open Field", "Forest", "Mountain Pass", "Courtyard", "Stone Streets", "Great Hall", "Swamp", "Snowfield", "Desert", "Bridge" };
    inline const char* const kCrossovers[]   = { "80 Hz", "120 Hz" };
    inline const char* const kArcs[]         = { "Off", "Patrol", "Pursuit", "Siege", "Invasion" };
    inline const char* const kClocks[]       = { "Host Timeline", "Free Run" };
    inline const char* const kScenes[]       = { "March", "Alert", "Ambush", "Battle", "Aftermath", "Rout", "Camp" };

    enum Mood { mCalm = 0, mWeary, mGrim, mEager, mFierce, mTriumphant, mPanicked, kMoodCount };
    // What is happening: the scene sets the army's mood and pace, and brings in the foe.
    enum Scene { sMarch = 0, sAlert, sAmbush, sBattle, sAftermath, sRout, sCamp, kSceneCount };
    enum Arc { aOff = 0, aPatrol, aPursuit, aSiege, aInvasion, kArcCount };
    enum Environment { eField = 0, eForest, ePass, eCourtyard, eStreets, eHall, eSwamp, eSnow, eDesert, eBridge, kEnvCount };

    // Your sounds: the engine's memory slots are grouped into banks. A bank with
    // nothing in it is silent.
    // Camp: one-shots of camp life (tents, hammering, cooking, a horse). Beds: endless
    // loops, one sound each: the fire, the camp's talk, the animals, the air (the air
    // plays in every scene, under everything).
    enum Bank { bSteps = 0, bGear, bFight, bVoices, bDrums, bHorns, bCamp, bBeds, kBanks };
    inline constexpr int kBankFirst[kBanks] = { 0, 5, 8, 12, 16, 18, 20, 24 };
    inline constexpr int kBankCount[kBanks] = { 5, 3, 4, 4, 2, 2, 4, 4 };
    inline const char* const kBankNames[kBanks] = { "Footsteps", "Gear", "Fighting", "Voices", "Drums", "Horns", "Camp", "Beds" };
    enum BedSlot { bedFire = 0, bedTalk, bedBeasts, bedAir, kBeds };
    inline const char* const kBedNames[kBeds] = { "fire", "talk", "beasts", "air" };
    inline constexpr int kSlots = 28;
    inline constexpr double kSlotSeconds = 3.0;

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont (  "size",       "Band Size",        1.0f,  500.0f, 1.0f,   60.0f, 0, "soldiers", 60.0f),
        sk::cont (  "ragged",     "Ragged",           0.0f,  100.0f, 1.0f,   35.0f, 0, "%"),
        sk::cont (  "spread",     "Spread",           0.0f,  200.0f, 1.0f,   40.0f, 0, "%"),
        sk::cont (  "speed",      "Speed",            0.0f,  200.0f, 1.0f,  100.0f, 0, "steps/min"),
        sk::cont (  "fight",      "Fighting",         0.0f,  100.0f, 1.0f,    0.0f, 0, "%"),
        sk::choice ("mood",       "Mood",             kMoods, 2),
        sk::choice ("environment","Environment",      kEnvironments, 0),
        sk::choice ("formation",  "Formation",        kFormations, 5),
        sk::cont (  "distance",   "Distance",         1.0f,  120.0f, 0.5f,   12.0f, 1, "m", 30.0f),
        sk::cont (  "depth",      "Depth of Ranks",   0.0f,   80.0f, 0.5f,   20.0f, 1, "m"),
        sk::cont (  "frontage",   "Frontage",        10.0f,  180.0f, 1.0f,   70.0f, 0, "deg"),
        sk::cont (  "glide",      "Move Time",        0.0f,   10.0f, 0.05f,   1.0f, 2, "s", 2.0f),
        sk::cont (  "width",      "Stereo Width",     0.0f,  100.0f, 1.0f,  100.0f, 0, "%"),
        sk::cont (  "banners",    "Banners",          1.0f,    3.0f, 1.0f,    1.0f, 0, ""),
        sk::cont (  "bearing1",   "Banner I",      -180.0f,  180.0f, 1.0f,    0.0f, 0, "deg"),
        sk::cont (  "bearing2",   "Banner II",     -180.0f,  180.0f, 1.0f,  -90.0f, 0, "deg"),
        sk::cont (  "bearing3",   "Banner III",    -180.0f,  180.0f, 1.0f,   90.0f, 0, "deg"),
        sk::cont (  "wheel",      "Wheel",          -60.0f,   60.0f, 0.5f,    0.0f, 1, "deg/s"),
        sk::toggle ("sync",       "Step to Tempo",    false),
        sk::toggle ("charge",     "Charge",           false),
        sk::cont (  "chargeTime", "Charge Time",      0.5f,   30.0f, 0.1f,    6.0f, 1, "s", 6.0f),
        sk::cont (  "halt",       "Halt At",          1.0f,  120.0f, 0.5f,    3.0f, 1, "m", 20.0f),
        sk::cont (  "journey",    "Journey",          0.0f,  100.0f, 1.0f,    0.0f, 0, "%"),
        sk::choice ("route",      "Route",            kRoutes, 0),
        sk::cont (  "reach",      "Route Length",     5.0f,  200.0f, 1.0f,   40.0f, 0, "m", 40.0f),
        sk::cont (  "walk",       "Walk Time",        0.0f,  120.0f, 1.0f,    0.0f, 0, "s"),
        sk::cont (  "tide",       "Tide",          -100.0f,  100.0f, 1.0f,    0.0f, 0, "%"),
        sk::cont (  "ebb",        "Ebb and Flow",     0.0f,  100.0f, 1.0f,   25.0f, 0, "%"),
        sk::cont (  "milling",    "Milling",          0.0f,  100.0f, 1.0f,   30.0f, 0, "%"),
        sk::cont (  "steps",      "Footsteps",        0.0f,  100.0f, 1.0f,  100.0f, 0, "%"),
        sk::cont (  "armour",     "Armour and Gear",  0.0f,  100.0f, 1.0f,   50.0f, 0, "%"),
        sk::cont (  "voices",     "Voices",           0.0f,  100.0f, 1.0f,   40.0f, 0, "%"),
        sk::cont (  "drums",      "War Drums",        0.0f,  100.0f, 1.0f,    0.0f, 0, "%"),
        sk::cont (  "horns",      "War Horns",        0.0f,  100.0f, 1.0f,    0.0f, 0, "%"),
        sk::cont (  "weight",     "Weight",         -12.0f,   12.0f, 0.1f,    0.0f, 1, "st"),
        sk::cont (  "pitchSpread","Pitch Spread",     0.0f,  100.0f, 1.0f,   50.0f, 0, "%"),
        sk::cont (  "variation",  "Variation",        0.0f,  100.0f, 1.0f,   60.0f, 0, "%"),
        sk::cont (  "room",       "Environment Amount", 0.0f, 100.0f, 1.0f,  50.0f, 0, "%"),
        sk::cont (  "wind",       "Wind",             0.0f,  100.0f, 1.0f,    0.0f, 0, "%"),
        sk::cont (  "level",      "Army Level",     -24.0f,   12.0f, 0.1f,    0.0f, 1, "dB"),
        sk::cont (  "ceiling",    "Ceiling",        -12.0f,    0.0f, 0.1f,   -1.0f, 1, "dB"),
        sk::choice ("crossover",  "LFE Crossover",    kCrossovers, 0),
        sk::choice ("scene",      "Scene",            kScenes, 0),
        sk::cont (  "sceneTime",  "Change Time",      1.0f,   30.0f, 0.5f,    8.0f, 1, "s", 8.0f),
        sk::cont (  "foeSize",    "Foe Soldiers",     0.0f,  500.0f, 1.0f,   80.0f, 0, "soldiers", 60.0f),
        sk::cont (  "foeBearing", "Foe Bearing",   -180.0f,  180.0f, 1.0f,   30.0f, 0, "deg"),
        sk::cont (  "foeDist",    "Foe Distance",    10.0f,  300.0f, 1.0f,  120.0f, 0, "m", 80.0f),
        sk::cont (  "foeApproach","Approach Time",    3.0f,  120.0f, 0.5f,   20.0f, 1, "s", 20.0f),
        sk::choice ("foeMood",    "Foe Mood",         kMoods, 4),
        sk::cont (  "foePitch",   "Foe Voice",       -6.0f,    6.0f, 0.1f,   -1.0f, 1, "st"),
        sk::cont (  "campSounds", "Camp Sounds",      0.0f,  100.0f, 1.0f,   60.0f, 0, "%"),
        sk::cont (  "beds",       "Camp Beds",        0.0f,  100.0f, 1.0f,   70.0f, 0, "%"),
        sk::cont (  "ambience",   "Ambience",         0.0f,  100.0f, 1.0f,   40.0f, 0, "%"),
        sk::choice ("arc",        "Campaign",         kArcs, 0),
        sk::cont (  "length",     "Campaign Length",  2.0f,   60.0f, 0.5f,   10.0f, 1, "min", 10.0f),
        sk::choice ("clock",      "Campaign Clock",   kClocks, 0),
        sk::toggle ("travel",     "Travel",           true),
        sk::toggle ("fromInput",  "Build From Input", true),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Column on the Road",   { { pSize, 80 }, { pSpeed, 100 }, { pMood, mGrim }, { pEnvironment, eField }, { pFormation, 5 }, { pDistance, 6 }, { pDepth, 50 },
                                        { pArmour, 55 }, { pVoices, 15 }, { pDrums, 40 }, { pRagged, 25 } } },
            { "Weary Retreat",        { { pSize, 120 }, { pSpeed, 78 }, { pMood, mWeary }, { pEnvironment, eSwamp }, { pFormation, 5 }, { pDistance, 7 }, { pDepth, 60 },
                                        { pArmour, 70 }, { pVoices, 25 }, { pRagged, 70 }, { pWeight, -1 }, { pRoom, 45 } } },
            { "Parade Ground",        { { pSize, 48 }, { pSpeed, 112 }, { pMood, mTriumphant }, { pEnvironment, eCourtyard }, { pFormation, 0 }, { pDistance, 14 }, { pDepth, 16 },
                                        { pArmour, 45 }, { pVoices, 45 }, { pDrums, 85 }, { pHorns, 30 }, { pRagged, 8 }, { pSync, 1 } } },
            { "Forest Patrol",        { { pSize, 14 }, { pSpeed, 70 }, { pMood, mCalm }, { pEnvironment, eForest }, { pFormation, 6 }, { pDistance, 14 }, { pDepth, 25 },
                                        { pArmour, 35 }, { pVoices, 5 }, { pRagged, 55 }, { pWind, 30 }, { pRoom, 60 } } },
            { "Mountain Pass March",  { { pSize, 90 }, { pSpeed, 96 }, { pMood, mGrim }, { pEnvironment, ePass }, { pFormation, 5 }, { pDistance, 18 }, { pDepth, 70 },
                                        { pArmour, 50 }, { pVoices, 10 }, { pDrums, 35 }, { pHorns, 20 }, { pRoom, 75 }, { pWind, 25 } } },
            { "Through the Streets",  { { pSize, 40 }, { pSpeed, 104 }, { pMood, mEager }, { pEnvironment, eStreets }, { pFormation, 5 }, { pDistance, 5 }, { pDepth, 30 },
                                        { pArmour, 55 }, { pVoices, 30 }, { pDrums, 30 }, { pRoom, 70 } } },
            { "Muster in the Hall",   { { pSize, 36 }, { pSpeed, 60 }, { pMood, mCalm }, { pEnvironment, eHall }, { pFormation, 0 }, { pDistance, 10 }, { pDepth, 12 },
                                        { pArmour, 60 }, { pVoices, 15 }, { pHorns, 25 }, { pRoom, 70 }, { pRagged, 40 } } },
            { "Snowbound Column",     { { pSize, 55 }, { pSpeed, 74 }, { pMood, mWeary }, { pEnvironment, eSnow }, { pFormation, 5 }, { pDistance, 8 }, { pDepth, 50 },
                                        { pArmour, 40 }, { pVoices, 5 }, { pWind, 55 }, { pRagged, 50 }, { pWeight, -1 } } },
            { "Desert Host",          { { pSize, 300 }, { pSpeed, 92 }, { pMood, mGrim }, { pEnvironment, eDesert }, { pFormation, 0 }, { pDistance, 60 }, { pDepth, 70 }, { pFrontage, 140 },
                                        { pSpread, 120 }, { pArmour, 45 }, { pVoices, 10 }, { pDrums, 50 }, { pHorns, 40 }, { pWind, 35 }, { pLevel, 4 } } },
            { "Crossing the Bridge",  { { pSize, 30 }, { pSpeed, 100 }, { pMood, mGrim }, { pEnvironment, eBridge }, { pFormation, 5 }, { pDistance, 4 }, { pDepth, 35 },
                                        { pArmour, 60 }, { pVoices, 10 }, { pRagged, 20 } } },
            { "Charge Across the Plain", { { pSize, 150 }, { pSpeed, 160 }, { pMood, mFierce }, { pEnvironment, eField }, { pFormation, 1 }, { pDistance, 90 }, { pDepth, 40 },
                                        { pCharge, 1 }, { pChargeTime, 12 }, { pHalt, 5 }, { pFight, 20 }, { pArmour, 70 }, { pVoices, 85 }, { pHorns, 60 }, { pDrums, 30 } } },
            { "Shield Wall Melee",    { { pSize, 70 }, { pSpeed, 40 }, { pMood, mFierce }, { pEnvironment, eField }, { pFormation, 7 }, { pDistance, 7 }, { pDepth, 6 }, { pFight, 90 },
                                        { pArmour, 70 }, { pVoices, 65 }, { pDrums, 25 }, { pRagged, 50 } } },
            { "Surrounded",           { { pSize, 200 }, { pSpeed, 50 }, { pMood, mFierce }, { pEnvironment, eField }, { pFormation, 4 }, { pDistance, 10 }, { pDepth, 15 }, { pSpread, 120 },
                                        { pFight, 85 }, { pArmour, 55 }, { pVoices, 80 }, { pRagged, 65 }, { pWheel, 5 } } },
            { "Panic in the Camp",    { { pSize, 60 }, { pSpeed, 170 }, { pMood, mPanicked }, { pEnvironment, eField }, { pFormation, 6 }, { pDistance, 12 }, { pDepth, 25 },
                                        { pFight, 35 }, { pArmour, 70 }, { pVoices, 90 }, { pRagged, 95 }, { pMilling, 80 } } },
            { "Siege of the Gate",    { { pSize, 120 }, { pSpeed, 30 }, { pMood, mFierce }, { pEnvironment, eCourtyard }, { pFormation, 0 }, { pDistance, 14 }, { pDepth, 12 }, { pFight, 80 },
                                        { pArmour, 60 }, { pVoices, 70 }, { pDrums, 55 }, { pHorns, 35 }, { pRoom, 75 } } },
            { "Victory March",        { { pSize, 100 }, { pSpeed, 108 }, { pMood, mTriumphant }, { pEnvironment, eStreets }, { pFormation, 5 }, { pDistance, 6 }, { pDepth, 60 },
                                        { pArmour, 55 }, { pVoices, 85 }, { pDrums, 80 }, { pHorns, 70 }, { pRoom, 75 }, { pSync, 1 } } },
            { "Marching in the Dark", { { pSize, 25 }, { pSpeed, 85 }, { pMood, mGrim }, { pEnvironment, ePass }, { pFormation, 5 }, { pDistance, 5 }, { pDepth, 25 },
                                        { pArmour, 80 }, { pVoices, 0 }, { pRagged, 25 }, { pRoom, 80 }, { pLevel, 3 } } },
            { "Walk Among Them",      { { pSize, 70 }, { pSpeed, 90 }, { pMood, mGrim }, { pEnvironment, eField }, { pFormation, 5 }, { pDistance, 10 }, { pDepth, 60 },
                                        { pWalk, 40 }, { pReach, 45 }, { pMilling, 40 }, { pArmour, 50 }, { pVoices, 20 }, { pDrums, 30 } } },
            { "Flanking the Host",    { { pSize, 180 }, { pSpeed, 100 }, { pMood, mEager }, { pEnvironment, eField }, { pFormation, 0 }, { pDistance, 40 }, { pDepth, 40 }, { pRoute, 1 },
                                        { pWalk, 50 }, { pReach, 60 }, { pArmour, 50 }, { pVoices, 25 }, { pDrums, 40 }, { pHorns, 25 } } },
            { "Closing In",           { { pSize, 110 }, { pSpeed, 100 }, { pMood, mFierce }, { pEnvironment, eForest }, { pFormation, 3 }, { pDistance, 60 }, { pDepth, 30 }, { pTide, 70 },
                                        { pEbb, 20 }, { pArmour, 55 }, { pVoices, 40 }, { pDrums, 45 } } },
            { "Raiders at the Ford",  { { pSize, 22 }, { pSpeed, 140 }, { pMood, mEager }, { pEnvironment, eSwamp }, { pFormation, 6 }, { pDistance, 14 }, { pDepth, 18 }, { pFight, 45 },
                                        { pArmour, 45 }, { pVoices, 75 }, { pRagged, 75 } } },
            { "Two Armies Meet",      { { pSize, 400 }, { pSpeed, 60 }, { pMood, mFierce }, { pEnvironment, eField }, { pFormation, 0 }, { pDistance, 55 }, { pDepth, 60 }, { pFrontage, 150 },
                                        { pBanners, 2 }, { pBearing1, -35 }, { pBearing2, 35 }, { pSpread, 140 }, { pFight, 55 }, { pArmour, 55 }, { pVoices, 70 }, { pDrums, 70 },
                                        { pHorns, 55 }, { pLevel, 5 } } },
            { "Foe on the Ridge",     { { pSize, 90 }, { pSpeed, 90 }, { pMood, mGrim }, { pEnvironment, eField }, { pFormation, 0 }, { pDistance, 8 }, { pDepth, 20 },
                                        { pScene, sAlert }, { pFoeSize, 150 }, { pFoeBearing, 25 }, { pFoeDist, 140 }, { pFoeMood, mFierce },
                                        { pArmour, 55 }, { pVoices, 30 }, { pDrums, 30 }, { pHorns, 40 } } },
            { "Battle Line",          { { pSize, 160 }, { pSpeed, 90 }, { pMood, mGrim }, { pEnvironment, eField }, { pFormation, 0 }, { pDistance, 10 }, { pDepth, 25 }, { pFrontage, 110 },
                                        { pScene, sBattle }, { pFoeSize, 200 }, { pFoeBearing, 0 }, { pFoeDist, 110 }, { pFoeApproach, 25 }, { pFoeMood, mFierce },
                                        { pArmour, 65 }, { pVoices, 70 }, { pDrums, 50 }, { pHorns, 50 }, { pSpread, 80 } } },
            { "Ambushed in the Forest", { { pSize, 40 }, { pSpeed, 90 }, { pMood, mCalm }, { pEnvironment, eForest }, { pFormation, 5 }, { pDistance, 6 }, { pDepth, 35 },
                                        { pScene, sAmbush }, { pFoeSize, 50 }, { pFoeApproach, 14 }, { pFoeMood, mFierce }, { pFoePitch, -2 },
                                        { pArmour, 55 }, { pVoices, 70 }, { pHorns, 40 }, { pRagged, 45 }, { pRoom, 60 } } },
            { "Rout",                 { { pSize, 90 }, { pSpeed, 110 }, { pMood, mPanicked }, { pEnvironment, eField }, { pFormation, 6 }, { pDistance, 10 }, { pDepth, 30 },
                                        { pScene, sRout }, { pFoeSize, 160 }, { pFoeMood, mTriumphant }, { pArmour, 70 }, { pVoices, 80 }, { pHorns, 40 }, { pRagged, 85 } } },
            { "After the Battle",     { { pSize, 70 }, { pSpeed, 60 }, { pMood, mWeary }, { pEnvironment, eField }, { pFormation, 6 }, { pDistance, 12 }, { pDepth, 30 },
                                        { pScene, sAftermath }, { pFoeSize, 120 }, { pFoeDist, 60 }, { pArmour, 60 }, { pVoices, 45 }, { pRagged, 70 }, { pMilling, 60 } } },
            { "Night Camp",           { { pSize, 80 }, { pMood, mCalm }, { pEnvironment, eField }, { pFormation, 6 }, { pDistance, 8 }, { pDepth, 20 },
                                        { pScene, sCamp }, { pVoices, 35 }, { pArmour, 30 }, { pCampSounds, 70 }, { pBeds, 80 }, { pAmbience, 50 }, { pRoom, 55 } } },
            { "Camp in the Pass",     { { pSize, 50 }, { pMood, mWeary }, { pEnvironment, ePass }, { pFormation, 6 }, { pDistance, 8 }, { pDepth, 20 },
                                        { pScene, sCamp }, { pVoices, 25 }, { pCampSounds, 60 }, { pBeds, 75 }, { pAmbience, 60 }, { pRoom, 75 }, { pWind, 40 } } },
            { "Campaign: Patrol",     { { pSize, 40 }, { pSpeed, 92 }, { pMood, mCalm }, { pEnvironment, eField }, { pFormation, 5 }, { pDistance, 6 }, { pDepth, 30 },
                                        { pArc, aPatrol }, { pLength, 10 }, { pFoeSize, 30 }, { pFoeMood, mEager }, { pFoeApproach, 15 },
                                        { pArmour, 50 }, { pVoices, 30 }, { pHorns, 30 }, { pCampSounds, 60 }, { pBeds, 70 }, { pAmbience, 40 } } },
            { "Campaign: Pursuit",    { { pSize, 60 }, { pSpeed, 104 }, { pMood, mEager }, { pEnvironment, eForest }, { pFormation, 6 }, { pDistance, 8 }, { pDepth, 25 },
                                        { pArc, aPursuit }, { pLength, 8 }, { pFoeSize, 90 }, { pFoeMood, mFierce }, { pFoeApproach, 12 },
                                        { pArmour, 55 }, { pVoices, 55 }, { pHorns, 40 }, { pRagged, 50 }, { pCampSounds, 50 }, { pBeds, 60 }, { pAmbience, 40 } } },
            { "Campaign: Siege",      { { pSize, 200 }, { pSpeed, 90 }, { pMood, mGrim }, { pEnvironment, eField }, { pFormation, 0 }, { pDistance, 12 }, { pDepth, 30 }, { pFrontage, 120 },
                                        { pArc, aSiege }, { pLength, 15 }, { pTravel, 0 }, { pFoeSize, 250 }, { pFoeDist, 150 }, { pFoeApproach, 30 }, { pFoeMood, mFierce },
                                        { pArmour, 60 }, { pVoices, 60 }, { pDrums, 50 }, { pHorns, 50 }, { pSpread, 90 }, { pCampSounds, 60 }, { pBeds, 70 }, { pAmbience, 40 } } },
            { "Campaign: Invasion",   { { pSize, 300 }, { pSpeed, 100 }, { pMood, mEager }, { pEnvironment, eField }, { pFormation, 5 }, { pDistance, 8 }, { pDepth, 60 },
                                        { pArc, aInvasion }, { pLength, 20 }, { pFoeSize, 200 }, { pFoeDist, 130 }, { pFoeApproach, 25 }, { pFoeMood, mGrim },
                                        { pArmour, 60 }, { pVoices, 60 }, { pDrums, 60 }, { pHorns, 55 }, { pSpread, 80 }, { pCampSounds, 60 }, { pBeds, 70 }, { pAmbience, 40 } } },
            { "One Giant",            { { pSize, 3 }, { pSpeed, 60 }, { pMood, mGrim }, { pEnvironment, eField }, { pFormation, 7 }, { pDistance, 14 }, { pDepth, 1 }, { pWeight, -9 },
                                        { pArmour, 30 }, { pVoices, 0 }, { pRagged, 10 }, { pRoom, 60 } } },
        };
        return p;
    }

    // One line of help per parameter (hover tooltips).
    inline const char* help (int p)
    {
        switch (p)
        {
            case pSize: return "How many soldiers are in the army, from a squad to five hundred. The more of them, the denser and louder the tramp and the roar.";
            case pRagged: return "How ragged they are: from one drilled body stepping and shouting as one to a mob, each its own timing, pitch, level and tone.";
            case pSpread: return "How big each soldier is: 0% a point, 100% spills into the speakers either side, 200% a wash all around you.";
            case pSpeed: return "How fast they move, in steps a minute. 0 = standing, 60 a slow walk, 100 a march, 140 double time, 180 running.";
            case pFight: return "Just walking, or fighting? 0 = a march, 100 = an all-out melee. The more fighting, the fewer steps and the more clashes, cries and gear.";
            case pMood: return "How the army feels. Calm, Weary (dragging, slow, low), Grim (tight, heavy), Eager, Fierce (loud and fast), Triumphant (chanting in unison) or Panicked (everyone at once, in no order).";
            case pEnvironment: return "Where they are: sets the ground, the echoes, the room and the air. Open Field, Forest, Mountain Pass, Courtyard, Stone Streets, Great Hall, Swamp, Snowfield, Desert or Bridge.";
            case pFormation: return "How they stand around each banner: a line, a wedge, two wings, behind you, a ring, a marching column, loose skirmishers or a tight shield block.";
            case pDistance: return "How far the front rank is. Level falls with distance (6 dB per doubling) and the sound arrives later.";
            case pDepth: return "How far back the ranks go behind the front one.";
            case pFrontage: return "How wide each formation is, in degrees around you.";
            case pGlide: return "How long Distance and Depth take to reach a new value: the army walks there, with real doppler.";
            case pWidth: return "Stereo output only: how wide the field is left and right.";
            case pBanners: return "How many squads the army splits into (1 to 3), each standing at its own banner.";
            case pBearing1: return "Where banner I stands around you (0 = in front, + = to the right). Drag it on the field.";
            case pBearing2: return "Where banner II stands around you (with Banners at 2 or 3).";
            case pBearing3: return "Where banner III stands around you (with Banners at 3).";
            case pWheel: return "Turns the whole army around you, in degrees per second (minus is anticlockwise).";
            case pSync: return "Locks the step to the host tempo: one step a beat. The drums beat with it.";
            case pCharge: return "Turn on and the army charges from Distance to Halt At, over Charge Time (running as it goes, with a horn); turn off and it walks back. Set Halt At beyond Distance for a retreat.";
            case pChargeTime: return "How long the charge (or the walk back) takes.";
            case pHalt: return "Where the charge stops.";
            case pJourney: return "Where you stand on your route through the army: 0 at the start, 100 at the end. The army stays put and you walk past it. Automate it, or use Walk Time.";
            case pRoute: return "Advance: straight ahead through the ranks. Flank: an arc round the side, looking at the army.";
            case pReach: return "How long the route is.";
            case pWalk: return "Walk the route by itself, there and back, in this many seconds each way. 0 = you place yourself with Journey.";
            case pTide: return "Pushes the whole army toward you (+) or away from you (-). Automate it.";
            case pEbb: return "How much the army surges closer and falls back on its own, slowly.";
            case pMilling: return "Every soldier walks about their own patch, so nothing stands still: gentle doppler and a slow drift in the panning.";
            case pSteps: return "The level of the tramp: your Footsteps sounds, one per soldier per step.";
            case pArmour: return "How much gear rattles with each step and each blow: your Gear sounds. 0 = silent armour.";
            case pVoices: return "How much the army shouts: grunts, calls, and, if the mood is for it, a chant in unison. Your Voices sounds.";
            case pDrums: return "Drummers marching with the army, on every step. Your Drums sounds. 0 = none.";
            case pHorns: return "Horn calls from the ranks: at the charge, when the fighting starts, and now and then on the march. Your Horns sounds.";
            case pWeight: return "Transposes every sound: down for giants and heavy armour, up for small and light.";
            case pPitchSpread: return "How far apart the pitches of your sounds are, each time one plays (evenly spread, plus a little random).";
            case pVariation: return "How different every play of a sound is from the next: where it starts, how long it lasts, how it fades in and out, its level, its tone and a slow wobble.";
            case pRoom: return "How much of the environment you hear: its echoes, its room and its reflections. 0 = a dry recording.";
            case pWind: return "Gusts that push the far soldiers' level and brightness around, each on its own.";
            case pLevel: return "Level of the army.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            case pScene: return "What is happening. March; Alert (the foe shows itself at Foe Distance and the army tightens); Ambush (the foe springs out of a flank, close); Battle (the foe advances over Approach Time, runs the last stretch and the lines meet); Aftermath (the foe falls back, the army is spent); Rout (you flee, the foe chases from behind); Camp (the army halts and makes camp: your Camp sounds and Beds, the soldiers sit around you). With a Campaign on, the campaign picks the scene; choosing one here takes over until its next leg.";
            case pSceneTime: return "How long a change of scene takes: moods, pace and the camp slide over this time.";
            case pFoeSize: return "How many soldiers the foe has. 0 = no foe: Alert, Ambush, Battle and Rout are then the army alone.";
            case pFoeBearing: return "Where the foe shows itself (0 = ahead, + = to the right). Drag the foe's banner on the field. Ambush and Rout pick their own side.";
            case pFoeDist: return "How far away the foe first shows itself.";
            case pFoeApproach: return "How long the foe takes to cross to your lines in a Battle (an Ambush is quicker). It runs the last third.";
            case pFoeMood: return "How the foe feels: how they step, shout and chant (the same moods as your army).";
            case pFoePitch: return "The foe plays your sounds too, transposed by this and a little harsher, so you can tell the two sides apart.";
            case pCampSounds: return "Camp life in the Camp scene: your Camp sounds (tents, hammering, cooking, a horse), played by the soldiers around you now and then.";
            case pBeds: return "The camp's endless beds in the Camp scene: the fire (just ahead of you), the talk (all around), the animals (behind you). Your Beds sounds, looped without repeating.";
            case pAmbience: return "The air: your fourth Beds sound, all around you in every scene (louder in camp).";
            case pArc: return "A campaign: Legion tells the story by itself, leg by leg (marching, camps, alarms, ambushes, battles, routs), from the seed (NEW ARMY rolls another). Patrol: mostly the road and the camp. Pursuit: hunted, ambushed, fleeing. Siege: long camps and assaults. Invasion: marching, winning, marching on. Off: you choose the Scene.";
            case pLength: return "How long the whole campaign is. After its last leg it stays there.";
            case pClock: return "Host Timeline: the campaign follows the song position, so the same bar is always the same moment of the campaign and bounces match (move the cursor to hear a moment). Free Run: it runs on its own from when the plugin starts.";
            case pTravel: return "The campaign goes somewhere: on the march it moves on to new places (forest, a pass, a bridge, streets...), starting from Environment. Off: it stays in Environment.";
            case pFromInput: return "Legion listens to its track and builds its banks from what it hears: every hit, voice and texture is bent into footsteps, mail, steel, drums, voices, horns, camp life and the beds (fire, talk, beasts, air), and keeps being renewed as you play. Sounds you load always come first; an empty slot fills from your input. Off: only your loaded sounds.";
            case pCrossover: return "The low-pass of the army that feeds the LFE channel (5.1 / 7.1): the low end arrives once, tight, not smeared by the copies.";
            default: return "";
        }
    }
}
