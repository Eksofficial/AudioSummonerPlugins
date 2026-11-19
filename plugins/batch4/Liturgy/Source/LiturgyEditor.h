#pragma once

#include "LiturgyProcessor.h"
#include "SkUI.h"
#include <array>

//==============================================================================
// The gearwork. A great gear stands in the middle with Awakening written on
// it; four smaller gears sit on a ring round it. All of them turn with your
// voice (the faster you speak, the faster they turn). Between them the twelve
// vocoder bands are lit as short radial bars, each cant syllable flashes the
// small gears in ember, and a glitch tears slices across the ring.
// Drag up and down on it to turn Awakening; double-click resets it.
// It is the plate of the wide Hand (860 x 212): the gears sit in the middle on an
// ellipse (x 230 to 650). 1.9: KEY (what is set once: Root, Scale, Octave, Voice) stands left
// and BLEND (what you play with: Generated, Tuned Voice, Intone, Mix) right; Awakening is the slider under the gears.
class LiturgyMap : public sk::ui::MapBase
{
public:
    explicit LiturgyMap (LiturgyProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;

private:
    void tick() override;
    juce::Point<float> centre() const;

    LiturgyProcessor& typed;
    ltg::Dsp::View view {};
    bool haveView = false;
    std::array<float, ltg::kCogs> bandSm {};
    std::array<float, 5> angle {};          // 0 = the great gear, 1..4 = the ring
    float inSm = 0.0f, cantSm = 0.0f, choirSm = 0.0f, awakeSm = 0.0f, glitchSm = 0.0f;
    float pulse = 0.0f, tear = 0.0f, ringSpin = 0.0f;
    int lastSyl = 0, lastGlitch = 0;
};

//==============================================================================
// A small gold caption on the plate (SCALE, CARRIER ...); it does not take clicks.
class LiturgyCaption : public juce::Component
{
public:
    explicit LiturgyCaption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override;
private:
    juce::String text;
};

// The gear in the plate's corner: the rarely used options.
class LiturgyGear : public juce::Button
{
public:
    LiturgyGear() : juce::Button ("More") { setTooltip ("Headphones (binaural), LFE send and Lock Randomness."); }
    void paintButton (juce::Graphics& g, bool over, bool down) override;
};

// 1.9: Delta Solo as an icon beside the gear (it was in the gear's pop-up): a triangle, lit in ember while it is on.
class LiturgyDelta : public juce::Button
{
public:
    explicit LiturgyDelta (sk::SkProcessorBase& p);
    void paintButton (juce::Graphics& g, bool over, bool down) override;
private:
    std::unique_ptr<juce::ButtonParameterAttachment> attachment;
};

//==============================================================================
class LiturgyEditor : public sk::ui::Editor
{
public:
    explicit LiturgyEditor (LiturgyProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    void openSettings();

    LiturgyMap map;
    LiturgyGear* gear = nullptr;
};
