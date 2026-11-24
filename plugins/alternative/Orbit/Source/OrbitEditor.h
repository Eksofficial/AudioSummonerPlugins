#pragma once

#include "OrbitProcessor.h"
#include "SkUI.h"
#include <functional>

//==============================================================================
// The plate of the wide Hand (860 x 212). Left: the Mode and what to Decode To, as lists. Middle: the scene seen from above, a compass with the
// front at the top: the dot is where the sound is coming from (it shrinks to a ring when it is spread or comes from everywhere, and is pale
// when it is above you and dark when below), with a bar for how high it is and a turn gauge for Yaw, Pitch and Roll. Right: a plain-words note
// on the track (the channels it needs) and what the channels carry. Under the plate three cards: THE SOURCE, THE TURN, THE LISTENER.
class OrbitMap : public sk::ui::MapBase
{
public:
    explicit OrbitMap (OrbitProcessor& p);

    void paint (juce::Graphics& g) override;
    const orb::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }

private:
    void tick() override;

    OrbitProcessor& typed;
    orb::Dsp::View view {};
    bool haveView = false;
    float fx = 0.0f, fy = 0.0f, fz = 0.0f, flevel = 0.0f;
};

//==============================================================================
class OrbitEditor : public sk::ui::Editor
{
public:
    explicit OrbitEditor (OrbitProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    OrbitProcessor& typed;
    OrbitMap map;
};
