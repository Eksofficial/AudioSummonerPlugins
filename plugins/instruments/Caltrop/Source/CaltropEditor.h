#pragma once

#include "CaltropProcessor.h"
#include "CaltropRender.h"
#include "CaltropSprites.h"
#include "SkRender.h"
#include "SkRite.h"
#include "SkRiteSource.h"
#include "SkStepsUI.h"
#include "SkMusterUI.h"
#include <array>
#include <atomic>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

class CaltropEditor;

//==============================================================================
// The pictures of the machine at the size the window shows them: every part is one picture rendered once in Blender (art/), scaled
// down once when the window's size settles, then only slid about or swapped. No OpenGL.
class CaltropSprites
{
public:
    struct Part { juce::Image image; int x = 0, y = 0; };     // where it sits in the whole picture, in pixels
    void build (float pixelsPerUnit);
    float scale() const { return px; }
    const Part* find (const juce::String& name) const;
private:
    std::unordered_map<std::string, Part> parts;
    float px = 0.0f;
};

//==============================================================================
// The machine. What moves is what the engine worked out: the stage reads the lid, the loose things and every hit from clt::Trace, so
// what jumps here is what you hear. Press the shields, strike the drum or the plate anywhere, pull a stick back, pull the lever or the
// lid while it rings, turn the wheel.
class CaltropStage : public sk::rite::Stage
{
public:
   #ifdef SK_GRIMOIRE
    void relight() { backdrop = {}; repaint(); }   // the look changed: the window behind the machine is drawn again
   #endif
    static inline const juce::Rectangle<int> kArea { 80, 50, 400, 442 };   // in the window; the drawing below is in the window's coordinates

    CaltropStage (CaltropProcessor&, CaltropEditor&);
    ~CaltropStage() override;
    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseExit (const juce::MouseEvent&) override { hover = {}; }

    int  lastPad = 2;
    void followPattern();
    void strike (int pad, float velocity, bool oneStick = false);
    int padNow() const;                                        // the pad of the chosen row
    void strikeAndLeave (float velocity = 1.0f);               // a click: the last pad, held for a moment, longer for a roll that runs on
    float drawMs() const { return msAvg; }
    juce::Rectangle<float> boundsOf (const juce::String& part) const { return partBounds (part); }   // (tests)

private:
    enum Kind { nothing = 0, pad, stick, arm, wheel, lidPart, drum };
    struct Hit { int kind = nothing, index = 0; float at = 0.0f; bool operator== (const Hit& o) const { return kind == o.kind && index == o.index; } };
    struct Bit { float x, y, z, vx, vy, vz, life; };
    struct Stick { float u = 0.52f, v = 0.0f, hold = 0.0f, pull = -1.0f; };
    struct Coal { float x, y; int band; float size, v = 0.0f; };
    struct Thing { float x, y; int kind, index; float turn; };
    struct Grain { float x, y; int index; float size; juce::Colour c; };
    struct Ripple { float life, v; };

    // sixty frames a second here; the Stage's own thirty are not used
    struct Clock : public juce::Timer { explicit Clock (CaltropStage& s) : st (s) {} void timerCallback() override { st.frameTick(); } CaltropStage& st; } clock { *this };
    void timerCallback() override {}
    // the chosen row's values: these stand in for the Stage's own, which only know parameters
    float param (int i) const;
    void setValue (int i, float plain);
    void resetValue (int i);
    void dragBegin (int i);
    void dragSet (float plain);
    void dragEnd();
    int dragging = -1;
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
    void listen (float dt);                                    // how loud each coal's band is
    void render (float phys);                                  // draws the machine into `frame`
    void burst (int n, float x, float y, float v);

    // the geometry of the camera, in the window's coordinates (a unit of the model is kU pixels)
    static constexpr float kU = 37.826f, kX = 280.0f, kY = 274.8f, kC30 = 0.8660254f;
    static float sx (float x) { return kX + x * kU; }
    static float sy (float y, float z) { return kY - (y * 0.5f + z * kC30 - clt::art::kCz) * kU; }
    int   choice (int i) const { return juce::roundToInt (param (i)); }
    float lift() const { return clt::art::kLift * std::pow (juce::jlimit (0.0f, 1.0f, lidShown / 2.15f), 0.6f); }
    int   armFrame() const { return juce::jlimit (0, clt::art::kArms - 1, juce::roundToInt (lift() / clt::art::kLift * (float) (clt::art::kArms - 1))); }
    float padVelocity (int i, float y) const { const auto b = partBounds ("sh" + juce::String (i) + "_0"); return juce::jlimit (0.4f, 1.0f, 0.45f + 0.6f * (b.getBottom() - y) / b.getHeight()); }
    juce::Rectangle<float> partBounds (const juce::String& name, float dx = 0.0f, float dy = 0.0f) const;
    void put (juce::Graphics&, const juce::String& name, float dx = 0.0f, float dy = 0.0f);

    CaltropProcessor& typed;
    CaltropEditor& ed;
    CaltropSprites sprites;
    juce::Image backdrop, plain, frame;                        // the window behind it with the deck, without it (while it shakes), and the finished picture
    float physNow = 0.0f, wantPhys = 0.0f; int settle = 0; bool dirty = true, quietShown = false;
    juce::Point<int> shift;

    clt::Dsp::View view {}; std::uint32_t evAt = 0, heardAt = 0;
    float lid = 1.4f, lidShown = 1.4f, struck = 0.0f, rattle = 0.0f, shaking = 0.0f, energy = 0.0f, shake = 0.0f, wheelA = 0.0f, wheelV = 0.0f;
    std::array<float, 16> height {}; std::array<Stick, 2> sticks; std::array<float, 4> padV {}; std::array<float, 24> bands {}; std::vector<float> spectrum;
    std::vector<Coal> coals; std::vector<Thing> things; std::vector<Grain> grains; std::vector<Bit> sparks; std::vector<Ripple> ripples;
    int padDown = -1;
    Hit hover, held; juce::Point<float> from, last; float moved = 0.0f, pulled = 0.5f, lidFrom = 0.0f, gapFrom = 0.0f, turned = 0.0f; bool wheelOn = false, shutByHand = false;
    juce::String tagName, tagValue; juce::Point<float> tagAt; float tagT = 0.0f;
    juce::Random rng; float msAvg = 0.0f; double lastMs = 0.0;
    float frameDt = 0.0f, lastSum = -1.0f; bool stale = true; juce::uint32 lastWheel = 0;
    int offIn = 0;                                             // ticks until a clicked pad is let go
};

//==============================================================================
class CaltropEditor : public sk::rite::Editor
{
public:
    explicit CaltropEditor (CaltropProcessor&);
    ~CaltropEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    static constexpr int kHeight = 781, kStripY = 614;          // the usual window with a line of tabs and two rows of buttons, then the step sequencer
    void openRolls() { if (roll != nullptr) roll->open(); }    // the wheel was tapped: its list
    void castLots();
    // the chosen row (0 is the window's own sound, the parameters) and its values; what is global stays global
    int row() const { return strip.pen; }
    static bool isGlobal (int i) { return i >= clt::kNumParams || i == clt::pRow2 || i == clt::pRow3 || i == clt::pRowChannels || i == clt::pTakes; }
    float val (int i) const;
    void setVal (int i, float plain);
    void padPicked (int pad);   // a shield was pressed: the steps play it too
    void drawRunes (juce::Graphics&, juce::Rectangle<float> area) const;   // (the stage draws the ones behind the machine)

private:
    // 24 carved runes on the outer ring, waking clockwise with the output (the family's rune ring, at this window's size)
    struct Runes : public juce::Component, private juce::Timer
    {
        Runes (CaltropProcessor& p, CaltropEditor& e) : proc (p), ed (e) { setInterceptsMouseClicks (false, false); startTimerHz (15); }
        ~Runes() override { stopTimer(); }
        void paint (juce::Graphics& g) override { ed.drawRunes (g, g.getClipBounds().toFloat()); }
        void timerCallback() override;
        CaltropProcessor& proc; CaltropEditor& ed; float level = 0.0f;
    };
    // the takes: click to render, drag to the host
    struct TakeChip : public sk::rite::DragSet
    {
        std::function<void()> onClick; bool wasDragged = false;
        void mouseDown (const juce::MouseEvent& e) override { wasDragged = false; sk::rite::DragSet::mouseDown (e); }
        void mouseDrag (const juce::MouseEvent& e) override { if (e.getDistanceFromDragStart() >= 5) wasDragged = true; sk::rite::DragSet::mouseDrag (e); }
        void mouseUp (const juce::MouseEvent& e) override { sk::rite::DragSet::mouseUp (e); if (! wasDragged && ! e.mods.isPopupMenu() && onClick) onClick(); }
    };
    // the three rows as tabs, each with the picture and the name of its sound, and the two pages of dials
    struct Tabs : public juce::Component, public juce::SettableTooltipClient
    {
        explicit Tabs (CaltropEditor& e) : ed (e) { setRepaintsOnMouseActivity (true); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        juce::String getTooltip() override;
        juce::Rectangle<int> place (int i) const { return i < 3 ? juce::Rectangle<int> (i * 133, 0, 125, getHeight()) : juce::Rectangle<int> (399 + (i - 3) * 63, 0, 62, getHeight()); }   // 0..2 the rows, 3 and 4 the pages
        int at (juce::Point<int> p) const { for (int i = 0; i < 5; ++i) if (place (i).contains (p)) return i; return -1; }
        CaltropEditor& ed;
    };
    void showPage (int);
    void rowChosen();                                           // turns the dials, lists and bars to the chosen row
    int shownRow = 0;
    // what rows 2 and 3 were before their last Cast lots (their values are no parameters, so the host's Undo cannot reach them)
    struct Before { bool has = false; int preset = -1, key = -1; std::array<float, clt::kNumParams> v {}; };
    std::array<Before, 3> before;
    struct Out { std::mutex m; std::vector<juce::File> files; juce::StringArray written, kept; };

    void tick() override;
    void status (juce::String&) override;
    void footer (juce::String& left, juce::String& right) override;
    void relabel();
    void renderTakes();
    juce::uint64 soundHash() const;
    int option (const char* name, int fallback) const { return (int) typed.state->state.getProperty (name, fallback); }
    void setOption (const char* name, int v) { typed.state->state.setProperty (name, v, nullptr); relabel(); }

    CaltropProcessor& typed;
    Runes runes;
    CaltropStage stage;
    sk::steps::Strip strip; sk::muster::Door door;
    TakeChip chip;
    std::unique_ptr<sk::rite::Pick> under, things, roll, hex, rate;
    std::unique_ptr<sk::rite::Bar> vary, volume;
    std::unique_ptr<sk::rite::Sources> pictures; Tabs tabs { *this }; int page = 0, namedFor = -1; std::array<sk::rite::Node*, 21> onPage {};
    sk::rite::RiteButton *cast = nullptr, *takesB = nullptr, *formatB = nullptr;
    sk::rite::Node *bend = nullptr, *wash = nullptr, *loose = nullptr, *depth = nullptr, *peak = nullptr;
    std::shared_ptr<Out> out = std::make_shared<Out>();
    juce::uint64 renderedHash = 0; int renderNo = 0, presetSeen = -2, loadsSeen = 0;
    sk::render::Renderer renderer;                             // last: it stops before anything it uses goes away
};
