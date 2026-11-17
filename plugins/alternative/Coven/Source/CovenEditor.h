#pragma once

#include "CovenProcessor.h"
#include "SkUI.h"
#include "SkRender.h"
#include <array>
#include <memory>
#include <vector>

//==============================================================================
// The Role list on the plate: two columns of coloured names (the role colours of the stack picture).
class CovenRoleGrid : public juce::Component, public juce::SettableTooltipClient,
                      private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
{
public:
    explicit CovenRoleGrid (sk::SkProcessorBase& p);
    ~CovenRoleGrid() override;
    void paint (juce::Graphics& g) override;
    void mouseMove (const juce::MouseEvent& e) override { setHover (indexAt (e.getPosition())); }
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
    void mouseDown (const juce::MouseEvent& e) override;

private:
    static constexpr int kCols = 2;
    juce::Rectangle<int> cell (int i) const;
    int indexAt (juce::Point<int> p) const;
    void setHover (int i) { if (i != hover) { hover = i; repaint(); } }
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override { repaint(); }

    sk::SkProcessorBase& proc;
    int hover = -1;
};

//==============================================================================
// The plate (860 x 212): ROLE, GROUP, LINK (left; the lists are the editor's own components on top of this one),
// THE STACK picture with the verdict under it (middle), CAPTURE and the mud meter (right).
class CovenMap : public sk::ui::MapBase
{
public:
    explicit CovenMap (CovenProcessor& p);
    ~CovenMap() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

    const cov::View& currentView() const { return view; }
    bool hasView() const { return haveView; }
    const cov::Verdict& currentVerdict() const { return verdict; }
    void clearCapture();
    void resetAnalysis() { proc.sendCommand (cov::Dsp::cmdResetAnalysis); }
    void relearnAlign() { proc.sendCommand (cov::Dsp::cmdRelearnAlign); }

private:
    void tick() override;
    void paintStack (juce::Graphics& g, juce::Rectangle<float> r);
    void paintLegend (juce::Graphics& g, juce::Rectangle<float> r);
    void paintVerdict (juce::Graphics& g);
    void paintRight (juce::Graphics& g);
    void applyFix (int line);
    void takeBounce();

    CovenProcessor& typed;
    cov::View view {};
    bool haveView = false;
    cov::VerdictKeeper keeper;
    cov::Verdict verdict;
    float topDb = -20.0f;                    // the picture's top (follows the loudest band, slowly)

    std::vector<std::unique_ptr<sk::ui::TextButton>> fixButtons;
    sk::ui::TextButton captureBtn { "CAPTURE" }, clearBtn { "CLEAR" }, relearnBtn { "RELEARN ALIGN" }, resetBtn { "RESET" };
    sk::render::DragChip chip;
    juce::File bounceFile;
    int prevCapState = 0, bounceNo = 0;
    float bounceSeconds = 0.0f;
};

//==============================================================================
// The gear in the plate's corner: the commands and Carve Speed.
class CovenGear : public juce::Button
{
public:
    CovenGear() : juce::Button ("More") { setTooltip ("Reset the analysis, relearn the alignment, clear the capture, the carve speed."); }
    void paintButton (juce::Graphics& g, bool over, bool down) override;
};

//==============================================================================
class CovenEditor : public sk::ui::Editor
{
public:
    explicit CovenEditor (CovenProcessor& p);
    static void fixAllInstances();

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openSettings();

    CovenMap map;
    CovenGear* gear = nullptr;
    sk::ui::Knob* lowCutDial = nullptr;
    sk::ui::Knob* shiftDial = nullptr;
    sk::ui::Knob* shapeDial = nullptr;
    sk::ui::Row* rangeRow = nullptr;
};
