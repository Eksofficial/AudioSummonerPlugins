#pragma once

// Forged's window, 1280 x 900 at design size, scaled by sk::ui::ScaledEditor, in the house's Grimoire look
// (docs/design-system): soot ground, bone-white text, ember for what is on or live, old gold for the pads, blood
// for brass; IM Fell English SC for labels and buttons, Spectral for values; the house credit line.
// Three panels: the sixteen pads and the speaker ring; the chosen pad and its layers; the master section and Render.
// The pads live in the Dsp's message-thread bank (Dsp::uiBank): the window keeps a copy, applies each edit to it and
// hands the whole bank back (Dsp::uiEdit), which also keeps the undo steps; when the bank changes from outside (a
// session restore, a loaded bank file) the window takes it again.

#include "ForgedProcessor.h"
#include "ForgedRender.h"
#include "SkRender.h"
#include "SkUI.h"
#include <functional>
#include <memory>
#include <mutex>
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
        juce::Font getLabelFont (juce::Label&) override;
    };

    //==========================================================================
    class Btn : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        // plain: an outlined button; pad: a pad; tab: a layer tab; small: + and -; type: the generator types (a joined
        // row, filled in the type's colour when chosen); mode: the modes (no box, an underline when chosen); toggle: a
        // small switch with a square that fills when on
        enum Style { plain, pad, tab, small, type, mode, toggle };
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
        std::function<juce::Colour()> tint;  // the type's colour (type style)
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

    // The same look for a value of the chosen pad (not a host parameter). onChange gets the value and whether this
    // change starts a new undo step (the first change of a drag, or any change that is not part of a drag).
    class PadFader : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        PadFader (double lo, double hi, double def, double step);
        void resized() override;
        void paint (juce::Graphics&) override;
        void set (const juce::String& label, double value, const juce::String& help);   // without sending
        void setRange (double lo, double hi, double def, double step);
        double value() const { return slider.getValue(); }
        std::function<void (double, bool)> onChange;
        std::function<juce::String (double)> format;
    private:
        juce::Slider slider;
        juce::String label;
        bool quiet = false, dragging = false, firstOfDrag = false;
    };

    // The speaker ring: every speaker the track has with its level, every sounding layer as a dot where it plays
    class Ring : public juce::Component
    {
    public:
        explicit Ring (const Dsp::View& v) : view (v) {}
        void paint (juce::Graphics&) override;
        bool folded = false;
    private:
        const Dsp::View& view;
    };

    // The newest render, to drag onto a track (every file of it at once): the house drag chip in the Grimoire look
    class RenderChip : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        RenderChip();
        void paint (juce::Graphics&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
        std::function<juce::StringArray()> files;
        std::function<bool()> busy;
        std::function<void()> onDragged;
    private:
        bool dragging = false;
        std::unique_ptr<juce::FileChooser> chooser;
        void showMenu();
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
        bool keyPressed (const juce::KeyPress&) override;
        static constexpr int kW = 1280, kH = 900;

    private:
        void timerCallback() override;
        void presetMenu();
        void copyMenu (juce::Component* from);
        void moveMenu (juce::Component* from);
        void takesMenu (juce::Component* from);
        void chokeMenu (juce::Component* from);
        void bankMenu (juce::Component* from);
        void formatMenu (juce::Component* from);
        Btn& addBtn (Btn::Style s, juce::Rectangle<int> r);
        const Dsp& dsp() const { return proc.engineForUi(); }
        Layer& lay() { return bank.pads[sel].L[layer]; }
        void commit (bool newStep);              // the window's bank to the Dsp (and the audio thread)
        void undo (bool back);
        void showPad();                          // the chosen pad and layer into the controls
        void selectPad (int i);
        void startRender();
        void saveBank();
        void loadBank();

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
        std::unique_ptr<Fader> padLevel; int padLevelFor = -1;
        std::unique_ptr<PadFader> vary;
        std::vector<std::unique_ptr<PadFader>> knobs, place;
        juce::Label name;
        juce::Rectangle<int> presetArea { 900, 18, 340, 40 };
        int lastPreset = -2; bool lastEdited = false;
        std::unique_ptr<juce::FileChooser> chooser;

        // Render
        struct RenderOut { std::mutex m; juce::StringArray files; juce::String note; };
        std::shared_ptr<RenderOut> renderOut = std::make_shared<RenderOut>();
        sk::render::Renderer renderer;
        std::unique_ptr<PadFader> renderTakes;
        std::unique_ptr<RenderChip> chip;
        int renderFmt = -1;                      // -1: the track's format
        bool renderStems = false;
    };
}
