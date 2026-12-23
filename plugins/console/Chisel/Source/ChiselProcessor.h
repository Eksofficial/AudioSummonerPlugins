#pragma once

#include "SkProcessor.h"
#include "ChiselDsp.h"

struct ChiselTraits
{
    using Dsp  = rkn::Multi;
    using View = rkn::Multi::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr sk::lic::Product product = sk::lic::chisel;     // paid, 25 USD
    static constexpr int kNumParams = rkn::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can drive a node's gain, the threshold...
    static constexpr bool kBinaural = true;        // the monitor key: Binaural, Lo/Ro, Lt/Rt, Mono (virtual 7.1 on a stereo track)
    static constexpr int kCeilingParam = rkn::pCeiling;
    static const sk::ParamInfo* params() { return rkn::kParams; }
    static const std::vector<sk::Preset>& presets() { return rkn::presets(); }
    static const char* presetGroups() { return rkn::presetGroups(); }
    static const char* name() { return "Chisel"; }
    static const char* oldName() { return "Reckoner"; }   // its name until 1.28.0: sessions and user presets saved then still load (SkProcessor.h)
    static double tailSeconds() { return 0.5; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return rkn::help (i); }
};

using ChiselProcessor = sk::SkProcessor<ChiselTraits>;
