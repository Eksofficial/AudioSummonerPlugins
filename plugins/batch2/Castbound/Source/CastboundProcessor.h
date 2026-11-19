#pragma once

#include "SkProcessor.h"
#include "CastboundDsp.h"

struct CastboundTraits
{
    using Dsp  = cbd::Dsp;
    using View = cbd::Dsp::View;
    static constexpr int kNumParams = cbd::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::castbound;
    static constexpr bool hasMemory = true;   // your sound is saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = cbd::pCeiling;
    static const sk::ParamInfo* params() { return cbd::kParams; }
    static const std::vector<sk::Preset>& presets() { return cbd::presets(); }
    static const char* name() { return "Castbound"; }
    static double tailSeconds() { return 20.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return cbd::help (i); }
};

using CastboundProcessor = sk::SkProcessor<CastboundTraits>;
