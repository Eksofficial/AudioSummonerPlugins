#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// JUCE 8 draws plugin windows with Direct2D on Windows. With a scaled editor (every kit window is one) it leaves stale blocks:
// a black box where a help tip showed, and old text and pictures left under new ones on the cards. The software renderer paints
// the same window correctly, so the kit windows ask for it. Define SK_DIRECT2D=1 to keep Direct2D. On other systems there is only
// one renderer and this does nothing.
namespace sk
{
    inline void useSoftwareRenderer (juce::Component& c)
    {
#if defined (SK_SOFTWARE_RENDERER) && ! defined (SK_DIRECT2D)
        if (auto* peer = c.getPeer())
        {
            const int sw = peer->getAvailableRenderingEngines().indexOf ("Software Renderer");
            if (sw >= 0 && peer->getCurrentRenderingEngine() != sw) peer->setCurrentRenderingEngine (sw);
        }
#else
        juce::ignoreUnused (c);
#endif
    }
}
