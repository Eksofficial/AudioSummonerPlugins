#pragma once
// The front of Cabal: six instruments, each one sound with four parts and six controls; the full Cabal is one key away (the Workshop).
#include "CabalLook.h"

namespace cnc::ui
{
    std::unique_ptr<juce::Component> makeImpactView (CabalProcessor&, std::function<void()> workshop, std::function<void (bool light)> theme);
}
