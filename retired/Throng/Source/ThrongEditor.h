#pragma once

#include "ThrongProcessor.h"
#include "SkRite.h"
#include <vector>

//==============================================================================
// A choir loft seen from the front: the people stand in rows (the far ones higher and smaller) at the place the engine gave them.
// Each one is a head and a pair of shoulders in the gold of the plate; one glows with their own level, the ones that sing a harmony
// are blue and the number beside them is their interval. A person who has not joined yet is a faint outline. Above the loft a small
// bar is the de-esser, and one beside it the plosive softener.
class ThrongStage : public sk::rite::Stage
{
public:
    explicit ThrongStage (ThrongProcessor& p);

    void paint (juce::Graphics& g) override { draw (g); }

    thr::Dsp::View view {};
    bool haveView = false, drawView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void drawPerson (juce::Graphics& g, juce::Point<float> foot, float scale, float weight, float level, int semis, int index);

    ThrongProcessor& typed;
    std::array<float, thr::kN> lvSm {};
};

//==============================================================================
class ThrongEditor : public sk::rite::Editor
{
public:
    explicit ThrongEditor (ThrongProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;
    void cycle (int param, int count);
    void relabel();

    ThrongProcessor& typed;
    ThrongStage stage;
    sk::rite::RiteButton* styleButton = nullptr;
    sk::rite::RiteButton* harmonyButton = nullptr;
};
