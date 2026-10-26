#pragma once

#include "LootProcessor.h"
#include "SkUI.h"
#include "SkRender.h"

//==============================================================================
// The loot card: its kind and rarity, the notes it will climb (lighting up as
// they play), your sound, and the scroll to drag the result into your DAW.
// Click the card to hear it; drop a sound anywhere to make loot from it.
class LootMap : public sk::ui::MapBase, public juce::FileDragAndDropTarget
{
public:
    explicit LootMap (LootProcessor& p);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;

    void browse();
    void forget();
    juce::String soundLabel() const;
    // the layers' own sounds: 1 chime, 2 sparkle, 3 shine
    void browseSlot (int slot);
    void forgetSlot (int slot) { shot.forgetSlot (slot); repaint(); }
    juce::String slotName (int slot) const { return shot.slotName (slot); }

private:
    void tick() override;
    juce::Rectangle<float> cardRect() const { return { 12.0f, 12.0f, 250.0f, 54.0f }; }
    juce::Rectangle<float> lootCard() const;
    juce::Rectangle<float> ladderRect() const;
    void drawKindIcon (juce::Graphics& g, int kind, juce::Rectangle<float> r, juce::Colour c);
    void showError (const juce::String& e) { error = e; errorAge = 0.0f; }

    LootProcessor& typed;
    lot::Dsp::View view {};
    bool haveView = false;
    sk::render::OneShot<LootProcessor, lot::Dsp> shot;
    sk::ui::TextButton playButton { "PLAY" }, armButton { "ARM INPUT" };
    bool dropping = false, cardHover = false, lootHover = false;
    juce::String error;
    float errorAge = 9.0f, burst = 0.0f;
    int lastPlay = 0;
    struct Spark { float x = 0, y = 0, vx = 0, vy = 0, life = 0; };
    std::array<Spark, 60> sparks {};
    juce::Random rnd;
};

//==============================================================================
class LootEditor : public sk::ui::Editor
{
public:
    explicit LootEditor (LootProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void tick() override;
    void layerMenu (int slot);
    LootProcessor& typed;
    LootMap map;
    std::array<sk::ui::TextButton*, 4> layerButtons {};
};
