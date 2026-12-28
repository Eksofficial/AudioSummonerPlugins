#pragma once

// Two small controls for Rite windows (opt-in; Caltrop, Springald, Deadfall and Testudo use them):
//  - Pick: a choice as a list button. Its name, the choice in use and an arrow; a click opens the whole list with a tick at that choice, the mouse
//    wheel steps through it, Alt-click or a double-click goes back to the first set choice.
//  - Bar: a value as a slim bar: name, value and a line that fills. Drag along it, wheel, double-click for the default.
// Both wrap every change in a host gesture and follow automation (poll() from the window's tick).

#include "SkRite.h"

namespace sk::rite
{
    // a list at a component that is not a Pick (a kit button in the drawer)
    inline void openList (juce::Component& at, const juce::StringArray& items, int now, std::function<void (int)> chosen)
    {
        juce::PopupMenu m; for (int i = 0; i < items.size(); ++i) m.addItem (i + 1, items[i], true, i == now);
        m.setLookAndFeel (&at.getLookAndFeel());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&at).withMinimumWidth (at.getWidth()).withStandardItemHeight (24),
                         [safe = juce::Component::SafePointer<juce::Component> (&at), chosen] (int r) { if (safe != nullptr && r > 0) chosen (r - 1); });
    }

    class Pick : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        // group: a title above choice i, or empty. show: another text for the button than the list has
        Pick (SkProcessorBase& p, int param, juce::String title) : proc (p), index (param), name (std::move (title)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); setRepaintsOnMouseActivity (true); }
        // a list that is no parameter: the choices, what is chosen, and what a choice does
        Pick (SkProcessorBase& p, juce::String title, juce::StringArray choices, std::function<int()> now, std::function<void (int)> choose)
            : proc (p), index (-1), name (std::move (title)), list (std::move (choices)), get (std::move (now)), put (std::move (choose)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); setRepaintsOnMouseActivity (true); }

        std::function<void()> onPick;                              // after a choice made by hand
        std::function<float (int)> read; std::function<void (int, float)> write;   // opt-in: a value that is no parameter (see Node in SkRite.h)
        void retarget (std::function<float (int)> r, std::function<void (int, float)> w) { read = std::move (r); write = std::move (w); seen = -1; repaint(); }
        std::function<juce::String (int)> group, show;
        std::function<bool (int)> usable;                          // greyed in the list when it says no
        std::function<bool (int)> wheelStops;                      // where the wheel may stop (all, when empty)
        std::function<void()> opener;                              // opens something else than the list (the pictures of SkRiteSource.h)
        std::function<void (juce::Graphics&, int, juce::Rectangle<float>, juce::Colour, juce::Colour)> picture;   // a picture of the choice, left of the words
        bool lit = false;                                          // the line round it in the accent while the choice is not the first one

        int count() const { return index >= 0 ? proc.info (index).numChoices : list.size(); }
        juce::String text (int i) const { return index >= 0 ? juce::String (proc.info (index).choices[i]) : list[i]; }
        int value() const { return juce::jlimit (0, juce::jmax (0, count() - 1), index >= 0 ? juce::roundToInt (read ? read (index) : proc.getParam (index)) : get()); }
        void choose (int i) { i = juce::jlimit (0, count() - 1, i); if (write && index >= 0) write (index, (float) i); else if (index >= 0) proc.setParamFromUi (index, (float) i); else put (i); repaint(); if (onPick) onPick(); }
        void poll() { const int v = value(); if (v != seen) { seen = v; repaint(); } }
        void open()
        {
            if (opener) { opener(); return; }
            juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); const int now = value(), n = count();
            for (int i = 0; i < n; ++i) { if (group) { const auto t = group (i); if (t.isNotEmpty()) m.addSectionHeader (t); } m.addItem (i + 1, text (i), ! usable || usable (i), i == now); }
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()).withStandardItemHeight (24).withMaximumNumColumns (n > 24 ? 3 : 1).withItemThatMustBeVisible (now + 1),
                             [safe = juce::Component::SafePointer<Pick> (this)] (int r) { if (safe != nullptr && r > 0) safe->choose (r - 1); });
        }

       #ifdef SK_GRIMOIRE
        // tall: a panel with its name in gold at the left and the choice large at the right; low: a key with "name . choice"
        void paintGrimoire (juce::Graphics& g)
        {
            const auto& P = pal(); const auto b = getLocalBounds().toFloat().reduced (1.5f).withTrimmedBottom (1.0f);
            const bool over = isMouseOver() && isEnabled(), on = lit && value() > 0; const float a = isEnabled() ? 1.0f : 0.42f;
            const int v = value(); const auto s = show ? show (v) : text (v);
            if (b.getHeight() >= 30.0f)
            {
                sk::gm::panel (g, b, 7.0f, juce::Colour (sk::gm::theme().panel), over ? 0.95f : 0.62f * a, 0.22f * a, on ? P.accent : juce::Colour(), false);
                if (picture)
                {   // the picture at the left, the name small over the choice
                    picture (g, v, b.withWidth (b.getHeight()).reduced (3.5f).translated (3.0f, 0.0f), P.ink.withMultipliedAlpha (a), P.accent.withMultipliedAlpha (a));
                    const auto w = b.withTrimmedLeft (b.getHeight() + 4.0f).withTrimmedRight (6.0f);
                    g.setColour (sk::gm::gold (a)); g.setFont (sk::gm::book (9.0f).withExtraKerningFactor (0.1f));
                    g.drawText (name.toUpperCase(), w.withHeight (10.0f).translated (0.0f, 3.0f), juce::Justification::centredLeft, false);
                    g.setColour (P.ink.withMultipliedAlpha (a)); g.setFont (sk::gm::book (15.0f));
                    g.drawFittedText (s, w.withTrimmedTop (11.0f).withTrimmedBottom (1.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.6f);
                    return;
                }
                auto t = b.reduced (10.0f, 0.0f);
                g.setFont (sk::gm::book (10.0f).withExtraKerningFactor (0.1f));
                const float nw = name.isEmpty() ? 0.0f : juce::jmin (t.getWidth() * 0.45f, juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), name.toUpperCase()) + 4.0f);
                g.setColour (sk::gm::gold (a));
                if (nw > 0.0f) g.drawText (name.toUpperCase(), t.withWidth (nw), juce::Justification::centredLeft, false);
                g.setColour (P.ink.withMultipliedAlpha (a)); g.setFont (sk::gm::book (16.5f));
                g.drawFittedText (s, t.withTrimmedLeft (nw + 3.0f).toNearestInt(), name.isEmpty() ? juce::Justification::centred : juce::Justification::centredRight, 1, 0.6f);
            }
            else
            {
                sk::gm::key (g, b, false, over, false, a);
                if (on) { g.setColour (P.accent.withAlpha (0.85f * a)); g.strokePath (sk::gm::cut (b.reduced (2.2f), 5.0f), juce::PathStrokeType (1.2f)); }
                const juce::String word = name.isEmpty() ? s : name + "  " + juce::String::charToString ((juce::juce_wchar) 0xb7) + "  " + s;
                g.setColour (P.ink.withMultipliedAlpha (a)); g.setFont (sk::gm::book (12.5f));
                g.drawFittedText (word, b.reduced (5.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
            }
        }
       #endif

        void paint (juce::Graphics& g) override
        {
           #ifdef SK_GRIMOIRE
            paintGrimoire (g);
            return;
           #endif
            const auto& P = pal(); const auto b = getLocalBounds().toFloat().reduced (1.5f); const bool over = isMouseOver() && isEnabled(), on = lit && value() > 0; const float dim = isEnabled() ? 1.0f : 0.4f;
            g.setColour (on ? P.accent.withAlpha (0.2f * dim) : P.bg.withAlpha (0.9f)); g.fillRoundedRectangle (b, 4.0f);
            g.setColour ((on || over ? P.accent : P.line).withMultipliedAlpha (dim)); g.drawRoundedRectangle (b, 4.0f, on ? 1.8f : 1.2f);
            if (over) glow (g, b.getCentre(), b.getWidth() * 0.55f, P.glow, 0.06f);
            auto t = b.reduced (9.0f, 0.0f).withTrimmedRight (11.0f); const int v = value(); if (picture) { picture (g, v, b.withWidth (b.getHeight()).reduced (4.0f).translated (3.0f, 0.0f), P.ink.withMultipliedAlpha (dim), P.accent.withMultipliedAlpha (dim)); t = t.withTrimmedLeft (b.getHeight() - 4.0f); }
            const auto s = show ? show (v) : text (v);
            if (b.getHeight() >= 31.0f)
            {
                g.setColour (P.dim.withMultipliedAlpha (dim)); g.setFont (cinzel (8.5f).withExtraKerningFactor (0.14f)); g.drawFittedText (name.toUpperCase(), t.withHeight (b.getHeight() * 0.42f).translated (0.0f, 2.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
                g.setColour (P.ink.withMultipliedAlpha (dim)); g.setFont (cinzel (12.5f).withExtraKerningFactor (0.05f)); g.drawFittedText (s, t.withTrimmedTop (b.getHeight() * 0.38f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
            }
            else
            {
                const auto f = cinzel (10.5f).withExtraKerningFactor (0.08f); g.setFont (f); const float w = juce::jmin (t.getWidth() * 0.55f, f.getStringWidthFloat (name.toUpperCase()) + 8.0f);
                g.setColour (P.dim.withMultipliedAlpha (dim)); g.drawFittedText (name.toUpperCase(), t.withWidth (w).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
                g.setColour (P.ink.withMultipliedAlpha (dim)); g.drawFittedText (s, t.withTrimmedLeft (w).toNearestInt(), juce::Justification::centredRight, 1, 0.75f);
            }
            const float x = b.getRight() - 12.0f, y = b.getCentreY() - 1.5f; juce::Path a; a.startNewSubPath (x - 3.5f, y); a.lineTo (x, y + 3.5f); a.lineTo (x + 3.5f, y);
            g.setColour ((over ? P.accent : P.dim).withMultipliedAlpha (dim)); g.strokePath (a, juce::PathStrokeType (1.4f));
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! isEnabled() || ! getLocalBounds().contains (e.getPosition()) || e.mouseWasDraggedSinceMouseDown()) return;
            if (e.mods.isAltDown() || e.mods.isPopupMenu()) choose (index >= 0 ? juce::roundToInt (proc.info (index).def) : 0); else open();
        }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
        {
            const float d = w.isReversed ? -w.deltaY : w.deltaY; const auto now = juce::Time::getMillisecondCounter(); if (std::abs (d) < 0.001f || now - last < 150 || ! isEnabled()) return; last = now;
            const int by = d > 0.0f ? -1 : 1; int to = value() + by; while (to >= 0 && to < count() && ((usable && ! usable (to)) || (wheelStops && ! wheelStops (to)))) to += by; if (to >= 0 && to < count()) choose (to);
        }

    private:
        SkProcessorBase& proc; int index, seen = -1; juce::String name; juce::StringArray list; std::function<int()> get; std::function<void (int)> put; juce::uint32 last = 0;
    };

    class Bar : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Bar (SkProcessorBase& p, int param, juce::String title) : proc (p), index (param), name (std::move (title)) { setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); setRepaintsOnMouseActivity (true); }
        std::function<juce::String (float)> show;                  // another text for a value (an "Off" at the bottom)
        std::function<float (int)> read; std::function<void (int, float)> write;   // opt-in, as in Pick
        void retarget (std::function<float (int)> r, std::function<void (int, float)> w) { read = std::move (r); write = std::move (w); seen = -1.0e9f; repaint(); }
        float val() const { return read ? read (index) : proc.getParam (index); }
        void poll() { const float v = val(); if (v != seen) { seen = v; repaint(); } }
        void paint (juce::Graphics& g) override
        {
           #ifdef SK_GRIMOIRE
            {
                const auto& P = pal(); const auto b = getLocalBounds().toFloat().reduced (1.5f).withTrimmedBottom (1.0f); const bool over = isMouseOverOrDragging() && isEnabled(); const float a = isEnabled() ? 1.0f : 0.42f, v = val();
                sk::gm::key (g, b, false, over, false, a);
                const juce::String word = name + "  " + juce::String::charToString ((juce::juce_wchar) 0xb7) + "  " + (show ? show (v) : skc::formatValue (proc.info (index), v));
                g.setColour (P.ink.withMultipliedAlpha (a)); g.setFont (sk::gm::book (12.5f));
                g.drawFittedText (word, b.reduced (5.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
                if (over && q() != nullptr)   // under the hand: how far along its travel it is
                {
                    const auto l = b.reduced (12.0f, 0.0f).withTop (b.getBottom() - 4.5f).withHeight (1.5f);
                    g.setColour (P.line); g.fillRect (l); g.setColour (P.accent); g.fillRect (l.withWidth (l.getWidth() * norm()));
                }
                return;
            }
           #endif
            const auto& P = pal(); const auto b = getLocalBounds().toFloat().reduced (1.5f); const bool over = isMouseOverOrDragging() && isEnabled(); const float dim = isEnabled() ? 1.0f : 0.4f, u = q() != nullptr ? norm() : 0.0f, v = val();
            g.setColour (P.bg.withAlpha (0.9f)); g.fillRoundedRectangle (b, 4.0f); g.setColour ((over ? P.accent : P.line).withMultipliedAlpha (dim)); g.drawRoundedRectangle (b, 4.0f, 1.2f);
            const auto t = b.reduced (9.0f, 0.0f).withTrimmedBottom (4.0f); const auto f = cinzel (10.5f).withExtraKerningFactor (0.08f); g.setFont (f);
            g.setColour (P.dim.withMultipliedAlpha (dim)); g.drawFittedText (name.toUpperCase(), t.toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
            g.setColour (P.ink.withMultipliedAlpha (dim)); g.setFont (mono (10.5f, 0.0f)); g.drawText (show ? show (v) : skc::formatValue (proc.info (index), v), t, juce::Justification::centredRight, false);
            const auto l = b.reduced (9.0f, 0.0f).withTop (b.getBottom() - 5.5f).withHeight (2.0f); g.setColour (P.line.withMultipliedAlpha (dim)); g.fillRoundedRectangle (l, 1.0f); g.setColour (P.accent.withMultipliedAlpha (dim)); g.fillRoundedRectangle (l.withWidth (l.getWidth() * u), 1.0f);
        }
        void mouseDown (const juce::MouseEvent& e) override { if (! isEnabled() || q() == nullptr) return; if (e.mods.isAltDown() || e.mods.isPopupMenu()) { reset(); return; } held = true; from = norm(); if (! write) q()->beginChangeGesture(); }
        void mouseDrag (const juce::MouseEvent& e) override { if (! held) return; turn (juce::jlimit (0.0f, 1.0f, from + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / (e.mods.isShiftDown() ? 900.0f : 170.0f))); repaint(); }
        void mouseUp (const juce::MouseEvent&) override { if (held) { held = false; if (! write) q()->endChangeGesture(); if (onRelease) onRelease(); } }
        void mouseDoubleClick (const juce::MouseEvent&) override { reset(); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
        {
            const float d = w.isReversed ? -w.deltaY : w.deltaY; if (std::abs (d) < 0.001f || ! isEnabled() || q() == nullptr || held) return;
            if (! write) q()->beginChangeGesture(); turn (juce::jlimit (0.0f, 1.0f, norm() + (d > 0.0f ? 0.03f : -0.03f))); if (! write) q()->endChangeGesture(); repaint();
        }
        std::function<void()> onRelease;

    private:
        juce::RangedAudioParameter* q() const { return proc.state->getParameter (proc.info (index).id); }
        void reset() { if (write) write (index, proc.info (index).def); else proc.setParamFromUi (index, proc.info (index).def); repaint(); }
        float norm() const { return read ? q()->convertTo0to1 (read (index)) : q()->getValue(); }
        void turn (float to) { if (write) write (index, q()->convertFrom0to1 (to)); else q()->setValueNotifyingHost (to); }
        SkProcessorBase& proc; int index; juce::String name; float from = 0.0f, seen = -1.0e9f; bool held = false;
    };
}
