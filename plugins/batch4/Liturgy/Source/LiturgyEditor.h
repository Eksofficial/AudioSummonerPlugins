#pragma once

#include "LiturgyProcessor.h"
#include "SkRite.h"
#include <array>

//==============================================================================
// The gearwork. A ring of twelve cogs turns with your voice: each cog is one
// band of the vocoder, counter-rotating with its neighbours, its teeth lit by
// that band's energy. The hub opens like an iris as Awakening rises and
// pulses with each syllable of the cant; a glitch tears slices off the ring.
// Drag up and down on it to turn Awakening; double-click resets it.
class LiturgyStage : public sk::rite::Stage
{
public:
    explicit LiturgyStage (LiturgyProcessor& p);

    ltg::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageDrag (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageUp (juce::Point<float>, const juce::MouseEvent&) override { dragEnd(); dragging = false; }
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;
    void stageDouble (juce::Point<float>) override { resetParam (ltg::pAwakening); }

    LiturgyProcessor& typed;
    std::array<float, ltg::kCogs> bandSm {}, angle {};
    float levelSm = 0.0f, cantSm = 0.0f, choirSm = 0.0f, awakeSm = 0.0f, glitchSm = 0.0f, hubAngle = 0.0f, startY = 0.0f;
    int lastSyl = 0, lastGlitch = 0;
    float pulse = 0.0f, tear = 0.0f;
    bool dragging = false;
};

//==============================================================================
class LiturgyEditor : public sk::rite::Editor
{
public:
    explicit LiturgyEditor (LiturgyProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    LiturgyProcessor& typed;
    LiturgyStage stage;
    std::array<sk::rite::Node*, 9> nodes9 {};
};
