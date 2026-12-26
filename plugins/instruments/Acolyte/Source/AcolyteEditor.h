#pragma once

#include "AcolyteProcessor.h"
#include "SkRite2.h"

// Acolyte's window (a Rite 2.0): the screen shows the keys it has just struck, scrolling left, over a small keyboard.
// Cells: Style, Key, Scale | Octave, Follow Host, One Phrase. Dials: Space, Strength (larger), Length.
// The switch row: the Melody, Play. At the foot: Tempo and Variation. The gear: the Wheel.
class AcolyteStage : public juce::Component
{
public:
    AcolyteStage() { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override;
    aco::Dsp::View view {};
    bool haveView = false;
};

class AcolyteEditor : public sk::rite2::Editor
{
public:
    explicit AcolyteEditor (AcolyteProcessor& p);

protected:
    void tick() override;
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;

private:
    AcolyteProcessor& typed;
    AcolyteStage stage;
};
