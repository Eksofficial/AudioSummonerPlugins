#pragma once

#include "AugurProcessor.h"
#include "SkRite.h"
#include "SkRiteSound.h"
#include <array>
#include <vector>

//==============================================================================
// An augur's night sky on an old black card with a worn gold border. Your recording is the ring, read clockwise
// from the top. Every event the augur found in it is a mark on the ring (further out when it is longer, paler
// when it is brighter, bigger and haloed when it is rare). When one is placed, a bird flies from the eye to its
// mark. The mist under the sky is the bed. Drop a sound on it.
class AugurStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    explicit AugurStage (AugurProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    std::function<void (const juce::File&)> onFile;
    aug::Dsp::View view {};
    bool haveView = false;

    void paint (juce::Graphics& g) override { draw (g); }   // no ritual circle: the card is the picture

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;
    void stageDouble (juce::Point<float>) override { typed.sendCommand (aug::cmdOmen); }
    void build();

    AugurProcessor& typed;
    juce::Image card;
    bool built = false, dropping = false;
    float bedSm = 0.0f, evSm = 0.0f;
    std::array<float, aug::kMaxEv> fly {};     // 0..1: a bird on its way to each mark
    std::array<float, aug::kMaxEv> lastFlash {};
};

//==============================================================================
class AugurEditor : public sk::rite::Editor
{
public:
    explicit AugurEditor (AugurProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    AugurProcessor& typed;
    AugurStage stage;
    sk::rite::SoundBox<AugurProcessor> sound;
    sk::rite::RiteButton* armButton = nullptr;
    std::array<sk::rite::Node*, 8> nodes8 {};
    int lastCaptures = -1;
    juce::String msg;
    int msgTicks = 0;
};
