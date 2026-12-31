#pragma once

// Biome parameter table. Biome makes an ambience of your own sounds: up to 16 of them placed on an island around you, each one-shots or
// a loop. You choose a Category for each, point it at a folder, and the files that fit are loaded. Nothing is generated.

#include <algorithm>
#include <cmath>
#include "SkParams.h"
#include "SkFolder.h"
#include <string>
#include <vector>

namespace bio
{
    // 16 sounds, each either one-shots (four tiles) or a loop (one long sound), placed on an island around the listener
    constexpr int kSounds = 16, kSpots = kSounds, kBeds = kSounds, kSpotSlots = 4, kBedSlots = 1;
    constexpr double kSlotSeconds = 8.0;                                 // how the sounds lie in memory: BiomePrep.h
    constexpr int spotFirst (int l) { return l * kSpotSlots; }
    constexpr int bedFirst (int b) { return b * kSpotSlots; }

    enum ParamIndex
    {
        pOn0 = 0,                               // + sound, for each of these
        pCat0 = pOn0 + kSounds,                 // category (what the folder pick looks for)
        pLoop0 = pCat0 + kSounds,               // 0 one-shots, 1 a loop
        pLvl0 = pLoop0 + kSounds,               // level (dB, -48 off)
        pDen0 = pLvl0 + kSounds,                // one-shots a minute
        pRng0 = pDen0 + kSounds,                // attenuation range (m)
        pPit0 = pRng0 + kSounds,                // pitch spread (%)
        pSpread0 = pPit0 + kSounds,             // one-shots play at random inside the range (else in the middle)
        pWhen0 = pSpread0 + kSounds,            // day and night, day, night
        pX0 = pWhen0 + kSounds,                 // where it stands (m)
        pZ0 = pX0 + kSounds,
        pLift0 = pZ0 + kSounds,                 // height above the ground (m)
        pWid0 = pLift0 + kSounds,               // a loop's width (%)
        pEnv = pWid0 + kSounds, pRoom, pAir, pVariation, pActivity, pHeight,
        pHour, pIsland, pEarX, pEarZ, pYaw,     // the listener: where, and facing (the camera is your head)
        pLevel, pCeiling, pFollow,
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

    inline const char* const kLoopNames[] = { "One-shots", "Loop" };
    inline const char* const kSpreadNames[] = { "In the middle", "Random in range" };
    inline const char* const kWhenNames[] = { "Day and night", "Day only", "Night only", "Dawn", "Morning", "Midday", "Afternoon", "Dusk", "Twilight", "Midnight" };
    inline const char* const kIslandNames[] = { "City wall", "Forest falls", "Mountain ruins", "Your picture" };

    // ---- the time of day (the page has the same three, in web/app.js)
    inline double ramp (double x, double from, double to) { const double t = std::clamp ((x - from) / (to - from), 0.0, 1.0); return t * t * (3.0 - 2.0 * t); }
    // how much of a sound is awake at this hour (0..1), by its When: it scales a loop's level, and how often a one-shot comes.
    // Day and Night give way to each other over an hour round 05:48 and 20:12; the rest are Starchaser's habits (StarchaserDsp.h)
    inline double awakeAt (int when, double hour)
    {
        auto g = [hour] (double c, double sd) { double d = std::fabs (hour - c); d = std::min (d, 24.0 - d); const double w = std::exp (-0.5 * d * d / (sd * sd)); return w < 0.02 ? 0.0 : w; };
        const double day = ramp (hour, 5.3, 6.3) * (1.0 - ramp (hour, 19.7, 20.7));
        switch (when)
        {
            case 1:  return day;
            case 2:  return 1.0 - day;
            case 3:  return g (5.8, 1.1);
            case 4:  return g (8.5, 1.8);
            case 5:  return g (12.5, 2.2);
            case 6:  return g (15.5, 2.0);
            case 7:  return g (18.8, 1.2);
            case 8:  return std::max (g (5.8, 1.0), g (18.8, 1.0));
            case 9:  return g (0.0, 1.8);
            default: return 1.0;
        }
    }
    // how far into the evening and night the air is (0..1): none from 07:00 to 18:30, all from 21:30 to 04:30
    inline double nightAir (double hour) { return std::max (ramp (hour, 18.5, 21.5), 1.0 - ramp (hour, 4.5, 7.0)); }

    // a new instance: the city wall's five places (silent until sounds are loaded)
    struct Start { int cat; bool loop; float level, den, rng, pit; bool spread; int when; float x, z, lift; };
    inline constexpr Start kStart[5] = {
        { cFire,    false,  0, 40,  9, 15, false, 0, -1.5f, -4.2f, 0.6f },
        { cWater,   true,  -3, 12, 14,  0, false, 0,  5.5f,  6.0f, 0.6f },
        { cWind,    true,  -6,  4, 60,  0, false, 0, -6.2f, -5.8f, 9.0f },
        { cBirds,   false,  0,  8, 24, 35, true,  1, 10.0f, -5.0f, 4.5f },
        { cInsects, false, -6, 20, 16, 35, true,  2, -7.0f,  6.0f, 0.6f },
    };

    // ids and names are built once; ParamInfo keeps pointers into them
    struct Table
    {
        std::vector<std::string> text;
        std::vector<sk::ParamInfo> p;
        Table()
        {
            text.reserve (2 * 13 * kSounds + 4);
            p.reserve (kNumParams);
            auto str = [this] (std::string s) { text.push_back (std::move (s)); return text.back().c_str(); };
            auto id = [&] (int i, const char* k) { return str ("s" + std::to_string (i + 1) + k); };
            auto nm = [&] (int i, const char* k) { return str ("Sound " + std::to_string (i + 1) + " " + k); };
            const Start none { cBirds, false, 0, 10, 16, 35, true, 0, 0, 0, 0.6f };
            auto at = [&] (int i) -> const Start& { return i < 5 ? kStart[i] : none; };
            for (int i = 0; i < kSounds; ++i) p.push_back (sk::toggle (id (i, "on"), nm (i, "Placed"), i < 5));
            for (int i = 0; i < kSounds; ++i) p.push_back (sk::choice (id (i, "cat"), nm (i, "Category"), kCategoryNames, at (i).cat));
            for (int i = 0; i < kSounds; ++i) { auto c = sk::choice (id (i, "loop"), nm (i, "Plays As"), kLoopNames, at (i).loop); c.automatable = false; p.push_back (c); }
            for (int i = 0; i < kSounds; ++i) p.push_back (sk::cont (id (i, "lvl"), nm (i, "Level"), -48.0f, 6.0f, 0.1f, at (i).level, 1, "dB"));
            for (int i = 0; i < kSounds; ++i) p.push_back (sk::cont (id (i, "den"), nm (i, "Density"), 0.0f, 120.0f, 0.5f, at (i).den, 1, "/min", 20.0f));
            for (int i = 0; i < kSounds; ++i) p.push_back (sk::cont (id (i, "rng"), nm (i, "Range"), 3.0f, 250.0f, 1.0f, at (i).rng, 0, "m", 40.0f));
            for (int i = 0; i < kSounds; ++i) p.push_back (sk::cont (id (i, "pit"), nm (i, "Pitch Spread"), 0.0f, 100.0f, 1.0f, at (i).pit, 0, "%"));
            for (int i = 0; i < kSounds; ++i) p.push_back (sk::choice (id (i, "at"), nm (i, "Plays At"), kSpreadNames, at (i).spread));
            for (int i = 0; i < kSounds; ++i) p.push_back (sk::choice (id (i, "when"), nm (i, "When"), kWhenNames, at (i).when));
            for (int i = 0; i < kSounds; ++i) p.push_back (sk::cont (id (i, "x"), nm (i, "X"), -20.0f, 20.0f, 0.1f, at (i).x, 1, "m"));
            for (int i = 0; i < kSounds; ++i) p.push_back (sk::cont (id (i, "z"), nm (i, "Z"), -20.0f, 20.0f, 0.1f, at (i).z, 1, "m"));
            for (int i = 0; i < kSounds; ++i) p.push_back (sk::cont (id (i, "lift"), nm (i, "Height"), 0.0f, 12.0f, 0.1f, at (i).lift, 1, "m"));
            for (int i = 0; i < kSounds; ++i) p.push_back (sk::cont (id (i, "wid"), nm (i, "Width"), 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"));
            p.push_back (sk::choice ("env", "Environment", kEnvNames, 0));
            p.push_back (sk::cont ("room", "Room", 0.0f, 100.0f, 1.0f, 35.0f, 0, "%"));
            p.push_back (sk::cont ("air", "Air", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"));
            p.push_back (sk::cont ("variation", "Variation", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"));
            p.push_back (sk::cont ("activity", "Activity", 0.0f, 200.0f, 1.0f, 100.0f, 0, "%"));
            p.push_back (sk::cont ("height", "Height", 0.0f, 100.0f, 1.0f, 30.0f, 0, "%"));
            p.push_back (sk::cont ("hour", "Hour", 0.0f, 24.0f, 0.05f, 18.4f, 2, "h"));
            p.push_back (sk::choice ("island", "Island", kIslandNames, 0));
            p.push_back (sk::cont ("earx", "Listener X", -20.0f, 20.0f, 0.1f, 1.0f, 1, "m"));
            p.push_back (sk::cont ("earz", "Listener Z", -20.0f, 20.0f, 0.1f, 1.0f, 1, "m"));
            p.push_back (sk::cont ("yaw", "Listener Facing", -180.0f, 180.0f, 1.0f, 24.0f, 0, "deg"));
            p.push_back (sk::cont ("level", "Level", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"));
            p.push_back (sk::cont ("ceiling", "Ceiling", -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"));
            p.push_back (sk::toggle ("followTransport", "Follow Timeline", true));
        }
    };
    inline const Table& table() { static const Table t; return t; }
    inline const sk::ParamInfo* const kParams = table().p.data();

    inline std::vector<sk::Preset> makePresets() { return { { "Default", {} } }; }
    inline const std::vector<sk::Preset>& presets() { static const std::vector<sk::Preset> p = makePresets(); return p; }

    inline const char* help (int i)
    {
        if (i >= pOn0 && i < pCat0) return "Whether this sound is on the island.";
        if (i < pLoop0) return "What this sound is: the folder pick loads files that fit (you can also drop your own on its tiles).";
        if (i < pLvl0) return "One-shots fire at random times; a loop is one long sound that goes on under them.";
        if (i < pDen0) return "How loud it is. -48 is off.";
        if (i < pRng0) return "How many sounds a minute, at random times (Activity scales all of them). Speech and footsteps wait for the one before.";
        if (i < pPit0) return "The attenuation range: you hear it inside this distance, fading toward the edge.";
        if (i < pSpread0) return "How much the pitch of each play varies.";
        if (i < pWhen0) return "Where one-shots play: always in the middle, or at random inside the range.";
        if (i < pX0) return "When it is awake: all the time, by day, by night, or most at one time of day. It swells and fades as the hour moves.";
        if (i < pLift0) return "Where it stands on the island.";
        if (i < pWid0) return "How high it is: above your ear it comes from above (7.1 with height, binaural). Frogs, animals, footsteps, voices, fire and machines stay on the ground; one-shots at random in the range follow the Height dial instead.";
        if (i < pEnv) return "How wide a loop is: 0 comes from its place alone, 100 spreads to both sides of it.";
        switch (i)
        {
            case pEnv:       return "The kind of place: the surfaces your sounds bounce off, and the size, decay and damping of the reverb.";
            case pRoom:      return "How much of the place you hear: the first echoes off its surfaces, and its reverb.";
            case pAir:       return "How much the air eats the highs of far sounds.";
            case pVariation: return "How different each play is: pitch, volume, and how much of the sound is played. 0 always plays the whole sound.";
            case pActivity:  return "Every sound's density together. 100 is as set.";
            case pHeight:    return "How often sounds that play at random come from above (7.1 with height, binaural).";
            case pHour:      return "The time of day: the light, which sounds are awake, and from dusk a little more reverb and farther-carrying air.";
            case pIsland:    return "The scenery. Your sounds stay.";
            case pYaw:       return "The way you face: it follows the camera.";
            case pLevel:     return "Output level.";
            case pCeiling:   return "Maximum output level (look-ahead limiter).";
            case pFollow:    return "On: plays only while your DAW's timeline is moving. Off: all the time.";
            default:         return "";
        }
    }
}
