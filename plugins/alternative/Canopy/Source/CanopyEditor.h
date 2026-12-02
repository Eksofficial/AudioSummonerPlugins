#pragma once

#include "CanopyProcessor.h"
#include "SkUI.h"

//==============================================================================
// Canopy 2.0: the wide Hand, laid out like Changeling. The plate (860 x 212, a moss-green card) holds the band display in the middle (four glows:
// LFE, Centre, Surround, Room; the engine's crossovers at 180, 900 and 4500 Hz; the response curves of the surrounds and the LFE with three
// nodes you drag sideways), the Source list and the eight speaker lights on its left, and the Centre, Surround and Room dials on its right.
// Four cards under it hold every other setting.
class CanopyMap : public sk::ui::MapBase
{
public:
    explicit CanopyMap (CanopyProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

    const cny::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }

private:
    void tick() override;
    struct Node { int param; float f, y; juce::Colour col; };
    void updateNodes();
    int nodeAt (juce::Point<float> p);
    float bandAt (float f) const;
    float surDb (float f) const;
    float lfeDb (float f) const;
    float lpFreq() const;
    void drawGlow();
    template <class Fn> void strokeCurve (juce::Graphics& g, Fn fn, juce::Colour c, float th);

    CanopyProcessor& typed;
    cny::Dsp::View view {};
    bool haveView = false;
    float bandDb[4] { -90.0f, -90.0f, -90.0f, -90.0f }, lampSm[8] {}, lfe = 0.0f, centre = 0.0f, sur = 0.0f, amb = 0.0f;
    juce::Image glowImg;
    float tex[70] {}, ph[70] {};
    std::vector<Node> nodes;
    int active = -1;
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
