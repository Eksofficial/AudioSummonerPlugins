#pragma once

// The Conflux window (1.2 to 1.4): 880 x 620 logical pixels, scaled smoothly (0.7x to 2.5x).
//   Header   CONFLUX, five tabs (RITUAL, SIGILS, PERFORM, GRIMOIRE, MASTER) with a sliding underline,
//            the preset chip, ROLL and the Divination seed.
//   Content  840 x 500 at 20, 76: the RITUAL tab (Codex | ring | drawer, here) or one of the four
//            panels from ConfluxPanels.h. Panels slide and cross-fade when you switch.
//   Footer   the Manifestation (and BYPASSED), the status / hover line, the version.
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
    constexpr int kW = 880, kH = 620;
    inline const juce::Rectangle<int> kContent { 20, 76, 840, 500 };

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
    // The Codex: every Invocation by discipline, with a search box. Click to place (or to open one that stands).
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
        juce::Rectangle<float> listArea() const { return { 0.0f, 30.0f, (float) getWidth(), (float) getHeight() - 34.0f }; }
        int entryAt (juce::Point<float> p) const;
        float maxScroll() const { return juce::jmax (0.0f, contentH - listArea().getHeight()); }

        RitualPanel& panel;
        juce::TextEditor search;
        std::vector<Entry> entries;
        float scroll = 0.0f, target = 0.0f, contentH = 0.0f, t = 0.0f;
        int hover = -1;
        bool dragBar = false;
        float dragStartY = 0.0f, dragStartScroll = 0.0f;
    };

    //==========================================================================
    // The ring: places, the conduit, Bindings, Sigils, and everything that moves.
    class Ring : public juce::Component
    {
    public:
        explicit Ring (RitualPanel& p);
        void frame (float dt);

        // events
        void materialiseAll (float stagger);
        void rollFx();
        void purifyFx();

        static constexpr float kCx = 202.0f, kCy = 246.0f, kR = 134.0f, kLaneR = 60.0f, kSigR = 186.0f;
        static constexpr float kNodeR = 17.0f, kLaneNodeR = 13.0f, kInDeg = 12.0f, kArcDeg = 336.0f;
        static juce::Point<float> centre() { return { kCx, kCy }; }
        static float placeDeg (int k) { return k < kSlots ? 25.0f + (float) k * 310.0f / (float) (kSlots - 1) : 215.0f - (float) (k - kSlots) * 35.0f; }
        static juce::Point<float> placePos (int k) { return fx::polar (centre(), k < kSlots ? kR : kLaneR, fx::deg (placeDeg (k))); }
        static float nodeR (int k) { return k < kSlots ? kNodeR : kLaneNodeR; }
        juce::Point<float> sigilPos (int s) const;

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
        int sigilAt (juce::Point<float> p) const;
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

        int hoverPlace = -1, hoverBind = -1, hoverSigil = -1, dragFrom = -1;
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
    // The drawer: the selected Invocation's dials, its Omens, its Bindings and the Sigils that reach in.
    class Drawer : public juce::Component
    {
    public:
        explicit Drawer (RitualPanel& p);
        void frame (float dt);

        void paint (juce::Graphics& g) override;
        void resized() override { place(); }
        void mouseMove (const juce::MouseEvent& e) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent& e) override;

    private:
        struct Ctl { std::unique_ptr<juce::Component> comp; sk::rite::Node* node = nullptr; Pick* pick = nullptr; };
        void build (int inv);
        void place();
        int bindRowAt (juce::Point<float> p) const;
        float bindTop() const { return 362.0f; }

        RitualPanel& panel;
        std::array<std::vector<Ctl>, kNumInv> mainCtl, moreCtl;
        std::array<bool, kNumInv> built {};
        sk::rite::RiteButton moreBtn { "MORE" }, awayBtn { "SEND AWAY" }, purifyBtn { "PURIFY" };
        int shownInv = -2, hoverRow = -1, nRows = 0, frameNo = 0;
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

        // what the children share
        ConfluxProcessor& proc;
        ConfluxEditor& editor;
        Layout lay;
        int selInv = -1, selPlace = -1, pending = -1;
        float rolling = 0.0f;
        juce::String hint;

        const View& view() const;
        bool live() const;
        float omen (int inv, int k) const;   // the live Omen of an Invocation that stands (0 when none)
        bool bypassed() const;
        juce::uint32 seed() const;

        // actions
        void select (int place);
        void arm (int place);
        void codexPick (int inv);
        void sendAway (int place);
        void swapPlaces (int a, int b);
        void toggleParam (int param);
        int nextTarget() const;             // where a Codex pick would go, or -1
        void openSigils();
        void onRoll();
        void setParams (const int* idx, const float* val, int n);   // one gesture group: one undo step

        Codex codex;
        Ring ring;
        Drawer drawer;
    };

    //==========================================================================
    class ConfluxEditor : public juce::Component, private juce::Timer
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
        juce::TooltipWindow tips;
        brand::Hook brandHook { *this };
        sk::rite::Chip chip;
        sk::rite::RiteButton rollBtn { "ROLL" };
        juce::TextEditor seedBox;
        std::unique_ptr<RitualPanel> ritual;
        std::array<std::unique_ptr<ConfluxPanel>, 4> others;
        std::array<ConfluxPanel*, 5> tabs {};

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
