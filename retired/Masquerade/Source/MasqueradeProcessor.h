#pragma once

#include "SkProcessor.h"
#include "MasqueradeDsp.h"

struct MasqueradeTraits
{
    using Dsp  = mum::Dsp;
    using View = mum::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kNumParams = mum::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::masquerade;
    static constexpr bool hasMemory = true;   // your line (slot 0) and the takes (1..16) are saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = mum::pCeiling;
    static constexpr int kKeepFirst = mum::pLiveTake, kKeepLast = mum::pEmHostile;   // presets leave Live Take, Mode, Pitch Steadiness, Glide, Pitch Tracking, Sibilance, Plosives and the mood alone
    static const sk::ParamInfo* params() { return mum::kParams; }
    static const std::vector<sk::Preset>& presets() { return mum::presets(); }
    static const char* name() { return "Masquerade"; }
    static double tailSeconds() { return 0.1; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return mum::help (i); }
};

using MasqueradeProcessor = sk::SkProcessor<MasqueradeTraits>;
