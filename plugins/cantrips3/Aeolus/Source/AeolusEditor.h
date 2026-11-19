#pragma once

#include "AeolusProcessor.h"
#include "AeolusArt.h"
#include "SkRite.h"
#include "SkCard.h"
#include "SkAB.h"
#include <array>

//==============================================================================
// An old black card with a worn gold border and a harp in verdigris stipple. Each string is a band. Every string carries two
// points: a Calm one (verdigris, on its left) and a Gale one (gold, on its right): drag them up or down for the gain at that
// frequency when the sound is quiet and when it is loud. Two curves join them. A cream ribbon is the gain being applied now,
// and the wind (the morph from Calm to Gale, following how loud the sound is) blows across the strings.
class AeolusStage : public sk::rite::Stage
{
public:
    explicit AeolusStage (AeolusProcessor& p);

    aeo::Dsp::View view {};
    bool haveView = false;
    juce::String hoverText;

    void paint (juce::Graphics& g) override { draw (g); }   // no ritual circle: the card is the picture

    static float stringX (int b) { return aeo::art::stringX0 + aeo::art::stringDx * (float) b; }
    static float yOf (float db) { return 190.0f - db * 5.0f; }
    static float dbOf (float y) { return (190.0f - y) / 5.0f; }

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageDrag (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageUp (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageMove (juce::Point<float> p) override;
    void stageWheel (juce::Point<float> p, const juce::MouseWheelDetails& w) override;
    void stageDouble (juce::Point<float> p) override;

    static juce::Rectangle<float> followRect()  { return { 56.0f, 20.0f, 122.0f, 18.0f }; }
    static juce::Rectangle<float> processRect() { return { 186.0f, 20.0f, 104.0f, 18.0f }; }
    static juce::Rectangle<float> matchRect()   { return { 298.0f, 20.0f, 92.0f, 18.0f }; }
    static juce::Rectangle<float> deltaRect()   { return { 56.0f, 42.0f, 92.0f, 18.0f }; }
    static juce::Rectangle<float> speakerRect() { return { 156.0f, 42.0f, 134.0f, 18.0f }; }
    static juce::Rectangle<float> abRect (int slot) { return { 298.0f + 48.0f * (float) slot, 42.0f, 44.0f, 18.0f }; }

    struct Pt { int band = -1; bool gale = false; };
    Pt pointAt (juce::Point<float> p) const;
    int paramOf (const Pt& pt) const { return pt.gale ? aeo::galeParam (pt.band) : aeo::calmParam (pt.band); }

    struct Gust { float x = 0, y = 0, vx = 0, life = 0, max = 1; };

    AeolusProcessor& typed;
    sk::ABSlots ab;
    juce::Image card, harp;
    bool built = false;
    Pt hover, active;
    float dragY0 = 0.0f, otherStart = 0.0f; bool dragBoth = false, dragging = false;
    std::array<Gust, 80> wind {};
    int nextWind = 0;
    uint32_t rng = 4242u;
    float morphSm = 0.0f;
    std::array<float, aeo::kBands> gainSm {}, bandSm {};
    float rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng >> 8) * (1.0f / 16777216.0f); }
};

//==============================================================================
class AeolusEditor : public sk::rite::Editor
{
public:
    explicit AeolusEditor (AeolusProcessor& p);

private:
    void tick() override {}
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;
    void flatten();
    void swapCurves();

    AeolusProcessor& typed;
    AeolusStage stage;
};
