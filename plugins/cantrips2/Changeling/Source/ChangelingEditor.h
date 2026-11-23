#pragma once

#include "ChangelingProcessor.h"
#include "SkUI.h"
#include <array>
#include <vector>

//==============================================================================
// The map of the Hand (540 x 340), an old teal card: the roll disc. Every hit leaves a sigil on it: how far round it stands is the pitch
// it was rolled (left = lower, right = higher), how far out is its level, its colour its tone, its size how hard it hit. They fade over a
// few seconds. Drag up and down on the disc (or turn the Amount dial under it). Under the map: the Amount, Cycle and Drift dials. On the
// left three pages: ROLL (the Mode and Look-ahead lists, DELTA SOLO and RESET ROLLS), TONE (how far a roll may go, space and time) and
// HITS (what counts as a hit, and the level and seed).
class ChangelingMap : public sk::ui::MapBase
{
public:
    explicit ChangelingMap (ChangelingProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override { dragEnd(); dragging = false; }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

    const chn::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }

private:
    void tick() override;
    static constexpr float kCx = 270.0f, kCy = 172.0f, kS = 1.18f;   // the disc's centre (in the 540 x 340 map) and its scale against the old 252 px disc
    bool onDisc (juce::Point<float> p) const { return std::hypot (p.x - kCx, p.y - kCy) < 135.0f * kS; }

    struct Dot { float x, y, size, warm, age; };

    ChangelingProcessor& typed;
    chn::Dsp::View view {};
    bool haveView = false;
    std::vector<Dot> dots;
    float levelSm = 0.0f, hitSm = 0.0f, amtSm = 0.0f, startY = 0.0f, trailX = kCx, trailY = kCy;
    unsigned lastSeq = 0;
    bool seqInit = false, dragging = false;
    juce::Image card;
};

//==============================================================================
class ChangelingEditor : public sk::ui::Editor
{
public:
    explicit ChangelingEditor (ChangelingProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    ChangelingProcessor& typed;
    ChangelingMap map;
    sk::ui::TextButton* deltaButton = nullptr;
};
