#pragma once

#include "SkProcessor.h"
#include "LichDsp.h"

struct LichTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = lch::Dsp;
    using View = lch::Dsp::View;
    static constexpr int kNumParams = lch::kNumParams;
    static constexpr sk::lic::Product product = sk::lic::lich;
    static constexpr bool hasMemory = true;   // 3.2.0: the take (slot 0) and the Beast's recordings (slots 1 to 4) are saved with the session
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr int kCeilingParam = lch::pCeiling;
    static const sk::ParamInfo* params() { return lch::kParams; }
    static const std::vector<sk::Preset>& presets() { return lch::presets(); }
    static const char* name() { return "Lich"; }
    static double tailSeconds() { return 6.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return lch::help (i); }

    // 4.0.0: a session or a user preset of 3.x (it has no "clean") is translated to the 34 controls by lch::upgrade()
    static void upgradeState (juce::ValueTree& tree)
    {
        const juce::String mark (lch::kParams[lch::pClean].id);
        if (tree.getChildWithProperty ("id", mark).isValid() || ! tree.getChildWithProperty ("id", "pitch").isValid()) return;
        float v[lch::kNumParams];
        lch::upgrade ([&tree] (const char* id, double fallback)
        {
            const auto c = tree.getChildWithProperty ("id", juce::String (id));
            return c.isValid() ? (double) c.getProperty ("value", fallback) : fallback;
        }, v);
        for (int i = 0; i < lch::kNumParams; ++i)
        {
            const juce::String id (lch::kParams[i].id);
            auto c = tree.getChildWithProperty ("id", id);
            if (! c.isValid()) { c = juce::ValueTree ("PARAM"); c.setProperty ("id", id, nullptr); tree.appendChild (c, nullptr); }
            c.setProperty ("value", (double) v[i], nullptr);
        }
        tree.setProperty ("preset", -1, nullptr);
    }
    static void upgradePreset (const juce::XmlElement& xml, float* v)
    {
        auto find = [&xml] (const juce::String& id) -> const juce::XmlElement*
        {
            for (auto* e : xml.getChildWithTagNameIterator ("Param")) if (e->getStringAttribute ("id") == id) return e;
            return nullptr;
        };
        if (find (lch::kParams[lch::pClean].id) != nullptr) return;      // made with 4.0
        lch::upgrade ([&find] (const char* id, double fallback) { const auto* e = find (id); return e != nullptr ? e->getDoubleAttribute ("value", fallback) : fallback; }, v);
    }
};

using LichProcessor = sk::SkProcessor<LichTraits>;
