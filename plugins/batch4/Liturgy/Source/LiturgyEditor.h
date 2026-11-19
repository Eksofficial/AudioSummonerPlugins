#pragma once

#include "LiturgyProcessor.h"
#include "SkUI.h"
#include <array>
#include <memory>

//==============================================================================
// The gearwork. A great gear stands in the middle with Awakening written on
// it; four smaller gears sit on a ring round it. All of them turn with your
// voice (the faster you speak, the faster they turn). Between them the twelve
// vocoder bands are lit as short radial bars, each cant syllable flashes the
// small gears in ember, and a glitch tears slices across the ring.
// Drag up and down on it to turn Awakening; double-click resets it.
// It is the plate of the wide Hand (860 x 212): the gears sit in the middle on an
// ellipse (x 230 to 650), the option lists stand left and right.
class LiturgyMap : public sk::ui::MapBase
{
public:
    explicit LiturgyMap (LiturgyProcessor& p);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;

    // 1.9: the button in the map's corner blows the map up into page 2 (see below)
    juce::Rectangle<int> expandSpot() const override;

private:
    void tick() override;
    juce::Point<float> centre() const;

    // ---- page 2: the map blown up to fill the window ("THE SIGIL"). Left: every continuous parameter as a bead on its own
    // spoke (drag a bead along its spoke; the shape the beads make is the sound; the middle gear is Awakening). Right: THE FLOW
    // (what is in the mix right now), THE TEARS (the glitches that fired), THE RITES (the listening options) and THE FINISHING
    // (Choir Spread, Vault Pre-delay, Machine Tone and the glitch types). Its own widgets are children of the map, shown only
    // when it is blown up.
    struct Bead { int param; float angle; int sector; };
    void paintPage2 (juce::Graphics& g);
    void layoutPage2();
    juce::Point<float> sigilCentre() const;
    float beadNorm (int param) const;
    int beadAt (juce::Point<float> p) const;
    void setBeadFromRadius (int bead, float radius);

    std::vector<Bead> beads;
    float beadStep = 12.0f;
    int hoverBead = -1, dragBead = -1;                 // dragBead -2 = the middle gear (Awakening)
    juce::Rectangle<int> rFlow, rTears, rRites, rFinish;
    std::unique_ptr<sk::ui::ToggleRow> tgDelta, tgPhones, tgLock;
    std::unique_ptr<sk::ui::Row> rowLfe, rowSpread, rowPre, rowTone;
    std::array<std::unique_ptr<juce::Button>, 5> typeChips;
    int lastSurround = -1;
    std::array<int, 5> typeCount {};
    std::array<float, 5> typeHot {};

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

// 1.9: a small on/off chip bound to a toggle parameter (the glitch types on page 2).
class LiturgyChip : public juce::Button
{
public:
    LiturgyChip (sk::SkProcessorBase& p, int param, const juce::String& label);
    void paintButton (juce::Graphics& g, bool over, bool down) override;
private:
    std::unique_ptr<juce::ButtonParameterAttachment> attachment;
};

// The gear in the plate's corner: the rarely used options.
class LiturgyGear : public juce::Button
{
public:
    LiturgyGear() : juce::Button ("More") { setTooltip ("Shift and Formant of your tuned voice, Delta Solo, headphones (binaural), LFE send and Lock Randomness."); }
    void paintButton (juce::Graphics& g, bool over, bool down) override;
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
