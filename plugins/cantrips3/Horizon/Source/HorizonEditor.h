#pragma once

#include "HorizonProcessor.h"
#include "SkRite.h"
#include "SkRiteSound.h"
#include <vector>

//==============================================================================
// A plate in black and white. The black hole stands in a frame of fine lines with its disc of streaks seen edge-on and its light
// bent over and under it; the disc turns faster and the hole grows as the sound falls in. Under it the plugin's name in a big
// serif that is eaten by the Decay setting (and by the erosion while it plays). Drop a sound on the plate to fall with it.
class HorizonStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    explicit HorizonStage (HorizonProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    void paint (juce::Graphics& g) override { draw (g); }

    std::function<void (const juce::File&)> onFile;
    hzn::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void drawHole (juce::Graphics& g, juce::Rectangle<float> plate, float u, float erode, float lvl);
    void drawWord (juce::Graphics& g, juce::Rectangle<float> r, float erode);

    HorizonProcessor& typed;
    float levelSm = 0.0f, uSm = 0.0f, rateSm = 1.0f, erodeSm = 0.0f;
    double phase = 0.0;
    bool dropping = false;
};

//==============================================================================
class HorizonEditor : public sk::rite::Editor
{
public:
    explicit HorizonEditor (HorizonProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;

    HorizonProcessor& typed;
    HorizonStage stage;
    sk::rite::SoundBox<HorizonProcessor> sound;
    sk::rite::TakeSet<HorizonProcessor> set;
    sk::rite::DragSet chip;
    sk::rite::RiteButton* armButton = nullptr;
    sk::rite::RiteButton* playButton = nullptr;
    int lastCaptures = -1;
    int playAfter = -1;   // a dropped file plays once the engine has its memory (the view's memVersion moves on)
    juce::String msg;
    int msgTicks = 0;
};
