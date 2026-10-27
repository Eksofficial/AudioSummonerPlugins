#pragma once

// Items for the affix loot (Mimic, Bonecrawl): rolling, names, colours and
// saving. Message-thread code (uses JUCE); the sound is in SkAffix.h.

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include "SkAffix.h"
#include <algorithm>

namespace sk::affix
{
    inline juce::Colour rarityColour (int r)
    {
        const juce::uint32 c[6] = { 0xffb8b0a0, 0xff5ad05a, 0xff4a8cff, 0xffb45aff, 0xffff9a2a, 0xffff3a5a };
        return juce::Colour (c[juce::jlimit (0, 5, r)]);
    }

    // A short readable line for an affix ("Echo 1/8, 42%").
    inline juce::String describe (int type, float amount)
    {
        if (type <= none || type >= kNumTypes) return {};
        juce::String s (kTypeNames[type]);
        if (type == pitchUp || type == pitchDown)
        {
            static const int st[4] = { 3, 5, 7, 12 };
            s << " " << (type == pitchUp ? "+" : "-") << st[juce::jlimit (0, 3, (int) (amount * 3.99f))];
        }
        else if (type == echo) s << (amount < 0.5f ? " 1/8" : " 3/16");
        return s + " " + juce::String (juce::roundToInt (amount * 100.0f)) + "%";
    }

    //==========================================================================
    // Rolling an item (message thread). Chests lean toward different families.
    struct Item
    {
        int rarity = 0, chest = 0, seed = 0;
        std::array<int, 4> type {};
        std::array<float, 4> amount {};
    };

    inline const char* const kChests[] = { "Wooden", "Iron", "Gilded", "Cursed" };
    inline const char* const kBases[4][5] = { { "Spoon", "Mug", "Lute", "Pipe", "Bucket" },
                                              { "Gauntlet", "Helm", "Chain", "Lantern", "Anvil" },
                                              { "Chalice", "Crown", "Ring", "Harp", "Mirror" },
                                              { "Skull", "Idol", "Candle", "Grimoire", "Doll" } };

    inline juce::String itemName (const Item& it)
    {
        int first = none, second = none;
        for (int i = 0; i < 4; ++i)
            if (it.type[(size_t) i] > none)
            {
                if (first == none) first = it.type[(size_t) i];
                else if (second == none && it.type[(size_t) i] != first) second = it.type[(size_t) i];
            }
        const int c = juce::jlimit (0, 3, it.chest);
        juce::String base = kBases[c][juce::jlimit (0, 4, it.seed % 5)];
        if (first == none) return "Empty " + base;
        if (it.rarity >= 5)
        {
            static const char* const kings[4] = { "the Wandering Bard", "the Iron Warden", "the Drowned King", "the Lich Queen" };
            return base + " of " + kings[c];
        }
        juce::String s;
        if (c == 3 && it.rarity >= 3) s << "Cursed ";
        s << kPrefix[first] << " " << base;
        if (second != none && it.rarity >= 2) s << " " << kSuffix[second];
        return s;
    }

    // base odds per rarity, then each chest's lean
    inline Item roll (juce::Random& r, int chest, bool guaranteeEpic)
    {
        Item it;
        it.chest = juce::jlimit (0, 3, chest);
        double odds[6] = { 50.0, 28.0, 14.0, 6.0, 1.8, 0.2 };
        if (it.chest == 1) { odds[0] = 44.0; odds[2] = 17.0; }
        if (it.chest == 2) { odds[0] = 30.0; odds[1] = 32.0; odds[2] = 22.0; odds[3] = 11.0; odds[4] = 4.0; odds[5] = 1.0; }
        if (it.chest == 3) { odds[0] = 35.0; odds[1] = 25.0; odds[2] = 18.0; odds[3] = 12.0; odds[4] = 7.0; odds[5] = 3.0; }
        double total = 0.0;
        for (double o : odds) total += o;
        double x = r.nextDouble() * total;
        it.rarity = 0;
        for (int i = 0; i < 6; ++i) { if (x < odds[i]) { it.rarity = i; break; } x -= odds[i]; }
        if (guaranteeEpic) it.rarity = std::max (it.rarity, 3);

        static const int families[4][7] = { { echo, muffle, tremolo, drive, chorus, reverb, wide },
                                            { crush, ring, stutter, drive, echo, muffle, tremolo },
                                            { shimmer, reverb, chorus, wide, pitchUp, echo, drown },
                                            { reverse, drown, pitchDown, crush, ring, reverb, stutter } };
        static const int counts[6] = { 1, 2, 2, 3, 3, 4 };
        static const float lo[6] = { 0.15f, 0.2f, 0.3f, 0.4f, 0.55f, 0.7f }, hi[6] = { 0.35f, 0.45f, 0.6f, 0.75f, 0.9f, 1.0f };
        int n = counts[it.rarity];
        if (it.rarity == 4 && r.nextBool()) n = 4;
        for (int i = 0; i < n; ++i)
        {
            int t;
            int tries = 0;
            do
            {
                t = (r.nextFloat() < 0.8f) ? families[it.chest][r.nextInt (7)] : 1 + r.nextInt (kNumTypes - 1);
                ++tries;
            } while (tries < 20 && std::find (it.type.begin(), it.type.begin() + i, t) != it.type.begin() + i);
            if ((t == pitchUp && std::find (it.type.begin(), it.type.begin() + i, (int) pitchDown) != it.type.begin() + i)
                || (t == pitchDown && std::find (it.type.begin(), it.type.begin() + i, (int) pitchUp) != it.type.begin() + i)) t = reverb;
            it.type[(size_t) i] = t;
            it.amount[(size_t) i] = lo[it.rarity] + (hi[it.rarity] - lo[it.rarity]) * r.nextFloat();
        }
        it.seed = r.nextInt (1000);
        return it;
    }

    inline juce::String encode (const Item& it)
    {
        juce::String s;
        s << it.rarity << "," << it.chest << "," << it.seed;
        for (int i = 0; i < 4; ++i) s << "," << it.type[(size_t) i] << "," << juce::String (it.amount[(size_t) i], 3);
        return s;
    }
    inline bool decode (const juce::String& s, Item& it)
    {
        juce::StringArray t;
        t.addTokens (s, ",", "");
        if (t.size() < 11) return false;
        it.rarity = juce::jlimit (0, 5, t[0].getIntValue());
        it.chest = juce::jlimit (0, 3, t[1].getIntValue());
        it.seed = t[2].getIntValue();
        for (int i = 0; i < 4; ++i)
        {
            it.type[(size_t) i] = juce::jlimit (0, kNumTypes - 1, t[3 + i * 2].getIntValue());
            it.amount[(size_t) i] = juce::jlimit (0.0f, 1.0f, t[4 + i * 2].getFloatValue());
        }
        return true;
    }
}
