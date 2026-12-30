#pragma once

#include "SkProcessor.h"
#include "SpringaldDsp.h"
#include "SpringaldRoll.h"

struct SpringaldTraits
{
    static constexpr bool kSanitizeInput = true;   // an engine that gives a NaN is restarted (SkProcessor.h)
    using Dsp  = spr::Dsp;
    using View = spr::Dsp::View;
    static constexpr bool isInstrument = true;     // MIDI in (SkInstrument.h)
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can move any control
    static constexpr int kMuster = sk::muster::kBolt;   // plays together with the other machines (SkMuster.h)
    static constexpr int kMusterShared[4] = { spr::pVolume, spr::pDrive, spr::pYard, spr::pWidth };
    static void rollDice (const sk::roll::Choice& c, float* v, sk::steps::Pattern& p) { spr::roll (c, v, p); }   // the Muster's dice
    static void playSong (const sk::songs::Song& s, float* v, sk::steps::Pattern& p) { spr::playSong (s, v, p); }
    static void presetPattern (int i, sk::steps::Pattern& p) { spr::showOff (p, i); }   // a preset brings its pattern
    static constexpr int kNumParams = spr::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return spr::kParams; }
    static const std::vector<sk::Preset>& presets() { return spr::presets(); }
    static const char* name() { return "Springald"; }
    static double tailSeconds() { return 10.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return spr::help (i); }
};

using SpringaldProcessor = sk::SkProcessor<SpringaldTraits>;
