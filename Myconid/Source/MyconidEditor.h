#pragma once

#include "MyconidProcessor.h"
#include "SkUI.h"
#include <vector>

//==============================================================================
// The Underdark Myconid Cavern Map:
// The Myconid Sovereign stands at the center, its bioluminescent cap breathing
// with your sound. An intricate network of mycelial hyphae connects to satellite
// mushroom colonies, pulsing with light as audio travels along the root paths.
// Floating spore clouds drift through the subterranean atmosphere.
// Features Circle Dance tempo rings, Zuggtmoy's Taint visual corruption, and
// Fairy Ring orbital vortex swirling.
class MyconidMap : public sk::ui::MapBase
{
public:
    explicit MyconidMap (MyconidProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

private:
    struct Spore
    {
        float x = 0.0f, y = 0.0f;
        float vx = 0.0f, vy = 0.0f;
        float radius = 1.5f;
        float alpha = 0.7f;
        float phase = 0.0f;
        float orbitDist = 0.0f;
        float orbitAngle = 0.0f;
        int type = 0; // 0=cyan, 1=violet, 2=gold, 3=emerald
    };

    void tick() override;
    void initSpores();
    void emitBurst (juce::Point<float> origin, int count);

    // Painting helper layers
    void drawCavernBackdrop (juce::Graphics& g, juce::Rectangle<float> b, juce::Colour bioGlow);
    void drawStalactites (juce::Graphics& g, juce::Rectangle<float> b, juce::Colour bioGlow);
    void drawFairyRing (juce::Graphics& g, juce::Point<float> c, juce::Colour bioGlow);
    void drawMossyGround (juce::Graphics& g, juce::Rectangle<float> b);
    void drawHyphaeNetwork (juce::Graphics& g, juce::Point<float> root, juce::Colour bioGlow);
    void drawSovereign (juce::Graphics& g, juce::Point<float> c, float scale, juce::Colour bioGlow);
    void drawSatelliteColonies (juce::Graphics& g, juce::Rectangle<float> b, juce::Colour bioGlow);
    void drawSporeParticles (juce::Graphics& g, juce::Point<float> c, juce::Colour bioGlow);

    MyconidProcessor& typed;
    myc::Dsp::View view {};
    bool haveView = false;

    float capBreath = 0.0f;
    float meldGlow = 0.0f;
    float rotJitter = 0.0f;
    float taintAnim = 0.0f;
    float burstTrigger = 0.0f;
    float fairyRingPulse = 0.0f;

    static constexpr int kMaxSpores = 72;
    std::vector<Spore> spores;
    bool sporesInit = false;
};

//==============================================================================
class MyconidEditor : public sk::ui::Editor
{
public:
    explicit MyconidEditor (MyconidProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    MyconidProcessor& typed;
    MyconidMap map;
};
