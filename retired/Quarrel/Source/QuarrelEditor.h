#pragma once

#include "QuarrelProcessor.h"
#include "SkRite.h"
#include "SkRiteExport.h"
#include <array>

//==============================================================================
// A map from above, you in the middle and the way ahead up the page. Shots
// fly across it leaving a trail, and an impact puts a ring where it lands. The
// path of the next shot is drawn faintly. Click the map to fire, wheel to
// change the speed.
class QuarrelStage : public sk::rite::Stage
{
public:
    explicit QuarrelStage (QuarrelProcessor& p);

    qrl::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float>, const juce::MouseEvent&) override { typed.sendCommand (qrl::cmdFire); }
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;
    juce::Point<float> toScreen (float x, float z, float scale) const;
    float scale() const;

    QuarrelProcessor& typed;
    static constexpr int kTrail = 14;
    struct Trail { std::array<juce::Point<float>, kTrail> pts {}; int at = 0; float alive = 0.0f; };
    std::array<Trail, qrl::Dsp::kProj> trails {};
    std::array<float, qrl::Dsp::kImp> impactAge {};
    std::array<juce::Point<float>, qrl::Dsp::kImp> impactAt {};
    float levelSm = 0.0f;
};

//==============================================================================
class QuarrelEditor : public sk::rite::Editor
{
public:
    explicit QuarrelEditor (QuarrelProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void nextProjectile();

    QuarrelProcessor& typed;
    QuarrelStage stage;
    sk::rite::ExportSet<QuarrelProcessor> exportSet;
    sk::rite::DragSet dragChip;
    std::array<sk::rite::Node*, 9> nodes9 {};
};
