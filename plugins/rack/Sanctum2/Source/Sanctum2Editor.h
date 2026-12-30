#pragma once

// Sanctum 2's window (docs/SANCTUM2.md): the chain down the left, a flat panel for each dial in the order the sound meets them, and the
// Movement strip along the foot. Everything is drawn in code; each card keeps the colours, lettering and emblem it had in the first Sanctum.

#include "Sanctum2Movement.h"

namespace snc::ui
{
    // a flat key
    class Key : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Key (std::function<juce::String()> t, std::function<void()> click, std::function<bool()> on = {}) : words (std::move (t)), onClick (std::move (click)), lit (std::move (on)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition()) && onClick) onClick(); repaint(); }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void tick() { const auto t = words(); const bool l = lit && lit(); if (t != last || l != was) { last = t; was = l; repaint(); } }
        bool bare = false;
    private:
        std::function<juce::String()> words; std::function<void()> onClick; std::function<bool()> lit;
        juce::String last; bool was = false;
    };

    // the list at the left: click a line to see its panel, drag it to put the dial somewhere else in the chain
    class Chain : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Chain (Sanctum2Processor& p);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void tick (const Now&, int firstSeen, int lastSeen);
        std::function<void (int)> onLook;
        std::function<void()> onLimit;
    private:
        static constexpr int kStep = 50, kRow = 45;
        void drawRow (juce::Graphics&, int stage, float y, bool lifted);
        int card (int s) const { const auto& q = cardsOf (s); return q[(size_t) juce::jlimit (0, (int) q.size() - 1, juce::roundToInt (proc.getParam (cardParam (s))))]; }
        Sanctum2Processor& proc;
        const Now* now = nullptr;
        int shown[kNumDials] { 0, 1, 2, 3, 4, 5 }, held = -1, seen0 = 0, seen1 = 2;
        float dy = 0.0f;
        bool dragging = false;
        std::array<float, 32> last {};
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
        // the cable from a mover to the knob under the hand
        struct Cable : juce::Component { juce::Point<float> a, b; bool on = false; Cable() { setInterceptsMouseClicks (false, false); } void paint (juce::Graphics& g) override; };
        void frame();
        void place();                           // the panels in the chain's order
        void lookAt (int stage);
        void openMover (int slot);
        void cable (int slot, juce::Point<int> onBar, bool letGo);
        Key* key (juce::Rectangle<int> r, std::function<juce::String()> text, const juce::String& tip, std::function<void()> click, std::function<bool()> lit = {});
        void toggle (int param) { typed.setParamFromUi (param, typed.getParam (param) > 0.5f ? 0.0f : 1.0f); }

        Sanctum2Processor& typed;
        Now now;
        Chain chain;
        juce::Component stack;
        juce::Viewport port;
        std::array<std::unique_ptr<Panel>, kNumDials + 1> panels;
        MoveBar bar;
        MovePane pane;
        Cable wire;
        std::unique_ptr<Knob> output;
        std::vector<std::unique_ptr<Key>> keys;
        int placed[kNumDials] { -1, -1, -1, -1, -1, -1 };
        bool placedLimit = false;
        int listenLeft = 0;
        float inLevel = 0.0f, outLevel = 0.0f, inTop = 0.0f, outTop = 0.0f, glow = 0.2f;
        juce::String presetName, foot;
        juce::Component* chipC = nullptr;
        Knob* aimed = nullptr;
        int pulled = -1; juce::Point<int> pullAt; bool pullUp = false;   // the mover on the cable, the hand, and whether it has been among the panels
    };
}
