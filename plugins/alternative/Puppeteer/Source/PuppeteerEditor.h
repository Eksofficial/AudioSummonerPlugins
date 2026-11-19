#pragma once

#include "PuppeteerProcessor.h"
#include "SkUI.h"

namespace pptui { class SourceGrid; class LinkedPanel; class ThreadList; class SourceCard; class MacroPad; class Picker; class ThreadMenu; }

//==============================================================================
// The plate (860 x 212): a dark puppet stage. The 25 sources stand on the left, the linked plugins on the right,
// and gold threads run from the chosen source to every plugin it moves.
class PuppeteerMap : public sk::ui::MapBase
{
public:
    explicit PuppeteerMap (PuppeteerProcessor& p) : MapBase (p), typed (p) {}
    void paint (juce::Graphics& g) override;
    std::function<void()> onTick;   // the editor repaints the live parts at the map's rate
private:
    void tick() override;
    PuppeteerProcessor& typed;
};

//==============================================================================
// Grand Hand: the plate, three cards (THE HANDS: eight macros; THE THREADS: where the chosen source goes;
// THE EARS: the follower and the hit detector) and a big card with the chosen source's settings.
class PuppeteerEditor : public sk::ui::Editor
{
public:
    explicit PuppeteerEditor (PuppeteerProcessor& p);
    ~PuppeteerEditor() override;

    void select (int source);
    // the binding picker over the window: a source to a parameter (ear < 0) or a Listen slot to a signal (ear 0..3)
    void openPicker (int source, uint64_t target, int ear);
    void closePicker();
    // a thread's own menu (remove, full, inverted, reset), laid over the window where you right-clicked
    void openThreadMenu (int thread, juce::Component* from, juce::Point<float> at);
    void closeThreadMenu();
    int selected() const { return sel; }

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openExtras();

    PuppeteerProcessor& typed;
    PuppeteerMap map;
    pptui::SourceGrid* grid = nullptr;
    pptui::LinkedPanel* panel = nullptr;
    pptui::ThreadList* threads = nullptr;
    pptui::SourceCard* card = nullptr;
    pptui::MacroPad* macros = nullptr;
    juce::Component* gear = nullptr;
    int sel = 0, lastThreads = -1, artTick = 0;
    bool wasLearning = false;
    std::unique_ptr<pptui::Picker> picker;
    std::unique_ptr<pptui::ThreadMenu> menu;
};
