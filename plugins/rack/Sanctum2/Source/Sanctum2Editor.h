#pragma once

// Sanctum 2's window (docs/SANCTUM2.md): three dials either side of the one card you are looking at. The case, the frames, the dials
// and the keys are Blender renders (art/window.py): the window dark, and the same window with every light on. Code lays the dark one
// down and cuts through to the lit one where something is on: a dial's arc, a slider's line, a key, the chosen dial's frame.

#include "Sanctum2Processor.h"
#include "SkUI.h"
#include "SkRite.h"
#include "SanctumArt.h"
#include "Sanctum2Layout.h"
#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace snc::ui
{
    namespace c
    {
        const juce::Colour ink (0xffeee3d0), dim (0xffa99a84), ember (0xffff7a48), gold (0xffc9a46a), dark (0xff1b130e);
    }
    inline juce::Font serif (float h) { return sk::gm::book (h); }
    inline juce::Font ital (float h) { return sk::gm::italic (h); }

    juce::String formatValue (const sk::ParamInfo& info, float v);
    const juce::Image& asset (const char* name);   // an image from Assets/ (2x), decoded once
    // text sunk into the metal: a dark edge above, a catch of light below
    void inlaid (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Justification j, juce::Colour col, float depth = 1.0f);

    class Card;

    // One control on a card: a rendered knob, selector, slider, toggle or button
    class Part : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Part (Card& card, Sanctum2Processor& p, const art::Ctl& c, int param);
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
        float shownNorm() const;
        juce::Point<float> capAt (float norm) const;
        void set (float plain);
        void gesture (bool begin);
        Card& card;
        Sanctum2Processor& proc;
        juce::RangedAudioParameter* rp = nullptr;
        juce::Image strip, lit;
        int frames = 1, fw = 1, lastFrame = -1;
        float startNorm = 0.0f, startY = 0.0f, startX = 0.0f;
        bool moved = false;
    };

    // The card in the middle
    class Card : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Card (Sanctum2Processor& p);
        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void tick (const snc::Dsp::View& v, int module, float dial, bool playing);   // 30 times a second
        void showValue (Part* p) { if (shown != p) { shown = p; repaint(); } }
        float effective (int param) const { return eff[(size_t) param]; }
        int module() const { return id; }
        static constexpr int kW = 219, kH = 500;
        std::function<void()> onName;

    private:
        void build (int module);
        bool isIn() const;
        float reading (const art::Ctl& c, int i, const snc::Dsp::View& v) const;
        juce::Rectangle<int> meterArea (const art::Ctl& c) const;
        void drawMeter (juce::Graphics&, const art::Ctl& c, size_t i);
        Sanctum2Processor& proc;
        int id = -1, inParam = -1;
        const art::Panel* panel = nullptr;
        juce::Image plate;
        std::vector<std::unique_ptr<Part>> parts;
        std::vector<std::vector<float>> meter;
        std::vector<float> spin;
        std::array<float, kNumParams> eff {};
        float t = 0.0f;
        bool lastIn = true, works = false;
        Part* shown = nullptr;
        juce::Rectangle<int> nameArea { 20, 10, 179, 60 };
    };

    // A place on the window that takes the mouse: a dial, a small slider, a key. The window draws them all.
    class Spot : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        enum Kind { turn, slide, press };
        Spot (Sanctum2Processor& p, Kind k) : proc (p), kind (k) { setMouseCursor (k == press ? juce::MouseCursor::PointingHandCursor : k == turn ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::LeftRightResizeCursor); }
        void setParam (int p);
        bool hitTest (int x, int y) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void mouseEnter (const juce::MouseEvent&) override { over = true; if (onChange) onChange(); }
        void mouseExit (const juce::MouseEvent&) override { over = down = false; if (onChange) onChange(); }
        float norm() const { return rp != nullptr ? rp->getValue() : 0.0f; }
        std::function<void()> onClick, onChange, onGrab;
        std::function<bool()> lit;
        std::function<juce::String()> text;
        float font = 15.0f;
        int param = -1;
        bool over = false, down = false;
    private:
        Sanctum2Processor& proc;
        const Kind kind;
        juce::RangedAudioParameter* rp = nullptr;
        float start = 0.0f;
        bool dragging = false;
    };

    class MainEditor : public sk::rite::Editor
    {
    public:
        explicit MainEditor (Sanctum2Processor& p);
        ~MainEditor() override;
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        struct Clock : juce::Timer { std::function<void()> fn; void timerCallback() override { fn(); } } clock;
        void frame();
        void select (int stage);                 // 0..5 the dials, 6 the limiter
        void stepCard (int d);
        void cardMenu();
        int cardAt (int stage) const { return cardsOf (stage)[(size_t) juce::jlimit (0, (int) cardsOf (stage).size() - 1, juce::roundToInt (typed.getParam (cardParam (stage))))]; }
        void lightUp (juce::Graphics& g, const juce::Path& where, float alpha = 1.0f);
        void drawDial (juce::Graphics& g, int i);
        void drawKey (juce::Graphics& g, const Spot& s);
        void drawStrip (juce::Graphics& g);
        const juce::Image& thumb (int module);
        void refit (float scale);
        Spot* key (juce::Rectangle<int> r, std::function<juce::String()> text, const juce::String& tip, std::function<void()> click, std::function<bool()> lit = {}, float font = 15.0f);
        void toggle (int param) { typed.setParamFromUi (param, typed.getParam (param) > 0.5f ? 0.0f : 1.0f); }

        Sanctum2Processor& typed;
        snc::Dsp::View view {};
        Card card;
        std::array<std::unique_ptr<Spot>, kNumDials> dials, slots, plates;
        std::vector<std::unique_ptr<Spot>> keys;
        std::map<int, juce::Image> thumbs;
        juce::Image base, lit;                   // the two renders at the scale the window is drawn at
        float fitted = 0.0f, glow = 0.35f;
        int stage = 0;
        std::array<float, kNumParams> last {};
        int listenLeft = 0;
        bool wasBypassed = false;
        juce::String presetName;
        juce::Component *chipC = nullptr;
    };
}
