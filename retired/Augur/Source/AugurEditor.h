#pragma once

#include "AugurProcessor.h"
#include "SkRite.h"
#include "SkRiteSound.h"
#include <array>
#include <vector>

//==============================================================================
// An augur's night sky on an old black card with a worn gold border. The ring is the room: nine spokes, low to high,
// each a band of its sound. The pale mark is the floor the augur learned, the cream bar is what the track holds
// right now, and the gold light at the tip is how much the augur is filling in. The mist under the sky rises when
// tone is being added. Drop a room tone on it.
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
    void stageDouble (juce::Point<float>) override { setParam (aug::pSolo, param (aug::pSolo) > 0.5f ? 0.0f : 1.0f); }
    void build();

    AugurProcessor& typed;
    juce::Image card;
    bool built = false, dropping = false;
    float fillSm = 0.0f;
    std::array<float, aug::kBands> inSm {}, gSm {};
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
    std::array<sk::rite::Node*, 7> nodes7 {};
    int lastCaptures = -1;
    juce::String msg;
    int msgTicks = 0;
};
