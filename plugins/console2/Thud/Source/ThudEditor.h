#pragma once

#include "ThudProcessor.h"
#include "SkGameKit.h"
#include <deque>

// Thud's window: the detector (the band envelope, the threshold, a mark where each hit fired) and the next thump drawn with its pitch sweep (top), the
// detector and thump dials, Mode / Shape / Velocity, Level, Make Room, Mix, Output and Ceiling, and the state of the voices. Page 2: the detector band,
// Look-ahead, Pre-roll, Low-End Lock, Snap to Key, the shapes' own dials, Small Speaker, Click, Air, Humanize, Seed, Phase Align, Route, LFE Send, Listen.
// Page 3 (GAME): the scrolling detector with Distance, Swell and the FIRE / FIRE HARD / WHOOSH test keys, the hit pad, the Weight ladder, the thump preview,
// the combo trace and the 7.1 meters.
class ThudConsole : public sk::con::Console
{
public:
    static constexpr int kW = 900, kH = 672 + sk::con::Console::kPathShift;
    explicit ThudConsole (ThudProcessor& p);
    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    void drawScope (juce::Graphics& g, juce::Rectangle<float> r, bool big);
    void drawPreview (juce::Graphics& g, juce::Rectangle<float> r, bool big);
    void drawState (juce::Graphics& g, juce::Rectangle<float> r);
    void drawPad (juce::Graphics& g, juce::Rectangle<float> r);
    void drawCombo (juce::Graphics& g, juce::Rectangle<float> r);
    sk::con::Key* cycleKey (int param, juce::Rectangle<int> b);
    std::vector<sk::path::Block> pathBlocks() const;

    struct Sample { float fast, slow, thr; bool hit; float thump; };
    struct Ring { float t0, strength; };

    ThudProcessor& typed;
    thd::Dsp::View view {};
    bool haveView = false;
    unsigned int lastHits = 0;
    std::deque<Sample> hist;       // 30 per second, 8 seconds
    std::deque<Ring> rings;        // the last 8 hits
    std::deque<float> hitTimes;    // the last 8 seconds
    float whooshT = 0.0f;
    sk::game::MeterState meters;
    std::vector<std::pair<sk::con::Key*, int>> cycles;
};
