#pragma once

#include "SkProcessor.h"
#include "PestilenceDsp.h"

struct PestilenceTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = pst::Dsp;
    using View = pst::Dsp::View;
    static constexpr bool isInstrument = true;   // MIDI in (SkInstrument.h): held notes run the swarm, notes 36 to 39 fire actions
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can move any control
    static constexpr int kNumParams = pst::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = -1;
    static constexpr int kKeepFirst = pst::pRun, kKeepLast = pst::pVariations;   // presets leave Run and the export settings alone
    static const sk::ParamInfo* params() { return pst::kParams; }
    static const std::vector<sk::Preset>& presets() { return pst::presets(); }
    static const char* name() { return "Pestilence"; }
    static double tailSeconds() { return 2.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return pst::help (i); }
};

using PestilenceProcessor = sk::SkProcessor<PestilenceTraits>;
