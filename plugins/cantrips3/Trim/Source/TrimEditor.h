#pragma once

#include "TrimProcessor.h"
#include "SkRite2.h"

// Trim's window (0.3.0, a Rite 2.0): the screen holds the goniometer, the in and out meters of every channel at its sides,
// the phase correlation bar and the Mid/Side readouts. Cells: Input Gain, Flip, Nudge | Mono Below, Check, Auto (Gain and Balance).
// Dials (the Rite's own): Mid, Width (larger), Side. The switch is the M/S mode, with Solo Mid and Solo Side; at the foot Fine Trim and the Fader.
// The gear: Balance Range, the glide, the mutes, DC, the swaps, and every channel's flip (5.1 and 7.1).
class TrimStage : public juce::Component
{
public:
    explicit TrimStage (TrimProcessor& p) : typed (p) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override;
    trm::Dsp::View view {};
    bool haveView = false;
    bool hasSlot (int c) const { return ((haveView ? view.mask : 3) >> c) & 1; }

private:
    void meters (juce::Graphics& g, juce::Rectangle<float> r, bool out);
    void gonio (juce::Graphics& g, juce::Rectangle<float> r);
    void balance (juce::Graphics& g, juce::Rectangle<float> r);
    TrimProcessor& typed;
};

class TrimEditor : public sk::rite2::Editor
{
public:
    explicit TrimEditor (TrimProcessor& p);

protected:
    void tick() override;
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;

private:
    TrimProcessor& typed;
    TrimStage stage;
};
