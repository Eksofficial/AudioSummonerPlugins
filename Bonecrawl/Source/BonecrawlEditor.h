#pragma once

#include "BonecrawlProcessor.h"
#include "SkCantrip.h"
#include "SkAffixItems.h"

class BonecrawlEditor;

namespace bcr
{
    struct Gear { int slot = 0, type = 0, rarity = 0, seed = 0; float amount = 0.0f; };
    juce::String gearName (const Gear& g);
    juce::String gearLine (const Gear& g);
}

//==============================================================================
// The dungeon: click to move, click a monster to fight it, right-click for a
// whirlwind. Enemies come with your track's loudness; clear a floor and take
// the stairs down. Every fifth floor has a boss.
class Dungeon : public sk::cantrip::Scene
{
public:
    Dungeon (BonecrawlProcessor& p, BonecrawlEditor& e);

    // the run (saved with the project)
    int level = 1, xp = 0, gold = 0, floor = 1, potions = 2, kills = 0, best = 1;
    float hp = 60.0f;
    bool hasBag = false;
    bcr::Gear bag;

    int maxHp() const { return 52 + level * 8; }
    int xpNeed() const { return (int) (20.0 * std::pow ((double) level, 1.4)); }
    void drinkPotion();

    // Camp: only when no monster is alive in the room. Heal fast, buy potions,
    // gamble for gear, upgrade a piece at the anvil.
    bool camping = false;
    bool canCamp() const;
    void toggleCamp();
    int potionPrice() const { return 20 + 5 * floor; }
    int gamblePrice() const { return 50 + 15 * floor; }
    int upgradePrice (int rarity) const { return 60 * (rarity + 1) * juce::jmax (1, floor / 2); }
    void load (const juce::String& s);
    juce::String save() const;
    void say (float x, float y, const juce::String& s, uint32_t c) { texts.push_back ({ x, y, 1.0f, s, c }); }

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override;
    void sceneDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void sceneMove (juce::Point<float> p) override;

    struct Enemy
    {
        int kind = 0;   // 0 skeleton, 1 demon, 2 boss
        float x = 0, y = 0, hp = 1, maxHp = 1, dmg = 1, speed = 10, cd = 1, flash = 0, dead = -1;
        bool elite = false;
    };
    struct Drop { int kind = 0; float x = 0, y = 0, t = 0; int value = 0; bcr::Gear gear; };   // 0 coins, 1 potion, 2 gear
    struct Text { float x, y, t; juce::String s; uint32_t c; };

    void newFloor();
    void buildRoom();
    void spawn (bool fromOnset);
    void hitEnemy (Enemy& e, float dmg, bool crit);
    void killEnemy (Enemy& e);
    void splatterBlood (float x, float y, int count, float spread, uint32_t col = 0);
    void gainXp (int n);
    void heroDies();
    bcr::Gear rollGear (int minRarity);
    float damage() const;
    float armour() const;
    float speed() const;
    float mult() const { return (float) std::pow (1.18, floor - 1); }
    float pan (float x) const { return juce::jlimit (-1.0f, 1.0f, (x - 112.0f) / 112.0f); }
    int enemyAt (juce::Point<float> p) const;
    bool resting() const { return camping; }
    void campClick (juce::Point<float> p);
    void upgradeMenu();
    static juce::Rectangle<float> stall (int i) { return { 22.0f + (float) i * 64.0f, 58.0f, 52.0f, 44.0f }; }   // 0 potions, 1 chest, 2 anvil (camp)

    BonecrawlProcessor& typed;
    BonecrawlEditor& owner;
    bcr::Dsp::View view {};
    std::vector<uint32_t> room;
    std::vector<float> sconceLight;
    std::vector<Enemy> enemies;
    std::vector<Drop> drops;
    std::vector<Text> texts;
    float hx = 112, hy = 90, tx = 112, ty = 90, atkCd = 0, whirlCd = 0, swingT = 0, whirlT = 0, hurtT = 0, diedT = 0, spawnT = 1.0f, stairsT = 0;
    int target = -1, lastOnsets = -1, floorKills = 0;
    bool facingLeft = false, bossDone = false, bossSpawned = false, stairsOpen = false;
    sk::cantrip::Sprite knight, knightSwing, skel, demon, bones, coin, potion, bagSpr;
    juce::Random rnd;
};

//==============================================================================
class GearRow : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit GearRow (BonecrawlEditor& e);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    std::array<sk::cantrip::Sprite, 5> icons;
private:
    int slotAt (int x) const;
    BonecrawlEditor& owner;
};

struct StatusRow : public juce::Component
{
    BonecrawlEditor* ed = nullptr;
    int mode = 0;   // 0 depth / level / xp, 1 gold and health
    void paint (juce::Graphics& g) override;
};

struct PotionButton : public juce::Component, public juce::SettableTooltipClient
{
    BonecrawlEditor* ed = nullptr;
    PotionButton() { setTooltip ("Drink a potion (heals half your health)."); }
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent&) override;
};

//==============================================================================
class BonecrawlEditor : public sk::cantrip::Editor
{
public:
    explicit BonecrawlEditor (BonecrawlProcessor& p);
    ~BonecrawlEditor() override;

    bcr::Gear equipped (int slot) const;
    void equip (const bcr::Gear& g);
    void equipBag();
    void sellBag();
    void reroll (int slot);
    void saveRun();
    void snapshotActiveRun();
    void restoreRun();
    BonecrawlProcessor& typed;
    Dungeon dungeon;

private:
    void tick() override;
    void footer (juce::String& left, juce::String& right) override;
    GearRow gearRow { *this };
    StatusRow status;
    StatusRow goldRow;
    PotionButton potionButton;
    int saveTicks = 0;
    sk::cantrip::BigButton* restButton = nullptr;
};
