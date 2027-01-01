#pragma once

#include "ChantryProcessor.h"
#include "ChantryDice.h"
#include "ChantryUse.h"
#include "SkConsole.h"
#include "SkGameKit.h"

// Chantry 2's window, three pages. EXTRAS holds the effects' tone, the first echoes and the journey; GAME the crowd and the menace.
// MAIN: the glass holds the row: your sound walks in from the left through four arches and out on the right (drag an arch to
// change the order, click it to switch it off). Under it a card for each arch, with the effect, its Amount, its two dials and what moves it, and
// a fifth for all four together.
class Chantry2Console : public sk::con::Console
{
public:
    static constexpr int kW = 900, kH = 624;
    explicit Chantry2Console (Chantry2Processor& p);
    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    sk::con::Key* crowdKey = nullptr;                                           // GAME: brings voices in while the crowd is empty
    int fxAt (int place) const;                                                 // -1 = Empty
    bool placeOn (int place) const { return typed.getParam (chy::pOn0 + place) > 0.5f; }
    auto use() const { return chy::use ([this] (int i) { return typed.getParam (i); }); }   // what can change the sound just now (ChantryUse.h); the rest is greyed
    void choose (int place, int fx);                                            // an effect that stands elsewhere changes places with this one
    void swapPlaces (int a, int b);
    void effectMenu (int place, juce::Component* target);
    void dice (bool nudge);
    void setAll (const std::vector<float>& v);
    std::vector<float> values() const;

    void drawRow (juce::Graphics& g, juce::Rectangle<float> pad);
    void drawPicture (juce::Graphics& g, juce::Rectangle<float> r, int fx, float amount, float level, juce::Colour c) const;
    juce::Rectangle<float> archRect (juce::Rectangle<float> pad, int place) const;

    // EXTRAS
    void drawTone (juce::Graphics& g, juce::Rectangle<float> r) const;
    void drawEarly (juce::Graphics& g, juce::Rectangle<float> r) const;
    void drawJourney (juce::Graphics& g, juce::Rectangle<float> r) const;
    // GAME: the crowd, the menace
    void drawCrowd (juce::Graphics& g, juce::Rectangle<float> r) const;
    void drawVoice (juce::Graphics& g, juce::Rectangle<float> r) const;
    void drawTrace (juce::Graphics& g, juce::Rectangle<float> r) const;
    sk::game::MeterState meters;
    std::vector<float> trCrowd, trMenace, trOut;

    Chantry2Processor& typed;
    chy::Dsp::View view {};
    bool haveView = false;
    double clock = 0.0;
    std::array<float, 48> inTrace {}, outTrace {};
    std::array<sk::con::Key*, chy::kPlaces> fxKeys {}, moveKeys {};
    sk::con::Key* journeyKey = nullptr;                                         // EXTRAS: what starts the journey
    int dragFrom = -1, dragTo = -1; float dragX = 0.0f;
};
