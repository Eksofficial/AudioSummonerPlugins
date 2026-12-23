#pragma once

#include "SkProcessor.h"
#include "CarrionDsp.h"

struct CarrionTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = crn::Dsp;
    using View = crn::Dsp::View;
    static constexpr bool isInstrument = true;   // MIDI in (SkInstrument.h)
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can move any control
    static constexpr int kNumParams = crn::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return crn::kParams; }
    static const std::vector<sk::Preset>& presets() { return crn::presets(); }   // the master section only: the pads are not parameters
    static const char* name() { return "Carrion"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return crn::help (i); }
};

// The pads are saved as the window has them (the Dsp's message-thread bank, which every edit, undo, load and restore
// sets at once), so edits made while the host is stopped are never lost; each edit marks the session as changed.
class CarrionProcessor : public sk::SkProcessor<CarrionTraits>
{
public:
    // a pad edit from the window (message thread): the session has changed, so the host offers to save it
    void padsEdited()
    {
        updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
    }
};
