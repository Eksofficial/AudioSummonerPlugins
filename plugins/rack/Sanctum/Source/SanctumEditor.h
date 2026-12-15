#pragma once

// Sanctum's window: a 500-series lunchbox (docs/SANCTUM.md, board F of the "Sanctum mock-up" canvas).
// 1280 x 720 at design size, scaled by sk::ui::ScaledEditor. Grimoire colours and type (Cinzel names, IM Fell English SC
// labels, Spectral values), drawn as a physical console (0.2, Kristoff's ask): metal and enamel faceplates with their own
// grain, bevels and shadows, knobs with a body, lit keys, meters behind glass. Textures are made once and kept.
// 0.3: modular faceplates (Kristoff's reference photo): brushed silver, corner screws, a black panel behind the main knobs,
// black knobs with a white line, LED ladders. Sanctum's own names and layout; no other maker's panel design.
// 0.4: the rack. Each bay shows the card its slot holds, on a faceplate rendered offline (art/, Kristoff's brief: layered,
// photoreal, one light from the top-left); code only places, turns, lights and animates those images (SanctumArt.h).

#include "SanctumProcessor.h"
#include "SkUI.h"
#include "SkRite.h"
#include "SanctumArt.h"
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
    //==========================================================================
    // The look: knobs, bars and menus
    class Look : public juce::LookAndFeel_V4
    {
    public:
        Look();
        void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                               juce::Slider::SliderStyle, juce::Slider&) override;
        // 0.10.2: bigger menus (Kristoff: the module and preset lists were too small to read): 19 pt rows 30 tall, was 12.5 pt
        juce::Font getPopupMenuFont() override { return serif (19.0f); }
        void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardHeight, int& w, int& h) override
        {
            juce::LookAndFeel_V4::getIdealPopupMenuItemSize (text, isSeparator, isSeparator ? standardHeight : 30, w, h);
        }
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

    juce::String formatValue (const sk::ParamInfo& info, float v);
    const juce::Image& asset (const char* name);   // an image from Assets/ (2x), decoded once

    class Window;
    class Card;

    //==========================================================================
    // One control on a card's faceplate: a rendered knob, selector, toggle or button (a filmstrip from Assets/).
    // Code only picks the frame: drag up and down to turn, double-click for the default, a selector also steps on a click.
    class Part : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Part (Card& card, SanctumProcessor& p, const art::Ctl& c, int param);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void mouseEnter (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        bool hitTest (int x, int y) override;
        void refresh();
        juce::String valueText() const;
        const art::Ctl& ctl;
        const int param;
        bool dragging = false;
    private:
        int frameNow() const;
        juce::Point<float> capAt (float norm) const;   // a slider's cap, in the part's own coordinates
        void set (float plain);
        void gesture (bool begin);
        Card& card;
        SanctumProcessor& proc;
        juce::RangedAudioParameter* rp = nullptr;
        juce::Image strip, lit;
        int frames = 1, fw = 1, lastFrame = -1;
        float startNorm = 0.0f, startY = 0.0f, startX = 0.0f;
        bool moved = false;
    };

    //==========================================================================
    // One bay of the rack. It shows whichever card the bay's slot holds, on that card's rendered faceplate; the meters
    // (needles, lamps, ladders) are drawn over the plate from the view. Click the card's name for the menu (any card, Empty,
    // move left or right, In); drag the plate onto another bay to swap the two.
    class Card : public juce::Component, public juce::DragAndDropTarget, public juce::SettableTooltipClient
    {
    public:
        Card (SanctumProcessor& p, Window& w, int bay);
        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        bool isInterestedInDragSource (const SourceDetails&) override;
        void itemDragEnter (const SourceDetails&) override { hover = true; repaint(); }
        void itemDragExit (const SourceDetails&) override { hover = false; repaint(); }
        void itemDropped (const SourceDetails&) override;
        void tick (const snc::Dsp::View& v, int module);   // 30 times a second: the card it holds now, the meters and the parts
        void showValue (Part* p) { if (shown != p) { shown = p; repaint(); } }
        int module() const { return id; }
        static constexpr int kW = 219, kH = 500;
        const int bay;

    private:
        void build (int module);
        void menu();
        bool isIn() const;
        float reading (const art::Ctl& c, int i, const snc::Dsp::View& v) const;
        juce::Rectangle<int> meterArea (const art::Ctl& c) const;
        void drawMeter (juce::Graphics&, const art::Ctl& c, size_t i);
        SanctumProcessor& proc;
        Window& win;
        int id = -1, inParam = -1;
        const art::Panel* panel = nullptr;
        juce::Image plate;
        std::vector<std::unique_ptr<Part>> parts;
        std::vector<std::vector<float>> meter;   // smoothed meter values per control (a grid has one per lamp)
        std::vector<float> spin;                 // a reel window's frame, turning while the card is in
        float t = 0.0f;                          // seconds, for the candle and the trembles
        bool hover = false, lastIn = true, dragStarted = false;
        Part* shown = nullptr;
        juce::Rectangle<int> nameArea { 20, 10, 179, 46 };
    };

    // One preset bar above a bay: a card's own presets (< name > and a menu), for the card in that bay.
    class ModBar : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        ModBar (SanctumProcessor& p, Window& w, int bay);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void tick (int module);   // 30 times a second: which card, and which of its presets is set
        const int bay;
    private:
        struct User { juce::String name; std::vector<std::pair<int, float>> values; };
        int count() const;
        void step (int d);
        void menu();
        void saveDialog();
        void refreshUser();
        int current() const;   // index in factory then user presets, -2 none (every control at its default), -1 custom
        SanctumProcessor& proc;
        Window& win;
        int id = -1, shown = -3;
        std::vector<User> user;
    };

    //==========================================================================
    // The rack itself: the lunchbox, drawn in the stage of the Rite frame (RackEditor). Six of the eight bays show at a time, on wide plates
    // (219 x 500) with big controls and writing; BAYS < > or the wheel scroll. Plates are rendered images at 2x, so the window scales up sharp.
    class Window : public juce::Component, public juce::DragAndDropContainer, private juce::Timer
    {
    public:
        explicit Window (SanctumProcessor& p);
        ~Window() override;
        void paint (juce::Graphics&) override;
        void resized() override { layout(); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        static constexpr int kW = 1402, kH = 608;

        void scrollBays (int d);
        int firstBay() const { return first; }
        int visibleBays() const { return 6; }
        juce::String chainLine() const;
        float latencyMs() const { return view.latencyMs; }
        int channels() const { return view.channels; }

        // a card's own presets (ModBar): put every control of the card back to its default, then set the listed ones
        void applyModule (int module, const std::vector<std::pair<int, float>>& values);
        std::vector<std::pair<int, float>> readModule (int module) const;
        juce::File moduleDir (int module) const;

    private:
        void timerCallback() override;
        void layout();
        void swapBays (int a, int b);   // trade the two bays' cards (slot params): the chain plays in the new order
        void putCard (int bay, int module);   // a card into a bay; where it was, the bay's old card goes
        friend class Card;
        static constexpr float kPitch = 223.0f, kTop = 58.0f, kFoot = 568.0f;   // a bay every 223 pt, the plates from 58 down to 558, the footer below them
        static constexpr int kBlendW = 96;   // Blend's width on bay VII's bar
        float bayLeft() const { return ((float) kW - ((float) (visibleBays() - 1) * kPitch + (float) Card::kW)) * 0.5f; }

        SanctumProcessor& proc;
        Look look;
        snc::Dsp::View view {};
        std::vector<std::unique_ptr<Card>> bays;
        std::vector<std::unique_ptr<ModBar>> bars;
        int lastSlots[8] {};
        int first = 0;
        std::unique_ptr<Bar> blend;
        juce::Image cheekTex, railTex;   // made once at the scale the window is drawn at
        float texScale = 0.0f;
        void makeTextures (float scale);
    };

    void sanctumPalette();

    //==========================================================================
    // The window: the family's Rite frame, as Conflagration has it, with the rack in its stage
    class RackEditor : public sk::rite::Editor
    {
    public:
        static constexpr int kDesignW = 1442, kDesignH = 800;   // the stage is 1402 x 608: the rack's own size
        explicit RackEditor (SanctumProcessor& p);
        ~RackEditor() override;
        void resized() override;

    private:
        void tick() override;
        void status (juce::String& s) override;
        void footer (juce::String& left, juce::String& right) override;
        struct Tog { sk::rite::RiteButton* b; int param; };
        SanctumProcessor& typed;
        Window win;
        sk::rite::RiteButton *monB = nullptr, *bypB = nullptr;
        std::vector<Tog> toggles;
    };
}
