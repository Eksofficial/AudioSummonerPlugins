#pragma once

#include "SkProcessor.h"
#include "TestudoDsp.h"
#include "TestudoRoll.h"

struct TestudoTraits
{
    static constexpr bool kSanitizeInput = true;   // an engine that gives a NaN is restarted (SkProcessor.h)
    using Dsp  = tst::Dsp;
    using View = tst::Dsp::View;
    static constexpr bool isInstrument = true;     // MIDI in (SkInstrument.h)
    static constexpr bool kLink = true;            // Summoner Link: Puppeteer can move any control
    static constexpr int kMuster = sk::muster::kWall;   // plays together with the other machines (SkMuster.h)
    static constexpr int kMusterShared[4] = { tst::pVolume, tst::pDrive, tst::pYard, tst::pWidth };
    static void rollDice (const sk::roll::Choice& c, float* v, sk::steps::Pattern& p) { tst::roll (c, v, p); }   // the Muster's dice
    static void playSong (const sk::songs::Song& s, float* v, sk::steps::Pattern& p) { tst::playSong (s, v, p); }
    static void presetPattern (int i, sk::steps::Pattern& p) { tst::showOff (p, i); }   // a preset brings its pattern
    static float windowStrike (int event, float) { return event == tst::Dsp::evDrop ? 1.0f : 0.0f; }   // the roof dropped from the window stops the others
    static constexpr int kNumParams = tst::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = -1;
    static const sk::ParamInfo* params() { return tst::kParams; }
    static const std::vector<sk::Preset>& presets() { return tst::presets(); }
    static const char* name() { return "Testudo"; }
    static double tailSeconds() { return 6.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return tst::help (i); }
};

using TestudoProcessor = sk::SkProcessor<TestudoTraits>;
