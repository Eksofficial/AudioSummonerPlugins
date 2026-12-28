#pragma once

#include "DeathwatchProcessor.h"
#include "DeathwatchRender.h"
#include "SkRender.h"
#include "SkRiteWide.h"
#include "SkRitePick.h"
#include "SkRiteSound.h"
#include <array>
#include <mutex>
#include <vector>

class DeathwatchEditor;

//==============================================================================
// The timber, seen from its end: a ring for each beetle with a hole for each tap. Click a ring to bore or fill a hole. The
// beetles walk their rings; a tap leaves a ripple. It is a screen: dark in both looks.
class DeathwatchTimber : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    static constexpr int kSide = 342;
    DeathwatchTimber (DeathwatchProcessor&, DeathwatchEditor&);
    ~DeathwatchTimber() override { stopTimer(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    int ringAt (juce::Point<float>) const;    // -1: none

private:
    struct Ripple { int beetle, step; double born; bool knock; };
    void timerCallback() override;
    void grain (float scale);
    static constexpr float kRing[dw::kBeetles] = { 0.405f, 0.318f, 0.231f, 0.144f };

    DeathwatchProcessor& typed;
    DeathwatchEditor& ed;
    dw::Dsp::View view {};
    bool haveView = false;
    double viewAt = 0.0, stepsShown = 0.0;
    std::array<unsigned, dw::kBeetles> taps {};
    std::array<double, dw::kBeetles> tapAt {};
    unsigned knocks = 0;
    std::vector<Ripple> ripples;
    juce::Image wood;
    float woodScale = 0.0f;
};

//==============================================================================
// A sigil drawn over the timber, from left to right: its line is read as the waveform.
class DeathwatchSigilPad : public juce::Component
{
public:
    std::function<void (const std::array<float, dw::kSigilSaved>&)> onDrawn;
    void show (const std::array<float, dw::kSigilSaved>& now) { points = now; stroke.clear(); setVisible (true); toFront (false); repaint(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (18.0f, 62.0f); }
    juce::Rectangle<float> done() const { return { (float) getWidth() * 0.5f - 46.0f, (float) getHeight() - 44.0f, 92.0f, 28.0f }; }
    std::array<float, dw::kSigilSaved> points {};
    std::vector<juce::Point<float>> stroke;
};

//==============================================================================
// A parameter as a number you drag up and down (or roll the wheel over), or as a thin bar you drag along.
class DeathwatchDrag : public juce::Slider
{
public:
    DeathwatchDrag (sk::SkProcessorBase&, int param, bool bar);
    void paint (juce::Graphics&) override;
    juce::Colour colour;
private:
    bool isBar;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
};

// One beetle's row: awake and sealed, what it eats, and its numbers.
class DeathwatchRow : public juce::Component, public juce::SettableTooltipClient
{
public:
    DeathwatchRow (DeathwatchProcessor&, DeathwatchEditor&, int beetle);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();
    juce::Rectangle<int> foodRect() const { return { 108, 9, 80, 28 }; }
    static constexpr int kHeight = 46;

private:
    DeathwatchProcessor& typed;
    DeathwatchEditor& ed;
    int beetle;
    DeathwatchDrag appetite, flurry, loop, tune, level;
    juce::String shown;
};

// The four woods across the top.
class DeathwatchWoods : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DeathwatchWoods (DeathwatchProcessor& p) : typed (p) { setMouseCursor (juce::MouseCursor::PointingHandCursor); setTooltip (p.paramHelp (dw::pWood)); setRepaintsOnMouseActivity (true); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { sk::rite::wide::setOnce (typed, dw::pWood, (float) juce::jlimit (0, 3, e.x * 4 / juce::jmax (1, getWidth()))); repaint(); }
private:
    DeathwatchProcessor& typed;
};

//==============================================================================
class DeathwatchEditor : public sk::rite::wide::Window, public juce::FileDragAndDropTarget
{
public:
    explicit DeathwatchEditor (DeathwatchProcessor&);
    ~DeathwatchEditor() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void paint (juce::Graphics&) override;

    // what the parts of the window ask of it
    std::vector<float> values() const;
    const dw::Saved& saved() const { return kept; }
    void toggleHole (int beetle, int step, bool bore);
    void chooseFood (int beetle, juce::Component& at);
    juce::String fedName (int beetle) const { return typed.state->state.getProperty ("fed" + juce::String (beetle), "").toString(); }

private:
    struct Out { std::mutex m; juce::File midi, loop; juce::StringArray written, dragged; juce::uint64 loopHash = 0; };
    // click to render, drag to the host
    struct LoopChip : public sk::rite::DragSet
    {
        std::function<void()> onClick; bool wasDragged = false;
        void mouseDown (const juce::MouseEvent& e) override { wasDragged = false; sk::rite::DragSet::mouseDown (e); }
        void mouseDrag (const juce::MouseEvent& e) override { if (e.getDistanceFromDragStart() >= 5) wasDragged = true; sk::rite::DragSet::mouseDrag (e); }
        void mouseUp (const juce::MouseEvent& e) override { sk::rite::DragSet::mouseUp (e); if (! wasDragged && ! e.mods.isPopupMenu() && onClick) onClick(); }
    };

    void follow() override;
    void status (juce::String&) override;
    void footer (juce::String& left, juce::String& right) override;
    void readKept();
    void putKept();
    void newBrood();
    void stir();
    void browse (int beetle);
    void feed (int beetle, const juce::File&);
    void writeMidi();
    void renderLoop();
    juce::uint64 soundHash() const;
    void say (const juce::String& t) { msg = t; msgTicks = 60; repaint(); }

    DeathwatchProcessor& typed;
    dw::Saved kept;
    std::string keptText { "?" };
    DeathwatchWoods woods;
    DeathwatchTimber timber;
    DeathwatchSigilPad pad;
    std::array<std::unique_ptr<DeathwatchRow>, dw::kBeetles> rows;
    std::array<sk::rite::wide::Label, 3> heads { sk::rite::wide::Label { "Time" }, sk::rite::wide::Label { "Phrase" }, sk::rite::wide::Label { "Omen" } };
    sk::rite::wide::Field* tempo = nullptr;
    sk::rite::DragSet midiChip;
    LoopChip loopChip;
    std::shared_ptr<Out> out = std::make_shared<Out>();
    std::unique_ptr<juce::FileChooser> chooser;
    juce::uint64 midiHash = 0;
    int msgTicks = 0, ticks = 0, renderNo = 0;
    juce::String msg;
    sk::render::Renderer renderer;    // last: it stops before anything it uses goes away
};
