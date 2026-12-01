#pragma once

#include "ReachProcessor.h"
#include "SkRite.h"
#include "SkRiteSound.h"
#include <vector>

//==============================================================================
// A pixel plate. Behind everything the machine's picture of the voice scrolls by: a spectrogram in blocks (the Bands, Frame Hold and
// Colours you set are the size and the colours of its pixels). Two pixel hands reach for each other from either side, a human one in
// pink and a machine one in purple; Reach is the gap between their fingertips, and a spark jumps in it. The headline is a small homage
// to the picture it came from: bold, slanted, in purple, with its last letter set apart.
class ReachStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    explicit ReachStage (ReachProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    void paint (juce::Graphics& g) override { draw (g); }

    std::function<void (const juce::File&)> onFile;
    rch::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void drawHand (juce::Graphics& g, float tipX, float tipY, int dir, bool robot, float glowAmt);
    void drawSpark (juce::Graphics& g, juce::Point<float> at, float amt, float zone);

    ReachProcessor& typed;
    float reachSm = 0.5f, sparkSm = 0.0f, levelSm = 0.0f;
    bool dropping = false;
};

//==============================================================================
class ReachEditor : public sk::rite::Editor
{
public:
    explicit ReachEditor (ReachProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;

    ReachProcessor& typed;
    ReachStage stage;
    sk::rite::SoundBox<ReachProcessor> sound;
    sk::rite::TakeSet<ReachProcessor> set;
    sk::rite::DragSet chip;
    sk::rite::RiteButton* armButton = nullptr;
    sk::rite::RiteButton* playButton = nullptr;
    int lastCaptures = -1;
    juce::String msg;
    int msgTicks = 0;
};
