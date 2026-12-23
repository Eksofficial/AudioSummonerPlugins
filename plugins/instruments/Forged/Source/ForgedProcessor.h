#pragma once

#include "SkProcessor.h"
#include "ForgedDsp.h"

struct ForgedTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = fgd::Dsp;
    using View = fgd::Dsp::View;
    static constexpr bool isInstrument = true;   // MIDI in (SkInstrument.h)
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can move any control
    static constexpr int kNumParams = fgd::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = -1;
    static constexpr int kKeepFirst = fgd::pPad1, kKeepLast = fgd::pFold;   // presets change the master section only
    static const sk::ParamInfo* params() { return fgd::kParams; }
    static const std::vector<sk::Preset>& presets() { return fgd::presets(); }
    static const char* name() { return "Forged"; }
    static double tailSeconds() { return 10.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return fgd::help (i); }
};

// The pads are saved as the window has them (the message thread's copy in the Dsp, which every edit, undo and restore
// sets at once), so edits made while the host is stopped are never lost; each edit marks the session as changed.
class ForgedProcessor : public sk::SkProcessor<ForgedTraits>
{
public:
    void getStateInformation (juce::MemoryBlock& destData) override
    {
        sk::SkProcessor<ForgedTraits>::getStateInformation (destData);
        if (std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (destData.getData(), (int) destData.getSize())); xml != nullptr)
        {
            const std::string s = engineForUi().saveExtra();
            xml->setAttribute ("extra", juce::String::fromUTF8 (s.c_str(), (int) s.size()));
            destData.reset();
            copyXmlToBinary (*xml, destData);
        }
    }

    // a pad edit from the window (message thread): the session has changed, so the host offers to save it
    void padsEdited()
    {
        updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
    }
};
