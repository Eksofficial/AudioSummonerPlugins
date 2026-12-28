#pragma once

#include "SkProcessor.h"
#include "DeathwatchDsp.h"

struct DeathwatchTraits
{
    static constexpr bool kSanitizeInput = true;   // an engine that gives a NaN is restarted (SkProcessor.h)
    using Dsp  = dw::Dsp;
    using View = dw::Dsp::View;
    static constexpr bool isInstrument = true;     // MIDI in (SkInstrument.h)
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can move any control
    static constexpr int kNumParams = dw::kNumParams;
    static constexpr bool hasMemory = true;        // one recording a beetle
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return dw::kParams; }
    static const std::vector<sk::Preset>& presets() { return dw::presets(); }
    static const char* name() { return "Deathwatch"; }
    static double tailSeconds() { return 6.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return dw::help (i); }
};

using DeathwatchProcessor = sk::SkProcessor<DeathwatchTraits>;
