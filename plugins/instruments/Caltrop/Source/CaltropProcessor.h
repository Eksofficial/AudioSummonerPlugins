#pragma once

#include "SkProcessor.h"
#include "CaltropDsp.h"
#include "CaltropRoll.h"

struct CaltropTraits
{
    static constexpr bool kSanitizeInput = true;   // an engine that gives a NaN is restarted (SkProcessor.h)
    using Dsp  = clt::Dsp;
    using View = clt::Dsp::View;
    static constexpr bool isInstrument = true;     // MIDI in (SkInstrument.h)
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can move any control
    static constexpr int kMuster = sk::muster::kHats;   // plays together with the other machines (SkMuster.h)
    static constexpr int kMusterShared[4] = { clt::pVolume, clt::pDrive, clt::pYard, clt::pWidth };
    static void rollDice (const sk::roll::Choice& c, float* v, sk::steps::Pattern& p) { clt::roll (c, v, p); }   // the Muster's dice
    static void playSong (const sk::songs::Song& s, float* v, sk::steps::Pattern& p) { clt::playSong (s, v, p); }
    static void presetPattern (int i, sk::steps::Pattern& p) { clt::showOff (p, i); }   // a preset brings its pattern
    static constexpr int kNumParams = clt::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return clt::kParams; }
    static const std::vector<sk::Preset>& presets() { return clt::presets(); }
    static const char* name() { return "Caltrop"; }
    static double tailSeconds() { return 6.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return clt::help (i); }
};

using CaltropProcessor = sk::SkProcessor<CaltropTraits>;
