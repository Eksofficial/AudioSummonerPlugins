#pragma once

// Mimic parameter table and presets. The item you're wearing is stored as
// parameters (rarity, where it came from, its name seed and four affixes), so
// a project always sounds the same and the item can be automated. Items
// stacked from the stash add their affixes on top: their combined amount per
// affix is stored too (Stack: Echo ... Stack: Ring), set by the stash.

#include "SkParams.h"
#include "SkAffix.h"

namespace mmc
{
    enum ParamIndex
    {
        pChest, pRarity, pItemChest, pSeed,
        pT1, pA1, pT2, pA2, pT3, pA3, pT4, pA4,
        pMix, pFanfare, pOutput, pCeiling,
        pWornOn,
        pStack1, pStackLast = pStack1 + 14,   // one per affix type (Echo .. Ring)
        kNumParams
    };

    enum Event { evShake = 1, evReveal, evBite, evHit };

    inline const char* const kChestNames[] = { "Wooden", "Iron", "Gilded", "Cursed" };
    inline const char* const kRarityNames[] = { "Common", "Uncommon", "Rare", "Epic", "Legendary", "Mythic" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("chest",     "Chest",       kChestNames, 0),
        sk::choice ("rarity",    "Rarity",      kRarityNames, 0),
        sk::choice ("itemChest", "Item From",   kChestNames, 0),
        sk::cont   ("seed",      "Item Seed",   0.0f, 999.0f, 1.0f, 0.0f, 0, ""),
        sk::choice ("type1",     "Affix 1",     sk::affix::kTypeNames, 1),
        sk::cont   ("amount1",   "Affix 1 Amount", 0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::choice ("type2",     "Affix 2",     sk::affix::kTypeNames, 0),
        sk::cont   ("amount2",   "Affix 2 Amount", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("type3",     "Affix 3",     sk::affix::kTypeNames, 0),
        sk::cont   ("amount3",   "Affix 3 Amount", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("type4",     "Affix 4",     sk::affix::kTypeNames, 0),
        sk::cont   ("amount4",   "Affix 4 Amount", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("mix",       "Effect",      0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("fanfare",   "Fanfare",     0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("output",    "Output",      -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",   "Ceiling",     -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::toggle ("wornOn",    "Worn Item On", true),
        sk::cont   ("stEcho",    "Stack: Echo",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("stReverb",  "Stack: Reverb",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("stPitchUp", "Stack: Pitch Up",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("stPitchDn", "Stack: Pitch Down", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("stCrush",   "Stack: Crush",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("stDrive",   "Stack: Drive",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("stMuffle",  "Stack: Muffle",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("stShimmer", "Stack: Shimmer",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("stChorus",  "Stack: Chorus",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("stTremolo", "Stack: Tremolo",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("stStutter", "Stack: Stutter",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("stReverse", "Stack: Reverse",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("stDrown",   "Stack: Drown",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("stWide",    "Stack: Wide",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("stRing",    "Stack: Ring",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
    };
    static_assert (pStackLast == kNumParams - 1 && pStackLast - pStack1 + 1 == sk::affix::kNumTypes - 1, "one stack amount per affix type");

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p = {};
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pChest: return "Which chest OPEN opens. Wooden: warm echoes and filters. Iron: crushed and metallic. Gilded: shimmer and space (better odds). Cursed: dark and strange - big rewards, but beware.";
            case pRarity: return "The rarity of the item you're wearing (set when you open a chest or equip from your stash).";
            case pMix: return "How much of the item's effect you hear.";
            case pFanfare: return "Level of the chest-opening fanfare.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            case pWornOn: return "Whether the item you're wearing is heard (off while you solo a stash item).";
            default:
                if (p >= pStack1 && p <= pStackLast)
                    return "The items stacked from your stash: how much of this affix they add on top of what you wear.";
                return (p >= pT1 && p <= pA4) ? "One of the item's affixes: what it does to your sound, and how strongly." : "";
        }
    }
}
