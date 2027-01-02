#pragma once

#include "SkProcessor.h"
#include "ConflagrationDsp.h"

struct ConflagrationTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = cfl::Dsp;
    using View = cfl::Dsp::View;
    static constexpr int kNumParams = cfl::kNumParams;
    // Free while testing: no key, no silent dips, no ENTER KEY button. To sell it again, restore:
    //   static constexpr sk::lic::Product product = sk::lic::conflagration;
    static constexpr bool hasMemory = false;
    static constexpr bool kLink = true;                                   // Summoner Link: Puppeteer can move the Slots
    static constexpr int kCeilingParam = -1;
    // a session saved before 0.25 may lack the motion settings: it burns as it did
    static void upgradeState (juce::ValueTree& state)
    {
        for (int i = cfl::pMode; i < cfl::kNumParams; ++i)
        {
            const char* id = cfl::kParams[i].id;
            if (state.getChildWithProperty ("id", id).isValid()) continue;
            juce::ValueTree p ("PARAM");
            p.setProperty ("id", id, nullptr); p.setProperty ("value", (double) cfl::kParams[i].def, nullptr);
            state.appendChild (p, nullptr);
        }
    }
    static const sk::ParamInfo* params() { return cfl::kParams; }
    static const std::vector<sk::Preset>& presets() { return cfl::presets(); }
    static const char* name() { return "Conflagration"; }
    static double tailSeconds() { return 4.0; }
    static constexpr bool kExtraLive = true;                              // the patch is saved as it is now, and the user's own presets carry it
    static int startPreset() { return cfl::defaultStarter(); }
    static constexpr bool factoryKeeps (int, int i) { return i != cfl::pFire; }   // a preset is a patch: the Slots, Output and Mix stay, the fire goes out
    static const char* presetGroups() { return cfl::starterGroups(); }
    static const char* presetGroupTitle (int n)
    {
        static const char* const t[] = { "V Burn a voice", "D Burn drums and hits", "I Burn an instrument", "P Burn a pad or texture", "X Burn a loop or a mix", "B >Transitions: build-ups", "W >Transitions: washes", "T >Transitions: stops", "R >Transitions: rolls", "K >Transitions: backwards", "U >Transitions: breakdowns", "Y >More on your sound", "S >Plays by itself", "L >Learn the cards" };
        return n >= 0 && n < 14 ? t[n] : nullptr;
    }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return cfl::help (i); }
};

using ConflagrationProcessor = sk::SkProcessor<ConflagrationTraits>;
