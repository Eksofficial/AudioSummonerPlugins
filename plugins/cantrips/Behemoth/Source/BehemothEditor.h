#pragma once

#include "BehemothProcessor.h"
#include "SkCantrip.h"

//==============================================================================
// A giant sleeping under the hills. Its eyes and the ground follow the weight
// being added; dust falls off the ridge when the low notes hit.
class BehemothScene : public sk::cantrip::Scene
{
public:
    explicit BehemothScene (BehemothProcessor& p);

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override;

    struct Dust { float x, y, vx, vy, life; };

    BehemothProcessor& typed;
    bhm::Dsp::View view {};
    bool haveView = false;
    float level = 0.0f, inLevel = 0.0f, shake = 0.0f, clock = 0.0f;
    std::array<int, W> ridge {};
    std::vector<Dust> dust;
    juce::Random rnd { 11 };
};

//==============================================================================
class BehemothEditor : public sk::cantrip::Editor
{
public:
    explicit BehemothEditor (BehemothProcessor& p);

private:
    void footer (juce::String& left, juce::String& right) override;
    BehemothProcessor& typed;
    BehemothScene scene;
};
