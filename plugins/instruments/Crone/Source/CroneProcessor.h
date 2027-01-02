#pragma once

#include "SkProcessor.h"
#include "CroneKit.h"

struct CroneTraits
{
    static constexpr bool kSanitizeInput = true;   // an engine that gives a NaN is restarted (SkProcessor.h)
    using Dsp  = crone::Dsp;
    using View = crone::Dsp::View;
    static constexpr bool isInstrument = true;     // MIDI in (SkInstrument.h)
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can move any control
    static constexpr int kNumParams = crone::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = -1;
    // two machines in one: each has its own controls and presets (SkProcessor.h "two sides"); presets leave Run alone
    static constexpr int kSideParam = crone::pMachine;
    static constexpr int kKeepParam = crone::tRun;
    static int paramSide (int i) { return crone::paramSide (i); }
    static int presetSide (int i) { return crone::presetSide (i); }
    static const sk::ParamInfo* params() { return crone::kParams; }
    static const std::vector<sk::Preset>& presets() { return crone::presets(); }
    static void presetPattern (int i, sk::steps::Pattern& p) { crone::presetPattern (i, p); }   // a preset brings its tune
    static const char* name() { return "Crone"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return crone::help (i); }
};

using CroneProcessor = sk::SkProcessor<CroneTraits>;
