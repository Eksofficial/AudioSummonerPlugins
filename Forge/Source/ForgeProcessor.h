#pragma once

#include "SkProcessor.h"
#include "ForgeDsp.h"

namespace frg
{
    struct Traits
    {
        static constexpr int kNumParams = frg::kNumParams;
        static constexpr const sk::Param* kParams = frg::specs;
        using Dsp = frg::Dsp;
        static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase& p);
    };
}

class ForgeProcessor : public sk::Processor<frg::Dsp>
{
public:
    ForgeProcessor() : sk::Processor<frg::Dsp> (frg::specs, frg::kNumParams, frg::presets, frg::numPresets, frg::presetNames) {}
    ~ForgeProcessor() override = default;

    const juce::String getName() const override { return "Forge"; }
    juce::AudioProcessorEditor* createEditor() override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ForgeProcessor)
};
