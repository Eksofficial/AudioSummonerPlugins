#pragma once

#include "SkProcessor.h"
#include "SlumberDsp.h"

struct SlumberTraits
{
    using Dsp  = slm::Dsp;
    using View = slm::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kNumParams = slm::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::slumber;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return slm::params(); }
    static const std::vector<sk::Preset>& presets() { return slm::presets(); }
    static const char* name() { return "Slumber"; }
    static double tailSeconds() { return 14.0; }   // the fog and the echo ring out (Freeze holds them until released)
    // Restless and Key are the player's: a factory preset leaves them alone, a preset of your own brings them back
    static bool factoryKeeps (int, int i) { return i == slm::pRestless || i == slm::pKey; }
    static constexpr int kLinkKeepFirst = slm::pClassic, kLinkKeepLast = slm::pClassic;
    // A session or a user preset made before 1.0.0 has no Dream: it keeps its old sound (Old Sound on), with the old value for whatever it lacks.
    static void upgradeState (juce::ValueTree& tree)
    {
        if (tree.getChildWithProperty ("id", slm::kParams[slm::pDream].id).isValid()) return;
        for (int i = 0; i < slm::kNumParams; ++i)
        {
            if (tree.getChildWithProperty ("id", slm::kParams[i].id).isValid()) continue;
            juce::ValueTree c ("PARAM");
            c.setProperty ("id", slm::kParams[i].id, nullptr);
            c.setProperty ("value", i == slm::pClassic ? 1.0 : (double) slm::oldDefault (i), nullptr);
            tree.appendChild (c, nullptr);
        }
        if (tree.getProperty ("userPreset", "").toString().isEmpty()) tree.setProperty ("preset", -1, nullptr);   // (the factory list is another one now)
    }
    static void upgradePreset (const juce::XmlElement& xml, float* v)
    {
        std::vector<bool> has ((size_t) slm::kNumParams, false);
        for (auto* e : xml.getChildWithTagNameIterator ("Param"))
            for (int i = 0; i < slm::kNumParams; ++i) if (e->getStringAttribute ("id") == slm::kParams[i].id) has[(size_t) i] = true;
        if (has[(size_t) slm::pDream]) return;
        for (int i = 0; i < slm::kNumParams; ++i) if (! has[(size_t) i]) v[i] = i == slm::pClassic ? 1.0f : slm::oldDefault (i);
    }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return slm::help (i); }
};

using SlumberProcessor = sk::SkProcessor<SlumberTraits>;
