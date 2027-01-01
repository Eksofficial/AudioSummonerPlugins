#pragma once

#include "NimbusProcessor.h"
#include "SkGameKit.h"

// Nimbus's window. MAIN (1.27.0) is the simple page: the buffer, five dials (NimbusSimple.h), Freeze, Mode and Trigger. ALL CONTROLS is the full page:
// (1.16.0, the path pad): a low glass with the buffer as a picture (oldest sound on the left, newest on the right), every grain drawn
// where it is reading and the scan marker for Position (drag across it: left and right is Position, up and down is Size), between the Mode, Position,
// Size and Pitch, Density, Quality cells; under it tall cards for the cloud, the mode, the buffer and the reverb with a picture of its decay.
class NimbusConsole : public sk::con::Console
{
public:
    static constexpr int kW = 900, kH = 624;
    explicit NimbusConsole (NimbusProcessor& p);
    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    class Hit;
    // the line under a simple-page dial: what turning it does, in the words for the mode now
    struct Caption : juce::Component
    {
        std::function<juce::String()> say; juce::String shown;
        Caption() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override { sk::con::caption (g, say(), getLocalBounds().toFloat(), sk::con::kInk, juce::Justification::centred); }
    };
    bool wantsAll() const;                                   // did this project last have ALL CONTROLS open?
    void showAll (bool all);
    std::vector<std::unique_ptr<Caption>> captions;
    void drawMain (juce::Graphics& g, juce::Rectangle<float> r, bool compact = false);
    void drawStatus (juce::Graphics& g, juce::Rectangle<float> r);
    void drawHex (juce::Graphics& g, juce::Rectangle<float> r);
    void drawReverb (juce::Graphics& g, juce::Rectangle<float> r);
    void drawMini (juce::Graphics& g, juce::Rectangle<float> r);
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
    void liveCell (int which);
    bool oldChord() const { return typed.getParam (nmb::pChord) > 0.5f && typed.getParam (nmb::pQuant) < 0.5f; }     // a chord from before 1.26.0 (Notes is Off)
    sk::con::Key* notesKey = nullptr;
    std::vector<float> trIn, trMove, trCharge, trLevel, trOver;
    sk::con::Key* cycleKey (int param, juce::Rectangle<int> b);              // a key showing a choice; a click goes to the next one
    static juce::Rectangle<float> areaOf (juce::Rectangle<float> r) { return { r.getX() + 14.0f, r.getY() + 40.0f, r.getWidth() - 28.0f, r.getHeight() - 40.0f - 30.0f }; }
    static juce::Rectangle<float> areaC (juce::Rectangle<float> r) { return { r.getX() + 14.0f, r.getY() + 26.0f, r.getWidth() - 28.0f, r.getHeight() - 26.0f - 18.0f }; }     // the small copy above EXTRAS and GAME
    int mode() const;

    NimbusProcessor& typed;
    nmb::Dsp::View view {};
    bool haveView = false;
    sk::con::Screen* statusScreen = nullptr;
    sk::con::Screen* hexScreen = nullptr;
    sk::con::Screen* revScreen = nullptr;
    std::vector<std::pair<sk::con::Key*, int>> cycles;
    std::unique_ptr<juce::Component> hit;
    std::vector<std::unique_ptr<juce::Component>> extraHits;
    friend class Hit;
};
