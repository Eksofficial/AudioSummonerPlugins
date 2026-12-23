#pragma once
#include "SkRandom.h"
#include "SkGameBand.h"

#include "PrismProcessor.h"
#include "SkUI.h"
#include "SkSlate.h"
#include "SkHelp.h"
#include "SkGame.h"
#include "SkLitChannel.h"
#include <array>
#include <functional>
#include <memory>
#include <vector>

// Prism 2.0: the window is a corner of a retro control room (cream plastic, dark CRT screens, grey knobs, lit keycaps), like Temper's. Its
// widgets are the same kind (a copy, in namespace pcon): the kit supplies only the scaled window and the help button.
namespace pcon
{
    inline juce::Colour col (juce::uint32 v) { return juce::Colour (v); }
    inline juce::Colour kBack = col (0xff25221f), kCream = col (0xffd8d2c4), kCreamHi = col (0xfff0ebe0), kCreamLo = col (0xffa8a192),
                        kWell = col (0xff9b988e), kInk = col (0xff4b473d), kInkDim = col (0xff6f6a5d), kRing = col (0xff141618), kTick = col (0xff62748a);
    inline juce::Colour kScreen = col (0xff141a1f), kText = col (0xffe6eef5), kTextDim = col (0xff7f93a3);
    inline const juce::Colour kLit = col (0xffb9d8ff), kRed = col (0xffff7a6a);
    inline const juce::Colour kScreenLight = col (0xff141a1f), kTextLight = col (0xffe6eef5), kTextDimLight = col (0xff7f93a3);
    inline bool darkSkin = false;
    inline void applySkin (bool dark)
    {
        darkSkin = dark;
        if (dark)
        {
            kBack = col (0xff111214); kCream = col (0xff34363a); kCreamHi = col (0xff4a4d53); kCreamLo = col (0xff202226);
            kWell = col (0xff2a2c30); kInk = col (0xffc9ccd2); kInkDim = col (0xff8c9097); kRing = col (0xff08090a); kTick = col (0xff9aa6b8);
            // the family's slate (SkSlate.h): the panels, keys and dials are drawn by it
            kBack = sk::slate::bg; kInk = sk::slate::ink; kInkDim = sk::slate::dim; kTick = sk::slate::line;
            kScreen = sk::slate::screen; kText = sk::slate::ink; kTextDim = sk::slate::dim;
        }
        else
        {
            kBack = col (0xff25221f); kCream = col (0xffd8d2c4); kCreamHi = col (0xfff0ebe0); kCreamLo = col (0xffa8a192);
            kWell = col (0xff9b988e); kInk = col (0xff4b473d); kInkDim = col (0xff6f6a5d); kRing = col (0xff141618); kTick = col (0xff62748a);
            kScreen = kScreenLight; kText = kTextLight; kTextDim = kTextDimLight;
        }
        { auto& mc = sk::slate::menu(); mc.bg = kScreen; mc.text = kText; mc.dim = kTextDim; mc.edge = dark ? sk::slate::line : kInk.withAlpha (0.6f); mc.lit = &kLit; }
    }
    // the colour of each note (the lanes of a chord chart)
    inline const juce::Colour kNote[12] =
    {
        col (0xffe8e2ff), col (0xff9a8cff), col (0xff6f9bff), col (0xff4fd8ff), col (0xff6fe8c8), col (0xff9be88a),
        col (0xffe8e070), col (0xffffb44f), col (0xffff8f6a), col (0xffff6fb5), col (0xffd078ff), col (0xffb8c4ff)
    };
    inline const char* const kNoteName[12] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };

    // Prism 2.25: the 3D look, a test that is off by default. Each page sits on plates rendered in Blender (Assets/, art in
    // prism-blender/prism_scene.py --plate; EXTRAS and GAME since 2.27, as plate_*_p1 / plate_*_p2): the panels, bezels, knob caps, key caps and fader slots are pictures; the live parts (arcs,
    // pointers, lit keys, labels, values, the screens with their CRT effects, the faders) are drawn in code on top. Kept for the user,
    // like the skin (one file on this computer).
    inline bool threeD = true;           // the console look (every page that has plates; SK_3D=0 turns it off for tests)
    struct Plates { juce::Image base, lit, sheen; bool tried = false; };
    struct PlateStore { Plates light[3], dark[3]; };   // a set for each page (MAIN, EXTRAS, GAME), shared by the open Prism windows (a juce::SharedResourcePointer)
    const Plates& plates (int page);     // page: 0 MAIN, 1 EXTRAS, 2 GAME (empty images where a page has none)
    int pageOf (const juce::Component& c);              // the current skin's: base (no live parts), lit (every key lit, the fader thumbs), sheen (the glass)
    bool on3D (const juce::Component& c); // c's window shows the 3D look now
    // draw a plate clipped to clip (local), for a component whose top left sits at at in the window
    void drawPlate (juce::Graphics& g, const juce::Image& img, juce::Point<float> at, juce::Rectangle<float> clip);
    juce::Point<float> windowPos (const juce::Component& c);

    inline juce::Font mono (float h, bool bold = true)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, bold ? juce::Font::bold : juce::Font::plain));
    }

    // A lit keycap: off it is cream, on it glows.
    class Key : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        juce::String text;
        std::function<bool()> isOn;
        std::function<void()> onClick;
        juce::Colour lit = kLit;
        float font = 11.0f;
        bool screenStyle = false;        // drawn as part of a CRT (the title screen's page key)
        bool sw = false;                 // drawn as a little slide switch that says ON or OFF (the number is its text)
        bool plated = false;             // its cap is on the 3D plate

        explicit Key (juce::String t = {}) : text (std::move (t)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics& g) override;
        // a right-click locks the key from RND (choice keys) or runs onRightClick
        std::function<bool()> lockedFn; std::function<void()> onLock, onRightClick;
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu() && (onLock || onRightClick)) { if (onLock) onLock(); else onRightClick(); repaint(); return; }
            down = true; repaint();
        }
        void paintOverChildren (juce::Graphics& g) override { if (lockedFn && lockedFn()) sk::rnd::drawLock (g, getLocalBounds().toFloat(), kLit); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            const bool hit = down && contains (e.getPosition());
            down = false; repaint();
            if (hit && onClick) onClick();
        }
        void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
        void refresh() { const bool o = isOn && isOn(); if (o != last) { last = o; repaint(); } }
    private:
        bool down = false, over = false, last = false;
    };

    // A grey knob on a printed scale, with its name and a small value window. Drag up and down; double-click resets; the wheel steps.
    class Dial : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        // opt-in: while altOn() is true the dial stands for another parameter (altIndex) under altLabel (Time becomes the note length when Tempo Sync is on)
        int altIndex = -1; juce::String altLabel; std::function<bool()> altOn;
        bool plated = false;             // its cap is on the 3D plate
        Dial (sk::SkProcessorBase& p, int idx, juce::String label);
        ~Dial() override { stopTimer(); }
        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override;
        int currentIndex() const { return index; }
        void paintOverChildren (juce::Graphics& g) override { if (sk::rnd::isLocked (proc, index)) sk::rnd::drawLock (g, getLocalBounds().toFloat(), kLit); }
        void follow()
        {
            const bool a = altIndex >= 0 && altOn && altOn();
            const int want = a ? altIndex : baseIndex;
            if (want == index) return;
            if (dragging && prm != nullptr) prm->endChangeGesture();
            dragging = false; index = want; label = a ? altLabel : baseLabel;
            prm = proc.state->getParameter (proc.info (index).id); setTooltip (proc.paramHelp (index));
            lastValue = -1.0e9f; repaint();
        }
        void refresh() { if (proc.linkOn()) { const float lo = proc.linkOffset (index); if (std::abs (lo - linkOff) > 0.002f || (lo == 0.0f) != (linkOff == 0.0f)) { linkOff = lo; repaint(); } } follow(); const float v = proc.getParam (index); if (v != lastValue) { lastValue = v; repaint(); atMax = darkSkin && norm() >= 0.985f; if (atMax && ! isTimerRunning()) startTimer (40); } }
    private:
        void timerCallback() override;
        struct Rune { float t, life, dx; int glyph; };
        std::vector<Rune> runes;
        bool atMax = false;
        float spawnIn = 0.0f;
        float norm() const;
        void setNorm (float n);
        sk::SkProcessorBase& proc;
        int index, baseIndex;
        juce::String label, baseLabel;
        juce::RangedAudioParameter* prm = nullptr;
        float lastValue = -1.0e9f, startNorm = 0.0f, linkOff = 0.0f;
        bool dragging = false;
    };

    // A dark screen that draws itself with a function.
    class Screen : public juce::Component
    {
    public:
        std::function<void (juce::Graphics&, juce::Rectangle<float>)> draw;
        bool plated = false;             // its bezel is on the 3D plate
        // opt-in: a screen that can be dragged on (the room and the place tables); the point is in the screen's own coordinates
        std::function<void (juce::Point<float>)> onDown, onDrag;
        std::function<void (juce::Point<float>, float)> onWheel;
        std::function<void()> onUp;
        Screen() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override { if (onDown) onDown (e.position); }
        void mouseDrag (const juce::MouseEvent& e) override { if (onDrag) onDrag (e.position); }
        void mouseUp (const juce::MouseEvent&) override { if (onUp) onUp(); }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { if (onWheel && w.deltaY != 0.0f) onWheel (e.position, w.deltaY); }
    };

    // 2.23.2: runes rise off a glass cell's gauge or a foot strip's thumb at its maximum (dark skin); stateless, driven by the clock
    inline void maxRunes (juce::Graphics& g, juce::Point<float> from, int seed, float rise)
    {
        const double t = juce::Time::getMillisecondCounterHiRes() * 0.001;
        for (int k = 0; k < 3; ++k)
        {
            const double ph = t / 1.8 + (double) k / 3.0 + (double) (seed & 7) * 0.11;
            const float u = (float) (ph - std::floor (ph));
            const int cyc = (int) std::floor (ph), glyph = (cyc * 5 + k * 7 + seed) & 0x7fffffff;
            const float dx = (float) ((glyph % 5) - 2) * 0.5f;
            sk::slate::rune (g, { from.x + dx * u * 9.0f, from.y - u * rise }, glyph % 12, 0.55f, sk::slate::emberHi.withAlpha (0.7f * std::sin (juce::MathConstants<float>::pi * u)));
        }
    }

    // An invisible place to click, drag or turn on the glass (a cell, the pad): the glass under it draws what it stands for
    class Hit : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<void (const juce::MouseEvent&)> onDown, onDrag, onUp, onDouble;
        std::function<void (const juce::MouseEvent&, float)> onWheel;
        std::function<int()> param;                  // a cell that stands for a parameter: RND sees it, a right-click locks it
        sk::SkProcessorBase* proc = nullptr;
        bool hover = true, rnd = true;
        float startNorm = 0.0f; juce::RangedAudioParameter* gest = nullptr;
        Hit() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        int paramIndex() const { return param ? param() : -1; }
        void paint (juce::Graphics& g) override
        {
            if (hover && over) { g.setColour ((darkSkin ? sk::slate::emberHi : kLit).withAlpha (0.08f)); g.fillRect (getLocalBounds().reduced (1)); }
            if (proc != nullptr && paramIndex() >= 0 && sk::rnd::isLocked (*proc, paramIndex())) sk::rnd::drawLock (g, getLocalBounds().toFloat().reduced (2.0f), kLit);
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu()) { if (proc != nullptr && paramIndex() >= 0) { sk::rnd::toggleLock (*proc, paramIndex()); repaint(); } return; }
            if (onDown) onDown (e);
        }
        void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu() && onDrag) onDrag (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu() && onUp) onUp (e); }
        void mouseDoubleClick (const juce::MouseEvent& e) override { if (onDouble) onDouble (e); }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { if (onWheel && w.deltaY != 0.0f) onWheel (e, w.deltaY); }
        void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
    private:
        bool over = false;
    };

    // A long fader on the strip at the foot of the window (Mix, Output): drag or click along it; double-click resets; the wheel steps
    class Strip : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Strip (sk::SkProcessorBase& p, int idx, juce::String lbl);
        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override;
        void refresh() { const float v = proc.getParam (index); if (v != last || (darkSkin && prm != nullptr && prm->convertTo0to1 (v) >= 0.985f)) { last = v; repaint(); } }
        int currentIndex() const { return index; }
        bool plated = false;             // its slot is on the 3D plate
    private:
        juce::Rectangle<float> track() const { return { 44.0f, getHeight() * 0.5f - 2.0f, (float) getWidth() - 44.0f - 80.0f, 4.0f }; }
        void setFromX (float x);
        sk::SkProcessorBase& proc; int index; juce::String label;
        juce::RangedAudioParameter* prm = nullptr; float last = -1.0e9f; bool dragging = false;
    };
}

//==============================================================================
class PrismConsole : public juce::Component, private juce::Timer
{
public:
    explicit PrismConsole (PrismProcessor& p);
    ~PrismConsole() override { stopTimer(); setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override;
    void paintOverChildren (juce::Graphics& g) override;
    bool show3D() const { return pcon::threeD && pcon::plates (page).base.isValid(); }
    int currentPage() const { return page; }
    void mouseDown (const juce::MouseEvent& e) override { if (e.eventComponent == &presetScreen) presetMenu(); }

    static constexpr int kW = 900, kH = 624;

private:
    void timerCallback() override;
    void flip (const char* id);
    void presetMenu();
    void drawHex (juce::Graphics& g, juce::Rectangle<float> r);
    void drawChain (juce::Graphics& g, juce::Rectangle<float> r);
    // page 2 (the EXTRAS key): the room, the line matrix, the groove, ducking and tail
    void drawRoom (juce::Graphics& g, juce::Rectangle<float> r);
    void drawEchoes (juce::Graphics& g, juce::Rectangle<float> r);
    // page 3 (GAME): the place tables, the echo map, the magic trail
    void drawTables (juce::Graphics& g, juce::Rectangle<float> r);
    void drawEchoMap (juce::Graphics& g, juce::Rectangle<float> r);
    sk::game::MeterState meters;
    void setPage (int p);
    void set3D (bool on);
    void markPlated();                                // the keys, dials, screens and faders that are on the plate (MAIN)
    void dumpLayout (const juce::File& f);           // for the screenshot tool (SK_LAYOUT): the page on show, for the 3D model
    // Prism 2.23: the path pad. A glass screen on every page with three cells down each side (a value to drag, a choice, a switch) and a pad in
    // the middle (MAIN: the lines as points, time across, pitch up; EXTRAS: the room; GAME: the place tables), a row of cards under it, the Mix
    // and Output strip at the foot. The cells are drawn by the glass (so the CRT, its glitches and the cracks run over them) with a Hit on top.
    struct CellDef { juce::Rectangle<int> r; int pg = 0; std::function<juce::String()> top, big, bot; std::function<float()> gauge; std::function<bool()> on; };
    std::vector<CellDef> cellDefs;
    std::vector<std::unique_ptr<pcon::Hit>> hits;
    pcon::Hit* addHit (juce::Rectangle<int> r);
    pcon::Hit* addCell (CellDef d, bool interactive = true);
    void makeValue (pcon::Hit* h, std::function<int()> param);
    pcon::Hit* valueCell (juce::Rectangle<int> r, const juce::String& top, std::function<int()> param, bool rnd = true);
    pcon::Hit* choiceCell (juce::Rectangle<int> r, const juce::String& top, int param);
    pcon::Hit* actionCell (juce::Rectangle<int> r, const juce::String& top, std::function<juce::String()> big, std::function<juce::String()> bot, std::function<bool()> on, std::function<void()> click, const juce::String& tip);
    juce::RangedAudioParameter* paramOf (int i) const { return i >= 0 ? typed.state->getParameter (typed.info (i).id) : nullptr; }
    float normOf (int i) const { auto* p = paramOf (i); return p != nullptr ? p->convertTo0to1 (typed.getParam (i)) : 0.0f; }
    void drawGlass (juce::Graphics& g, juce::Rectangle<float> in, juce::Rectangle<int> glass, int pg);
    void drawCell (juce::Graphics& g, juce::Rectangle<float> r, const CellDef& c, bool lastRow);
    // the pad (MAIN): a point for each line, time across (log, 10 ms to 2 s), pitch up and down (-24 to +24); drag a point, the wheel is its Feedback
    void drawPad (juce::Graphics& g, juce::Rectangle<float> r);
    float lineMsShown (int i) const;
    float padX (float ms, juce::Rectangle<float> r) const; float padMs (float x, juce::Rectangle<float> r) const;
    float padY (float st, juce::Rectangle<float> r) const; float padSt (float y, juce::Rectangle<float> r) const;
    int padNearest (juce::Point<float> p, juce::Rectangle<float> r, float within) const;
    void padDrag (juce::Point<float> p, juce::Rectangle<float> r, bool fine);
    int padLine = -1;
    std::unique_ptr<pcon::Strip> mixStrip, outStrip;
    // the room and the place tables: drag a dot (a square is table B) to set its angle and distance; the wheel is its level
    void roomDown (juce::Point<float> p, juce::Rectangle<float> r, bool tables);
    void roomDrag (juce::Point<float> p, juce::Rectangle<float> r);
    void roomWheel (juce::Point<float> p, float dy, juce::Rectangle<float> r, bool tables);
    float placedAng (int i) const; float placedDist (int i) const;
    float tableAng (bool tableB, int i) const;          // a line's angle in table A or B (the layout that follows the Lines count while the four angles are still at their defaults)
    void materialiseAngles (bool tableB);              // write that layout into the four angle controls (before one is dragged)
    int dragLine = -1; bool dragB = false, dragTables = false;
    void reg (juce::Component& c) { pageOf.push_back ({ &c, building }); c.setVisible (building == page); }
    pcon::Key* cycleKey (int param, juce::Rectangle<int> b);
    pcon::Screen* extraScreen (juce::Rectangle<int> b, std::function<void (juce::Graphics&, juce::Rectangle<float>)> draw);
    struct PageComp { juce::Component* c; int page; };
    struct ExtraPanel { juce::Rectangle<float> r; bool well; int pg = 1; };
    struct ExtraCap { juce::String t; juce::Rectangle<float> r; int pg = 1; };
    std::vector<PageComp> pageOf; std::vector<ExtraPanel> extraPanels; std::vector<ExtraCap> extraCaps; std::vector<std::unique_ptr<pcon::Screen>> extraScreens;
    pcon::Key randKey; sk::rnd::Session randSession;
    void gameBand (int param, const juce::String& name);  // the GAME page's top row (SkGameBand.h)
    sk::band::Look bandLook() const;
    std::unique_ptr<sk::band::Watch> bandWatch; std::unique_ptr<sk::band::Slider> bandSlider; std::unique_ptr<sk::band::TimeSlider> bandTime; juce::String bandName;
    std::vector<int> pageControls();                  // RND: the dials and choice keys on show
    void randomisePage(); void randMenu();
    std::vector<std::pair<pcon::Key*, int>> cycles; std::vector<double> taps; int page = 0, building = 0; bool startPageDone = false, platePrint = false;
    pcon::Key pageKey1, pageKey2, thirdKey;
    pcon::Key* key (const juce::String& text, juce::Rectangle<int> b, float font, std::function<bool()> on, std::function<void()> click, const juce::String& tip);
    pcon::Dial* dial (int param, const juce::String& label, juce::Rectangle<int> b);

    sk::slate::MenuStyled<sk::ui::LookAndFeel> lnf;
    PrismProcessor& typed;
    sk::help::TooltipWindow tooltips { this, 650 };
    sk::help::Button helpButton;

    prm::Dsp::View view {};
    juce::Image panelCache; double panelCacheAt = 0.0; int hauntTick = 0;
    juce::SharedResourcePointer<pcon::PlateStore> plateStore; juce::Image plateCache, sheenCache; bool plateCacheDark = false, sheenCacheDark = false; int plateCachePage = -1, sheenCachePage = -1;
    bool haveView = false;
    int lastHits = -1, blink = 0;
    float t = 0.0f, inSm = 0.0f;
    std::vector<float> pulses;   // ages in seconds of the sounds that went into the lanes

    pcon::Screen brand, presetScreen, hexScreen, chainScreen;
    float hexHover = 0.0f; double hexEyeT = 0.0;            // 2.27.1: the hexagon's eye closes back into the number under the mouse
    int sel = 0;                                                             // the line whose dials are shown
    void selectLine (int L);
    std::vector<pcon::Dial*> lineDials[4];                                   // a row of controls for each line: they dim when the line is off
    pcon::Key prevKey, nextKey, bypassKey, licenceKey, skinKey, binKey;
    std::vector<std::unique_ptr<pcon::Key>> keys;
    std::vector<std::unique_ptr<pcon::Dial>> dials;
};
