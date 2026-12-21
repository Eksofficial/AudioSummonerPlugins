#pragma once

#include "TrimProcessor.h"
#include "SkGameKit.h"

// Trim's window (0.1.0, the console): the glass holds the meters (peak and RMS of every channel, in and out), the goniometer, the phase
// correlation bar and the Mid/Side balance, with Input Gain, Fine Trim, Auto Gain | Width, Mono Below, Check as cells. Under it:
// polarity and the nudge, the mid/side tools, the one-click checks and the extras; the Fader at the foot.
// EXTRAS: every channel's flip (5.1 and 7.1) with its meter, and the glides.
class TrimConsole : public sk::con::Console
{
public:
    static constexpr int kW = 900, kH = 624;
    explicit TrimConsole (TrimProcessor& p);
    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    void drawMeters (juce::Graphics& g, juce::Rectangle<float> r, bool all);
    void drawGonio (juce::Graphics& g, juce::Rectangle<float> r);
    void drawTop (juce::Graphics& g, juce::Rectangle<float> r);
    void drawMono (juce::Graphics& g, juce::Rectangle<float> r);
    void drawLayout (juce::Graphics& g, juce::Rectangle<float> r);
    bool hasSlot (int c) const { return ((haveView ? view.mask : 3) >> c) & 1; }
    sk::con::GlassHit* gainCell (juce::Rectangle<int> r, const juce::String& top, int param);

    TrimProcessor& typed;
    trm::Dsp::View view {};
    bool haveView = false;
    sk::game::MeterState meters;
};
