#pragma once

#include "BonecrawlProcessor.h"
#include "SkCantrip.h"
#include "SkAffixItems.h"
#include "BonecrawlGame.h"
#include "BonecrawlArt.h"

class BonecrawlEditor;

namespace bcr
{
    juce::String gearName (const Gear& g);
    juce::String gearLine (const Gear& g);
}

//==============================================================================
// The dungeon: a cultist fights on their own (BonecrawlGame.h) in a room lit by
// torches and fire (BonecrawlArt.h). Monsters come with your track's loudness;
// clear a floor and the stairs open. Every fifth floor has a boss. The only
// clicks here are at camp (the stalls).
class Dungeon : public sk::cantrip::Scene
{
public:
    Dungeon (BonecrawlProcessor& p, BonecrawlEditor& e);

    bcr::Game game;   // the run (level, gold, depth, bag) is saved with the project

    void toggleCamp();
    void say (const juce::String& s, uint32_t c) { game.shout (s.toStdString(), c); }
    void paint (juce::Graphics& g) override;

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override;
    void sceneDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void sceneMove (juce::Point<float> p) override;

    int stallAt (juce::Point<float> scenePoint) const;
    void campClick (int stall);
    void upgradeMenu();
    void drawLabel (juce::Graphics& g, const bcr::art::Renderer::Label& l, float kx, float ky);

    BonecrawlProcessor& typed;
    BonecrawlEditor& owner;
    bcr::Dsp::View view {};
    bcr::art::Renderer art;
    juce::Image frame { juce::Image::ARGB, bcr::art::CW, bcr::art::CH, true };
    float lastDt = 1.0f / 30.0f;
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
    PotionButton() { setTooltip ("Drink a potion (heals half your health). The cultist also drinks one when low."); }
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
    void keepGear();
    void startNewRun();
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
    juce::String lastRun;   // what this window last wrote or read
    sk::cantrip::BigButton* restButton = nullptr;
};
