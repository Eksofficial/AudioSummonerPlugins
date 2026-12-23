#pragma once

// Colosseum's window: the house editor (sk::ui::Editor) as a wide page, in the colours of arena sand.
//  - Page 1, THE ACTION: who, what and with which weapon along the top; the timeline, one row for each container, with every sound
//    of the next play as a block where it will be heard (a row takes dropped files; a block can be dragged earlier or later);
//    the chosen container's files and controls beside it; the five big controls and the hit frame below.
//  - Page 2, FINISH AND EXPORT.
//  - Always at the foot: Play, Reroll, Stop, the seed, what just happened, Export and the files to drag out.

#include "SkUI.h"
#include "SkRender.h"
#include "ColosseumProcessor.h"
#include "ColosseumRender.h"

namespace col::ui
{
    // what the parts of the window share
    struct Model
    {
        explicit Model (ColosseumProcessor& p) : proc (p) {}
        ColosseumProcessor& proc;
        std::unique_ptr<Plan> plan = std::make_unique<Plan>();
        std::shared_ptr<const Bank> bank;
        Files files;                             // as the window last saw them
        Dsp::View view; bool haveView = false;
        int lane = lWhoosh;                      // the chosen container
        double total = 1.0;                      // the timeline's length in seconds
        bool dragging = false;                   // (the scale stands still while a block is dragged)
        std::function<void (const juce::String&, bool)> say;     // one line for the foot of the window (true: something went wrong)
        std::function<void (int)> choose;
        std::function<void()> refresh;           // the containers changed

        float param (int i) const { return proc.getParam (i); }
        bool on (int i) const { return param (i) > 0.5f; }
        void drop (int l, const juce::StringArray& f);
    };

    struct Out { std::mutex m; juce::StringArray files; juce::String error; std::atomic<double> progress { 0.0 }; std::atomic<int> finished { 0 }; };
}

class ColosseumEditor : public sk::ui::Editor
{
public:
    explicit ColosseumEditor (ColosseumProcessor&);
    ~ColosseumEditor() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void tick() override;
    void update (bool force);
    void undoStep (bool back);
    void startExport();

    ColosseumProcessor& typed;
    col::ui::Model model;
    juce::Component host, strip;
    std::unique_ptr<juce::Component> pageA, pageB, foot;
    std::shared_ptr<col::ui::Out> out = std::make_shared<col::ui::Out>();
    sk::render::Renderer renderer;
    juce::Button* undoBtn = nullptr; juce::Button* redoBtn = nullptr;
    unsigned seenRev = ~0u; double seenSum = -1.0; col::Takes seenTakes; int seenDone = 0; std::uint32_t seenBank = 0;
};
