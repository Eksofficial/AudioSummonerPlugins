#pragma once

// The Conflux window (the grand Hand): 900 x 624 logical pixels like every plugin, scaled smoothly (0.7x to 2.5x).
//   Header   CONFLUX, four tabs (RITUAL, SIGILS, PERFORM, MASTER) with a sliding underline,
//            the preset chip, ROLL and the Divination seed.
//   RITUAL   a plate (860 x 212 at 20, 62): the Codex list | the ring | the Sigils list and Bindings; under it a row of
//            cards (y 282 to 590): I the Ritual, II the selected Sigil, III the Macros, and the big IV, the selected place.
//   Others   SIGILS, PERFORM and MASTER (ConfluxPanels.h, 840 x 500) stand inside a framed plate of the same
//            size as the RITUAL page (860 x 528). Panels slide and cross-fade when you switch.
//   Footer   ring / lane / Sigil / Binding counts, the status / hover line, the credit line.
// Everything live comes from the View (ConfluxView.h), copied about 40 times a second; with no View yet
// the ring is drawn from the parameters alone.

#include "ConfluxProcessor.h"
#include "ConfluxPanels.h"
#include "ConfluxFx.h"
#include "SkRite.h"
#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace cfx::ui
{
    constexpr int kW = 900, kH = 624;
    inline const juce::Rectangle<int> kPlate { 20, 62, 860, 528 };      // the framed page (RITUAL draws its own plate and cards)
    inline const juce::Rectangle<int> kContent { 30, 76, 840, 500 };    // a secondary panel, centred in the framed plate

    inline int placeParam (int place) { return place < kSlots ? pSlot0 + place : pLane0 + (place - kSlots); }

    // The Ritual as the parameters say, with the engine's rule: an Invocation stands at the first place
    // that holds it (ring before lane); a later duplicate counts as empty.
    struct Layout
    {
        int raw[kPlaces] {};      // each place's value (0 empty, otherwise Inv + 1)
        int inv[kPlaces] {};      // the Invocation standing there, or -1
        int at[kNumInv] {};       // the place each Invocation stands at, or -1
        int nRing = 0, nLane = 0;
        void read (const ConfluxProcessor& p);
        bool sameAs (const Layout& o) const;
    };

    class RitualPanel;
    class ConfluxEditor;

    //==========================================================================
    // A choice or a switch for the drawer, the same footprint as a Node dial: < value > (click the sides to
    // step, the middle for the list), or a switch.
    class Pick : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Pick (ConfluxProcessor& p, int param, juce::String label);
        float lit = 0.0f;

        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }

    private:
        void set (float v);
        const sk::ParamInfo& info;
        juce::String name;
        float value = 0.0f;
        std::unique_ptr<juce::ParameterAttachment> att;
    };

    //==========================================================================
    // A horizontal slider for the cards: name left, value right, a track with a diamond. Attaches to its parameter.
    class Bar : public juce::Slider
    {
    public:
        Bar (ConfluxProcessor& p, int param, juce::String label);
        void paint (juce::Graphics& g) override;
    private:
        const sk::ParamInfo& info;
        juce::String name;
        std::unique_ptr<juce::SliderParameterAttachment> att;
    };

    //==========================================================================
    // The Codex: all nineteen Invocations as a list under their four disciplines (colour mark, theme name, plain
    // function; the ones that stand are lit). Click to call one to the selected place (or to open one that stands).
    class Codex : public juce::Component
    {
    public:
        explicit Codex (RitualPanel& p);
        void frame (float dt);

        void paint (juce::Graphics& g) override;
        void resized() override;
        void mouseMove (const juce::MouseEvent& e) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent&) override { dragBar = false; }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override;

    private:
        struct Entry { int kind = 0; int disc = 0; int inv = -1; float y = 0, h = 0; };   // kind 0: discipline, 1: Invocation
        void rebuild();
        juce::Rectangle<float> listArea() const { return { 0.0f, 0.0f, (float) getWidth(), (float) getHeight() }; }
        int entryAt (juce::Point<float> p) const;
        float maxScroll() const { return juce::jmax (0.0f, contentH - listArea().getHeight()); }

        RitualPanel& panel;
        juce::TextEditor search;     // (kept for the filter code; never shown)
        std::vector<Entry> entries;
        float scroll = 0.0f, target = 0.0f, contentH = 0.0f, t = 0.0f;
        int hover = -1;
        bool dragBar = false;
        float dragStartY = 0.0f, dragStartScroll = 0.0f;
    };

    //==========================================================================
    // The ring: places, the conduit, Bindings, and everything that moves. It draws in its own 404 x 500 space; the
    // RitualPanel puts it, scaled by kS, in the middle of the plate. (The Sigils now stand in their own list.)
    class Ring : public juce::Component
    {
    public:
        explicit Ring (RitualPanel& p);
        void frame (float dt);

        // events
        void materialiseAll (float stagger);
        void rollFx();
        void purifyFx();

        static constexpr float kS = 0.62f;     // how much of its own size the ring is drawn at on the plate
        static constexpr float kCx = 202.0f, kCy = 246.0f, kR = 134.0f, kLaneR = 60.0f;
        static constexpr float kNodeR = 17.0f, kLaneNodeR = 13.0f, kInDeg = 12.0f, kArcDeg = 336.0f;
        static juce::Point<float> centre() { return { kCx, kCy }; }
        static float placeDeg (int k) { return k < kSlots ? 25.0f + (float) k * 310.0f / (float) (kSlots - 1) : 215.0f - (float) (k - kSlots) * 35.0f; }
        static juce::Point<float> placePos (int k) { return fx::polar (centre(), k < kSlots ? kR : kLaneR, fx::deg (placeDeg (k))); }
        static float nodeR (int k) { return k < kSlots ? kNodeR : kLaneNodeR; }

        void paint (juce::Graphics& g) override;
        void mouseMove (const juce::MouseEvent& e) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent& e) override;

    private:
        struct NodeFx
        {
            juce::Point<float> pos;
            bool init = false;
            float birth = 10.0f, lift = 0.0f, flash = 0.0f, sel = 0.0f, flare = 0.0f, flareCool = 0.0f, slow = 0.0f;
            float om[2] {};
        };
        struct Ghost { int inv = -1; juce::Point<float> pos; float t = 1.0f, r = 10.0f; };
        struct Wave { juce::Point<float> pos; float t = 1.0f, r0 = 10.0f, grow = 40.0f, dur = 0.6f; juce::uint32 argb = 0; };
        struct Pulse { float u = 2.0f, amp = 1.0f; };

        void detectEvents();
        void burst (int inv, juce::Point<float> p, float r, int count);
        void dissolve (int inv, juce::Point<float> p, float r);
        void wave (juce::Point<float> p, float r0, float grow, float dur, juce::Colour c);
        void sparksAt (juce::Point<float> p, juce::Colour c, int n, float speed);
        void buildStatic (float scale);
        int sigilTargetInv (int s, int k) const;
        bool bindPresent (int b) const;
        juce::Point<float> bindMid (int b, juce::Point<float>& a, juce::Point<float>& q, juce::Point<float>& z) const;
        int placeAt (juce::Point<float> p) const;
        int bindAt (juce::Point<float> p) const;
        void updateHover();

        void drawGeometry (juce::Graphics& g);
        void drawConduit (juce::Graphics& g);
        void drawBindings (juce::Graphics& g);
        void drawSigils (juce::Graphics& g);
        void drawEmpty (juce::Graphics& g, int k);
        void drawNode (juce::Graphics& g, int k, int inv, juce::Point<float> at, float alphaMul);
        void drawMiddle (juce::Graphics& g);
        void drawMarkers (juce::Graphics& g);
        void label (juce::Graphics& g, const juce::String& s, juce::Point<float> at, juce::Colour c, float h, float w = 140.0f);

        RitualPanel& panel;
        std::array<NodeFx, kNumInv> nfx {};
        std::array<Ghost, 8> ghosts {};
        std::array<Wave, 14> waves {};
        std::array<Pulse, 4> pulses {};
        std::array<float, 34> comets {};
        std::array<float, 9> laneComets {};
        std::array<float, kBinds> bindFlash {};
        std::array<bool, kBinds> bindWasOn {};
        std::array<float, kSigils> sigSm {};
        float level = 0, outLevel = 0, beatGlow = 0, runeBoost = 0, ringFlash = 0, purify = 0;
        float runeA = 0, runeB = 0, tickA = 0, starA = 0, hexA = 0, time = 0, lastBeat = 0, freeBeat = 0, grSm = 0, rotSm = 0;
        int beatCount = 0, frameNo = 0;
        Layout last;
        bool haveLast = false;

        int hoverPlace = -1, hoverBind = -1, dragFrom = -1;
        bool mouseIn = false, dragging = false;
        juce::Point<float> mouse { kCx, kCy }, dragPos, downPos;
        juce::Point<float> parallax;
        juce::String focusTitle, focusSub;     // what the middle of the ring names while you hover something
        juce::Colour focusCol { 0xffe4dcc8 };
        float focusAmt = 0.0f;

        juce::Image dot, staticLayer;
        float staticScale = 0.0f;
        fx::Aurora aurora;
        fx::Dust dust;
        fx::Particles parts;
        fx::Rng rng { 0x51f15eedu };
        juce::Path conduit, laneArc, runeOuter, runeInner, ticksOuter, ticksInner, nonagram, hexagram, selRunesRing, selRunesLane, crackPath, dia4, dia3, dia6;
        juce::Path tmp, strandA, strandB;
    };

    //==========================================================================
    // The Sigils on the plate: eight rows, each with a live mini trace, its name and the depth of its first target.
    // Click to select (card II shows it); double-click to open the SIGILS page.
    class SigilList : public juce::Component, public juce::TooltipClient
    {
    public:
        explicit SigilList (RitualPanel& p);
        void frame (float dt);
        void paint (juce::Graphics& g) override;
        void mouseMove (const juce::MouseEvent& e) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDoubleClick (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;   // 1.11: drag a Sigil onto a control of the selected place to bind it
        juce::String getTooltip() override;
        static constexpr int kRowH = 17, kHist = 36;

    private:
        int rowAt (juce::Point<float> p) const { const int r = (int) (p.y / (float) kRowH); return (p.y >= 0.0f && r < kSigils) ? r : -1; }
        RitualPanel& panel;
        std::array<std::array<float, kHist>, kSigils> hist {};
        float used[kSigils] {};
        int hover = -1, head = 0, tickNo = 0;
    };

    // The active Bindings as chips (click one to switch it off), and the thread chip that lists all of them.
    class BindStrip : public juce::Component, public juce::TooltipClient
    {
    public:
        explicit BindStrip (RitualPanel& p) : panel (p) {}
        void frame (float dt);
        void paint (juce::Graphics& g) override;
        void mouseMove (const juce::MouseEvent& e) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent& e) override;
        juce::String getTooltip() override;

    private:
        struct Chip { juce::Rectangle<float> r; int bind = -1; int kind = 0; juce::String text; };   // kind 0 a Binding, 1 "+n more", 2 the thread chip
        void layout (std::vector<Chip>& out) const;
        void menu();
        RitualPanel& panel;
        int hover = -1;
        juce::uint32 sig = 0;
    };

    //==========================================================================
    // The cards under the plate. I the Ritual: Mix, Output, Ceiling.
    class RitualCard : public juce::Component
    {
    public:
        explicit RitualCard (RitualPanel& p);
        void frame (float dt);
        void paint (juce::Graphics& g) override;
        void resized() override;
    private:
        RitualPanel& panel;
        sk::rite::Node mix;
        Bar out, ceil;
        sk::rite::RiteButton open { "MASTER" };
    };

    // II the Sigil: the selected Sigil's Depth (first target) and Rate, what it drives, a link to the SIGILS page.
    class SigilMini : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit SigilMini (RitualPanel& p);
        void frame (float dt);
        void paint (juce::Graphics& g) override;
        void resized() override;
        void mouseDrag (const juce::MouseEvent& e) override;   // 1.11: drag the shown Sigil onto a control
    private:
        void show();
        RitualPanel& panel;
        std::array<std::unique_ptr<sk::rite::Node>, kSigils> depth;
        std::array<std::unique_ptr<Bar>, kSigils> rate;
        sk::rite::RiteButton open { "SIGILS" };
        int shown = -1;
        float t = 0.0f;
    };

    // III the Macros: the four macro dials and a link to the PERFORM page.
    class MacroCard : public juce::Component
    {
    public:
        explicit MacroCard (RitualPanel& p);
        void frame (float dt);
        void paint (juce::Graphics& g) override;
        void resized() override;
    private:
        RitualPanel& panel;
        std::array<std::unique_ptr<sk::rite::Node>, kMacros> dial;
        sk::rite::RiteButton open { "PERFORM" };
    };

    //==========================================================================
    // IV, the big card: the selected place's Invocation (glyph, tag, name, its controls in two rows of three, its Mix,
    // its two live Omens, the Bindings it is in, the Sigils reaching in). An empty place shows the message pointing at the Codex.
    class Drawer : public juce::Component, public juce::DragAndDropTarget
    {
    public:
        explicit Drawer (RitualPanel& p);
        void frame (float dt);

        void paint (juce::Graphics& g) override;
        void resized() override { place(); }
        void mouseMove (const juce::MouseEvent& e) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void paintOverChildren (juce::Graphics& g) override;
        // 1.11: a Sigil dragged from the plate or card II lands on one of the selected place's controls and starts moving it
        bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("sigil:"); }
        void itemDragEnter (const SourceDetails& d) override { dragSigil = d.description.toString().substring (6).getIntValue(); itemDragMove (d); }
        void itemDragMove (const SourceDetails& d) override;
        void itemDragExit (const SourceDetails&) override { dragSigil = -1; dropParam = -1; repaint(); }
        void itemDropped (const SourceDetails& d) override;

    private:
        struct Ctl { std::unique_ptr<juce::Component> comp; sk::rite::Node* node = nullptr; Pick* pick = nullptr; int param = -1; };
        int controlAt (juce::Point<int> p) const;      // the continuous control of the shown place under p (a Sigil can move it), or -1
        int dragSigil = -1, dropParam = -1;
        struct Chip { juce::Rectangle<float> r; int bind = -1; int kind = 0; juce::String text; };   // kind 0 a Binding, 1 "+n more"
        void build (int inv);
        void place();
        void layoutChips (std::vector<Chip>& out) const;
        void bindMenu();

        RitualPanel& panel;
        std::array<std::vector<Ctl>, kNumInv> mainCtl, moreCtl;
        std::array<bool, kNumInv> built {};
        sk::rite::RiteButton moreBtn { "MORE" }, awayBtn { "SEND AWAY" }, purifyBtn { "PURIFY" };
        int shownInv = -2, hoverChip = -1, nRows = 0, frameNo = 0;
        bool more = false, shownMore = false;
        std::array<int, 8> rows {};
        float om[2] {}, purifyFlash = 0.0f, t = 0.0f;
    };

    //==========================================================================
    class RitualPanel : public ConfluxPanel
    {
    public:
        RitualPanel (ConfluxProcessor& p, ConfluxEditor& e);
        void tick() override { frame (1.0f / 30.0f); }
        void frame (float dt);
        void resized() override;
        void paint (juce::Graphics& g) override;

        // what the children share
        ConfluxProcessor& proc;
        ConfluxEditor& editor;
        Layout lay;
        int selInv = -1, selPlace = -1, pending = -1, selSigil = 0;
        float rolling = 0.0f;
        juce::String hint;

        const View& view() const;
        bool live() const;
        float omen (int inv, int k) const;   // the live Omen of an Invocation that stands (0 when none)
        bool bypassed() const;
        juce::uint32 seed() const;
        int activeBindings() const;          // how many Bindings are switched on

        // actions
        void select (int place);
        void arm (int place);
        void codexPick (int inv);
        void sendAway (int place);
        void swapPlaces (int a, int b);
        void toggleParam (int param);
        int nextTarget() const;             // where a Codex pick would go, or -1
        void openSigils();
        void openPerform();
        void openMaster();
        void onRoll();
        void setParams (const int* idx, const float* val, int n);   // one gesture group: one undo step

        Codex codex;
        struct ZoomHost : juce::Component
        {
            bool zoomed = false;
            void paint (juce::Graphics& g) override
            {
                if (! zoomed) return;
                g.fillAll (juce::Colour (0xff06080b));                       // zoomed in, the ring covers the page
                g.setColour (juce::Colour (0xff16232a));
                g.drawRect (getLocalBounds(), 1);
            }
        };
        ZoomHost ringHost;                  // clips the scaled ring to its slot on the plate; zoomed, it fills the page
        juce::TextButton zoomButton { "ZOOM IN" };
        bool zoomed = false;
        void setZoom (bool on);
        Ring ring;
        SigilList sigils;
        BindStrip binds;
        RitualCard cardRitual;
        SigilMini cardSigil;
        MacroCard cardMacro;
        Drawer drawer;
    };

    //==========================================================================
    class ConfluxEditor : public juce::Component, public juce::DragAndDropContainer, private juce::Timer
    {
    public:
        explicit ConfluxEditor (ConfluxProcessor& p);
        ~ConfluxEditor() override;

        void paint (juce::Graphics& g) override;
        void resized() override;
        void mouseMove (const juce::MouseEvent& e) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent& e) override;

        void showTab (int i);
        const View& getView() const { return view; }
        bool isLive() const { return haveView && staleTime < 0.5f; }
        juce::uint32 getSeed() const { return seed; }
        bool isBypassed() const;

    private:
        void timerCallback() override;
        void roll();
        void commitSeed();
        void buildBackground (float scale);
        int tabAt (juce::Point<float> p) const;
        static float tabX (int i) { return 190.0f + (float) i * 78.0f; }
        juce::String statusLine() const;

        ConfluxProcessor& proc;
        sk::rite::LookAndFeel lnf;
        sk::help::StyledTipWindow tips;   // the kit's tip card, always on
        brand::Hook brandHook { *this };
        sk::rite::Chip chip;
        sk::rite::RiteButton rollBtn { "ROLL" };
        sk::rite::RiteButton licenseBtn { "ENTER KEY" };   // a paid plugin: shown only while unlicensed (1.19.3; the window had nowhere to enter a key)
        juce::TextEditor seedBox;
        std::unique_ptr<RitualPanel> ritual;
        std::array<std::unique_ptr<ConfluxPanel>, 3> others;
        std::array<ConfluxPanel*, 4> tabs {};

        View view {};
        bool haveView = false;
        long long lastTicks = -1;
        float staleTime = 10.0f;

        int tab = 0, prevTab = -1, hoverTab = -1, transDir = 1, frameNo = 0;
        float trans = 1.0f, ulX = 190.0f, ulW = 78.0f, t = 0.0f, otherTick = 0.0f, level = 0.0f;
        double lastMs = 0.0;
        juce::uint32 seed = 41729;
        juce::Image bg;
        float bgScale = 0.0f;
        juce::String lastStatus, lastLeft;
    };

    //==========================================================================
    // The plugin window: the content scaled smoothly, with a fixed aspect, remembered in proc.uiScale.
    class ConfluxWindow : public juce::AudioProcessorEditor
    {
    public:
        explicit ConfluxWindow (ConfluxProcessor& p);
        void resized() override;
        void paint (juce::Graphics& g) override { g.fillAll (look::kBg); }

    private:
        ConfluxProcessor& proc;
        std::unique_ptr<ConfluxEditor> content;
        bool ready = false;
    };
}
