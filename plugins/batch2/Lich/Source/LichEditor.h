#pragma once

#include "LichProcessor.h"
#include "SkUI.h"
#include <array>
#include <vector>

//==============================================================================
// The plate of the grand Hand (860 x 212): the creature list on the left, the scene in the middle, what you hear on the right.
// What you've become, cut in wood: a cowled figure in black ink and one vermilion, standing between hatched hills in a halo of
// runes. Its eye opens with your voice, its fur bristles with the growl, the pack stands beside it as ghosts and the voice
// underneath is the big shape behind it. Drag up and down for pitch, sideways for size.
class LichMap : public sk::ui::MapBase
{
public:
    explicit LichMap (LichProcessor& p);

    // plate coordinates: the creature list's backing, the scene (the part you drag), the panel on the right
    static inline const juce::Rectangle<int> listPanel  { 8, 8, 164, 196 };
    static inline const juce::Rectangle<int> sceneRect  { 176, 0, 262, 212 };
    static inline const juce::Rectangle<int> hearPanel { 442, 8, 410, 196 };

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }   // the hint shows only while the mouse is over the picture
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    void tick() override;
    void buildArt();
    void paintScene (juce::Graphics& g);
    void drawField (juce::Graphics& g);
    void drawHalo (juce::Graphics& g, juce::Point<float> c, float scale, float alpha, float spin);
    void drawFigure (juce::Graphics& g, juce::Point<float> c, float s, int creature, float alpha);

    struct Blade { float x, y, len, ph; };
    struct Fur { float x, t, len, lean; };

    LichProcessor& typed;
    lch::Dsp::View view {};
    bool haveView = false;
    float jaw = 0.0f, eyes = 0.0f, haloAngle = 0.0f, bristle = 0.0f;

    // the scene's strokes, built once for the size of the plate
    int artW = 0, artH = 0;
    float groundY = 0.0f, sc = 1.0f;   // sc: the scene's scale (the old map was 340 high)
    juce::Path hillL, hillR;
    std::vector<Blade> grass;
    std::array<juce::Path, 12> haloGroup;
    std::vector<Fur> fur;
};

//==============================================================================
class LichEditor : public sk::ui::Editor
{
public:
    explicit LichEditor (LichProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openExtras();

    LichMap map;
    sk::ui::GearPopup popup;
};
