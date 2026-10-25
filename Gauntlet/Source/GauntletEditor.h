#pragma once

#include "GauntletProcessor.h"
#include "SkUI.h"

//==============================================================================
// The arcade: the focused game, big and playable, over the chain of four
// cabinets (click one to watch it, click its arrow to change its game).
class GauntletMap : public sk::ui::MapBase
{
public:
    explicit GauntletMap (GauntletProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;

    int focusedGame() const;

private:
    void tick() override;
    juce::Rectangle<float> arena() const;
    juce::Rectangle<float> slotBox (int s) const;
    juce::Rectangle<float> slotArrow (int s) const;
    juce::Rectangle<float> ricochetBox (juce::Rectangle<float> a) const;
    juce::Rectangle<float> jarBox (int i, juce::Rectangle<float> a) const;
    juce::Rectangle<float> potRect (juce::Rectangle<float> a) const;

    void drawScreen (juce::Graphics& g, juce::Rectangle<float> a, const juce::String& title, const juce::String& hint);
    void drawRicochet (juce::Graphics& g, juce::Rectangle<float> a);
    void drawFishing (juce::Graphics& g, juce::Rectangle<float> a);
    void drawCauldron (juce::Graphics& g, juce::Rectangle<float> a);
    void drawDice (juce::Graphics& g, juce::Rectangle<float> a);
    void drawChain (juce::Graphics& g);
    void drawDie (juce::Graphics& g, juce::Point<float> c, float size, int face, float rot, bool lit);
    void pickGame (int slot);

    GauntletProcessor& typed;
    gnt::Dsp::View view {};
    bool haveView = false;
    int focus = 0, hoverSlot = -1, lastRoll = 0, lastPops = 0;
    float rollAge = 9.0f;
    std::array<std::array<juce::Point<float>, 12>, gnt::Dsp::NB> trail {};
    std::array<int, gnt::Dsp::NB> trailN {};
    std::array<float, 5> jarFlash {};
    struct Bubble { float x = 0, y = 0, r = 0, life = 0; };
    std::array<Bubble, 48> bubbles {};
    std::array<int, 3> tumble { 1, 1, 1 };
    bool draggingPot = false;
    juce::Random rnd;
};

//==============================================================================
class GauntletEditor : public sk::ui::Editor
{
public:
    explicit GauntletEditor (GauntletProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    GauntletProcessor& typed;
    GauntletMap map;
};
