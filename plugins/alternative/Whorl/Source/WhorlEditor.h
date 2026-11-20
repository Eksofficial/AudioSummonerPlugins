#pragma once

#include "WhorlProcessor.h"
#include "SkUI.h"
#include <array>
#include <vector>

//==============================================================================
// The Tome (a layout of the wide Hand, EditorSpec::layout = 3) in rust. The left page is the scene, 426 x 526; the right page is five
// chapters (the tabs ECHO, TONE, MIX, MOTION, SOURCES), each with two cards; under it a margin that stays whatever the chapter:
// the delay Range list, FREEZE, and the Mix, Motion and Output sliders.
//   Chapters I to III: the left page is the whorl (spiral arms that turn with the pitch and Motion, rings for the echoes, a halo for
//           the reverb, speckle for the texture, a tint for the colour; it freezes when Freeze is on).
//   Chapters IV and V: the left page is the modulation matrix: four sources (LFO 1, LFO 2, the envelope follower, the random source)
//           by eight destinations, each cell a bar you drag (double-click clears it), with each source live in its header and what
//           each destination is being moved by now at the right.
class WhorlMap : public sk::ui::MapBase
{
public:
    explicit WhorlMap (WhorlProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;

    void setHand (int h) { hand = h; repaint(); }
    const whl::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }

private:
    void tick() override;
    void paintScene (juce::Graphics& g);
    void paintMatrix (juce::Graphics& g);
    juce::Rectangle<float> cell (int s, int d) const { return { 84.0f + (float) s * 64.0f, 72.0f + (float) d * 42.0f, 60.0f, 30.0f }; }
    bool cellAt (juce::Point<float> p, int& s, int& d) const;
    void setCellFromX (float x);

    WhorlProcessor& typed;
    whl::Dsp::View view {};
    bool haveView = false;
    int hand = 0, dragS = -1, dragD = -1, hoverS = -1, hoverD = -1;
    float t = 0.0f, rot = 0.0f, levelSm = 0.0f;
    juce::Image card;
};

//==============================================================================
class WhorlEditor : public sk::ui::Editor
{
public:
    explicit WhorlEditor (WhorlProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    WhorlProcessor& typed;
    WhorlMap map;
    sk::ui::TextButton* freezeButton = nullptr;
};
