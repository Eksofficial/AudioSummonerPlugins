#pragma once

#include "DwindlingProcessor.h"
#include "SkRite.h"
#include "SkCard.h"
#include "SkRiteSound.h"
#include <array>
#include <functional>

//==============================================================================
// An old black card. In the middle a gauge: a needle that falls from healthy to dead (a green arc, then amber, then red), with a
// flicker and a crack when a dropout happens. Under it the Course drawn as a curve, a dot walking along it while it runs, and the
// scar as a line the curve cannot go under. Pills for the Mode (Radio or Machine), the Device and the Course; RUN and REPAIR.
// Six dials: Health, Noise, Dropouts, Grit, Sag and Dullness. ARM INPUT keeps a sound whose exports (clean to dead, and the
// whole course) you can drag out.
class DwindlingStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    explicit DwindlingStage (DwindlingProcessor& p);

    bro::Dsp::View view {};
    bool haveView = false;
    std::function<void (const juce::File&)> onFile;

    void paint (juce::Graphics& g) override { draw (g); }
    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    static juce::Rectangle<float> modeRect()    { return { 38.0f, 20.0f, 96.0f, 18.0f }; }
    static juce::Rectangle<float> deviceRect()  { return { 142.0f, 20.0f, 116.0f, 18.0f }; }
    static juce::Rectangle<float> courseRect()  { return { 266.0f, 20.0f, 150.0f, 18.0f }; }
    static juce::Rectangle<float> runRect()     { return { 38.0f, 284.0f, 90.0f, 18.0f }; }
    static juce::Rectangle<float> repairRect()  { return { 136.0f, 284.0f, 90.0f, 18.0f }; }
    static juce::Rectangle<float> graphRect()   { return { 60.0f, 206.0f, 400.0f, 66.0f }; }

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent&) override;

    DwindlingProcessor& typed;
    juce::Image card;
    bool built = false, dropping = false;
    float needle = 1.0f, flick = 0.0f;
    int lastDrops = -1;
};

//==============================================================================
class DwindlingEditor : public sk::rite::Editor
{
public:
    explicit DwindlingEditor (DwindlingProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;

    DwindlingProcessor& typed;
    DwindlingStage stage;
    sk::rite::SoundBox<DwindlingProcessor> sound;
    sk::rite::TakeSet<DwindlingProcessor> set;
    sk::rite::DragSet chip;
    sk::rite::RiteButton* armButton = nullptr;
    int lastCaptures = -1, msgTicks = 0;
    juce::String msg;
};
