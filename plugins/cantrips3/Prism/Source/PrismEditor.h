#pragma once

#include "PrismProcessor.h"
#include "SkUI.h"
#include <array>
#include <vector>

//==============================================================================
// The plate of the wide Hand (860 x 212): a rainy night. The sound you play is the glowing smear on the left that runs into the "now"
// line; every repeat is a glowing node on the lanes to its right, one Time apart, standing higher or lower by the Pitch it has stepped
// (the lane bends like a step in a chord chart), coloured by its note and fading with Feedback. With Crystal on, each node is a short
// reversed grain. A pulse runs along the lanes at the real speed of the repeats whenever you play. The keys at the foot light the notes
// the repeats walk through, counted from C. Left: Tempo Sync, the Note list and FREEZE. Under the plate four cards: TIME, THE LOOP,
// CRYSTAL, THE OUTPUT.
class PrismMap : public sk::ui::MapBase
{
public:
    explicit PrismMap (PrismProcessor& p);

    void paint (juce::Graphics& g) override;

    const prm::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }

private:
    void tick() override;

    struct Pulse { float age = 0.0f; };
    struct Bokeh { float x, y, r, a, hue, dx; };
    struct Rain { float x, y, len, speed; };

    PrismProcessor& typed;
    prm::Dsp::View view {};
    bool haveView = false;
    int lastHits = -1;
    float t = 0.0f, inSm = 0.0f, wetSm = 0.0f;
    std::vector<Pulse> pulses;
    std::array<Bokeh, 16> bokeh {};
    std::array<Rain, 40> rain {};
};

//==============================================================================
class PrismEditor : public sk::ui::Editor
{
public:
    explicit PrismEditor (PrismProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    PrismProcessor& typed;
    PrismMap map;
    sk::ui::TextButton *syncButton = nullptr, *freezeButton = nullptr;
    juce::Component *divGrid = nullptr, *divCaption = nullptr;   // Note: only with Tempo Sync on
    sk::ui::Row* timeRow = nullptr;                              // Time: not used with Tempo Sync on
};
