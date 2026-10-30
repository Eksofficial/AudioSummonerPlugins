#pragma once

#include "PolymorphProcessor.h"
#include "SkCantrip.h"

// The Pasture: creatures graze and wander; click to zap and polymorph!
class PolymorphPasture : public sk::cantrip::Scene
{
public:
    explicit PolymorphPasture (PolymorphProcessor& p);

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override;
    void sceneDown (juce::Point<float> p, const juce::MouseEvent& e) override;

    struct Critter
    {
        float x = 0, y = 0, vx = 0, vy = 0, bob = 0;
        int type = 0; // 0=sheep, 1=frog, 2=chicken, 3=snail, 4=pig, 5=drake
        float poof = 0;
    };

    PolymorphProcessor& typed;
    poly::Dsp::View view {};
    std::vector<Critter> critters;
    std::array<sk::cantrip::Sprite, 6> critterSpr;
    sk::cantrip::Sprite wizardSpr, wandBeamSpr;
    juce::Random rnd;
};

class PolymorphEditor : public sk::cantrip::Editor
{
public:
    explicit PolymorphEditor (PolymorphProcessor& p);

private:
    void footer (juce::String& left, juce::String& right) override;
    PolymorphProcessor& typed;
    PolymorphPasture pasture;
};
