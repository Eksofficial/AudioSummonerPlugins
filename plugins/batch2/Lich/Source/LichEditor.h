#pragma once

#include "LichProcessor.h"
#include "SkUI.h"
#include <array>
#include <vector>

//==============================================================================
// What you've become, cut in wood: a cowled figure in black ink and one vermilion,
// standing between hatched hills in a halo of runes. Its eye opens with your voice and
// burns with the rasp, its fur bristles with the growl, the Dead are rings of runes,
// and rot chips it all away. Drag up and down for pitch, sideways for rot.
class LichMap : public sk::ui::MapBase
{
public:
    explicit LichMap (LichProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

private:
    void tick() override;
    void buildArt();
    void drawField (juce::Graphics& g);
    void drawHalo (juce::Graphics& g, juce::Point<float> c, float scale, float alpha, float spin, float chip);
    void drawFigure (juce::Graphics& g, juce::Point<float> c, float s, int creature, float alpha);

    struct Blade { float x, y, len, ph; };
    struct Fur { float x, t, len, lean; };

    LichProcessor& typed;
    lch::Dsp::View view {};
    bool haveView = false;
    float jaw = 0.0f, eyes = 0.0f, haloAngle = 0.0f, bristle = 0.0f, barkS = 0.0f;

    // the scene's strokes, built once for the size of the map
    int artW = 0, artH = 0;
    float groundY = 0.0f;
    juce::Path hillL, hillR;
    std::vector<Blade> grass;
    std::array<juce::Path, 12> haloGroup;
    std::vector<Fur> fur;
};

//==============================================================================
// The signal chain at a glance (the CHAIN tab): the input, the creature, the twelve modules with how much of each is
// on, and the output. Click a row to go to its page.
class LichChain : public juce::Component, private juce::Timer
{
public:
    LichChain (sk::SkProcessorBase& p, std::function<void (int)> goToTab) : proc (p), go (std::move (goToTab)) { startTimerHz (8); }
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override { setMouseCursor (rowAt (e.y) >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); }
    static constexpr int kRowH = 22, kRows = 15;
private:
    void timerCallback() override { if (isShowing()) repaint(); }
    int rowAt (int y) const { const int r = y / kRowH; return r >= 0 && r < kRows ? r : -1; }
    sk::SkProcessorBase& proc;
    std::function<void (int)> go;
};

//==============================================================================
class LichEditor : public sk::ui::Editor
{
public:
    explicit LichEditor (LichProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    LichProcessor& typed;
    LichMap map;
};
