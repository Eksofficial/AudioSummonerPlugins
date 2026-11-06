#pragma once

#include "InfernoProcessor.h"
#include "SkUI.h"
#include <array>

//==============================================================================
// The pit seen from above and a little in front: nine rings, the first (Limbo) the widest rim and
// Treachery the frozen heart. Each ring's band glows with how much of its circle is blended in and
// how loud it is right now; an ember spirals down to the depth you are at. Drag the map to descend
// (distance from the heart is the depth), right-click (or Ctrl-click) a ring to switch its circle off.
// The labels follow the style: Grimoire is English, Classic is Italian.
class InfernoMap : public sk::ui::MapBase
{
public:
    explicit InfernoMap (InfernoProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

    const inf::Dsp::View& current() const { return view; }
    bool hasView() const { return haveView; }

private:
    void tick() override;
    float depthAt (juce::Point<float> p) const;
    int circleAt (juce::Point<float> p) const;
    juce::Path ringPath (int i) const;
    juce::Point<float> centreOf (float depth) const;
    float radiusOf (float depth) const;

    InfernoProcessor& typed;
    inf::Dsp::View view {};
    bool haveView = false;
    bool dragging = false;
    std::array<juce::Point<float>, 28> trail {};
    int trailN = 0;
};

//==============================================================================
class InfernoEditor : public sk::ui::Editor
{
public:
    explicit InfernoEditor (InfernoProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    InfernoProcessor& typed;
    InfernoMap map;
};
