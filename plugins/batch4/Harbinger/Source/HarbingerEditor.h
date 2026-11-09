#pragma once

#include "HarbingerProcessor.h"
#include "SkRite.h"
#include "SkRiteSound.h"
#include <array>
#include <atomic>
#include <memory>
#include <vector>

//==============================================================================
// Renders the whole sound to a multichannel file in the background whenever the
// settings, the seed, the sound or the track's layout change, and keeps the
// newest few for the chip to drag out (renders you never dragged are deleted
// when the window closes).
class HarbingerRenders
{
public:
    explicit HarbingerRenders (HarbingerProcessor& p) : proc (p) {}
    ~HarbingerRenders();

    // From the editor's timer. autoMode: the track's OutMode (0 stereo, 1 binaural, 2 5.1, 3 7.1).
    void poll (bool soundChanged, int autoMode, double bpm);
    std::vector<juce::File> files() const { const juce::ScopedLock sl (session->lock); return session->latest; }
    void keep (const std::vector<juce::File>& f) { const juce::ScopedLock sl (session->lock); for (auto& x : f) session->kept.addIfNotAlreadyThere (x.getFullPathName()); }
    bool busy() const { return renderer.busy() || dirty; }
    int channels() const { const juce::ScopedLock sl (session->lock); return session->channels; }

private:
    struct Session { juce::CriticalSection lock; juce::StringArray written, kept; std::vector<juce::File> latest; int channels = 0; };
    juce::uint64 hash (int autoMode, double bpm) const;
    void request (int autoMode, double bpm);

    HarbingerProcessor& proc;
    sk::render::Renderer renderer;
    std::shared_ptr<Session> session = std::make_shared<Session>();
    bool dirty = true;
    int quiet = 0, renderCount = 0;
    juce::uint64 lastHash = 0;
};

//==============================================================================
// The ring is the whole sound as a clock: the build climbs round it, the gap is
// the dark notch, the hit is the burst where it lands, and the tail fades back
// to the start. Inside, the speakers sit round the middle and light up with what
// each one plays. Drop a sound on it.
class HarbingerStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    explicit HarbingerStage (HarbingerProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    std::function<void (const juce::File&)> onFile;
    hrb::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDouble (juce::Point<float>) override { typed.sendCommand (hrb::cmdPlay); }

    HarbingerProcessor& typed;
    float levelSm = 0.0f, hitFlash = 0.0f, lastPlay = 0.0f;
    std::array<float, sk::MaxV> spk {};
    bool dropping = false;
};

//==============================================================================
class HarbingerEditor : public sk::rite::Editor
{
public:
    explicit HarbingerEditor (HarbingerProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    HarbingerProcessor& typed;
    HarbingerStage stage;
    sk::rite::SoundBox<HarbingerProcessor> sound;
    HarbingerRenders set;
    sk::rite::DragSet chip;
    sk::rite::RiteButton* armButton = nullptr;
    sk::rite::RiteButton* playButton = nullptr;
    int lastCaptures = -1;
    juce::String msg;
    int msgTicks = 0;
};
