#pragma once

#include "ReaverLook.h"
#include <array>

//==============================================================================
// Swing's window, the plate of the wide Hand (860 x 212): the arena seen from above. You are the small mark in the middle
// and up is ahead. The path is a curve through four nodes: drag them (start, two bends, end). The bright dot is where
// your sound is right now; it leaves a fading trail, and a swing that has just started flashes the start node. Left:
// the weapons (the Swing parameter) and Trigger lists, TEMPO SYNC, SWING NOW and a line on what the track does. Right: the Note Length list. Under the plate three cards:
// TIMING, THE SOUND, THE HIT.
class SwingMap : public sk::ui::MapBase
{
public:
    explicit SwingMap (ReaverProcessor& p);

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
};

//==============================================================================
class SwingEditor : public sk::ui::Editor
{
public:
    explicit SwingEditor (ReaverProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openExtras();

    ReaverProcessor& typed;
    SwingMap map;
    rvl::ModeSwitch modes;
    juce::Component* gearButton = nullptr;
    sk::ui::GearPopup popup;
    sk::ui::TextButton* syncButton = nullptr;
    juce::Component *divGrid = nullptr, *divCaption = nullptr;   // Note Length: only with Tempo Sync on
    sk::ui::Row* timeRow = nullptr;                             // Swing Time: not used with Tempo Sync on
};

//==============================================================================
// The plugin's window: Swing's or Spell's, whichever mode is on. It looks at the mode itself, so a preset, an undo in the host or a session that
// changes the mode changes the window too. Only one of the two exists at a time (two would both keep the undo history).
class ReaverEditor : public juce::Component, private juce::Timer
{
public:
    explicit ReaverEditor (ReaverProcessor& p);
    ~ReaverEditor() override { stopTimer(); }
    float minScale() const { return inner->minScale(); }
    void paint (juce::Graphics&) override { rvl::wear (rvl::lookOf (typed, shown)); }   // (runs before anything in the window is drawn)
    void resized() override { if (inner != nullptr) inner->setBounds (getLocalBounds()); }

private:
    void timerCallback() override;
    void build();
    ReaverProcessor& typed;
    std::unique_ptr<sk::ui::Editor> inner;
    int shown = -1;
};
