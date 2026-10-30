#pragma once

#include "PolymorphProcessor.h"
#include "SkCantrip.h"

namespace poly
{
    class PolymorphPasture : public sk::cantrip::Scene
    {
    public:
        explicit PolymorphPasture (PolymorphProcessor& p);

    private:
        void update (float dt) override;
        void render (sk::cantrip::Pix& px) override;
        void sceneDown (juce::Point<float> p, const juce::MouseEvent& e) override;

        struct Critter { float x, y, vx, vy, bob; int type; bool flip; float poof; };
        std::vector<Critter> critters;
        
        struct Particle { float x, y, vx, vy, life; uint32_t c; };
        std::vector<Particle> parts;

        PolymorphProcessor& typed;
        poly::Dsp::View view {};
        std::array<sk::cantrip::Sprite, 6> critterSpr;
        sk::cantrip::Sprite wizardSpr, wandBeamSpr, puffSpr;
        juce::Random rnd;
        std::vector<uint32_t> background;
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
}
