#pragma once

#include "OuroborosProcessor.h"
#include "SkRite.h"
#include "SkRiteSound.h"
#include <array>
#include <vector>

//==============================================================================
// The serpent. Your sound is drawn round the ring as a waveform; the stretch
// that becomes the loop is lit, and where its tail meets its head the serpent
// bites: the join. While you audition, a spark runs round the loop. Drop a
// sound on it.
class OuroborosStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    explicit OuroborosStage (OuroborosProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    std::function<void (const juce::File&)> onFile;
    std::vector<float> wave;       // the sound's peaks, set by the editor
    our::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDouble (juce::Point<float>) override { typed.sendCommand (our::cmdPlay); }

    OuroborosProcessor& typed;
    float levelSm = 0.0f, joinSm = 0.0f, startSm = 0.0f, endSm = 1.0f, seamSm = 0.0f, headSm = 0.0f;
    bool dropping = false;
};

//==============================================================================
class OuroborosEditor : public sk::rite::Editor
{
public:
    explicit OuroborosEditor (OuroborosProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    OuroborosProcessor& typed;
    OuroborosStage stage;
    sk::rite::SoundBox<OuroborosProcessor> sound;
    sk::rite::TakeSet<OuroborosProcessor> set;
    sk::rite::DragSet chip;
    sk::rite::RiteButton* armButton = nullptr;
    sk::rite::RiteButton* playButton = nullptr;
    std::array<sk::rite::Node*, 6> nodes6 {};
    int lastCaptures = -1;
    juce::String msg;
    int msgTicks = 0;
};
