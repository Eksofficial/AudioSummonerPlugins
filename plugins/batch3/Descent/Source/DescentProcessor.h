#pragma once

#include "SkProcessor.h"
#include "DescentDsp.h"

struct DescentTraits
{
    using Dsp  = dsc::Dsp;
    using View = dsc::Dsp::View;
    static constexpr int kNumParams = dsc::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = dsc::pCeiling;
    static const sk::ParamInfo* params() { return dsc::kParams; }
    static const std::vector<sk::Preset>& presets() { return dsc::presets(); }
    static const char* name() { return "Descent"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return dsc::help (i); }
};

// The processor tells the engine when the host renders offline (a bounce
// never gets a curse; Descent 2.0). Everything else is the kit's.
class DescentProcessor : public sk::SkProcessor<DescentTraits>
{
public:
    using Base = sk::SkProcessor<DescentTraits>;
    using Base::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override
    {
        dsc::offlineHint() = isNonRealtime();
        Base::processBlock (buffer, midi);
    }
};
