#pragma once

#include "NimbusProcessor.h"
#include "SkGameKit.h"

// Nimbus's window: the buffer as a picture (oldest sound on the left, newest on the right) with every grain drawn where it is reading and the scan
// marker for Position (drag across it: left and right is Position, up and down is Size), the status screen, the four modes, the cloud's dials,
// the buffer's dials and the reverb with a picture of its decay.
class NimbusConsole : public sk::con::Console
{
public:
    static constexpr int kW = 900, kH = 720 + sk::con::Console::kPathShift;
    explicit NimbusConsole (NimbusProcessor& p);
    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    class Hit;
    void drawMain (juce::Graphics& g, juce::Rectangle<float> r);
    void drawStatus (juce::Graphics& g, juce::Rectangle<float> r);
    void drawHex (juce::Graphics& g, juce::Rectangle<float> r);
    std::vector<sk::path::Block> pathBlocks() const;
    void drawReverb (juce::Graphics& g, juce::Rectangle<float> r);
    // page 2
    void drawRoom (juce::Graphics& g, juce::Rectangle<float> r);
    void drawEuclid (juce::Graphics& g, juce::Rectangle<float> r);
    void drawFollow (juce::Graphics& g, juce::Rectangle<float> r);
    void drawChord (juce::Graphics& g, juce::Rectangle<float> r);
    void drawRvRoom (juce::Graphics& g, juce::Rectangle<float> r);
    // page 3 (GAME): the charge, the bed
    void drawCharge (juce::Graphics& g, juce::Rectangle<float> r);
    void drawBed (juce::Graphics& g, juce::Rectangle<float> r);
    void drawTrace (juce::Graphics& g, juce::Rectangle<float> r);
    sk::game::MeterState meters;
    std::vector<float> trCharge, trLevel, trOver;
    sk::con::Key* cycleKey (int param, juce::Rectangle<int> b);              // a key showing a choice; a click goes to the next one
    static juce::Rectangle<float> areaOf (juce::Rectangle<float> r)
    {
        if (r.getHeight() < 140.0f) return { r.getX() + 14.0f, r.getY() + 28.0f, r.getWidth() - 28.0f, r.getHeight() - 28.0f - 18.0f };      // the compact shared graph
        return { r.getX() + 14.0f, r.getY() + 40.0f, r.getWidth() - 28.0f, r.getHeight() - 40.0f - 30.0f };
    }
    int mode() const;

    NimbusProcessor& typed;
    nmb::Dsp::View view {};
    bool haveView = false;
    sk::con::Screen* mainScreen = nullptr;
    sk::con::Screen* statusScreen = nullptr;
    sk::con::Screen* hexScreen = nullptr;
    sk::con::Screen* revScreen = nullptr;
    std::vector<std::pair<sk::con::Key*, int>> cycles;
    std::unique_ptr<juce::Component> hit;
    friend class Hit;
};
