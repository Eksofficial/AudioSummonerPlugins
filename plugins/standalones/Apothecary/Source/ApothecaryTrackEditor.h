#pragma once
// Apothecary - the window: a mode picker (the first time an instance opens), the Track editor, and the host that swaps between them
// and the existing bus editor. Everything reads the processor's public API only.

#include "ApothecaryEditor.h"

namespace apui
{
// The first thing a new instance shows: bus or track. Also what the MODE button comes back to.
class ModePicker : public juce::Component
{
public:
    static constexpr int designW = 700, designH = 360;
    ModePicker (int currentMode, std::function<void (int)> choose) : current (currentMode), onChoose (std::move (choose)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics& g) override;
    void mouseMove (const juce::MouseEvent& e) override { const int h = cardAt (e.position); if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { const int c = cardAt (e.position); if (c >= 0 && onChoose) onChoose (c == 0 ? ApothecaryAudioProcessor::modeBus : ApothecaryAudioProcessor::modeTrack); }
private:
    static juce::Rectangle<float> card (int i) { return { 30.0f + 330.0f * (float) i, 120.0f, 310.0f, 190.0f }; }
    int cardAt (juce::Point<float> p) const { for (int i = 0; i < 2; ++i) if (card (i).contains (p)) return i; return -1; }
    int current, hover = -1;
    std::function<void (int)> onChoose;
};
}

//==============================================================================
class ApTrackEditor : public juce::Component, private juce::Timer, private grimoire::Listener
{
public:
    static constexpr int designW = 940, designH = 600;
    ApTrackEditor (ApothecaryAudioProcessor&, std::function<void()> onMode);
    ~ApTrackEditor() override;
    bool keyPressed (const juce::KeyPress& k) override { return undo.key (k); }
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void styleChanged() override { repaint(); }
    ApMini& mini (int p, const juce::String& label, const juce::Colour& acc);
    void paintDoctor (juce::Graphics&, juce::Rectangle<float>);
    void paintBalance (juce::Graphics&, juce::Rectangle<float>);
    void paintLive (juce::Graphics&, juce::Rectangle<float>);

    ApothecaryAudioProcessor& proc;
    sk::help::TooltipWindow tooltips { this, 650 };
    apo::trk::Snapshot heard;
    apo::trk::Engine::View live;
    juce::Rectangle<float> doctorR, balanceR, cleanR, toneR, dynR, outR, liveR;

    ApChoice roleMenu;
    FabSwitch sBypass, sHold;
    ApButton setButton { "LISTEN AND SET" }, forgetButton { "FORGET" };
    juce::TextButton modeButton { "MODE" }, licenseButton { "ENTER KEY" };
    sk::extra::ArrowButton undoButton { false, [] { return apui::accent(); }, [] { return fab::pillOff; } };
    sk::extra::ArrowButton redoButton { true,  [] { return apui::accent(); }, [] { return fab::pillOff; } };
    sk::extra::UndoTracker undo;
    sk::help::Button helpButton;
    grimoire::ScopedListener styleListener { *this };
    ApTip tipBalance;

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::vector<std::unique_ptr<ApMini>> minis;
    std::vector<std::unique_ptr<SliderAtt>> sliderAtts;
    std::vector<std::unique_ptr<ButtonAtt>> buttonAtts;
    std::array<ApMini*, apo::trk::kNumTrackParams> m {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ApTrackEditor)
};

//==============================================================================
// The plugin window. It shows the mode picker, the bus editor or the Track editor and scales whichever it shows to the window.
class ApothecaryWindow : public juce::AudioProcessorEditor
{
public:
    explicit ApothecaryWindow (ApothecaryAudioProcessor&);
    void resized() override;
private:
    void build();
    void goToPicker();
    ApothecaryAudioProcessor& proc;
    std::unique_ptr<juce::Component> content;
    int dw = 1, dh = 1;
    bool ready = false;
};
