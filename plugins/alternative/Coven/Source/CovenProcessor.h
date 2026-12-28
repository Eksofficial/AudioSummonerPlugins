#pragma once

#include "SkProcessor.h"
#include "CovenDsp.h"

// The engine has sidechain() and setPlayhead(): the kit gives the plugin an optional
// "Sidechain" input bus (mono / stereo) and the host's timeline position.
struct CovenTraits
{
    using Dsp  = cov::Dsp;
    using View = cov::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kNumParams = cov::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::coven;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = -1;
    static constexpr int kKeepFirst = cov::pGroup, kKeepLast = cov::pScHolds;   // presets leave Group, Link, Sidechain Holds alone
    static const sk::ParamInfo* params() { return cov::kParams; }
    static const std::vector<sk::Preset>& presets() { return cov::presets(); }
    static const char* name() { return "Coven"; }
    static double tailSeconds() { return 0.05; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return cov::help (i); }

    // A session or preset file from before 1.12 has no Match: its Master stays as it was, Match and Glue off.
    static void upgradeState (juce::ValueTree& tree)
    {
        if (tree.getChildWithProperty ("id", cov::kParams[cov::pMatch].id).isValid()) return;
        // only an old Master keeps its sound this way: a layer may still become a Master, and then starts like a new one
        const auto role = tree.getChildWithProperty ("id", cov::kParams[cov::pRole].id);
        const bool wasMaster = role.isValid() && juce::roundToInt ((float) role.getProperty ("value")) == cov::rMaster;
        for (const int i : { (int) cov::pMatch, (int) cov::pGlue })
        {
            juce::ValueTree c ("PARAM");
            c.setProperty ("id", cov::kParams[i].id, nullptr); c.setProperty ("value", wasMaster ? 0.0 : (double) cov::kParams[i].def, nullptr);
            tree.appendChild (c, nullptr);
        }
    }
    static void upgradePreset (const juce::XmlElement& xml, float* v)
    {
        for (auto* e : xml.getChildWithTagNameIterator ("Param")) if (e->getStringAttribute ("id") == cov::kParams[cov::pMatch].id) return;
        if (juce::roundToInt (v[cov::pRole]) == cov::rMaster) v[cov::pMatch] = v[cov::pGlue] = 0.0f;
    }
};

using CovenProcessor = sk::SkProcessor<CovenTraits>;
