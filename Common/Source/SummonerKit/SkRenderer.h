#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// JUCE 8 draws plugin windows with Direct2D on Windows. With a scaled editor (every kit window is one) it leaves stale blocks:
// a black box where a help tip showed, and old text and pictures left under new ones on the cards. The software renderer paints
// the same window correctly, so the kit windows ask for it. Define SK_DIRECT2D=1 to keep Direct2D. On other systems there is only
// one renderer and this does nothing.
//
// 2026-11-21: the standalones' ScaledWindow lagged the whole DAW with it (knobs, windows and the host itself at 5 fps with no CPU load, until the
// plugin window was closed), so ScaledWindow no longer asks for it (SkExtras.h, `softwareRenderer`, default false). The Rite and Cantrip windows
// (SkRite.h, SkCantrip.h) still do and were not reported to lag.
namespace sk
{
    inline void useSoftwareRenderer (juce::Component& c)
    {
#ifndef SK_DIRECT2D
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
