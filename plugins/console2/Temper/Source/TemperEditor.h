#pragma once
#include "SkRandom.h"
#include "SkGameBand.h"

#include "TemperProcessor.h"
#include "SkUI.h"
#include "SkSlate.h"
#include "SkRite.h"
#include "SkRiteSound.h"
#include "SkHelp.h"
#include "SkGame.h"
#include "SkLitChannel.h"
#include <array>
#include <functional>
#include <memory>
#include <vector>

// Temper 2.22: the path pad (Prism's design language): one wide glass under the header with three cells down each side and the
// spectrum between them, cards below, Mix and Output on a strip at the foot of every page.
// Temper 2.3: the window is a corner of a retro control room (cream plastic, dark CRT screens, grey knobs, lit keycaps), after a picture
// of a sci-fi console. Everything here is Temper's own (no Hand frame, no Book marks): the kit supplies only the scaled window, the
// licence dialog, the help button, the drag chip and the sound box.
namespace tcon
{
    inline juce::Colour col (juce::uint32 v) { return juce::Colour (v); }
    // the skin: light (cream plastic) or dark (charcoal); the screens, keys' glow and stream colours are the same in both
    inline juce::Colour kBack = col (0xff25221f), kCream = col (0xffd8d2c4), kCreamHi = col (0xfff0ebe0), kCreamLo = col (0xffa8a192),
                        kWell = col (0xff9b988e), kInk = col (0xff4b473d), kInkDim = col (0xff6f6a5d), kRing = col (0xff141618), kTick = col (0xff62748a);
    inline juce::Colour kScreen = col (0xff1a1f1d), kText = col (0xffe8f0e4), kTextDim = col (0xff86948b);
    inline const juce::Colour kLit = col (0xffffe6a8), kRed = col (0xffff7a6a);
    inline const juce::Colour kScreenLight = col (0xff1a1f1d), kTextLight = col (0xffe8f0e4), kTextDimLight = col (0xff86948b);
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
    inline const juce::Colour kStream[4] = { col (0xffffc46b), col (0xff9fe0b4), col (0xffa9d4ff), col (0xffff8f84) };

    inline juce::Font mono (float h, bool bold = true)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, bold ? juce::Font::bold : juce::Font::plain));
    }

    //==========================================================================
    // 2.24: the 3D look (a test, off by default), Prism's (2.27): plates rendered in Blender (tools/console3d) under the live parts. The plates hold
    // the panels, bezels, knob caps, key caps and fader slots; the arcs, pointers, lit keys, labels, values, the screens with their CRT effects
    // and the faders are drawn in code on top. MAIN has a plate for each mode (its cards change with it). Kept for the user, like the skin.
    inline bool threeD = true;           // the console look (SK_3D=0 turns it off for tests)
    struct Plates { juce::Image base, lit, sheen; bool tried = false; };
    struct PlateStore { Plates light[8], dark[8]; };   // a set for each plate slot (TemperConsole::plateSlot), shared by the open windows
    const Plates& plates (int slot);     // the current skin's: base (no live parts), lit (every key lit, the fader thumbs), sheen (the glass)
    int slotOf (const juce::Component& c);
    bool on3D (const juce::Component& c); // c's window shows the 3D look now
    // draw a plate clipped to clip (local), for a component whose top left sits at at in the window
    void drawPlate (juce::Graphics& g, const juce::Image& img, juce::Point<float> at, juce::Rectangle<float> clip);
    juce::Point<float> windowPos (const juce::Component& c);

    //==========================================================================
    // A lit keycap: off it is cream, on it glows. Clicking runs onClick; isOn says whether it is lit.
    class Key : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        juce::String text;
        std::function<bool()> isOn;
        std::function<void()> onClick;
        juce::Colour lit = kLit;
        float font = 11.0f;
        bool screenStyle = false;        // drawn as part of a CRT (the title screen's page key)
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

    //==========================================================================
    // A grey knob on a printed scale, with its name and a small value window. Drag up and down; double-click resets; the wheel steps.
    class Dial : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        Dial (sk::SkProcessorBase& p, int idx, juce::String label);
        ~Dial() override { stopTimer(); }
        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override;
        int currentIndex() const { return index; }
        bool plated = false;             // its collar and cap are on the 3D plate
        void paintOverChildren (juce::Graphics& g) override { if (sk::rnd::isLocked (proc, index)) sk::rnd::drawLock (g, getLocalBounds().toFloat(), kLit); }
        void refresh() { if (proc.linkOn()) { const float lo = proc.linkOffset (index); if (std::abs (lo - linkOff) > 0.002f || (lo == 0.0f) != (linkOff == 0.0f)) { linkOff = lo; repaint(); } } const float v = proc.getParam (index); if (v != lastValue) { lastValue = v; repaint(); atMax = darkSkin && norm() >= 0.985f; if (atMax && ! isTimerRunning()) startTimer (40); } }
    private:
        void timerCallback() override;
        struct Rune { float t, life, dx; int glyph; };
        std::vector<Rune> runes;
        bool atMax = false;
        float spawnIn = 0.0f;
        float norm() const;
        void setNorm (float n);
        sk::SkProcessorBase& proc;
        int index;
        juce::String label;
        juce::RangedAudioParameter* prm = nullptr;
        float lastValue = -1.0e9f, startNorm = 0.0f, linkOff = 0.0f;
        bool dragging = false;
    };

    //==========================================================================
    // A choice (one key for each name, the chosen one lit) or an on / off setting (one key).
    class Segment : public juce::Component
    {
    public:
        Segment (sk::SkProcessorBase& p, int idx, const std::vector<juce::String>& names, bool vertical, juce::Colour lit = kLit);
        void resized() override;
        void refresh() { for (auto& k : keys) k->refresh(); }
        int param() const { return index; }
    private:
        sk::SkProcessorBase& proc;
        int index;
        bool vertical;
        std::vector<std::unique_ptr<Key>> keys;
    };

    // 2.22: runes rise off a glass cell's gauge or a foot strip's thumb at its maximum (dark skin); stateless, driven by the clock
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

    // 2.22: an invisible place to click, drag or turn on the glass (a cell, the room): the glass under it draws what it stands for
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

    // 2.22: a long fader on the strip at the foot of every page (Mix, Output): drag or click along it; double-click resets; the wheel steps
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
        void refresh() { const float v = proc.getParam (index); if (v != last || atMax()) { last = v; repaint(); } }
        int currentIndex() const { return index; }
        bool plated = false;             // its slot is on the 3D plate
        juce::Rectangle<float> trackRect() const { return track(); }                            // for the 3D plates' layout
        juce::Rectangle<float> pillRect() const { return { (float) getWidth() - 70.0f, getHeight() * 0.5f - 9.0f, 68.0f, 18.0f }; }
    private:
        float norm() const { return prm != nullptr ? prm->convertTo0to1 (proc.getParam (index)) : 0.0f; }
        bool atMax() const { return darkSkin && norm() >= 0.985f; }
        juce::Rectangle<float> track() const { return { 52.0f, getHeight() * 0.5f - 2.0f, (float) getWidth() - 52.0f - 80.0f, 4.0f }; }
        void setFromX (float x);
        sk::SkProcessorBase& proc; int index; juce::String label;
        juce::RangedAudioParameter* prm = nullptr; float last = -1.0e9f; bool dragging = false;
    };

    // A dark screen that draws itself with a function (and repaints on every tick when dynamic).
    class Screen : public juce::Component
    {
    public:
        std::function<void (juce::Graphics&, juce::Rectangle<float>)> draw;
        bool dynamic = true;
        bool plated = false;             // its bezel is on the 3D plate
        // opt-in: a screen that can be dragged on (the room); the point is in the screen's own coordinates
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
}

//==============================================================================
class TemperConsole : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit TemperConsole (TemperProcessor& p);
    ~TemperConsole() override { stopTimer(); setLookAndFeel (nullptr); }
    float minScale() const { return 0.7f; }

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override { if (e.eventComponent == &presetScreen) presetMenu(); }
    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }

    static constexpr int kW = 900, kH = 624;
    void paintOverChildren (juce::Graphics& g) override;          // the 3D look: the glass's sheen over the screens
    // the 3D look's plate for what is on show: 0 MAIN in the first mode, 1 EXTRAS, 2 GAME, 3 to 5 MAIN in the other modes
    int plateSlot() const { return page > 0 ? page : (mode() == 0 ? 0 : 2 + mode()); }
    bool show3D() const { return tcon::threeD && tcon::plates (plateSlot()).base.isValid(); }

private:
    void timerCallback() override;
    void setMode (int mode);
    int mode() const { return juce::jlimit (0, tpr::kNumModes - 1, juce::roundToInt (typed.getParam (tpr::pMode))); }
    void flip (const char* id);
    void presetMenu();
    void set3D (bool on);
    void markPlated();
    void dumpLayout (const juce::File& f);                       // for the screenshot tool (SK_LAYOUT): the plated parts on show, for tools/console3d
    juce::SharedResourcePointer<tcon::PlateStore> plateKeep;   // keeps the plugin's plates loaded while a window is open (tcon::plates reads the same store)
    juce::Image plateCache, sheenCache; int plateCacheSlot = -1, sheenCacheSlot = -1; bool plateCacheDark = false, sheenCacheDark = false;
    void drawSpectrum (juce::Graphics& g, juce::Rectangle<float> r);
    void drawStatus (juce::Graphics& g, juce::Rectangle<float> r);
    void drawHex (juce::Graphics& g, juce::Rectangle<float> r);
    void drawExportScreen (juce::Graphics& g, juce::Rectangle<float> r);
    void drawMeter (juce::Graphics& g, juce::Rectangle<float> r, int s);
    // page 2 (the EXTRAS key)
    void setPage (int p);
    void drawRoom (juce::Graphics& g, juce::Rectangle<float> r);
    void roomDown (juce::Point<float> p, juce::Rectangle<float> r);                // drag a stream's dot in the room: angle and distance; the wheel is its gain
    void roomPick (juce::Point<float> p, juce::Rectangle<float> r);
    void roomDrag (juce::Point<float> p, juce::Rectangle<float> r);
    void roomWheel (juce::Point<float> p, float dy, juce::Rectangle<float> r);
    int dragStream = -1;
    void drawMaterial (juce::Graphics& g, juce::Rectangle<float> r);
    void drawLayers (juce::Graphics& g, juce::Rectangle<float> r);
    void drawStack (juce::Graphics& g, juce::Rectangle<float> r);
    void reg (juce::Component& c) { pageOf.push_back ({ &c, building }); c.setVisible (page == building); }
    int building = 1;                                             // the page the next reg() belongs to (1 = extras, 2 = game)
    sk::game::MeterState meters;
    tcon::Key* xKey (const juce::String& text, juce::Rectangle<int> b, float font, std::function<bool()> on, std::function<void()> click, const juce::String& tip);
    tcon::Key* cycleKey (int param, juce::Rectangle<int> b);
    tcon::Dial* xDial (int param, const juce::String& label, juce::Rectangle<int> b);
    tcon::Screen* xScreen (juce::Rectangle<int> b, std::function<void (juce::Graphics&, juce::Rectangle<float>)> draw);
    struct PageComp { juce::Component* c; int page; };
    struct ExtraPanel { juce::Rectangle<float> r; int pg = 1; };
    struct ExtraCap { juce::String t; juce::Rectangle<float> r; int pg = 1; };
    std::vector<PageComp> pageOf; std::vector<ExtraPanel> extraPanels; std::vector<ExtraCap> extraCaps;
    std::vector<std::unique_ptr<tcon::Key>> xKeys; std::vector<std::unique_ptr<tcon::Dial>> xDials; std::vector<std::unique_ptr<tcon::Screen>> xScreens;
    tcon::Key randKey; sk::rnd::Session randSession;
    void gameBand (int param, const juce::String& name);  // the GAME page's top row (SkGameBand.h)
    sk::band::Look bandLook() const;
    std::unique_ptr<sk::band::Watch> bandWatch; std::unique_ptr<sk::band::Slider> bandSlider; std::unique_ptr<sk::band::TimeSlider> bandTime; juce::String bandName;
    std::vector<int> pageControls();                  // RND: the dials and choice keys on show
    void randomisePage(); void randMenu();
    std::vector<std::pair<tcon::Key*, int>> cycles; int page = 0; bool startPageDone = false;
    tcon::Key pageKey1, pageKey2, thirdKey;

    template <class C> C* add (std::unique_ptr<C>& slot, std::unique_ptr<C> c, juce::Rectangle<int> b)
    {
        slot = std::move (c); slot->setBounds (b); addAndMakeVisible (*slot); return slot.get();
    }

    static constexpr int kQualityMs[3] = { 21, 43, 85 };
    sk::slate::MenuStyled<sk::ui::LookAndFeel> lnf;
    int shownMode = -1;
    TemperProcessor& typed;
    sk::rite::SoundBox<TemperProcessor> sound;
    sk::rite::TakeSet<TemperProcessor> set;
    sk::help::TooltipWindow tooltips { this, 650 };
    sk::help::Button helpButton;

    tpr::Dsp::View view {};
    juce::Image panelCache; double panelCacheAt = 0.0; int hauntTick = 0;
    bool haveView = false, dropping = false;
    int lastCaptures = -1, msgTicks = 0, blink = 0;
    juce::String msg;

    // header
    tcon::Screen brand, presetScreen;
    tcon::Key prevKey, nextKey, bypassKey, licenceKey, skinKey, binKey;
    // the streams graph: a short history of every stream's energy and the peak caps of the spectrum
    static constexpr int kHist = 96;
    std::array<std::array<float, kHist>, tpr::kStreams> hist {}; int histPos = 0;
    std::array<float, tpr::Dsp::kDisp> peakHold {};
    // the main screen, the modes, the readouts
    tcon::Screen mainScreen, statusScreen, hexScreen, exportScreen;
    std::array<std::unique_ptr<tcon::Key>, tpr::kNumModes> modeKeys;
    // the export unit
    tcon::Key armKey;
    sk::rite::DragSet chip;
    std::unique_ptr<tcon::Segment> exportSeg, qualitySeg;
    std::unique_ptr<tcon::Dial> mixDial, outDial;
    // the split: one set of cells for every mode
    struct Cell { int mode = 0, slot = 0; std::unique_ptr<juce::Component> comp; std::function<void()> refresh; };
    std::vector<Cell> cells;
    // the streams
    struct Strip { tcon::Screen name, meter; std::unique_ptr<tcon::Dial> gain, pan; tcon::Key mute, solo; };
    std::array<Strip, tpr::kStreams> strips;
    tcon::Screen modeNote;
    // 2.22: the path pad. The glass (x 30 to 870) has three cells down each side, 102 wide, and the pad between them
    static constexpr int GX = 30, GW = 840, CW = 102;
    struct CellDef { juce::Rectangle<int> r; int pg = 0; std::function<juce::String()> top, big, bot; std::function<float()> gauge; std::function<bool()> on; };
    std::vector<CellDef> cellDefs;
    std::vector<std::unique_ptr<tcon::Hit>> hits;
    tcon::Hit* addHit (juce::Rectangle<int> r);
    tcon::Hit* addCell (CellDef d, bool interactive = true);
    void makeValue (tcon::Hit* h, std::function<int()> param);
    tcon::Hit* valueCell (juce::Rectangle<int> r, const juce::String& top, int param);
    tcon::Hit* choiceCell (juce::Rectangle<int> r, const juce::String& top, int param, bool rnd = true);
    tcon::Hit* actionCell (juce::Rectangle<int> r, const juce::String& top, std::function<juce::String()> big, std::function<juce::String()> bot, std::function<bool()> on, std::function<void()> click, const juce::String& tip);
    void infoCell (juce::Rectangle<int> r, const juce::String& top, std::function<juce::String()> big, std::function<juce::String()> bot);
    juce::RangedAudioParameter* paramOf (int i) const { return i >= 0 ? typed.state->getParameter (typed.info (i).id) : nullptr; }
    float normOf (int i) const { auto* p = paramOf (i); return p != nullptr ? p->convertTo0to1 (typed.getParam (i)) : 0.0f; }
    tcon::Screen* glassAt (int gy, int gh, std::function<void (juce::Graphics&, juce::Rectangle<float>)> pad);
    static juce::Rectangle<int> cellRect (bool right, int gy, int gh, int row) { const int h0 = gh / 3; return { right ? GX + GW - CW : GX + 1, gy + 1 + row * h0, CW - 1, row == 2 ? gh - 2 - 2 * h0 : h0 }; }
    void drawGlass (juce::Graphics& g, juce::Rectangle<float> in, juce::Rectangle<int> glass, int pg);
    void drawCell (juce::Graphics& g, juce::Rectangle<float> r, const CellDef& c, bool lastRow);
    std::unique_ptr<tcon::Strip> mixStrip, outStrip;
};
