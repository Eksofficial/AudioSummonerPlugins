#pragma once

// Sanctum's window: a 500-series lunchbox (docs/SANCTUM.md, board F of the "Sanctum mock-up" canvas).
// 1280 x 720 at design size, scaled by sk::ui::ScaledEditor. The house style (docs/design-system): Grimoire colours,
// 2 px corners, hairlines and no drop shadows, Cinzel names, IM Fell English SC labels, Spectral values.

#include "SanctumProcessor.h"
#include "SkUI.h"
#include <functional>
#include <memory>
#include <vector>

namespace snc::ui
{
    namespace c
    {
        const juce::Colour bg (0xff120d0f), raised (0xff1a1316), glow (0xff2b1915), line (0xff3a2a26), lineSoft (0xff2a1f1d),
                           fg (0xffe8dfcd), muted (0xffa8977c), ember (0xffd9622e), emberHi (0xfff08a52), gold (0xffc9a46a),
                           blood (0xffc0503f), well (0xff0b0909),
                           lLab (0xff4a3a30), lVal (0xff2a1f1d), lTrk (0xffbfb39b), lLine (0xffb3a68e), lMuted (0xff6b5a4a);
    }

    juce::Font cinzel (float h);
    juce::Font sc (float h);
    juce::Font serif (float h);
    juce::Font ital (float h);

    //==========================================================================
    // The look: knobs, bars and menus
    class Look : public juce::LookAndFeel_V4
    {
    public:
        Look();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
        void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                               juce::Slider::SliderStyle, juce::Slider&) override;
        juce::Font getPopupMenuFont() override { return serif (12.5f); }
    };

    //==========================================================================
    // A dial with its label above the value (IM Fell SC label, Spectral value)
    class Knob : public juce::Component
    {
    public:
        Knob (SanctumProcessor& p, int param, const juce::String& label, int dial, juce::Colour cap, bool light);
        void resized() override;
        void paint (juce::Graphics&) override;
        static juce::String format (const sk::ParamInfo& info, float v);
        int preferredHeight() const { return dial + 26; }

    private:
        SanctumProcessor& proc;
        int param, dial;
        juce::String label;
        bool light;
        juce::Slider slider;
        std::unique_ptr<juce::SliderParameterAttachment> att;
    };

    //==========================================================================
    // A key: a toggle parameter, one option of a choice parameter, or an action
    class Key : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        enum Style { plain, filled, inKey };
        Key (const juce::String& text, bool light = false, Style s = plain);
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void refresh();   // repaint if the state changed
        juce::String text;
        std::function<bool()> isOn;
        std::function<void()> onClick;
        std::function<juce::String()> textFn;
        float fontSize = 10.0f;
    private:
        bool light;
        Style style;
        bool lastOn = false;
        juce::String lastText;
    };

    //==========================================================================
    // "< VCA >": step a choice parameter with the arrows, or pick from a menu in the middle
    class Picker : public juce::Component
    {
    public:
        Picker (SanctumProcessor& p, int param, bool light);
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void refresh();
    private:
        SanctumProcessor& proc;
        int param;
        bool light;
        int last = -1;
    };

    //==========================================================================
    // A thin horizontal fader (Input, Output, Chapel Blend)
    class Bar : public juce::Component
    {
    public:
        Bar (SanctumProcessor& p, int param, const juce::String& label);
        void resized() override;
        void paint (juce::Graphics&) override;
    private:
        SanctumProcessor& proc;
        int param;
        juce::String label;
        juce::Slider slider;
        std::unique_ptr<juce::SliderParameterAttachment> att;
    };

    //==========================================================================
    // One bay of the lunchbox. Its controls are children; displays are drawn by `extra` (local coordinates).
    struct Face { juce::Colour top, bottom; bool light; };

    class Bay : public juce::Component
    {
    public:
        Bay (SanctumProcessor& p, juce::String name, juce::String function, juce::String numeral, Face face, int inParam);
        void paint (juce::Graphics&) override;
        void resized() override;
        template <class C> C& add (std::unique_ptr<C> child, juce::Rectangle<int> r)
        {
            auto& ref = *child;
            addAndMakeVisible (ref);
            ref.setBounds (r);
            kids.push_back (std::move (child));
            return ref;
        }
        Knob& knob (int param, const juce::String& label, int dial, int cx, int y, int cellW, juce::Colour cap);
        Key& toggle (int param, const juce::String& text, juce::Rectangle<int> r);
        Key& option (int param, int index, const juce::String& text, juce::Rectangle<int> r);
        void engraved (const juce::String& text, int y) { labels.push_back ({ text, y }); }
        void refresh();
        std::function<void (juce::Graphics&)> extra;
        juce::String tag;   // a small gold tag at the top right ("chapel")
        bool light() const { return face.light; }
        static constexpr int kW = 146, kH = 500;

    private:
        SanctumProcessor& proc;
        juce::String name, function, numeral;
        Face face;
        int inParam;
        Key inKey;
        std::vector<std::unique_ptr<juce::Component>> kids;
        std::vector<std::pair<juce::String, int>> labels;
        bool lastIn = true;
        bool isIn() const;
    };

    //==========================================================================
    class Window : public juce::Component, private juce::Timer
    {
    public:
        explicit Window (SanctumProcessor& p);
        ~Window() override;
        void paint (juce::Graphics&) override;
        void resized() override {}
        static constexpr int kW = 1280, kH = 720;

    private:
        void timerCallback() override;
        void buildHeader();
        void buildBays();
        void presetMenu();
        juce::String presetLine() const;

        SanctumProcessor& proc;
        Look look;
        juce::TooltipWindow tips { this, 600 };
        snc::Dsp::View view {};
        float level = 0.0f, levelDb = -120.0f, grDb = 0.0f;   // smoothed for the needle, ladders and screens
        std::array<float, 40> history {};                      // Measure's screen: the last seconds of level
        float histAcc = 0.0f;
        std::vector<std::unique_ptr<juce::Component>> header;
        std::vector<std::unique_ptr<Bay>> bays;
        std::vector<Key*> keys;
        std::vector<Picker*> pickers;
        std::unique_ptr<Bar> blend;
        juce::Rectangle<int> presetArea { 330, 22, 400, 40 };
        int lastPreset = -2; bool lastEdited = false;
    };
}
