#pragma once

#include "CanopyProcessor.h"
#include "CanopyArt.h"
#include "SkRite.h"
#include "SkCard.h"
#include <array>
#include <vector>

//==============================================================================
// An old black card with a worn moss-green border. A great tree is drawn in stipple, and eight small lights stand
// round it where the speakers are: left, centre, right, the sides, the rears and the LFE below. Each light brightens
// with what its channel is playing, so you can see where the sound went. Lights for channels the track does not
// have stay dark. The crown sways a little, and leaves come loose when the surround send is busy.
class CanopyStage : public sk::rite::Stage
{
public:
    explicit CanopyStage (CanopyProcessor& p);

    cny::Dsp::View view {};
    bool haveView = false;

    void paint (juce::Graphics& g) override { draw (g); }   // no ritual circle: the card is the picture

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;
    void build();

    struct Leaf { float x, y, vx, vy, a, life; };

    CanopyProcessor& typed;
    juce::Image card, tree;
    std::vector<std::pair<float, float>> leafPts;
    std::array<float, 8> lamp {};
    std::array<Leaf, 10> leaves {};
    bool built = false;
    float ambSm = 0.0f, centreSm = 0.0f, nextLeaf = 1.0f;
    int leafAt = 0;
};

//==============================================================================
class CanopyEditor : public sk::rite::Editor
{
public:
    explicit CanopyEditor (CanopyProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    CanopyProcessor& typed;
    CanopyStage stage;
};
