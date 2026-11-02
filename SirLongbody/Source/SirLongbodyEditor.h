#pragma once

#include "SirLongbodyProcessor.h"
#include "SirLongbodyArt.h"
#include "SkCantrip.h"
#include "SkRender.h"

namespace slb
{
    void setStereoSound (SirLongbodyProcessor& proc, const std::vector<float>& L, const std::vector<float>& R, double rate, float peak);
}

//==============================================================================
// The great hall. Sir Longbody lies on the red runner: drag his back end to make
// him longer or shorter (0.25x to 8x), click his head to listen. Drop a file
// anywhere. The blanket on his back is your sound.
class LongbodyScene : public sk::cantrip::Scene, public juce::FileDragAndDropTarget
{
public:
    explicit LongbodyScene (SirLongbodyProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;
    void say (const juce::String& s, float seconds = 2.5f) { msg = s; msgT = seconds; }

    std::function<void (const juce::File&)> onFile;
    std::function<void()> onListen;      // the head was clicked
    slb::Dsp::View view {};
    std::vector<float> peaks;            // the waveform on his blanket, 0..1

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override;
    void sceneDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void sceneDrag (juce::Point<float> p, const juce::MouseEvent& e) override;
    void sceneUp (juce::Point<float>, const juce::MouseEvent&) override { dragging = false; }
    void sceneMove (juce::Point<float> p) override;
    void setStretch (float s);

    SirLongbodyProcessor& typed;
    float msgT = 0.0f, grabDx = 0.0f, startX = 0.0f, startLog = 0.0f;
    bool dragging = false, hoverHead = false, hoverRump = false;
    juce::String msg;
};

// The scroll you drag into your DAW, in the cantrip's pixel style.
class LongbodyChip : public sk::render::DragChip
{
public:
    std::function<bool()> hasSound;
    void paint (juce::Graphics& g) override;
};

//==============================================================================
class SirLongbodyEditor : public sk::cantrip::Editor
{
public:
    explicit SirLongbodyEditor (SirLongbodyProcessor& p);
    ~SirLongbodyEditor() override;

private:
    void tick() override;
    void footer (juce::String& left, juce::String& right) override;
    bool loadFile (const juce::File& f, juce::String& error);
    void forget();
    void browse();
    void refreshPeaks();
    void requestRender();
    juce::String soundName() const;

    SirLongbodyProcessor& typed;
    LongbodyScene scene;
    LongbodyChip chip;
    sk::render::Renderer renderer;
    sk::cantrip::BigButton* armButton = nullptr;
    std::unique_ptr<juce::FileChooser> chooser;
    int lastMem = -1, lastCaptures = -1, quietTicks = 0, renderCount = 0, tickCount = 0;
    juce::uint64 lastHash = 0;
    bool dirty = true;
    struct Session { juce::CriticalSection lock; juce::StringArray written, kept; };
    std::shared_ptr<Session> session = std::make_shared<Session>();
};
