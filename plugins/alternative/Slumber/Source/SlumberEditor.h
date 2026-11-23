#pragma once

#include "SlumberProcessor.h"
#include "SlumberArt.h"
#include "SkUI.h"
#include <array>
#include <vector>

//==============================================================================
// The plate of the wide Hand (860 x 212), an old black card with a worn red border (from a picture you sent): a
// sleeper lies curled in stipple under a crowd of eyes. The eyes open from the head backward as the bed grows (Drone,
// Loop, Echo, Fog), their pupils widen with the level, and Freeze opens them all. Left: the echo Model and Spread.
// Right: the Filter. Under the sleeper: FREEZE, LOOP REC and CLEAR LOOP. Double-click the card for Freeze. Under the
// plate four cards: DRONE AND LOOP, FILTER, ECHO, FOG.
class SlumberMap : public sk::ui::MapBase
{
public:
    explicit SlumberMap (SlumberProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override;

    const slm::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }

private:
    void tick() override;
    void build();

    static constexpr int kEyes = 16;
    SlumberProcessor& typed;
    slm::Dsp::View view {};
    bool haveView = false, built = false;
    juce::Image card, body;
    std::vector<slm::art::Eye> eyes;
    std::array<float, kEyes> open {};
    std::array<float, kEyes> blink {};
    float bedSm = 0.0f, levelSm = 0.0f, freezeSm = 0.0f, nextBlink = 3.0f, time = 0.0f, waveT = 0.0f;
    int blinkEye = 0;
};

//==============================================================================
class SlumberEditor : public sk::ui::Editor
{
public:
    explicit SlumberEditor (SlumberProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openExtras();
    void openWhorl();
    void flip (int param);

    SlumberProcessor& typed;
    SlumberMap map;
    juce::Component *gearButton = nullptr, *whorlButton = nullptr;
    sk::ui::TextButton *freezeButton = nullptr, *recButton = nullptr;
};
