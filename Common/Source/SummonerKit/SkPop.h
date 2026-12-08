#pragma once
// A popover layer: a full-window component holding small panels, one shown at a time. A click outside the shown panel closes it.
// The look is the owner's: set `draw` on the layer (every panel uses it). Used by sk::con::Console (SkConsole.h) and by Prism's own console copy.
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>
#include <vector>

namespace sk::pop
{
    struct Panel : juce::Component
    {
        juce::String title, note;
        std::function<void (juce::Graphics&, juce::Rectangle<float>, const juce::String&, const juce::String&)>* draw = nullptr;
        void paint (juce::Graphics& g) override { if (draw != nullptr && *draw) (*draw) (g, getLocalBounds().toFloat().reduced (1.0f), title, note); }
    };

    struct Layer : juce::Component
    {
        std::function<void (juce::Graphics&, juce::Rectangle<float>, const juce::String&, const juce::String&)> draw;
        std::vector<std::unique_ptr<Panel>> panels;
        Layer() { setInterceptsMouseClicks (true, true); setVisible (false); }
        int add (const juce::String& title, const juce::String& note, juce::Rectangle<int> b)
        {
            auto p = std::make_unique<Panel>(); p->title = title; p->note = note; p->draw = &draw; p->setBounds (b);
            addChildComponent (*p); panels.push_back (std::move (p)); return (int) panels.size() - 1;
        }
        void show (int id, juce::Rectangle<int> whole)
        {
            if (id < 0 || id >= (int) panels.size()) return;
            for (size_t i = 0; i < panels.size(); ++i) panels[i]->setVisible ((int) i == id);
            setBounds (whole); setVisible (true); toFront (false); repaint();
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            for (auto& p : panels) if (p->isVisible() && p->getBounds().contains (e.getPosition())) return;
            setVisible (false);
        }
    };
}
