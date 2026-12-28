#pragma once

#include "PuppeteerProcessor.h"
#include "SkUI.h"

namespace pptui { class Page; class Picker; class ThreadMenu; }

//==============================================================================
// Puppeteer 2: one page that reads 1, 2, 3. Left: pick what moves (the 25 sources, with the picked one's own settings under them). Right: pick what it
// moves ("Connect a knob", or a list by name) and set how far, one line for each connection.
class PuppeteerEditor : public sk::ui::Editor
{
public:
    explicit PuppeteerEditor (PuppeteerProcessor& p);
    ~PuppeteerEditor() override;

    void select (int source);
    // the list of knobs over the window: for a source (ear < 0), or the signals for a Listen (ear 0..3)
    void openPicker (int source, uint64_t target, int ear);
    // a connection's own menu, laid over the window where you clicked
    void openThreadMenu (int thread, juce::Component* from, juce::Point<float> at);
    int selected() const { return sel; }

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openExtras();

    PuppeteerProcessor& typed;
    std::unique_ptr<pptui::Page> page;
    int sel = 0;
    std::unique_ptr<pptui::Picker> picker;
    std::unique_ptr<pptui::ThreadMenu> menu;
};
