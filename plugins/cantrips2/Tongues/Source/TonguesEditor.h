#pragma once

#include "TonguesProcessor.h"
#include "TonguesVoice.h"
#include "SkRite.h"
#include "SkRender.h"
#include "SkRiteSound.h"
#include <array>
#include <vector>

struct TakeInfo
{
    double seconds = 0.0, f0 = 0.0;
    int syllables = 0;
    std::array<float, 32> peaks {};
    bool have = false;
};

//==============================================================================
// Renders the takes in the background whenever the language, the settings or
// your speech change, keeps them in the engine's memory (so they can be
// auditioned and come back with the session) and as files to drag out.
class TongueSet
{
public:
    explicit TongueSet (TonguesProcessor& p);
    ~TongueSet();

    void poll (int memVersion);                  // from the editor's timer
    void summon();                                // a fresh batch (new variation)
    std::vector<juce::File> files() const;
    std::vector<TakeInfo> infos() const;
    bool busy() const { return renderer.busy() || dirty; }
    int doneCount() const { return renderer.doneCount(); }
    void keep (const std::vector<juce::File>& f);

    bool load (const juce::File& f, juce::String& error);
    void forget();
    void browse (std::function<void (const juce::String&)> done);
    bool hasSound() const { return hasOwn; }
    double seconds() const { return secs; }
    juce::String soundName() const;
    const std::vector<float>& wave() const { return peaks; }
    void captured();                              // the engine recorded your speech from the input
    bool wantsPlay() { const bool b = pendingPlay; pendingPlay = false; return b; }

private:
    void refresh();
    juce::uint64 hash (juce::uint64& look) const;
    void request();
    static tng::Params currentParams (TonguesProcessor& p);

    TonguesProcessor& proc;
    sk::render::Renderer renderer;
    std::unique_ptr<juce::FileChooser> chooser;
    std::vector<float> peaks;
    bool hasOwn = false, dirty = true, pendingPlay = false;
    double secs = 0.0;
    int lastMem = -1, quiet = 0, renderCount = 0, batch = 0;
    juce::uint64 lastHash = 0, lookHash = 0, srcStamp = 0;
    struct Session
    {
        juce::CriticalSection lock;
        juce::StringArray written, kept;
        std::vector<juce::File> latest;
        std::vector<TakeInfo> infos;
    };
    std::shared_ptr<Session> session = std::make_shared<Session>();
};

//==============================================================================
// The tablets. Seven languages lie in a ring of tablets; the one you chose is lit
// and your voice (as bars) is carried through it. Runes rise from the middle as
// a take plays; below, the takes lie as cards: click one to hear it.
class TonguesStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    TonguesStage (TonguesProcessor& p, TongueSet& s);

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    std::function<void (const juce::File&)> onFile;
    std::function<void (int)> onTake;
    tng::Dsp::View view {};
    bool haveView = false;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageMove (juce::Point<float> p) override;

    static juce::Rectangle<float> tablet (int i);
    static juce::Rectangle<float> card (int i);
    int hitTest (juce::Point<float> p) const;    // 0..6 language, 100.. take

    struct Rune { float x, y, vx, vy, life; int glyph; };

    TonguesProcessor& typed;
    TongueSet& set;
    float levelSm = 0.0f, mouth = 0.0f, busyAngle = 0.0f, spawn = 0.0f;
    int hover = -1;
    std::array<float, tng::kLanguages> litSm {};
    std::vector<Rune> runes;
    std::vector<TakeInfo> infos;
    bool dropping = false;
};

//==============================================================================
class TonguesEditor : public sk::rite::Editor
{
public:
    explicit TonguesEditor (TonguesProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    TonguesProcessor& typed;
    TongueSet set;
    TonguesStage stage;
    sk::rite::DragSet chip;
    sk::rite::RiteButton* armButton = nullptr;
    sk::rite::RiteButton* summonButton = nullptr;
    int lastCaptures = -1, lastDone = 0;
    juce::String msg;
    int msgTicks = 0;
};
