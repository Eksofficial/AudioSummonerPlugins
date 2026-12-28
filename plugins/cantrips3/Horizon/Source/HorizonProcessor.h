#pragma once

#include "SkProcessor.h"
#include "HorizonDsp.h"

struct HorizonTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = hzn::Dsp;
    using View = hzn::Dsp::View;
    static constexpr int kNumParams = hzn::kNumParams;
    static constexpr bool hasMemory = true;   // the sound you drop in is saved with the session
    static constexpr bool kLink = true;       // Summoner Link: Puppeteer can modulate it
    static constexpr bool kMidiInput = true;  // (1.7.0) a MIDI note can make the track fall (off until MIDI Notes Start It is on)
    static constexpr bool kSnapToggles = true;
    static constexpr int kCeilingParam = -1;
    static constexpr int kKeepFirst = hzn::pFall, kKeepLast = hzn::kNumParams - 1;   // presets change how it falls, not how it is used live
    static const sk::ParamInfo* params() { return hzn::kParams; }
    static const std::vector<sk::Preset>& presets() { return hzn::presets(); }
    static const char* name() { return "Horizon"; }
    static double tailSeconds() { return 0.5; }
    // how long the longest thing it can still be playing lasts: a fall started now, and its last echo
    static double tailFor (const float* v, double bpm) { const auto s = hzn::Settings::from (v); return hzn::Live::secondsFor (s, bpm) + s.after + 0.5; }
    // a session saved while Fall was on opens at rest
    static void upgradeState (juce::ValueTree& state)
    {
        if (auto c = state.getChildWithProperty ("id", "fall"); c.isValid()) c.setProperty ("value", 0.0f, nullptr);
    }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return hzn::help (i); }
};

using HorizonProcessor = sk::SkProcessor<HorizonTraits>;
