#pragma once

#include "LootProcessor.h"
#include "SkRite.h"
#include "SkRender.h"
#include <array>

//==============================================================================
// Loot as a Rite: the loot card stands in the ring (its kind and rarity, click it to hear it), under it the notes it
// will climb, lighting up as they play, and sparkles flying off while it plays. Eleven dials stand on the ring: Kind,
// Rarity, Root, Step, Your Sound, Thump, 8-Bit, Chime, Sparkle, Shine and Loot Level. Under the stage: PLAY, ARM INPUT,
// SOUND (load a sound, or go back to the built-in tink) and LAYERS (record or load your own chime, sparkle and shine),
// then the scroll to drag the result into your DAW. Drop a sound file anywhere on the card. The gear holds Trigger,
// Dry Input, Width, Ceiling, RESEED and the usual lock. The window takes the colours of the Kind.
class LootStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    explicit LootStage (LootProcessor& p);

    void paint (juce::Graphics& g) override { draw (g); }   // no ritual circle: the card is the picture

    // what the editor needs
    const lot::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }
    int armState() const { return view.recording ? 2 : (view.armed ? 1 : 0); }
    int armSlot() const { return view.armSlot; }
    bool slotLoaded (int slot) const { return slot >= 0 && slot < 4 && view.slotLoaded[(size_t) slot]; }
    bool hasSound() const { return shot.hasSound(); }
    juce::String soundLabel() const { return shot.hasSound() ? shot.soundName() : juce::String ("built-in tink"); }
    juce::String errorText() const { return errorAge < 5.0f ? error : juce::String(); }
    void browse();
    void forget();
    void browseSlot (int slot);
    void forgetSlot (int slot) { shot.forgetSlot (slot); }
    void armLayer (int slot);   // arm the chime (1), sparkle (2) or shine (3) recorder
    juce::String slotName (int slot) const { return shot.slotName (slot); }
    sk::render::OneShot<LootProcessor, lot::Dsp>& oneShot() { return shot; }

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageMove (juce::Point<float> p) override { const bool h = cardRect().contains (p); if (h != cardHover) { cardHover = h; repaint(); } }
    juce::Rectangle<float> cardRect() const { return { 196.0f, 108.0f, 128.0f, 158.0f }; }
    void showError (const juce::String& e) { error = e; errorAge = 0.0f; }

    LootProcessor& typed;
    lot::Dsp::View view {};
    bool haveView = false, dropping = false, cardHover = false;
    sk::render::OneShot<LootProcessor, lot::Dsp> shot;
    int lastCaps = -1, layerCaps = 0, lastPlay = 0;
    juce::String error;
    float errorAge = 9.0f, burst = 0.0f;
    struct Spark { float x = 0, y = 0, vx = 0, vy = 0, life = 0; };
    std::array<Spark, 50> sparks {};
    juce::Random rnd;
};

//==============================================================================
class LootEditor : public sk::rite::Editor
{
public:
    explicit LootEditor (LootProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void soundMenu();
    void openLayers();
    void applyLook (int kind);

    LootProcessor& typed;
    LootStage stage;
    sk::rite::DragSet drag;
    sk::rite::RiteButton *armButton = nullptr, *layersButton = nullptr, *soundButton = nullptr;
    int lastKind = -1, lastArm = -1, lastSlot = -1, lastLoaded = -1;
};
