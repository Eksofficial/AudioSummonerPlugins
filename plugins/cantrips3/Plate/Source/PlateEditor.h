#pragma once

#include "PlateProcessor.h"
#include "SkRite.h"
#include "SkRiteExport.h"
#include <array>

//==============================================================================
// A ring of plates round the figure. Every movement flashes the plates on the
// side that moved and sends a ripple outward; the rustle swells a halo; every
// contact still ringing is a spark on the ring.
class PlateStage : public sk::rite::Stage
{
public:
    explicit PlateStage (PlateProcessor& p);

    plt::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float>, const juce::MouseEvent&) override { typed.sendCommand (plt::cmdStep); }
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;

    PlateProcessor& typed;
    static constexpr int kPlates = 24;
    std::array<float, kPlates> flash {};
    struct Ripple { float age = -1.0f; float side = 0.0f; float strength = 0.0f; };
    std::array<Ripple, 6> ripples {};
    int lastPulses = -1, rippleAt = 0;
    float actSm = 0.0f, levelSm = 0.0f;
};

//==============================================================================
class PlateEditor : public sk::rite::Editor
{
public:
    explicit PlateEditor (PlateProcessor& p);
    ~PlateEditor() override;

private:
    void tick() override;
    void status (juce::String& s) override;
    void nextGear();
    void loadBank (int bank);
    void clearSounds();
    std::unique_ptr<juce::FileChooser> chooser;

    PlateProcessor& typed;
    PlateStage stage;
    sk::rite::ExportSet<PlateProcessor> exportSet;
    sk::rite::DragSet dragChip;
    std::array<sk::rite::Node*, 9> nodes9 {};
};
