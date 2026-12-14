#pragma once

#include "ChantryProcessor.h"
#include "SkGameKit.h"

// Chantry's window (1.22.0, the path pad): the main glass holds the Density axis (drag the bead) and the lines (a bar for each, as long as its delay,
// coloured by the note it is tuned to) between the region, feedback and decay cells and the root, scale and tune cells.
class ChantryConsole : public sk::con::Console
{
public:
    static constexpr int kW = 900, kH = 624;
    explicit ChantryConsole (ChantryProcessor& p);
    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    class Hit; class LineHit;
    void drawMain (juce::Graphics& g, juce::Rectangle<float> r, bool compact = false);
    void drawStatus (juce::Graphics& g, juce::Rectangle<float> r);
    void drawHex (juce::Graphics& g, juce::Rectangle<float> r);
    void drawNotes (juce::Graphics& g, juce::Rectangle<float> r);
    void drawJourney (juce::Graphics& g, juce::Rectangle<float> r);
    void drawRoom (juce::Graphics& g, juce::Rectangle<float> r);
    void drawLoop (juce::Graphics& g, juce::Rectangle<float> r);
    void drawMini (juce::Graphics& g, juce::Rectangle<float> r);
    // page 3 (GAME): the crowd, the menace
    void drawCrowd (juce::Graphics& g, juce::Rectangle<float> r);
    void drawVoice (juce::Graphics& g, juce::Rectangle<float> r);
    void drawTrace (juce::Graphics& g, juce::Rectangle<float> r);
    sk::game::MeterState meters;
    std::vector<float> trCrowd, trMenace, trOut;
    sk::con::Key* cycleKey (int param, juce::Rectangle<int> b);
    std::vector<std::pair<sk::con::Key*, int>> cycles;
    static juce::Rectangle<float> barsOf (juce::Rectangle<float> r) { return { r.getX() + 44.0f, r.getY() + 96.0f, r.getWidth() - 62.0f, r.getHeight() - 96.0f - 36.0f }; }
    static juce::Rectangle<float> stripOf (juce::Rectangle<float> r) { return { r.getX() + 22.0f, r.getY() + 44.0f, r.getWidth() - 44.0f, 22.0f }; }
    static juce::Rectangle<float> stripC (juce::Rectangle<float> r) { return { r.getX() + 22.0f, r.getY() + 44.0f, r.getWidth() * 0.5f - 44.0f, 22.0f }; }     // the small copy above EXTRAS and GAME: the axis on the left, the bars on the right
    static juce::Rectangle<float> barsC (juce::Rectangle<float> r) { return { r.getX() + r.getWidth() * 0.5f + 44.0f, r.getY() + 30.0f, r.getWidth() * 0.5f - 62.0f, r.getHeight() - 30.0f - 22.0f }; }
    int region() const;

    ChantryProcessor& typed;
    chn::Dsp::View view {};
    bool haveView = false;
    sk::con::Screen* mainScreen = nullptr;
    sk::con::Screen* statusScreen = nullptr;
    sk::con::Screen* hexScreen = nullptr;
    sk::con::Screen* noteScreen = nullptr;
    std::vector<std::pair<sk::con::Key*, int>> noteKeys;                 // the twelve note keys (shown when Scale is Custom) and the page each is on
    sk::con::Key* customKey = nullptr;
    std::unique_ptr<juce::Component> hit, lineHit;
    std::vector<std::unique_ptr<juce::Component>> extraHits;
    friend class Hit; friend class LineHit;
};
