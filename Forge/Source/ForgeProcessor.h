#pragma once

#include "SkProcessor.h"
#include "ForgeDsp.h"

namespace frg
{
    struct Traits
    {
        using Dsp  = frg::Dsp;
        using View = frg::Dsp::View;
        static constexpr int kNumParams = frg::kNumParams;
        static constexpr bool hasMemory = false;
        static constexpr int kCeilingParam = frg::pCeiling;
        static const sk::ParamInfo* params() { return frg::specs; }
        static const std::vector<sk::Preset>& presets() { return frg::presets(); }
        static const char* name() { return frg::name(); }
        static double tailSeconds() { return frg::tailSeconds(); }
        static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase& p);
    };
}

class ForgeProcessor : public sk::SkProcessor<frg::Traits>
{
public:
    ForgeProcessor() = default;
    ~ForgeProcessor() override = default;

    juce::AudioProcessorEditor* createEditor() override { return frg::Traits::createEditor (*this); }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ForgeProcessor)
};
