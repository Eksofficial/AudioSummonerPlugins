#pragma once
// Impact's window: the front of Cabal. One hit, its four parts and six controls; the full Cabal is one key away (the Workshop).
#include "CabalLook.h"

namespace cnc::ui
{
    std::unique_ptr<juce::Component> makeImpactView (CabalProcessor&, std::function<void()> workshop, std::function<void (bool light)> theme);
}
