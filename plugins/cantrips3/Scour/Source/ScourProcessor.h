#pragma once

#include "SkProcessor.h"
#include "ScourDsp.h"

struct ScourTraits
{
    using Dsp  = scr::Dsp;
    using View = scr::Dsp::View;
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can drive the Removes, the Ghosts and Morph
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence
    static constexpr bool kAllLayouts = true;      // mono, stereo, quad, 5.0, 5.1, 7.1 by type: the Ghosts can go out on the track's channels 3 and 4
    static constexpr int kNumParams = scr::kNumParams;
    static constexpr bool hasMemory = false;       // the noise prints are the engine's extra state (saved with the session)
    static constexpr int kCeilingParam = scr::pOutput;   // the output level stays when a preset is chosen
    static constexpr int kKeepParam = scr::pNzLearn;     // a preset never starts or stops LEARN
    static constexpr int kLinkKeepFirst = scr::pChain, kLinkKeepLast = scr::pChain;   // Puppeteer never moves your own order
    // the order sets the latency: the host hears the right one before audio runs, and again when you drop a module somewhere else
    static constexpr bool kLatencyFromParams = true;
    static int latencyFor (const float* v, double sr) { return scr::latencyOf (scr::chainOf ((int) std::lround (v[scr::pOrder]), (int) std::lround (v[scr::pChain])), sr); }
    static const sk::ParamInfo* params() { return scr::kParams; }
    static const std::vector<sk::Preset>& presets() { return scr::presets(); }
    static const char* name() { return "Scour"; }
    static double tailSeconds() { return 0.1; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return scr::help (i); }
};

using ScourProcessor = sk::SkProcessor<ScourTraits>;
