#pragma once

#include "SkProcessor.h"
#include "RevenantDsp.h"

struct RevenantTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = rev::Dsp;
    using View = rev::Dsp::View;
    static constexpr int kNumParams = rev::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::revenant;
    static constexpr bool hasMemory = true;   // the sound you render is saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return rev::kParams; }
    static const std::vector<sk::Preset>& presets() { return rev::presets(); }
    static const char* name() { return "Revenant"; }
    static double tailSeconds() { return 0.5; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return rev::help (i); }

    // A project from before 2.9.0 counts its preset in the old list of 25 (only the name shown hangs on it: every setting is saved)
    static void upgradeState (juce::ValueTree& tree)
    {
        if ((int) tree.getProperty ("presetList", 1) >= rev::kPresetList) return;
        tree.setProperty ("preset", rev::presetFromList1 ((int) tree.getProperty ("preset", 0)), nullptr);
        tree.setProperty ("presetList", rev::kPresetList, nullptr);
    }
};

class RevenantProcessor : public sk::SkProcessor<RevenantTraits>
{
public:
    RevenantProcessor() { apvts.state.setProperty ("presetList", rev::kPresetList, nullptr); }   // saved with the project
};
