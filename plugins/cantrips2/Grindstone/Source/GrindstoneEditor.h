#pragma once

#include "GrindstoneProcessor.h"
#include "SkRite.h"
#include "SkRiteSound.h"
#include <array>
#include <vector>

//==============================================================================
// The wheel. Your sound is drawn round the ring as a waveform and a flame
// stands on it where the playhead is: drag round the ring to move through the
// sound, and the little slice under the flame keeps playing. Moths gather
// round the flame, each reading the sound a little way off. Drop a sound on it.
class GrindstoneStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    explicit GrindstoneStage (GrindstoneProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    std::function<void (const juce::File&)> onFile;
    std::vector<float> wave;       // the sound's peaks, set by the editor
    grn::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageDrag (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageUp (juce::Point<float>, const juce::MouseEvent&) override { dragEnd(); dragging = false; }
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;
    void stageDouble (juce::Point<float>) override { resetParam (grn::pPos); }

    static float angleOf (juce::Point<float> p);

    GrindstoneProcessor& typed;
    float levelSm = 0.0f, posSm = 0.0f, lastAng = 0.0f, accum = 0.0f, hubX = 0.0f;
    bool hubDrag = false;
    std::array<float, grn::kMoths> mAng {}, mAmp {};
    bool dragging = false, dropping = false;
};

//==============================================================================
class GrindstoneEditor : public sk::rite::Editor
{
public:
    explicit GrindstoneEditor (GrindstoneProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void setRun (bool on);

    GrindstoneProcessor& typed;
    GrindstoneStage stage;
    sk::rite::SoundBox<GrindstoneProcessor> sound;
    sk::rite::RiteButton* armButton = nullptr;
    sk::rite::RiteButton* runButton = nullptr;
    std::array<sk::rite::Node*, 9> nodes9 {};
    int lastCaptures = -1;
    juce::String msg;
    int msgTicks = 0;
};
