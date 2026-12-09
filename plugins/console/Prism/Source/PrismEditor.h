#pragma once
#include "SkRandom.h"
#include "SkGameBand.h"

#include "PrismProcessor.h"
#include "SkUI.h"
#include "SkSlate.h"
#include "SkHelp.h"
#include "SkGame.h"
#include "SkPop.h"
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
        // opt-in: a screen that can be dragged on (the room and the place tables); the point is in the screen's own coordinates
        std::function<void (juce::Point<float>)> onDown, onDrag;
        std::function<void (juce::Point<float>, float)> onWheel;
        std::function<void()> onUp;
        Screen() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override { if (onDown) onDown (e.position); }
        void mouseDrag (const juce::MouseEvent& e) override { if (onDrag) onDrag (e.position); }
        void mouseUp (const juce::MouseEvent&) override { if (onUp) onUp(); }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { if (onWheel) onWheel (e.position, w.deltaY); }
    };
}

//==============================================================================
class PrismConsole : public juce::Component, private juce::Timer
{
public:
    explicit PrismConsole (PrismProcessor& p);
    ~PrismConsole() override { stopTimer(); setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override { if (e.eventComponent == &presetScreen) presetMenu(); }

    static constexpr int kW = 900, kH = 624;

private:
    void timerCallback() override;
    void flip (const char* id);
    void presetMenu();
    void drawLanes (juce::Graphics& g, juce::Rectangle<float> r);
    void drawStatus (juce::Graphics& g, juce::Rectangle<float> r);
    void drawHex (juce::Graphics& g, juce::Rectangle<float> r);
    void drawLineTimes (juce::Graphics& g, juce::Rectangle<float> r);
    void drawChain (juce::Graphics& g, juce::Rectangle<float> r);
    // page 2 (the EXTRAS key): the room, the line matrix, the groove, ducking and tail
    void drawRoom (juce::Graphics& g, juce::Rectangle<float> r);
    void drawEchoes (juce::Graphics& g, juce::Rectangle<float> r);
    // page 3 (GAME): the place tables, the echo map, the magic trail
    void drawTables (juce::Graphics& g, juce::Rectangle<float> r);
    void drawEchoMap (juce::Graphics& g, juce::Rectangle<float> r);
    sk::game::MeterState meters;
    void setPage (int p);
    // Duck and Freeze keep one control each on MAIN; the rest of their settings open in a small panel beside them
    sk::pop::Layer pop;
    void makePop();
    void openPop (int which);
    void closePop();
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
    std::vector<std::pair<pcon::Key*, int>> cycles; std::vector<double> taps; int page = 0, building = 0; bool startPageDone = false;
    pcon::Key pageKey1, pageKey2, thirdKey;
    pcon::Key* key (const juce::String& text, juce::Rectangle<int> b, float font, std::function<bool()> on, std::function<void()> click, const juce::String& tip);
    pcon::Dial* dial (int param, const juce::String& label, juce::Rectangle<int> b);

    sk::slate::MenuStyled<sk::ui::LookAndFeel> lnf;
    PrismProcessor& typed;
    sk::help::TooltipWindow tooltips { this, 650 };
    sk::help::Button helpButton;

    prm::Dsp::View view {};
    juce::Image panelCache; double panelCacheAt = 0.0; int hauntTick = 0;
    bool haveView = false;
    int lastHits = -1, blink = 0;
    float t = 0.0f, inSm = 0.0f;
    std::vector<float> pulses;   // ages in seconds of the sounds that went into the lanes

    pcon::Screen brand, presetScreen, mainScreen, statusScreen, hexScreen, timesScreen, chainScreen;
    class LinePick; std::unique_ptr<juce::Component> pickLane, pickRow; int sel = 0;                // the line whose dials are shown
    void selectLine (int L);
    friend class LinePick;
    std::vector<pcon::Dial*> lineDials[4];                                   // a row of controls for each line: they dim when the line is off
    pcon::Key prevKey, nextKey, bypassKey, licenceKey, skinKey, binKey;
    std::vector<std::unique_ptr<pcon::Key>> keys;
    std::vector<std::unique_ptr<pcon::Dial>> dials;
};
