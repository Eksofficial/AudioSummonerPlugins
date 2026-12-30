#pragma once

// Biome parameter table and presets. Biome makes an ambience of your own sounds: six layers of one-shots (birds, insects, water...)
// scattered round you in 3D, and two beds under them. You choose a Category for each layer, point it at a folder, and the sounds
// that fit are loaded. Nothing is generated.

#include "SkParams.h"
#include "SkFolder.h"
#include <vector>

namespace bio
{
    constexpr int kSpots = 6, kBeds = 2, kSpotSlots = 4, kBedSlots = 2;
    constexpr double kSlotSeconds = 8.0;                                 // how the sounds lie in memory: BiomePrep.h
    constexpr int spotFirst (int l) { return l * kSpotSlots; }
    constexpr int bedFirst (int b) { return kSpots * kSpotSlots + b * kBedSlots; }

    enum ParamIndex
    {
        pCat0 = 0,                                  // + layer: the category (what the folder pick looks for)
        pLvl0 = pCat0 + kSpots,                     // + layer: level (dB)
        pDen0 = pLvl0 + kSpots,                     // + layer: events a minute
        pRng0 = pDen0 + kSpots,                     // + layer: how far it may be (m)
        pPit0 = pRng0 + kSpots,                     // + layer: pitch spread (%)
        pBCat0 = pPit0 + kSpots,                    // + bed
        pBLvl0 = pBCat0 + kBeds,
        pBWide0 = pBLvl0 + kBeds,
        pEnv = pBWide0 + kBeds, pRoom, pAir, pVariation, pActivity, pHeight,
        pLevel, pCeiling,
        pFollow,
        kNumParams
    };

    enum Category { cBirds = 0, cInsects, cFrogs, cAnimals, cWind, cWater, cRain, cFoliage, cSteps, cCreaks, cMetal, cVoices, cFire, cMachines, cBells, cImpacts, kCategories };
    inline const char* const kCategoryNames[kCategories] = { "Birds", "Insects", "Frogs, Night", "Animals", "Wind", "Water", "Rain", "Foliage",
                                                             "Footsteps", "Creaks", "Metal", "Voices", "Fire", "Machines", "Bells", "Impacts" };
    inline const char* const kEnvNames[] = { "Open Field", "Forest", "Canyon", "Cave", "Hall", "Swamp", "Streets" };
    // reverb size, decay (s), damping (Hz) per environment
    inline constexpr double kEnvSize[7] = { 0.7, 0.85, 1.8, 1.6, 1.4, 0.9, 1.2 };
    inline constexpr double kEnvDecay[7] = { 0.8, 1.5, 3.5, 4.0, 2.6, 1.9, 2.2 };
    inline constexpr double kEnvDamp[7] = { 6500.0, 4500.0, 5500.0, 3500.0, 5000.0, 3000.0, 5500.0 };

    // What the folder pick looks for in each category (words in file and folder names, and UCS CatIDs; first guesses from memory of the UCS list).
    inline sk::folder::Target categoryTarget (int cat, int firstSlot, int count, bool bed)
    {
        using sk::folder::Prof;
        struct C { const char* kw; const char* avoid; const char* ucs; };
        static const C c[kCategories] = {
            { "bird,birds,crow,raven,owl,sparrow,songbird,chirp,tweet,seagull,gull,robin,finch,dove,hawk,eagle", "", "BIRDSong,BIRDMisc,BIRDCrow,BIRDFowl,BIRDRapt,BIRDSea,AMBBird" },
            { "insect,insects,cricket,crickets,cicada,bee,fly,mosquito,grasshopper,locust,buzz,bug", "", "ANMLInsc,AMBInsc,INSCBuzz,INSCMisc" },
            { "frog,frogs,toad,night,owl,swamp,peeper,croak", "", "ANMLAmph,AMBSwmp,AMBNite,ANMLFrog" },
            { "animal,deer,wolf,fox,dog,cow,sheep,goat,horse,pig,cat,howl,bark,growl,bear,boar", "", "ANMLMisc,ANMLWild,ANMLFarm,ANMLDog,ANMLWdog,ANMLCat,ANMLHors,ANMLRdnt,ANMLBat" },
            { "wind,gust,breeze,air,howl,whistle,draft", "voice,speech", "WIND,WINDGust,WINDTurb,WINDTonl,WINDVege,WINDInt,WINDDsgn,AMBAir" },
            { "water,drip,drips,drop,splash,stream,brook,river,creek,pour,bubble,trickle,pond,lake,wave,waves", "", "WATRDrip,WATRSplsh,WATRFlow,WATRBubl,WATRPour,WATRMisc,WATRStrm,WATRRiv,AMBLake,AMBSea" },
            { "rain,drizzle,storm,thunder,lightning,downpour,shower,hail", "", "WEATRain,WEATThdr,WEATStrm,WEATMisc,RAIN,THUN" },
            { "leaf,leaves,foliage,branch,branches,twig,rustle,grass,bush,tree,forest,crunch", "", "FOLYFoli,PLNTLeaf,PLNTBrnch,PLNTGrass,FOLYGrass,FOLYVege,AMBForst" },
            { "step,steps,footstep,footsteps,walk,boot,gravel,mud,snow,stride", "", "FEETHmn,FEETMisc,FOLYFeet,MOVEHmn" },
            { "creak,creaks,wood,wooden,door,hinge,plank,beam,floor,rope,timber,groan", "", "WOODCreak,WOODMisc,WOODImpt,DOORCreak,DOORWood,DOORAntq,ROPEMvmt,WOODBrk" },
            { "metal,chain,chains,iron,clank,clink,rattle,scrape,anvil,gate,steel", "", "METLCreak,METLClank,METLMisc,METLImpt,METLHndl,CHAINMvmt,CHAINHndl,METLRatl,GATEMetl" },
            { "voice,voices,distant,murmur,crowd,walla,shout,call,cheer,chant,speech", "", "CRWDWalla,CRWDQuiet,CRWDConv,CRWDCheer,CRWDMisc,VOXMisc,VOXShout,VOXMurm" },
            { "fire,campfire,crackle,flame,burn,bonfire,embers,torch,fireplace", "", "FIREBurn,FIRECrkl,FIREMisc,FIRETrch,FIREIgn" },
            { "machine,machinery,engine,motor,fan,hum,generator,gear,gears,mechanical,drone,factory", "", "MACHMisc,MACHEngn,MOTRMisc,MOTRElec,ENGNMisc,AMBFact,MACHGear,MACHMtr" },
            { "bell,bells,chime,chimes,gong,toll,wind chime,carillon,ring", "", "BELLMisc,BELLChrc,BELLTolls,BELLHand,CHIMES,GONGMisc,METLBell" },
            { "impact,hit,thud,thump,bang,slam,crash,boom,drop,knock,rock,stone,rumble", "", "IMPTMisc,IMPTMetl,IMPTWood,IMPTStne,IMPTHvy,EXPLMisc,STONImpt,STONRock,ROCKImpt" },
        };
        const C& k = c[cat];
        sk::folder::Category cc { kCategoryNames[cat], k.kw, k.avoid, bed ? Prof().sec (2) : Prof().sec (0.05f, 7), k.ucs };
        return { firstSlot, count, cc };
    }

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("cat1", "Layer 1 Category", kCategoryNames, cBirds), sk::choice ("cat2", "Layer 2 Category", kCategoryNames, cInsects), sk::choice ("cat3", "Layer 3 Category", kCategoryNames, cAnimals),
        sk::choice ("cat4", "Layer 4 Category", kCategoryNames, cFoliage), sk::choice ("cat5", "Layer 5 Category", kCategoryNames, cWater), sk::choice ("cat6", "Layer 6 Category", kCategoryNames, cCreaks),
        sk::cont ("lvl1", "Layer 1 Level", -36.0f, 6.0f, 0.1f, 0.0f, 1, "dB"), sk::cont ("lvl2", "Layer 2 Level", -36.0f, 6.0f, 0.1f, -3.0f, 1, "dB"), sk::cont ("lvl3", "Layer 3 Level", -36.0f, 6.0f, 0.1f, -3.0f, 1, "dB"),
        sk::cont ("lvl4", "Layer 4 Level", -36.0f, 6.0f, 0.1f, -6.0f, 1, "dB"), sk::cont ("lvl5", "Layer 5 Level", -36.0f, 6.0f, 0.1f, -3.0f, 1, "dB"), sk::cont ("lvl6", "Layer 6 Level", -36.0f, 6.0f, 0.1f, -6.0f, 1, "dB"),
        sk::cont ("den1", "Layer 1 Density", 0.0f, 120.0f, 0.5f, 14.0f, 1, "/min", 20.0f), sk::cont ("den2", "Layer 2 Density", 0.0f, 120.0f, 0.5f, 20.0f, 1, "/min", 20.0f), sk::cont ("den3", "Layer 3 Density", 0.0f, 120.0f, 0.5f, 5.0f, 1, "/min", 20.0f),
        sk::cont ("den4", "Layer 4 Density", 0.0f, 120.0f, 0.5f, 10.0f, 1, "/min", 20.0f), sk::cont ("den5", "Layer 5 Density", 0.0f, 120.0f, 0.5f, 8.0f, 1, "/min", 20.0f), sk::cont ("den6", "Layer 6 Density", 0.0f, 120.0f, 0.5f, 4.0f, 1, "/min", 20.0f),
        sk::cont ("rng1", "Layer 1 Range", 3.0f, 250.0f, 1.0f, 60.0f, 0, "m", 50.0f), sk::cont ("rng2", "Layer 2 Range", 3.0f, 250.0f, 1.0f, 25.0f, 0, "m", 50.0f), sk::cont ("rng3", "Layer 3 Range", 3.0f, 250.0f, 1.0f, 90.0f, 0, "m", 50.0f),
        sk::cont ("rng4", "Layer 4 Range", 3.0f, 250.0f, 1.0f, 15.0f, 0, "m", 50.0f), sk::cont ("rng5", "Layer 5 Range", 3.0f, 250.0f, 1.0f, 20.0f, 0, "m", 50.0f), sk::cont ("rng6", "Layer 6 Range", 3.0f, 250.0f, 1.0f, 30.0f, 0, "m", 50.0f),
        sk::cont ("pit1", "Layer 1 Pitch Spread", 0.0f, 100.0f, 1.0f, 35.0f, 0, "%"), sk::cont ("pit2", "Layer 2 Pitch Spread", 0.0f, 100.0f, 1.0f, 35.0f, 0, "%"), sk::cont ("pit3", "Layer 3 Pitch Spread", 0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("pit4", "Layer 4 Pitch Spread", 0.0f, 100.0f, 1.0f, 35.0f, 0, "%"), sk::cont ("pit5", "Layer 5 Pitch Spread", 0.0f, 100.0f, 1.0f, 35.0f, 0, "%"), sk::cont ("pit6", "Layer 6 Pitch Spread", 0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::choice ("bcat1", "Bed 1 Category", kCategoryNames, cWind), sk::choice ("bcat2", "Bed 2 Category", kCategoryNames, cRain),
        sk::cont ("blvl1", "Bed 1 Level", -48.0f, 0.0f, 0.1f, -14.0f, 1, "dB"), sk::cont ("blvl2", "Bed 2 Level", -48.0f, 0.0f, 0.1f, -48.0f, 1, "dB"),
        sk::cont ("bwide1", "Bed 1 Width", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"), sk::cont ("bwide2", "Bed 2 Width", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::choice ("env", "Environment", kEnvNames, 0),
        sk::cont ("room", "Room", 0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("air", "Air", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("variation", "Variation", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("activity", "Activity", 0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("height", "Height", 0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("level", "Level", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling", "Ceiling", -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::toggle ("followTransport", "Follow Timeline", true),
    };

    inline std::vector<sk::Preset> makePresets()
    {
        using V = std::vector<std::pair<int, float>>;
        std::vector<sk::Preset> ps;
        auto add = [&] (const char* name, V v) { ps.push_back ({ name, v }); };
        add ("Biome", {});
        add ("Morning Forest",  { { pEnv, 1 }, { pDen0 + 0, 30 }, { pDen0 + 1, 8 }, { pDen0 + 3, 14 }, { pRng0 + 0, 80 }, { pBLvl0, -18 }, { pRoom, 45 }, { pLvl0 + 0, -2 }, { pLvl0 + 1, -8 }, { pLvl0 + 2, -9 }, { pLvl0 + 3, -4 }, { pLvl0 + 4, -9 }, { pLvl0 + 5, -14 }, { pDen0 + 4, 4 }, { pDen0 + 5, 1 }, { pPit0 + 0, 50 }, { pPit0 + 3, 40 }, { pBWide0, 90 }, { pHeight, 55 }, { pVariation, 70 }, { pAir, 40 } });
        add ("Night Swamp",     { { pCat0 + 0, cFrogs }, { pCat0 + 1, cInsects }, { pCat0 + 2, cAnimals }, { pEnv, 5 }, { pDen0 + 0, 40 }, { pDen0 + 1, 50 }, { pDen0 + 2, 3 }, { pBCat0, cInsects }, { pBLvl0, -16 }, { pAir, 65 }, { pRoom, 50 }, { pCat0 + 3, cInsects }, { pLvl0 + 0, -2 }, { pLvl0 + 1, -5 }, { pLvl0 + 2, -6 }, { pLvl0 + 3, -12 }, { pLvl0 + 4, -8 }, { pLvl0 + 5, -12 }, { pDen0 + 4, 6 }, { pRng0 + 0, 40 }, { pRng0 + 1, 30 }, { pRng0 + 2, 120 }, { pPit0 + 0, 25 }, { pPit0 + 1, 15 }, { pPit0 + 2, 50 }, { pHeight, 15 }, { pVariation, 75 }, { pBCat0 + 1, cWater }, { pBLvl0 + 1, -36 }, { pActivity, 90 } });
        add ("Mountain Wind",   { { pEnv, 2 }, { pBCat0, cWind }, { pBLvl0, -8 }, { pBLvl0 + 1, -48 }, { pDen0 + 0, 4 }, { pRng0 + 0, 150 }, { pRoom, 55 }, { pAir, 70 }, { pLvl0 + 0, -6 }, { pLvl0 + 1, -14 }, { pLvl0 + 2, -12 }, { pDen0 + 1, 2 }, { pDen0 + 2, 1 }, { pDen0 + 3, 0 }, { pDen0 + 4, 2 }, { pDen0 + 5, 1 }, { pPit0 + 0, 20 }, { pBWide0, 100 }, { pHeight, 70 }, { pVariation, 50 }, { pActivity, 80 } });
        add ("Cave Drips",      { { pCat0 + 0, cWater }, { pCat0 + 1, cImpacts }, { pCat0 + 2, cCreaks }, { pEnv, 3 }, { pDen0 + 0, 28 }, { pDen0 + 1, 3 }, { pDen0 + 2, 2 }, { pRng0 + 0, 25 }, { pBLvl0, -24 }, { pRoom, 70 }, { pCat0 + 3, cWater }, { pCat0 + 4, cImpacts }, { pLvl0 + 0, -4 }, { pLvl0 + 1, -8 }, { pLvl0 + 2, -10 }, { pLvl0 + 3, -12 }, { pLvl0 + 4, -14 }, { pLvl0 + 5, -12 }, { pDen0 + 3, 6 }, { pDen0 + 4, 1 }, { pDen0 + 5, 1 }, { pRng0 + 3, 60 }, { pPit0 + 0, 15 }, { pPit0 + 1, 30 }, { pBWide0, 50 }, { pAir, 30 }, { pHeight, 10 }, { pVariation, 40 }, { pActivity, 80 } });
        add ("Rainy Village",   { { pCat0 + 0, cWater }, { pCat0 + 1, cCreaks }, { pCat0 + 2, cVoices }, { pEnv, 6 }, { pBCat0, cRain }, { pBLvl0, -9 }, { pDen0 + 2, 4 }, { pRng0 + 2, 70 }, { pRoom, 45 }, { pLvl0 + 0, -3 }, { pLvl0 + 1, -8 }, { pLvl0 + 2, -9 }, { pLvl0 + 3, -10 }, { pLvl0 + 4, -8 }, { pLvl0 + 5, -8 }, { pDen0 + 3, 6 }, { pDen0 + 4, 8 }, { pDen0 + 5, 3 }, { pPit0 + 0, 40 }, { pPit0 + 2, 25 }, { pBCat0 + 1, cWind }, { pBLvl0 + 1, -30 }, { pBWide0, 100 }, { pHeight, 25 }, { pVariation, 65 }, { pAir, 55 } });
        add ("Camp at Night",   { { pCat0 + 0, cFire }, { pCat0 + 1, cInsects }, { pCat0 + 2, cAnimals }, { pCat0 + 3, cFoliage }, { pEnv, 0 }, { pDen0 + 0, 40 }, { pRng0 + 0, 8 }, { pBCat0, cWind }, { pBLvl0, -20 }, { pCat0 + 4, cInsects }, { pCat0 + 5, cAnimals }, { pLvl0 + 0, -4 }, { pLvl0 + 1, -9 }, { pLvl0 + 2, -10 }, { pLvl0 + 3, -11 }, { pLvl0 + 4, -10 }, { pLvl0 + 5, -12 }, { pDen0 + 1, 12 }, { pDen0 + 2, 3 }, { pDen0 + 4, 10 }, { pDen0 + 5, 2 }, { pRng0 + 1, 30 }, { pRng0 + 2, 100 }, { pRng0 + 3, 20 }, { pPit0 + 0, 15 }, { pRoom, 25 }, { pAir, 45 }, { pVariation, 60 }, { pHeight, 20 }, { pBWide0, 70 }, { pBCat0 + 1, cFoliage }, { pBLvl0 + 1, -34 } });
        add ("Factory Floor",   { { pCat0 + 0, cMachines }, { pCat0 + 1, cMetal }, { pCat0 + 2, cImpacts }, { pEnv, 4 }, { pBCat0, cMachines }, { pBLvl0, -12 }, { pDen0 + 0, 12 }, { pDen0 + 1, 18 }, { pRoom, 60 }, { pCat0 + 3, cMachines }, { pCat0 + 4, cMetal }, { pCat0 + 5, cVoices }, { pLvl0 + 0, -5 }, { pLvl0 + 1, -8 }, { pLvl0 + 2, -7 }, { pLvl0 + 3, -10 }, { pLvl0 + 4, -12 }, { pLvl0 + 5, -16 }, { pDen0 + 3, 5 }, { pDen0 + 4, 6 }, { pDen0 + 5, 2 }, { pRng0 + 0, 30 }, { pRng0 + 1, 25 }, { pRng0 + 2, 15 }, { pPit0 + 0, 5 }, { pPit0 + 1, 10 }, { pPit0 + 2, 20 }, { pAir, 35 }, { pHeight, 10 }, { pVariation, 35 }, { pBWide0, 60 }, { pBCat0 + 1, cMetal }, { pBLvl0 + 1, -32 } });
        add ("Sparse",          { { pActivity, 40 }, { pBLvl0, -20 }, { pLvl0 + 3, -10 }, { pLvl0 + 4, -9 }, { pLvl0 + 5, -12 }, { pVariation, 80 }, { pHeight, 40 }, { pAir, 60 }, { pRoom, 50 } });
        add ("Busy",            { { pActivity, 180 }, { pBLvl0, -10 }, { pLvl0 + 3, -9 }, { pLvl0 + 4, -6 }, { pLvl0 + 5, -9 }, { pPit0 + 0, 50 }, { pPit0 + 1, 40 }, { pVariation, 45 }, { pHeight, 25 }, { pAir, 45 }, { pLevel, -2 } });
        // 1.1: six layers, both beds, per-layer levels and pitch spread, Height, Variation, Level and Ceiling
        add ("Jungle Dawn, Six Layers", { { pCat0 + 0, cBirds }, { pCat0 + 1, cInsects }, { pCat0 + 2, cFrogs }, { pCat0 + 3, cAnimals }, { pCat0 + 4, cFoliage }, { pCat0 + 5, cWater }, { pEnv, 1 }, { pRoom, 50 }, { pAir, 60 },
            { pLvl0 + 0, 0 }, { pLvl0 + 1, -6 }, { pLvl0 + 2, -9 }, { pLvl0 + 3, -4 }, { pLvl0 + 4, -10 }, { pLvl0 + 5, -8 },
            { pDen0 + 0, 40 }, { pDen0 + 1, 30 }, { pDen0 + 2, 12 }, { pDen0 + 3, 6 }, { pDen0 + 4, 20 }, { pDen0 + 5, 8 },
            { pRng0 + 0, 90 }, { pRng0 + 3, 60 }, { pRng0 + 4, 12 }, { pRng0 + 5, 40 }, { pPit0 + 0, 55 }, { pPit0 + 1, 20 }, { pPit0 + 3, 45 },
            { pBCat0, cWind }, { pBLvl0, -20 }, { pBCat0 + 1, cWater }, { pBLvl0 + 1, -22 }, { pBWide0, 100 }, { pBWide0 + 1, 70 },
            { pVariation, 80 }, { pHeight, 65 }, { pActivity, 110 }, { pLevel, 1 } });
        add ("Harbour Dusk",    { { pCat0 + 0, cBirds }, { pCat0 + 1, cBells }, { pCat0 + 2, cMetal }, { pCat0 + 3, cVoices }, { pCat0 + 4, cCreaks }, { pCat0 + 5, cWater }, { pEnv, 6 }, { pRoom, 40 }, { pAir, 55 },
            { pLvl0 + 0, -3 }, { pLvl0 + 1, -8 }, { pLvl0 + 2, -9 }, { pLvl0 + 3, -12 }, { pLvl0 + 4, -9 }, { pLvl0 + 5, -6 },
            { pDen0 + 0, 14 }, { pDen0 + 1, 2 }, { pDen0 + 2, 5 }, { pDen0 + 3, 6 }, { pDen0 + 4, 7 }, { pDen0 + 5, 18 },
            { pRng0 + 0, 120 }, { pRng0 + 1, 200 }, { pRng0 + 2, 60 }, { pRng0 + 3, 45 }, { pRng0 + 4, 25 }, { pRng0 + 5, 30 },
            { pBCat0, cWater }, { pBLvl0, -14 }, { pBCat0 + 1, cWind }, { pBLvl0 + 1, -24 }, { pHeight, 40 }, { pVariation, 70 }, { pCeiling, -2 } });
        add ("Ruined Temple, Quiet", { { pCat0 + 0, cWater }, { pCat0 + 1, cCreaks }, { pCat0 + 2, cBells }, { pCat0 + 3, cInsects }, { pCat0 + 4, cImpacts }, { pCat0 + 5, cVoices }, { pEnv, 4 }, { pRoom, 75 }, { pAir, 35 },
            { pLvl0 + 0, -4 }, { pLvl0 + 1, -8 }, { pLvl0 + 2, -14 }, { pLvl0 + 3, -12 }, { pLvl0 + 4, -10 }, { pLvl0 + 5, -20 },
            { pDen0 + 0, 6 }, { pDen0 + 1, 3 }, { pDen0 + 2, 1 }, { pDen0 + 3, 10 }, { pDen0 + 4, 2 }, { pDen0 + 5, 1 },
            { pRng0 + 0, 20 }, { pRng0 + 2, 70 }, { pRng0 + 5, 120 }, { pPit0 + 2, 10 }, { pPit0 + 5, 60 },
            { pBCat0, cWind }, { pBLvl0, -26 }, { pBWide0, 40 }, { pVariation, 45 }, { pActivity, 70 }, { pHeight, 20 }, { pLevel, -2.5f } });
        add ("Steady Machine Hall", { { pCat0 + 0, cMachines }, { pCat0 + 1, cMetal }, { pCat0 + 2, cImpacts }, { pCat0 + 3, cVoices }, { pCat0 + 4, cFire }, { pCat0 + 5, cCreaks }, { pEnv, 4 }, { pRoom, 65 }, { pAir, 40 },
            { pLvl0 + 0, -6 }, { pLvl0 + 1, -9 }, { pLvl0 + 2, -8 }, { pLvl0 + 3, -16 }, { pLvl0 + 4, -14 }, { pLvl0 + 5, -12 },
            { pDen0 + 0, 25 }, { pDen0 + 1, 20 }, { pDen0 + 2, 9 }, { pDen0 + 3, 3 }, { pDen0 + 4, 10 }, { pDen0 + 5, 4 },
            { pRng0 + 0, 35 }, { pRng0 + 1, 25 }, { pRng0 + 2, 18 }, { pPit0 + 0, 5 }, { pPit0 + 1, 10 }, { pPit0 + 2, 15 },
            { pBCat0, cMachines }, { pBLvl0, -12 }, { pBWide0, 60 }, { pBCat0 + 1, cMetal }, { pBLvl0 + 1, -30 }, { pVariation, 30 }, { pHeight, 15 }, { pLevel, -2 } });
        return ps;
    }
    inline const std::vector<sk::Preset>& presets() { static const std::vector<sk::Preset> p = makePresets(); return p; }

    inline const char* help (int i)
    {
        if (i >= pCat0 && i < pLvl0) return "What this layer is: the folder pick loads sounds that fit this category into the layer's four tiles (you can also drop your own sounds on them). A tile holds 8 s: several short files fit on one, and the more there are, the longer it takes until one comes back.";
        if (i >= pLvl0 && i < pDen0) return "How loud this layer is.";
        if (i >= pDen0 && i < pRng0) return "How many sounds a minute this layer fires, at random times (Activity scales every layer). Speech and footsteps wait for the one before them.";
        if (i >= pRng0 && i < pPit0) return "How far away this layer's sounds may be. Each one lands somewhere between near and this, at a random bearing round you; the farther, the quieter, duller and later.";
        if (i >= pPit0 && i < pBCat0) return "How much the pitch of each play varies.";
        if (i >= pBCat0 && i < pBLvl0) return "What this bed is: a long, steady sound under everything (wind, rain, a hum). It keeps 24 s of a stereo file or 48 s of a mono one and plays it in crossfaded sections, never as a fixed loop (a sound under 12 s loops).";
        if (i >= pBLvl0 && i < pBWide0) return "How loud this bed is. -48 is off.";
        if (i >= pBWide0 && i < pEnv) return "How wide the bed is: 0 is in the middle, 100 is all round you (a stereo file keeps its own sides; a mono one plays another moment on each side).";
        switch (i)
        {
            case pEnv:       return "The kind of place: sets the size, the decay and the damping of the reverb.";
            case pRoom:      return "How much of the place you hear.";
            case pAir:       return "How much the air eats the highs of far sounds.";
            case pVariation: return "How different each play is: pitch, volume, and how much of the sound is played. Sounds are cut only in their pauses, or with long fades where they have none. 0 always plays the whole sound.";
            case pActivity:  return "Every layer's density together. 100 is as set.";
            case pHeight:    return "How high up some sounds are (in 7.1 with height speakers, and in binaural).";
            case pLevel:     return "Output level.";
            case pFollow:    return "On: the ambience plays only while your DAW's timeline is moving, and falls silent (the room rings out) when it stops. Off: it plays all the time. Presets leave this as you set it.";
            case pCeiling:   return "Maximum output level (look-ahead limiter).";
            default:         return "";
        }
    }
}
