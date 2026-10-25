#pragma once

#include "UpmixProcessor.h"
#include "FabUI.h"
#include <memory>
#include <vector>

class Upmix71AudioProcessorEditor : public juce::AudioProcessorEditor,
                                    private juce::Timer,
                                    private grimoire::Listener
{
public:
    explicit Upmix71AudioProcessorEditor (Upmix71AudioProcessor&);
    ~Upmix71AudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void styleChanged() override;

    int speakerAt (juce::Point<float> p) const;          // -1 if none
    juce::Rectangle<float> clearSoloBounds() const;
    void drawSpeaker (juce::Graphics&, int ch, bool glowPass);

    Upmix71AudioProcessor& proc;

    FabKnob kCenter, kFront, kSide, kRear, kWidth, kLfe, kCeiling, kMaster;
    FabSwitch sMono;
    grimoire::StyleSwitch styleSwitch;
    FabPresetBar presetBar;
    grimoire::ScopedListener styleListener { *this };

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::vector<std::unique_ptr<SliderAtt>> sliderAtts;
    std::vector<std::unique_ptr<ButtonAtt>> buttonAtts;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Upmix71AudioProcessorEditor)
};
