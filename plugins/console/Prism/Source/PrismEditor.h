#pragma once

#include "PrismProcessor.h"
#include "SkConsole.h"
#include <memory>
#include <vector>

// Prism 3.0's window, a Pillars console. MAIN: the echoes drawn on the glass (one lane at a time: time, level, pitch, filter, place; drag across
// them), the pattern's cells down both sides, the lane keys and shapes under it, then the delay, the colour and the movement. EXTRAS: the room
// with every echo in it, the timing, the duck, freeze and the tail.
class PrismConsole : public sk::con::Console
{
public:
    static constexpr int kH = 624;
    explicit PrismConsole (PrismProcessor& p);

    enum Lane { lTime = 0, lLevel, lPitch, lFilter, lPlace, kLanes };

    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.wetLevel) : 0.0f; clipped = false; }

private:
    class LaneHit;
    class RoomHit;
    int echoes() const { return juce::roundToInt (typed.getParam (prm::pEchoes)); }
    double echoPosition (int i) const;                                  // 0..1 of Time, as the engine places it
    float echoX (juce::Rectangle<float> plot, int i) const;
    static juce::Rectangle<float> plotOf (juce::Rectangle<float> pad);
    static float laneLo (int lane);
    static float laneHi (int lane);
    static int laneFirst (int lane);
    void shape (int kind);
    void drawLanes (juce::Graphics& g, juce::Rectangle<float> r);
    void drawRoom (juce::Graphics& g, juce::Rectangle<float> r);
    juce::Point<float> roomPoint (juce::Rectangle<float> r, int i) const;

    PrismProcessor& typed;
    prm::Dsp::View view {};
    bool haveView = false;
    int lane = lLevel, hover = -1, purgeTicks = 0;
    juce::Random dice;
    std::vector<std::unique_ptr<juce::Component>> hits;
};
