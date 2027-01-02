#pragma once

#include "SkProcessor.h"
#include "SkPairMulti.h"
#include "LiturgyDsp.h"

struct LiturgyTraits
{
    using Dsp  = sk::PairMulti<ltg::Dsp>;   // surround: one engine per channel pair (SkPairMulti.h)
    using View = ltg::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kNumParams = ltg::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::liturgy;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = ltg::pCeiling;
    static constexpr int kKeepParam = ltg::pDelta;   // presets leave Delta Solo alone
    // a session saved before 1.20 has no Singer: it opens with the original one, whatever preset this instance had before
    static void upgradeState (juce::ValueTree& state)
    {
        // ... and one saved before 1.22 opens with the wavetable voice, the note scales and the finishing tools off
        for (int i = ltg::pSinger; i < ltg::kNumParams; ++i)
        {
            const char* id = ltg::kParams[i].id;
            if (state.getChildWithProperty ("id", id).isValid()) continue;
            juce::ValueTree p ("PARAM");
            p.setProperty ("id", id, nullptr); p.setProperty ("value", (double) ltg::kParams[i].def, nullptr);
            state.appendChild (p, nullptr);
        }
    }
    static const sk::ParamInfo* params() { return ltg::kParams; }
    static const std::vector<sk::Preset>& presets() { return ltg::presets(); }
    static const char* name() { return "Liturgy"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return ltg::help (i); }
};

using LiturgyProcessor = sk::SkProcessor<LiturgyTraits>;
