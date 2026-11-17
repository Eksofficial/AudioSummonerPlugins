#pragma once

#include "HallmarkProcessor.h"
#include "SkCantrip.h"

//==============================================================================
// The assay bench: three gauges and a seal.
//   MM   - Momentary Max, -30 to 0: the pale bar is the output now, the bright tick the
//          highest it reached in the last pass; white tick = Mix Target, gold = the floor
//          (never quieter than this), green = where the gain is aiming, red dots = -16.
//   PEAK - the output's highest sample against the Peak line.
//   PSR  - peak minus Momentary Max, 0 to 20 LU, the 8 to 15 zone shaded, the Squash Alarm red.
// The seal at the top right is gold and stamped when the last pass is on standard.
class HallmarkScene : public sk::cantrip::Scene
{
public:
    explicit HallmarkScene (HallmarkProcessor& p) : Scene (p), typed (p) {}

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override;

    HallmarkProcessor& typed;
    hlm::Dsp::View view {};
    bool haveView = false;
    float pulse = 0.0f, liveSmooth = -120.0f;
};

//==============================================================================
class HallmarkEditor : public sk::cantrip::Editor
{
public:
    explicit HallmarkEditor (HallmarkProcessor& p);

private:
    void tick() override;
    void footer (juce::String& left, juce::String& right) override;
    HallmarkProcessor& typed;
    HallmarkScene scene;
    int lastArmed = -1;
};
