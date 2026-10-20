#pragma once

#include "PluginProcessor.h"

class QuickSolo71AudioProcessorEditor : public juce::AudioProcessorEditor,
                                        private juce::Timer
{
public:
    explicit QuickSolo71AudioProcessorEditor (QuickSolo71AudioProcessor&);
    ~QuickSolo71AudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void timerCallback() override { repaint(); }

    juce::Rectangle<float> buttonBounds (int ch) const;
    juce::Rectangle<float> clearBounds() const;
    juce::Rectangle<float> modeBounds() const;

    QuickSolo71AudioProcessor& proc;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (QuickSolo71AudioProcessorEditor)
};
