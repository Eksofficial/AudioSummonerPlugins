#include "CanopyEditor.h"
#include "SkHelp.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

using namespace cny;

namespace
{
    namespace gc = grimoire::col;

    // The mockup's geometry (a 1000 x 750 board) is kept as it was drawn; the window shows the part of it that holds the panel.
    constexpr float kOX = -51.0f, kOY = -70.0f;
    inline juce::Rectangle<float> R (float x, float y, float w, float h) { return { x + kOX, y + kOY, w, h }; }
    inline juce::Point<float> Pt (float x, float y) { return { x + kOX, y + kOY }; }

    // Canopy's accents on the Grimoire soot: moss for the surround, old gold for the room, blood for the centre (the kit's three accents, one per group)
    inline juce::Colour moss()   { return juce::Colour (0xff93b552); }
    inline juce::Colour mossHi() { return juce::Colour (0xffb4d870); }
    inline juce::Colour gold()   { return gc::bone; }
    inline juce::Colour blood()  { return gc::blood; }
    inline juce::Colour ink()    { return gc::fg; }
    inline juce::Colour dim()    { return gc::muted; }

    inline juce::Font F (float px, float kern = 0.0f) { return grimoire::display (px).withExtraKerningFactor (kern); }   // engraved small capitals
    inline juce::Font B (float px, bool medium = false) { return grimoire::body (px, medium); }                           // numbers and axes

    //==========================================================================
    struct PRef
    {
        sk::SkProcessorBase& proc; int idx; juce::RangedAudioParameter* prm;
        PRef (sk::SkProcessorBase& p, int i) : proc (p), idx (i), prm (p.state->getParameter (p.info (i).id)) {}
        float value() const { return proc.getParam (idx); }
        float norm() const { return prm != nullptr ? prm->convertTo0to1 (value()) : 0.0f; }
        void begin() { if (prm != nullptr) prm->beginChangeGesture(); }
        void end() { if (prm != nullptr) prm->endChangeGesture(); }
        void setNorm (float n) { if (prm != nullptr) prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, n)); }
        void reset() { if (prm != nullptr) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (proc.info (idx).def)); prm->endChangeGesture(); } }
        void step (float dn) { begin(); setNorm (norm() + dn); end(); }
        juce::String text() const { return skc::formatValue (proc.info (idx), value()); }
    };

    // what the audio thread shows the window
    struct Live
    {
        float bandDb[4] { -90.0f, -90.0f, -90.0f, -90.0f };
        float lamp[8] {};
        bool have = false, bypass = false, bus = false, rears = false;
        int source = 0;
    };

    // a stroked glyph in a 28 x 28 box
    juce::Path glyph (const juce::String& which)
    {
        juce::Path p;
        if (which == "hipass") { p.startNewSubPath (4, 20); p.cubicTo (10, 20, 10, 8, 16, 8); p.lineTo (24, 8); }
        else if (which == "lopass") { p.startNewSubPath (4, 8); p.lineTo (12, 8); p.cubicTo (18, 8, 18, 20, 24, 20); }
        else if (which == "source") { p.addEllipse (4, 9, 10, 10); p.addEllipse (14, 9, 10, 10); }
        else if (which == "heard") { p.addEllipse (3, 8.5f, 22, 11); p.addEllipse (11.5f, 11.5f, 5, 5); }
        else if (which == "power") { p.startNewSubPath (14, 4); p.lineTo (14, 13); p.addCentredArc (14.0f, 15.0f, 8.0f, 8.0f, 0.0f, juce::degreesToRadians (45.0f), juce::degreesToRadians (315.0f), true); }
        else if (which == "reset") { p.addCentredArc (14.0f, 14.0f, 8.0f, 8.0f, 0.0f, juce::degreesToRadians (-55.0f), juce::degreesToRadians (255.0f), true); p.startNewSubPath (6.0f, 3.0f); p.lineTo (6.0f, 9.5f); p.lineTo (12.5f, 9.5f); }
        return p;
    }
    void strokeGlyph (juce::Graphics& g, const juce::String& which, juce::Rectangle<float> box, juce::Colour c, float w = 1.6f)
    {
        auto p = glyph (which);
        p.applyTransform (juce::AffineTransform::scale (box.getWidth() / 28.0f).translated (box.getX(), box.getY()));
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void diamond (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour fill, juce::Colour edge)
    {
        juce::Path p; p.startNewSubPath (c.x, c.y - r); p.lineTo (c.x + r, c.y); p.lineTo (c.x, c.y + r); p.lineTo (c.x - r, c.y); p.closeSubPath();
        g.setColour (fill.withAlpha (0.22f)); g.fillEllipse (c.x - r * 1.8f, c.y - r * 1.8f, r * 3.6f, r * 3.6f);
        g.setColour (fill); g.fillPath (p);
        g.setColour (edge); g.strokePath (p, juce::PathStrokeType (1.0f));
    }

    //==========================================================================
    // a labelled dial: Grimoire's sigil knob with its value under it and its name under that
    class BKnob : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        BKnob (sk::SkProcessorBase& p, int index, const juce::String& text, float radius, juce::Colour c) : ref (p, index), label (text), r (radius), colour (c)
        {
            setTooltip (p.paramHelp (index)); setMouseCursor (juce::MouseCursor::UpDownResizeCursor); setWantsKeyboardFocus (true);
        }
        void placeAt (float cx, float cy) { setBounds (juce::roundToInt (cx - 40.0f), juce::roundToInt (cy - r - 8.0f), 80, juce::roundToInt (2.0f * r + 52.0f)); }
        void refresh() { const float v = ref.value(); if (v != last) { last = v; repaint(); } }
        bool hitTest (int x, int y) override { return std::hypot ((float) x - 40.0f, (float) y - (r + 8.0f)) <= r + 7.0f; }
        void paint (juce::Graphics& g) override
        {
            const juce::Point<float> c (40.0f, r + 8.0f);
            grimoire::sigilKnob (g, c, r - 3.0f, ref.norm(), isMouseOverOrDragging() || hasKeyboardFocus (false), false, colour);
            g.setColour (dim()); g.setFont (B (9.0f));
            g.drawText (ref.text(), juce::Rectangle<float> (0.0f, c.y + r + 6.0f, 80.0f, 12.0f), juce::Justification::centred, false);
            g.setColour (ink()); g.setFont (F (10.5f, 0.04f));
            g.drawText (label, juce::Rectangle<float> (0.0f, c.y + r + 19.0f, 80.0f, 13.0f), juce::Justification::centred, false);
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseDown (const juce::MouseEvent&) override { grabKeyboardFocus(); startN = ref.norm(); ref.begin(); dragging = true; }
        void mouseDrag (const juce::MouseEvent& e) override { if (dragging) ref.setNorm (startN - (float) e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.0015f : 0.007f)); }
        void mouseUp (const juce::MouseEvent&) override { if (dragging) ref.end(); dragging = false; repaint(); }
        void mouseDoubleClick (const juce::MouseEvent&) override { ref.reset(); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { ref.step (w.deltaY > 0 ? 0.02f : -0.02f); }
        bool keyPressed (const juce::KeyPress& k) override
        {
            if (k == juce::KeyPress::upKey || k == juce::KeyPress::rightKey) { ref.step (0.02f); return true; }
            if (k == juce::KeyPress::downKey || k == juce::KeyPress::leftKey) { ref.step (-0.02f); return true; }
            if (k == juce::KeyPress::pageUpKey) { ref.step (0.1f); return true; }
            if (k == juce::KeyPress::pageDownKey) { ref.step (-0.1f); return true; }
            return false;
        }
        void focusGained (FocusChangeType) override { repaint(); }
        void focusLost (FocusChangeType) override { repaint(); }
    private:
        PRef ref; juce::String label; float r; juce::Colour colour; float last = -1.0e9f, startN = 0.0f; bool dragging = false;
    };

    // a stroked glyph that stands for a dial (the Hi-Pass and Lo-Pass of the surrounds), or a plain reading (what the input is)
    class IconKnob : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<void()> onTap;
        std::function<juce::String()> readout;     // used when there is no parameter
        IconKnob (sk::SkProcessorBase& p, int index, const juce::String& g, const juce::String& text, juce::Colour c)
            : glyphName (g), label (text), colour (c)
        {
            if (index >= 0) { ref = std::make_unique<PRef> (p, index); setTooltip (p.paramHelp (index)); setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }
            setWantsKeyboardFocus (true);
        }
        void placeAt (float cx, float cy) { setBounds (juce::roundToInt (cx - 40.0f), juce::roundToInt (cy - 16.0f), 80, 62); }
        void refresh() { const auto t = textNow(); if (t != lastText) { lastText = t; repaint(); } }
        void paint (juce::Graphics& g) override
        {
            const bool hot = isMouseOverOrDragging() || hasKeyboardFocus (false);
            strokeGlyph (g, glyphName, juce::Rectangle<float> (26.0f, 0.0f, 28.0f, 28.0f), hot ? colour.brighter (0.3f) : colour, 1.8f);
            g.setColour (dim()); g.setFont (B (9.0f));
            g.drawText (textNow(), juce::Rectangle<float> (0.0f, 31.0f, 80.0f, 12.0f), juce::Justification::centred, false);
            g.setColour (ink()); g.setFont (F (10.5f, 0.04f));
            g.drawText (label, juce::Rectangle<float> (0.0f, 44.0f, 80.0f, 13.0f), juce::Justification::centred, false);
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseDown (const juce::MouseEvent&) override { grabKeyboardFocus(); if (ref) { startN = ref->norm(); ref->begin(); dragging = true; } }
        void mouseDrag (const juce::MouseEvent& e) override { if (dragging) ref->setNorm (startN - (float) e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.0015f : 0.007f)); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (dragging) ref->end();
            dragging = false;
            if (e.mouseWasClicked() && onTap) onTap();
            repaint();
        }
        void mouseDoubleClick (const juce::MouseEvent&) override { if (ref) ref->reset(); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (ref) ref->step (w.deltaY > 0 ? 0.02f : -0.02f); }
        bool keyPressed (const juce::KeyPress& k) override
        {
            if (ref && (k == juce::KeyPress::upKey || k == juce::KeyPress::rightKey)) { ref->step (0.02f); return true; }
            if (ref && (k == juce::KeyPress::downKey || k == juce::KeyPress::leftKey)) { ref->step (-0.02f); return true; }
            if (onTap && (k == juce::KeyPress::returnKey || k == juce::KeyPress::spaceKey)) { onTap(); return true; }
            return false;
        }
        void focusGained (FocusChangeType) override { repaint(); }
        void focusLost (FocusChangeType) override { repaint(); }
    private:
        juce::String textNow() const { return ref ? ref->text() : (readout ? readout() : juce::String()); }
        std::unique_ptr<PRef> ref; juce::String glyphName, label, lastText; juce::Colour colour; float startN = 0.0f; bool dragging = false;
    };

    //==========================================================================
    // a small button: a glyph in a hairline circle (power), or a glyph with a word (Reset)
    class GlyphBtn : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<void()> onClick;
        std::function<bool()> isOn;
        GlyphBtn (const juce::String& g, const juce::String& text, bool glyphFirst, const juce::String& tip) : glyphName (g), word (text), first (glyphFirst)
        { setTooltip (tip); setMouseCursor (juce::MouseCursor::PointingHandCursor); setWantsKeyboardFocus (true); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            const bool on = isOn == nullptr || isOn();
            const bool hot = isMouseOver() || hasKeyboardFocus (false);
            if (word.isEmpty())
            {
                g.setColour (hot ? gc::line.brighter (0.4f) : gc::line); g.drawEllipse (b.reduced (0.5f), 1.0f);
                strokeGlyph (g, glyphName, b.reduced (3.5f), on ? moss() : gc::line.brighter (0.5f), 1.5f);
                return;
            }
            const auto col = hot ? ink() : dim();
            const float gw = 13.0f;
            const auto f = F (10.0f, 0.04f);
            const float tw = juce::GlyphArrangement::getStringWidth (f, word);
            const float total = tw + 5.0f + gw, x0 = first ? 0.0f : b.getWidth() - total;
            const float gx = first ? x0 : x0 + tw + 5.0f, tx = first ? x0 + gw + 5.0f : x0;
            strokeGlyph (g, glyphName, juce::Rectangle<float> (gx, b.getCentreY() - gw * 0.5f, gw, gw), col, 1.3f);
            g.setColour (col); g.setFont (f);
            g.drawText (word, juce::Rectangle<float> (tx, 0.0f, tw + 2.0f, b.getHeight()), juce::Justification::centredLeft, false);
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseUp (const juce::MouseEvent& e) override { if (e.mouseWasClicked() && contains (e.getPosition()) && onClick) { onClick(); repaint(); } }
        bool keyPressed (const juce::KeyPress& k) override { if (k == juce::KeyPress::returnKey || k == juce::KeyPress::spaceKey) { if (onClick) onClick(); return true; } return false; }
        void focusGained (FocusChangeType) override { repaint(); }
        void focusLost (FocusChangeType) override { repaint(); }
    private:
        juce::String glyphName, word; bool first;
    };

    // the preset bar: arrows to step, the name (with its sigil) opens the menu
    class PresetBar : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<void (int)> onStep;
        std::function<void()> onMenu;
        explicit PresetBar (sk::SkProcessorBase& p) : proc (p) { setTooltip ("Presets. The arrows step through them; the name opens the list, where you can also save your own."); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void refresh() { const int i = proc.getPresetIndex(); const bool e = proc.presetIsEdited(); if (i != lastI || e != lastE) { lastI = i; lastE = e; repaint(); } }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setColour (gc::bg.darker (0.3f)); g.fillRoundedRectangle (b, 2.0f);
            g.setColour (gc::line); g.drawRoundedRectangle (b.reduced (0.5f), 2.0f, 1.0f);
            g.drawLine (24.0f, 4.0f, 24.0f, b.getHeight() - 4.0f); g.drawLine (b.getWidth() - 24.0f, 4.0f, b.getWidth() - 24.0f, b.getHeight() - 4.0f);
            g.setColour (gold());
            juce::Path l, r;
            l.addTriangle (14.0f, b.getCentreY() - 4.0f, 14.0f, b.getCentreY() + 4.0f, 8.0f, b.getCentreY());
            r.addTriangle (b.getWidth() - 14.0f, b.getCentreY() - 4.0f, b.getWidth() - 14.0f, b.getCentreY() + 4.0f, b.getWidth() - 8.0f, b.getCentreY());
            g.fillPath (l); g.fillPath (r);
            const int i = proc.getPresetIndex();
            juce::String name = juce::isPositiveAndBelow (i, proc.numPresets()) ? skc::tr (proc.presetName (i)) : juce::String ("Custom");
            if (proc.presetIsEdited()) name << " *";
            sk::sigilui::draw (g, juce::isPositiveAndBelow (i, proc.numPresets()) ? proc.presetName (i) : juce::String ("Custom"), { 31.0f, 4.0f, b.getHeight() - 8.0f, b.getHeight() - 8.0f }, gold(), 1.0f);
            g.setColour (ink()); g.setFont (F (12.0f, 0.06f));
            g.drawText (name, b.withTrimmedLeft (31.0f + b.getHeight()).withTrimmedRight (30.0f), juce::Justification::centred, true);
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! e.mouseWasClicked()) return;
            if (e.x < 24) { if (onStep) onStep (-1); }
            else if (e.x > getWidth() - 24) { if (onStep) onStep (1); }
            else if (onMenu) onMenu();
        }
    private:
        sk::SkProcessorBase& proc; int lastI = -2; bool lastE = false;
    };

    // a dropdown pill: a small caption and the value (a list when it has items)
    class Pill : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<juce::String()> value;
        std::function<void()> onClick;
        Pill (const juce::String& cap, bool hasList, const juce::String& tip) : caption (cap), list (hasList)
        { setTooltip (tip); if (hasList) setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void refresh() { const auto v = value ? value() : juce::String(); if (v != last) { last = v; repaint(); } }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setColour (gc::bg.darker (0.3f)); g.fillRoundedRectangle (b, 2.0f);
            g.setColour (gc::line); g.drawRoundedRectangle (b.reduced (0.5f), 2.0f, 1.0f);
            g.setColour (dim()); g.setFont (F (9.0f, 0.1f));
            g.drawText (caption, b.withTrimmedLeft (9.0f), juce::Justification::centredLeft, false);
            g.setColour (ink()); g.setFont (B (11.0f, true));
            g.drawText (value ? value() : juce::String(), b.withTrimmedLeft (juce::GlyphArrangement::getStringWidth (F (9.0f, 0.1f), caption) + 16.0f).withTrimmedRight (list ? 20.0f : 8.0f), juce::Justification::centredLeft, true);
            if (list) { juce::Path t; t.addTriangle (b.getRight() - 16.0f, b.getCentreY() - 2.0f, b.getRight() - 8.0f, b.getCentreY() - 2.0f, b.getRight() - 12.0f, b.getCentreY() + 3.0f); g.setColour (gold()); g.fillPath (t); }
        }
        void mouseUp (const juce::MouseEvent& e) override { if (list && e.mouseWasClicked() && onClick) onClick(); }
    private:
        juce::String caption, last; bool list;
    };

    //==========================================================================
    // the three rings in the middle (Surround outside, Room, Centre inside), round a small circle of eight lights
    class Rings : public juce::Component
    {
    public:
        struct Ring { int param; float radius; juce::Colour colour; };
        static constexpr float kSweep = 240.0f, kWidth = 15.0f;
        Rings (sk::SkProcessorBase& p, const Live& l) : live (l)
        {
            rings[0] = { pSurround, 98.0f, moss() }; rings[1] = { pRoom, 77.0f, gold() }; rings[2] = { pCentre, 55.0f, blood() };
            for (auto& r : rings) refs.push_back (std::make_unique<PRef> (p, r.param));
            name = p.getName();
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        }
        void setSigilName (const juce::String& n) { if (n != sigilName) { sigilName = n; repaint(); } }
        bool hitTest (int x, int y) override { const float rr = std::hypot ((float) x - c(), (float) y - c()); return rr > 24.0f && rr < 128.0f; }
        void paint (juce::Graphics& g) override
        {
            const float cx = c(), cy = c();
            // the circle behind: a hairline and its ticks
            g.setColour (gc::line);
            g.drawEllipse (cx - 120.0f, cy - 120.0f, 240.0f, 240.0f, 1.0f);
            for (int i = 0; i < 48; ++i)
            {
                const float a = (float) i / 48.0f * juce::MathConstants<float>::twoPi, r0 = 120.0f, r1 = i % 4 == 0 ? 126.0f : 123.0f;
                g.drawLine (cx + r0 * std::sin (a), cy - r0 * std::cos (a), cx + r1 * std::sin (a), cy - r1 * std::cos (a), 1.0f);
            }
            // tracks: a channel between two hairlines
            for (const auto& r : rings)
            {
                g.setColour (gc::bg.darker (0.35f)); g.drawEllipse (cx - r.radius, cy - r.radius, r.radius * 2.0f, r.radius * 2.0f, kWidth);
                g.setColour (gc::lineSoft.brighter (0.3f));
                for (float e : { -kWidth * 0.5f, kWidth * 0.5f }) g.drawEllipse (cx - r.radius - e, cy - r.radius - e, (r.radius + e) * 2.0f, (r.radius + e) * 2.0f, 1.0f);
            }
            g.setColour (gc::bg.darker (0.35f)); g.drawEllipse (cx - 34.0f, cy - 34.0f, 68.0f, 68.0f, kWidth);
            g.setColour (gc::lineSoft.brighter (0.3f)); g.drawEllipse (cx - 41.5f, cy - 41.5f, 83.0f, 83.0f, 1.0f); g.drawEllipse (cx - 26.5f, cy - 26.5f, 53.0f, 53.0f, 1.0f);
            // the arcs, from six o'clock round the left
            for (size_t i = 0; i < 3; ++i)
            {
                const auto& r = rings[i];
                const float n = juce::jmax (0.004f, refs[i]->norm());
                const float a0 = juce::MathConstants<float>::pi, a1 = a0 + juce::degreesToRadians (kSweep) * n;
                juce::Path arc; arc.addCentredArc (cx, cy, r.radius, r.radius, 0.0f, a0, a1, true);
                g.setColour (r.colour.withAlpha (0.18f)); g.strokePath (arc, juce::PathStrokeType (kWidth + 5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
                g.setGradientFill (juce::ColourGradient (r.colour.brighter (0.15f), cx, cy + r.radius, r.colour.darker (0.2f), cx, cy - r.radius, false));
                g.strokePath (arc, juce::PathStrokeType (kWidth, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
                const float ex = cx + r.radius * std::sin (a1), ey = cy - r.radius * std::cos (a1);
                diamond (g, { ex, ey }, 3.2f, ink(), gc::bg);
            }
            // the sigil of the preset, faint, and the eight lights
            sk::sigilui::draw (g, sigilName.isEmpty() ? name : sigilName, { cx - 20.0f, cy - 20.0f, 40.0f, 40.0f }, gold().withAlpha (0.22f), 1.0f);
            static const struct { float x, y; int ch; } lamp[8] = { { -14, -12, 0 }, { 14, -12, 1 }, { 0, -19, 2 }, { -20, 2, 4 }, { 20, 2, 5 }, { -12, 14, 6 }, { 12, 14, 7 }, { 0, 7, 3 } };
            for (const auto& l : lamp)
            {
                const bool here = ! live.have || l.ch < 2 || (live.bus && (l.ch < 6 || live.rears));
                const float v = live.lamp[l.ch];
                const juce::Point<float> p (cx + l.x, cy + l.y);
                if (here && v > 0.02f) { g.setColour (mossHi().withAlpha (0.35f * v)); g.fillEllipse (p.x - 6.0f - 4.0f * v, p.y - 6.0f - 4.0f * v, 12.0f + 8.0f * v, 12.0f + 8.0f * v); }
                g.setColour (here ? juce::Colour (0xff4f6a2e).interpolatedWith (juce::Colour (0xffe2f4b4), v) : gc::line);
                const float rr = here ? 2.2f + 1.6f * v : 1.5f;
                g.fillEllipse (p.x - rr, p.y - rr, rr * 2.0f, rr * 2.0f);
            }
        }
        void refresh() { for (size_t i = 0; i < 3; ++i) { const float v = refs[i]->value(); if (v != last[i]) { last[i] = v; repaint(); } } }
        void mouseDown (const juce::MouseEvent& e) override
        {
            active = ringAt (e);
            startN = refs[(size_t) active]->norm(); refs[(size_t) active]->begin();
        }
        void mouseDrag (const juce::MouseEvent& e) override { if (active >= 0) refs[(size_t) active]->setNorm (startN - (float) e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.0012f : 0.006f)); }
        void mouseUp (const juce::MouseEvent&) override { if (active >= 0) refs[(size_t) active]->end(); active = -1; }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { refs[(size_t) ringAt (e)]->step (w.deltaY > 0 ? 0.02f : -0.02f); }
        static float c() { return 130.0f; }
    private:
        int ringAt (const juce::MouseEvent& e) const
        {
            const float rr = std::hypot ((float) e.x - c(), (float) e.y - c());
            int best = 0; float bd = 1.0e9f;
            for (int i = 0; i < 3; ++i) { const float dd = std::abs (rings[i].radius - rr); if (dd < bd) { bd = dd; best = i; } }
            return best;
        }
        const Live& live;
        Ring rings[3];
        std::vector<std::unique_ptr<PRef>> refs;
        juce::String name, sigilName; float last[3] { -1.0e9f, -1.0e9f, -1.0e9f }, startN = 0.0f; int active = -1;
    };

    // the reading under a ring: a glyph, the value, the name
    class Readout : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Readout (sk::SkProcessorBase& p, int index, const juce::String& text, juce::Colour c, int shape) : ref (p, index), label (text), colour (c), kind (shape)
        { setTooltip (p.paramHelp (index)); setMouseCursor (juce::MouseCursor::UpDownResizeCursor); setWantsKeyboardFocus (true); }
        void refresh() { const float v = ref.value(); if (v != last) { last = v; repaint(); } }
        void paint (juce::Graphics& g) override
        {
            const float cx = 40.0f;
            juce::Path p;
            if (kind == 0) { p.addPolygon ({ cx, 10.0f }, 6, 7.0f, 0.0f); }                                                   // a hexagon
            else if (kind == 1) { for (auto d : { juce::Point<float> (0, -6), { 6, 0 }, { 0, 6 }, { -6, 0 } }) p.addPolygon ({ cx + d.x, 10.0f + d.y }, 4, 2.6f, 0.0f); }   // four small diamonds
            else { p.addTriangle (cx - 7.0f, 17.0f, cx + 7.0f, 17.0f, cx + 7.0f, 3.0f); }                                      // a wedge
            g.setColour (colour); g.fillPath (p);
            if (hasKeyboardFocus (false)) { g.setColour (colour); g.drawRect (getLocalBounds().toFloat().reduced (8.0f, 0.0f), 1.0f); }
            g.setFont (B (14.0f, true)); g.setColour (colour);
            g.drawText (ref.text().replace (" ", ""), juce::Rectangle<float> (0.0f, 22.0f, 80.0f, 18.0f), juce::Justification::centred, false);
            g.setColour (dim()); g.setFont (F (10.5f, 0.06f));
            g.drawText (label, juce::Rectangle<float> (0.0f, 40.0f, 80.0f, 14.0f), juce::Justification::centred, false);
        }
        void mouseDown (const juce::MouseEvent&) override { grabKeyboardFocus(); startN = ref.norm(); ref.begin(); dragging = true; }
        void mouseDrag (const juce::MouseEvent& e) override { if (dragging) ref.setNorm (startN - (float) e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.0012f : 0.006f)); }
        void mouseUp (const juce::MouseEvent&) override { if (dragging) ref.end(); dragging = false; }
        void mouseDoubleClick (const juce::MouseEvent&) override { ref.reset(); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { ref.step (w.deltaY > 0 ? 0.02f : -0.02f); }
        bool keyPressed (const juce::KeyPress& k) override
        {
            if (k == juce::KeyPress::upKey || k == juce::KeyPress::rightKey) { ref.step (0.02f); return true; }
            if (k == juce::KeyPress::downKey || k == juce::KeyPress::leftKey) { ref.step (-0.02f); return true; }
            return false;
        }
        void focusGained (FocusChangeType) override { repaint(); }
        void focusLost (FocusChangeType) override { repaint(); }
    private:
        PRef ref; juce::String label; juce::Colour colour; int kind; float last = -1.0e9f, startN = 0.0f; bool dragging = false;
    };

    //==========================================================================
    // the two curve displays. Left: the input in the four bands. Right: where the surrounds and the LFE sit; its three nodes are dragged sideways.
    class CurveView : public juce::Component
    {
    public:
        static constexpr float kH = 187.0f;
        CurveView (sk::SkProcessorBase& p, const Live& l, bool isRight) : proc (p), live (l), right (isRight)
        {
            juce::Random rnd (4242);
            for (int i = 0; i < kBars; ++i) { tex[i] = 0.5f + 0.5f * rnd.nextFloat(); ph[i] = rnd.nextFloat() * 6.28f; }
        }
        static float FX (float f, float w) { return (std::log10 (f) - std::log10 (30.0f)) / (std::log10 (14000.0f) - std::log10 (30.0f)) * w; }
        static float fromX (float x, float w) { return std::pow (10.0f, std::log10 (30.0f) + juce::jlimit (0.0f, 1.0f, x / w) * (std::log10 (14000.0f) - std::log10 (30.0f))); }
        static float DB (float d) { return juce::jlimit (22.0f, kH - 6.0f, 22.0f + (-d - 12.0f) / 38.0f * (kH - 36.0f)); }

        void paint (juce::Graphics& g) override
        {
            const float w = (float) getWidth(), h = kH, t = (float) juce::Time::getMillisecondCounterHiRes() * 0.001f;
            // axes: frequencies on top, decibels at the outer edge, dotted verticals
            static const float fl[8] = { 50, 100, 250, 500, 1000, 2500, 5000, 10000 };
            static const char* ft[8] = { "50", "100", "250", "500", "1K", "2.5K", "5K", "10K" };
            g.setFont (B (8.0f));
            for (int i = 0; i < 8; ++i)
            {
                const float x = FX (fl[i], w);
                g.setColour (dim().withAlpha (0.8f)); g.drawText (ft[i], juce::Rectangle<float> (x - 18.0f, 4.0f, 36.0f, 11.0f), juce::Justification::centred, false);
                g.setColour (gc::line.withAlpha (0.8f));
                for (float y = 19.0f; y < h - 6.0f; y += 5.0f) g.fillRect (x - 0.5f, y, 1.0f, 2.0f);
            }
            for (int d : { -12, -24, -36, -48 })
            {
                g.setColour (dim().withAlpha (0.8f));
                g.drawText (juce::String (d), juce::Rectangle<float> (right ? w - 30.0f : 4.0f, DB ((float) d) - 5.0f, 26.0f, 10.0f), right ? juce::Justification::centredRight : juce::Justification::centredLeft, false);
            }
            // the silhouette of the sound
            const float bw = w / (float) kBars;
            g.setColour (dim().withAlpha (0.20f));
            for (int i = 0; i < kBars; ++i)
            {
                const float f = 30.0f * std::pow (14000.0f / 30.0f, (float) i / (float) kBars);
                const float db = (right ? juce::jmax (surDb (f), lfeDb (f)) - 4.0f : bandAt (f) - 6.0f) - 8.0f * (1.0f - tex[i]) + 1.5f * std::sin (t * 4.0f + ph[i]);
                const float y = DB (db);
                if (y < h - 7.0f) g.fillRect ((float) i * bw, y, bw * 0.7f, h - 6.0f - y);
            }
            // the curves
            if (! right)
            {
                strokeCurve (g, w, [this] (float f) { return bandAt (f); }, ink(), 1.4f);
                diamond (g, { FX (180.0f, w), DB (bandAt (180.0f)) }, 5.5f, gold(), ink());
                diamond (g, { FX (900.0f, w), DB (bandAt (900.0f)) }, 5.5f, dim().brighter (0.2f), ink());
                diamond (g, { FX (4500.0f, w), DB (bandAt (4500.0f)) }, 5.5f, blood(), ink());
            }
            else
            {
                strokeCurve (g, w, [this] (float f) { return surDb (f); }, ink(), 1.4f);
                strokeCurve (g, w, [this] (float f) { return lfeDb (f); }, juce::Colour (0xff6fae9a), 1.4f);
                updateNodes();
                for (const auto& n : nodes) diamond (g, { FX (n.f, w), n.y }, 5.5f, n.col, ink());
            }
        }

        void mouseMove (const juce::MouseEvent& e) override { if (right) setMouseCursor (nodeAt (e.position) >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (! right) return;
            const int n = nodeAt (e.position);
            if (n < 0) return;
            active = n; refs[(size_t) n] = std::make_unique<PRef> (proc, nodes[(size_t) n].param); refs[(size_t) n]->begin();
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (active < 0) return;
            const float f = fromX (e.position.x, (float) getWidth());
            auto& r = *refs[(size_t) active];
            if (active == 0) r.setNorm (std::log (juce::jlimit (60.0f, 400.0f, f) / 60.0f) / std::log (400.0f / 60.0f));         // Surround low-cut (log)
            else if (active == 1) r.setNorm ((juce::jlimit (40.0f, 140.0f, f) - 40.0f) / 100.0f);                              // Bass crossover
            else r.setNorm ((9500.0f - 1500.0f * proc.getParam (pDepth) / 100.0f - juce::jlimit (3500.0f, 9500.0f, f)) / 5500.0f);   // Rear darkness
        }
        void mouseUp (const juce::MouseEvent&) override { if (active >= 0 && refs[(size_t) active]) refs[(size_t) active]->end(); active = -1; }
        void mouseDoubleClick (const juce::MouseEvent& e) override { const int n = nodeAt (e.position); if (right && n >= 0) PRef (proc, nodes[(size_t) n].param).reset(); }

    private:
        static constexpr int kBars = 64;
        struct Node { int param; float f, y; juce::Colour col; };

        float bandAt (float f) const
        {
            static const float c[4] = { std::log10 (60.0f), std::log10 (400.0f), std::log10 (2000.0f), std::log10 (10000.0f) };
            const float lf = std::log10 (f);
            if (lf <= c[0]) return live.bandDb[0];
            if (lf >= c[3]) return live.bandDb[3];
            for (int k = 0; k < 3; ++k)
                if (lf < c[k + 1]) { const float u = (lf - c[k]) / (c[k + 1] - c[k]), s = u * u * (3.0f - 2.0f * u); return live.bandDb[k] * (1.0f - s) + live.bandDb[k + 1] * s; }
            return live.bandDb[3];
        }
        static float dbOf (float a) { return 20.0f * std::log10 (juce::jmax (1.0e-4f, a)); }
        static float hp (float f, float fc) { const float r = f / fc; return 1.0f / std::sqrt (1.0f + std::pow (1.0f / r, 4.0f)); }
        static float lp (float f, float fc, float n) { const float r = f / fc; return 1.0f / std::sqrt (1.0f + std::pow (r, n)); }
        float lpFreq() const { return 9500.0f - 5500.0f * proc.getParam (pRearDark) / 100.0f - 1500.0f * proc.getParam (pDepth) / 100.0f; }
        float surDb (float f) const { return -26.0f + dbOf (hp (f, proc.getParam (pSurHp)) * lp (f, lpFreq(), 2.0f) * juce::jmax (0.05f, juce::jmin (1.2f, proc.getParam (pSurround) / 200.0f))) + proc.getParam (pLevel) * 0.5f; }
        float lfeDb (float f) const { return -22.0f + dbOf (lp (f, proc.getParam (pCross), 8.0f) * juce::jmax (0.05f, proc.getParam (pBass) / 100.0f * 1.4f + 0.15f)) + proc.getParam (pLevel) * 0.5f; }

        template <class Fn> void strokeCurve (juce::Graphics& g, float w, Fn fn, juce::Colour c, float th)
        {
            std::vector<juce::Point<float>> pts;
            for (int i = 0; i <= 48; ++i) { const float f = 30.0f * std::pow (14000.0f / 30.0f, (float) i / 48.0f); pts.push_back ({ FX (f, w), DB (fn (f)) }); }
            juce::Path p; p.startNewSubPath (pts[0]);
            for (size_t i = 0; i + 1 < pts.size(); ++i)
            {
                const auto p0 = pts[i == 0 ? 0 : i - 1], p1 = pts[i], p2 = pts[i + 1], p3 = pts[std::min (pts.size() - 1, i + 2)];
                p.cubicTo (p1 + (p2 - p0) / 6.0f, p2 - (p3 - p1) / 6.0f, p2);
            }
            g.setColour (c); g.strokePath (p, juce::PathStrokeType (th));
        }
        void updateNodes()
        {
            const float hpF = proc.getParam (pSurHp), xo = proc.getParam (pCross), lpF = lpFreq();
            nodes = { { pSurHp, hpF, DB (surDb (hpF)), gold() }, { pCross, xo, DB (lfeDb (xo)), dim().brighter (0.2f) }, { pRearDark, lpF, DB (surDb (lpF)), blood() } };
        }
        int nodeAt (juce::Point<float> p)
        {
            updateNodes(); int best = -1; float bd = 14.0f;
            for (size_t i = 0; i < nodes.size(); ++i) { const float dd = std::hypot (FX (nodes[i].f, (float) getWidth()) - p.x, nodes[i].y - p.y); if (dd < bd) { bd = dd; best = (int) i; } }
            return best;
        }

        sk::SkProcessorBase& proc; const Live& live; bool right;
        float tex[kBars] {}, ph[kBars] {};
        std::vector<Node> nodes;
        std::unique_ptr<PRef> refs[3];
        int active = -1;
    };
}

//==============================================================================
juce::AudioProcessorEditor* CanopyTraits::createEditor (sk::SkProcessorBase& p)
{
    skc::grimoireAccent() = { juce::Colour (0xff93b552), juce::Colour (0xffb4d870), juce::Colour (0xffc9a46a), juce::Colour (0xffb4d870) };   // accent, accent hi, second, glow (menus, dialogs)
    auto content = std::make_unique<CanopyWindow> (static_cast<CanopyProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), CanopyWindow::kW, CanopyWindow::kH, 0.7f);
}

//==============================================================================
struct CanopyWindow::Impl
{
    CanopyProcessor& proc;
    sk::ui::LookAndFeel lnf;
    sk::help::TooltipWindow tooltips { nullptr, 650 };
    sk::help::Button helpButton;
    Live live;
    cny::Dsp::View view {};
    bool haveView = false;
    float lampSm[8] {};
    float keepBass = 50.0f;

    PresetBar presetBar;
    Pill pillSource { "SOURCE", true, "What Canopy treats the input as. Auto notices a quad file." }, pillTrack { "TRACK", false, "The track's layout. Canopy needs a 5.1 or 7.1 track to upmix into." };
    GlyphBtn pwActive { "power", {}, true, "Active: off passes the sound through untouched." }, pwLfe { "power", {}, true, "LFE on / off (Bass is set to 0 and back)." };
    GlyphBtn resetL { "reset", "Reset", false, "Put Front, Take from front and Punch back to their defaults." }, resetR { "reset", "Reset", true, "Put Hi-Pass, Level, Frequency, Bass and Lo-Pass back to their defaults." };
    juce::TextButton licenceKey { "ENTER KEY" };
    CurveView viewIn, viewOut;
    Rings rings;
    std::vector<std::unique_ptr<BKnob>> knobs;
    std::vector<std::unique_ptr<IconKnob>> icons;
    std::vector<std::unique_ptr<Readout>> readouts;
    IconKnob* sourceIcon = nullptr;
    IconKnob* heardIcon = nullptr;

    const juce::Rectangle<float> panel = R (68, 93, 865, 564), foot = R (98, 503, 808, 127);

    explicit Impl (CanopyProcessor& p)
        : proc (p), presetBar (p), viewIn (p, live, false), viewOut (p, live, true), rings (p, live) {}

    bool bypassed() const { auto* b = proc.state->getParameter ("bypass"); return b != nullptr && b->getValue() > 0.5f; }
};

CanopyWindow::CanopyWindow (CanopyProcessor& p) : d (std::make_unique<Impl> (p))
{
    auto& I = *d;
    skc::applyStyle();
    I.lnf.refresh();
    setLookAndFeel (&I.lnf);
    setSize (kW, kH);
    setWantsKeyboardFocus (false);
    auto& proc = static_cast<sk::SkProcessorBase&> (p);

    auto place = [this] (juce::Component& c, juce::Rectangle<float> r) { c.setBounds (r.toNearestInt()); addAndMakeVisible (c); };

    // ---- header: the preset bar, the source, the track, help, the licence key
    place (I.presetBar, R (395, 109, 214, 24));
    I.presetBar.onStep = [this] (int s) { auto& pr = d->proc; const int n = pr.numPresets(); if (n > 0) { const int from = juce::isPositiveAndBelow (pr.getPresetIndex(), n) ? pr.getPresetIndex() : (s > 0 ? -1 : 0); pr.applyPreset ((from + s + n) % n); } };
    I.presetBar.onMenu = [this]
    {
        auto& pr = d->proc; pr.refreshUserPresets();
        const int f = pr.numFactoryPresets(), total = pr.numPresets(), cur = pr.getPresetIndex();
        juce::PopupMenu m;
        m.addSectionHeader ("Factory");
        for (int i = 0; i < f; ++i) sk::sigilui::menuItem (m, i + 1, skc::tr (pr.presetName (i)), i == cur, skc::brass, pr.presetName (i));
        if (total > f) { m.addSectionHeader ("Your presets"); for (int i = f; i < total; ++i) sk::sigilui::menuItem (m, i + 1, skc::tr (pr.presetName (i)), i == cur, skc::brass, pr.presetName (i)); }
        m.addSeparator();
        m.addItem (100001, "Save as new preset...");
        if (pr.isUserPreset (cur)) { m.addItem (100002, "Save over \"" + pr.presetName (cur) + "\""); m.addItem (100003, "Delete \"" + pr.presetName (cur) + "\"..."); }
        m.addItem (100004, "Show presets folder");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&d->presetBar).withMinimumWidth (214).withMaximumNumColumns (2), [this, cur] (int r)
        {
            if (r <= 0) return;
            auto& pr2 = d->proc;
            if (r < 100000) { pr2.applyPreset (r - 1); return; }
            if (r == 100001)
            {
                auto* w = new juce::AlertWindow ("Save preset", "Name your preset. It will appear under \"Your presets\".", juce::MessageBoxIconType::NoIcon, this);
                w->setLookAndFeel (&getLookAndFeel());
                w->addTextEditor ("name", pr2.isUserPreset (pr2.getPresetIndex()) ? pr2.presetName (pr2.getPresetIndex()) : juce::String ("My ") + pr2.presetName (juce::jmax (0, pr2.getPresetIndex())));
                w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
                w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
                w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<CanopyWindow> (this), w] (int res)
                {
                    if (safe == nullptr || res != 1) return;
                    const auto name = w->getTextEditorContents ("name").trim();
                    if (name.isNotEmpty() && ! safe->d->proc.saveUserPreset (name))
                        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Couldn't save", "The preset couldn't be written to " + safe->d->proc.userPresetFolder().getFullPathName());
                    safe->repaint();
                }), true);
            }
            else if (r == 100002) pr2.saveUserPreset (pr2.presetName (cur));
            else if (r == 100003)
            {
                auto* w = new juce::AlertWindow ("Delete preset", "Delete \"" + pr2.presetName (cur) + "\"? This can't be undone.", juce::MessageBoxIconType::NoIcon, this);
                w->setLookAndFeel (&getLookAndFeel());
                w->addButton ("Delete", 1, juce::KeyPress (juce::KeyPress::returnKey));
                w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
                w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<CanopyWindow> (this), cur] (int res)
                { if (safe != nullptr && res == 1) safe->d->proc.deleteUserPreset (cur); }), true);
            }
            else if (r == 100004) { auto folder = pr2.userPresetFolder(); folder.createDirectory(); folder.startAsProcess(); }
        });
    };

    place (I.pillSource, R (640, 109, 108, 24));
    I.pillSource.value = [this] { return juce::String (kSourceNames[juce::jlimit (0, 3, juce::roundToInt (d->proc.getParam (pSource)))]).upToFirstOccurrenceOf (" ", false, false); };
    I.pillSource.onClick = [this]
    {
        juce::PopupMenu m;
        const int cur = juce::roundToInt (d->proc.getParam (pSource));
        for (int i = 0; i < 4; ++i) m.addItem (i + 1, kSourceNames[i], true, i == cur);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&d->pillSource), [this] (int r) { if (r > 0) d->proc.setParamFromUi (pSource, (float) (r - 1)); });
    };
    place (I.pillTrack, R (754, 109, 98, 24));
    I.pillTrack.value = [this] { return ! d->haveView ? juce::String ("-") : (! d->view.surroundBus ? juce::String ("not 5.1") : juce::String (d->view.rears ? "7.1" : "5.1")); };
    place (I.helpButton, R (862, 110, 24, 24));
    I.helpButton.accent = [] { return moss(); }; I.helpButton.ink = [] { return ink(); }; I.helpButton.edge = [] { return gc::line; }; I.helpButton.fill = [] { return gc::bg; };

    I.proc.recheckLicense();
    I.licenceKey.setColour (juce::TextButton::buttonColourId, gc::bg);
    I.licenceKey.setColour (juce::TextButton::textColourOffId, blood().brighter (0.4f));
    I.licenceKey.setTooltip ("This copy isn't activated: every 50 seconds the sound goes silent for 5 seconds. Click to enter your key.");
    I.licenceKey.onClick = [this]
    { sk::lic::showDialog (*this, d->proc.getName(), [this] (const juce::String& k) { return d->proc.activateLicense (k); }, [this] { d->licenceKey.setVisible (false); }); };
    place (I.licenceKey, R (290, 109, 86, 24));
    I.licenceKey.setVisible (! I.proc.licensed.load());

    // ---- INPUT and OUTPUT heads
    place (I.pwActive, R (94, 162, 20, 20));
    I.pwActive.isOn = [this] { return ! d->bypassed(); };
    I.pwActive.onClick = [this] { if (auto* b = d->proc.state->getParameter ("bypass")) { b->beginChangeGesture(); b->setValueNotifyingHost (b->getValue() < 0.5f ? 1.0f : 0.0f); b->endChangeGesture(); } };
    place (I.pwLfe, R (886, 162, 20, 20));
    I.pwLfe.isOn = [this] { return d->proc.getParam (pBass) > 0.5f; };
    I.pwLfe.onClick = [this]
    {
        PRef r (d->proc, pBass); r.begin();
        if (d->proc.getParam (pBass) > 0.5f) { d->keepBass = d->proc.getParam (pBass); r.prm->setValueNotifyingHost (r.prm->convertTo0to1 (0.0f)); }
        else r.prm->setValueNotifyingHost (r.prm->convertTo0to1 (d->keepBass > 0.5f ? d->keepBass : d->proc.info (pBass).def));
        r.end();
    };
    place (I.resetL, R (262, 163, 60, 18));
    I.resetL.onClick = [this] { for (int i : { pFront, pFrontTake, pPunch }) PRef (d->proc, i).reset(); };
    place (I.resetR, R (681, 163, 60, 18));
    I.resetR.onClick = [this] { for (int i : { pSurHp, pLevel, pCross, pBass, pRearDark }) PRef (d->proc, i).reset(); };

    // ---- the two curve displays
    place (I.viewIn, R (68, 188, 280, 187));
    place (I.viewOut, R (655, 188, 277, 187));

    // ---- the rows of dials under them
    auto knob = [&] (int idx, const juce::String& name, float cx, float cy, float rad, juce::Colour c)
    { auto k = std::make_unique<BKnob> (proc, idx, name, rad, c); k->placeAt (cx + kOX, cy + kOY); addAndMakeVisible (*k); d->knobs.push_back (std::move (k)); };
    auto icon = [&] (int idx, const juce::String& g, const juce::String& name, float cx, float cy, juce::Colour c)
    { auto k = std::make_unique<IconKnob> (proc, idx, g, name, c); k->placeAt (cx + kOX, cy + kOY); addAndMakeVisible (*k); d->icons.push_back (std::move (k)); return d->icons.back().get(); };
    const float yL = 420.0f;
    I.sourceIcon = icon (-1, "source", "Source", 102, yL, gold());
    I.sourceIcon->setTooltip (proc.paramHelp (pSource));
    I.sourceIcon->setMouseCursor (juce::MouseCursor::PointingHandCursor);
    I.sourceIcon->readout = [this] { return juce::String (kSourceNames[juce::jlimit (0, 3, juce::roundToInt (d->proc.getParam (pSource)))]).upToFirstOccurrenceOf (" ", false, false).toUpperCase(); };
    I.sourceIcon->onTap = [this] { d->proc.setParamFromUi (pSource, (float) ((juce::roundToInt (d->proc.getParam (pSource)) + 1) % 4)); };
    knob (pFront, "Front", 154, yL, 15, gold());
    knob (pFrontTake, "Take", 209, yL, 15, gold());
    knob (pPunch, "Punch", 260, yL, 15, gold());
    I.heardIcon = icon (-1, "heard", "Heard", 309, yL, blood());
    I.heardIcon->setTooltip ("What Canopy hears the input as: stereo, quad or mono.");
    I.heardIcon->readout = [this] { return ! d->haveView ? juce::String ("-") : juce::String (d->view.source == 1 ? "QUAD" : (d->view.source == 2 ? "MONO" : "STEREO")); };

    icon (pSurHp, "hipass", "Hi-Pass", 700, yL, gold());
    knob (pLevel, "Level", 742, yL, 15, ink());
    knob (pCross, "Freq", 796, yL, 15, ink());
    knob (pBass, "Bass", 848, yL, 15, ink());
    icon (pRearDark, "lopass", "Lo-Pass", 895, yL, blood());

    // ---- the rings and the readouts under them
    I.rings.setBounds (juce::roundToInt (500.0f + kOX - Rings::c()), juce::roundToInt (312.0f + kOY - Rings::c()), 260, 260);
    addAndMakeVisible (I.rings);
    auto readout = [&] (int idx, const juce::String& name, float cx, juce::Colour c, int shape)
    { auto r = std::make_unique<Readout> (proc, idx, name, c, shape); r->setBounds (juce::roundToInt (cx - 40.0f + kOX), juce::roundToInt (432.0f + kOY), 80, 56); addAndMakeVisible (*r); d->readouts.push_back (std::move (r)); };
    readout (pSurround, "Surround", 429, moss(), 0);
    readout (pRoom, "Room", 500, gold(), 1);
    readout (pCentre, "Centre", 571, blood(), 2);

    // ---- along the foot
    const float yB = 566.0f;
    knob (pDepth, "Depth", 200, yB, 21, moss()); knob (pDecorr, "Decorrelation", 280, yB, 21, moss());
    knob (pRoomSize, "Size", 460, yB, 21, gold()); knob (pRoomDecay, "Decay", 540, yB, 21, gold());
    knob (pMovement, "Movement", 770, yB, 21, blood());

    startTimerHz (30);
}

CanopyWindow::~CanopyWindow() { stopTimer(); setLookAndFeel (nullptr); }

void CanopyWindow::timerCallback()
{
    auto& I = *d;
    if (I.proc.copyView (I.view)) I.haveView = true;
    const auto& v = I.view;
    for (int b = 0; b < 4; ++b)
    {
        const float db = I.haveView ? 20.0f * std::log10 (juce::jmax (1.0e-5f, v.bandIn[b] / 3.0f)) : -90.0f;
        I.live.bandDb[b] += (juce::jmax (-90.0f, db) - I.live.bandDb[b]) * 0.2f;
    }
    for (int i = 0; i < 8; ++i)
    {
        const float t = I.haveView ? juce::jlimit (0.0f, 1.0f, std::sqrt (v.ch[i]) * 1.1f) : 0.0f;
        I.lampSm[i] += (t - I.lampSm[i]) * (t > I.lampSm[i] ? 0.5f : 0.12f);
        I.live.lamp[i] = I.lampSm[i];
    }
    I.live.have = I.haveView; I.live.bus = I.haveView && v.surroundBus; I.live.rears = I.haveView && v.rears; I.live.bypass = I.bypassed(); I.live.source = v.source;
    I.viewIn.repaint(); I.viewOut.repaint();
    I.rings.refresh(); I.rings.repaint();
    for (auto& k : I.knobs) k->refresh();
    for (auto& k : I.icons) k->refresh();
    for (auto& r : I.readouts) r->refresh();
    I.presetBar.refresh(); I.pillSource.refresh(); I.pillTrack.refresh();
    I.pwActive.repaint(); I.pwLfe.repaint();
    const int pi = I.proc.getPresetIndex();
    I.rings.setSigilName (juce::isPositiveAndBelow (pi, I.proc.numPresets()) ? I.proc.presetName (pi) : juce::String());
    if (I.licenceKey.isVisible() && I.proc.licensed.load()) I.licenceKey.setVisible (false);
}

//==============================================================================
void CanopyWindow::paint (juce::Graphics& g)
{
    auto& I = *d;
    grimoire::background (g, getLocalBounds().toFloat());

    // the panel: soot with a hairline, gold corners
    grimoire::panel (g, I.panel, 3.0f);
    {
        const auto r = I.panel.reduced (6.0f);
        g.setColour (gold().withAlpha (0.55f));
        for (int sx : { 0, 1 })
            for (int sy : { 0, 1 })
            {
                const float x = sx ? r.getRight() : r.getX(), y = sy ? r.getBottom() : r.getY(), dx = sx ? -12.0f : 12.0f, dy = sy ? -12.0f : 12.0f;
                g.drawLine (x, y, x + dx, y, 1.2f); g.drawLine (x, y, x, y + dy, 1.2f);
            }
    }
    // the logo and the rule under the header
    grimoire::star (g, Pt (101, 122).x, Pt (101, 122).y, 6.0f, moss());
    {
        const auto f = F (30.0f, 0.10f);
        const juce::String head = "CANOP";
        const float w = juce::GlyphArrangement::getStringWidth (f, head);
        const auto p = Pt (116, 104);
        g.setFont (f); g.setColour (ink());
        g.drawText (head, juce::Rectangle<float> (p.x, p.y, w + 4.0f, 36.0f), juce::Justification::centredLeft, false);
        g.setColour (moss());
        g.drawText ("Y", juce::Rectangle<float> (p.x + w, p.y, 30.0f, 36.0f), juce::Justification::centredLeft, false);
    }
    grimoire::ornament (g, Pt (92, 148).x, Pt (908, 148).x, Pt (92, 148).y, moss());

    // INPUT and OUTPUT
    g.setColour (ink()); g.setFont (F (14.0f, 0.14f));
    g.drawText ("INPUT", R (118, 160, 100, 22), juce::Justification::centredLeft, false);
    g.setColour (dim());
    g.drawText ("OUTPUT", R (776, 160, 100, 22), juce::Justification::centredRight, false);

    // the foot: a darker field, three groups, a coloured bar over each name
    g.setColour (gc::bg.darker (0.25f)); g.fillRoundedRectangle (I.foot, 2.0f);
    g.setColour (gc::lineSoft.brighter (0.3f)); g.drawRoundedRectangle (I.foot.reduced (0.5f), 2.0f, 1.0f);
    struct Grp { const char* t; float x; juce::Colour c; };
    for (const Grp& gr : { Grp { "SURROUND", 240.0f, moss() }, Grp { "ROOM", 500.0f, gold() }, Grp { "MOTION", 770.0f, blood() } })
    {
        const auto p = Pt (gr.x, 504);
        g.setColour (gr.c); g.fillRect (p.x - 9.0f, p.y, 18.0f, 2.0f);
        g.setColour (ink()); g.setFont (F (13.0f, 0.12f));
        g.drawText (gr.t, juce::Rectangle<float> (p.x - 80.0f, p.y + 8.0f, 160.0f, 18.0f), juce::Justification::centred, false);
    }
    for (float x : { 370.0f, 650.0f })
    {
        const auto p = Pt (x, 520);
        g.setGradientFill (juce::ColourGradient (gc::line.withAlpha (0.0f), p.x, p.y, gc::line, p.x, p.y + 48.0f, false));
        g.fillRect (p.x, p.y, 1.0f, 48.0f);
        g.setGradientFill (juce::ColourGradient (gc::line, p.x, p.y + 48.0f, gc::line.withAlpha (0.0f), p.x, p.y + 96.0f, false));
        g.fillRect (p.x, p.y + 48.0f, 1.0f, 48.0f);
    }

    grimoire::credit (g, juce::Rectangle<float> (20.0f, (float) kH - 28.0f, (float) kW - 40.0f, 18.0f), gc::muted, juce::Justification::centred);
}
