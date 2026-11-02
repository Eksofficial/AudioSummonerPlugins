#pragma once

#include "MyconidProcessor.h"
#include "SkUI.h"
#include <vector>

//==============================================================================
// The forest at night. The floor is made of thousands of specks of light; the
// Fairy Ring of stones lies on it, and a beam walks the ring in time with the
// host. Every spore the engine releases rises as a glowing orb (higher pitch,
// higher it floats). Click a stone to toggle that step, click the forest floor
// to sow a puff of spores. The colour is the caste: teal Rapport, moss
// Pacifying, violet Hallucinogen, ember Animating; Taint turns it magenta.
class MyconidMap : public sk::ui::MapBase
{
public:
    explicit MyconidMap (MyconidProcessor& p);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;

private:
    struct FloorSpeck { float u, t, sx, sy, size, seed; };
    struct Orb { float x, floorY, peak, age, dur, size; int caste, kind; float sway; };
    struct Ripple { float u, t, r, a; };
    struct Mote { float x, y, vx, vy, a, ph; };

    void tick() override;
    void rebuild();
    void buildForest();
    void spawnOrb (const myc::Dsp::GrainEv& e);

    juce::Point<float> floorPt (float u, float t) const;
    juce::Point<float> stepPoint (int k, int n) const;     // the stone on the floor
    juce::Point<float> nodePoint (int i, int active) const;
    juce::Point<float> sovereignBase() const;
    int stepAt (juce::Point<float> p) const;
    void setStep (int index, bool on);

    void drawSovereign (juce::Graphics& g, juce::Colour c);
    void drawHud (juce::Graphics& g, juce::Colour c);

    MyconidProcessor& typed;
    myc::Dsp::View view {};
    bool haveView = false;

    std::vector<FloorSpeck> floorSpecks;
    std::vector<Orb> orbs;
    std::vector<Ripple> ripples;
    std::vector<Mote> motes;
    juce::Image forest;
    int builtW = 0, builtH = 0;

    juce::Colour accent { 0xff3bf0c8 };
    float taintSm = 0.0f, capSm = 0.0f, inSm = 0.0f, meldSm = 0.0f, stepSm = 0.0f, echoSm = 0.0f;
    float beamX = 0.0f, beamFoot = 0.0f, beamLevel = 0.0f;
    std::array<float, 8> nodeSm {};
    float nodeAngle = 0.0f;
    int lastSerial = 0;
    int lastStep = -1;

    juce::Point<float> mouse { -100.0f, -100.0f };
    bool mouseIn = false;
    int hoverStep = -1;
    int paintValue = -1;
    float hintFade = 1.0f;
};

//==============================================================================
// The Fairy Ring pattern as a strip: click cells, or Euclid / Random / Clear / rotate.
class MyconidStrip : public juce::Component, private juce::Timer
{
public:
    explicit MyconidStrip (MyconidProcessor& p);
    ~MyconidStrip() override { stopTimer(); }

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override { paintValue = -1; }

private:
    void timerCallback() override { repaint(); }
    int cellAt (juce::Point<float> p) const;
    void setStep (int i, bool on);
    int stepCount() const;
    void applyPattern (const std::vector<bool>& s);
    std::vector<bool> current() const;

    MyconidProcessor& proc;
    sk::ui::TextButton bEuclid { "EUCLID" }, bRandom { "RANDOM" }, bClear { "CLEAR" }, bLeft { "<" }, bRight { ">" };
    int paintValue = -1;
    int euclidHits = 2;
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
