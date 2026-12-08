#pragma once

#include "ThudProcessor.h"
#include "SkGameKit.h"
#include <deque>
#include <functional>
#include <memory>

// Thud's window: the detector (the band envelope, the threshold, a mark where each hit fired) and the next thump drawn with its pitch sweep (top), the
// detector and thump dials, Mode / Shape / Velocity, Level, Make Room, Mix, Output and Ceiling, and the state of the voices. There is no EXTRAS page: the detector band, Look-ahead, Pre-roll, tuning, the shapes' own dials, colour, routing and
// Weight (a graph of what it moves, and Hard Hits) are popovers on MAIN; FIRE, FIRE HARD and WET ONLY sit there too. Page 3 (GAME): the Weight graphs, the hit pad,
// the combo trace and the 7.1 meters. Distance and Swell mode are no longer on the window (their parameters still load).
class ThudConsole : public sk::con::Console
{
public:
    static constexpr int kW = 900, kH = 672;
    explicit ThudConsole (ThudProcessor& p);
    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    void drawScope (juce::Graphics& g, juce::Rectangle<float> r, bool big);
    void drawPreview (juce::Graphics& g, juce::Rectangle<float> r, bool big);
    void drawState (juce::Graphics& g, juce::Rectangle<float> r);
    void drawPad (juce::Graphics& g, juce::Rectangle<float> r);
    void drawWeight (juce::Graphics& g, juce::Rectangle<float> r);
    void drawCombo (juce::Graphics& g, juce::Rectangle<float> r);
    sk::con::Key* cycleKey (int param, juce::Rectangle<int> b);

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
    std::vector<std::unique_ptr<sk::con::Screen>> popScreens;
    sk::con::Screen* weightScreen = nullptr;
    sk::con::Key* swellOff = nullptr;
};
