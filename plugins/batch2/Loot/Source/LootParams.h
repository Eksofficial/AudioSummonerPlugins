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

    enum Command { cmdPlay = 0, cmdArm, cmdForget, cmdArmChime, cmdArmSparkle, cmdArmShine, cmdDisarm, cmdPlayTake };   // cmdPlayTake: play the seed that is on its way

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
            { "Coin Purse",        { { pKind, 0 }, { pRarity, 3 }, { pSpeed, 45 }, { pSparkle, 54 }, { pShimmer, 35 }, { pChime, 53 }, { pWidth, 115 }, { pRarityBlend, 25 }, { pSeed, 63 }, { pSub, 31 } } },
            { "Rare Gem",          { { pKind, 1 }, { pRarity, 2 }, { pRoot, 2 }, { pSpeed, 80 }, { pSparkle, 48 }, { pShimmer, 55 }, { pChime, 48 }, { pWidth, 100 }, { pRarityBlend, 20 }, { pSeed, 48 }, { pSub, 24 } } },
            { "Legendary Drop",    { { pKind, 1 }, { pRarity, 4 }, { pSpeed, 95 }, { pSparkle, 55 }, { pShimmer, 75 }, { pSub, 49 }, { pChime, 54 }, { pWidth, 125 }, { pFlavour, 3 }, { pFlavourAmt, 30 }, { pSeed, 49 } } },
            { "Level Up",          { { pKind, 2 }, { pRarity, 3 }, { pSpeed, 85 }, { pChime, 59 }, { pShimmer, 60 }, { pSub, 39 }, { pWidth, 115 }, { pRarityBlend, 30 }, { pSeed, 55 }, { pSparkle, 39 } } },
            { "Menu Select",       { { pKind, 3 }, { pRarity, 0 }, { pSpeed, 40 }, { pSparkle, 0 }, { pShimmer, 10 }, { pSub, 0 }, { pChime, 60 }, { pWidth, 60 }, { pSeed, 84 } } },
            { "Menu Confirm",      { { pKind, 3 }, { pRarity, 1 }, { pSpeed, 55 }, { pSparkle, 16 }, { pShimmer, 15 }, { pSub, 0 }, { pChime, 32 }, { pWidth, 75 }, { pSeed, 73 } } },
            { "Power-Up",          { { pKind, 4 }, { pRarity, 3 }, { pSpeed, 38 }, { pChime, 54 }, { pRetro, 30 }, { pShimmer, 30 }, { pWidth, 115 }, { pRarityBlend, 25 }, { pSeed, 54 }, { pSparkle, 38 }, { pSub, 27 } } },
            { "Healing Potion",    { { pKind, 5 }, { pRarity, 2 }, { pSpeed, 120 }, { pChime, 57 }, { pSparkle, 36 }, { pShimmer, 70 }, { pSub, 0 }, { pWidth, 100 }, { pRarityBlend, 20 }, { pSeed, 57 } } },
            { "Chest Unlock",      { { pKind, 6 }, { pRarity, 3 }, { pSpeed, 90 }, { pSparkle, 93 }, { pShimmer, 60 }, { pSub, 79 }, { pChime, 77 }, { pWidth, 115 }, { pFlavour, 4 }, { pFlavourAmt, 25 }, { pRarityBlend, 30 }, { pSeed, 100 } } },
            { "Can't Do That",     { { pKind, 7 }, { pRarity, 1 }, { pSpeed, 90 }, { pSparkle, 0 }, { pShimmer, 5 }, { pSub, 0 }, { pRetro, 25 }, { pChime, 23 }, { pWidth, 75 }, { pSeed, 100 } } },
            { "8-Bit Coin",        { { pKind, 0 }, { pRarity, 1 }, { pSpeed, 55 }, { pRetro, 85 }, { pSparkle, 0 }, { pShimmer, 0 }, { pSub, 0 }, { pSeed, 44 }, { pChime, 75 }, { pWidth, 80 } } },
            { "8-Bit Level Up",    { { pKind, 2 }, { pRarity, 3 }, { pSpeed, 60 }, { pRetro, 80 }, { pSparkle, 0 }, { pShimmer, 10 }, { pSub, 21 }, { pSeed, 37 }, { pChime, 74 }, { pWidth, 115 } } },
            { "Tiny Blip",         { { pKind, 0 }, { pRarity, 0 }, { pRoot, 5 }, { pSpeed, 28 }, { pSparkle, 0 }, { pShimmer, 0 }, { pSub, 0 }, { pChime, 48 }, { pWidth, 60 }, { pSeed, 97 } } },
            { "Gold Hoard",        { { pKind, 0 }, { pRarity, 4 }, { pSpeed, 32 }, { pSparkle, 83 }, { pShimmer, 55 }, { pSub, 39 }, { pWidth, 140 }, { pChime, 62 }, { pFlavour, 4 }, { pFlavourAmt, 30 }, { pSeed, 68 } } },
            { "Cursed Coin",       { { pKind, 0 }, { pRarity, 2 }, { pRoot, -7 }, { pSpeed, 130 }, { pSparkle, 14 }, { pShimmer, 25 }, { pSub, 86 }, { pChime, 29 }, { pRetro, 15 }, { pWidth, 100 }, { pFlavour, 1 }, { pFlavourAmt, 50 }, { pSeed, 100 } } },
            { "Crystal Shard",     { { pKind, 1 }, { pRarity, 1 }, { pRoot, 7 }, { pSpeed, 50 }, { pChime, 55 }, { pSparkle, 38 }, { pShimmer, 40 }, { pSub, 0 }, { pWidth, 80 }, { pSeed, 48 } } },
            { "Dragon Gem",        { { pKind, 1 }, { pRarity, 4 }, { pRoot, -5 }, { pSpeed, 110 }, { pSparkle, 54 }, { pShimmer, 85 }, { pSub, 83 }, { pWidth, 130 }, { pChime, 76 }, { pFlavour, 4 }, { pFlavourAmt, 40 }, { pSeed, 68 } } },
            { "Skill Unlocked",    { { pKind, 2 }, { pRarity, 2 }, { pSpeed, 65 }, { pChime, 55 }, { pSparkle, 41 }, { pShimmer, 45 }, { pSub, 14 }, { pWidth, 100 }, { pRarityBlend, 25 }, { pSeed, 48 } } },
            { "Mythic Drop",       { { pKind, 1 }, { pRarity, 5 }, { pSpeed, 110 }, { pSparkle, 61 }, { pShimmer, 85 }, { pSub, 61 }, { pChime, 59 }, { pWidth, 135 }, { pFlavour, 3 }, { pFlavourAmt, 50 }, { pSeed, 50 } } },
            { "Almost Legendary",  { { pKind, 1 }, { pRarity, 3 }, { pRarityBlend, 80 }, { pSpeed, 95 }, { pSparkle, 50 }, { pShimmer, 70 }, { pSub, 40 }, { pChime, 49 }, { pWidth, 115 }, { pSeed, 46 } } },
            { "Cursed Relic",      { { pKind, 1 }, { pRarity, 4 }, { pFlavour, 1 }, { pFlavourAmt, 80 }, { pRoot, -3 }, { pSpeed, 120 }, { pChime, 100 }, { pWidth, 125 }, { pSeed, 90 }, { pSparkle, 64 }, { pSub, 45 } } },
            { "Corrupted Chest",   { { pKind, 6 }, { pRarity, 3 }, { pFlavour, 2 }, { pFlavourAmt, 70 }, { pChime, 56 }, { pWidth, 115 }, { pSeed, 72 }, { pSparkle, 52 }, { pSub, 36 } } },
            { "Divine Blessing",   { { pKind, 5 }, { pRarity, 5 }, { pFlavour, 3 }, { pFlavourAmt, 80 }, { pShimmer, 80 }, { pChime, 79 }, { pWidth, 135 }, { pSeed, 68 }, { pSparkle, 48 }, { pSub, 34 } } },
            { "Ancient Coin",      { { pKind, 0 }, { pRarity, 3 }, { pFlavour, 4 }, { pFlavourAmt, 75 }, { pSpeed, 90 }, { pChime, 68 }, { pWidth, 115 }, { pSeed, 81 }, { pSparkle, 58 }, { pSub, 40 } } },
            { "Boss Defeated",     { { pKind, 2 }, { pRarity, 4 }, { pRoot, -3 }, { pSpeed, 120 }, { pChime, 60 }, { pSparkle, 60 }, { pShimmer, 80 }, { pSub, 77 }, { pWidth, 125 }, { pFlavour, 3 }, { pFlavourAmt, 35 }, { pSeed, 60 } } },
            { "Menu Back",         { { pKind, 3 }, { pRarity, 0 }, { pRoot, -4 }, { pSpeed, 45 }, { pSparkle, 0 }, { pShimmer, 5 }, { pSub, 0 }, { pChime, 54 }, { pWidth, 60 }, { pSeed, 95 } } },
            { "Toggle Click",      { { pKind, 3 }, { pRarity, 0 }, { pRoot, 3 }, { pSpeed, 22 }, { pSparkle, 0 }, { pShimmer, 0 }, { pSub, 0 }, { pChime, 36 }, { pRetro, 40 }, { pWidth, 60 }, { pSeed, 100 } } },
            { "Speed Boost",       { { pKind, 4 }, { pRarity, 2 }, { pRoot, 4 }, { pSpeed, 24 }, { pChime, 46 }, { pSparkle, 30 }, { pShimmer, 25 }, { pRetro, 15 }, { pWidth, 100 }, { pRarityBlend, 20 }, { pSeed, 59 }, { pSub, 30 } } },
            { "Shield Up",         { { pKind, 4 }, { pRarity, 3 }, { pRoot, -2 }, { pSpeed, 70 }, { pChime, 67 }, { pSparkle, 20 }, { pShimmer, 70 }, { pSub, 56 }, { pWidth, 115 }, { pFlavour, 3 }, { pFlavourAmt, 30 }, { pRarityBlend, 25 }, { pSeed, 72 } } },
            { "Mana Potion",       { { pKind, 5 }, { pRarity, 1 }, { pRoot, 5 }, { pSpeed, 140 }, { pChime, 44 }, { pSparkle, 40 }, { pShimmer, 80 }, { pWidth, 130 }, { pSeed, 51 }, { pSub, 26 } } },
            { "Full Heal",         { { pKind, 5 }, { pRarity, 4 }, { pSpeed, 100 }, { pChime, 65 }, { pSparkle, 57 }, { pShimmer, 90 }, { pSub, 28 }, { pWidth, 125 }, { pFlavour, 3 }, { pFlavourAmt, 40 }, { pSeed, 57 } } },
            { "Lockpick Success",  { { pKind, 6 }, { pRarity, 1 }, { pRoot, 2 }, { pSpeed, 60 }, { pSparkle, 39 }, { pShimmer, 20 }, { pSub, 22 }, { pChime, 51 }, { pWidth, 80 }, { pSeed, 78 } } },
            { "Vault Door",        { { pKind, 6 }, { pRarity, 4 }, { pRoot, -7 }, { pSpeed, 140 }, { pSparkle, 47 }, { pShimmer, 55 }, { pSub, 100 }, { pChime, 61 }, { pWidth, 125 }, { pFlavour, 4 }, { pFlavourAmt, 50 }, { pSeed, 74 } } },
            { "Access Denied",     { { pKind, 7 }, { pRarity, 2 }, { pRoot, -5 }, { pSpeed, 70 }, { pSparkle, 0 }, { pShimmer, 10 }, { pSub, 51 }, { pRetro, 55 }, { pChime, 26 }, { pWidth, 75 }, { pFlavour, 2 }, { pFlavourAmt, 35 }, { pSeed, 90 } } },
            { "Wrong Answer",      { { pKind, 7 }, { pRarity, 0 }, { pRoot, 2 }, { pSpeed, 110 }, { pSparkle, 0 }, { pShimmer, 0 }, { pSub, 19 }, { pChime, 37 }, { pWidth, 60 }, { pSeed, 87 } } },
            { "8-Bit Chest",       { { pKind, 6 }, { pRarity, 2 }, { pSpeed, 50 }, { pRetro, 90 }, { pSparkle, 0 }, { pShimmer, 0 }, { pSub, 16 }, { pSeed, 48 }, { pChime, 81 }, { pWidth, 100 } } },
            { "8-Bit Error",       { { pKind, 7 }, { pRarity, 1 }, { pSpeed, 80 }, { pRetro, 100 }, { pSparkle, 0 }, { pShimmer, 0 }, { pSub, 0 }, { pSeed, 84 }, { pChime, 67 }, { pWidth, 75 } } },
        };
        return p;
    }

    // One line of help per parameter (hover tooltips).
    inline const char* help (int p)
    {
        switch (p)
        {
            case pKind: return "The note pattern and chime: coin, gem, level up, menu, power-up, heal, unlock or error.";
            case pRarity: return "Common is a blip; Legendary climbs further, lands on a chord and adds a thump; Mythic lands twice, then its last notes answer an octave up.";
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
