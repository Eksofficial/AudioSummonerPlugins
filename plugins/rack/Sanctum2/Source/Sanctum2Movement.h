#pragma once

// Sanctum 2: the Movement strip at the foot of the window, and the pane that opens above it for one mover.

#include "Sanctum2Panel.h"

namespace snc::ui
{
    juce::String moverName (const Sanctum2Processor& p, int slot);          // "Wave 1": the first Wave from the left
    juce::String knobName (int param);                                      // "Weight", "Undertow Tune"
    int freeMover (const Sanctum2Processor& p);                             // the first empty one, or -1
    void makeMover (Sanctum2Processor& p, int slot, int kind);              // empty again when kind is kNothing
    bool isOn (const Sanctum2Processor& p, int slot, int param);
    bool connect (Sanctum2Processor& p, int slot, int param);               // false: its four places are taken
    void disconnect (Sanctum2Processor& p, int slot, int param);
    void moverCurve (juce::Path& path, const float* set, int slot, juce::Rectangle<float> r, const std::vector<float>& follow);

    class MoveBar : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit MoveBar (Sanctum2Processor& p);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override { hot = -1; repaint(); }
        void tick (const Now&);
        std::function<void (int)> onOpen;
        std::function<void (int, juce::Point<int>, bool)> onCable;     // the slot, the hand (on this strip), and whether it has let go
        int open = -1;
        juce::Rectangle<int> box (int i) const { return { 164 + i * 150, 6, 142, 50 }; }
        const std::vector<float>& follow (int i) const { return past[(size_t) i]; }
    private:
        int at (juce::Point<int> q) const { for (int i = 0; i < kMovers; ++i) if (box (i).contains (q)) return i; return -1; }
        Sanctum2Processor& proc;
        std::array<std::vector<float>, kMovers> past;
        const Now* now = nullptr;
        int held = -1, hot = -1, kinds[kMovers] {};
        bool pulling = false;
    };

    class MovePane : public juce::Component
    {
    public:
        MovePane (Sanctum2Processor& p, const MoveBar& b);
        void show (int slot);                                          // -1 closes it
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void tick (const Now&);
        std::function<void()> onClose;
        int slot = -1;
    private:
        void build();
        int kind() const { return juce::roundToInt (proc.getParam (moveParam (slot, mvKind))); }
        void draw (juce::Point<float>);
        juce::Rectangle<int> kindR (int k) const { return { 20 + 84 * (k - 1), 14, 78, 30 }; }
        juce::Rectangle<int> routeR (int r) const { return { 690, 52 + 41 * r, 396, 36 }; }
        juce::Rectangle<int> slideR (int r) const { return routeR (r).withTrimmedLeft (176).withTrimmedRight (88); }
        const juce::Rectangle<int> screen { 20, 54, 356, 158 }, closeR { 1062, 12, 28, 28 }, clearR { 270, 14, 78, 30 }, stepsR { 0, 0, 0, 0 };
        Sanctum2Processor& proc;
        const MoveBar& bar;
        std::vector<std::unique_ptr<Knob>> knobs;
        int built = -1, dragRoute = -1, lastPt = -1;
        bool drawing = false;
        const Now* now = nullptr;
        juce::RangedAudioParameter* held = nullptr;
        std::vector<juce::AudioProcessorParameter*> touched;
    };
}
