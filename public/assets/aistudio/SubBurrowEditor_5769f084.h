#pragma once

#include <JuceHeader.h>
#include "SubBurrowProcessor.h"
#include "SummonerKit/SkUI.h"

class SubBurrowAudioProcessorEditor  : public juce::AudioProcessorEditor
{
public:
    SubBurrowAudioProcessorEditor (SubBurrowAudioProcessor&);
    ~SubBurrowAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    SubBurrowAudioProcessor& audioProcessor;

    SkHeader header { "SUB-BURROW", "TECKEL'S EXCAVATOR" };
    SkLookAndFeel lookAndFeel;

    juce::Slider subWeightSlider;
    juce::Slider rumbleFreqSlider;
    juce::Slider scratchDensitySlider;
    juce::Slider scratchMixSlider;
    juce::Slider barkFormantSlider;
    juce::Slider barkSensSlider;
    juce::Slider grittinessSlider;
    juce::Slider outputGainSlider;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> subWeightAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> rumbleFreqAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> scratchDensityAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> scratchMixAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> barkFormantAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> barkSensAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> grittinessAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outputGainAttach;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SubBurrowAudioProcessorEditor)
};
