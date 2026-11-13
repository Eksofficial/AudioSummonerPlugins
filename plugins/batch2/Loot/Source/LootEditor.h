#pragma once

#include "LootProcessor.h"
#include "SkUI.h"
#include "SkRender.h"

//==============================================================================
// The loot card: its kind and rarity, the notes it will climb (lighting up as
// they play), your sound, and the scroll to drag the result into your DAW.
// Click the card to hear it; drop a sound anywhere to make loot from it. It is the
// plate of the wide Hand (860 x 212): the left column holds the Kind list (placed by the
// editor) and the sound card with LOAD / BUILT-IN TINK under it, the loot card and the
// note ladder sit in the middle, the right column holds the Trigger list, the scroll to
// drag out, PLAY and ARM INPUT, and the three buttons that record your own layers.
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
    // the capture: 0 idle, 1 armed, 2 recording; and which slot it will fill (0 main sound, 1 chime, 2 sparkle, 3 shine)
    int armState() const { return view.recording ? 2 : (view.armed ? 1 : 0); }
    int armSlot() const { return view.armSlot; }
    bool slotLoaded (int slot) const { return slot >= 0 && slot < 4 && view.slotLoaded[(size_t) slot]; }
    // the layers' own sounds: 1 chime, 2 sparkle, 3 shine
    void browseSlot (int slot);
    void forgetSlot (int slot) { shot.forgetSlot (slot); repaint(); }
    juce::String slotName (int slot) const { return shot.slotName (slot); }

private:
    void tick() override;
    void armLayer (int slot);
    void layerTexts (int st);
    // remembers a right-click (or shift/ctrl-click) on a layer button, which resets it
    struct ResetWatcher : juce::MouseListener
    {
        void mouseDown (const juce::MouseEvent& e) override { flag = e.mods.isPopupMenu() || e.mods.isShiftDown() || e.mods.isCtrlDown(); }
        bool flag = false;
    };
    juce::Rectangle<float> cardRect() const { return { 14.0f, 132.0f, 208.0f, 46.0f }; }
    juce::Rectangle<float> lootCard() const;
    juce::Rectangle<float> ladderRect() const;
    void drawKindIcon (juce::Graphics& g, int kind, juce::Rectangle<float> r, juce::Colour c);
    void showError (const juce::String& e) { error = e; errorAge = 0.0f; }

    LootProcessor& typed;
    lot::Dsp::View view {};
    bool haveView = false;
    sk::render::OneShot<LootProcessor, lot::Dsp> shot;
    sk::ui::TextButton playButton { "PLAY" }, armButton { "ARM INPUT" }, loadButton { "LOAD..." }, tinkButton { "BUILT-IN TINK" }, resetLayersButton { "RESET LAYERS" };
    std::array<std::unique_ptr<sk::ui::TextButton>, 4> layerButtons;   // [1] chime, [2] sparkle, [3] shine
    ResetWatcher watcher;
    int lastArm = -1, lastArmSlot = -1, lastLoaded = -1;
    int lastCaps = -1, layerCaps = 0;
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
    void openExtras();
    LootProcessor& typed;
    LootMap map;
    int lastEl = -1;
    juce::Component* gearButton = nullptr;
};
