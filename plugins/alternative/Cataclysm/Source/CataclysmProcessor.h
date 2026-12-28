#pragma once

#include "SkProcessor.h"
#include "CataclysmDsp.h"

struct CataclysmTraits
{
    using Dsp  = cat::Dsp;                         // the dial's engine and that of 2.x; surround is theirs (processMulti)
    using View = cat::Dsp::View;
    static constexpr bool kSnapToggles = true;     // toggles hold 0 or 1 (a host writing 0.26 no longer breaks a state restore; see SkProcessor.h)
    static constexpr bool kSanitizeInput = true;   // a NaN or infinite input sample counts as silence; the engine restarts if its output goes non-finite
    static constexpr int kNumParams = cat::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::cataclysm;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = cat::pCeiling;
    static constexpr int kKeepParam = cat::pListen;   // Hear Added Only is a way of listening, not part of a preset
    static const sk::ParamInfo* params() { return cat::kParams; }
    static const std::vector<sk::Preset>& presets() { return cat::presets(); }
    static const char* name() { return "Cataclysm"; }
    static double tailSeconds() { return 1.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return cat::help (i); }

    // A session saved by 2.x has no "classic": it plays on the 2.x engine, its Amount becomes the dial's place, and its preset number (of a
    // list that is gone) is forgotten.
    static void upgradeState (juce::ValueTree& tree)
    {
        const juce::String classicId (cat::kParams[cat::pClassic].id), amountId (cat::kParams[cat::pHeavier].id);
        if (tree.getChildWithProperty ("id", classicId).isValid()) return;
        auto put = [&tree] (const juce::String& id, double value)
        {
            auto c = tree.getChildWithProperty ("id", id);
            if (! c.isValid()) { c = juce::ValueTree ("PARAM"); c.setProperty ("id", id, nullptr); tree.appendChild (c, nullptr); }
            c.setProperty ("value", value, nullptr);
        };
        const auto amount = tree.getChildWithProperty ("id", amountId);
        const double was = amount.isValid() ? (double) amount.getProperty ("value", cat2::kParams[cat2::pAmount].def) : (double) cat2::kParams[cat2::pAmount].def;
        put (amountId, (double) cat::heavierFor ((float) was));
        put (classicId, 1.0);
        tree.setProperty ("preset", -1, nullptr);
        tree.setProperty (from2x(), true, nullptr);      // the window offers the way back to the 2.x sound
    }
    // the same for a preset file of 2.x
    static void upgradePreset (const juce::XmlElement& xml, float* v)
    {
        double was = cat2::kParams[cat2::pAmount].def;
        for (auto* e : xml.getChildWithTagNameIterator ("Param"))
        {
            if (e->getStringAttribute ("id") == cat::kParams[cat::pClassic].id) return;      // made with 3.0
            if (e->getStringAttribute ("id") == cat::kParams[cat::pHeavier].id) was = e->getDoubleAttribute ("value", was);
        }
        v[cat::pHeavier] = juce::jlimit (0.0f, 100.0f, cat::heavierFor ((float) was));
        v[cat::pClassic] = 1.0f;
    }
    static const char* from2x() { return "from2x"; }
};

using CataclysmProcessor = sk::SkProcessor<CataclysmTraits>;
