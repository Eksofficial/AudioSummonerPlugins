#pragma once

#include "SkProcessor.h"
#include "SiegecraftDsp.h"

struct SiegecraftTraits
{
    using Dsp  = sgc::Dsp;
    using View = sgc::Dsp::View;
    static constexpr int kNumParams = sgc::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::siegecraft;
    static constexpr bool hasMemory = true;   // your sounds are saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kCeilingParam = sgc::pCeiling;
    static constexpr int kKeepParam = sgc::pFollow;   // presets leave Follow Timeline as it is
    // 2.18.0: a factory preset leaves Build From Input as you set it, unless it is about it ("Loaded Sounds Only")
    static bool factoryKeeps (int preset, int i) { return i == sgc::pFromInput && ! sgc::presetNames (preset, sgc::pFromInput); }
    static const sk::ParamInfo* params() { return sgc::kParams; }
    static const std::vector<sk::Preset>& presets() { return sgc::presets(); }
    static const char* name() { return "Siegecraft"; }
    static double tailSeconds() { return 10.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return sgc::help (i); }
};

// 2.18.0: presets leave your Ceiling alone, but one that is about it ("Safe Ceiling") does set it (it never did). The next preset
// gives your own Ceiling back, unless you have moved it since.
class SiegecraftProcessor : public sk::SkProcessor<SiegecraftTraits>
{
public:
    void applyPreset (int index) override
    {
        using Base = sk::SkProcessor<SiegecraftTraits>;
        if (! juce::isPositiveAndBelow (index, numPresets())) return;
        Base::applyPreset (index);
        auto* c = apvts.getParameter (sgc::kParams[sgc::pCeiling].id);
        if (c == nullptr) return;
        auto set = [c] (float v) { c->beginChangeGesture(); c->setValueNotifyingHost (v); c->endChangeGesture(); };
        if (lent >= 0.0f && std::abs (c->getValue() - lent) < 1.0e-6f) set (own);   // (still as the last preset left it)
        lent = -1.0f;
        float db = 0.0f;
        if (index < numFactoryPresets() && sgc::presetNames (index, sgc::pCeiling, &db))
        {
            own = c->getValue();
            lent = c->convertTo0to1 (db);
            set (lent);
        }
    }

private:
    float own = 0.0f, lent = -1.0f;   // your Ceiling, and the one a preset put in its place (-1: none)
};
