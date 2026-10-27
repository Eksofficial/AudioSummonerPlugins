#pragma once

#include "BrambleProcessor.h"
#include "SkCantrip.h"
#include "SkRender.h"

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

    BrambleProcessor& proc;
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
    ExportChip (BrambleProcessor& p, Exporter& e);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    BrambleProcessor& proc;
    Exporter& exporter;
    bool dragging = false;
};

// "SEED  < 1234 >": click the arrows to step (shift: by 100), the number to type one.
class SeedRow : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit SeedRow (BrambleProcessor& p);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;

private:
    BrambleProcessor& proc;
};

// A choice on the main screen, "BUSH  < DRY BRAMBLE >", compact enough for long names.
class ChoiceRow : public juce::Component, public juce::SettableTooltipClient
{
public:
    ChoiceRow (BrambleProcessor& p, int param);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    static constexpr int labelW = 80;

private:
    BrambleProcessor& proc;
    int index;
};

// The third row on the main screen follows the mode: Wind, Force or Impact.
class ModeRow : public juce::Component
{
public:
    explicit ModeRow (BrambleProcessor& p);
    void resized() override;
    void follow();

private:
    BrambleProcessor& proc;
    sk::cantrip::Bar wind, force;
    ChoiceRow impact;
    int shown = -1;
};

//==============================================================================
class BrambleEditor : public sk::cantrip::Editor, public juce::FileDragAndDropTarget
{
public:
    explicit BrambleEditor (BrambleProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { scene.dropping = true; }
    void fileDragExit (const juce::StringArray&) override { scene.dropping = false; }
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    void tick() override;
    void footer (juce::String& left, juce::String& right) override;
    void loadLeaves (const juce::File& f);
    void browseLeaves();
    void forgetLeaves();

    BrambleProcessor& typed;
    BushScene scene;
    Exporter exporter;
    ExportChip chip;
    ChoiceRow bushRow, modeChoice;
    ModeRow modeRow;
    SeedRow seedRow;
    sk::cantrip::BigButton* goButton = nullptr;
    std::unique_ptr<juce::FileChooser> chooser;
    int shownMode = -1;
};
