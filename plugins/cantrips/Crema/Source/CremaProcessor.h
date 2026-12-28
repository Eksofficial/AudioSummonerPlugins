#pragma once

#include "SkProcessor.h"
#include "CremaDsp.h"

struct CremaTraits
{
    using Dsp  = crm::Multi;   // surround: every pair gets its own Crema, the LFE is only delayed
    using View = crm::Dsp::View;
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr bool kSnapToggles = true;
    static constexpr bool kSanitizeInput = true;
    static constexpr int kNumParams = crm::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = crm::pCeiling;
    static const sk::ParamInfo* params() { return crm::kParams; }
    static const std::vector<sk::Preset>& presets() { return crm::presets(); }
    static const char* name() { return "Crema"; }
    static double tailSeconds() { return 0.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return crm::help (i); }
    // before 2.3.0 there was no Follow Level and no Roast, and the factory presets were others: the sound stays, the preset's number means nothing now
    static void upgradeState (juce::ValueTree& tree)
    {
        if (tree.getChildWithProperty ("id", crm::kParams[crm::pFollow].id).isValid()) return;
        for (int i : { (int) crm::pFollow, (int) crm::pRoast })
        {
            juce::ValueTree p ("PARAM");
            p.setProperty ("id", crm::kParams[i].id, nullptr); p.setProperty ("value", 0.0, nullptr);
            tree.appendChild (p, nullptr);
        }
        tree.setProperty ("preset", -1, nullptr);   // (a user preset is found again by its name)
    }
    static void upgradePreset (const juce::XmlElement& xml, float* v)
    {
        for (auto* e : xml.getChildIterator()) if (e->getStringAttribute ("id") == crm::kParams[crm::pFollow].id) return;
        v[crm::pFollow] = 0.0f; v[crm::pRoast] = 0.0f;
    }
};

using CremaProcessor = sk::SkProcessor<CremaTraits>;
