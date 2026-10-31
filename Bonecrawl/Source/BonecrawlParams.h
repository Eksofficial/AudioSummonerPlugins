#pragma once

// Bonecrawl parameter table and presets. Your five pieces of gear are stored
// as parameters (each one affix, its amount and its rarity), so a project
// always sounds the same; the run itself (level, gold, depth) is saved with
// the project too.

#include "SkParams.h"
#include "SkAffix.h"

namespace bcr
{
    enum ParamIndex
    {
        pWeaponT, pWeaponA, pWeaponR,
        pRingT, pRingA, pRingR,
        pAmuletT, pAmuletA, pAmuletR,
        pBootsT, pBootsA, pBootsR,
        pHelmT, pHelmA, pHelmR,
        pMix, pRest, pBattle, pMuteSfx, pOutput, pCeiling,
        kNumParams
    };
    constexpr int kSlots = 5;
    inline int slotType (int s) { return pWeaponT + s * 3; }
    inline int slotAmount (int s) { return pWeaponA + s * 3; }
    inline int slotRarity (int s) { return pWeaponR + s * 3; }

    enum Event { evSwing = 1, evHit, evDie, evLoot, evCoin, evLevel, evHurt, evRoar, evStairs, evPotion, evWhirl };

    inline const char* const kSlotNames[] = { "Weapon", "Ring", "Amulet", "Boots", "Helm" };
    inline const char* const kRarityNames[] = { "Common", "Uncommon", "Rare", "Epic", "Legendary", "Mythic" };

    // each slot's family of effects
    inline const int kFamily[kSlots][4] = {
        { sk::affix::drive, sk::affix::crush, sk::affix::ring, sk::affix::stutter },
        { sk::affix::echo, sk::affix::reverse, sk::affix::tremolo, sk::affix::chorus },
        { sk::affix::reverb, sk::affix::shimmer, sk::affix::drown, sk::affix::reverb },
        { sk::affix::wide, sk::affix::pitchUp, sk::affix::chorus, sk::affix::tremolo },
        { sk::affix::muffle, sk::affix::pitchDown, sk::affix::crush, sk::affix::muffle } };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("weaponType", "Weapon",        sk::affix::kTypeNames, sk::affix::drive),
        sk::cont   ("weaponAmt",  "Weapon Amount", 0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::choice ("weaponRar",  "Weapon Rarity", kRarityNames, 0),
        sk::choice ("ringType",   "Ring",          sk::affix::kTypeNames, 0),
        sk::cont   ("ringAmt",    "Ring Amount",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("ringRar",    "Ring Rarity",   kRarityNames, 0),
        sk::choice ("amuletType", "Amulet",        sk::affix::kTypeNames, 0),
        sk::cont   ("amuletAmt",  "Amulet Amount", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("amuletRar",  "Amulet Rarity", kRarityNames, 0),
        sk::choice ("bootsType",  "Boots",         sk::affix::kTypeNames, 0),
        sk::cont   ("bootsAmt",   "Boots Amount",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("bootsRar",   "Boots Rarity",  kRarityNames, 0),
        sk::choice ("helmType",   "Helm",          sk::affix::kTypeNames, 0),
        sk::cont   ("helmAmt",    "Helm Amount",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("helmRar",    "Helm Rarity",   kRarityNames, 0),
        sk::cont   ("mix",        "Effect",        0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::toggle ("rest",       "Rest at Camp",  false),
        sk::cont   ("battle",     "Battle Sounds", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("muteSfx",    "Mute Combat SFX", false),
        sk::cont   ("output",     "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",    "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        using namespace sk::affix;
        static const std::vector<sk::Preset> p =
        {
            { "Fresh Recruit", {} },
            { "Veteran's Kit",  { { pWeaponT, drive }, { pWeaponA, 40 }, { pWeaponR, 2 }, { pRingT, echo }, { pRingA, 35 }, { pRingR, 1 },
                                  { pAmuletT, reverb }, { pAmuletA, 40 }, { pAmuletR, 2 } } },
            { "Lich Slayer",    { { pWeaponT, ring }, { pWeaponA, 55 }, { pWeaponR, 3 }, { pRingT, reverse }, { pRingA, 50 }, { pRingR, 3 },
                                  { pAmuletT, shimmer }, { pAmuletA, 65 }, { pAmuletR, 4 }, { pBootsT, wide }, { pBootsA, 60 }, { pBootsR, 3 },
                                  { pHelmT, pitchDown }, { pHelmA, 40 }, { pHelmR, 2 } } },
            { "Drowned Depths", { { pWeaponT, crush }, { pWeaponA, 35 }, { pWeaponR, 2 }, { pAmuletT, drown }, { pAmuletA, 80 }, { pAmuletR, 4 },
                                  { pHelmT, muffle }, { pHelmA, 50 }, { pHelmR, 3 } } },
            { "Silent Dungeon Crawl", { { pWeaponT, drive }, { pWeaponA, 50 }, { pRingT, chorus }, { pRingA, 45 }, { pBootsT, wide }, { pBootsA, 80 },
                                        { pMuteSfx, 1.0f }, { pBattle, 0.0f }, { pMix, 90.0f } } },
            { "Berzerker's Frenzy",   { { pWeaponT, stutter }, { pWeaponA, 75 }, { pWeaponR, 4 }, { pBootsT, pitchUp }, { pBootsA, 40 }, { pBootsR, 3 },
                                        { pHelmT, pitchDown }, { pHelmA, 60 }, { pHelmR, 3 }, { pMix, 95.0f } } },
            { "Astral Paladin",       { { pAmuletT, shimmer }, { pAmuletA, 90 }, { pAmuletR, 5 }, { pRingT, tremolo }, { pRingA, 50 }, { pRingR, 3 },
                                        { pBootsT, wide }, { pBootsA, 75 }, { pHelmT, muffle }, { pHelmA, 20 }, { pMix, 85.0f } } },
            { "Shadow Assassin",      { { pRingT, reverse }, { pRingA, 65 }, { pRingR, 3 }, { pWeaponT, crush }, { pWeaponA, 45 }, { pWeaponR, 2 },
                                        { pAmuletT, drown }, { pAmuletA, 60 }, { pHelmT, pitchDown }, { pHelmA, 30 }, { pMix, 100.0f } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        if (p < pMix)
        {
            switch ((p - pWeaponT) % 3)
            {
                case 0: return "This gear's effect (each slot has its own family of effects).";
                case 1: return "How strong this gear's effect is.";
                default: return "This gear's rarity (rarer gear also makes you stronger in the dungeon).";
            }
        }
        switch (p)
        {
            case pMix: return "How much of your gear's effect you hear.";
            case pRest: return "On while you rest at camp (set by the game; camp is only possible when no monster is in the room).";
            case pBattle: return "Level of the fight sounds (swings, hits, loot) while you play. 0: silent dungeon.";
            case pMuteSfx: return "Mutes all combat sound effects so you only hear the item effect chain on your track.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
