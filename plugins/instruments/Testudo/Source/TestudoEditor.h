#pragma once

#include "TestudoProcessor.h"
#include "TestudoRender.h"
#include "TestudoSprites.h"
#include "TestudoSources.h"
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

class TestudoEditor;

//==============================================================================
// The pictures of the machine at the size the window shows them: every part is one picture rendered once in Blender (art/), scaled
// down once when the window's size settles, then only slid about or swapped. No OpenGL.
class TestudoSprites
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
// The machine. What moves is what the engine worked out: the stage reads the hands, the roof and the shields from tst::Trace, so what
// lands here is what you hear. Strike the shields, drag a hand for how many there are, tap the roof or pull it down and hold it.
class TestudoStage : public sk::rite::Stage
{
public:
   #ifdef SK_GRIMOIRE
    void relight() { backdrop = {}; repaint(); }   // the look changed: the window behind the machine is drawn again
   #endif
    static inline const juce::Rectangle<int> kArea { 72, 50, 416, 442 };   // in the window; the drawing below is in the window's coordinates

    TestudoStage (TestudoProcessor&, TestudoEditor&);
    ~TestudoStage() override;
    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseExit (const juce::MouseEvent&) override { hover = {}; }

    void strike (int shield, float velocity = 0.95f);
    float roofNow() const { return roof; }
    float drawMs() const { return msAvg; }
    juce::Point<float> shieldAt (int i) const { return partBounds ("sh1_" + std::to_string (i)).getCentre(); }   // (tests)
    juce::Point<float> handAt (int i) const { return partBounds ("arm0_" + std::to_string (i) + "_" + std::to_string (tst::art::kArms - 1)).getCentre(); }
    juce::Point<float> roofAt() const { return partBounds (roofName()).getCentre(); }

private:
    enum Kind { nothing = 0, shield, hand, roofPart };
    struct Hit { int kind = nothing, index = 0; float v = 1.0f; bool operator== (const Hit& o) const { return kind == o.kind && index == o.index; } };
    struct Bit { float x, y, z, vx, vy, vz, life; bool hot; };
    struct Arm { float u = 1.0f, v = 0.0f, hold = 0.0f; };
    struct Coal { float x, y, size, v = 0.0f; };
    struct Ripple { int i; float life, v; };

    // sixty frames a second here; the Stage's own thirty are not used
    struct Clock : public juce::Timer { explicit Clock (TestudoStage& s) : st (s) {} void timerCallback() override { st.frameTick(); } TestudoStage& st; } clock { *this };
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
    void burst (int n, float x, float y, float z, float v, bool hot);

    // the geometry of the camera, in the window's coordinates (a unit of the model is kU pixels): it stands a little to the left
    static constexpr float kU = 35.65f, kX = 268.7f, kY = 261.0f, kC30 = 0.8660254f, kCos = 0.9743701f, kSin = 0.2249511f;
    static float sx (float x, float y) { return kX + (x * kCos - y * kSin) * kU; }
    static float sy (float x, float y, float z) { return kY - ((x * kSin + y * kCos) * 0.5f + z * kC30 - tst::art::kCz) * kU; }
    int   wallOf (int i) const { return juce::jlimit (0, tst::kNumWalls - 1, juce::roundToInt (param (tst::at (i, tst::oWall)))); }
    int   handsOf (int i) const { return juce::jlimit (1, 12, juce::roundToInt (param (tst::at (i, tst::oHands)))); }
    int   roofFrame() const { return juce::jlimit (0, tst::art::kRoofs - 1, juce::roundToInt (roof * (float) (tst::art::kRoofs - 1))); }
    std::string roofName() const { const int f = roofFrame(); return std::string ("roof_") + (f < 10 ? "0" : "") + std::to_string (f); }
    static juce::Point<float> beside (int shield, int arm);    // the three arms of a shield stand beside each other
    juce::Rectangle<float> partBounds (const std::string& name, float dx = 0.0f, float dy = 0.0f) const;
    void put (juce::Graphics&, const std::string& name, float dx = 0.0f, float dy = 0.0f);

    TestudoProcessor& typed;
    TestudoEditor& ed;
    TestudoSprites sprites;
    juce::Image backdrop, plain, frame;                        // the window behind it with the deck, without it (while it shakes), and the finished picture
    float physNow = 0.0f, wantPhys = 0.0f; int settle = 0; bool dirty = true, quietShown = false;
    juce::Point<int> shift;

    tst::Dsp::View view {}; std::uint32_t evAt = 0;
    float roof = 1.0f, wet = 0.0f, shake = 0.0f; bool wasShut = false;
    std::array<float, tst::kShields> env {}, rec {}; std::array<Arm, 15> arms;
    std::vector<Coal> coals; std::vector<Bit> sparks; std::vector<Ripple> ripples;
    Hit hover, held; juce::Point<float> from, last; float moved = 0.0f, roofFrom = 1.0f, handFrom = 0.0f;
    juce::String tagName, tagValue; juce::Point<float> tagAt; float tagT = 0.0f;
    juce::Random rng; float msAvg = 0.0f; double lastMs = 0.0;
    float lastSum = -1.0f; bool stale = true; juce::uint32 lastWheel = 0;
};

//==============================================================================
class TestudoEditor : public sk::rite::Editor
{
public:
    explicit TestudoEditor (TestudoProcessor&);
    ~TestudoEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    static constexpr int kHeight = 781, kStripY = 614;          // the usual window with a line of tabs and two rows of buttons, then the step sequencer
    void castLots();
    void choose (int shield);                                  // the shield the dials on the left and the next step belong to
    int  chosen() const { return sel; }
    bool one() const { return single; }                        // do the dials turn one shield, or all five?
    void turn (int what, float by, bool gesture = true);       // moves a setting of the chosen shield, or of all five, by the same amount
    void drawRunes (juce::Graphics&, juce::Rectangle<float> area) const;   // (the stage draws the ones behind the machine)

private:
    // 24 carved runes on the outer ring, waking clockwise with the output (the family's rune ring, at this window's size)
    struct Runes : public juce::Component, private juce::Timer
    {
        Runes (TestudoProcessor& p, TestudoEditor& e) : proc (p), ed (e) { setInterceptsMouseClicks (false, false); startTimerHz (15); }
        ~Runes() override { stopTimer(); }
        void paint (juce::Graphics& g) override { ed.drawRunes (g, g.getClipBounds().toFloat()); }
        void timerCallback() override;
        TestudoProcessor& proc; TestudoEditor& ed; float level = 0.0f;
    };
    // the takes: click to render, drag to the host
    struct TakeChip : public sk::rite::DragSet
    {
        std::function<void()> onClick; bool wasDragged = false;
        void mouseDown (const juce::MouseEvent& e) override { wasDragged = false; sk::rite::DragSet::mouseDown (e); }
        void mouseDrag (const juce::MouseEvent& e) override { if (e.getDistanceFromDragStart() >= 5) wasDragged = true; sk::rite::DragSet::mouseDrag (e); }
        void mouseUp (const juce::MouseEvent& e) override { sk::rite::DragSet::mouseUp (e); if (! wasDragged && ! e.mods.isPopupMenu() && onClick) onClick(); }
    };
    // the five shields as tabs, each with its picture and number, and the two pages of dials
    struct Tabs : public juce::Component, public juce::SettableTooltipClient
    {
        explicit Tabs (TestudoEditor& e) : ed (e) { setRepaintsOnMouseActivity (true); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        juce::String getTooltip() override;
        juce::Rectangle<int> place (int i) const { return i < 5 ? juce::Rectangle<int> (i * 76, 0, 72, getHeight()) : juce::Rectangle<int> (392 + (i - 5) * 66, 0, 64, getHeight()); }   // 0..4 the shields, 5 and 6 the pages
        int at (juce::Point<int> p) const { for (int i = 0; i < 7; ++i) if (place (i).contains (p)) return i; return -1; }
        TestudoEditor& ed;
    };
    void showPage (int);
    struct Out { std::mutex m; std::vector<juce::File> files; juce::StringArray written, kept; };

    void tick() override;
    void status (juce::String&) override;
    void footer (juce::String& left, juce::String& right) override;
    void relabel();
    void pick (int what, int v);                               // a wall or a striker, for one shield or for all
    void hearSwell();
    void setOne (int shield, int what, float v) { typed.setParamFromUi (tst::at (shield, what), v); }
    int  get (int shield, int what) const { return juce::roundToInt (typed.getParam (tst::at (shield, what))); }
    bool same (int what) const { for (int i = 1; i < tst::kShields; ++i) if (get (i, what) != get (0, what)) return false; return true; }
    void follow (int shield, int what, int phase);             // a dial of the chosen shield moves: the other four follow
    void renderTakes();
    juce::uint64 soundHash() const;
    int option (const char* name, int fallback) const { return (int) typed.state->state.getProperty (name, fallback); }
    void setOption (const char* name, int v) { typed.state->state.setProperty (name, v, nullptr); relabel(); }

    TestudoProcessor& typed;
    Runes runes;
    TestudoStage stage;
    sk::steps::Strip strip; sk::muster::Door door;
    TakeChip chip;
    std::unique_ptr<sk::rite::Pick> wall, with, knobs, swell;
    std::unique_ptr<sk::rite::Bar> over, speed; bool mixed = false;
    std::unique_ptr<sk::rite::Sources> wallPictures, withPictures; Tabs tabs { *this }; int page = 0, painted = -1; std::array<sk::rite::Node*, 8> onPage {};   // the right side: five on Sound, three on Detail
    sk::rite::RiteButton *cast = nullptr, *takesB = nullptr, *formatB = nullptr;
    std::array<std::array<sk::rite::Node*, tst::kNumOne>, tst::kShields> dials {};   // (the wall and the striker have buttons, not dials)
    int sel = 0; bool single = false, following = false; std::array<float, tst::kShields> start {};
    std::shared_ptr<Out> out = std::make_shared<Out>();
    juce::uint64 renderedHash = 0; int renderNo = 0, presetSeen = -2;
    sk::render::Renderer renderer;                             // last: it stops before anything it uses goes away
};
