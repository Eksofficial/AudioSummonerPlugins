#pragma once

#include "CremaProcessor.h"
#include "SkCantrip.h"
#include "SkRiteWide.h"
#include <array>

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
    std::function<void()> polled;   // after every look at the engine
    const crm::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }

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
// Crema 2.0.0: the wide Rite (SkRiteWide.h, shared with Loot). The splits across the top, the pixel machine on the left, the three
// bands and the dials on the right. The gear holds only Light mode, Stereo Link and Ceiling.
namespace cremaui { class SplitStrip; class BandMeter; }

class CremaEditor : public sk::rite::Editor
{
public:
    explicit CremaEditor (CremaProcessor& p);
    ~CremaEditor() override;
    void paint (juce::Graphics& g) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& k) override { return undo.key (k); }
    void mouseDown (const juce::MouseEvent&) override { undo.touched(); }

private:
    void tick() override;
    void status (juce::String&) override {}
    void footer (juce::String& left, juce::String& right) override;
    CremaProcessor& typed;
    CremaScene scene;
    sk::rite::wide::ParamUndo undo;
    std::unique_ptr<cremaui::SplitStrip> split;
    std::array<std::unique_ptr<cremaui::BandMeter>, 3> meters;
    std::array<std::unique_ptr<sk::rite::RiteButton>, 3> solos;
    std::vector<sk::rite::Node*> bandDials, dials;   // (owned by the base window)
    sk::rite::RiteButton *shotButton = nullptr, *matchButton = nullptr, *followButton = nullptr, *deltaButton = nullptr;
    juce::String line;   // what the preset does (empty once it is changed)
    bool ready = false;
};
