#pragma once

#include "CataclysmProcessor.h"
#include "SkUI.h"
#include <array>

//==============================================================================
// The plate of the wide Hand (860 x 212): a seismograph on a cracked floor. In the middle the note it is playing (name, octave and Hz) over the
// trace of the output (about two seconds, a needle that shakes with the level); cracks run out from the centre as the level rises and
// shockwave rings leave it on every hit. A dot says whether the pitch tracker is sure. Left: the Type (what makes the bass). Right: the
// Distortion, TRACK PITCH and SUB OCTAVE. Double-click the plate to switch pitch tracking on or off; the wheel turns Shape. Under the plate
// four cards: THE BODY, THE PITCH, THE FOLLOW, THE DIRT; the rest is in the gear.
class CataclysmMap : public sk::ui::MapBase
{
public:
    explicit CataclysmMap (CataclysmProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override;

    const cat::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }

private:
    void tick() override;

    CataclysmProcessor& typed;
    cat::Dsp::View view {};
    bool haveView = false;
    float levelSm = 0.0f, shake = 0.0f, time = 0.0f;
    int lastHits = -1;
    struct Wave { float age = 9.0f; float power = 0.0f; };
    std::array<Wave, 5> waves {};
    int nextWave = 0;
};

//==============================================================================
class CataclysmEditor : public sk::ui::Editor
{
public:
    explicit CataclysmEditor (CataclysmProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openExtras();
    void flip (int param);
    void switchHand (int h);

    CataclysmProcessor& typed;
    CataclysmMap map;
    juce::Component* gearButton = nullptr;
    sk::ui::TextButton *trackButton = nullptr, *subButton = nullptr, *handButton[2] = { nullptr, nullptr };
};
