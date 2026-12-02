#pragma once

#include "GallowsProcessor.h"
#include "SkRite.h"
#include "SkRiteSound.h"
#include <vector>

//==============================================================================
// The gallows. The disc is the whole stroke of time: the arc rising to the blow (the curve follows Shape), the
// hush as a gap, the blow and its aftermath after it. A marker runs along it while you audition. Drop a sound on
// it to build from it (drag out the full take, the build only or the blow only).
class GallowsStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    explicit GallowsStage (GallowsProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    std::function<void (const juce::File&)> onFile;
    gal::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;

    GallowsProcessor& typed;
    float levelSm = 0.0f, posSm = 0.0f;
    bool dropping = false;
};

//==============================================================================
class GallowsEditor : public sk::rite::Editor
{
public:
    explicit GallowsEditor (GallowsProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    GallowsProcessor& typed;
    GallowsStage stage;
    sk::rite::SoundBox<GallowsProcessor> sound;
    sk::rite::TakeSet<GallowsProcessor> set;
    sk::rite::DragSet chip;
    sk::rite::RiteButton* armButton = nullptr;
    sk::rite::RiteButton* playButton = nullptr;
    sk::rite::RiteButton* snapButton = nullptr;
    int lastCaptures = -1;
    juce::String msg;
    int msgTicks = 0;
};
