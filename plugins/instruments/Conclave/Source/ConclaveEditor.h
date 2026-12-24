#pragma once
// Conclave: the window. 1280 x 820 at 100 %, 75 to 200 %.
#include "ConclaveLook.h"
namespace cnc::ui
{
    struct Window : juce::Component, juce::FileDragAndDropTarget, private juce::Timer
    {
        explicit Window (ConclaveProcessor&);
        ~Window() override;
        void paint (G&) override; void paintOverChildren (G&) override;
        void go (int page); void tick(); void step (bool back);
        void mouseUp (const juce::MouseEvent&) override; bool keyPressed (const juce::KeyPress&) override;
        bool isInterestedInFileDrag (const juce::StringArray&) override; void filesDropped (const juce::StringArray&, int x, int y) override;
        Host h; std::array<std::unique_ptr<Page>, 6> page; std::unique_ptr<Page> head; std::unique_ptr<juce::Component> picker;
        static constexpr int kW = 1280, kH = 820;
    private:
        void timerCallback() override { tick(); }
        int quietTicks = 0, built = 0; Str lastStatus; std::array<float, 8> met {}; std::array<int, 6> readout {}; bool alarm = false; const Theme* worn; juce::Image old; double oldAt = 0, began = 0, spent = 0; int frames = 0;
    };
    struct Editor : juce::AudioProcessorEditor
    {
        explicit Editor (ConclaveProcessor&); void resized() override; Window& inner() { return *w; }
        void theme (bool light); void rebuild();                                            // light or dark, remembered for every plugin that has a light skin
    private: ConclaveProcessor& pr; std::unique_ptr<Window> w; bool ready = false;
    };
}
