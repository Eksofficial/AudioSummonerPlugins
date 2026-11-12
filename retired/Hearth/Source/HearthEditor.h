#pragma once

#include "HearthProcessor.h"
#include "SkUI.h"
#include "SkRender.h"

//==============================================================================
// The scene from above: tables and patrons (glowing as they talk), the fire,
// cups clinking, people walking, birds or crickets at the edges, lit by the
// time of day. Drag yourself anywhere in it.
class HearthMap : public sk::ui::MapBase
{
public:
    explicit HearthMap (HearthProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

private:
    void tick() override;
    juce::Point<float> toScreen (float x, float y) const;
    void moveYou (juce::Point<float> p);
    void drawScene (juce::Graphics& g, int setting);
    void drawFire (juce::Graphics& g, juce::Point<float> p, float size, float level);

    HearthProcessor& typed;
    hth::Dsp::View view {};
    bool haveView = false;
    std::array<float, hth::Dsp::NT> talkShown {};
};

//==============================================================================
class HearthEditor : public sk::ui::Editor
{
public:
    explicit HearthEditor (HearthProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    HearthProcessor& typed;
    HearthMap map;
    sk::ui::Row* gateRow = nullptr;
    sk::ui::TextButton* fireButton = nullptr;
    std::unique_ptr<juce::FileChooser> chooser;
    void fireMenu();
};
