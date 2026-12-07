#pragma once

#include "PrismProcessor.h"
#include "SkUI.h"
#include "SkSlate.h"
#include "SkHelp.h"
#include <array>
#include <functional>
#include <memory>
#include <vector>

// Prism 2.0: the window is a corner of a retro control room (cream plastic, dark CRT screens, grey knobs, lit keycaps), like Temper's. Its
// widgets are the same kind (a copy, in namespace pcon): the kit supplies only the scaled window and the help button.
namespace pcon
{
    inline juce::Colour col (juce::uint32 v) { return juce::Colour (v); }
    inline juce::Colour kBack = col (0xffe4dcc9), kCream = col (0xffeee7d6), kCreamHi = col (0xffeee7d6), kCreamLo = col (0xffb6ab8f),
                        kWell = col (0xffddd4bd), kInk = col (0xff2b261c), kInkDim = col (0xff6f6753), kRing = col (0xffb6ab8f), kTick = col (0xffb6ab8f),
                        kAccent = col (0xff34609f);                // the light skin: bone panels, ink, flat keys and engraved dials (2.10.0)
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
            sk::slate::fontHook = [] (float h) { return grimoire::display (h * 1.12f); };       // the dark skin reads in the kit's serif; the light one keeps the console's monospace
        }
        else
        {
            kBack = col (0xffe4dcc9); kCream = col (0xffeee7d6); kCreamHi = col (0xffeee7d6); kCreamLo = col (0xffb6ab8f);
            kWell = col (0xffddd4bd); kInk = col (0xff2b261c); kInkDim = col (0xff6f6753); kRing = col (0xffb6ab8f); kTick = col (0xffb6ab8f);
            sk::slate::fontHook = nullptr;
            kScreen = kScreenLight; kText = kTextLight; kTextDim = kTextDimLight;
        }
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
        if (darkSkin) return bold ? grimoire::display (h * 1.12f) : grimoire::body (h * 1.05f);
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
        bool sw = false;                 // drawn as a little slide switch that says ON or OFF (the number is its text)

        explicit Key (juce::String t = {}) : text (std::move (t)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); }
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
        Screen() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override;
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
    void setPage (int p);
    void reg (juce::Component& c) { pageOf.push_back ({ &c, building }); c.setVisible (building == page); }
    pcon::Key* cycleKey (int param, juce::Rectangle<int> b);
    pcon::Screen* extraScreen (juce::Rectangle<int> b, std::function<void (juce::Graphics&, juce::Rectangle<float>)> draw);
    struct PageComp { juce::Component* c; int page; };
    struct ExtraPanel { juce::Rectangle<float> r; bool well; };
    struct ExtraCap { juce::String t; juce::Rectangle<float> r; };
    std::vector<PageComp> pageOf; std::vector<ExtraPanel> extraPanels; std::vector<ExtraCap> extraCaps; std::vector<std::unique_ptr<pcon::Screen>> extraScreens;
    std::vector<std::pair<pcon::Key*, int>> cycles; std::vector<double> taps; int page = 0, building = 0; bool startPageDone = false;
    pcon::Key pageKey1, pageKey2;
    pcon::Key* key (const juce::String& text, juce::Rectangle<int> b, float font, std::function<bool()> on, std::function<void()> click, const juce::String& tip);
    pcon::Dial* dial (int param, const juce::String& label, juce::Rectangle<int> b);

    sk::ui::LookAndFeel lnf;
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
    pcon::Key prevKey, nextKey, bypassKey, licenceKey, skinKey;
    std::vector<std::unique_ptr<pcon::Key>> keys;
    std::vector<std::unique_ptr<pcon::Dial>> dials;
};
