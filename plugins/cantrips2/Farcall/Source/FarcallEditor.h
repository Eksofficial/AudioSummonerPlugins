#pragma once

#include "FarcallProcessor.h"
#include "SkRite.h"
#include "SkRiteSound.h"
#include <array>
#include <vector>

//==============================================================================
// The field. You stand at the middle; the sound is a bell out on the field.
// Drag it out (or in) to set the distance. A wall, a corner or water stands
// between you when the Barrier asks for one, and the waves reaching you lose
// their edge as the highs go. Drop a sound on it.
class FarcallStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    explicit FarcallStage (FarcallProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    std::function<void (const juce::File&)> onFile;
    fcl::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageDrag (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageUp (juce::Point<float>, const juce::MouseEvent&) override { dragEnd(); dragging = false; }
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;
    void stageDouble (juce::Point<float>) override { resetParam (fcl::pDistance); }

    juce::Point<float> sourcePos (float distPct) const;
    void follow (juce::Point<float> p);

    FarcallProcessor& typed;
    float levelSm = 0.0f, wetSm = 0.0f, wallSm = 0.0f, cornerSm = 0.0f, waterSm = 0.0f, glassSm = 0.0f, pipeSm = 0.0f, cutSm = 1.0f, hitSm = 0.0f;
    std::vector<float> waves;      // travelling rings, 0..1 along the way from the bell to you
    float waveT = 0.0f;
    bool dragging = false, dropping = false;
};

//==============================================================================
class FarcallEditor : public sk::rite::Editor
{
public:
    explicit FarcallEditor (FarcallProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    FarcallProcessor& typed;
    FarcallStage stage;
    sk::rite::SoundBox<FarcallProcessor> sound;
    sk::rite::TakeSet<FarcallProcessor> set;
    sk::rite::DragSet chip;
    sk::rite::RiteButton* sweepButton = nullptr;
    bool sweeping = false;
    float sweepFrom = 0.0f;
    juce::uint32 sweepStart = 0;
    std::array<sk::rite::Node*, 7> nodes7 {};
    int lastCaptures = -1;
    juce::String msg;
    int msgTicks = 0;
};
