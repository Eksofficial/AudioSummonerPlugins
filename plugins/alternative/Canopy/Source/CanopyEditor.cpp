#include "CanopyEditor.h"
#include "SkHelp.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

using namespace cny;

namespace
{
    // 1.12.0: the look is a blend of the rings window and the slate of Apothecary and Pan71: the same flat slate ground, panels and thin
    // borders as those windows, with Canopy's moss for the surround, a warm amber for the room and a soft red for the centre.
    namespace gc
    {
        inline const juce::Colour bg (0xff18191c), bg2 (0xff202226), line (0xff30333a), lineSoft (0xff25272d), fg (0xffd5d8de), muted (0xff8b909b),
                                  glow (0xff1d1e22), bone (0xffd29a4a), blood (0xffd05a4a);
    }

    // The mockup's geometry (900 x 624) is used as drawn.
    constexpr float kOX = 0.0f, kOY = 0.0f;
    inline juce::Rectangle<float> R (float x, float y, float w, float h) { return { x + kOX, y + kOY, w, h }; }
    inline juce::Point<float> Pt (float x, float y) { return { x + kOX, y + kOY }; }

    // Canopy's accents on the Grimoire soot: moss for the surround, old gold for the room, blood for the centre (the kit's three accents, one per group)
    inline juce::Colour moss()   { return juce::Colour (0xff93b552); }
    inline juce::Colour mossHi() { return juce::Colour (0xffb4d870); }
    inline juce::Colour gold()   { return gc::bone; }
    inline juce::Colour blood()  { return gc::blood; }
    inline juce::Colour ink()    { return gc::fg; }
    inline juce::Colour dim()    { return gc::muted; }

    inline juce::Font F (float px, float kern = 0.0f) { return grimoire::body (px, true).withExtraKerningFactor (kern * 0.6f); }   // slate small capitals (Apothecary's weight)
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
        float lfe = 0.0f, centre = 0.0f, sur = 0.0f, amb = 0.0f;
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
    // the plate: the band display (four glows added together), the grey silhouette of the input, the engine's three crossovers, the
    // response curves of the surrounds and the LFE with three nodes you drag sideways
    class PlateView : public juce::Component
    {
    public:
        static constexpr int kW = 730, kH = 206, kBars = 70;
        std::function<void (int)> onNode;            // a node was grabbed: its parameter
        PlateView (sk::SkProcessorBase& p, const Live& l) : proc (p), live (l), glow (juce::Image::ARGB, kW, kH, true)
        {
            juce::Random rnd (4242);
            for (int i = 0; i < kBars; ++i) { tex[i] = 0.5f + 0.5f * rnd.nextFloat(); ph[i] = rnd.nextFloat() * 6.28f; }
        }
        static float FX (float f) { return (std::log10 (f) - std::log10 (30.0f)) / (std::log10 (14000.0f) - std::log10 (30.0f)) * (float) kW; }
        static float XF (float x) { return std::pow (10.0f, std::log10 (30.0f) + juce::jlimit (0.0f, 1.0f, x / (float) kW) * (std::log10 (14000.0f) - std::log10 (30.0f))); }
        static float DB (float d) { return juce::jlimit (24.0f, (float) kH - 26.0f, 24.0f + (-d - 12.0f) / 38.0f * ((float) kH - 56.0f)); }

        void paint (juce::Graphics& g) override
        {
            const float W = (float) kW, H = (float) kH, t = (float) juce::Time::getMillisecondCounterHiRes() * 0.001f;
            static const float fl[8] = { 50, 100, 250, 500, 1000, 2500, 5000, 10000 };
            static const char* ft[8] = { "50", "100", "250", "500", "1K", "2.5K", "5K", "10K" };
            g.setFont (B (8.5f));
            for (int i = 0; i < 8; ++i)
            {
                const float x = FX (fl[i]);
                g.setColour (dim()); g.drawText (ft[i], juce::Rectangle<float> (x - 18.0f, 6.0f, 36.0f, 11.0f), juce::Justification::centred, false);
                g.setColour (gc::lineSoft.brighter (0.2f));
                for (float y = 20.0f; y < H - 12.0f; y += 6.0f) g.fillRect (x - 0.5f, y, 1.0f, 2.0f);
            }
            // the engine's three crossovers
            static const struct { float f; const char* t; } splits[3] = { { 180.0f, "1 | 2 \xc2\xb7 180" }, { 900.0f, "2 | 3 \xc2\xb7 900" }, { 4500.0f, "3 | 4 \xc2\xb7 4500" } };
            for (const auto& s : splits)
            {
                g.setColour (moss().withAlpha (0.5f));
                for (float y = 34.0f; y < H - 12.0f; y += 7.0f) g.fillRect (FX (s.f) - 0.5f, y, 1.0f, 3.0f);
                g.setColour (moss().withAlpha (0.8f)); g.setFont (B (9.0f));
                g.drawText (juce::String::fromUTF8 (s.t), juce::Rectangle<float> (FX (s.f) + 4.0f, 32.0f, 90.0f, 12.0f), juce::Justification::centredLeft, false);
            }
            // the silhouette of the sound
            const float bw = W / (float) kBars;
            g.setColour (dim().withAlpha (0.2f));
            for (int i = 0; i < kBars; ++i)
            {
                const float f = 30.0f * std::pow (14000.0f / 30.0f, (float) i / (float) kBars);
                const float y = DB (bandAt (f) - 4.0f - 8.0f * (1.0f - tex[i]) + 1.5f * std::sin (t * 4.0f + ph[i]));
                if (! live.bypass && y < H - 27.0f) g.fillRect ((float) i * bw, y, bw * 0.7f, H - 12.0f - y);
            }
            g.setColour (ink().withAlpha (0.08f)); g.setFont (F (26.0f));
            g.drawText ("CANOPY", juce::Rectangle<float> (0.0f, 36.0f, W, 34.0f), juce::Justification::centred, false);
            drawGlow();
            g.setColour (juce::Colours::black);   // (an image is drawn with the current colour's alpha)
            g.drawImageAt (glow, 0, 0);
            // the curves and their nodes
            strokeCurve (g, [this] (float f) { return surDb (f); }, ink(), 1.3f);
            strokeCurve (g, [this] (float f) { return lfeDb (f); }, juce::Colour (0xff6fae9a), 1.3f);
            updateNodes();
            for (const auto& n : nodes) diamond (g, { FX (n.f), n.y }, 6.0f, n.col, ink());
        }

        void mouseMove (const juce::MouseEvent& e) override { if (active < 0) setMouseCursor (nodeAt (e.position) >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            const int n = nodeAt (e.position);
            if (n < 0) return;
            active = n; ref = std::make_unique<PRef> (proc, nodes[(size_t) n].param); ref->begin();
            if (onNode) onNode (nodes[(size_t) n].param);
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (active < 0 || ! ref) return;
            const float f = XF (e.position.x);
            if (active == 0) ref->setNorm (std::log (juce::jlimit (60.0f, 400.0f, f) / 60.0f) / std::log (400.0f / 60.0f));
            else if (active == 1) ref->setNorm ((juce::jlimit (40.0f, 140.0f, f) - 40.0f) / 100.0f);
            else ref->setNorm ((9500.0f - 1500.0f * proc.getParam (pDepth) / 100.0f - juce::jlimit (3500.0f, 9500.0f, f)) / 5500.0f);
        }
        void mouseUp (const juce::MouseEvent&) override { if (active >= 0 && ref) ref->end(); active = -1; ref.reset(); }
        void mouseDoubleClick (const juce::MouseEvent& e) override { const int n = nodeAt (e.position); if (n >= 0) PRef (proc, nodes[(size_t) n].param).reset(); }

    private:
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
        static float hp (float f, float fc) { return 1.0f / std::sqrt (1.0f + std::pow (fc / f, 4.0f)); }
        static float lp (float f, float fc, float n) { return 1.0f / std::sqrt (1.0f + std::pow (f / fc, n)); }
        float lpFreq() const { return 9500.0f - 5500.0f * proc.getParam (pRearDark) / 100.0f - 1500.0f * proc.getParam (pDepth) / 100.0f; }
        float surDb (float f) const { return -22.0f + dbOf (hp (f, proc.getParam (pSurHp)) * lp (f, lpFreq(), 2.0f) * juce::jmax (0.05f, juce::jmin (1.2f, proc.getParam (pSurround) / 200.0f))) + proc.getParam (pLevel) * 0.5f; }
        float lfeDb (float f) const { return -20.0f + dbOf (lp (f, proc.getParam (pCross), 8.0f) * juce::jmax (0.05f, proc.getParam (pBass) / 100.0f * 1.4f + 0.15f)) + proc.getParam (pLevel) * 0.5f; }

        template <class Fn> void strokeCurve (juce::Graphics& g, Fn fn, juce::Colour c, float th)
        {
            std::vector<juce::Point<float>> pts;
            for (int i = 0; i <= 60; ++i) { const float f = 30.0f * std::pow (14000.0f / 30.0f, (float) i / 60.0f); pts.push_back ({ FX (f), DB (fn (f)) }); }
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
            for (size_t i = 0; i < nodes.size(); ++i) { const float dd = std::hypot (FX (nodes[i].f) - p.x, nodes[i].y - p.y); if (dd < bd) { bd = dd; best = (int) i; } }
            return best;
        }

        // four layers added the way a canvas 'lighter' blend adds them: the overlaps burn to yellow and white
        void drawGlow()
        {
            const float H = (float) kH, base = H - 12.0f, topMax = H - 74.0f;
            auto P = [this] (int i) { return proc.getParam (i); };
            const float wob = 1.0f + (float) std::sin (juce::Time::getMillisecondCounterHiRes() * 0.0008) * P (pMovement) / 400.0f, aa = live.bypass ? 0.25f : 1.0f;
            auto lv = [] (float v) { return 0.8f + 0.2f * juce::jlimit (0.0f, 1.0f, std::sqrt (v) * 1.2f); };   // the audio breathes the heights by up to 20 %
            struct Layer { float r, g, b, mu, sg, A, alpha; } L[4] = {
                { 111, 174, 154, std::log10 (P (pCross) * 0.6f), 0.2f, (P (pBass) > 0.5f ? 0.18f + P (pBass) / 100.0f * 0.75f : 0.02f) * wob * lv (live.lfe), 0.85f * aa },
                { 192, 80, 63, std::log10 (750.0f), 0.3f + P (pPunch) / 900.0f, (P (pCentre) / 100.0f * juce::jmin (1.5f, P (pFront) / 100.0f) * 0.85f + 0.06f) * lv (live.centre), 0.8f * aa },
                { 147, 181, 82, std::log10 (2800.0f - P (pDepth) * 8.0f), 0.34f + P (pDecorr) / 700.0f, (juce::jmin (1.2f, P (pSurround) / 200.0f * 1.5f) * 0.8f * wob + 0.04f) * lv (live.sur), 0.72f * aa },
                { 201, 164, 106, std::log10 (1100.0f), 0.5f + P (pRoomSize) / 400.0f, (P (pRoom) > 0.5f ? P (pRoom) / 100.0f * 0.7f * (0.6f + P (pRoomDecay) / 6.0f) : 0.0f) * lv (live.amb), 0.6f * aa } };
            float top[4];
            for (int k = 0; k < 4; ++k) top[k] = L[k].A * topMax;
            juce::Image::BitmapData bd (glow, juce::Image::BitmapData::readWrite);
            const float fMin = std::log10 (30.0f), fMax = std::log10 (14000.0f);
            auto grad = [] (float t) { return t < 0.6f ? 0.93f + (0.53f - 0.93f) * (t / 0.6f) : 0.53f + (0.07f - 0.53f) * ((t - 0.6f) / 0.4f); };
            float yc[4];
            for (int x = 0; x < kW; ++x)
            {
                const float lx = fMin + (float) x / (float) kW * (fMax - fMin);
                for (int k = 0; k < 4; ++k) { const float z = (lx - L[k].mu) / L[k].sg; yc[k] = base - top[k] * std::exp (-0.5f * z * z); }
                for (int y = 0; y < kH; ++y)
                {
                    float r = 0.0f, g2 = 0.0f, b = 0.0f, a = 0.0f;
                    if ((float) y < base)
                        for (int k = 0; k < 4; ++k)
                            if ((float) y >= yc[k] && top[k] > 1.0f)
                            {
                                const float al = grad (juce::jlimit (0.0f, 1.0f, ((float) y - (base - top[k])) / top[k])) * L[k].alpha;
                                r += L[k].r * al; g2 += L[k].g * al; b += L[k].b * al; a += al * 255.0f;
                            }
                    auto* px = (juce::PixelARGB*) (bd.getLinePointer (y) + (size_t) x * (size_t) bd.pixelStride);
                    px->setARGB ((juce::uint8) juce::jmin (255, (int) a), (juce::uint8) juce::jmin (255, (int) r), (juce::uint8) juce::jmin (255, (int) g2), (juce::uint8) juce::jmin (255, (int) b));
                }
            }
        }

        sk::SkProcessorBase& proc; const Live& live; juce::Image glow;
        float tex[kBars] {}, ph[kBars] {};
        std::vector<Node> nodes; std::unique_ptr<PRef> ref; int active = -1;
    };

    //==========================================================================
    // the strip at the right of the plate: the Source chips and the eight speaker lights
    class SidePanel : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        SidePanel (sk::SkProcessorBase& p, const Live& l) : ref (p, pSource), live (l) { setTooltip (p.paramHelp (pSource)); }
        void refresh() { const int v = juce::roundToInt (ref.value()); if (v != last) { last = v; repaint(); } }
        void paint (juce::Graphics& g) override
        {
            g.setColour (gc::lineSoft.brighter (0.3f)); g.fillRect (0.0f, 0.0f, 1.0f, (float) getHeight());
            g.setColour (dim()); g.setFont (F (10.0f, 0.14f));
            g.drawText ("THE SOURCE", juce::Rectangle<float> (14.0f, 7.0f, 110.0f, 14.0f), juce::Justification::centredLeft, false);
            static const char* names[4] = { "AUTO", "STEREO", "QUAD", "MONO" };
            const int cur = juce::roundToInt (ref.value());
            for (int i = 0; i < 4; ++i)
            {
                const juce::Rectangle<float> r (14.0f, 28.0f + 24.0f * (float) i, 100.0f, 20.0f);
                g.setColour (i == cur ? gold() : gc::line); g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);
                g.setColour (i == cur ? ink() : dim()); g.setFont (F (10.5f, 0.12f)); g.drawText (names[i], r, juce::Justification::centred, false);
            }
            static const struct { const char* n; float x, y; int ch; } lamp[8] = { { "L", 27, 138, 0 }, { "C", 62, 128, 2 }, { "R", 97, 138, 1 }, { "Ls", 13, 160, 4 }, { "Rs", 111, 160, 5 }, { "Lsr", 31, 186, 6 }, { "Rsr", 93, 186, 7 }, { "LFE", 62, 170, 3 } };
            for (const auto& l : lamp)
            {
                const bool here = ! live.have || l.ch < 2 || (live.bus && (l.ch < 6 || live.rears));
                const float v = live.lamp[l.ch];
                if (here && v > 0.02f) { g.setColour (mossHi().withAlpha (0.35f * v)); g.fillEllipse (l.x - 7.0f, l.y - 7.0f, 14.0f, 14.0f); }
                g.setColour (here ? juce::Colour (0xff4f6a2e).interpolatedWith (juce::Colour (0xffe2f4b4), v) : gc::line);
                g.fillEllipse (l.x - 4.5f, l.y - 4.5f, 9.0f, 9.0f);
                g.setColour (dim().withAlpha (here ? 0.9f : 0.45f)); g.setFont (B (8.0f));
                g.drawText (l.n, juce::Rectangle<float> (l.x - 15.0f, l.y + 4.0f, 30.0f, 10.0f), juce::Justification::centred, false);
            }
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! e.mouseWasClicked() || e.x < 14 || e.x > 114) return;
            const int i = (e.y - 28) / 24;
            if (i >= 0 && i < 4 && e.y < 28 + 24 * 4) ref.proc.setParamFromUi (pSource, (float) i);
        }
        void mouseMove (const juce::MouseEvent& e) override { setMouseCursor (e.x >= 14 && e.x <= 114 && e.y >= 28 && e.y < 124 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); }
    private:
        PRef ref; const Live& live; int last = -1;
    };

    //==========================================================================
    // a macro card: one ring (a channel between two hairlines, a thick arc from six o'clock round the left, a diamond at its end), the value, the line under it
    class MacroCard : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<void()> onSelect;
        bool selected = false;
        MacroCard (sk::SkProcessorBase& p, int index, const juce::String& title, const juce::String& sub, juce::Colour c, int shape, std::function<juce::String()> detail)
            : proc (p), ref (p, index), name (title), subtitle (sub), colour (c), kind (shape), detailFn (std::move (detail))
        { setTooltip (p.paramHelp (index)); setWantsKeyboardFocus (true); }
        void refresh() { const auto t = ref.text() + detailFn(); if (t != last) { last = t; repaint(); } }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setColour (gc::bg2); g.fillRoundedRectangle (b, 3.0f);
            if (selected) { g.setColour (moss().withAlpha (0.07f)); g.fillRoundedRectangle (b.reduced (1.0f), 3.0f); }
            g.setColour (selected ? moss() : gc::line); g.drawRoundedRectangle (b.reduced (0.5f), 3.0f, 1.0f);
            if (hasKeyboardFocus (false)) { g.setColour (moss()); g.drawRoundedRectangle (b.reduced (2.5f), 3.0f, 1.0f); }
            g.setColour (gold()); g.setFont (F (12.0f, 0.2f));
            g.drawText (name, juce::Rectangle<float> (0.0f, 8.0f, b.getWidth(), 16.0f), juce::Justification::centred, false);
            const juce::Point<float> c (100.0f, 109.0f);
            g.setColour (gc::line); g.drawEllipse (c.x - 68.0f, c.y - 68.0f, 136.0f, 136.0f, 1.0f);
            for (int i = 0; i < 48; ++i)
            {
                const float a = (float) i / 48.0f * juce::MathConstants<float>::twoPi, r0 = 68.0f, r1 = i % 4 == 0 ? 73.0f : 70.5f;
                g.drawLine (c.x + r0 * std::sin (a), c.y - r0 * std::cos (a), c.x + r1 * std::sin (a), c.y - r1 * std::cos (a), 1.0f);
            }
            g.setColour (gc::bg.darker (0.35f)); g.drawEllipse (c.x - 50.0f, c.y - 50.0f, 100.0f, 100.0f, 15.0f);
            g.setColour (gc::lineSoft.brighter (0.3f)); g.drawEllipse (c.x - 57.5f, c.y - 57.5f, 115.0f, 115.0f, 1.0f); g.drawEllipse (c.x - 42.5f, c.y - 42.5f, 85.0f, 85.0f, 1.0f);
            const float n = juce::jmax (0.004f, ref.norm());
            const float a0 = juce::MathConstants<float>::pi, a1 = a0 + juce::degreesToRadians (240.0f) * n;
            juce::Path arc; arc.addCentredArc (c.x, c.y, 50.0f, 50.0f, 0.0f, a0, a1, true);
            g.setColour (colour.withAlpha (0.16f)); g.strokePath (arc, juce::PathStrokeType (20.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
            g.setColour (colour); g.strokePath (arc, juce::PathStrokeType (15.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
            diamond (g, { c.x + 50.0f * std::sin (a1), c.y - 50.0f * std::cos (a1) }, 3.5f, ink(), gc::bg);
            juce::Path glyphP;
            if (kind == 0) glyphP.addPolygon (c, 4, 12.0f, 0.0f);
            else if (kind == 1) glyphP.addPolygon (c, 6, 12.0f, 0.0f);
            else glyphP.addTriangle (c.x - 10.0f, c.y + 9.0f, c.x + 10.0f, c.y + 9.0f, c.x + 10.0f, c.y - 11.0f);
            g.setColour (colour.withAlpha (0.9f)); g.fillPath (glyphP);
            g.setFont (B (22.0f, true)); g.setColour (colour);
            g.drawText (ref.text().replace (" ", ""), juce::Rectangle<float> (0.0f, 196.0f, b.getWidth(), 28.0f), juce::Justification::centred, false);
            g.setColour (dim()); g.setFont (grimoire::italic (12.0f));
            g.drawText (subtitle, juce::Rectangle<float> (0.0f, 250.0f, b.getWidth(), 16.0f), juce::Justification::centred, false);
            g.setFont (grimoire::italic (11.0f));
            g.drawText (detailFn(), juce::Rectangle<float> (0.0f, 268.0f, b.getWidth(), 14.0f), juce::Justification::centred, false);
        }
        bool hitTest (int, int) override { return true; }
        void mouseDown (const juce::MouseEvent&) override { grabKeyboardFocus(); startN = ref.norm(); ref.begin(); dragging = true; }
        void mouseDrag (const juce::MouseEvent& e) override { if (dragging && e.getDistanceFromDragStart() > 2) { ref.setNorm (startN - (float) e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.0012f : 0.006f)); moved = true; } }
        void mouseUp (const juce::MouseEvent&) override { if (dragging) ref.end(); dragging = false; if (! moved && onSelect) onSelect(); moved = false; }
        void mouseDoubleClick (const juce::MouseEvent&) override { ref.reset(); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { ref.step (w.deltaY > 0 ? 0.02f : -0.02f); }
        bool keyPressed (const juce::KeyPress& k) override
        {
            if (k == juce::KeyPress::upKey || k == juce::KeyPress::rightKey) { ref.step (0.02f); return true; }
            if (k == juce::KeyPress::downKey || k == juce::KeyPress::leftKey) { ref.step (-0.02f); return true; }
            if (k == juce::KeyPress::returnKey || k == juce::KeyPress::spaceKey) { if (onSelect) onSelect(); return true; }
            return false;
        }
        void focusGained (FocusChangeType) override { repaint(); }
        void focusLost (FocusChangeType) override { repaint(); }
    private:
        sk::SkProcessorBase& proc; PRef ref; juce::String name, subtitle, last; juce::Colour colour; int kind; std::function<juce::String()> detailFn;
        float startN = 0.0f; bool dragging = false, moved = false;
    };

    //==========================================================================
    // the detail card: four tabs (Centre, Surround, Room, Low) and the dials of the one chosen
    class DetailCard : public juce::Component
    {
    public:
        std::function<void (int)> onTab;
        DetailCard (sk::SkProcessorBase& p) : proc (p)
        {
            struct K { int tab; int param; const char* name; int col, row; };
            static const K ks[] = {
                { 0, pFront, "Front", 0, 0 }, { 0, pPunch, "Punch", 1, 0 }, { 0, pFrontTake, "Take from front", 2, 0 },
                { 1, pDepth, "Depth", 0, 0 }, { 1, pRearDark, "Rear dark", 1, 0 }, { 1, pSurHp, "Low-cut", 2, 0 }, { 1, pDecorr, "Decorrelation", 0, 1 }, { 1, pMovement, "Movement", 1, 1 },
                { 2, pRoomSize, "Size", 0, 0 }, { 2, pRoomDecay, "Decay", 1, 0 },
                { 3, pBass, "Bass", 0, 0 }, { 3, pCross, "Crossover", 1, 0 }, { 3, pLevel, "Level", 2, 0 } };
            static const juce::uint32 cols[4] = { 0xffa8463c, 0xff93b552, 0xffc9a46a, 0xff6fae9a };
            for (const auto& k : ks)
            {
                auto kn = std::make_unique<BKnob> (p, k.param, k.name, 21.0f, juce::Colour (cols[k.tab]));
                kn->placeAt (40.0f + 78.0f * (float) k.col, 84.0f + 100.0f * (float) k.row);
                addChildComponent (*kn); owner.push_back (k.tab); knobs.push_back (std::move (kn));
            }
            for (int i = 2; i < 4; ++i)
            {
                auto b = std::make_unique<GlyphBtn> ("power", juce::String(), true, i == 2 ? "Room on / off (Room is set to 0 and back)." : "LFE on / off (Bass is set to 0 and back).");
                const int idx = i == 2 ? pRoom : pBass; float* keep = i == 2 ? &keepRoom : &keepBass;
                b->isOn = [this, idx] { return proc.getParam (idx) > 0.5f; };
                b->onClick = [this, idx, keep]
                {
                    PRef r (proc, idx); r.begin();
                    if (proc.getParam (idx) > 0.5f) { *keep = proc.getParam (idx); r.prm->setValueNotifyingHost (r.prm->convertTo0to1 (0.0f)); }
                    else r.prm->setValueNotifyingHost (r.prm->convertTo0to1 (*keep > 0.5f ? *keep : proc.info (idx).def));
                    r.end();
                };
                b->setBounds (206, 36, 20, 20); addChildComponent (*b); powers[i - 2] = std::move (b);
            }
            setTab (1);
        }
        void setTab (int t)
        {
            tab = t;
            for (size_t i = 0; i < knobs.size(); ++i) knobs[i]->setVisible (owner[i] == t);
            powers[0]->setVisible (t == 2); powers[1]->setVisible (t == 3);
            repaint();
        }
        int getTab() const { return tab; }
        void refresh() { for (auto& k : knobs) if (k->isVisible()) k->refresh(); powers[0]->repaint(); powers[1]->repaint(); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setColour (gc::bg2); g.fillRoundedRectangle (b, 3.0f);
            g.setColour (moss()); g.drawRoundedRectangle (b.reduced (0.5f), 3.0f, 1.0f);
            static const char* names[4] = { "CENTRE", "SURROUND", "ROOM", "LOW" };
            g.setColour (gc::lineSoft.brighter (0.3f)); g.fillRect (0.0f, 30.0f, b.getWidth(), 1.0f);
            for (int i = 0; i < 4; ++i)
            {
                const juce::Rectangle<float> r (b.getWidth() / 4.0f * (float) i, 0.0f, b.getWidth() / 4.0f, 30.0f);
                g.setColour (i == tab ? ink() : dim()); g.setFont (F (10.0f, 0.04f));
                g.drawText (names[i], r, juce::Justification::centred, false);
                if (i == tab) { g.setColour (moss()); g.fillRect (r.getX() + r.getWidth() * 0.24f, 29.0f, r.getWidth() * 0.52f, 2.0f); }
            }
            static const char* foot[4] = { "the voice", "behind you", "the room", "the LFE" };
            static const char* sub[4] = { "what stays in front", "drag the nodes on the plate too", "air behind you", "and the way out" };
            g.setColour (ink()); g.setFont (F (12.0f, 0.16f));
            g.drawText (juce::String (foot[tab]).toUpperCase(), juce::Rectangle<float> (0.0f, 262.0f, b.getWidth(), 16.0f), juce::Justification::centred, false);
            g.setColour (dim()); g.setFont (grimoire::italic (11.0f));
            g.drawText (sub[tab], juce::Rectangle<float> (0.0f, 278.0f, b.getWidth(), 14.0f), juce::Justification::centred, false);
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (e.mouseWasClicked() && e.y < 30) { const int i = juce::jlimit (0, 3, (int) (e.x / (getWidth() / 4.0f))); if (onTab) onTab (i); }
        }
    private:
        sk::SkProcessorBase& proc;
        std::vector<std::unique_ptr<BKnob>> knobs; std::vector<int> owner; std::unique_ptr<GlyphBtn> powers[2];
        int tab = 1; float keepRoom = 35.0f, keepBass = 50.0f;
    };

    class BypassPill : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit BypassPill (sk::SkProcessorBase& p) : proc (p) { setTooltip ("Pass the sound through untouched."); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        bool on() const { auto* b = proc.state->getParameter ("bypass"); return b != nullptr && b->getValue() > 0.5f; }
        void refresh() { const bool o = on(); if (o != last) { last = o; repaint(); } }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setColour (gc::bg); g.fillRoundedRectangle (b, 2.0f);
            g.setColour (on() ? blood() : gc::line); g.drawRoundedRectangle (b.reduced (0.5f), 2.0f, 1.0f);
            g.setColour (on() ? blood().brighter (0.6f) : dim()); g.setFont (F (10.5f, 0.1f));
            g.drawText ("BYPASS", b, juce::Justification::centred, false);
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! e.mouseWasClicked()) return;
            if (auto* prm = proc.state->getParameter ("bypass")) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->getValue() < 0.5f ? 1.0f : 0.0f); prm->endChangeGesture(); }
        }
    private:
        sk::SkProcessorBase& proc; bool last = false;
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
    sk::ui::ArrowButton undoButton { false }, redoButton { true };
    Live live;
    cny::Dsp::View view {};
    bool haveView = false;
    float lampSm[8] {};
    int touchTicks = 0;

    PresetBar presetBar;
    Pill pillSource { "SOURCE", true, "What Canopy treats the input as. Auto notices a quad file." }, pillTrack { "TRACK", false, "The track's layout. Canopy needs a 5.1 or 7.1 track to upmix into." };
    BypassPill bypass;
    juce::TextButton licenceKey { "ENTER KEY" };
    PlateView plate;
    SidePanel side;
    std::vector<std::unique_ptr<MacroCard>> macros;
    DetailCard detail;

    explicit Impl (CanopyProcessor& p)
        : proc (p), presetBar (p), bypass (p), plate (p, live), side (p, live), detail (p) {}

    std::vector<float> snapshot() const
    {
        std::vector<float> v ((size_t) proc.numParams() + 3);
        for (int i = 0; i < (int) v.size(); ++i) v[(size_t) i] = proc.getParam (i);
        return v;
    }
    void trackUndo()
    {
        auto cur = snapshot();
        auto& snap = proc.undoSnap;
        if (snap.size() != cur.size()) snap = cur;
        if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) return;
        if (juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0) { touchTicks = 30; return; }
        if (cur != snap)
        {
            if (touchTicks > 0) { proc.undoStack.push_back (snap); if (proc.undoStack.size() > 100) proc.undoStack.erase (proc.undoStack.begin()); proc.redoStack.clear(); }
            snap = cur;
        }
        if (touchTicks > 0) --touchTicks;
        undoButton.setEnabled (! proc.undoStack.empty()); redoButton.setEnabled (! proc.redoStack.empty());
    }
    void stepUndo (bool back)
    {
        auto& from = back ? proc.undoStack : proc.redoStack;
        auto& to = back ? proc.redoStack : proc.undoStack;
        if (from.empty()) return;
        const auto target = from.back(); from.pop_back(); to.push_back (snapshot());
        for (int i = 0; i < (int) target.size(); ++i) if (target[(size_t) i] != proc.getParam (i)) proc.setParamFromUi (i, target[(size_t) i]);
        proc.undoSnap = snapshot(); touchTicks = 0;
        undoButton.setEnabled (! proc.undoStack.empty()); redoButton.setEnabled (! proc.redoStack.empty());
    }
};

CanopyWindow::CanopyWindow (CanopyProcessor& p) : d (std::make_unique<Impl> (p))
{
    auto& I = *d;
    skc::applyStyle();
    I.lnf.refresh();
    setLookAndFeel (&I.lnf);
    setSize (kW, kH);
    setWantsKeyboardFocus (true);
    addMouseListener (this, true);   // to know when you touched something (for Undo)
    auto& proc = static_cast<sk::SkProcessorBase&> (p);
    CanopyWindow* const self = this;   // (MSVC reads `this` in the init-capture of a lambda inside a lambda as the outer lambda)
    auto place = [this] (juce::Component& c, juce::Rectangle<float> r) { c.setBounds (r.toNearestInt()); addAndMakeVisible (c); };

    // ---- header: undo and redo, source, track, bypass, help, the preset bar
    I.undoButton.onClick = [this] { d->stepUndo (true); };  I.redoButton.onClick = [this] { d->stepUndo (false); };
    I.undoButton.setTooltip ("Undo (Ctrl/Cmd + Z)"); I.redoButton.setTooltip ("Redo (Ctrl/Cmd + Shift + Z)");
    place (I.undoButton, R (196, 15, 34, 26)); place (I.redoButton, R (236, 15, 34, 26));
    place (I.pillSource, R (306, 15, 124, 26));
    I.pillSource.value = [this] { return juce::String (kSourceNames[juce::jlimit (0, 3, juce::roundToInt (d->proc.getParam (pSource)))]).upToFirstOccurrenceOf (" ", false, false).toUpperCase(); };
    I.pillSource.onClick = [this]
    {
        juce::PopupMenu m; const int cur = juce::roundToInt (d->proc.getParam (pSource));
        for (int i = 0; i < 4; ++i) m.addItem (i + 1, kSourceNames[i], true, i == cur);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&d->pillSource), [this] (int r) { if (r > 0) d->proc.setParamFromUi (pSource, (float) (r - 1)); });
    };
    place (I.pillTrack, R (436, 15, 78, 26));
    I.pillTrack.value = [this] { return ! d->haveView ? juce::String ("-") : (! d->view.surroundBus ? juce::String ("not 5.1") : juce::String (d->view.rears ? "7.1" : "5.1")); };
    place (I.bypass, R (520, 15, 66, 26));
    place (I.helpButton, R (592, 15, 26, 26));
    I.helpButton.accent = [] { return moss(); }; I.helpButton.ink = [] { return ink(); }; I.helpButton.edge = [] { return gc::line; }; I.helpButton.fill = [] { return gc::bg; };
    place (I.presetBar, R (630, 14, 250, 28));
    I.presetBar.onStep = [this] (int s) { auto& pr = d->proc; const int n = pr.numPresets(); if (n > 0) { const int from = juce::isPositiveAndBelow (pr.getPresetIndex(), n) ? pr.getPresetIndex() : (s > 0 ? -1 : 0); pr.applyPreset ((from + s + n) % n); } };
    I.presetBar.onMenu = [this, self]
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
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&d->presetBar).withMinimumWidth (250).withMaximumNumColumns (2), [this, self, cur] (int r)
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
                w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<CanopyWindow> (self), w] (int res)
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
                w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<CanopyWindow> (self), cur] (int res)
                { if (safe != nullptr && res == 1) safe->d->proc.deleteUserPreset (cur); }), true);
            }
            else if (r == 100004) { auto folder = pr2.userPresetFolder(); folder.createDirectory(); folder.startAsProcess(); }
        });
    };

    I.proc.recheckLicense();
    I.licenceKey.setColour (juce::TextButton::buttonColourId, gc::bg);
    I.licenceKey.setColour (juce::TextButton::textColourOffId, blood().brighter (0.4f));
    I.licenceKey.setTooltip ("This copy isn't activated: every 50 seconds the sound goes silent for 5 seconds. Click to enter your key.");
    I.licenceKey.onClick = [this]
    { sk::lic::showDialog (*this, d->proc.getName(), [this] (const juce::String& k) { return d->proc.activateLicense (k); }, [this] { d->licenceKey.setVisible (false); }); };
    place (I.licenceKey, R (24, 596, 86, 22));
    I.licenceKey.setVisible (! I.proc.licensed.load());

    // ---- the plate and its strip
    place (I.plate, R (21, 67, (float) PlateView::kW, (float) PlateView::kH));
    place (I.side, R (751, 67, 128, (float) PlateView::kH));
    I.plate.onNode = [this] (int param) { selectTab (param == pCross ? 3 : 1); };

    // ---- three macro cards and the detail card
    auto macro = [&] (int idx, const juce::String& title, const juce::String& sub, juce::Colour c, int shape, float x, int tabIndex, std::function<juce::String()> detail)
    {
        auto m = std::make_unique<MacroCard> (proc, idx, title, sub, c, shape, std::move (detail));
        m->setBounds (juce::roundToInt (x), 286, 200, 300); m->onSelect = [this, tabIndex] { selectTab (tabIndex); };
        addAndMakeVisible (*m); d->macros.push_back (std::move (m));
    };
    macro (pCentre, "I CENTRE", "what is taken forward", blood(), 0, 20, 0, [this] { return "punch " + juce::String (juce::roundToInt (d->proc.getParam (pPunch))) + " %"; });
    macro (pSurround, "II SURROUND", "what goes behind", moss(), 1, 228, 1, [this] { return "depth " + juce::String (juce::roundToInt (d->proc.getParam (pDepth))) + " %"; });
    macro (pRoom, "III ROOM", "air behind you", gold(), 2, 436, 2, [this] { return juce::String (d->proc.getParam (pRoomDecay), 2) + " s decay"; });
    I.detail.setBounds (644, 286, 236, 300); addAndMakeVisible (I.detail);
    I.detail.onTab = [this] (int t) { selectTab (t); };
    selectTab (1);

    startTimerHz (30);
}

CanopyWindow::~CanopyWindow() { stopTimer(); setLookAndFeel (nullptr); }

void CanopyWindow::selectTab (int t)
{
    auto& I = *d;
    I.detail.setTab (t);
    for (size_t i = 0; i < I.macros.size(); ++i) { I.macros[i]->selected = (int) i == t; I.macros[i]->repaint(); }
}

void CanopyWindow::mouseDown (const juce::MouseEvent& e) { if (e.eventComponent != &d->undoButton && e.eventComponent != &d->redoButton) d->touchTicks = 30; }
bool CanopyWindow::keyPressed (const juce::KeyPress& k)
{
    const auto m = k.getModifiers();
    if (m.isCommandDown() && (k.getKeyCode() == 'Z' || k.getKeyCode() == 'z')) { d->stepUndo (! m.isShiftDown()); return true; }
    if (m.isCommandDown() && (k.getKeyCode() == 'Y' || k.getKeyCode() == 'y')) { d->stepUndo (false); return true; }
    return false;
}

void CanopyWindow::timerCallback()
{
    auto& I = *d;
    I.trackUndo();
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
    auto sm = [] (float& s, float t) { s += (t - s) * 0.15f; };
    sm (I.live.lfe, I.lampSm[3]); sm (I.live.centre, I.lampSm[2]); sm (I.live.sur, 0.5f * (I.lampSm[4] + I.lampSm[5])); sm (I.live.amb, I.haveView ? juce::jlimit (0.0f, 1.0f, v.ambient * 2.0f) : 0.0f);
    I.live.have = I.haveView; I.live.bus = I.haveView && v.surroundBus; I.live.rears = I.haveView && v.rears; I.live.bypass = I.bypass.on(); I.live.source = v.source;
    I.plate.repaint(); I.side.repaint(); I.side.refresh();
    for (auto& m : I.macros) m->refresh();
    I.detail.refresh();
    I.presetBar.refresh(); I.pillSource.refresh(); I.pillTrack.refresh(); I.bypass.refresh();
    if (I.licenceKey.isVisible() && I.proc.licensed.load()) I.licenceKey.setVisible (false);
}

//==============================================================================
void CanopyWindow::paint (juce::Graphics& g)
{
    g.fillAll (gc::bg);

    // the logo and the rule under the header
    {
        const auto f = F (26.0f, 0.14f);
        const float w = juce::GlyphArrangement::getStringWidth (f, "CANOP");
        g.setFont (f); g.setColour (ink());
        g.drawText ("CANOP", juce::Rectangle<float> (26.0f, 10.0f, w + 4.0f, 34.0f), juce::Justification::centredLeft, false);
        g.setColour (moss());
        g.drawText ("Y", juce::Rectangle<float> (26.0f + w, 10.0f, 30.0f, 34.0f), juce::Justification::centredLeft, false);
    }
    g.setColour (gc::line); g.drawLine (20.0f, 56.0f, 880.0f, 56.0f, 1.0f);   // (the slate windows' plain rule)

    // the plate's frame (its contents are components)
    const juce::Rectangle<float> plate (20.0f, 66.0f, 860.0f, 206.0f);
    g.setGradientFill (juce::ColourGradient (gc::glow, plate.getCentreX(), plate.getY(), gc::bg, plate.getCentreX(), plate.getBottom(), false));
    g.fillRoundedRectangle (plate, 10.0f);
    g.setColour (gc::line); g.drawRoundedRectangle (plate.reduced (0.5f), 10.0f, 1.0f);

    grimoire::credit (g, juce::Rectangle<float> (20.0f, (float) kH - 28.0f, (float) kW - 40.0f, 18.0f), gc::muted, juce::Justification::centred);
}
