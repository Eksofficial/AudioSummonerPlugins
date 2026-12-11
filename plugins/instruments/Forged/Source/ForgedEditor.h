#pragma once

// Forged's window, 1280 x 840 at design size, scaled by sk::ui::ScaledEditor, in the house's Grimoire look
// (docs/design-system): soot ground, bone-white text, ember for what is on or live, old gold for the pads, blood
// for brass; IM Fell English SC for labels and buttons, Spectral for values; the house credit line.
// Three panels: the sixteen pads and the speaker ring; the chosen pad and its layers; the master section (the
// Hall, the Texture, the finishing chain). The pads are engine state: the window keeps its own copy, applies each
// edit to it at once and sends it to the engine (Dsp::evSet), and takes the engine's copy again when the pads
// change from outside (a session restore, Restore pads).

#include "ForgedProcessor.h"
#include "SkUI.h"
#include <functional>
#include <memory>
#include <vector>

namespace fgd::ui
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
        inline const juce::Colour& accent2 = grimoire::col::bone;     // accent-2: the pads
        inline const juce::Colour& accent3 = grimoire::col::blood;    // accent-3: brass, the limiter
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
    class Btn : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        enum Style { plain, pad, tab, small };
        explicit Btn (Style s = plain) : style (s) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void refresh();
        std::function<juce::String()> text, sub;
        std::function<bool()> isOn, isDim;
        std::function<float()> glowAmt;      // a pad's hit flash, 0..1
        std::function<void()> onDown, onClick;
        float fontSize = 15.0f;
    private:
        Style style;
        bool held = false, lastOn = false, lastDim = false; float lastGlow = 0.0f;
        juce::String lastText, lastSub;
    };

    // A labelled slider bound to a parameter: label left, value right, track below
    class Fader : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Fader (ForgedProcessor& p, int param, const juce::String& label);
        void resized() override;
        void paint (juce::Graphics&) override;
        void refresh();
    private:
        ForgedProcessor& proc;
        int param;
        juce::String label;
        juce::Slider slider;
        std::unique_ptr<juce::SliderParameterAttachment> att;
        float last = -1.0f;
    };

    // The same look for a value of the chosen pad (not a host parameter)
    class PadFader : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        PadFader (double lo, double hi, double def, double step);
        void resized() override;
        void paint (juce::Graphics&) override;
        void set (const juce::String& label, double value, const juce::String& help);   // without sending
        std::function<void (double)> onChange;
        std::function<juce::String (double)> format;
    private:
        juce::Slider slider;
        juce::String label;
        bool quiet = false;
    };

    // The speaker ring: every speaker the track has with its level, every sounding layer as a dot where it plays
    class Ring : public juce::Component
    {
    public:
        explicit Ring (const Dsp::View& v) : view (v) {}
        void paint (juce::Graphics&) override;
    private:
        const Dsp::View& view;
    };

    //==========================================================================
    class Window : public juce::Component, private juce::Timer
    {
    public:
        explicit Window (ForgedProcessor& p);
        ~Window() override;
        void paint (juce::Graphics&) override;
        void resized() override {}
        void mouseUp (const juce::MouseEvent&) override;
        static constexpr int kW = 1280, kH = 840;

    private:
        void timerCallback() override;
        void presetMenu();
        void copyMenu (juce::Component* from);
        void moveMenu (juce::Component* from);
        Btn& addBtn (Btn::Style s, juce::Rectangle<int> r);
        void edit (int field, double value);     // one edit of the chosen pad: here, then the engine
        void showPad();                          // the chosen pad and layer into the controls

        ForgedProcessor& proc;
        Look look;
        juce::TooltipWindow tips { this, 600 };
        Dsp::View view {};
        Bank bank = factoryBank();               // the window's copy of the pads
        unsigned seenRev = 0;
        int sel = 0, layer = 0;
        unsigned lastHits = 0; int flashPad = -1; double flashUntil = 0.0;

        std::unique_ptr<Ring> ring;
        std::vector<std::unique_ptr<Btn>> btns;
        std::vector<std::unique_ptr<Fader>> faders;
        std::unique_ptr<PadFader> vary;
        std::vector<std::unique_ptr<PadFader>> knobs, place;
        Btn* moveBtn = nullptr;
        juce::Rectangle<int> presetArea { 900, 18, 340, 40 };
        int lastPreset = -2; bool lastEdited = false;
    };
}
