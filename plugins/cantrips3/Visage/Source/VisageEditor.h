#pragma once

#include "VisageProcessor.h"
#include "VisageArt.h"
#include "SkRite.h"
#include <array>

//==============================================================================
// Ring-song's old black card with a worn gold border and the hooded figure in verdigris stipple.
// Where the face should be, the object the voice is spoken through is drawn in light: it glows with the
// body's ringing, leaks breath through its gap, and throws sparks when the loose parts rattle.
class VisageStage : public sk::rite::Stage
{
public:
    explicit VisageStage (VisageProcessor& p);

    vsg::Dsp::View view {};
    bool haveView = false;

    void paint (juce::Graphics& g) override { draw (g); }   // no ritual circle: the card is the picture

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;
    void build();
    void drawObject (juce::Graphics& g, juce::Point<float> c, int obj, float bodyL, float breathL, float shake);

    VisageProcessor& typed;
    juce::Image card, figure;
    bool built = false;
    float bodySm = 0.0f, rattleSm = 0.0f, breathSm = 0.0f, levelSm = 0.0f;
    struct Spark { float x = 0, y = 0, vx = 0, vy = 0, life = 0; };
    std::array<Spark, 40> sparks {};
    unsigned int rs = 12345u;
    float rnd() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (float) (rs >> 8) * (1.0f / 16777216.0f); }
};

//==============================================================================
class VisageEditor : public sk::rite::Editor
{
public:
    explicit VisageEditor (VisageProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    VisageProcessor& typed;
    VisageStage stage;
    std::array<sk::rite::Node*, 8> nodes8 {};
};
