#pragma once

#include "PalisadeProcessor.h"
#include "PalisadeRender.h"
#include "PalisadeSprites.h"
#include "PalisadeSources.h"
#include "SkRender.h"
#include "SkRite.h"
#include "SkRitePick.h"
#include "SkStepsUI.h"
#include "SkMusterUI.h"
#include <array>
#include <atomic>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

class PalisadeEditor;

//==============================================================================
// The pictures of the machine at the size the window shows them: every part is one picture rendered once in Blender (art/), scaled
// down once when the window's size settles, then only slid about or swapped. No OpenGL.
class PalisadeSprites
{
public:
    struct Part { juce::Image image; int x = 0, y = 0; };     // where it sits in the whole picture, in pixels
    void build (float pixelsPerUnit);
    float scale() const { return px; }
    const Part* find (const std::string& name) const;
private:
    std::unordered_map<std::string, Part> parts;
    float px = 0.0f;
};

//==============================================================================
// The machine. What moves is what the engine worked out: the stage reads the stakes and the stones from pal::Trace, so what lands here is what
// you hear. Strike a stake, hold and drag it to press, pull its post to tune it, and throw stones from the basket.
class PalisadeStage : public sk::rite::Stage
{
public:
   #ifdef SK_GRIMOIRE
    void relight() { backdrop = {}; repaint(); }   // the look changed: the window behind the machine is drawn again
   #endif
    static inline const juce::Rectangle<int> kArea { 72, 50, 416, 442 };   // in the window; the drawing below is in the window's coordinates

    PalisadeStage (PalisadeProcessor&, PalisadeEditor&);
    ~PalisadeStage() override;
    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseExit (const juce::MouseEvent&) override { hover = {}; }

    void strike (int stake, float velocity = 0.95f, int stroke = pal::open) { typed.postEvent (pal::Dsp::evStrike, (float) stake, velocity, (float) stroke); }
    float drawMs() const { return msAvg; }
    bool flying() const { for (bool b : up) if (b) return true; return false; }
    juce::Point<float> headAt (int i) const { return { sx (pal::art::kStakeX[i], 0.0f), sy (pal::art::kStakeX[i], 0.0f, highOf (i)) }; }   // (tests)
    juce::Point<float> postAt (int i) const { return { sx (pal::art::kStakeX[i], 0.0f), sy (pal::art::kStakeX[i], 0.0f, juce::jmax (highOf (i) - 1.5f, 2.02f)) }; }
    juce::Point<float> basketAt() const { return { sx (pal::art::kBasketX, pal::art::kBasketY), sy (pal::art::kBasketX, pal::art::kBasketY, 0.5f) }; }

private:
    enum Kind { nothing = 0, head, post, basket };
    struct Hit { int kind = nothing, index = 0; float v = 1.0f; int stroke = 0; bool operator== (const Hit& o) const { return kind == o.kind && index == o.index; } };
    struct Bit { float x, y, z, vx, vy, vz, life; juce::uint32 colour; };
    struct Arm { float u = 1.0f, v = 0.0f, hold = 0.0f; };

    // sixty frames a second here; the Stage's own thirty are not used
    struct Clock : public juce::Timer { explicit Clock (PalisadeStage& s) : st (s) {} void timerCallback() override { st.frameTick(); } PalisadeStage& st; } clock { *this };
    void timerCallback() override {}
    void frameTick();
    void update (float dt) override;
    void draw (juce::Graphics&) override {}
    void stageDown (juce::Point<float>, const juce::MouseEvent&) override;
    void stageDrag (juce::Point<float>, const juce::MouseEvent&) override;
    void stageUp (juce::Point<float>, const juce::MouseEvent&) override;
    void stageMove (juce::Point<float>) override;
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails&) override;

    Hit  hitAt (juce::Point<float>) const;                     // in the window's coordinates
    void say (Hit, juce::Point<float>);
    void readTrace();
    void render (float phys);                                  // draws the machine into `frame`
    void burst (int n, float x, float y, float z, float v, juce::uint32 colour);

    // the geometry of the camera, in the window's coordinates (a unit of the model is kU pixels): it stands a little to the left
    static constexpr float kU = 35.65f, kX = 283.0f, kY = 286.0f, kC30 = 0.8660254f, kCos = 0.9743701f, kSin = 0.2249511f;
    static float sx (float x, float y) { return kX + (x * kCos - y * kSin) * kU; }
    static float sy (float x, float y, float z) { return kY - ((x * kSin + y * kCos) * 0.5f + z * kC30 - pal::art::kCz) * kU; }
    int   matOf (int i) const { return juce::jlimit (0, pal::kNumMaterials - 1, juce::roundToInt (param (pal::at (i, pal::oMat)))); }
    int   sizeOf (int i) const { return juce::jlimit (0, pal::art::kSizes - 1, juce::roundToInt (5.0f - (param (pal::at (i, pal::oTune)) - 42.0f) * 0.1f)); }   // low ones are thick
    float tunedTo (int i) const { return 2.75f + 2.0f * juce::jlimit (0.0f, 1.0f, (param (pal::at (i, pal::oTune)) - 34.0f) / 66.0f); }
    float highOf (int i) const { return tall[(size_t) i] - 0.22f * bent[(size_t) i]; }
    juce::Rectangle<float> partBounds (const std::string& name, float dx = 0.0f, float dy = 0.0f) const;
    void put (juce::Graphics&, const std::string& name, float dx = 0.0f, float dy = 0.0f);

    PalisadeProcessor& typed;
    PalisadeEditor& ed;
    PalisadeSprites sprites;
    juce::Image backdrop, plain, frame;                        // the window behind it with the wall, without it (while it shakes), and the finished picture
    float physNow = 0.0f, wantPhys = 0.0f; int settle = 0; bool dirty = true, quietShown = false;
    juce::Point<int> shift;

    pal::Dsp::View view {}; std::uint32_t evAt = 0;
    float wet = 0.0f, shake = 0.0f;
    std::array<float, pal::kStakes> env {}, rec {}, bent {}, tall {}; std::array<Arm, pal::kStakes> arms;
    std::array<bool, pal::Stones::kMost> up {}; std::array<juce::Point<float>, pal::Stones::kMost> stoneAt {};
    std::vector<Bit> sparks;
    Hit hover, held; juce::Point<float> from, last; float moved = 0.0f, tuneFrom = 0.0f; bool carried = false;
    juce::String tagName, tagValue; juce::Point<float> tagAt; float tagT = 0.0f;
    juce::Random rng; float msAvg = 0.0f; double lastMs = 0.0;
    float lastSum = -1.0f; bool stale = true; juce::uint32 lastWheel = 0;
};

//==============================================================================
class PalisadeEditor : public sk::rite::Editor
{
public:
    explicit PalisadeEditor (PalisadeProcessor&);
    ~PalisadeEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    static constexpr int kHeight = 781, kStripY = 614;          // the usual window with a line of tabs and two rows of buttons, then the step sequencer
    void castLots();
    void choose (int stake);                                  // the stake the dials on the left and the next step belong to
    int  chosen() const { return sel; }
    bool one() const { return single; }                        // do the dials turn one stake, or all eight?
    void turn (int what, float by, bool gesture = true);       // moves a setting of the chosen stake, or of all eight, by the same amount
    void drawRunes (juce::Graphics&, juce::Rectangle<float> area) const;   // (the stage draws the ones behind the machine)

private:
    // 24 carved runes on the outer ring, waking clockwise with the output (the family's rune ring, at this window's size)
    struct Runes : public juce::Component, private juce::Timer
    {
        Runes (PalisadeProcessor& p, PalisadeEditor& e) : proc (p), ed (e) { setInterceptsMouseClicks (false, false); startTimerHz (15); }
        ~Runes() override { stopTimer(); }
        void paint (juce::Graphics& g) override { ed.drawRunes (g, g.getClipBounds().toFloat()); }
        void timerCallback() override;
        PalisadeProcessor& proc; PalisadeEditor& ed; float level = 0.0f;
    };
    // the takes: click to render, drag to the host
    struct TakeChip : public sk::rite::DragSet
    {
        std::function<void()> onClick; bool wasDragged = false;
        void mouseDown (const juce::MouseEvent& e) override { wasDragged = false; sk::rite::DragSet::mouseDown (e); }
        void mouseDrag (const juce::MouseEvent& e) override { if (e.getDistanceFromDragStart() >= 5) wasDragged = true; sk::rite::DragSet::mouseDrag (e); }
        void mouseUp (const juce::MouseEvent& e) override { sk::rite::DragSet::mouseUp (e); if (! wasDragged && ! e.mods.isPopupMenu() && onClick) onClick(); }
    };
    // the eight stakes as tabs, each with its picture and number, and the two pages of dials
    struct Tabs : public juce::Component, public juce::SettableTooltipClient
    {
        explicit Tabs (PalisadeEditor& e) : ed (e) { setRepaintsOnMouseActivity (true); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        juce::String getTooltip() override;
        juce::Rectangle<int> place (int i) const { return i < 8 ? juce::Rectangle<int> (i * 48, 0, 45, getHeight()) : juce::Rectangle<int> (392 + (i - 8) * 66, 0, 64, getHeight()); }   // 0..7 the stakes, 8 and 9 the pages
        int at (juce::Point<int> p) const { for (int i = 0; i < 10; ++i) if (place (i).contains (p)) return i; return -1; }
        PalisadeEditor& ed;
    };
    void showPage (int);
    struct Out { std::mutex m; std::vector<juce::File> files; juce::StringArray written, kept; };

    void tick() override;
    void status (juce::String&) override;
    void footer (juce::String& left, juce::String& right) override;
    void relabel();
    void pick (int what, int v);                               // a material or a striker, for one stake or for all
    int  scaleNow() const;                                     // which scale the stakes stand in, 0 when it is none of them
    void tuneTo (int scale);
    void setOne (int stake, int what, float v) { typed.setParamFromUi (pal::at (stake, what), v); }
    int  get (int stake, int what) const { return juce::roundToInt (typed.getParam (pal::at (stake, what))); }
    bool same (int what) const { for (int i = 1; i < pal::kStakes; ++i) if (get (i, what) != get (0, what)) return false; return true; }
    void follow (int stake, int what, int phase);             // a dial of the chosen stake moves: the other seven follow
    void renderTakes();
    juce::uint64 soundHash() const;
    int option (const char* name, int fallback) const { return (int) typed.state->state.getProperty (name, fallback); }
    void setOption (const char* name, int v) { typed.state->state.setProperty (name, v, nullptr); relabel(); }

    PalisadeProcessor& typed;
    Runes runes;
    PalisadeStage stage;
    sk::steps::Strip strip; sk::muster::Door door;
    TakeChip chip;
    std::unique_ptr<sk::rite::Pick> mat, with, knobs, stones, path, snap, scale;
    bool mixed = false;
    std::unique_ptr<sk::rite::Pick> falls;
    std::unique_ptr<sk::rite::Sources> matPictures, withPictures; Tabs tabs { *this }; int page = 0, painted = -1; std::array<sk::rite::Node*, 11> onPage {};   // the dials for the whole row: five on Sound, six on Detail
    sk::rite::RiteButton *cast = nullptr, *takesB = nullptr, *formatB = nullptr, *whatB = nullptr;
    std::array<std::array<sk::rite::Node*, pal::kNumOne>, pal::kStakes> dials {};   // (the material and the striker have buttons, not dials)
    int sel = 0; bool single = false, following = false; std::array<float, pal::kStakes> start {};
    std::shared_ptr<Out> out = std::make_shared<Out>();
    juce::uint64 renderedHash = 0; int renderNo = 0, presetSeen = -2;
    sk::render::Renderer renderer;                             // last: it stops before anything it uses goes away
};
