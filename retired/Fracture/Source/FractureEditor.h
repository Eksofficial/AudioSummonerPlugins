#pragma once

#include "FractureProcessor.h"
#include "SkRite.h"
#include "SkCard.h"
#include "SkRiteSound.h"
#include <array>
#include <functional>

//==============================================================================
// An old black card with a tile in the middle: the object, seen from the front, in 5 x 5 cells. Each hit lands on a cell (click the
// tile to choose where) and cracks it and the cells round it; a cell that has been hit a lot is dark and split, and a hit that
// finishes it throws the tile apart. Round it nine dials: Wear, Radius and Scatter on the left, Holes, Detune and Brittleness on
// the right, Rattle, Debris and Damage below. On the card: the Material, Collapse, STRIKE (plays your sound through it) and REPAIR.
// ARM INPUT keeps a hit whose stages (from whole to shattered) you can drag out.
class FractureStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    explicit FractureStage (FractureProcessor& p);

    frc::Dsp::View view {};
    bool haveView = false;
    std::function<void (const juce::File&)> onFile;   // a sound dropped on the card

    void paint (juce::Graphics& g) override { draw (g); }

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    static juce::Rectangle<float> tileRect()     { return { 150.0f, 70.0f, 220.0f, 220.0f }; }
    static juce::Rectangle<float> materialRect() { return { 150.0f, 30.0f, 104.0f, 18.0f }; }
    static juce::Rectangle<float> collapseRect() { return { 262.0f, 30.0f, 108.0f, 18.0f }; }
    static juce::Rectangle<float> strikeRect()   { return { 150.0f, 296.0f, 104.0f, 16.0f }; }
    static juce::Rectangle<float> repairRect()   { return { 262.0f, 296.0f, 108.0f, 16.0f }; }

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent&) override;
    void drawTile (juce::Graphics& g);

    FractureProcessor& typed;
    juce::Image card;
    bool built = false, dropping = false;
    std::array<float, frc::kCells> cellSm {};
    float flash = 0.0f, shatterSm = 0.0f;
    int lastHits = -1;
};

//==============================================================================
class FractureEditor : public sk::rite::Editor
{
public:
    explicit FractureEditor (FractureProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;

    FractureProcessor& typed;
    FractureStage stage;
    sk::rite::SoundBox<FractureProcessor> sound;
    sk::rite::TakeSet<FractureProcessor> set;
    sk::rite::DragSet chip;
    sk::rite::RiteButton* armButton = nullptr;
    int lastCaptures = -1, msgTicks = 0;
    juce::String msg;
};
