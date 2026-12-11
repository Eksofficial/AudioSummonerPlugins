#pragma once

// Vellum's window: the browser prototype's instrument (reference/, the page's "dev" plate) laid out for a plugin,
// 1280 x 840 at design size, scaled by sk::ui::ScaledEditor. Vellum keeps its own colours (a lapis page, a dark
// vellum plate, red, gold and lapis accents); the type is the house's (IM Fell English SC and Spectral, in place of
// the prototype's web fonts) and the credit line is the house's.

#include "VellumProcessor.h"
#include "SkUI.h"
#include <functional>
#include <memory>
#include <vector>

namespace vel::ui
{
    namespace c
    {
        const juce::Colour page (0xff0e1747), plate (0xff1e1812), ink (0xfff1e5c9), mut (0xffb6a385), red (0xffff6244), gold (0xffe6b63c),
                           pad (0xff2d251c), padh (0xff3a3024), line (0xff4b3e2d), lapis (0xff7f95ff), heading (0xfff0c24a), onPage (0xfff4ead3),
                           onRed (0xfffff8ea), onGold (0xff1d1812);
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
        Fader (VellumProcessor& p, int param, const juce::String& label);
        void resized() override;
        void paint (juce::Graphics&) override;
        void refresh();
    private:
        VellumProcessor& proc;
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
        Picker (VellumProcessor& p, int param, const juce::String& label, Look& look);
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void refresh();
    private:
        VellumProcessor& proc;
        int param;
        juce::String label;
        Look& look;
        int last = -1;
    };

    // Tempo: drag up and down, or use the wheel (double-click: 120)
    class TempoBox : public juce::Slider
    {
    public:
        TempoBox (VellumProcessor& p);
        void paint (juce::Graphics&) override;
        void refresh (bool followHost, double hostBpm);
    private:
        VellumProcessor& proc;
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
        explicit SeqGrid (VellumProcessor& p) : proc (p) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        Pattern pat;     // what is drawn: the engine's pattern, with this window's edits on top until the engine has them
        int step = -1;
    private:
        VellumProcessor& proc;
        int dragRow = -1, dragValue = 0;
        juce::Rectangle<int> cell (int r, int s) const;
        bool hit (juce::Point<int>, int& r, int& s) const;
        static constexpr int kLabelW = 92;
    };

    //==========================================================================
    class Window : public juce::Component, private juce::Timer
    {
    public:
        explicit Window (VellumProcessor& p);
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

        VellumProcessor& proc;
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
