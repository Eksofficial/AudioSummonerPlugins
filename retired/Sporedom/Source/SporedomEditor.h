#pragma once

#include "SporedomProcessor.h"
#include "SporedomArt.h"
#include "SkCantrip.h"

//==============================================================================
// The village: a 448 x 252 cross-section (see SporedomArt.h). While audio plays the folk are where the simulation
// puts them; when nothing plays (or the village is paused) the simulation is still, so the folk stroll about on their
// own, which is only drawing: nothing they do then changes the village or the sound.
class SporedomScene : public sk::cantrip::Scene
{
public:
    explicit SporedomScene (SporedomProcessor& p);

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override;

    struct Idle { float x = 0, target = 0, wait = 0; };

    SporedomProcessor& typed;
    spdm::Dsp::View view {};
    bool haveView = false;
    spda::Art art;
    std::vector<spda::Col> frame;
    std::array<Idle, spd::kMaxVill> idle {};
    float shade = 1.0f;
    juce::Random rnd { 17 };
};

//==============================================================================
class SporedomEditor : public sk::cantrip::Editor
{
public:
    explicit SporedomEditor (SporedomProcessor& p);

private:
    void tick() override;
    void footer (juce::String& left, juce::String& right) override;

    SporedomProcessor& typed;
    SporedomScene scene;
    sk::cantrip::BigButton* pauseButton = nullptr;
    int armed = 0;   // counts down (in ticks) after the first press of NEW VILLAGE
};
