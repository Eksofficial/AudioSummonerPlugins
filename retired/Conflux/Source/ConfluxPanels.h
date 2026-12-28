#pragma once

// The four secondary tabs of the Conflux window. Each is a juce::Component the window puts in the content area
// (840 x 500, at 30,76 in a window of 900 x 624, inside a framed plate). The window calls tick() about 30 times a second while the panel
// is visible. Implemented in ConfluxPanels.cpp.

#include "ConfluxProcessor.h"
#include <memory>

namespace cfx
{
    class ConfluxPanel : public juce::Component
    {
    public:
        ~ConfluxPanel() override = default;
        virtual void tick() {}
    };

    std::unique_ptr<ConfluxPanel> makeSigilsPanel   (ConfluxProcessor&);   // SIGILS: eight Sigil cards (target 1..3 + depth, rate, shape, sync, Omen source, Scribe curve), step sequences
    std::unique_ptr<ConfluxPanel> makePerformPanel  (ConfluxProcessor&);   // PERFORM: four macros (with their two targets), the X/Y pad and its five destinations
    std::unique_ptr<ConfluxPanel> makeGrimoirePanel (ConfluxProcessor&);   // GRIMOIRE: every Manifestation: search, categories, favourites, click to load
    std::unique_ptr<ConfluxPanel> makeMasterPanel   (ConfluxProcessor&);   // MASTER: 3-band EQ with a curve, pan, width, Mix / Output / Ceiling, L/R link, Sync To Host, tempo
}
