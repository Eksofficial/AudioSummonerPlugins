#pragma once

#include "BrambleProcessor.h"
#include "SkCantrip.h"
#include "SkRender.h"
#include "SkRiteWide.h"

//==============================================================================
// The clearing: a pixel bush that sways with the wind, leaves fluttering off on
// gusts, a little character pushing through (Brush), things landing in it
// (Impact). Click the bush to rustle it.
class BushScene : public sk::cantrip::Scene
{
public:
    explicit BushScene (BrambleProcessor& p);
    bool dropping = false;   // a file is being dragged over the window

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override;
    void sceneDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void sceneMove (juce::Point<float> p) override;

    void buildBackdrop (int bush);
    void buildBush (int bush);
    void puff (float x, float y, int n, float spread);
    bool overBush (juce::Point<float> p) const;

    struct Leaf { float x, y, h, ph; uint32_t c; bool front; };
    struct Blade { float x, base, len, lean, ph; uint32_t c; bool front, head; };
    struct Bit { float x, y, vx, vy, life, ph; uint32_t c; bool twig = false; };

    BrambleProcessor& typed;
    brm::Dsp::View view {};
    std::vector<uint32_t> backdrop;
    std::vector<Leaf> leaves;
    std::vector<Blade> blades;
    std::vector<Leaf> mass;   // the solid canopy behind the leaves
    std::vector<Bit> bits;
    std::array<uint32_t, 4> leafCols {};
    sk::cantrip::Sprite walk[2], legs, rock, cone;
    int shownBush = -1, lastPuffs = -1, lastSnaps = -1, lastBig = -1, lastSteps = -1, lastTriggers = -1;
    float snapAge = 99.0f, snapX = 112.0f, flash = 0.0f, stepAge = 99.0f, stepX = 112.0f;
    float windLine = 0.0f;
    juce::Random rnd;
};

//==============================================================================
// Game-ready export: every variation rendered in the background after any
// change, then dragged into your DAW together.
class Exporter
{
public:
    explicit Exporter (BrambleProcessor& p);
    ~Exporter();

    void poll();                       // the editor's timer (10 Hz)
    void bumpMemory() { ++memVersion; }
    void renderNow() { lastHash = 0; quiet = 99; }
    std::vector<juce::File> files() const;   // the newest finished set (empty while stale)
    bool busy() const { return renderer.busy() || pending; }
    float progress() const { return (float) session->done.load() / (float) juce::jmax (1, session->total.load()); }
    void kept (const std::vector<juce::File>& f);
    void saveAll();

private:
    struct Session
    {
        juce::CriticalSection lock;
        juce::StringArray batch, kept, all;
        juce::uint64 batchHash = 0;
        std::atomic<int> done { 0 }, total { 1 };
    };
    juce::uint64 hash() const;
    void request();

    BrambleProcessor& proc;
    sk::render::Renderer renderer;
    std::shared_ptr<Session> session = std::make_shared<Session>();
    std::unique_ptr<juce::FileChooser> chooser;
    juce::uint64 lastHash = 0, wantHash = 0;
    int quiet = 0, memVersion = 0;
    bool pending = false;
};

//==============================================================================
// Bramble 1.11.0: the wide Rite (SkRiteWide.h). The bush and what happens to it across the top, the pixel clearing on the left with your
// recording and the export under it, the leaves and the motion on the right. The gear holds only Light mode, Ceiling, Render again and Lock random.
class BrambleEditor : public sk::rite::wide::Window, public juce::FileDragAndDropTarget
{
public:
    explicit BrambleEditor (BrambleProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { scene.dropping = true; }
    void fileDragExit (const juce::StringArray&) override { scene.dropping = false; }
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    void follow() override;
    void status (juce::String& s) override;
    void loadLeaves (const juce::File& f);
    void browseLeaves();
    void forgetLeaves();

    BrambleProcessor& typed;
    BushScene scene;
    Exporter exporter;
    sk::rite::DragSet chip;
    sk::rite::wide::SoundName soundName;
    std::unique_ptr<juce::FileChooser> chooser;
    sk::rite::wide::Label bushName { "Bush" }, modeName { "Mode" }, impactName { "Impact" }, triggerName { "Trigger" };
    juce::Component *wind = nullptr, *air = nullptr, *speed = nullptr, *force = nullptr, *impact = nullptr;
    juce::Component *trigger = nullptr, *sensitivity = nullptr, *recording = nullptr, *loopLength = nullptr;
    sk::rite::RiteButton *goButton = nullptr, *resetButton = nullptr, *saveButton = nullptr;
};
