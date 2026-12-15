#pragma once

#include "CremaProcessor.h"
#include "SkCantrip.h"

//==============================================================================
// The espresso press: a lever machine on a counter, with a cup under the spout.
// The lever sits where Pull is (up = your sound, down = all crema) and dips when you
// pull a shot; drag it to set Pull. The gauge reads how hard the three bands are
// working, the three lamps on the front are the bands (amber lifting, red pressing),
// the stream follows the output, and the cup fills with crema and is swapped when full.
class CremaScene : public sk::cantrip::Scene
{
public:
    explicit CremaScene (CremaProcessor& p);

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override;
    void sceneDown (juce::Point<float>, const juce::MouseEvent&) override;
    void sceneDrag (juce::Point<float>, const juce::MouseEvent&) override;
    void sceneUp (juce::Point<float>, const juce::MouseEvent&) override;

    float leverAngle (float pull) const;   // radians, measured up from the right
    float pullFromPoint (juce::Point<float> p) const;

    CremaProcessor& typed;
    crm::Dsp::View view {};
    bool haveView = false, dragging = false;
    float shownPull = 0.4f, needle = 0.0f, fill = 0.0f, emptying = 0.0f, flow = 0.0f;
    float lamp[3] = {};
};

//==============================================================================
class CremaEditor : public sk::cantrip::Editor
{
public:
    explicit CremaEditor (CremaProcessor& p);

private:
    void footer (juce::String& left, juce::String& right) override;
    CremaProcessor& typed;
    CremaScene scene;
    sk::cantrip::BigButton* shotButton = nullptr;
};
