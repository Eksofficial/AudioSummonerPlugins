#pragma once

#include "GoblinGateProcessor.h"
#include "SkCantrip.h"
#include "SkRender.h"

namespace ggt
{
    void setStereoSound (GoblinGateProcessor& proc, const std::vector<float>& L, const std::vector<float>& R, double rate, float peak);
}

//==============================================================================
// The gatehouse. The wheel is the tape speed: crank it up and the portcullis
// rises, more goblins pour out and they run faster; crank it down and they
// squeeze under one at a time. Click the gate to listen. Click a goblin to
// trip it (stumbles), right-click one to steady it. Drop a file anywhere.
// The tape along the bottom is your sound.
class GateScene : public sk::cantrip::Scene, public juce::FileDragAndDropTarget
{
public:
    explicit GateScene (GoblinGateProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;
    void say (const juce::String& s, float seconds = 2.5f) { msg = s; msgT = seconds; }

    std::function<void (const juce::File&)> onFile;
    ggt::Dsp::View view {};
    std::vector<float> peaks;   // the waveform on the tape, 0..1

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override;
    void sceneDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void sceneDrag (juce::Point<float> p, const juce::MouseEvent& e) override;
    void sceneUp (juce::Point<float> p, const juce::MouseEvent& e) override;
    void sceneMove (juce::Point<float> p) override { hoverWheel = overWheel (p); }

    struct Goblin { float x = 92, y = 96, speed = 20, phase = 0, trip = -1, salute = -1; bool carry = true, crawl = false; int look = 0; };
    struct Puff { float x, y, t; juce::String text; };
    bool overWheel (juce::Point<float> p) const { return p.getDistanceFrom ({ wheelX, wheelY }) < wheelR + 4.0f; }
    int goblinAt (juce::Point<float> p) const;
    float openness() const;
    void setSpeed (float st);

    GoblinGateProcessor& typed;
    sk::cantrip::Sprite runA, runB, fallen, crawlSpr;
    std::vector<Goblin> goblins;
    std::vector<Puff> puffs;
    float spawnT = 0.5f, wheelAngle = 0.0f, gateNow = 0.5f, msgT = 0.0f;
    bool draggingWheel = false, hoverWheel = false;
    float dragY0 = 0, dragSt0 = 0;
    juce::String msg;
    juce::Random rnd;
    static constexpr float wheelX = 140.0f, wheelY = 56.0f, wheelR = 13.0f;
};

// The scroll you drag into your DAW, in the cantrip's pixel style.
class GateChip : public sk::render::DragChip
{
public:
    std::function<bool()> hasSound;
    void paint (juce::Graphics& g) override;
};

//==============================================================================
class GoblinGateEditor : public sk::cantrip::Editor
{
public:
    explicit GoblinGateEditor (GoblinGateProcessor& p);
    ~GoblinGateEditor() override;

private:
    void tick() override;
    void footer (juce::String& left, juce::String& right) override;
    bool loadFile (const juce::File& f, juce::String& error);
    void forget();
    void browse();
    void refreshPeaks();
    void requestRender();
    juce::String soundName() const;

    GoblinGateProcessor& typed;
    GateScene gate;
    GateChip chip;
    sk::render::Renderer renderer;
    sk::cantrip::BigButton* armButton = nullptr;
    std::unique_ptr<juce::FileChooser> chooser;
    int lastMem = -1, lastCaptures = -1, quietTicks = 0, renderCount = 0;
    juce::uint64 lastHash = 0;
    bool dirty = true;
    struct Session { juce::CriticalSection lock; juce::StringArray written, kept; };
    std::shared_ptr<Session> session = std::make_shared<Session>();
};
