#pragma once

#include "SpringaldProcessor.h"
#include "SpringaldRender.h"
#include "SpringaldSprites.h"
#include "SkRender.h"
#include "SkRite.h"
#include "SkRitePick.h"
#include "SpringaldSources.h"
#include "SkStepsUI.h"
#include "SkMusterUI.h"
#include <array>
#include <atomic>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

class SpringaldEditor;

//==============================================================================
// The pictures of the machine at the size the window shows them: every part is one picture rendered once in Blender (art/), scaled
// down once when the window's size settles, then only slid about or swapped. No OpenGL.
class SpringaldSprites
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
// The machine and its target. You stand behind it: a shot looses the strings, its bolts fly for as long as the note lasts, and the claw
// goes out for the strings again. The target is the pattern: a column is a step, a row a note of the scale, a bolt that sticks is a step that is on.
// Click the target to put a bolt there or take it out, drag to draw a tune, pull the strings back and let go; the red handles, the nails
// and the ropes are dials too, the quivers change the chord and the frame what the bolts land in.
class SpringaldStage : public sk::rite::Stage
{
public:
   #ifdef SK_GRIMOIRE
    void relight() { backdrop = {}; repaint(); }   // the look changed: the window behind the machine is drawn again
   #endif
    static inline const juce::Rectangle<int> kArea { 76, 52, 408, 442 };   // in the window; the drawing below is in the window's coordinates

    SpringaldStage (SpringaldProcessor&, SpringaldEditor&);
    ~SpringaldStage() override;
    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseExit (const juce::MouseEvent&) override { hover = {}; hoverBoard = false; }

    int  lastNote = 33, lastRow = 0;
    void again (float velocity = 1.0f);                        // the last note once more, unless the pattern is playing
    void rootNote();                                           // the next one is the key itself
    float drawMs() const { return msAvg; }
    static constexpr int kRows = sk::steps::kRows;

private:
    enum Kind { nothing = 0, board, frameEdge, strings, windlass, nails, ropes, quiver };
    struct Hit { int kind = nothing, a = 0, b = 0; bool operator== (const Hit& o) const { return kind == o.kind && a == o.a && b == o.b; } };
    struct Flying { float x, z, T, t; int k; float v; int step, lands; };
    struct Stuck { float x, z, life; int k; };
    struct Bit { float x, y, z, vx, vy, vz, life; int look; };

    // sixty frames a second here; the Stage's own thirty are not used
    struct Clock : public juce::Timer { explicit Clock (SpringaldStage& s) : st (s) {} void timerCallback() override { st.frameTick(); } SpringaldStage& st; } clock { *this };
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
    void readShots();
    void render (float phys);                                  // draws everything that moves into `frame`
    void drawTarget (juce::Graphics&) const;                   // the rows and columns to aim at
    void drawStrings (juce::Graphics&, bool front);
    void burst (float x, float y, float z, int n, float v, int look);
    void shoot (int note, float velocity, int step);
    void putBolt (int column, int row);

    // the geometry of the camera, in the window's coordinates (a unit of the model is kU pixels; the camera never turns)
    static constexpr float kU = 37.826f, kX = 280.0f, kY = 276.5f, kC30 = 0.8660254f, kCos = 0.9743701f, kSin = 0.2249511f, kFoot = 2.34f, kHigh = 4.64f;
    static float sx (float x, float y) { return kX + (x * kCos - y * kSin) * kU; }
    static float sy (float x, float y, float z) { return kY - ((x * kSin + y * kCos) * 0.5f + z * kC30 - spr::art::kCz) * kU; }
    static juce::Point<float> at3 (float x, float y, float z) { return { sx (x, y), sy (x, y, z) }; }
    static juce::Point<float> onBoard (float x, float z) { return at3 (x, spr::art::kBoard[0], z); }
    const sk::steps::Pattern& pat() const { return typed.engineForUi().pattern(); }
    sk::steps::Pattern& pat() { return typed.engineForUi().pattern(); }
    int   columns() const { return pat().length.load() > 16 ? 32 : 16; }
    float colX (float c) const { return -spr::art::kBoard[2] + (c + 0.5f) / (float) columns() * 2.0f * spr::art::kBoard[2]; }
    static float rowZ (float r) { return kFoot + (r + 0.5f) / (float) kRows * kHigh; }
    float rowOf (int note) const;                              // a note's place on the target, between the rows if it is off the scale
    struct Bow { float tx, ty, ny; };
    static Bow bowAt (float drawn);
    float tilt (float y) const { return (y - spr::art::kPivot[1]) * std::tan (aim * spr::art::kTilt); }
    float zAt (float y) const { return spr::art::kSkein[2] + tilt (y); }
    float drawTo() const { return 0.3f + 0.7f * param (spr::pDraw) * 0.01f; }
    float barY() const { return 1.62f - 0.5f * param (spr::pBuzz) * 0.01f; }
    bool  running() const { return pat().now.load() >= 0; }
    const spr::Chord& chord() const { return spr::kChords[juce::jlimit (0, spr::kNumChords - 1, juce::roundToInt (param (spr::pChord)))]; }
    int   choice (int p, int n) const { return juce::jlimit (0, n - 1, juce::roundToInt (param (p))); }
    juce::Rectangle<float> partBounds (const juce::String& name, float dx = 0.0f, float dy = 0.0f) const;
    void put (juce::Graphics&, const juce::String& name, float dx = 0.0f, float dy = 0.0f);
    void putAt (juce::Graphics&, const juce::String& name, float x, float y, float z, float turn = 0.0f, float alpha = 1.0f);

    SpringaldProcessor& typed;
    SpringaldEditor& ed;
    SpringaldSprites sprites;
    juce::Image backdrop, plain, still, frame;                 // the window behind it with the target, without it (while it shakes), the target alone, and the finished picture
    float physNow = 0.0f, wantPhys = 0.0f; int settle = 0; bool dirty = true, quietShown = false; int boardSeen = -1;
    juce::Point<int> shift;

    spr::Dsp::View view {}; std::uint32_t shotAt = 0;
    std::array<float, 4> swing {}; float energy = 0.0f;
    enum Phase { cocked, loosed, fetch, winding, byHand } phase = cocked;
    float drawn = 1.0f, drawnV = 0.0f, claw = 1.0f, quiet = 0.0f, aim = 0.3f, aimTo = 0.3f, wheel = 0.0f, wheelV = 0.0f, recoil = 0.0f, recoilV = 0.0f, shake = 0.0f;
    float glowV = 0.0f, glowX = 0.0f, glowZ = 0.0f; juce::Colour glowC;
    std::array<float, 32> hitGlow {}; std::vector<Flying> fly; std::vector<Stuck> stuck; std::vector<Bit> bits; int liveCol = 7;
    Hit hover, held; bool hoverBoard = false; juce::Point<float> from, last; float moved = 0.0f, pull = -1.0f, pulled = 0.8f; bool takeOut = false, wiping = false;
    juce::String tagName, tagValue; juce::Point<float> tagAt; float tagT = 0.0f;
    juce::Random rng; float msAvg = 0.0f; double lastMs = 0.0;
    float frameDt = 0.0f; juce::int64 lastSum = -1; bool stale = true;
    int offIn = 0, offNote = -1;                               // ticks until a note shot from the window is let go
};

//==============================================================================
class SpringaldEditor : public sk::rite::Editor, public juce::FileDragAndDropTarget
{
public:
    explicit SpringaldEditor (SpringaldProcessor&);
    ~SpringaldEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    static constexpr int kHeight = 781, kStripY = 614;          // the usual window with a line of controls and two rows of buttons, then the step sequencer
    void openChords() { if (chordB != nullptr) chordB->open(); }
    void openLands() { if (landsB != nullptr) landsB->open(); }
    // the player's own wavetable: a file from the list of strings, or dropped on the window
    void chooseWaves();
    bool loadWaves (const juce::File&);
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1 && juce::File (f[0]).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3"); }
    void filesDropped (const juce::StringArray& f, int, int) override { loadWaves (juce::File (f[0])); }
    void castLots();
    void drawRunes (juce::Graphics&, juce::Rectangle<float> area) const;   // (the stage draws the ones behind the machine)
    sk::steps::Strip strip; sk::muster::Door door;

private:
    // 24 carved runes on the outer ring, waking clockwise with the output (the family's rune ring, at this window's size)
    struct Runes : public juce::Component, private juce::Timer
    {
        Runes (SpringaldProcessor& p, SpringaldEditor& e) : proc (p), ed (e) { setInterceptsMouseClicks (false, false); startTimerHz (15); }
        ~Runes() override { stopTimer(); }
        void paint (juce::Graphics& g) override { ed.drawRunes (g, g.getClipBounds().toFloat()); }
        void timerCallback() override;
        SpringaldProcessor& proc; SpringaldEditor& ed; float level = 0.0f;
    };
    // the takes, or the loop: click to render, drag to the host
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
        explicit Tabs (SpringaldEditor& e) : ed (e) { setRepaintsOnMouseActivity (true); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent& e) override { ed.showPage (e.x * 2 / juce::jmax (1, getWidth())); }
        juce::String getTooltip() override { return getMouseXYRelative().x * 2 < getWidth() ? juce::String ("The main dials.") : juce::String ("The finer dials: the strings and the knocks on the left, the envelope and the finish on the right."); }
        SpringaldEditor& ed;
    };
    void showPage (int);
    struct Out { std::mutex m; std::vector<juce::File> files; juce::StringArray written, kept; };

    void tick() override;
    void status (juce::String&) override;
    void footer (juce::String& left, juce::String& right) override;
    void relabel();
    void renderFiles();
    bool wantsLoop() const { return option ("renderWhat", 0) == 0 && ! typed.engineForUi().pattern().empty(); }
    int  presetNow() const { const int i = typed.getPresetIndex(); return i >= 0 && i < spr::kNumPresets ? i : 0; }
    juce::uint64 soundHash() const;
    int option (const char* name, int fallback) const { return (int) typed.state->state.getProperty (name, fallback); }
    void setOption (const char* name, int v) { typed.state->state.setProperty (name, v, nullptr); relabel(); }

    SpringaldProcessor& typed;
    Runes runes;
    SpringaldStage stage;
    TakeChip chip;
    std::unique_ptr<sk::rite::Pick> stringB, chordB, landsB, envB;
    std::unique_ptr<sk::rite::Bar> envAmt, envFall, attack, glideBar;
    std::unique_ptr<sk::rite::Pick> filterB, envB2;
    std::unique_ptr<sk::rite::Sources> pictures; Tabs tabs { *this }; int page = 0, namedFor = -1; std::array<sk::rite::Node*, 20> onPage {};
    std::unique_ptr<juce::FileChooser> chooser; juce::String waveNote; juce::uint32 noteAt = 0; int stringWas = -1;
    sk::rite::RiteButton *cast = nullptr, *whatB = nullptr, *takesB = nullptr, *formatB = nullptr;
    std::shared_ptr<Out> out = std::make_shared<Out>();
    juce::uint64 renderedHash = 0; int renderNo = 0, presetSeen = -2, loadsSeen = 0;
    sk::render::Renderer renderer;                             // last: it stops before anything it uses goes away
};
