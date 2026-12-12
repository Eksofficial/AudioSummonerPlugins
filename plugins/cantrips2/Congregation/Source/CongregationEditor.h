#pragma once

#include "CongregationProcessor.h"
#include "SkRite.h"
#include "SkRender.h"
#include "SkRiteSound.h"
#include <array>
#include <vector>

//==============================================================================
// The vigil. You stand at the middle; the faithful stand around you, where the
// engine really puts them: near in a tight ring, far out in the dark. Each
// carries a candle that flares when they sing. The cadence is a hand sweeping
// the outer ring; the breath ring swells with the rite. Drag up and down to
// raise their fervour, use the wheel for how many there are.
class CongregationStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    explicit CongregationStage (CongregationProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    std::function<void (const juce::File&)> onFile;
    std::vector<float> wave;       // your voice's peaks, set by the editor

    cng::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageDrag (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageUp (juce::Point<float>, const juce::MouseEvent&) override { dragEnd(); dragging = false; }
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;
    void stageDouble (juce::Point<float>) override { resetParam (cng::pFervour); }

    CongregationProcessor& typed;
    std::array<float, cng::Dsp::kMax> ampSm {}, azSm {}, radSm {};
    float swellSm = 0.0f, levelSm = 0.0f, startY = 0.0f;
    bool dragging = false, dropping = false;
};

//==============================================================================
// Renders a seamless loop in the background when asked.
class LoopRender
{
public:
    explicit LoopRender (CongregationProcessor& p) : proc (p) {}
    ~LoopRender();

    void request();
    std::vector<juce::File> files() const;
    bool busy() const { return renderer.busy(); }
    void keep (const std::vector<juce::File>& f);
    int doneCount() const { return renderer.doneCount(); }

private:
    CongregationProcessor& proc;
    sk::render::Renderer renderer;
    int renderCount = 0;
    struct Session { juce::CriticalSection lock; juce::StringArray written, kept; std::vector<juce::File> latest; };
    std::shared_ptr<Session> session = std::make_shared<Session>();
};

//==============================================================================
class CongregationEditor : public sk::rite::Editor
{
public:
    explicit CongregationEditor (CongregationProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    CongregationProcessor& typed;
    CongregationStage stage;
    LoopRender loop;
    sk::rite::SoundBox<CongregationProcessor> sound;
    sk::rite::DragSet chip;
    sk::rite::RiteButton* bindButton = nullptr;
    sk::rite::RiteButton* loopButton = nullptr;
    int shownLoop = -1;
    std::array<sk::rite::Node*, 9> nodes9 {};
    int lastDone = 0;
    juce::String msg;
    int msgTicks = 0;
};
