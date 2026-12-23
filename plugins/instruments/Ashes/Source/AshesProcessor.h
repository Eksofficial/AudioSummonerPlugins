#pragma once

#include "SkProcessor.h"
#include "AshesDsp.h"

struct AshesTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = ash::Dsp;
    using View = ash::Dsp::View;
    static constexpr bool isInstrument = true;   // MIDI in (SkInstrument.h): every note plays the likeness at its pitch
    static constexpr bool kLink = true;          // Summoner Link: Puppeteer can move any control
    static constexpr bool kSnapToggles = true;   // toggles hold 0 or 1
    static constexpr int kNumParams = ash::kNumParams;
    static constexpr bool hasMemory = true;      // your two sounds (pages A and B) are saved with the session
    static constexpr int kCeilingParam = ash::pCeiling;
    static const sk::ParamInfo* params() { return ash::kParams; }
    static const std::vector<sk::Preset>& presets() { return ash::presets(); }
    static const char* name() { return "Ashes"; }
    static double tailSeconds() { return 12.0; }  // the longest Release
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return ash::help (i); }
};

// Ashes's processor: the kit's, plus one rule for sessions saved before 0.5.0. They have no Likeness, which would
// leave it at the new default (40, the first preset); they load at 100 instead, so they sound as they did.
class AshesProcessor : public sk::SkProcessor<AshesTraits>
{
public:
    void setStateInformation (const void* data, int sizeInBytes) override
    {
        bool hasLikeness = true;
        if (auto xml = getXmlFromBinary (data, sizeInBytes))
        {
            hasLikeness = false;
            for (auto* e : xml->getChildIterator())
                if (e->getStringAttribute ("id") == ash::kParams[ash::pLikeness].id) { hasLikeness = true; break; }
        }
        sk::SkProcessor<AshesTraits>::setStateInformation (data, sizeInBytes);
        if (! hasLikeness)
            if (auto* prm = state->getParameter (ash::kParams[ash::pLikeness].id))
                prm->setValueNotifyingHost (prm->convertTo0to1 (100.0f));
    }
};
