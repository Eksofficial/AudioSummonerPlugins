#pragma once

#include "AlembicProcessor.h"
#include "SkCantrip.h"
#include "SkRender.h"

//==============================================================================
// The still: a bubbling cauldron over flames. Bubbles rise and burst with the
// water's events, sparks fly with the pops, steam rises, a splash throws
// droplets. Click the cauldron to strike it.
class StillScene : public sk::cantrip::Scene
{
public:
    explicit StillScene (AlembicProcessor& p);
    bool dropping = false;   // a file is being dragged over the window

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override;
    void sceneDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void sceneMove (juce::Point<float> p) override;
    static bool overPot (juce::Point<float> p);

    struct Bit { float x, y, vx, vy, life, size; int kind; };   // 0 bubble, 1 spark, 2 droplet, 3 steam
    void add (int kind, float x, float y, float vx, float vy, float life, float size);

    AlembicProcessor& typed;
    alb::Dsp::View view {};
    std::vector<Bit> bits;
    int lastBub = -1, lastBig = -1, lastPops = -1, lastSnaps = -1, lastSplash = -1, lastDunk = -1;
    float fire = 0.0f, flare = 0.0f, flash = 0.0f, liquid = 1.0f;
    juce::Random rnd;
};

//==============================================================================
// Game-ready export: every variation rendered in the background after any
// change, then dragged into your DAW together.
class Exporter
{
public:
    explicit Exporter (AlembicProcessor& p);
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

    AlembicProcessor& proc;
    sk::render::Renderer renderer;
    std::shared_ptr<Session> session = std::make_shared<Session>();
    std::unique_ptr<juce::FileChooser> chooser;
    juce::uint64 lastHash = 0, wantHash = 0;
    int quiet = 0, memVersion = 0;
    bool pending = false;
};

//==============================================================================
// "DRAG 5 LOOPS": picks up every variation at once.
class ExportChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    ExportChip (AlembicProcessor& p, Exporter& e);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    AlembicProcessor& proc;
    Exporter& exporter;
    bool dragging = false;
};

// "SEED  < 1234 >": click the arrows to step (shift: by 100), the number to type one.
class SeedRow : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit SeedRow (AlembicProcessor& p);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;

private:
    AlembicProcessor& proc;
};

// A choice on the main screen, "SOURCE  < CAMPFIRE >".
class ChoiceRow : public juce::Component, public juce::SettableTooltipClient
{
public:
    ChoiceRow (AlembicProcessor& p, int param);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    static constexpr int labelW = 80;

private:
    AlembicProcessor& proc;
    int index;
};

//==============================================================================
class AlembicEditor : public sk::cantrip::Editor, public juce::FileDragAndDropTarget
{
public:
    explicit AlembicEditor (AlembicProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { scene.dropping = true; }
    void fileDragExit (const juce::StringArray&) override { scene.dropping = false; }
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    void tick() override;
    void footer (juce::String& left, juce::String& right) override;
    void loadGrains (const juce::File& f);
    void browseGrains();
    void forgetGrains();

    AlembicProcessor& typed;
    StillScene scene;
    Exporter exporter;
    ExportChip chip;
    ChoiceRow sourceRow;
    sk::cantrip::Bar elementBar, intensityBar;
    SeedRow seedRow;
    sk::cantrip::BigButton* goButton = nullptr;
    std::unique_ptr<juce::FileChooser> chooser;
    int shownSource = -1;
};
