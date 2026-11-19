#pragma once

#include "SkProcessor.h"
#include "LiturgyDsp.h"

struct LiturgyTraits
{
    using Dsp  = ltg::Dsp;
    using View = ltg::Dsp::View;
    static constexpr int kNumParams = ltg::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::liturgy;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = ltg::pCeiling;
    static constexpr int kKeepParam = ltg::pDelta;   // presets leave Delta Solo alone
    static const sk::ParamInfo* params() { return ltg::kParams; }
    static const std::vector<sk::Preset>& presets() { return ltg::presets(); }
    static const char* name() { return "Liturgy"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return ltg::help (i); }
};

using LiturgyProcessor = sk::SkProcessor<LiturgyTraits>;
