#pragma once

#include "CovenProcessor.h"
#include "SkUI.h"
#include "SkRender.h"
#include <array>
#include <memory>
#include <vector>

//==============================================================================
// The Role list on the plate: the layers' roles in two columns of coloured names (the role colours of the stack picture), the Master apart under them.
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
// THE STACK picture with the verdict under it (middle); on the right THE MASTER as a layer sees it, or CAPTURE on the Master itself, and the mud meter.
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
    void capture() { proc.sendCommand (cov::Dsp::cmdCapture); }
    void setUpChip (sk::render::DragChip& c);          // the drag chip shows this window's bounce (the plate's own, or the gear's on a layer)
    void dressCapture (sk::ui::TextButton& b, sk::render::DragChip& c);   // their words for the state the capture is in
    bool isMaster() const { return juce::roundToInt (param (cov::pRole)) == cov::rMaster; }

private:
    void tick() override;
    void paintStack (juce::Graphics& g, juce::Rectangle<float> r);
    void paintLegend (juce::Graphics& g, juce::Rectangle<float> r);
    void paintVerdict (juce::Graphics& g);
    void paintRight (juce::Graphics& g);
    void paintMasterSeen (juce::Graphics& g);
    void paintCapture (juce::Graphics& g);
    void layoutFor (bool master);
    void applyFix (int line);
    void takeBounce();

    CovenProcessor& typed;
    cov::View view {};
    bool haveView = false;
    cov::VerdictKeeper keeper;
    cov::Verdict verdict;
    float topDb = -20.0f;                    // the picture's top (follows the loudest band, slowly)

    std::vector<std::unique_ptr<sk::ui::TextButton>> fixButtons;
    sk::ui::TextButton captureBtn { "CAPTURE" }, clearBtn { "CLEAR" }, relearnBtn { "RELEARN" }, resetBtn { "RESET" };
    sk::render::DragChip chip;
    juce::File bounceFile;
    int prevCapState = 0, bounceNo = 0;
    float bounceSeconds = 0.0f;
    int shownMaster = -1;                    // which of the two right sides stands (-1 = not laid out yet)
};

//==============================================================================
// The gear in the plate's corner: the commands, and Capture for a single layer.
class CovenGear : public juce::Button
{
public:
    CovenGear() : juce::Button ("More") { setTooltip ("Reset the analysis, relearn the alignment, capture this layer."); }
    void paintButton (juce::Graphics& g, bool over, bool down) override;
};

//==============================================================================
// The Master's listen key: held down, every layer of the group plays raw at the loudness the stack has now.
class CovenListenKey : public sk::ui::TextButton
{
public:
    explicit CovenListenKey (CovenProcessor& p);
    ~CovenListenKey() override { hold (false); }
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void visibilityChanged() override { if (! isShowing()) hold (false); }

private:
    void hold (bool on);
    CovenProcessor& typed;
    bool held = false;
};

// The big figure on the Match card and the line that says where it stands.
class CovenMatchFigure : public juce::Component, private juce::Timer
{
public:
    CovenMatchFigure (const CovenMap& m, sk::SkProcessorBase& p) : map (m), proc (p) { setInterceptsMouseClicks (false, false); startTimerHz (10); }
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override { if (isShowing()) repaint(); }
    const CovenMap& map;
    sk::SkProcessorBase& proc;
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
    sk::ui::ChoiceGrid* scHolds = nullptr;
    sk::ui::Row* throughRow = nullptr;
    int page = 0;                            // 0 = a layer's six cards, 1 = the Master's three
    sk::ui::GearPopup popup;                 // (last: it closes before the map it speaks to)
};
