#pragma once

// Pestilence's window, 1280 x 840 at design size, scaled by sk::ui::ScaledEditor, in the house's Grimoire look
// (docs/design-system): soot ground, bone-white text, ember for what is on or live and for Kind A, old gold for
// Kind B, blood for the limiter; IM Fell English SC for labels and buttons, Spectral for values; the house credit.
// Three panels: the swarm seen from above (every agent a dot, the mass a faint cloud), the actions and Run; the
// creatures (two kind pickers with drawn icons, Blend, Count, Agitation, Speed, Size, Behaviour, Surface); where
// they are and the game export (a seamless loop, the Agitation ladder and the one-shot actions, each rendered in
// the background and dragged out as a set of WAV files).

#include "PestilenceProcessor.h"
#include "PestilenceRender.h"
#include "SkRender.h"
#include "SkUI.h"
#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

namespace pst::ui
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
        inline const juce::Colour& accent  = grimoire::col::ember;    // accent: a live value, an on state, Kind A
        inline const juce::Colour& accentHi= grimoire::col::emberHi;  // accent-hi: hover
        inline const juce::Colour& accent2 = grimoire::col::bone;     // accent-2: Kind B, the exports
        inline const juce::Colour& accent3 = grimoire::col::blood;    // accent-3: the limiter, the actions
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
        enum Style { plain, tab, kind, action, bare };   // bare: draws nothing (a click area over something the window paints)
        explicit Btn (Style s = plain) : style (s) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void refresh();
        std::function<juce::String()> text, sub;
        std::function<bool()> isOn, isDim;
        std::function<float()> glowAmt;      // an action's progress, 0..1
        std::function<void()> onDown, onClick;
        int icon = -1;                       // kind buttons: which creature to draw
        juce::Colour tint = c::accent;       // kind buttons: Kind A ember, Kind B old gold
        float fontSize = 15.0f;
    private:
        Style style;
        bool held = false, lastOn = false, lastDim = false; float lastGlow = 0.0f;
        juce::String lastText, lastSub;
    };

    // A labelled slider bound to a parameter: label left, value with its unit right, track below
    class Fader : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Fader (PestilenceProcessor& p, int param, const juce::String& label);
        void resized() override;
        void paint (juce::Graphics&) override;
        void refresh();
    private:
        PestilenceProcessor& proc;
        int param;
        juce::String label;
        juce::Slider slider;
        std::unique_ptr<juce::SliderParameterAttachment> att;
        float last = -1.0f;
    };

    // The swarm from above: you in the middle facing up, every agent a dot (a full voice ringed), the mass a cloud
    class Map : public juce::Component
    {
    public:
        Map (const Dsp::View& v, PestilenceProcessor& p) : view (v), proc (p) {}
        void paint (juce::Graphics&) override;
    private:
        const Dsp::View& view;
        PestilenceProcessor& proc;
        float range = 6.0f;                  // metres from the middle to the edge, eased
    };

    // Drags a whole rendered set (a folder of WAV files) to the DAW; shows the render's progress
    class SetChip : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        SetChip();
        void paint (juce::Graphics&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
        std::function<juce::File()> folder;          // the newest finished set (may not exist yet)
        std::function<bool()> busy, stale;
        std::function<float()> progress;
        std::function<void (const juce::File&)> onKept;   // a set went to the DAW or was saved: keep it
    private:
        juce::Array<juce::File> files() const;
        void showMenu();
        bool dragging = false;
        std::unique_ptr<juce::FileChooser> chooser;
    };

    //==========================================================================
    class Window : public juce::Component, private juce::Timer
    {
    public:
        explicit Window (PestilenceProcessor& p);
        ~Window() override;
        void paint (juce::Graphics&) override;
        void resized() override {}
        void mouseDown (const juce::MouseEvent&) override;
        bool keyPressed (const juce::KeyPress&) override;
        static constexpr int kW = 1280, kH = 840;

        enum Group { gLoop = 0, gLadder, gActions, kGroups };

    private:
        void timerCallback() override;
        void presetMenu();
        void askName();
        void stepPreset (int dir);
        std::vector<float> undoShot() const;
        void trackUndo();
        void stepUndo (bool back);
        Btn& addBtn (Btn::Style s, juce::Rectangle<int> r);
        void startRender (int group);
        std::vector<float> snapshot() const;

        PestilenceProcessor& proc;
        Look look;
        juce::TooltipWindow tips { this, 600 };
        Dsp::View view {};

        std::unique_ptr<Map> map;
        std::vector<std::unique_ptr<Btn>> btns;
        std::vector<std::unique_ptr<Fader>> faders;
        std::vector<std::unique_ptr<SetChip>> chips;
        juce::Rectangle<int> presetArea { 938, 18, 296, 40 };
        int lastPreset = -2; bool lastEdited = false; int lastKindA = -1;
        int touchTicks = 0;                  // a mouse gesture in the window just ended: the next change is an undo step

        // the exports: each group renders on its own thread; the progress and the settings it was made from
        struct Export
        {
            std::atomic<float> progress { 0.0f };
            std::vector<float> madeFrom;     // the settings of the newest finished or running render
            juce::StringArray written, kept; // folders of this window's renders; the kept ones stay on disk
        };
        std::array<Export, kGroups> ex;
        std::array<sk::render::Renderer, kGroups> renderers;   // declared after ex: stopped before it goes
    };
}
