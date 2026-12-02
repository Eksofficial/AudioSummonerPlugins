#pragma once
// Apothecary - the plugin window: scales the bus editor to the window. (Track mode and the mode picker were removed in 1.7.0.)

#include "ApothecaryEditor.h"

class ApothecaryWindow : public juce::AudioProcessorEditor
{
public:
    explicit ApothecaryWindow (ApothecaryAudioProcessor&);
    void resized() override;
private:
    ApothecaryAudioProcessor& proc;
    std::unique_ptr<ApothecaryAudioProcessorEditor> content;
    int dw = ApothecaryAudioProcessorEditor::designW, dh = ApothecaryAudioProcessorEditor::designH;
    bool ready = false;
};
