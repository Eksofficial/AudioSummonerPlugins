#pragma once

#include "PolymorphProcessor.h"
#include "SkCantrip.h"

namespace poly
{
    //==========================================================================
    // The apprentice's paddock at dusk: the flock grazes, hops, pecks and
    // flaps, chatters with your track, and the wizard zaps whoever you click.
    class PolymorphPasture : public sk::cantrip::Scene
    {
    public:
        explicit PolymorphPasture (PolymorphProcessor& p);

    private:
        void update (float dt) override;
        void render (sk::cantrip::Pix& px) override;
        void sceneDown (juce::Point<float> p, const juce::MouseEvent& e) override;
        void sceneMove (juce::Point<float> p) override;
        void sceneDrag (juce::Point<float> p, const juce::MouseEvent& e) override;
        void sceneUp (juce::Point<float> p, const juce::MouseEvent& e) override;
        bool onWizard (juce::Point<float> p) const;
        bool onUnicorn (juce::Point<float> p) const;
        void banner (sk::cantrip::Pix& px, const juce::String& text, uint32_t c, int y) const;

        void buildGlade();
        void pickTarget (int i);
        int critterAt (juce::Point<float> p) const;
        void puff (float x, float y, int n, uint32_t c);
        void zapLocal (int i);
        float altitude (int i) const;

        struct Critter
        {
            float x = 0, y = 0, tx = 0, ty = 0, vx = 0, vy = 0, wait = 0, phase = 0, hop = 0;
            float act = 0, poof = 0, hold = 0, zapIn = -1, say = 0, slime = 0, blink = 0, bounce = 0, pin = 0;
            float homeX = 120, homeY = 90;
            int shown = 0;
            bool flip = false, called = false;
        };
        struct Part { float x, y, vx, vy, life, max; uint32_t c; int kind; };   // 0 dot, 1 smoke, 2 note, 3 spark, 4 feather, 5 ember
        struct Slime { float x, y, life; };
        struct Fly { float x, y, ph, sp; };

        PolymorphProcessor& typed;
        poly::Dsp::View view {};
        bool haveView = false;
        std::vector<uint32_t> glade;
        std::vector<juce::Point<int>> stars;
        std::array<Critter, Dsp::kMaxAnimals> critters;
        std::vector<Part> parts;
        std::vector<Slime> slime;
        std::array<Fly, 12> flies {};
        std::array<std::array<sk::cantrip::Sprite, 2>, 6> critterSpr;
        std::array<sk::cantrip::Sprite, 2> unicornSpr;
        sk::cantrip::Sprite wizardSpr, wizardCastSpr, hatSpr;
        struct Unicorn { float x = 0, y = 0, vx = 0; bool on = false; } uni;
        float uniTimer = 12.0f, scatterT = 0.0f;
        int dragIdx = -1;
        bool dragging = false;
        juce::Point<float> downAt;
        int shownCount = -1, lastBackfires = -1, hover = -1, castTarget = -1;
        float castAge = 99.0f, backfireAge = 99.0f, chickenWizard = 0.0f, wizardHappy = 0.0f;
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
}
