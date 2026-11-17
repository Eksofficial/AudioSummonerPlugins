#pragma once

#include "LeviathanProcessor.h"
#include "SkRite.h"
#include "SkCard.h"
#include <array>
#include <vector>

//==============================================================================
// An old black card with a worn cold-silver border, as Slumber and Bell of Silence. You look up from below
// the surface: wavering light overhead (it dims with Depth), bubbles rising with your sound, a sonar ring
// when it pings, long arcs where a whale is singing, and the creature itself, a great eye in the dark that
// opens and comes closer as it nears and answers.
class LeviathanStage : public sk::rite::Stage
{
public:
    explicit LeviathanStage (LeviathanProcessor& p) : Stage (p), typed (p) {}

    lvt::Dsp::View view {};
    bool haveView = false;

    void paint (juce::Graphics& g) override { draw (g); }   // no ritual circle: the card is the picture

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDouble (juce::Point<float>) override;

    struct Bubble { float x = 0, y = 0, r = 2, v = 20, ph = 0; bool on = false; };

    LeviathanProcessor& typed;
    juce::Image card;
    bool built = false;
    std::array<Bubble, 40> bubbles {};
    int nextBubble = 0;
    float levelSm = 0.0f, proxSm = 0.0f, callSm = 0.0f, time = 0.0f, spawn = 0.0f, pingRing = 0.0f;
    int lastPings = -1;
};

//==============================================================================
class LeviathanEditor : public sk::rite::Editor
{
public:
    explicit LeviathanEditor (LeviathanProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    LeviathanProcessor& typed;
    LeviathanStage stage;
};
