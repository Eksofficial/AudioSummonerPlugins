#pragma once

#include "WayfarerProcessor.h"
#include "SkCantrip.h"
#include "SkRender.h"
#include "SkRiteWide.h"

//==============================================================================
// The road: a little walker on the chosen ground, footprints left behind and
// scrolling away. Click anywhere to take a step.
class RoadScene : public sk::cantrip::Scene
{
public:
    explicit RoadScene (WayfarerProcessor& p);
    bool dropping = false;   // a file is being dragged over the window

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override;
    void sceneDown (juce::Point<float> p, const juce::MouseEvent& e) override;

    void buildBackdrop (int surface);
    void buildWalker (int footwear);
    void puff (float x, float y, int n, uint32_t col, float up);

    struct Print { float x, y, age; int foot; };
    struct Bit { float x, y, vx, vy, life; uint32_t c; };

    WayfarerProcessor& typed;
    wyf::Dsp::View view {};
    std::vector<uint32_t> backdrop;
    std::vector<Print> prints;
    std::vector<Bit> bits;
    sk::cantrip::Sprite walk[2];
    int shownSurface = -1, shownFootwear = -1, lastSteps = -1, frame = 0;
    float scroll = 0.0f, speed = 0.0f, bob = 0.0f, flash = 0.0f;
    uint32_t dust = 0xffc8b890;
    juce::Random rnd;
};

//==============================================================================
// Game-ready export: every variation rendered in the background after any
// change, then dragged into your DAW together.
class Exporter
{
public:
    explicit Exporter (WayfarerProcessor& p);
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

    WayfarerProcessor& proc;
    sk::render::Renderer renderer;
    std::shared_ptr<Session> session = std::make_shared<Session>();
    std::unique_ptr<juce::FileChooser> chooser;
    juce::uint64 lastHash = 0, wantHash = 0;
    int quiet = 0, memVersion = 0;
    bool pending = false;
};

//==============================================================================
// Wayfarer 1.14.0: the wide Rite (SkRiteWide.h). The surfaces across the top, the pixel road on the left with your recording and the export
// under it, the walk and the step on the right. The gear holds only Light mode, Ceiling, Render again and Lock random.
class WayfarerEditor : public sk::rite::wide::Window, public juce::FileDragAndDropTarget
{
public:
    explicit WayfarerEditor (WayfarerProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { scene.dropping = true; }
    void fileDragExit (const juce::StringArray&) override { scene.dropping = false; }
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    void follow() override;
    void status (juce::String& s) override;
    void loadSteps (const juce::File& f);
    void browseSteps();
    void forgetSteps();

    WayfarerProcessor& typed;
    RoadScene scene;
    Exporter exporter;
    sk::rite::DragSet chip;
    sk::rite::wide::SoundName soundName;
    std::unique_ptr<juce::FileChooser> chooser;
    sk::rite::wide::Label syncName { "Sync" }, triggerName { "Trigger" };
    juce::Component *sensitivity = nullptr, *recording = nullptr;
    sk::rite::RiteButton *walkButton = nullptr, *resetButton = nullptr, *saveButton = nullptr;
};
