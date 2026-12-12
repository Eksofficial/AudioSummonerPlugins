#pragma once

// Sanctum's window: a 500-series lunchbox (docs/SANCTUM.md, board F of the "Sanctum mock-up" canvas).
// 1280 x 720 at design size, scaled by sk::ui::ScaledEditor. Grimoire colours and type (Cinzel names, IM Fell English SC
// labels, Spectral values), drawn as a physical console (0.2, Kristoff's ask): metal and enamel faceplates with their own
// grain, bevels and shadows, knobs with a body, lit keys, meters behind glass. Textures are made once and kept.
// 0.3: modular faceplates (Kristoff's reference photo): brushed silver, corner screws, a black panel behind the main knobs,
// black knobs with a white line, LED ladders. Sanctum's own names and layout; no other maker's panel design.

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
                           lLab (0xff2c2b2a), lVal (0xff141413), lTrk (0xffb4b4b1), lLine (0xffa5a5a2), lMuted (0xff5a5957);
    }

    juce::Font cinzel (float h);
    juce::Font sc (float h);
    juce::Font serif (float h);
    juce::Font ital (float h);
    juce::Font sans (float h, bool bold = true);

    // A faceplate's material: the grain made once into an image (SanctumEditor.cpp, "Materials")
    enum class Mat { brushedV, brushedH, hammer, paint, gloss, crinkle, wood };
    // A knob's body: machined aluminium, a ribbed skirt with a coloured cap, bakelite, oxblood bakelite, copper
    // (0.3) modular: a black knob with a white line, as on a modular faceplate
    // (makers mock-up) chicken: a pointer knob; ledring: a small machined knob in a ring of LEDs; ivory: cream bakelite
    enum class KnobStyle { machined, capped, bakelite, oxblood, copper, modular, chicken, ledring, ivory };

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
        Knob (SanctumProcessor& p, int param, const juce::String& label, int dial, juce::Colour cap, bool light, KnobStyle style = KnobStyle::capped);
        void resized() override;
        void paint (juce::Graphics&) override;
        static juce::String format (const sk::ParamInfo& info, float v);
        int preferredHeight() const { return dial + 26; }
        bool bipolar = false;   // the arc runs from the middle (Undertow's Weight)
        juce::Colour ink {}, inkVal {};   // label and value colours (transparent: from light)
        bool sansText = false;
        void prop (const juce::Identifier& id, const juce::var& v) { slider.getProperties().set (id, v); }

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
    // inset: a black panel let into the plate (bay coordinates); controls inside it are drawn dark-style
    struct Face { juce::Colour top, bottom; bool light; Mat mat = Mat::paint; KnobStyle knob = KnobStyle::capped; unsigned seed = 1;
                  juce::Rectangle<int> inset {}; juce::Colour accent = juce::Colour (0xffd9622e);
                  // a maker of its own (makers mock-up): text colours, type, a wordmark, a decoration, knob caps
                  juce::Colour ink = juce::Colour (0xff2c2b2a), inkVal = juce::Colour (0xff141413); bool sans = false;
                  juce::String maker; int deco = 0; bool insetDark = true; juce::Colour cap {}; };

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
        Knob& knob (int param, const juce::String& label, int dial, int cx, int y, int cellW, juce::Colour cap, KnobStyle style);
        Key& toggle (int param, const juce::String& text, juce::Rectangle<int> r);
        Key& option (int param, int index, const juce::String& text, juce::Rectangle<int> r);
        void engraved (const juce::String& text, int y) { labels.push_back ({ text, y }); }
        void refresh();
        std::function<void (juce::Graphics&)> extra;
        juce::String tag;   // a small gold tag at the top right ("chapel")
        bool light() const { return face.light; }
        bool onInset (juce::Rectangle<int> r) const { return ! face.inset.isEmpty() && face.inset.contains (r.getCentre()); }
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
        void paintDeco (juce::Graphics&);   // the maker's own decoration (makers mock-up)
        juce::Image plate;    // the faceplate's grain, at the scale it was last drawn
        float plateScale = 0.0f;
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
        float hushDb = 0.0f, heat = 0.0f, ring = 0.0f, limDb = 0.0f;
        std::array<float, 40> history {};                      // Measure's screen: the last seconds of level
        float histAcc = 0.0f;
        std::vector<std::unique_ptr<juce::Component>> header;
        std::vector<std::unique_ptr<Bay>> bays;
        std::vector<Key*> keys;
        std::vector<Picker*> pickers;
        std::unique_ptr<Bar> blend;
        juce::Rectangle<int> presetArea { 330, 22, 400, 40 };
        int lastPreset = -2; bool lastEdited = false;
        juce::Image backTex, headTex, cheekTex, railTex;   // made once at the scale the window is drawn at
        float texScale = 0.0f;
        void makeTextures (float scale);
    };
}
