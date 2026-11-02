#pragma once

#include "CorruptionProcessor.h"
#include "SkRite.h"
#include "SkRender.h"
#include <array>
#include <vector>

//==============================================================================
// The eclipse. A bone-white sun at the centre is eaten by a dark disc as
// Corruption rises from clean through five stages; its corona, the whispers
// around it, the crumbs falling from it and the cavern behind it each show one
// stage. Drag up and down on it to turn the dial. Drop a sound on it.
class CorruptionStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    explicit CorruptionStage (CorruptionProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    std::function<void (const juce::File&)> onFile;
    cor::Dsp::View view {};
    bool haveView = false;
    juce::String hint;     // a line under the eclipse

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageDrag (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageUp (juce::Point<float>, const juce::MouseEvent&) override { dragEnd(); dragging = false; }
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;
    void stageDouble (juce::Point<float>) override { resetParam (cor::pCorruption); }

    struct Crumb { float x, y, vx, vy, life; };
    struct Ripple { float r, a; };
    struct Dust { float a, r, speed, ph; };

    CorruptionProcessor& typed;
    float sSm = 0.0f, levelSm = 0.0f, startY = 0.0f;
    std::array<float, cor::kStages> wSm {}, actSm {};
    std::vector<Crumb> crumbs;
    std::vector<Ripple> ripples;
    std::vector<Dust> dust;
    float ripT = 0.0f;
    bool dragging = false, dropping = false;
};

//==============================================================================
// Renders the stages (and the dial's own setting) in the background whenever
// the sound or the stage settings change, level-matched, as files to drag out.
class StageSet
{
public:
    explicit StageSet (CorruptionProcessor& p);
    ~StageSet();

    void poll (int memVersion);                  // from the editor's timer
    std::vector<juce::File> files() const;
    bool busy() const { return renderer.busy() || dirty; }
    void keep (const std::vector<juce::File>& f);

    bool load (const juce::File& f, juce::String& error);
    void forget();
    void browse (std::function<void (const juce::String&)> done);
    bool hasSound() const { return hasOwn; }
    double seconds() const { return secs; }
    juce::String soundName() const;
    const std::vector<float>& wave() const { return peaks; }
    void captured();                              // the engine recorded a sound from the input

private:
    void refresh();
    juce::uint64 hash() const;
    void request();

    CorruptionProcessor& proc;
    sk::render::Renderer renderer;
    std::unique_ptr<juce::FileChooser> chooser;
    std::vector<float> peaks;
    bool hasOwn = false, dirty = true;
    double secs = 0.0;
    int lastMem = -1, quiet = 0, renderCount = 0;
    juce::uint64 lastHash = 0;
    struct Session { juce::CriticalSection lock; juce::StringArray written, kept; std::vector<juce::File> latest; };
    std::shared_ptr<Session> session = std::make_shared<Session>();
};

//==============================================================================
class CorruptionEditor : public sk::rite::Editor
{
public:
    explicit CorruptionEditor (CorruptionProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    CorruptionProcessor& typed;
    CorruptionStage stage;
    StageSet set;
    sk::rite::DragSet chip;
    sk::rite::RiteButton* armButton = nullptr;
    std::array<sk::rite::Node*, cor::kStages> stageNodes {};
    int lastCaptures = -1;
    juce::String msg;
    int msgTicks = 0;
};
