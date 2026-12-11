#pragma once

// Gurdy's window: the browser prototype's instrument (reference/, the page's "dev" plate) laid out for a plugin,
// 1280 x 840 at design size, scaled by sk::ui::ScaledEditor, in the house's Grimoire look (docs/design-system): soot
// ground, bone-white text, ember for what is on or live, old gold for the pads and kit, blood for the punch-ins and
// melody; IM Fell English SC for labels and buttons, Spectral for values; the house credit line.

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
    class Btn : public juce::Component
    {
    public:
        enum Style { plain, inst, pad, punch, clock };
        explicit Btn (Style s = plain) : style (s) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void refresh();   // repaint if the state changed
        std::function<juce::String()> text, sub;
        std::function<bool()> isOn;
        std::function<void()> onDown, onUp, onClick;
        float fontSize = 15.0f;
        bool flash = false;   // a pad lights while held
    private:
        Style style;
        bool held = false, lastOn = false;
        juce::String lastText, lastSub;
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

    // Tempo: drag up and down, or use the wheel (double-click: 120)
    class TempoBox : public juce::Slider
    {
    public:
        TempoBox (GurdyProcessor& p);
        void paint (juce::Graphics&) override;
        void refresh (bool followHost, double hostBpm);
    private:
        GurdyProcessor& proc;
        std::unique_ptr<juce::SliderParameterAttachment> att;
        bool follow = true; double bpm = 120.0;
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

    // The 16-step pattern: twelve drum rows and the melody row
    class SeqGrid : public juce::Component
    {
    public:
        explicit SeqGrid (GurdyProcessor& p) : proc (p) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        Pattern pat;     // what is drawn: the engine's pattern, with this window's edits on top until the engine has them
        int step = -1;
    private:
        GurdyProcessor& proc;
        int dragRow = -1, dragValue = 0;
        juce::Rectangle<int> cell (int r, int s) const;
        bool hit (juce::Point<int>, int& r, int& s) const;
        static constexpr int kLabelW = 92;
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
        static constexpr int kW = 1280, kH = 840;

    private:
        void timerCallback() override;
        void presetMenu();
        Btn& addBtn (Btn::Style s, juce::Rectangle<int> r);
        int deg2midi (int deg) const;

        GurdyProcessor& proc;
        Look look;
        juce::TooltipWindow tips { this, 600 };
        Dsp::View view {};
        Pattern lastEnginePat;
        bool havePat = false;

        std::unique_ptr<Display> display;
        std::unique_ptr<SeqGrid> seq;
        std::unique_ptr<TempoBox> tempo;
        std::vector<std::unique_ptr<Btn>> btns;
        std::vector<std::unique_ptr<Fader>> faders;
        std::vector<std::unique_ptr<Picker>> pickers;
        std::vector<Fader*> macro[kInst];
        int shownInst = -1;
        juce::Rectangle<int> presetArea { 900, 18, 340, 40 };
        int lastPreset = -2; bool lastEdited = false;
    };
}
