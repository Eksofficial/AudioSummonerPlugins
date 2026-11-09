#pragma once

#include "WayfarerProcessor.h"
#include "SkCantrip.h"
#include "SkRender.h"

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
    juce::StringArray files() const;   // the newest finished set (empty while stale)
    bool busy() const { return renderer.busy() || pending; }
    float progress() const { return (float) session->done.load() / (float) juce::jmax (1, session->total.load()); }
    void kept (const juce::StringArray& f);
    void saveAll();
    void reveal() const;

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
// "DRAG 5 WALKS": picks up every variation at once.
class ExportChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    ExportChip (WayfarerProcessor& p, Exporter& e);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    WayfarerProcessor& proc;
    Exporter& exporter;
    bool dragging = false;
};

// "SEED  < 1234 >": click the arrows to step (shift: by 100), the number to type one.
class SeedRow : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit SeedRow (WayfarerProcessor& p);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;

private:
    WayfarerProcessor& proc;
};

// A choice on the main screen, "SURFACE  < GRAVEL >".
class ChoiceRow : public juce::Component, public juce::SettableTooltipClient
{
public:
    ChoiceRow (WayfarerProcessor& p, int param, int labelWidth);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    WayfarerProcessor& proc;
    int index, labelW;
};

// The third row: the Gait choice and the Walk switch.
class GaitRow : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit GaitRow (WayfarerProcessor& p);
    void resized() override { gait.setBounds (0, 0, 164, getHeight()); }
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void follow() { gait.repaint(); repaint(); }

private:
    WayfarerProcessor& proc;
    ChoiceRow gait;
};

//==============================================================================
class WayfarerEditor : public sk::cantrip::Editor, public juce::FileDragAndDropTarget
{
public:
    explicit WayfarerEditor (WayfarerProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { scene.dropping = true; }
    void fileDragExit (const juce::StringArray&) override { scene.dropping = false; }
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    void tick() override;
    void footer (juce::String& left, juce::String& right) override;
    void loadSteps (const juce::File& f);
    void browseSteps();
    void forgetSteps();

    WayfarerProcessor& typed;
    RoadScene scene;
    Exporter exporter;
    ExportChip chip;
    ChoiceRow surfaceRow, footwearRow;
    GaitRow gaitRow;
    SeedRow seedRow;
    std::unique_ptr<juce::FileChooser> chooser;
};
