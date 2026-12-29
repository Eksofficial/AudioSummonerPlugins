#pragma once

#include "ReachProcessor.h"
#include "SkRite.h"
#include "SkRiteSound.h"
#include <vector>

//==============================================================================
// A pixel plate. Behind everything the machine's picture of the voice scrolls by: a spectrogram in blocks (the Bands, Frame Hold and
// Colours you set are the size and the colours of its pixels). Under it stand the two machines (Pixel, The Core): press one to choose who
// answers. The Core is a voice from Liturgy, so its hand is Liturgy's green. Two pixel hands reach for each other from either side, a human one in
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
    bool core() const { return param (rch::pMachine) > 0.5f; }
    static juce::Rectangle<float> machineRect (int i) { return { 30.0f + 238.0f * (float) i, 268.0f, 230.0f, 30.0f }; }
    int machineAt (juce::Point<float> p) const { for (int i = 0; i < 2; ++i) if (machineRect (i).contains (p)) return i; return -1; }
    void stageDown (juce::Point<float> p, const juce::MouseEvent&) override;
    void stageMove (juce::Point<float> p) override;
    void drawMachines (juce::Graphics& g);
    int hot = -1;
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
    void showMachine();

    ReachProcessor& typed;
    ReachStage stage;
    sk::rite::SoundBox<ReachProcessor> sound;
    sk::rite::TakeSet<ReachProcessor> set;
    sk::rite::DragSet chip;
    sk::rite::Node* pixelDials[3] {}, * coreDials[3] {};   // the middle three belong to the machine
    sk::rite::RiteButton* more = nullptr;
    int shown = -1;
    int lastCaptures = -1;
    juce::String msg;
    int msgTicks = 0;
};
