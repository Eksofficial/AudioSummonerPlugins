#pragma once

// Colosseum parameter table, presets and help. Everything that shapes an action is a parameter (saved, undoable, automatable).
// The sounds themselves are not: they live in the containers (ColosseumBank.h) and are saved with the session as file paths.
// Presets are action recipes: they set who acts, what they do and how, and the timing and pitch of each layer. They leave alone
// everything about your files and your animation: the containers' level and random ranges, mutes, locks, the hit frame and the output.

#include <string>
#include <vector>
#include "SkParams.h"

namespace col
{
    // The containers. Each one is a layer of the action and a row of the timeline, in about the order they are heard.
    enum Lane { lCloth, lFeet, lVoice, lCharge, lCast, lProj, lWhoosh, lImpact, lSpell, lReact, lTail, lSweet, kLanes };

    struct LaneInfo { const char* key; const char* name; const char* file; const char* what; };
    inline const LaneInfo kLane[kLanes] =
    {
        { "cloth",  "Foley, Cloth",    "Foley",       "cloth, leather, armour and gear moving" },
        { "feet",   "Footsteps",       "Footsteps",   "single footsteps, scuffs and landings" },
        { "voice",  "Voice Effort",    "Voice",       "grunts, shouts and breaths of the one who acts" },
        { "charge", "Spell Charge",    "Charge",      "a spell gathering: risers, hums, crackles" },
        { "cast",   "Spell Cast",      "Cast",        "the moment a spell is released" },
        { "proj",   "Projectile",      "Projectile",  "a spell in flight, or the body of a channelled one" },
        { "whoosh", "Whoosh",          "Whoosh",      "weapon swings and body movement through air" },
        { "impact", "Impact",          "Impact",      "weapon and body hits" },
        { "spell",  "Spell Impact",    "SpellImpact", "a spell landing" },
        { "react",  "Enemy Reaction",  "Reaction",    "the one who is hit: pain, grunts, deaths" },
        { "tail",   "Tail, Debris",    "Tail",        "what is left after the hit: debris, rings, scrapes, rumble" },
        { "sweet",  "Sweetener",       "Sweetener",   "an extra colour on the hit: metal, magic, bone, sub" },
    };

    enum Action { aLight, aHeavy, aCombo, aBlock, aMiss, aWalk, aRun, aJump, aLand, aDodge, aSlide, aQuick, aCharged, aProjectile, aBlast, aBuff, aChannel, kActions };
    enum Family { fMelee, fMove, fSpell };
    enum Character { cHero, cBrute, cRogue, cBeast, kCharacters };
    enum Weapon { wFists, wDagger, wSword, wAxe, wHammer, kWeapons };

    inline const char* const kActionNames[kActions] = { "Light Attack", "Heavy Attack", "Combo", "Block, Parry", "Miss",
                                                        "Walk", "Run", "Jump", "Land", "Dodge Roll", "Slide",
                                                        "Quick Cast", "Charged Cast", "Projectile", "Area Blast", "Buff, Heal", "Channel" };
    inline const char* const kActionFile[kActions] = { "LightAttack", "HeavyAttack", "Combo", "Block", "Miss", "Walk", "Run", "Jump", "Land", "DodgeRoll", "Slide",
                                                       "QuickCast", "ChargedCast", "Projectile", "AreaBlast", "Buff", "Channel" };
    inline const char* const kCharacterNames[kCharacters] = { "Hero", "Brute", "Rogue", "Beast" };
    inline const char* const kWeaponNames[kWeapons] = { "Fists", "Dagger", "Sword", "Axe", "Hammer" };
    inline Family familyOf (int a) { return a <= aMiss ? fMelee : a <= aSlide ? fMove : fSpell; }

    inline const char* const kHitModes[3] = { "Natural", "Frame", "Time" };
    inline const char* const kFpsNames[9] = { "23.976", "24", "25", "29.97", "30", "50", "59.94", "60", "120" };
    inline const double kFps[9] = { 24000.0 / 1001.0, 24.0, 25.0, 30000.0 / 1001.0, 30.0, 50.0, 60000.0 / 1001.0, 60.0, 120.0 };

    enum ParamIndex
    {
        // the action
        pAction, pChar, pWeapon,
        pWeight, pSpeed, pAggro, pDist, pArmour,
        pGap, pCount,
        // the finish
        pMake, pSub, pRoom, pWidth,
        // each layer: when and how high
        pOff, pPitch = pOff + kLanes,
        // ---- from here on presets leave everything alone ----
        pHitMode = pPitch + kLanes, pHitFrame, pFps, pHitTime,
        pVary, pMatch, pStand, pKeys, pCut, pLevel, pCeil,
        pMute, pLock = pMute + kLanes, pLev = pLock + kLanes, pPitRnd = pLev + kLanes, pVolRnd = pPitRnd + kLanes,
        kNumParams = pVolRnd + kLanes
    };

    inline const sk::ParamInfo* params()
    {
        struct Table
        {
            std::vector<std::string> text;            // the layers' ids and names (kept: ParamInfo points into them)
            std::vector<sk::ParamInfo> p;
            Table()
            {
                text.reserve ((size_t) kLanes * 14);
                p.resize ((size_t) kNumParams);
                p[pAction] = sk::choice ("action", "Action", kActionNames, aLight);
                p[pChar]   = sk::choice ("character", "Character", kCharacterNames, cHero);
                p[pWeapon] = sk::choice ("weapon", "Weapon", kWeaponNames, wSword);
                p[pWeight] = sk::cont ("weight",  "Weight",     0.0f, 100.0f, 1.0f, 50.0f, 0, "%");
                p[pSpeed]  = sk::cont ("speed",   "Speed",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%");
                p[pAggro]  = sk::cont ("aggro",   "Aggression", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%");
                p[pDist]   = sk::cont ("distance","Distance",   0.0f, 100.0f, 1.0f, 0.0f,  0, "%");
                p[pArmour] = sk::cont ("armour",  "Armour",     0.0f, 100.0f, 1.0f, 30.0f, 0, "%");
                p[pGap]    = sk::cont ("gap",     "Gap",        0.0f, 5000.0f, 1.0f, 0.0f, 0, "ms", 900.0f);
                p[pCount]  = sk::cont ("count",   "Count",      0.0f, 12.0f, 1.0f, 0.0f, 0, "");
                p[pMake]   = sk::cont ("make",    "Make Room",  0.0f, 100.0f, 1.0f, 60.0f, 0, "%");
                p[pSub]    = sk::cont ("sub",     "Sub",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%");
                p[pRoom]   = sk::cont ("room",    "Room",       0.0f, 100.0f, 1.0f, 12.0f, 0, "%");
                p[pWidth]  = sk::cont ("width",   "Width",      0.0f, 100.0f, 1.0f, 40.0f, 0, "%");
                p[pVary]   = sk::toggle ("vary",  "New take every play", true);

                p[pHitMode]  = sk::choice ("hitmode", "Hit Lands", kHitModes, 0);
                p[pHitFrame] = sk::cont ("hitframe", "Hit Frame", 0.0f, 600.0f, 1.0f, 12.0f, 0, "", 60.0f);
                p[pFps]      = sk::choice ("fps", "Frame Rate", kFpsNames, 4);
                p[pHitTime]  = sk::cont ("hittime", "Hit Time", 0.0f, 10000.0f, 1.0f, 400.0f, 0, "ms", 1500.0f);
                p[pMatch]    = sk::toggle ("match", "Match file levels", true);
                p[pStand]    = sk::toggle ("standins", "Stand-ins for empty containers", false);
                p[pKeys]     = sk::toggle ("keys", "MIDI keys pick the action", false);
                p[pCut]      = sk::toggle ("cut", "A new note cuts the last", false);
                p[pLevel]    = sk::cont ("level", "Output", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB");
                p[pCeil]     = sk::cont ("ceiling", "Ceiling", -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB");
                for (int l = 0; l < kLanes; ++l)
                {
                    const std::string k = kLane[l].key, n = kLane[l].name;
                    p[(size_t) (pOff + l)]    = sk::cont (keep ("off_" + k),  keep (n + ": Timing"), -1000.0f, 1000.0f, 1.0f, 0.0f, 0, "ms");
                    p[(size_t) (pPitch + l)]  = sk::cont (keep ("pit_" + k),  keep (n + ": Pitch"), -24.0f, 24.0f, 0.1f, 0.0f, 1, "st");
                    p[(size_t) (pMute + l)]   = sk::toggle (keep ("mute_" + k), keep (n + ": Mute"), false);
                    p[(size_t) (pLock + l)]   = sk::toggle (keep ("lock_" + k), keep (n + ": Lock"), false);
                    p[(size_t) (pLev + l)]    = sk::cont (keep ("lev_" + k),  keep (n + ": Level"), -36.0f, 12.0f, 0.1f, 0.0f, 1, "dB", -6.0f);
                    p[(size_t) (pPitRnd + l)] = sk::cont (keep ("prn_" + k),  keep (n + ": Random Pitch"), 0.0f, 12.0f, 0.1f, 1.0f, 1, "st", 3.0f);
                    p[(size_t) (pVolRnd + l)] = sk::cont (keep ("vrn_" + k),  keep (n + ": Random Level"), 0.0f, 12.0f, 0.1f, 1.5f, 1, "dB", 4.0f);
                }
            }
            const char* keep (std::string s) { text.push_back (std::move (s)); return text.back().c_str(); }
        };
        static const Table t;
        return t.p.data();
    }

    // Action recipes, by family.
    inline const std::vector<sk::Preset>& presets()
    {
        auto off = [] (int l) { return (int) pOff + l; };
        auto pit = [] (int l) { return (int) pPitch + l; };
        static const std::vector<sk::Preset> p =
        {
            // melee
            { "Hero Light Attack",       {} },
            { "Hero Heavy Attack",       { { pAction, aHeavy }, { pWeight, 62 }, { pAggro, 60 } } },
            { "Hero Combo",              { { pAction, aCombo }, { pAggro, 60 } } },
            { "Rogue Dagger Flurry",     { { pAction, aCombo }, { pChar, cRogue }, { pWeapon, wDagger }, { pCount, 5 }, { pWeight, 32 }, { pSpeed, 72 }, { pAggro, 45 }, { pArmour, 15 }, { pSub, 25 } } },
            { "Rogue Backstab",          { { pChar, cRogue }, { pWeapon, wDagger }, { pWeight, 45 }, { pSpeed, 60 }, { pAggro, 20 }, { pArmour, 10 }, { pRoom, 6 }, { off (lReact), 60 }, { pit (lReact), -1 } } },
            { "Brute Hammer Smash",      { { pAction, aHeavy }, { pChar, cBrute }, { pWeapon, wHammer }, { pWeight, 85 }, { pSpeed, 40 }, { pAggro, 75 }, { pArmour, 40 }, { pSub, 80 }, { pRoom, 18 } } },
            { "Brute Axe Against Plate", { { pAction, aHeavy }, { pChar, cBrute }, { pWeapon, wAxe }, { pWeight, 72 }, { pAggro, 80 }, { pArmour, 95 }, { pSub, 60 } } },
            { "Beast Claw Swipe",        { { pChar, cBeast }, { pWeapon, wFists }, { pWeight, 60 }, { pSpeed, 64 }, { pAggro, 85 }, { pArmour, 5 }, { pit (lWhoosh), 2 } } },
            { "Beast Mauling",           { { pAction, aCombo }, { pChar, cBeast }, { pWeapon, wFists }, { pCount, 4 }, { pWeight, 70 }, { pSpeed, 60 }, { pAggro, 100 }, { pArmour, 10 }, { pSub, 60 } } },
            { "Shield Block",            { { pAction, aBlock }, { pWeight, 62 }, { pArmour, 80 }, { pSub, 45 } } },
            { "Quick Parry",             { { pAction, aBlock }, { pChar, cRogue }, { pWeight, 35 }, { pSpeed, 68 }, { pArmour, 90 }, { pSub, 15 } } },
            { "Swing and a Miss",        { { pAction, aMiss }, { pWeight, 60 }, { pAggro, 55 } } },
            // movement
            { "Patrol Walk",             { { pAction, aWalk }, { pCount, 6 }, { pSub, 10 } } },
            { "Armoured March",          { { pAction, aWalk }, { pChar, cBrute }, { pCount, 6 }, { pWeight, 75 }, { pArmour, 90 }, { pSub, 35 } } },
            { "Sneak",                   { { pAction, aWalk }, { pChar, cRogue }, { pCount, 4 }, { pWeight, 20 }, { pSpeed, 32 }, { pAggro, 5 }, { pArmour, 0 }, { pSub, 0 }, { pRoom, 5 } } },
            { "Battle Run",              { { pAction, aRun }, { pCount, 8 }, { pAggro, 60 }, { pArmour, 55 }, { pSub, 20 } } },
            { "Beast Gallop",            { { pAction, aRun }, { pChar, cBeast }, { pCount, 8 }, { pWeight, 78 }, { pSpeed, 62 }, { pAggro, 70 }, { pArmour, 0 }, { pSub, 45 } } },
            { "Leap",                    { { pAction, aJump }, { pSpeed, 56 } } },
            { "Heavy Landing",           { { pAction, aLand }, { pWeight, 80 }, { pArmour, 60 }, { pSub, 70 }, { pRoom, 16 } } },
            { "Dodge Roll",              { { pAction, aDodge }, { pArmour, 35 }, { pSub, 15 } } },
            { "Knee Slide",              { { pAction, aSlide }, { pArmour, 50 }, { pSub, 10 } } },
            // spells
            { "Quick Bolt",              { { pAction, aQuick }, { pSpeed, 60 }, { pWeight, 42 }, { pSub, 35 } } },
            { "Charged Cast",            { { pAction, aCharged }, { pWeight, 72 }, { pAggro, 65 }, { pSub, 75 }, { pRoom, 20 } } },
            { "Fireball",                { { pAction, aProjectile }, { pWeight, 62 }, { pAggro, 60 }, { pSub, 65 }, { pRoom, 18 } } },
            { "Long Shot",               { { pAction, aProjectile }, { pGap, 1700 }, { pDist, 35 }, { pWeight, 55 }, { pRoom, 25 } } },
            { "Ground Eruption",         { { pAction, aBlast }, { pChar, cBrute }, { pWeight, 88 }, { pAggro, 80 }, { pSub, 100 }, { pRoom, 28 }, { pWidth, 70 } } },
            { "Frost Nova",              { { pAction, aBlast }, { pChar, cRogue }, { pWeight, 35 }, { pSpeed, 62 }, { pSub, 30 }, { pRoom, 25 }, { pWidth, 80 }, { pit (lSpell), 3 }, { pit (lTail), 4 } } },
            { "Healing Light",           { { pAction, aBuff }, { pWeight, 28 }, { pSpeed, 42 }, { pAggro, 10 }, { pSub, 0 }, { pRoom, 32 }, { pWidth, 65 } } },
            { "War Cry",                 { { pAction, aBuff }, { pChar, cBrute }, { pWeight, 75 }, { pAggro, 95 }, { pSub, 60 }, { pRoom, 22 }, { off (lVoice), 60 } } },
            { "Channelled Beam",         { { pAction, aChannel }, { pGap, 3200 }, { pAggro, 60 }, { pRoom, 15 }, { pWidth, 55 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pAction:   return "What happens. Each action has its own timing: a heavy attack winds up longer, swings lower and slower, lands later and leaves more behind; it is not a louder light one.";
            case pChar:     return "Who does it. Hero is the reference; the Brute is slower, lower and heavier on their feet; the Rogue is quick, light and nearly silent; the Beast has a big voice, no gear, and swings two claws.";
            case pWeapon:   return "What they swing (melee only). It changes the pitch and speed of the whoosh, the weight of the hit and the length of the wind-up.";
            case pWeight:   return "How heavy it is: lower pitch, a longer wind-up, more sub and a longer tail. 50 is as the action has it.";
            case pSpeed:    return "How fast it is: the wind-up, the gaps between hits or steps and the pitch of the whoosh. 50 is as the action has it, 100 is twice as fast, 0 half as fast.";
            case pAggro:    return "How violent it is: a louder, higher voice, a harder impact, a stronger reaction and a slightly shorter wind-up.";
            case pDist:     return "How far away it happens: quieter, duller, narrower and more of the room.";
            case pArmour:   return "How much metal there is on the one who is hit (melee, spells) or on the one who moves (movement): more gear in the Foley, a brighter and harder impact, a voice behind a helmet.";
            case pGap:      return "The time between two hits or steps, the flight time of a projectile, or how long a channelled spell holds. 0 is Auto: the action's own time, changed by Speed.";
            case pCount:    return "How many hits a combo has (the last one is the finisher), or how many steps are taken. 0 is Auto.";
            case pMake:     return "Layers make room for each other: the voice, the whoosh and the Foley dip for a moment under each hit, and leave the lows to the impact. 0 is off.";
            case pSub:      return "A low thump under each hit, made by Colosseum (it is not one of your sounds). The action, Weight and the character decide how much of it a hit gets; 0 is none.";
            case pRoom:     return "A short room around everything. Distance adds more of it.";
            case pWidth:    return "How far things move across the stereo image: whooshes pass, steps alternate, blasts scatter. 0 leaves your files as they are.";
            case pVary:     return "On: every play is a new take, with other files (none repeats until its container has been round) and new random pitch and level. Off: the same take every time, until Reroll.";
            case pHitMode:  return "Where the hit lands, counted from the trigger. Natural: after the action's own wind-up. Frame: exactly on a frame of your animation. Time: at an exact time. Everything else lines up with it.";
            case pHitFrame: return "The frame the first hit lands on (frame 0 is the moment you trigger it). If the wind-up is longer than that, it is squeezed to fit.";
            case pFps:      return "The frame rate of your animation.";
            case pHitTime:  return "The time from the trigger to the first hit. If the wind-up is longer than that, it is squeezed to fit.";
            case pMatch:    return "On: every file is brought to the same loudness when it is loaded into a container, so the action's balance works with anyone's sounds. Off: files play at their own level.";
            case pStand:    return "On: a container with no files plays a simple synthesised stand-in, drawn hatched, so you can hear the timing before you have the sounds. Off: it is skipped.";
            case pKeys:     return "On: MIDI notes 36 (C1) to 52 play the seventeen actions in order, whatever is chosen here. Off: every note plays the chosen action. Velocity is the level.";
            case pCut:      return "On: a new MIDI note fades out the action that is still playing. Off: they overlap, and tails ring on. The Play button always starts clean.";
            case pLevel:    return "The output level, before the ceiling.";
            case pCeil:     return "No peak goes over this. A look-ahead limiter holds it.";
            default: break;
        }
        if (p >= pOff && p < pOff + kLanes)       return "Moves this layer earlier or later. You can also drag it on the timeline.";
        if (p >= pPitch && p < pPitch + kLanes)   return "Moves this layer up or down, in semitones, on top of what the action does.";
        if (p >= pMute && p < pMute + kLanes)     return "Leaves this layer out.";
        if (p >= pLock && p < pLock + kLanes)     return "Keeps this layer's take: Reroll, new plays and exports leave its files and its random pitch and level as they are.";
        if (p >= pLev && p < pLev + kLanes)       return "How loud this layer is, on top of the action's own balance.";
        if (p >= pPitRnd && p < pPitRnd + kLanes) return "How far each play of this container may move in pitch, up or down.";
        if (p >= pVolRnd && p < pVolRnd + kLanes) return "How far each play of this container may move in level, up or down.";
        return "";
    }
}
