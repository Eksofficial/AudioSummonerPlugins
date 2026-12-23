#pragma once

#include "SkProcessor.h"
#include "AshesDsp.h"

// One source, two plugins: Ashes (the instrument) and Ashes FX (plugins/instruments/AshesFX, built with ASHES_FX=1: an effect
// for a track that also takes MIDI). Same parameters, same window; the effect opens on Afterimage with its own presets.
#ifndef ASHES_FX
 #define ASHES_FX 0
#endif

struct AshesTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    static constexpr bool fx = ASHES_FX != 0;
#if ASHES_FX
    using Dsp  = ash::FxDsp;
    static constexpr bool kMidiInput = true;     // an effect that also takes MIDI (plugin.cmake: SUMMONER_MIDI_IN_AshesFX)
#else
    using Dsp  = ash::Dsp;
    static constexpr bool isInstrument = true;   // MIDI in (SkInstrument.h): every note plays the likeness at its pitch
#endif
    using View = ash::Dsp::View;
    static constexpr bool kLink = true;          // Summoner Link: Puppeteer can move any control
    static constexpr bool kSnapToggles = true;   // toggles hold 0 or 1
    static constexpr int kNumParams = ash::kNumParams;
    static constexpr bool hasMemory = true;      // your two sounds (pages A and B) are saved with the session
    static constexpr int kCeilingParam = ash::pCeiling;
    static const sk::ParamInfo* params() { return fx ? ash::fxParams() : ash::kParams; }
    static const std::vector<sk::Preset>& presets() { return fx ? ash::fxPresets() : ash::presets(); }
    static const char* name() { return fx ? "AshesFX" : "Ashes"; }
    static double tailSeconds() { return fx ? 20.0 : 12.0; }  // the longest Release; the effect: Smear and the repeats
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
            // a setup copied from the other one of the two (the gear's COPY and PASTE): the same parameters under the other name
            const juce::String mine (AshesTraits::name()), other (AshesTraits::fx ? "Ashes" : "AshesFX");
            if (xml->hasTagName (other))
            {
                xml->setTagName (mine);
                xml->setAttribute ("preset", -1); xml->setAttribute ("userPreset", "");   // (its preset numbers are not these)
                xml->removeAttribute ("linkId");
                juce::MemoryBlock mb; copyXmlToBinary (*xml, mb);
                setStateInformation (mb.getData(), (int) mb.getSize());
                return;
            }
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
