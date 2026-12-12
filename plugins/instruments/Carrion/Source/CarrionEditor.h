#pragma once

// Carrion's window, 1280 x 840 at design size, scaled by sk::ui::ScaledEditor, in the house's Grimoire look
// (docs/design-system): soot ground, bone-white text, ember for what is on or live, old gold for the pads, blood for
// the limiter; IM Fell English SC for labels and buttons, Spectral for values; the house credit line.
// Three panels: the sixteen pads and the speaker ring; the chosen pad and its layers; the master section and Export.
// Every body has a sigil of its own, drawn here (wings, talons, scales, a carapace, a bone, a drop of blood).
// The pads live in the Dsp's message-thread bank (Dsp::uiBank): the window keeps a copy, applies each edit to it and
// hands the whole bank back (Dsp::uiEdit), which also keeps the undo steps; when the bank changes from outside (a
// session restore, a loaded bank file, an undo) the window takes it again.

#include "CarrionProcessor.h"
#include "CarrionRender.h"
#include "SkRender.h"
#include "SkUI.h"
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

namespace crn::ui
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
        inline const juce::Colour& accent3 = grimoire::col::blood;    // accent-3: flesh, the limiter
        inline const juce::Colour& ink     = grimoire::col::ink;      // ink: text on a filled accent
        constexpr float kRadius = 2.0f;                               // nearly square
    }

    // a body's sigil in a square (a ring and a glyph, drawn as strokes)
    void drawSigil (juce::Graphics&, int body, juce::Rectangle<float> r, juce::Colour colour, float stroke = 1.4f);
    juce::Colour bodyColour (int body);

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
        // plain: an outlined button; pad: a pad (with its first layer's sigil); tab: a layer tab; small: a choice in a
        // row (filled when chosen); bodyBtn: a body with its sigil above its name
        enum Style { plain, pad, tab, small, bodyBtn };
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
        std::function<int()> sigil;          // the body whose sigil is drawn (-1: none)
        std::function<void()> onDown, onUp, onClick;
        float fontSize = 15.0f;
    private:
        Style style;
        bool held = false, lastOn = false, lastDim = false; float lastGlow = 0.0f; int lastSigil = -2;
        juce::String lastText, lastSub;
    };

    // A labelled slider bound to a parameter: label left, value right, track below
    class Fader : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Fader (CarrionProcessor& p, int param, const juce::String& label);
        void resized() override;
        void paint (juce::Graphics&) override;
        void refresh();
    private:
        CarrionProcessor& proc;
        int param;
        juce::String label;
        juce::Slider slider;
        std::unique_ptr<juce::SliderParameterAttachment> att;
        float last = -1.0f;
    };

    // The same look for a value of the chosen layer (not a host parameter). onChange gets the value and whether this
    // change starts a new undo step (the first change of a drag, or any change that is not part of a drag).
    class PadFader : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        PadFader (double lo, double hi, double def, double step);
        void resized() override;
        void paint (juce::Graphics&) override;
        void set (const juce::String& label, double value, const juce::String& help);   // without sending
        double value() const { return slider.getValue(); }
        std::function<void (double, bool)> onChange;
        std::function<juce::String (double)> format;
    private:
        juce::Slider slider;
        juce::String label;
        bool quiet = false, dragging = false, firstOfDrag = false;
    };

    // The speaker ring: every speaker the track has with its level, every sounding layer as its body's dot, nearer the
    // middle when it is close, moving as it flies
    class Ring : public juce::Component
    {
    public:
        explicit Ring (const Dsp::View& v) : view (v) {}
        void paint (juce::Graphics&) override;
    private:
        const Dsp::View& view;
    };

    // The newest export, to drag onto a track (every file of it at once): the house drag chip in the Grimoire look
    class FilesChip : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        FilesChip();
        void paint (juce::Graphics&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
        std::function<juce::StringArray()> files;
        std::function<juce::String()> status;   // what the chip says when there is nothing to drag yet
        std::function<void()> onDragged;         // the files went to the DAW (or were saved): keep them
    private:
        bool dragging = false;
        std::unique_ptr<juce::FileChooser> chooser;
        void showMenu();
    };

    //==========================================================================
    class Window : public juce::Component, private juce::Timer
    {
    public:
        explicit Window (CarrionProcessor& p);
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
        void releaseMenu (juce::Component* from);
        Btn& addBtn (Btn::Style s, juce::Rectangle<int> r);
        const Dsp& dsp() const { return proc.engineForUi(); }
        Layer& lay() { return bank.pads[sel].L[layer]; }
        void edit (int field, double value, bool newStep);   // one value of the chosen layer
        void commit (bool newStep);                          // the window's bank to the Dsp (and the audio thread)
        void showPad();                                      // the chosen pad and layer into the controls
        void saveBank();
        void loadBank();
        void startExport();
        Master master() const;

        CarrionProcessor& proc;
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
        std::vector<std::unique_ptr<PadFader>> knobs;   // Size, Effort, Weight, Wetness, Distance, Variation, Level, Pitch, Delay, Direction
        juce::Rectangle<int> presetArea { 900, 18, 340, 40 };
        int lastPreset = -2; bool lastEdited = false;
        std::unique_ptr<juce::FileChooser> chooser;

        // Export
        struct ExportOut
        {
            std::mutex m;
            juce::StringArray files;     // the newest finished export
            juce::String note;           // why the last one failed, if it did
            std::atomic<int> done { 0 }, total { 0 };
        };
        std::shared_ptr<ExportOut> out = std::make_shared<ExportOut>();
        sk::render::Renderer renderer;
        int exportMode = 0;                      // 0 variations, 1 loops, 2 Size ladder, 3 Effort ladder
        std::unique_ptr<PadFader> exCount, exLoop;
        std::unique_ptr<FilesChip> chip;
        juce::StringArray made;                  // export folders made while the window is open
        juce::StringArray kept;                  // the ones that went to the DAW
        juce::StringArray shown;                 // the files the chip offers
        int seenDone = 0;
        bool exporting = false;
    };
}
