#pragma once

#include "DeadfallProcessor.h"
#include "DeadfallRender.h"
#include "DeadfallSprites.h"
#include "DeadfallSources.h"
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

class DeadfallEditor;

//==============================================================================
// The pictures of the machine at the size the window shows them: every part is one picture rendered once in Blender (art/), scaled
// down once when the window's size settles, then only slid about or swapped. No OpenGL.
class DeadfallSprites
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
// The machine. What moves is what the engine worked out: the stage reads the weight's position from dfl::Trace, so a hard hit
// stretches the spring further here too. A kick swings about fifty times a second, so Strobe shows real positions picked so
// that the eye can follow, and Slow replays the last hit at an eighth of its speed. Press the keys, pull the hammer, drag the
// weight, the magnets, the floor and the ring; each is also a dial.
class DeadfallStage : public sk::rite::Stage
{
public:
   #ifdef SK_GRIMOIRE
    void relight() { backdrop = {}; repaint(); }   // the look changed: the window behind the machine is drawn again
   #endif
    static inline const juce::Rectangle<int> kArea { 80, 50, 400, 442 };   // in the window; the drawing below is in the window's coordinates

    DeadfallStage (DeadfallProcessor&, DeadfallEditor&);
    ~DeadfallStage() override;
    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseExit (const juce::MouseEvent&) override { hover = {}; }

    int  lastNote = 31, octave = 0;
    void followPattern();
    bool slow = false;
    void strike (float velocity, int note);
    void strikeAndLeave (float velocity = 1.0f);               // a click: held for a moment, longer when Hold is up
    float drawMs() const { return msAvg; }

private:
    enum Kind { nothing = 0, key, weight, hammer, brake, floorPart, ring, crown };
    struct Hit { int kind = nothing, index = 0; bool operator== (const Hit& o) const { return kind == o.kind && index == o.index; } };
    struct Bit { float x, y, z, vx, vy, vz, life, size; };

    // sixty frames a second here; the Stage's own thirty are not used
    struct Clock : public juce::Timer { explicit Clock (DeadfallStage& s) : st (s) {} void timerCallback() override { st.frameTick(); } DeadfallStage& st; } clock { *this };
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
    void shown (float dt, float* z);
    void render (float phys);                                  // draws the machine into `frame`
    void burst (std::vector<Bit>&, int n, float x, float z, float v, bool dust);

    // the geometry of the camera, in the window's coordinates (a unit of the model is kU pixels)
    static constexpr float kU = 37.826f, kX = 280.0f, kY = 274.8f, kSw = 0.5f, kIron = 0.9f;
    static float sx (float x) { return kX + x * kU; }
    static float sy (float y, float z) { return kY - (y * 0.5f + z * 0.8660254f - dfl::art::kCz) * kU; }
    static juce::Point<float> polar (float r, float a, float z) { return { sx (r * std::sin (a)), sy (-r * std::cos (a), z) }; }
    int   irons() const;
    float footRest() const { const int n = irons(); return n == 1 ? dfl::art::kWeightFoot : dfl::art::kWeightTop - 0.69f - (float) (n - 1) * kIron; }
    float floorTop() const { return dfl::art::kFloorLow + (footRest() - dfl::art::kFloorLow) * param (dfl::pFloor) * 0.01f; }
    float topLift() const { return dfl::art::kSpringRest - 0.3f; }
    float decayPos() const;                                    // 0..1: how far out the side magnets are
    float gap() const { return decayPos() * 0.92f * kU * 0.97f; }
    juce::Rectangle<float> partBounds (const juce::String& name, float dx = 0.0f, float dy = 0.0f) const;
    void put (juce::Graphics&, const juce::String& name, float dx = 0.0f, float dy = 0.0f);

    DeadfallProcessor& typed;
    DeadfallEditor& ed;
    DeadfallSprites sprites;
    juce::Image backdrop, plain, frame;                        // the window behind it with the tower, without it (while it shakes), and the finished picture
    float physNow = 0.0f, wantPhys = 0.0f; int settle = 0; bool dirty = true, quietShown = false;
    juce::Point<int> shift;

    dfl::Dsp::View view {}; bool haveView = false;
    std::uint32_t at = 0, evAt = 0, hitStep = 0, slowHit = 0; bool started = false;
    std::array<std::uint32_t, 4> ups {}; int nUps = 0; float lastX = 0.0f;
    std::vector<float> wave; int waveAt = 0; float waveOn = 0.0f, energy = 0.0f;
    float phase = 0.0f, lifted = 0.0f, liftV = 0.0f, slowT = 0.0f, foot = 0.0f, top = 0.0f, speed = 0.0f;
    float hamA = 7.0f, hamV = 0.0f, hamPull = -1.0f, shake = 0.0f, flash = 0.0f, boom = 0.0f, glowUp = 0.0f; bool landed = false;
    std::vector<Bit> dust, drops, sparks;
    std::array<float, 13> keyV {}; int keyDown = -1, keyFlash = -1; float keyFlashT = 0.0f;
    Hit hover, held; juce::Point<float> from, last; float moved = 0.0f, grabZ = 0.0f, pulled = 0.3f; bool dragging = false;
    juce::String tagName, tagValue; juce::Point<float> tagAt; float tagT = 0.0f;
    juce::Random rng; float msAvg = 0.0f; double lastMs = 0.0;
    float frameDt = 0.0f, lastSum = -1.0f; bool stale = true; juce::uint32 lastWheel = 0;
    int offIn = 0, offNote = -1;                               // ticks until a clicked note is let go
};

//==============================================================================
class DeadfallEditor : public sk::rite::Editor
{
public:
    explicit DeadfallEditor (DeadfallProcessor&);
    ~DeadfallEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    static constexpr int kHeight = 781, kStripY = 614;          // the usual window with a line of controls and two rows of buttons, then the step sequencer
    static int stepsOf (int param);
    void openFall() { if (letGo != nullptr) letGo->open(); }
    void openGrowl() { if (growl != nullptr) growl->open(); }
    void castLots();
    void keyPicked (int note) { strip.chooseKey (note); }       // a stone key was pressed: the steps play it too
    void drawRunes (juce::Graphics&, juce::Rectangle<float> area) const;   // (the stage draws the ones behind the machine)

private:
    // 24 carved runes on the outer ring, waking clockwise with the output (the family's rune ring, at this window's size)
    struct Runes : public juce::Component, private juce::Timer
    {
        Runes (DeadfallProcessor& p, DeadfallEditor& e) : proc (p), ed (e) { setInterceptsMouseClicks (false, false); startTimerHz (15); }
        ~Runes() override { stopTimer(); }
        void paint (juce::Graphics& g) override { ed.drawRunes (g, g.getClipBounds().toFloat()); }
        void timerCallback() override;
        DeadfallProcessor& proc; DeadfallEditor& ed; float level = 0.0f;
    };
    // the takes: click to render, drag to the host
    struct TakeChip : public sk::rite::DragSet
    {
        std::function<void()> onClick; bool wasDragged = false;
        void mouseDown (const juce::MouseEvent& e) override { wasDragged = false; sk::rite::DragSet::mouseDown (e); }
        void mouseDrag (const juce::MouseEvent& e) override { if (e.getDistanceFromDragStart() >= 5) wasDragged = true; sk::rite::DragSet::mouseDrag (e); }
        void mouseUp (const juce::MouseEvent& e) override { sk::rite::DragSet::mouseUp (e); if (! wasDragged && ! e.mods.isPopupMenu() && onClick) onClick(); }
    };
    // the two pages of dials, at the right of the line under the machine
    struct Tabs : public juce::Component, public juce::SettableTooltipClient
    {
        explicit Tabs (DeadfallEditor& e) : ed (e) { setRepaintsOnMouseActivity (true); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent& e) override { ed.showPage (e.x * 2 / juce::jmax (1, getWidth())); }
        juce::String getTooltip() override { return getMouseXYRelative().x * 2 < getWidth() ? juce::String ("The main dials.") : juce::String ("The finer dials: the blow and what it throws on the left, the finish on the right."); }
        DeadfallEditor& ed;
    };
    void showPage (int);
    struct Out { std::mutex m; std::vector<juce::File> files; juce::StringArray written, kept; };

    void tick() override;
    void status (juce::String&) override;
    void footer (juce::String& left, juce::String& right) override;
    void relabel();
    void renderTakes();
    juce::uint64 soundHash() const;
    int option (const char* name, int fallback) const { return (int) typed.state->state.getProperty (name, fallback); }
    void setOption (const char* name, int v) { typed.state->state.setProperty (name, v, nullptr); relabel(); }

    DeadfallProcessor& typed;
    Runes runes;
    DeadfallStage stage;
    sk::steps::Strip strip; sk::muster::Door door;
    TakeChip chip;
    std::unique_ptr<sk::rite::Pick> hang, over, letGo, growl;
    std::unique_ptr<sk::rite::Bar> fold, clip, cut, glideBar, fallTime;
    std::unique_ptr<sk::rite::Pick> voices, lands, caught;
    std::unique_ptr<sk::rite::Sources> hangPictures, overPictures; Tabs tabs { *this }; int page = 0; std::array<sk::rite::Node*, 20> onPage {};
    sk::rite::RiteButton *cast = nullptr, *takesB = nullptr, *formatB = nullptr, *watchB = nullptr;
    std::shared_ptr<Out> out = std::make_shared<Out>();
    juce::uint64 renderedHash = 0; int renderNo = 0, presetSeen = -2, loadsSeen = 0;
    sk::render::Renderer renderer;                             // last: it stops before anything it uses goes away
};
