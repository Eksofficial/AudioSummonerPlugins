#pragma once

#include "LootProcessor.h"
#include "SkRite.h"
#include "SkRender.h"
#include "SkRiteWide.h"
#include <array>

//==============================================================================
// Loot 3.0.0: a wide Rite, laid out by itself instead of round a ring, so that everything that shapes the sound is in view.
//   top      the eight Kinds as a strip, and the Rarity as one track from Common to Mythic (between two gems is the Rarity Blend)
//   left     the loot card (click it to hear it) and the notes it will climb
//   right    the four layers (level, source, ARM, LOAD, RESET), the Flavour and its amount, six dials
//            (from the second take on: which take this is, with an arrow each side to go back to one you liked)
//   bottom   PLAY, ANOTHER TAKE, and three things to drag out: this loot, its six rarities, eight takes of it
// The gear holds Light mode, Trigger, Dry Input, Ceiling and Lock random. A file dropped on a layer goes into that layer,
// anywhere else it becomes Your Sound. Undo covers the settings, the take and the sounds.

// The card and the notes under it.
class LootStage : public sk::rite::Stage
{
public:
    explicit LootStage (LootProcessor& p);
    void paint (juce::Graphics& g) override { draw (g); }   // no ritual circle: the card is the picture
    const lot::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }
    std::function<void()> polled;    // after every look at the engine
    juce::String caption;            // the line under the notes (armed, recording, or what a click does)
    bool captionLit = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    bool wantsRepaint() override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageMove (juce::Point<float> p) override { const bool h = cardRect().contains (p); if (h != cardHover) { cardHover = h; setMouseCursor (h ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); } }
    static juce::Rectangle<float> cardRect() { return { 40.0f, 8.0f, 170.0f, 208.0f }; }

    LootProcessor& typed;
    lot::Dsp::View view {};
    bool haveView = false, cardHover = false, moving = false;
    juce::String drawn;              // what the last picture showed
    int lastPlay = 0;
    float burst = 0.0f;
    struct Spark { float x = 0, y = 0, vx = 0, vy = 0, life = 0; };
    std::array<Spark, 50> sparks {};
    juce::Random rnd;
};

//==============================================================================
namespace lootui
{
    class KindStrip; class RarityTrack; class LayerRow; class SetChip; class TakeArrow;
}

class LootEditor : public sk::rite::Editor, public juce::FileDragAndDropTarget
{
public:
    explicit LootEditor (LootProcessor& p);
    ~LootEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& k) override;
    void mouseDown (const juce::MouseEvent&) override { touch = kTouch; }

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int x, int y) override { showDrop (x, y); }
    void fileDragMove (const juce::StringArray&, int x, int y) override { showDrop (x, y); }
    void fileDragExit (const juce::StringArray&) override { showDrop (-1, -1); }
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    static constexpr int kTouch = 15;   // ticks (10 a second) after a click in which a change counts as yours, for Undo
    void tick() override;
    void status (juce::String& s) override;
    void applyLook (int kind);
    void look();
    bool locked() const;
    bool slotLoaded (int slot) const;
    juce::String slotName (int slot) const;
    juce::String baseName() const;
    juce::String lootName() const;
    void readSound (bool yours);
    void loadFile (int slot, const juce::File& f);
    void browse (int slot);
    void forget (int slot);
    int slotAt (int x, int y) const;
    void showDrop (int x, int y);
    LootSnap snapshot() const;
    void trackUndo();
    void step (bool back);
    void anotherTake();
    void goToTake (int index);
    void playSeed (unsigned int seed);
    void followTakes();

    LootProcessor& typed;
    LootStage stage;
    sk::render::OneShot<LootProcessor, lot::Dsp> shot;
    sk::rite::DragSet drag;
    sk::rite::RiteButton *playButton = nullptr, *takeButton = nullptr;
    std::unique_ptr<lootui::KindStrip> kinds;
    std::unique_ptr<lootui::RarityTrack> rarity;
    std::unique_ptr<sk::rite::wide::Segments> flavours;
    std::unique_ptr<sk::rite::wide::Level> flavourAmount;
    std::array<std::unique_ptr<lootui::LayerRow>, 4> layers;
    std::unique_ptr<lootui::SetChip> raritySet, takeSet;
    std::unique_ptr<sk::rite::wide::Arrow> undoButton, redoButton;
    std::unique_ptr<lootui::TakeArrow> takeBack, takeOn;
    unsigned int seedWanted = 0;     // sent to the engine and not there yet
    int seedTicks = 0;
    std::vector<sk::rite::Node*> dials;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String error, shownTop;
    int errorTicks = 0, lastKind = -1, lastMem = -1, touch = 0, gen = 0, shownFlavour = -1, drop = -1;
    bool lightNow = false;
};
