#pragma once

#include "SkProcessor.h"
#include "BlinkstepDsp.h"

struct BlinkstepTraits
{
    using Dsp  = bks::Dsp;
    using View = bks::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence
    static constexpr int kNumParams = bks::kNumParams;
    static constexpr bool hasMemory = true;        // the sound the takes are rendered from is saved with the session
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can modulate it
    static constexpr bool kMidiInput = true;       // a held note is GLITCH held down
    static constexpr int kCeilingParam = bks::pCeiling;
    static constexpr int kKeepFirst = bks::pTakeSet, kKeepLast = bks::pMono;   // presets leave the export settings alone
    static const sk::ParamInfo* params() { return bks::kParams; }
    static const std::vector<sk::Preset>& presets() { return bks::presets(); }
    static const char* name() { return "Blinkstep"; }
    static double tailSeconds() { return 4.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return bks::help (i); }

    // A session from before 0.7.0 has none of today's settings: it opens on the default preset, with its kept sound and seed.
    static void upgradeState (juce::ValueTree& tree)
    {
        if (! tree.getChildWithProperty ("id", "damage").isValid())
        {
            tree.setProperty ("preset", 0, nullptr);
            tree.removeProperty ("userPreset", nullptr);
        }
    }
};

using BlinkstepProcessor = sk::SkProcessor<BlinkstepTraits>;
