#pragma once

#include "SkProcessor.h"
#include "ReachDsp.h"

struct ReachTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = rch::Dsp;
    using View = rch::Dsp::View;
    static constexpr int kNumParams = rch::kNumParams;
    static constexpr bool hasMemory = true;   // the voice you load is saved with the session (for the exports)
    static constexpr bool kLink = true;       // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = -1;
    static constexpr bool kLatencyFromParams = true;   // (each machine has its own: the host has the right one from the moment a session loads)
    static int latencyFor (const float* p, double sr) { return rch::latencyOf (p, sr); }
    static constexpr int kLinkKeepFirst = rch::pMachine, kLinkKeepLast = rch::pMachine;   // (a change of machine changes the latency: Puppeteer leaves it alone)
    // a session saved before 2.0 has no machine: it opens on Pixel, whatever this instance played before
    static void upgradeState (juce::ValueTree& state)
    {
        for (int i = rch::pMachine; i < rch::kNumParams; ++i)
        {
            const auto& q = rch::kParams[i];
            if (state.getChildWithProperty ("id", q.id).isValid()) continue;
            juce::ValueTree p ("PARAM");
            p.setProperty ("id", q.id, nullptr); p.setProperty ("value", q.def, nullptr);
            state.appendChild (p, nullptr);
        }
    }
    static const sk::ParamInfo* params() { return rch::kParams; }
    static const std::vector<sk::Preset>& presets() { return rch::presets(); }
    static const char* name() { return "Reach"; }
    static double tailSeconds() { return 2.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return rch::help (i); }
};

using ReachProcessor = sk::SkProcessor<ReachTraits>;
