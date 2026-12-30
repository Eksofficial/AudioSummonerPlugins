#pragma once

#include "SkProcessor.h"
#include "PalisadeDsp.h"
#include "PalisadeRoll.h"

struct PalisadeTraits
{
    static constexpr bool kSanitizeInput = true;   // an engine that gives a NaN is restarted (SkProcessor.h)
    using Dsp  = pal::Dsp;
    using View = pal::Dsp::View;
    static constexpr bool isInstrument = true;     // MIDI in (SkInstrument.h)
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can move any control
    static constexpr bool kAftertouch = true;      // pressure bends the skins
    static constexpr int kMuster = sk::muster::kRow;   // plays together with the other machines (SkMuster.h)
    static constexpr int kMusterShared[4] = { pal::pVolume, pal::pDrive, pal::pYard, pal::pWidth };
    static void rollDice (const sk::roll::Choice& c, float* v, sk::steps::Pattern& p) { pal::roll (c, v, p); }   // the Muster's dice
    static void playSong (const sk::songs::Song& s, float* v, sk::steps::Pattern& p) { pal::playSong (s, v, p); }
    static void presetPattern (int i, sk::steps::Pattern& p) { pal::showOff (p, i); }   // a preset brings its pattern
    static constexpr int kNumParams = pal::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return pal::kParams; }
    static const std::vector<sk::Preset>& presets() { return pal::presets(); }
    static const char* name() { return "Palisade"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return pal::help (i); }
};

using PalisadeProcessor = sk::SkProcessor<PalisadeTraits>;
