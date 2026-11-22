#pragma once

#include "CataclysmProcessor.h"
#include "SkRite.h"
#include <array>

//==============================================================================
// A seismograph on a cracked floor. In the middle the note it is playing (name, octave and Hz) over the trace of the output (about two
// seconds, a needle that shakes with the level); cracks run out from the centre as the level rises and shockwave rings leave it on every
// hit. A dot says whether the pitch tracker is sure. Double-click the card to switch pitch tracking on or off, the wheel turns Shape.
// Eight dials stand round the ring; TRACK and NEXT TYPE are the two buttons; everything else is in the drawer.
class CataclysmStage : public sk::rite::Stage
{
public:
    explicit CataclysmStage (CataclysmProcessor& p);

    cat::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDouble (juce::Point<float>) override;
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;

    CataclysmProcessor& typed;
    float levelSm = 0.0f, shake = 0.0f;
    int lastHits = -1;
    struct Wave { float age = 9.0f; float power = 0.0f; };
    std::array<Wave, 5> waves {};
    int nextWave = 0;
};

//==============================================================================
class CataclysmEditor : public sk::rite::Editor
{
public:
    explicit CataclysmEditor (CataclysmProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void toggleTrack();
    void nextType();

    CataclysmProcessor& typed;
    CataclysmStage stage;
    sk::rite::RiteButton* trackButton = nullptr;
};
