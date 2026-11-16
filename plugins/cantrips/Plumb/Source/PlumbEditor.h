#pragma once

#include "PlumbProcessor.h"
#include "SkCantrip.h"

//==============================================================================
// The level wall: time runs left to right (about nine seconds). The pale columns
// are the voice as it arrives, the bright ones what leaves, and the gold plumb
// line is the Level you set; the gap between a pale and a bright column is the
// gain being applied. A bracket at the right edge is the look-ahead: what it has
// just heard coming.
class PlumbScene : public sk::cantrip::Scene
{
public:
    explicit PlumbScene (PlumbProcessor& p);

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override;

    static constexpr int Cols = 200;
    struct Col { float in = -120.0f, out = -120.0f, gain = 0.0f; };

    PlumbProcessor& typed;
    plb::Dsp::View view {};
    bool haveView = false;
    std::array<Col, Cols> cols {};
    float acc = 0.0f;
};

//==============================================================================
class PlumbEditor : public sk::cantrip::Editor
{
public:
    explicit PlumbEditor (PlumbProcessor& p);

private:
    void footer (juce::String& left, juce::String& right) override;
    PlumbProcessor& typed;
    PlumbScene scene;
};
