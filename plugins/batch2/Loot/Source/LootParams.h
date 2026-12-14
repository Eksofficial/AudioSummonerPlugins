#pragma once

// Loot parameter table and presets.

#include "SkParams.h"

namespace lot
{
    enum ParamIndex
    {
        pKind, pRarity, pRoot, pSpeed,
        pSeed, pChime, pSparkle, pShimmer, pSub, pRetro,
        pTrigger, pWidth, pDry, pOutput, pCeiling,
        pRarityBlend, pFlavour, pFlavourAmt,   // 2.2.0 (last in the table): between two rarities, Mythic, and what the loot is touched by
        kNumParams
    };

    enum Command { cmdPlay = 0, cmdArm, cmdForget, cmdArmChime, cmdArmSparkle, cmdArmShine };

    inline const char* const kKinds[]    = { "Coin", "Gem", "Level Up", "Menu", "Power-Up", "Heal", "Unlock", "Error" };
    inline const char* const kRarities[] = { "Common", "Uncommon", "Rare", "Epic", "Legendary", "Mythic" };
    inline const char* const kFlavours[] = { "Pure", "Cursed", "Corrupted", "Divine", "Ancient" };
    inline const char* const kTriggers[] = { "Play Button", "Input Hits" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("kind",    "Kind",        kKinds, 0),
        sk::choice ("rarity",  "Rarity",      kRarities, 2),
        sk::cont   ("root",    "Root",        -12.0f, 12.0f, 1.0f, 0.0f, 0, "st"),
        sk::cont   ("speed",   "Step",        20.0f, 220.0f, 1.0f, 70.0f, 0, "ms", 70.0f),
        sk::cont   ("seed",    "Your Sound",  0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("chime",   "Chime",       0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("sparkle", "Sparkle",     0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("shimmer", "Shine",       0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("sub",     "Thump",       0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("retro",   "8-Bit",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("trigger", "Trigger",     kTriggers, 0),
        sk::cont   ("width",   "Width",       0.0f, 150.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("dry",     "Dry Input",   0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",  "Loot Level",  -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling", "Ceiling",     -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("rarityBlend", "Rarity Blend", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("flavour", "Flavour",     kFlavours, 0),
        sk::cont   ("flavourAmt", "Flavour Amount", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Coin Pickup",       { { pKind, 0 }, { pRarity, 1 }, { pSpeed, 60 }, { pSparkle, 30 }, { pShimmer, 20 }, { pSub, 0 }, { pChime, 51 }, { pWidth, 80 } } },
            { "Coin Purse",        { { pKind, 0 }, { pRarity, 3 }, { pSpeed, 45 }, { pSparkle, 60 }, { pShimmer, 35 }, { pChime, 59 }, { pWidth, 115 }, { pRarityBlend, 25 } } },
            { "Rare Gem",          { { pKind, 1 }, { pRarity, 2 }, { pRoot, 2 }, { pSpeed, 80 }, { pSparkle, 70 }, { pShimmer, 55 }, { pChime, 70 }, { pWidth, 100 }, { pRarityBlend, 20 } } },
            { "Legendary Drop",    { { pKind, 1 }, { pRarity, 4 }, { pSpeed, 95 }, { pSparkle, 80 }, { pShimmer, 75 }, { pSub, 70 }, { pChime, 78 }, { pWidth, 125 }, { pFlavour, 3 }, { pFlavourAmt, 30 } } },
            { "Level Up",          { { pKind, 2 }, { pRarity, 3 }, { pSpeed, 85 }, { pChime, 75 }, { pShimmer, 60 }, { pSub, 50 }, { pWidth, 115 }, { pRarityBlend, 30 } } },
            { "Menu Select",       { { pKind, 3 }, { pRarity, 0 }, { pSpeed, 40 }, { pSparkle, 0 }, { pShimmer, 10 }, { pSub, 0 }, { pChime, 50 }, { pWidth, 60 } } },
            { "Menu Confirm",      { { pKind, 3 }, { pRarity, 1 }, { pSpeed, 55 }, { pSparkle, 15 }, { pShimmer, 15 }, { pSub, 0 }, { pChime, 31 }, { pWidth, 75 } } },
            { "Power-Up",          { { pKind, 4 }, { pRarity, 3 }, { pSpeed, 38 }, { pChime, 70 }, { pRetro, 30 }, { pShimmer, 30 }, { pWidth, 115 }, { pRarityBlend, 25 } } },
            { "Healing Potion",    { { pKind, 5 }, { pRarity, 2 }, { pSpeed, 120 }, { pChime, 70 }, { pSparkle, 45 }, { pShimmer, 70 }, { pSub, 0 }, { pWidth, 100 }, { pRarityBlend, 20 } } },
            { "Chest Unlock",      { { pKind, 6 }, { pRarity, 3 }, { pSpeed, 90 }, { pSparkle, 65 }, { pShimmer, 60 }, { pSub, 55 }, { pChime, 54 }, { pWidth, 115 }, { pFlavour, 4 }, { pFlavourAmt, 25 }, { pRarityBlend, 30 } } },
            { "Can't Do That",     { { pKind, 7 }, { pRarity, 1 }, { pSpeed, 90 }, { pSparkle, 0 }, { pShimmer, 5 }, { pSub, 0 }, { pRetro, 25 }, { pChime, 16 }, { pWidth, 75 } } },
            { "8-Bit Coin",        { { pKind, 0 }, { pRarity, 1 }, { pSpeed, 55 }, { pRetro, 85 }, { pSparkle, 0 }, { pShimmer, 0 }, { pSub, 0 }, { pSeed, 30 }, { pChime, 51 }, { pWidth, 80 } } },
            { "8-Bit Level Up",    { { pKind, 2 }, { pRarity, 3 }, { pSpeed, 60 }, { pRetro, 80 }, { pSparkle, 0 }, { pShimmer, 10 }, { pSub, 20 }, { pSeed, 35 }, { pChime, 69 }, { pWidth, 115 } } },
            { "Tiny Blip",         { { pKind, 0 }, { pRarity, 0 }, { pRoot, 5 }, { pSpeed, 28 }, { pSparkle, 0 }, { pShimmer, 0 }, { pSub, 0 }, { pChime, 35 }, { pWidth, 60 } } },
            { "Gold Hoard",        { { pKind, 0 }, { pRarity, 4 }, { pSpeed, 32 }, { pSparkle, 85 }, { pShimmer, 55 }, { pSub, 40 }, { pWidth, 140 }, { pChime, 63 }, { pFlavour, 4 }, { pFlavourAmt, 30 } } },
            { "Cursed Coin",       { { pKind, 0 }, { pRarity, 2 }, { pRoot, -7 }, { pSpeed, 130 }, { pSparkle, 10 }, { pShimmer, 25 }, { pSub, 60 }, { pChime, 20 }, { pRetro, 15 }, { pWidth, 100 }, { pFlavour, 1 }, { pFlavourAmt, 50 } } },
            { "Crystal Shard",     { { pKind, 1 }, { pRarity, 1 }, { pRoot, 7 }, { pSpeed, 50 }, { pChime, 80 }, { pSparkle, 55 }, { pShimmer, 40 }, { pSub, 0 }, { pWidth, 80 } } },
            { "Dragon Gem",        { { pKind, 1 }, { pRarity, 4 }, { pRoot, -5 }, { pSpeed, 110 }, { pSparkle, 55 }, { pShimmer, 85 }, { pSub, 85 }, { pWidth, 130 }, { pChime, 78 }, { pFlavour, 4 }, { pFlavourAmt, 40 } } },
            { "Skill Unlocked",    { { pKind, 2 }, { pRarity, 2 }, { pSpeed, 65 }, { pChime, 80 }, { pSparkle, 60 }, { pShimmer, 45 }, { pSub, 20 }, { pWidth, 100 }, { pRarityBlend, 25 } } },
            { "Mythic Drop",       { { pKind, 1 }, { pRarity, 5 }, { pSpeed, 110 }, { pSparkle, 85 }, { pShimmer, 85 }, { pSub, 85 }, { pChime, 82 }, { pWidth, 135 }, { pFlavour, 3 }, { pFlavourAmt, 50 } } },
            { "Almost Legendary",  { { pKind, 1 }, { pRarity, 3 }, { pRarityBlend, 80 }, { pSpeed, 95 }, { pSparkle, 75 }, { pShimmer, 70 }, { pSub, 60 }, { pChime, 74 }, { pWidth, 115 } } },
            { "Cursed Relic",      { { pKind, 1 }, { pRarity, 4 }, { pFlavour, 1 }, { pFlavourAmt, 80 }, { pRoot, -3 }, { pSpeed, 120 }, { pChime, 78 }, { pWidth, 125 } } },
            { "Corrupted Chest",   { { pKind, 6 }, { pRarity, 3 }, { pFlavour, 2 }, { pFlavourAmt, 70 }, { pChime, 54 }, { pWidth, 115 } } },
            { "Divine Blessing",   { { pKind, 5 }, { pRarity, 5 }, { pFlavour, 3 }, { pFlavourAmt, 80 }, { pShimmer, 80 }, { pChime, 82 }, { pWidth, 135 } } },
            { "Ancient Coin",      { { pKind, 0 }, { pRarity, 3 }, { pFlavour, 4 }, { pFlavourAmt, 75 }, { pSpeed, 90 }, { pChime, 59 }, { pWidth, 115 } } },
            { "Boss Defeated",     { { pKind, 2 }, { pRarity, 4 }, { pRoot, -3 }, { pSpeed, 120 }, { pChime, 70 }, { pSparkle, 70 }, { pShimmer, 80 }, { pSub, 90 }, { pWidth, 125 }, { pFlavour, 3 }, { pFlavourAmt, 35 } } },
            { "Menu Back",         { { pKind, 3 }, { pRarity, 0 }, { pRoot, -4 }, { pSpeed, 45 }, { pSparkle, 0 }, { pShimmer, 5 }, { pSub, 0 }, { pChime, 40 }, { pWidth, 60 } } },
            { "Toggle Click",      { { pKind, 3 }, { pRarity, 0 }, { pRoot, 3 }, { pSpeed, 22 }, { pSparkle, 0 }, { pShimmer, 0 }, { pSub, 0 }, { pChime, 25 }, { pRetro, 40 }, { pWidth, 60 } } },
            { "Speed Boost",       { { pKind, 4 }, { pRarity, 2 }, { pRoot, 4 }, { pSpeed, 24 }, { pChime, 55 }, { pSparkle, 35 }, { pShimmer, 25 }, { pRetro, 15 }, { pWidth, 100 }, { pRarityBlend, 20 } } },
            { "Shield Up",         { { pKind, 4 }, { pRarity, 3 }, { pRoot, -2 }, { pSpeed, 70 }, { pChime, 65 }, { pSparkle, 20 }, { pShimmer, 70 }, { pSub, 55 }, { pWidth, 115 }, { pFlavour, 3 }, { pFlavourAmt, 30 }, { pRarityBlend, 25 } } },
            { "Mana Potion",       { { pKind, 5 }, { pRarity, 1 }, { pRoot, 5 }, { pSpeed, 140 }, { pChime, 60 }, { pSparkle, 55 }, { pShimmer, 80 }, { pWidth, 130 } } },
            { "Full Heal",         { { pKind, 5 }, { pRarity, 4 }, { pSpeed, 100 }, { pChime, 80 }, { pSparkle, 70 }, { pShimmer, 90 }, { pSub, 35 }, { pWidth, 125 }, { pFlavour, 3 }, { pFlavourAmt, 40 } } },
            { "Lockpick Success",  { { pKind, 6 }, { pRarity, 1 }, { pRoot, 2 }, { pSpeed, 60 }, { pSparkle, 35 }, { pShimmer, 20 }, { pSub, 20 }, { pChime, 46 }, { pWidth, 80 } } },
            { "Vault Door",        { { pKind, 6 }, { pRarity, 4 }, { pRoot, -7 }, { pSpeed, 140 }, { pSparkle, 45 }, { pShimmer, 55 }, { pSub, 95 }, { pChime, 58 }, { pWidth, 125 }, { pFlavour, 4 }, { pFlavourAmt, 50 } } },
            { "Access Denied",     { { pKind, 7 }, { pRarity, 2 }, { pRoot, -5 }, { pSpeed, 70 }, { pSparkle, 0 }, { pShimmer, 10 }, { pSub, 40 }, { pRetro, 55 }, { pChime, 20 }, { pWidth, 75 }, { pFlavour, 2 }, { pFlavourAmt, 35 } } },
            { "Wrong Answer",      { { pKind, 7 }, { pRarity, 0 }, { pRoot, 2 }, { pSpeed, 110 }, { pSparkle, 0 }, { pShimmer, 0 }, { pSub, 15 }, { pChime, 30 }, { pWidth, 60 } } },
            { "8-Bit Chest",       { { pKind, 6 }, { pRarity, 2 }, { pSpeed, 50 }, { pRetro, 90 }, { pSparkle, 0 }, { pShimmer, 0 }, { pSub, 10 }, { pSeed, 30 }, { pChime, 50 }, { pWidth, 100 } } },
            { "8-Bit Error",       { { pKind, 7 }, { pRarity, 1 }, { pSpeed, 80 }, { pRetro, 100 }, { pSparkle, 0 }, { pShimmer, 0 }, { pSub, 0 }, { pSeed, 20 }, { pChime, 16 }, { pWidth, 75 } } },
        };
        return p;
    }

    // One line of help per parameter (hover tooltips).
    inline const char* help (int p)
    {
        switch (p)
        {
            case pKind: return "The note pattern and chime: coin, gem, level up, menu, power-up, heal, unlock or error.";
            case pRarity: return "Common is a blip; Legendary climbs further, lands on a chord and adds a thump; Mythic is Legendary taken further (a longer ring, more glitter, a heavier thump).";
            case pRarityBlend: return "Between two rarities: +100 % is the next one up, -100 % the one below, so 73 % past Epic is nearly Legendary. The notes change halfway; the size, the ring, the glitter and the thump change smoothly.";
            case pFlavour: return "What has touched the loot: Cursed (darker, a slow tremble, a wobbling pitch), Corrupted (crushed, with a stutter of its own sound), Divine (airy, a slow chorus) or Ancient (dull, worn, with dust). Pure leaves it as made.";
            case pFlavourAmt: return "How strongly the Flavour is applied.";
            case pRoot: return "Transposes the whole thing.";
            case pSpeed: return "Time between notes.";
            case pSeed: return "Level of your sound on each note.";
            case pChime: return "Level of the synthesised chime.";
            case pSparkle: return "High glittering pings.";
            case pShimmer: return "A shimmering tail.";
            case pSub: return "A low thump under bigger loot.";
            case pRetro: return "Bit and sample-rate crush for an 8-bit sound.";
            case pTrigger: return "Play with the button only, or on every hit of the input.";
            case pWidth: return "How wide the notes spread.";
            case pDry: return "Level of the track's own sound.";
            case pOutput: return "Level of the loot.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
