#pragma once

// The maker's mark, shared by every plugin: the version number, and a link to the website
// that opens when you click "Audio Summoner" or the logo.
//
//   - SK_PLUGIN_VERSION is set by CMake for each plugin from its VERSION file
//     (plugins/<group>/<Plugin>/VERSION); "dev" outside a CMake build.
//   - The editor frames and Grimoire.h call brand::mark() while painting, to say where the logo,
//     the name and the version sit. A brand::Hook (one member in each editor) turns a click on
//     any of those spots into "open the website" and shows a pointing hand over them.
//   - To change the address, change siteUrl() below. It is the only place.

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include "SkMotion.h"

#ifndef SK_PLUGIN_VERSION
 #define SK_PLUGIN_VERSION "dev"
#endif

namespace brand
{
    inline const char* siteUrl() { return "https://audiosummoner.com"; }

    inline juce::String version()      { return SK_PLUGIN_VERSION; }
    inline juce::String versionLabel() { return "v" + version(); }

    // The credit line (Grimoire.h draws it in most plugins): the name, then the version.
    inline juce::String creditText() { return "Made by Audio Summoner, with the help of AI  |  " + versionLabel(); }

    inline void openSite() { juce::URL (siteUrl()).launchInDefaultBrowser(); }

    // Where the clickable bits are, in the editor's own pixels. Set while painting.
    enum Spot { logo = 0, name, versionTag, credit, kSpots };

    inline std::array<juce::Rectangle<float>, kSpots>& spots()
    {
        static std::array<juce::Rectangle<float>, kSpots> s;
        return s;
    }
    inline void mark (Spot s, juce::Rectangle<float> r) { spots()[(size_t) s] = r; }

    // One per editor: `brand::Hook brandHook { *this };`. Listens to the editor itself (not its
    // children), so buttons and knobs are never affected.
    class Hook : public juce::MouseListener
    {
    public:
        explicit Hook (juce::Component& c) : comp (c) { comp.addMouseListener (this, false); }
        ~Hook() override { comp.removeMouseListener (this); }

        void mouseMove (const juce::MouseEvent& e) override { setHand (over (e)); }
        void mouseExit (const juce::MouseEvent&) override { setHand (false); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! over (e) || e.mouseWasDraggedSinceMouseDown()) return;
            if (e.mods.isPopupMenu())
            {
                // right-click: the website, and the one motion setting shared by all the plugins (SkMotion.h)
                juce::PopupMenu m;
                m.addItem (1, "Reduce motion", true, ! sk::motion::on());
                m.addItem (2, "Open the website");
                m.setLookAndFeel (&comp.getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
                m.showMenuAsync (juce::PopupMenu::Options(), [] (int r)
                {
                    if (r == 1) sk::motion::setReduced (sk::motion::on());
                    else if (r == 2) openSite();
                });
                return;
            }
            openSite();
        }

    private:
        bool over (const juce::MouseEvent& e) const
        {
            const auto p = e.getPosition().toFloat();
            for (const auto& r : spots())
                if (! r.isEmpty() && r.contains (p)) return true;
            return false;
        }
        void setHand (bool on)
        {
            if (on != hand)
            {
                hand = on;
                comp.setMouseCursor (on ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
            }
        }

        juce::Component& comp;
        bool hand = false;
    };
}
