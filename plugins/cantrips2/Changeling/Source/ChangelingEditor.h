#pragma once

#include "ChangelingProcessor.h"
#include "SkUI.h"
#include <array>
#include <vector>

//==============================================================================
// The scene card of the Rite Hand (410 x 292), an old teal card: the roll disc. Every hit leaves a sigil on it:
// how far round it stands is the pitch it was rolled (left = lower, right = higher), how far out is its level, its
// colour its tone, its size how hard it hit. They fade over a few seconds. Drag up and down on the disc (or turn the
// dial beside it) for Amount. Beside it the side plate: the Mode and Look-ahead lists,
// the Amount, Cycle and Drift dials, DELTA SOLO and RESET ROLLS. Under both four cards: how far a roll may go (PITCH AND TONE), SPACE AND TIME, THE HITS, THE LOOP.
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
    static constexpr float kCx = 205.0f, kCy = 138.0f, kS = 1.0f;   // the disc's centre (in the 410 x 292 scene card) and its scale against the old 252 px disc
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
