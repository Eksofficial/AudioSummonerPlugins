#pragma once

#include "CanopyProcessor.h"
#include "CanopyArt.h"
#include "SkUI.h"
#include "SkCard.h"
#include <array>
#include <vector>

//==============================================================================
// The wide Hand's plate (860 x 212): the scene in the middle (an old black card scaled in, 420 x 332 in its own units) and the source list on the
// left; three cards under it (the front, behind you, the room). The scene is an old black card with a worn moss-green border: a great tree in
// stipple, and eight small lights round it where the speakers are: left, centre, right, the sides, the rears and the LFE below. Each light
// brightens with what its channel is playing, so you can see where the sound went. Lights for channels the track does not have stay dark. The
// crown sways a little, and leaves come loose when the surround send is busy.
class CanopyMap : public sk::ui::MapBase
{
public:
    explicit CanopyMap (CanopyProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;

    const cny::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }

private:
    void tick() override;
    void build();

    struct Leaf { float x, y, vx, vy, a, life; };

    CanopyProcessor& typed;
    cny::Dsp::View view {};
    bool haveView = false;
    juce::Image card, tree;
    std::vector<std::pair<float, float>> leafPts;
    std::array<float, 8> lamp {};
    std::array<Leaf, 10> leaves {};
    bool built = false;
    float ambSm = 0.0f, centreSm = 0.0f, nextLeaf = 1.0f;
    int leafAt = 0;
};

//==============================================================================
class CanopyEditor : public sk::ui::Editor
{
public:
    explicit CanopyEditor (CanopyProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    CanopyProcessor& typed;
    CanopyMap map;
};
