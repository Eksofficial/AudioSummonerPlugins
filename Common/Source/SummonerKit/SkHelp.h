#pragma once

// Hover help on demand, shared by every Audio Summoner plugin.
//
// Tooltips stay hidden until you click the little "?" next to the presets.
// The choice is remembered for all Audio Summoner plugins on this computer
// (%APPDATA%\Audio Summoner\Settings.xml, or Application Support on macOS).
//
//   sk::help::TooltipWindow tooltips { this, 650 };   // instead of juce::TooltipWindow
//   sk::help::Button helpButton;                      // put it next to the preset bar
//
// Every tip is drawn as a "Matched" card (2026-12-14): the window's own colours, an
// engraved heading over Spectral text, a thin accent edge, a small pointer toward the
// mouse, beside the pointer so the control stays in view, and a background that lets
// a little of the window show through (kTipAlpha). A tip "Name\nWhat it does" shows
// Name as the heading; kit controls also give their parameter's name (setTipTitle).
// Colours, first found: the tip window's palette function, the hovered control's
// TooltipWindow colours, the window's "?" button, a house default.

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "../Grimoire.h"

namespace sk::help
{
    inline juce::File settingsFile()
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        dir = dir.getChildFile ("Application Support");
       #endif
        return dir.getChildFile ("Audio Summoner").getChildFile ("Settings.xml");
    }

    // The shared on/off state. Open windows of this plugin follow each other;
    // other plugins pick the choice up the next time their window opens.
    struct State : juce::ChangeBroadcaster
    {
        bool on = false;

        static State& get() { static State s; return s; }

        void reload()
        {
            bool v = false;
            if (auto xml = juce::XmlDocument::parse (settingsFile()))
                v = xml->getBoolAttribute ("hoverHelp", false);
            if (v != on) { on = v; sendChangeMessage(); }
        }

        void set (bool v)
        {
            if (v == on) return;
            on = v;
            auto f = settingsFile();
            std::unique_ptr<juce::XmlElement> xml (juce::XmlDocument::parse (f));
            if (xml == nullptr) xml = std::make_unique<juce::XmlElement> ("AudioSummoner");
            xml->setAttribute ("hoverHelp", v);
            f.getParentDirectory().createDirectory();
            xml->writeTo (f);
            sendChangeMessage();
        }
    };

    inline bool enabled() { return State::get().on; }

    //==========================================================================
    // The "?" switch.
    class Button : public juce::Button, private juce::ChangeListener
    {
    public:
        // Colours come from the plugin's own palette (asked at paint time, so
        // they follow the style switch).
        std::function<juce::Colour()> accent = [] { return juce::Colour (0xffd9622e); };
        std::function<juce::Colour()> ink    = [] { return juce::Colour (0xffe8dfcd); };
        std::function<juce::Colour()> edge   = [] { return juce::Colour (0xff3a2a26); };
        std::function<juce::Colour()> fill   = [] { return juce::Colour (0xff120d0f); };

        Button() : juce::Button ("Help")
        {
            State::get().reload();
            State::get().addChangeListener (this);
            onClick = [] { State::get().set (! State::get().on); };
            refresh();
        }
        ~Button() override { State::get().removeChangeListener (this); }

        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const bool on = enabled();
            const float d = (float) juce::jmin (getWidth(), getHeight()) - 2.0f;
            const auto r = juce::Rectangle<float> (d, d).withCentre (getLocalBounds().toFloat().getCentre());
           #ifdef SK_GRIMOIRE_HAND
            // a cut-corner key, as the rest of the window's (SkGrimoireHand.h)
            juce::Path p;
            const float k = 6.0f;
            p.startNewSubPath (r.getX() + k, r.getY()); p.lineTo (r.getRight() - k, r.getY()); p.lineTo (r.getRight(), r.getY() + k);
            p.lineTo (r.getRight(), r.getBottom() - k); p.lineTo (r.getRight() - k, r.getBottom()); p.lineTo (r.getX() + k, r.getBottom());
            p.lineTo (r.getX(), r.getBottom() - k); p.lineTo (r.getX(), r.getY() + k); p.closeSubPath();
            g.setColour (on ? accent() : (down ? accent().withAlpha (0.3f) : fill()));
            g.fillPath (p);
            g.setColour (over || on ? accent() : accent().withAlpha (0.6f));
            g.strokePath (p, juce::PathStrokeType (1.0f));
            g.setColour (on ? fill() : ink());
            g.setFont (grimoire::display (d * 0.66f));
           #else
            g.setColour (on ? accent() : (down ? accent().withAlpha (0.3f) : fill()));
            g.fillEllipse (r);
            g.setColour (on ? accent() : (over ? accent() : edge()));
            g.drawEllipse (r, 1.2f);
            g.setColour (on ? fill() : (over ? ink() : ink().withAlpha (0.75f)));
            g.setFont (juce::Font (juce::FontOptions (d * 0.66f, juce::Font::bold)));
           #endif
            g.drawText ("?", r.translated (0.0f, 0.5f), juce::Justification::centred, false);
        }

    private:
        void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }

        void refresh()
        {
            setTooltip (enabled() ? "Help is on: hover over anything to see what it does. Click to hide the tips."
                                  : "Help: click, then hover over anything to see what it does.");
            repaint();
        }
    };

    //==========================================================================
    // The tip card.
    inline constexpr float kTipAlpha = 0.90f;   // how solid the card's background is (Kristoff, 2026-12-14: 90 %)

    // A control's own heading for its tip (the parameter's name); kept as a property, so the tip text is unchanged.
    inline void setTipTitle (juce::Component& c, const juce::String& title) { c.getProperties().set ("skTipTitle", title); }

    struct TipPalette { juce::Colour panel, ink, accent; };

    // For a tip with no heading of its own: finds the parameter whose help the tip starts with (SkTipTitles.h fills it in).
    inline std::function<juce::String (juce::Component&, const juce::String&)>& tipTitleFinder()
    {
        static std::function<juce::String (juce::Component&, const juce::String&)> f;
        return f;
    }

    class StyledTipWindow : public juce::TooltipWindow
    {
    public:
        // Optional: the window's own tip colours (asked each time a tip opens, so it follows a skin switch).
        std::function<TipPalette()> palette;

        StyledTipWindow (juce::Component*, int delayMs) : juce::TooltipWindow (nullptr, delayMs)   // a window of its own, not a child of the (scaled) editor: as a child it was drawn under or over its neighbours and left blocks
        {
            setOpaque (false);   // the card is rounded and a little see-through
            setLookAndFeel (&look);
            live().add (this);
        }
        ~StyledTipWindow() override { live().removeFirstMatchingValue (this); setLookAndFeel (nullptr); }

        // The open tip windows (for the screenshot tool, which draws a tip without a mouse).
        static juce::Array<StyledTipWindow*>& live() { static juce::Array<StyledTipWindow*> a; return a; }

        juce::String getTipFor (juce::Component& c) override
        {
            if (! shows (c)) return {};
            auto tip = juce::TooltipWindow::getTipFor (c);
            if (tip.isNotEmpty() && (&c != preparedFor.getComponent() || tip != preparedTip))   // asked every 123 ms while the mouse rests: look up once
                prepareFor (c, tip);
            return tip;
        }

        // Takes the colours and the heading from the control the tip is for (also used by the screenshot tool).
        void prepareFor (juce::Component& c, const juce::String& tip)
        {
            look.pal = paletteFor (c);
            look.title = titleFor (c);
            if (look.title.isEmpty() && tipTitleFinder()) look.title = tipTitleFinder() (c, tip);
            preparedFor = &c; preparedTip = tip;
        }

        // The OS shadow is a rectangle round the whole (transparent) window: the card draws its own.
        void addToDesktop (int flags, void* native = nullptr) override
        {
            juce::TooltipWindow::addToDesktop (flags & ~juce::ComponentPeer::windowHasDropShadow, native);
        }

    protected:
        virtual bool shows (juce::Component&) { return true; }

    private:
        static bool sameColour (juce::Colour a, juce::Colour b) { return a.getARGB() == b.getARGB(); }

        static const juce::LookAndFeel_V4& stock() { static const juce::LookAndFeel_V4 l; return l; }

        TipPalette paletteFor (juce::Component& c) const
        {
            if (palette) return palette();
            const auto bg = c.findColour (juce::TooltipWindow::backgroundColourId), ink = c.findColour (juce::TooltipWindow::textColourId),
                       edge = c.findColour (juce::TooltipWindow::outlineColourId);
            const auto& v4 = stock();
            if (! sameColour (bg, v4.findColour (juce::TooltipWindow::backgroundColourId)) || ! sameColour (ink, v4.findColour (juce::TooltipWindow::textColourId)))
                return { bg.withAlpha (1.0f), ink.withAlpha (1.0f), edge.isTransparent() ? ink : edge.withAlpha (1.0f) };
            if (auto* top = c.getTopLevelComponent())
                if (auto* b = findHelpButton (*top))
                    return { b->fill(), b->ink(), b->accent() };
            return { juce::Colour (0xff17120f), juce::Colour (0xffe8dfcd), juce::Colour (0xffd9622e) };
        }

        static juce::String titleFor (juce::Component& c)
        {
            for (auto* p = &c; p != nullptr; p = p->getParentComponent())
            {
                if (p->getProperties().contains ("skTipTitle")) return p->getProperties()["skTipTitle"].toString();
                if (p != &c && dynamic_cast<juce::TooltipClient*> (p) != nullptr
                     && dynamic_cast<juce::TooltipClient*> (p)->getTooltip().isNotEmpty()) break;   // a parent with a tip of its own is another control
            }
            return {};
        }

        static Button* findHelpButton (juce::Component& root)
        {
            if (auto* b = dynamic_cast<Button*> (&root)) return b;
            for (auto* ch : root.getChildren())
                if (auto* b = findHelpButton (*ch)) return b;
            return nullptr;
        }

        //----------------------------------------------------------------------
        struct Look : juce::LookAndFeel_V4
        {
            TipPalette pal;
            juce::String title;

            static constexpr float pad = 11.0f, notch = 6.0f, radius = 6.0f, margin = 18.0f, maxW = 250.0f;

            // laid out by getTooltipBounds, drawn by drawTooltip
            juce::String laidFor;
            juce::TextLayout head, body;
            juce::Rectangle<float> card;          // in the window
            juce::Point<float> mouse;             // in the window
            juce::Image halo;

            static juce::Font headFont() { return grimoire::display (17.5f / sk::kTextScale); }
            static juce::Font bodyFont() { return grimoire::body (16.0f / sk::kTextScale); }

            void split (const juce::String& tip, juce::String& t, juce::String& b) const
            {
                t = title; b = tip.trim();
                const int nl = b.indexOfChar ('\n');
                if (nl > 0 && nl <= 48 && ! b.substring (0, nl).containsChar ('.'))   // "Name\nWhat it does"
                {
                    if (t.isEmpty()) t = b.substring (0, nl).trim();
                    if (t == b.substring (0, nl).trim()) b = b.substring (nl + 1).trim();
                }
                if (t.isNotEmpty() && b.startsWithIgnoreCase (t)) b = b.substring (t.length()).trimStart().trimCharactersAtStart (":").trimStart();   // "Gain: Gain is..."
                const auto first = t.upToFirstOccurrenceOf (" ", false, false);
                if (first.isNotEmpty() && b.startsWith (first + ": "))   // "Litany: the low shelf" under "Litany Low Gain"
                    b = b.substring (first.length() + 2);
                if (b.isNotEmpty()) b = b.substring (0, 1).toUpperCase() + b.substring (1);
            }

            void layout (const juce::String& tip)
            {
                juce::String t, b; split (tip, t, b);
                juce::AttributedString bs; bs.append (b, bodyFont(), pal.ink); bs.setJustification (juce::Justification::topLeft);
                body.createLayoutWithBalancedLineLengths (bs, maxW);
                head = {};
                if (t.isNotEmpty())
                {
                    juce::AttributedString ts; ts.append (t, headFont().withExtraKerningFactor (0.04f), pal.accent); ts.setJustification (juce::Justification::topLeft);
                    head.createLayout (ts, 1000.0f);
                }
                laidFor = tip; halo = {};
            }

            juce::Rectangle<float> contentSize() const
            {
                float w = body.getWidth(), h = body.getHeight();
                if (head.getNumLines() > 0) { w = juce::jmax (w, head.getWidth()); h += head.getHeight() + 5.0f; }
                return { std::ceil (w), std::ceil (h) };
            }

            juce::Rectangle<int> getTooltipBounds (const juce::String& tip, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override
            {
                layout (tip);
                const auto s = contentSize();
                const auto m = screenPos.toFloat();
                const auto area = parentArea.toFloat();
                auto r = juce::Rectangle<float> (s.getWidth() + 2 * pad, s.getHeight() + 2 * (pad - 2));
                r.setPosition (m.x + 22.0f + notch, m.y - 16.0f);   // beside the pointer, so the control and its name stay in view
                if (r.getRight() > area.getRight() - 4) r.setX (m.x - 14.0f - notch - r.getWidth());
                if (r.getBottom() > area.getBottom() - 4) r.setY (area.getBottom() - 4 - r.getHeight());
                if (r.getY() < area.getY() + 4) r.setY (area.getY() + 4);
                if (r.getX() < area.getX() + 4) r.setX (area.getX() + 4);
                const auto win = r.expanded (margin).getSmallestIntegerContainer();
                card = r - win.getPosition().toFloat();
                mouse = m - win.getPosition().toFloat();
                return win;
            }

            juce::Path shape() const
            {
                juce::Path p; p.addRoundedRectangle (card, radius);
                const bool left = mouse.x < card.getX(), right = mouse.x > card.getRight();
                if (left || right)
                {
                    const float ny = juce::jlimit (card.getY() + radius + notch, card.getBottom() - radius - notch, mouse.y + 4.0f);
                    juce::Path n;
                    if (left) { n.startNewSubPath (card.getX() + 0.5f, ny - notch); n.lineTo (card.getX() - notch, ny); n.lineTo (card.getX() + 0.5f, ny + notch); }
                    else      { n.startNewSubPath (card.getRight() - 0.5f, ny - notch); n.lineTo (card.getRight() + notch, ny); n.lineTo (card.getRight() - 0.5f, ny + notch); }
                    n.closeSubPath(); p.addPath (n);
                }
                return p;
            }

            void drawContent (juce::Graphics& g, juce::Point<float> at)
            {
                float y = at.y;
                if (head.getNumLines() > 0)
                {
                    head.draw (g, { at.x, y, head.getWidth() + 2, head.getHeight() });
                    y += head.getHeight() + 5.0f;
                }
                body.draw (g, { at.x, y, body.getWidth() + 2, body.getHeight() });
            }

            void drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height) override
            {
                if (text != laidFor || card.isEmpty())   // shown some other way: lay it out in the middle
                {
                    layout (text);
                    const auto s = contentSize();
                    card = juce::Rectangle<float> (s.getWidth() + 2 * pad, s.getHeight() + 2 * (pad - 2)).withCentre ({ width * 0.5f, height * 0.5f });
                    mouse = card.getCentre();
                }
                const auto path = shape();
                {   // a soft shadow round the edge only (none under the glass)
                    juce::Graphics::ScopedSaveState ss (g);
                    juce::Path outside; outside.addRectangle (card.expanded (margin)); outside.addPath (path); outside.setUsingNonZeroWinding (false);
                    g.reduceClipRegion (outside);
                    juce::DropShadow (juce::Colours::black.withAlpha (0.45f), 14, { 0, 4 }).drawForPath (g, path);
                }
                g.setColour (pal.panel.withAlpha (kTipAlpha));
                g.fillPath (path);
                {   // a faint lift along the top, so the glass reads as a surface
                    juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (path);
                    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.06f), card.getX(), card.getY(),
                                                             juce::Colours::transparentWhite, card.getX(), card.getY() + 18.0f, false));
                    g.fillRect (card.withHeight (18.0f));
                }
                g.setColour (pal.accent.withAlpha (0.55f));
                g.strokePath (path, juce::PathStrokeType (1.0f));

                const auto at = juce::Point<float> (card.getX() + pad, card.getY() + pad - 2);
                if (halo.isNull())
                {   // a soft halo in the panel colour under the words keeps them readable over a busy window
                    halo = juce::Image (juce::Image::ARGB, (int) card.getWidth() + 20, (int) card.getHeight() + 20, true);
                    juce::Graphics hg (halo);
                    Look ghost; ghost.pal = { pal.panel, pal.panel, pal.panel }; ghost.title = title; ghost.layout (laidFor);
                    ghost.drawContent (hg, { 10.0f + pad, 10.0f + pad - 2 });
                    juce::ImageConvolutionKernel k (7); k.createGaussianBlur (2.2f);
                    k.applyToImage (halo, halo, halo.getBounds());
                }
                g.setOpacity (0.8f);
                g.drawImageAt (halo, (int) card.getX() - 10, (int) card.getY() - 10);
                g.setOpacity (1.0f);
                drawContent (g, at);
            }
        };

        Look look;
        juce::Component::SafePointer<juce::Component> preparedFor;
        juce::String preparedTip;
    };

    //==========================================================================
    // A tooltip window that stays quiet while help is off (except for the "?"
    // itself, so you can find out what it does).
    class TooltipWindow : public StyledTipWindow
    {
    public:
        TooltipWindow (juce::Component* c, int delayMs) : StyledTipWindow (c, delayMs) {}

    protected:
        bool shows (juce::Component& c) override
        {
            return enabled() || dynamic_cast<Button*> (&c) != nullptr || (bool) c.getProperties()["skAlwaysTip"];
        }
    };
}
