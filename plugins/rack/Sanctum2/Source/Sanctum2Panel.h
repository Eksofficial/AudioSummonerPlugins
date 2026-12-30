#pragma once

// Sanctum 2: one dial's panel. Its card's emblem, picture and controls at the left, what it does to the sound in the middle, the dial at the right.

#include "Sanctum2Look.h"
#include "Sanctum2Layout.h"
#include <array>
#include <functional>
#include <memory>

namespace snc::ui
{
    // what every part of the window reads, worked out once a frame
    struct Now
    {
        snc::Dsp::View view {};
        std::array<float, kNumParams> set {}, moved {};   // as set, and with the movers' push
        bool moving = false, sound = false;
        float t = 0.0f;
        int order[kNumDials] { 0, 1, 2, 3, 4, 5 };
    };

    // a knob, a chooser, a switch, a fader or the big dial
    class Knob : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        enum Kind { dial, turn, choose, flip, fader };
        Knob (Sanctum2Processor& p, int param, const Look& l, juce::String name, float radius, bool tall = false);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
        void show (float hand, float live, bool isMoved);   // where it stands, and where the movers have it now
        int param() const { return index; }
        bool canMove() const { return movable (index); }
        void target (bool on) { if (on != aimed) { aimed = on; repaint(); } }
        std::function<void (juce::PopupMenu&)> onMenu;        // the movers' lines of the right-click menu
        std::function<void (int)> onMenuPick;
        juce::Colour ground { juce::Colours::transparentBlack };
        bool words = false;          // a chooser with its names around it
        bool plainCaption = false;
        bool shoe = false;           // Brand's drive: a horseshoe
    private:
        float n (float v) const { return mv::toNorm (info, juce::jlimit (info.lo, info.hi, v)); }
        bool words_around() const { return words; }
        void drawTurn (juce::Graphics&, juce::Point<float> c, float r, bool ring);
        Sanctum2Processor& proc;
        const int index;
        const sk::ParamInfo& info;
        const Look& lk;
        const juce::String name;
        const float rad;
        const bool isTall;
        Kind kind;
        juce::RangedAudioParameter* rp = nullptr;
        float hand = 0.0f, live = 0.0f, start = 0.0f;
        bool isMoved = false, dragging = false, didDrag = false, over = false, aimed = false;
    };

    // a card's own picture: a gauge, candles, an anvil...
    class Hero : public juce::Component
    {
    public:
        Hero (int module) : id (module), lk (look (module)) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics&) override;
        void tick (const Now&, int stage, const float* eff);
    private:
        const int id;
        const Look& lk;
        float m[4] {}, cut[an::Absolve::NB] {}, t = 0.0f, spin = 0.0f, amount = 0.0f, reach = 0.0f;
    };

    // what the panel does to the sound: a spectrum (Weight, Bite), a wave up close (Dirt) or the last seconds (the rest)
    class Picture : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Picture (Sanctum2Processor& p, int stage, int module);
        void paint (juce::Graphics&) override;
        void tick (const Now&, const float* eff);
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
    private:
        static constexpr int kPts = 150;
        void spectrum (const float* x, double rate, std::array<float, kPts>& out);
        float xOf (float hz) const;
        float hzAt (float x) const;
        juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (10.0f, 8.0f); }
        Sanctum2Processor& proc;
        const int stage, module;
        const Look& lk;
        std::array<float, kPts> a {}, b {};
        std::vector<float> w0, w1;               // the wave, in and out
        std::vector<int> grips;                  // the frequencies you can take hold of here
        std::vector<float> at;
        int held = -1;
        float dialStart = 0.0f;
        bool quiet = true;
        int still = 0;
    };

    class Panel : public juce::Component
    {
    public:
        Panel (Sanctum2Processor& p, int stage);   // 0..5 a dial, 6 the limiter
        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void tick (const Now&);
        Knob* knobAt (juce::Point<int> inPanel);
        void eachKnob (const std::function<void (Knob&)>& f) { for (auto& k : knobs) f (*k); if (big) f (*big); }
        void cardMenu();
        const int stage;
        std::function<void (juce::PopupMenu&, int)> onKnobMenu;
        std::function<void (int, int)> onKnobPick;
    private:
        void build (int module);
        void step (int d);
        int cardNow() const;
        Sanctum2Processor& proc;
        int id = -1;
        std::vector<std::unique_ptr<Knob>> knobs;
        std::unique_ptr<Knob> big;
        std::unique_ptr<Hero> hero;
        std::unique_ptr<Picture> picture;
        std::array<float, kNumParams> eff {}, effMoved {};
        bool in = true;
        const juce::Rectangle<int> nameR { 14, 10, 296, 58 }, onR { 322, 20, 40, 32 }, lR { 372, 18, 32, 34 }, rR { 406, 18, 32, 34 }, confessR { 252, 18, 70, 34 };
    };
}
