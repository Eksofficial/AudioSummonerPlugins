#pragma once

// Gurdy's window: the browser prototype's instrument (reference/, the page's "dev" plate) laid out for a plugin,
// 1280 x 960 at design size, scaled by sk::ui::ScaledEditor, in the house's Grimoire look (docs/design-system): soot
// ground, bone-white text, ember for what is on or live, old gold for the pads and kit, blood for the punch-ins and
// melody; IM Fell English SC for labels and buttons, Spectral for values; the house credit line.
// 0.2.0: four patterns and a chain, undo and redo, accents, a richer melody row, the playing controls (bend range,
// mod wheel, Bells damping), MIDI and stems to drag out, user presets that keep the patterns.

#include "GurdyProcessor.h"
#include "SkUI.h"
#include <functional>
#include <memory>
#include <vector>

namespace gdy::ui
{
    namespace c
    {
        // The Grimoire tokens (docs/design-system/README.md, grimoire::col in Grimoire.h), by their token names
        inline const juce::Colour& bg      = grimoire::col::bg;       // bg
        inline const juce::Colour& raised  = grimoire::col::bg2;      // bg-raised
        inline const juce::Colour& glow    = grimoire::col::glow;     // bg-glow
        inline const juce::Colour& line    = grimoire::col::line;     // line
        inline const juce::Colour& fg      = grimoire::col::fg;       // fg
        inline const juce::Colour& muted   = grimoire::col::muted;    // muted
        inline const juce::Colour& accent  = grimoire::col::ember;    // accent: a live value or an on state
        inline const juce::Colour& accentHi= grimoire::col::emberHi;  // accent-hi: hover
        inline const juce::Colour& accent2 = grimoire::col::bone;     // accent-2: the pads and the kit's cells
        inline const juce::Colour& accent3 = grimoire::col::blood;    // accent-3: the punch-ins and the melody's cells
        inline const juce::Colour& ink     = grimoire::col::ink;      // ink: text on a filled accent
        constexpr float kRadius = 2.0f;                               // nearly square
    }

    bool sameBank (const Bank& a, const Bank& b);

    class Look : public juce::LookAndFeel_V4
    {
    public:
        Look();
        void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                               juce::Slider::SliderStyle, juce::Slider&) override;
        int getSliderThumbRadius (juce::Slider&) override { return 11; }
        juce::Font getPopupMenuFont() override;
    };

    //==========================================================================
    // A button or pad in the prototype's style
    class Btn : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        enum Style { plain, inst, pad, punch, clock };
        explicit Btn (Style s = plain) : style (s) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void refresh();          // repaint if the state changed
        void releaseIfHeld();    // the window closes or the mouse was lost: let go (a note-off, a punch-in off)
        bool isHeld() const { return held; }
        std::function<juce::String()> text, sub;
        std::function<bool()> isOn, isEnabledFn;
        std::function<void()> onUp, onClick, onRight;
        std::function<void (float)> onDown;   // the velocity from where it was pressed: 1 at the top, 0.25 at the foot
        float fontSize = 15.0f;
        bool flash = false;   // a pad lights while held
    private:
        Style style;
        bool held = false, lastOn = false, lastEnabled = true;
        juce::String lastText, lastSub;
        bool enabledNow() const { return ! isEnabledFn || isEnabledFn(); }
    };

    //==========================================================================
    // A labelled slider bound to a parameter: label left, value right, track below
    class Fader : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Fader (GurdyProcessor& p, int param, const juce::String& label);
        void resized() override;
        void paint (juce::Graphics&) override;
        void refresh();
    private:
        GurdyProcessor& proc;
        int param;
        juce::String label;
        juce::Slider slider;
        std::unique_ptr<juce::SliderParameterAttachment> att;
        float last = -1.0f;
    };

    // A labelled drop-down for a choice parameter
    class Picker : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Picker (GurdyProcessor& p, int param, const juce::String& label, Look& look);
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void refresh();
    private:
        GurdyProcessor& proc;
        int param;
        juce::String label;
        Look& look;
        int last = -1;
    };

    // Tempo: drag up and down, or use the wheel (double-click: 120). Read only while following the host: it shows
    // the host's tempo.
    class TempoBox : public juce::Slider
    {
    public:
        TempoBox (GurdyProcessor& p);
        void paint (juce::Graphics&) override;
        void refresh (bool followHost, double hostBpm);
    private:
        GurdyProcessor& proc;
        std::unique_ptr<juce::SliderParameterAttachment> att;
        bool follow = false; double bpm = 120.0;
    };

    //==========================================================================
    // The scope and what is playing
    class Display : public juce::Component
    {
    public:
        explicit Display (const Dsp::View& v) : view (v) {}
        void paint (juce::Graphics&) override;
        bool playOn = true;
    private:
        const Dsp::View& view;
    };

    // The 16-step pattern on show: step numbers, twelve drum rows and the melody row
    class SeqGrid : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit SeqGrid (GurdyProcessor& p, Look& lk) : proc (p), look (lk) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        Bank bank;      // what is drawn: the engine's patterns, with this window's edits on top until the engine has them
        int step = -1;
        std::function<void()> beginEdit;          // before each edit: the window keeps the undo history
        std::function<int (int degree)> noteOf;   // a degree's MIDI note now (for the menu)
        static constexpr int kLabelW = 92, kHeadH = 18;
        juce::Rectangle<int> cell (int r, int s) const;
    private:
        GurdyProcessor& proc;
        Look& look;
        int dragRow = -1, dragValue = 0, melStep = -1, melStart = 0, melLast = 0;
        bool melDragged = false;
        int wheelStep = -1; juce::uint32 wheelTime = 0;
        bool hit (juce::Point<int>, int& r, int& s) const;
        void setDrum (int r, int s, int v);
        void setMel (int s, int v, bool accent);
        Pattern& pat() { return bank.p[juce::jlimit (0, kPats - 1, bank.cur)]; }
        const Pattern& pat() const { return bank.p[juce::jlimit (0, kPats - 1, bank.cur)]; }
    };

    // The chain: sixteen slots under the same columns (a slot is a pattern, A to D, or empty)
    class ChainRow : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        ChainRow (GurdyProcessor& p, Look& lk) : proc (p), look (lk) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        Bank* bank = nullptr;
        int playing = -1;   // the chain's place while it plays
        std::function<void()> beginEdit;
    private:
        GurdyProcessor& proc;
        Look& look;
        juce::Rectangle<int> slot (int k) const;
        void set (int k, int v);
    };

    // A chip you pick up and drop on a track (MIDI or the stems), in the house look
    class DragOut : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        DragOut() { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        std::function<juce::String()> text;
        std::function<bool()> ready;
        std::function<juce::StringArray()> files;   // made (or found) when the drag starts
        std::function<juce::File()> folder;         // right-click: show it
    private:
        bool dragging = false;
    };

    //==========================================================================
    class Window : public juce::Component, private juce::Timer
    {
    public:
        explicit Window (GurdyProcessor& p);
        ~Window() override;
        void paint (juce::Graphics&) override;
        void resized() override {}
        void mouseUp (const juce::MouseEvent&) override;
        bool keyPressed (const juce::KeyPress&) override;
        void visibilityChanged() override;
        static constexpr int kW = 1280, kH = 960;

    private:
        void timerCallback() override;
        void presetMenu();
        void presetChosen (int index);
        void askName();
        Btn& addBtn (Btn::Style s, juce::Rectangle<int> r);
        int deg2midi (int deg) const;
        void beginEdit();     // the patterns as they are now go on the undo history
        void undo (bool redo);
        void releaseAll();
        double stemBpm() const;

        GurdyProcessor& proc;
        Look look;
        juce::TooltipWindow tips { this, 600 };
        Dsp::View view {};
        Bank lastEngineBank;

        std::unique_ptr<Display> display;
        std::unique_ptr<SeqGrid> seq;
        std::unique_ptr<ChainRow> chain;
        std::unique_ptr<TempoBox> tempo;
        std::unique_ptr<DragOut> midiOut, stemsOut;
        std::vector<std::unique_ptr<Btn>> btns;
        std::vector<std::unique_ptr<Fader>> faders;
        std::vector<std::unique_ptr<Picker>> pickers;
        std::vector<Fader*> macro[kInst];
        Fader* bellDamp = nullptr;
        int shownInst = -1;
        juce::Rectangle<int> presetArea { 860, 18, 380, 40 };
        int lastPreset = -2; bool lastEdited = false;
        int stemBars = 4; bool stemHostTempo = true;
    };
}
