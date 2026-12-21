#pragma once

#include "ScourProcessor.h"
#include "SkGameKit.h"
#include <vector>

// Scour's window (0.1.0, the console): the glass holds the spectrum (what comes in, what goes out, and what each spectral module takes,
// in its own colour, with the noise print and the hum's harmonics), with Morph, Order, Ghost Out | Noise Print, Learn, Freeze as cells.
// Under it a card for each module: Remove, Ghost, On, Keep and what it is doing. EXTRAS: each module's own settings.
// Drop a sound on the window: its spectrum becomes Denoise's print (Noise Print: Dropped).
class ScourConsole : public sk::con::Console, public juce::FileDragAndDropTarget
{
public:
    static constexpr int kW = 900, kH = 624;
    explicit ScourConsole (ScourProcessor& p);
    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    void drawSpectrum (juce::Graphics& g, juce::Rectangle<float> r);
    void drawStatus (juce::Graphics& g, juce::Rectangle<float> r, int module);
    void moduleCard (int module, int x);

    ScourProcessor& typed;
    scr::Dsp::View view {};
    bool haveView = false;
    std::vector<float> pendingPrint; double pendingSr = 0.0; int sendPos = -1;   // a dropped sound's print, sent to the engine a piece at a time
    juce::String msg; int msgTicks = 0;
};
