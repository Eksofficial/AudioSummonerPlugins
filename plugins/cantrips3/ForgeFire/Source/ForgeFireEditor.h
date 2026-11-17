#pragma once

#include "ForgeFireProcessor.h"
#include "ForgeFireArt.h"
#include "SkRite.h"
#include "SkCard.h"
#include "SkRiteSound.h"
#include <array>
#include <functional>

//==============================================================================
// An old black card with a worn gold border and an anvil in verdigris stipple. A hit throws
// sparks off the face. Six tabs along the bottom are the six parts of the sound: the three
// layers of a hit (Attack, Pump, Sustain: they light with how much of the sound is in each
// right now) and the three bands (Low, Mid, High). Click a tab and the dials on the ring are
// that part's: its effect, how much of it, its level and the metal. Where metal is ringing the
// anvil glows like hot iron.
class ForgeFireStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    explicit ForgeFireStage (ForgeFireProcessor& p);

    ffr::Dsp::View view {};
    bool haveView = false;
    int sel = 0;   // the part whose dials are showing
    std::function<void (const juce::File&)> onFile;   // a sound dropped on the card

    void paint (juce::Graphics& g) override { draw (g); }   // no ritual circle: the card is the picture

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent&) override;
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;
    juce::Rectangle<float> tabRect (int i) const;
    static juce::Rectangle<float> stemsRect() { return { 24.0f, 350.0f, 78.0f, 18.0f }; }

    struct Spark { float x = 0, y = 0, vx = 0, vy = 0, life = 0, max = 1; };

    ForgeFireProcessor& typed;
    juce::Image card, anvil;
    bool built = false, dropping = false;
    std::array<Spark, 96> sparks {};
    int nextSpark = 0, lastHits = -1;
    uint32_t rng = 12345u;
    std::array<float, ffr::kSlots> slotSm {};
    std::array<float, 3> layerSm {};
    float heat = 0.0f;
    float rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng >> 8) * (1.0f / 16777216.0f); }
};

//==============================================================================
class ForgeFireEditor : public sk::rite::Editor
{
public:
    explicit ForgeFireEditor (ForgeFireProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void showSlot (int s);
    int fxOf (int slot) const { return juce::jlimit (0, ffr::kNumFx - 1, juce::roundToInt (typed.getParam (ffr::slotParam (slot, ffr::fFx)))); }

    ForgeFireProcessor& typed;
    ForgeFireStage stage;
    sk::rite::SoundBox<ForgeFireProcessor> sound;
    sk::rite::TakeSet<ForgeFireProcessor> set;
    sk::rite::DragSet chip;
    sk::rite::RiteButton* armButton = nullptr;
    sk::rite::RiteButton* soloButton = nullptr;
    int lastCaptures = -1, msgTicks = 0;
    juce::String msg;
    std::array<std::array<sk::rite::Node*, 7>, ffr::kSlots> dials {};
    int shown = -1;
};
