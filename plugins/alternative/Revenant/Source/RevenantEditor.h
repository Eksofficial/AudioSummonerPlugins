#pragma once

#include "RevenantProcessor.h"
#include "SkRite.h"
#include "SkRiteSound.h"
#include <vector>

//==============================================================================
// The vigil. The disc is a strip of time: the last few seconds of what comes out, the voice as pale columns and
// the swell as dark violet ones, 'now' at the right. Each swell climbs toward the voice it announces. Drop a sound
// on it to render it with its swells (drag the result out).
class RevenantStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    explicit RevenantStage (RevenantProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    std::function<void (const juce::File&)> onFile;
    std::vector<float> wave;       // the sound's peaks, set by the editor
    rev::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;

    RevenantProcessor& typed;
    float levelSm = 0.0f, stateSm = 0.0f;
    bool dropping = false;
};

//==============================================================================
class RevenantEditor : public sk::rite::Editor
{
public:
    explicit RevenantEditor (RevenantProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    RevenantProcessor& typed;
    RevenantStage stage;
    sk::rite::SoundBox<RevenantProcessor> sound;
    sk::rite::TakeSet<RevenantProcessor> set;
    sk::rite::DragSet chip;
    sk::rite::RiteButton* soloButton = nullptr;
    sk::rite::RiteButton* armButton = nullptr;
    sk::rite::RiteButton* playButton = nullptr;
    sk::rite::RiteButton* modeButton = nullptr;
    std::vector<sk::rite::Node*> revNodes, tenNodes;   // the ring of the swell, and the ring of Tension: one shows at a time
    int lastCaptures = -1;
    juce::String msg;
    int msgTicks = 0;
};
