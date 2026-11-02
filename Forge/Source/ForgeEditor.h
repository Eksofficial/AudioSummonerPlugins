#pragma once

#include "ForgeProcessor.h"
#include "SkUI.h"
#include <vector>

namespace frg
{
    //==========================================================================
    // The foundry floor. What you see depends on the engine:
    //   Ironclad: a train of gears that chug with your sound, a hydraulic
    //             hammer that falls on every Clunk, steam, a furnace that goes
    //             from red to white with Heat. Drag: left/right Pressure, up/down Heat.
    //   Mycelium: a glowing hyphae tree that grows with Growth, spores rising
    //             from its tips, parasite crackles along its cords.
    //             Drag: Growth, Spores.
    //   Crucible: a cauldron of Lead, Mercury, Gold or Vitriol (click the chips),
    //             bubbling with your sound; the bubbles shrink as Melt goes up.
    //             Drag: Shift, Melt.
    class ForgeMap : public sk::ui::MapBase
    {
    public:
        explicit ForgeMap (ForgeProcessor& p);
        ~ForgeMap() override = default;

        void paint (juce::Graphics& g) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent&) override { dragEnd(); }
        void mouseDoubleClick (const juce::MouseEvent& e) override;

    private:
        struct Spark { float x, y, vx, vy, life, maxLife, size; bool strike; };
        struct Puff  { float x, y, vx, vy, r, life; };
        struct Bubble { float x, y, r, vy, life; };
        struct Seg { float x0, y0, x1, y1; int level; float phase; };

        void tick() override;
        void emitSparks (juce::Point<float> at, int n, bool strike);
        void buildTree();
        juce::Rectangle<float> chipRect (int i) const;

        void paintBackdrop (juce::Graphics& g);
        void paintIronclad (juce::Graphics& g);
        void paintMycelium (juce::Graphics& g);
        void paintCrucible (juce::Graphics& g);
        void paintHud (juce::Graphics& g);
        void paintSparks (juce::Graphics& g);

        ForgeProcessor& typed;
        frg::Dsp::View view {};
        bool haveView = false;

        std::vector<Spark> sparks;
        std::vector<Puff> puffs;
        std::vector<Bubble> bubbles;
        std::vector<Seg> tree;

        float envSm = 0.0f, clunkSm = 0.0f, hitSm = 0.0f, steamSm = 0.0f, crackleSm = 0.0f, levelSm = 0.0f;
        float gearAngle = 0.0f;
        float lastHit = 0.0f;
        int dragMode = -1;
        juce::Point<float> dragStart;
        float modeFade = 1.0f;
        int shownMode = 0;
    };

    //==========================================================================
    class ForgeEditor : public sk::ui::Editor
    {
    public:
        explicit ForgeEditor (ForgeProcessor& p);
        ~ForgeEditor() override = default;

    private:
        void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
        void tabChanged (int index) override;
        void tick() override;

        ForgeProcessor& typed;
        ForgeMap forgeMap;
        bool ready = false;
        int tabNow = 0;
    };
}
