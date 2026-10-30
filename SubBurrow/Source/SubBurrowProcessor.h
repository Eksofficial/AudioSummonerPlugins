#pragma once

#include "SkProcessor.h"
#include "SubBurrowDsp.h"

struct Traits
{
    using Dsp  = sbr::Dsp;
    using View = sbr::Dsp::View;
    static constexpr int kNumParams = sbr::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = sbr::pCeiling;
    static const sk::ParamInfo* params() { return sbr::specs; }
    static const std::vector<sk::Preset>& presets() { return sbr::presets(); }
    static const char* name() { return sbr::name(); }
    static double tailSeconds() { return sbr::tailSeconds(); }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase& p);
};

class SubBurrowProcessor : public sk::SkProcessor<Traits>
{
public:
    SubBurrowProcessor() = default;
    ~SubBurrowProcessor() override = default;

    juce::AudioProcessorEditor* createEditor() override { return Traits::createEditor (*this); }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SubBurrowProcessor)
};
