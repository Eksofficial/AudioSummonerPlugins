#pragma once

#include "LeylineProcessor.h"
#include "SkCantrip.h"

//==============================================================================
// The level wall: time runs left to right (about nine seconds). The pale columns
// are the voice as it arrives, the bright ones what leaves, and the gold leyline
// line is the Level you set; the gap between a pale and a bright column is the
// gain being applied. A bracket at the right edge is the look-ahead: what it has
// just heard coming.
class LeylineScene : public sk::cantrip::Scene
{
public:
    explicit LeylineScene (LeylineProcessor& p);

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override;

    static constexpr int Cols = 200;
    struct Col { float in = -120.0f, out = -120.0f, gain = 0.0f; };

    LeylineProcessor& typed;
    lyl::Dsp::View view {};
    bool haveView = false;
    std::array<Col, Cols> cols {};
    float acc = 0.0f;
};

//==============================================================================
class LeylineEditor : public sk::cantrip::Editor
{
public:
    explicit LeylineEditor (LeylineProcessor& p);

private:
    void footer (juce::String& left, juce::String& right) override;
    LeylineProcessor& typed;
    LeylineScene scene;
};
