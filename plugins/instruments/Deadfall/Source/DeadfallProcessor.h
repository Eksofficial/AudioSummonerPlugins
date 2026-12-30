#pragma once

#include "SkProcessor.h"
#include "DeadfallDsp.h"
#include "DeadfallRoll.h"

struct DeadfallTraits
{
    static constexpr bool kSanitizeInput = true;   // an engine that gives a NaN is restarted (SkProcessor.h)
    using Dsp  = dfl::Dsp;
    using View = dfl::Dsp::View;
    static constexpr bool isInstrument = true;     // MIDI in (SkInstrument.h)
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can move any control
    static constexpr int kMuster = sk::muster::kKick;   // plays together with the other machines (SkMuster.h)
    static constexpr int kMusterShared[4] = { dfl::pVolume, dfl::pDrive, dfl::pYard, dfl::pWidth };
    static void rollDice (const sk::roll::Choice& c, float* v, sk::steps::Pattern& p) { dfl::roll (c, v, p); }   // the Muster's dice
    static void playSong (const sk::songs::Song& s, float* v, sk::steps::Pattern& p) { dfl::playSong (s, v, p); }
    static void presetPattern (int i, sk::steps::Pattern& p) { dfl::showOff (p, i); }   // a preset brings its pattern
    static float windowStrike (int event, float b) { return event == dfl::Dsp::evStrike ? b : 0.0f; }   // a hit from the window: the others duck to it
    static constexpr int kNumParams = dfl::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return dfl::kParams; }
    static const std::vector<sk::Preset>& presets() { return dfl::presets(); }
    static const char* name() { return "Deadfall"; }
    static double tailSeconds() { return 10.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return dfl::help (i); }
};

using DeadfallProcessor = sk::SkProcessor<DeadfallTraits>;
