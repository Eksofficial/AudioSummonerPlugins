#pragma once

#include "OnoProcessor.h"
#include "SkRite.h"
#include "SkRender.h"
#include <array>
#include <vector>

//==============================================================================
struct TakeInfo
{
    double seconds = 0.0, f0 = 0.0;
    int grunt = -1;   // which of your grunts it came from
    std::array<float, 28> peaks {};
    bool have = false;
};

//==============================================================================
// Renders the takes in the background whenever the creature, the sound, the
// settings or your performance change, keeps them in the engine's memory (so
// they can be auditioned and come back with the session) and as files to drag.
class TakeSet
{
public:
    explicit TakeSet (OnoProcessor& p);
    ~TakeSet();

    void poll (int memVersion, bool wait);       // from the editor's timer; wait: more grunts are still coming in
    void summon();                                // a fresh batch (new variation)
    std::vector<juce::File> files() const;
    std::vector<TakeInfo> infos() const;
    bool busy() const { return renderer.busy() || dirty; }
    int doneCount() const { return renderer.doneCount(); }
    void keep (const std::vector<juce::File>& f);

    int load (const juce::StringArray& files, juce::String& error);   // how many were kept
    void removeGrunt (int i);
    int grunts() const { return gruntCount; }
    bool talking() const { return juce::roundToInt (proc.getParam (ono::pSound)) == ono::kTalk; }
    bool hasLine() const { return ownLine; }
    const std::vector<float>& linePeaks() const { return linePk; }
    void forget();
    void browse (std::function<void (const juce::String&)> done);
    bool hasSound() const { return hasOwn; }
    double seconds() const { return secs; }
    juce::String soundName() const;               // of the grunts, or in Talk of the line
    void captured();                              // the engine recorded your performance from the input
    bool wantsPlay() { const bool b = pendingPlay; pendingPlay = false; return b; }
    juce::uint64 lastLookHash() const { return lookHash; }

private:
    // where a memory slot lies in the packed audio (0, 0 when it is empty)
    static std::pair<size_t, size_t> slotOf (const std::vector<float>& audio, const std::vector<float>& meta, int slot);
    void refresh();
    void store (const std::vector<std::vector<float>>& all, double rate);
    juce::uint64 hash (juce::uint64& look) const;
    void request();
    static ono::Params currentParams (OnoProcessor& p);

    OnoProcessor& proc;
    sk::render::Renderer renderer;
    std::unique_ptr<juce::FileChooser> chooser;
    bool hasOwn = false, ownLine = false, dirty = true, pendingPlay = false;
    double secs = 0.0;
    int gruntCount = 0;
    int lastMem = -1, quiet = 0, renderCount = 0, batch = 0;
    juce::uint64 lastHash = 0, lookHash = 0, srcStamp = 0, lineStamp = 0;
    std::vector<float> linePk;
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
// The circle: ten creatures stand on the ring, the one you chose fills the
// middle (its eye opens with the sound, its fur flickers), the live output is a
// wavy ring around it, six sound types sit under it and the takes are cards.
class OnoStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    OnoStage (OnoProcessor& p, TakeSet& s);

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    std::function<void (const juce::StringArray&)> onFiles;
    std::function<void (int)> onForget;            // right-click on a grunt's mark
    std::function<void (int)> onTake;
    ono::Dsp::View view {};
    bool haveView = false;
    int lastTake = 0;
    int hoveredGrunt() const { return hover >= 500 && hover - 500 < set.grunts() ? hover - 500 : -1; }

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    bool runeShows (juce::Point<float> p) const override;   // not over the tongue's name
    void stageDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageMove (juce::Point<float> p) override;

    int hitTest (juce::Point<float> p) const;    // 0..9 creature, 100.. sound, 200.. take, 300.. source and Retro, 400 figure, 500.. grunt marks, 600 601 the tongue arrows
    struct Ember { float x, y, vx, vy, life; };
    struct Hatch { float x, y, len, ph; };
    struct Rune { float a, r, len, ph; int kind; };

    OnoProcessor& typed;
    TakeSet& set;
    float levelSm = 0.0f, morph = 1.0f, eye = 0.3f, busyAngle = 0.0f;
    int lastCreature = -1, hover = -1;
    std::array<float, ono::Dsp::kScope> scopeSm {};
    std::vector<Ember> embers;
    std::vector<Hatch> hatch;
    std::vector<Rune> runes;
    std::vector<TakeInfo> infos;
    bool dropping = false;
};

//==============================================================================
class OnoEditor : public sk::rite::Editor
{
public:
    explicit OnoEditor (OnoProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void setChoice (int param, int v);

    std::array<sk::rite::Node*, ono::kNumParams> nodeMap {};
    sk::rite::Node* nodeOf (int i) { return nodeMap[(size_t) i]; }
    OnoProcessor& typed;
    TakeSet set;
    OnoStage stage;
    sk::rite::DragSet chip;
    sk::rite::RiteButton* armButton = nullptr;
    sk::rite::RiteButton* summonButton = nullptr;
    int lastCaptures = -1, lastDone = 0;
    juce::String msg;
    int msgTicks = 0;
};
