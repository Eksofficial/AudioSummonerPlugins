#pragma once

#include "ReaverProcessor.h"
#include "SkUI.h"
#include <array>

//==============================================================================
// The plate of the wide Hand (860 x 212), an old card: the arena seen from above. You are the small mark in the middle
// and up is ahead. The path is a curve through four nodes: drag them (start, two bends, end). The bright dot is where
// your sound is right now; it leaves a fading trail, and a swing that has just started flashes the start node. Left:
// the Swing and Trigger lists, TEMPO SYNC and SWING NOW. Right: the Note Length list. Under the plate three cards:
// TIMING, THE SOUND, THE HIT.
class ReaverMap : public sk::ui::MapBase
{
public:
    explicit ReaverMap (ReaverProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

    const rvr::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }

private:
    void tick() override;
    static constexpr float kMetre = 24.0f;          // pixels per metre (4 m = 96 px)
    static constexpr float kCx = 440.0f, kCy = 106.0f;
    juce::Point<float> toPx (float mx, float my) const { return { kCx + mx * kMetre, kCy - my * kMetre }; }
    int nodeAt (juce::Point<float> p) const;
    float eff (int i) const;   // node coordinate i now: the weapon's own path, or the custom one
    void setNode (int n, juce::Point<float> px);
    void gesture (int n, bool begin);

    ReaverProcessor& typed;
    rvr::Dsp::View view {};
    bool haveView = false;
    std::array<juce::Point<float>, 24> trail {};
    int trailN = 0;
    float levelSm = 0.0f, hitSm = 0.0f;
    int dragNode = -1, hoverNode = -1, lastSeq = 0;
    juce::Image card;
};

//==============================================================================
class ReaverEditor : public sk::ui::Editor
{
public:
    explicit ReaverEditor (ReaverProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    ReaverProcessor& typed;
    ReaverMap map;
    sk::ui::TextButton* syncButton = nullptr;
    juce::Component *divGrid = nullptr, *divCaption = nullptr;   // Note Length: only with Tempo Sync on
    sk::ui::Row* timeRow = nullptr;                             // Swing Time: not used with Tempo Sync on
};
