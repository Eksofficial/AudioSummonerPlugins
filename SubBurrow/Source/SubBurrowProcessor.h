#pragma once

#include "SkProcessor.h"
#include "SubBurrowDsp.h"

class SubBurrowProcessor : public sk::Processor<sbr::Dsp>
{
public:
    SubBurrowProcessor() : sk::Processor<sbr::Dsp> (sbr::specs, sbr::kNumParams, sbr::presets, sbr::numPresets, sbr::presetNames) {}
    ~SubBurrowProcessor() override = default;

    const juce::String getName() const override { return "SubBurrow"; }
    juce::AudioProcessorEditor* createEditor() override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SubBurrowProcessor)
};
