#pragma once

#include "SkProcessor.h"
#include "ReaverModes.h"

struct ReaverTraits
{
    using Dsp  = rvm::Dsp;
    using View = rvm::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kNumParams = rvm::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::reaver;   // (a Castbound key opens it too: sk::lic::unlocks)
    static constexpr bool hasMemory = true;        // the sound of the spell is saved with the session
    static constexpr bool kClearMemory = true;     // a session from before 2.5.0 has none
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = rvr::pCeiling;
    static constexpr int kKeepParam = rvm::sp::pCeiling;
    // two modes in one plugin (SkProcessor.h, TwoSides)
    static constexpr int kSideParam = rvm::pMode;
    static int paramSide (int i) { return rvm::paramSide (i); }
    static int presetSide (int i) { return rvm::presetSide (i); }
    // Castbound's user presets can be brought in
    static const char* importsFrom() { return "Castbound"; }
    static const char* importId (const char* id) { return rvm::castboundId (id); }
    // a session from before 2.5.0 opens in Swing, whatever this copy was doing
    static void upgradeState (juce::ValueTree& tree)
    {
        if (tree.getChildWithProperty ("id", "mode").isValid()) return;
        for (int i = rvm::pMode; i < rvm::kNumParams; ++i)
            tree.appendChild (juce::ValueTree ("PARAM", { { "id", params()[i].id }, { "value", params()[i].def } }), nullptr);
    }
    static const sk::ParamInfo* params() { return rvm::params(); }
    static const std::vector<sk::Preset>& presets() { return rvm::presets(); }
    static const char* name() { return "Reaver"; }
    static double tailSeconds() { return 20.0; }   // (a spell rings on; one number for both modes, because hosts ask once)
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return rvm::help (i); }
};

using ReaverProcessor = sk::SkProcessor<ReaverTraits>;
