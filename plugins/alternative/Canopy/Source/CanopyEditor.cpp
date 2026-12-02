#include "CanopyEditor.h"
#include "CanopyFonts.h"
#include "SkHelp.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

using namespace cny;

namespace
{
    // ---- the tokens of the band-display mockup (all of them are colours of this window only)
    inline juce::Colour C (juce::uint32 v) { return juce::Colour (v); }
    const juce::Colour kGround  = C (0xff363b4a), kGround2 = C (0xff2a2e3a);
    const juce::Colour kHouse1  = C (0xff2d313b), kHouse2  = C (0xff1f2229);
    const juce::Colour kCard1   = C (0xff2e323c), kCard2   = C (0xff23262e);
    const juce::Colour kRim     = C (0xff4b505e), kRimDark = C (0xff0e1014);
    const juce::Colour kInk     = C (0xffdfe3ea), kInk2 = C (0xff9aa1b0), kInk3 = C (0xff6a7080);
    const juce::Colour kCentre  = C (0xffffa45c), kSur = C (0xff7be3a6), kRoom = C (0xffa58cff), kBass = C (0xff5b8cff), kLeaf = C (0xff9be03a);
    const juce::Colour kHole    = C (0xff0c0d10);

    constexpr float kDisplayW = 924.0f, kDisplayH = 252.0f;

    // Space Grotesk Medium (UI text) and Share Tech Mono (the screens), embedded for this plugin (plugin.cmake: CanopyFonts)
    juce::Typeface::Ptr uiFace()
    {
        static const juce::Typeface::Ptr f = juce::Typeface::createSystemTypefaceFor (CanopyFonts::SpaceGroteskMedium_ttf, (size_t) CanopyFonts::SpaceGroteskMedium_ttfSize);
        return f;
    }
    juce::Typeface::Ptr lcdFace()
    {
        static const juce::Typeface::Ptr f = juce::Typeface::createSystemTypefaceFor (CanopyFonts::ShareTechMonoRegular_ttf, (size_t) CanopyFonts::ShareTechMonoRegular_ttfSize);
        return f;
    }
    // px = the size the mockup gives in CSS pixels; kern = its letter-spacing in em
    juce::Font ui (float px, float kern = 0.0f)
    {
        if (auto f = uiFace()) return juce::Font (juce::FontOptions (f).withPointHeight (px).withKerningFactor (kern));
        return juce::Font (juce::FontOptions (px * 1.2f).withKerningFactor (kern));
    }
    juce::Font lcd (float px)
    {
        if (auto f = lcdFace()) return juce::Font (juce::FontOptions (f).withPointHeight (px));
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), px * 1.2f, juce::Font::plain));
    }

    float gauss (float lx, float mu, float s) { const float z = (lx - mu) / s; return std::exp (-0.5f * z * z); }

    juce::String fmtValue (const sk::ParamInfo& pi, float v)
    {
        if (pi.unit != nullptr && juce::String (pi.unit) == "dB") return (v >= 0.0f ? "+" : "") + juce::String (v, 1);
        if (pi.unit != nullptr && juce::String (pi.unit) == "s") return juce::String (v, 2);
        return juce::String (juce::roundToInt (v));
    }

    //==========================================================================
    // a parameter and the gestures a control makes on it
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
    };

    void innerGlow (juce::Graphics& g, juce::Rectangle<float> r, float rad, juce::Colour c)
    {
        juce::Path p; p.addRoundedRectangle (r, rad);
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (p);
        for (int i = 0; i < 7; ++i)
        {
            g.setColour (c.withMultipliedAlpha (0.16f * (1.0f - (float) i / 7.0f)));
            g.drawRoundedRectangle (r.reduced ((float) i * 1.4f), juce::jmax (1.0f, rad - (float) i * 1.4f), 2.6f);
        }
    }

    //==========================================================================
    // a round 22 px button with a stroked glyph (the preset bar's arrows, the gear)
    class IconBtn : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        enum Glyph { up, down, left, right, gear };
        std::function<void()> onClick;
        IconBtn (Glyph gl, const juce::String& tip) : glyph (gl) { setTooltip (tip); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            const bool hot = isMouseOver();
            g.setColour (hot ? kInk2 : kRim);
            g.drawEllipse (b.reduced (0.75f), 1.5f);
            juce::Path p;
            switch (glyph)
            {
                case up:    p.startNewSubPath (12, 19); p.lineTo (12, 6); p.startNewSubPath (6, 11); p.lineTo (12, 5); p.lineTo (18, 11); break;
                case down:  p.startNewSubPath (12, 5); p.lineTo (12, 18); p.startNewSubPath (6, 13); p.lineTo (12, 19); p.lineTo (18, 13); break;
                case left:  p.startNewSubPath (19, 12); p.lineTo (5, 12); p.startNewSubPath (11, 6); p.lineTo (5, 12); p.lineTo (11, 18); break;
                case right: p.startNewSubPath (5, 12); p.lineTo (19, 12); p.startNewSubPath (13, 6); p.lineTo (19, 12); p.lineTo (13, 18); break;
                case gear:
                    p.addEllipse (9, 9, 6, 6);
                    for (auto l : { juce::Line<float> (12, 2, 12, 5), { 12, 19, 12, 22 }, { 2, 12, 5, 12 }, { 19, 12, 22, 12 }, { 5, 5, 7, 7 }, { 17, 17, 19, 19 }, { 19, 5, 17, 7 }, { 7, 17, 5, 19 } })
                        { p.startNewSubPath (l.getStart()); p.lineTo (l.getEnd()); }
                    break;
            }
            p.applyTransform (juce::AffineTransform::scale (0.5f).translated (b.getCentreX() - 6.0f, b.getCentreY() - 6.0f));
            g.setColour (hot ? juce::Colours::white : kInk2);
            g.strokePath (p, juce::PathStrokeType (1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseUp (const juce::MouseEvent& e) override { if (e.mouseWasClicked() && contains (e.getPosition()) && onClick) onClick(); }
    private:
        Glyph glyph;
    };

    //==========================================================================
    // the 24 px power button of a card
    class PowerBtn : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<bool()> isOn;
        std::function<void()> onClick;
        juce::Colour colour;
        PowerBtn (juce::Colour c, const juce::String& tip) : colour (c) { setTooltip (tip); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setColour (C (0xff1b1d23)); g.fillEllipse (b);
            g.setColour (C (0xff3a3f4c)); g.drawEllipse (b.reduced (0.5f), 1.0f);
            g.setColour (juce::Colours::black.withAlpha (0.7f)); g.drawEllipse (b.reduced (1.5f).translated (0.0f, 0.8f), 1.0f);
            const bool on = isOn == nullptr || isOn();
            juce::Path p;
            p.startNewSubPath (12, 3); p.lineTo (12, 11);
            p.addCentredArc (12.0f, 12.41f, 8.0f, 8.0f, 0.0f, juce::degreesToRadians (45.4f), juce::degreesToRadians (314.6f), true);
            p.applyTransform (juce::AffineTransform::scale (0.5f).translated (b.getCentreX() - 6.0f, b.getCentreY() - 6.0f));
            g.setColour (on ? colour : C (0xff5a5f6c));
            g.strokePath (p, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        void mouseUp (const juce::MouseEvent& e) override { if (e.mouseWasClicked() && contains (e.getPosition()) && onClick) { onClick(); repaint(); } }
    };

    //==========================================================================
    // a dial: a dark matte disc with a coloured line, its name under it (big, regular or small), optional end labels
    class BKnob : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        enum Size { lg, md, sm };
        static constexpr int kPad = 30;
        BKnob (sk::SkProcessorBase& p, int index, const juce::String& text, float dia, Size sz, juce::Colour c, juce::StringArray ends = {})
            : ref (p, index), label (text.toUpperCase()), d (dia), size (sz), colour (c), endLabels (ends)
        {
            setTooltip (p.paramHelp (index));
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
            setWantsKeyboardFocus (true);
        }
        // the dial's own top-left corner in the parent's coordinates
        void placeDial (float x, float y) { setBounds ((int) x - kPad, (int) y, (int) d + 2 * kPad, (int) d + 28); }
        void refresh() { const float v = ref.value(); if (v != last) { last = v; repaint(); } }

        bool hitTest (int x, int y) override
        {
            const float cx = (float) kPad + d * 0.5f, cy = d * 0.5f;
            return std::hypot ((float) x - cx, (float) y - cy) <= d * 0.5f + 3.0f;
        }
        void paint (juce::Graphics& g) override
        {
            const float cx = (float) kPad + d * 0.5f, cy = d * 0.5f, R = d * 0.5f;
            const float n = ref.norm();
            juce::Path disc; disc.addEllipse (cx - R, cy - R, d, d);
            juce::DropShadow (juce::Colours::black.withAlpha (0.55f), 8, { 0, 5 }).drawForPath (g, disc);
            g.setColour (C (0xff12141a)); g.fillEllipse (cx - R - 1.5f, cy - R - 1.5f, d + 3.0f, d + 3.0f);
            juce::ColourGradient grad (C (0xff41464f), cx, cy - R + d * 0.22f, C (0xff1f2228), cx, cy - R + d * 0.22f + d * 0.648f, true);
            g.setGradientFill (grad); g.fillEllipse (cx - R, cy - R, d, d);
            {   // the lit top edge and the shaded foot
                juce::Path top; top.addCentredArc (cx, cy, R - 0.8f, R - 0.8f, 0.0f, juce::degreesToRadians (-70.0f), juce::degreesToRadians (70.0f), true);
                g.setColour (juce::Colours::white.withAlpha (0.18f)); g.strokePath (top, juce::PathStrokeType (1.5f));
                juce::Path foot; foot.addCentredArc (cx, cy, R - 1.5f, R - 1.5f, 0.0f, juce::degreesToRadians (110.0f), juce::degreesToRadians (250.0f), true);
                g.setColour (juce::Colours::black.withAlpha (0.35f)); g.strokePath (foot, juce::PathStrokeType (3.0f));
            }
            if (hasKeyboardFocus (false)) { g.setColour (kLeaf); g.drawEllipse (cx - R - 2.0f, cy - R - 2.0f, d + 4.0f, d + 4.0f, 2.0f); }
            {   // the line
                const float w = juce::jmax (2.5f, d * 0.045f);
                juce::Graphics::ScopedSaveState s (g);
                g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians (-135.0f + 270.0f * n), cx, cy));
                const juce::Rectangle<float> line (cx - w * 0.5f, cy - R + d * 0.13f, w, d * 0.32f);
                g.setColour (colour.withAlpha (0.22f)); g.fillRoundedRectangle (line.expanded (3.5f), w * 1.2f);
                g.setColour (colour.withAlpha (0.35f)); g.fillRoundedRectangle (line.expanded (1.6f), w);
                g.setColour (colour); g.fillRoundedRectangle (line, w * 0.5f);
            }
            for (int i = 0; i < endLabels.size(); ++i)
            {
                g.setColour (kInk3); g.setFont (ui (9.0f));
                const float x = i == 0 ? (float) kPad - 4.0f : (float) kPad + d - 12.0f;
                g.drawText (endLabels[i], juce::Rectangle<float> (x, d - 6.0f, 30.0f, 12.0f), juce::Justification::centredLeft, false);
            }
            const float px = size == lg ? 14.0f : (size == md ? 12.0f : 8.5f);
            const float kern = size == lg ? 0.14f : (size == md ? 0.12f : 0.05f);
            g.setColour (size == lg ? kInk : (size == md ? kInk2 : kInk3));
            g.setFont (ui (px, kern));
            g.drawText (label, juce::Rectangle<float> (0.0f, d + 4.0f, (float) getWidth(), px + 6.0f), juce::Justification::centred, false);
        }
        void mouseDown (const juce::MouseEvent& e) override { grabKeyboardFocus(); startN = ref.norm(); ref.begin(); dragging = true; juce::ignoreUnused (e); }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! dragging) return;
            ref.setNorm (startN - (float) e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.0015f : 0.007f));
        }
        void mouseUp (const juce::MouseEvent&) override { if (dragging) ref.end(); dragging = false; }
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
        PRef ref; juce::String label; float d; Size size; juce::Colour colour; juce::StringArray endLabels;
        float last = -1.0e9f, startN = 0.0f; bool dragging = false;
    };

    //==========================================================================
    // a small LCD tile (a gradient well with a glow, a title and whatever the plugin draws in it)
    class Tile : public juce::Component
    {
    public:
        std::function<void (juce::Graphics&, juce::Rectangle<float>)> content;
        Tile (const juce::String& t, juce::Colour c, juce::Colour b1, juce::Colour b2, juce::Colour glow) : title (t), colour (c), bg1 (b1), bg2 (b2), glowC (glow) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setColour (C (0xff3b4050)); g.fillRoundedRectangle (b, 12.0f);
            const auto in = b.reduced (1.5f);
            g.setGradientFill (juce::ColourGradient (bg1, in.getX(), in.getY(), bg2, in.getRight(), in.getBottom(), false));
            g.fillRoundedRectangle (in, 10.5f);
            innerGlow (g, in, 10.5f, glowC.withAlpha (1.0f).withMultipliedAlpha (glowC.getFloatAlpha() * 2.2f));
            g.setColour (C (0xff0a0b0e)); g.drawRoundedRectangle (in, 10.5f, 1.5f);
            g.setColour (colour); g.setFont (ui (8.0f, 0.14f));
            g.drawText (title, juce::Rectangle<float> (9.0f, 5.0f, b.getWidth() - 12.0f, 10.0f), juce::Justification::centredLeft, false);
            if (content) content (g, b);
        }
    private:
        juce::String title; juce::Colour colour, bg1, bg2, glowC;
    };

    // the big glowing reading of a tile: 28 px (or 22) in Share Tech Mono, with the unit at half size
    void drawReading (juce::Graphics& g, juce::Rectangle<float> b, float fs, const juce::String& v, const juce::String& unit, juce::Colour c)
    {
        const auto fBig = lcd (fs), fSmall = lcd (fs * 0.5f);
        const float wv = juce::GlyphArrangement::getStringWidth (fBig, v), wu = unit.isEmpty() ? 0.0f : juce::GlyphArrangement::getStringWidth (fSmall, unit) + 3.0f;
        float x = b.getCentreX() - (wv + wu) * 0.5f;
        const float baseY = b.getBottom() - 8.0f;
        for (int i = 0; i < 4; ++i)
        {
            static const float ox[4] = { -1.2f, 1.2f, 0.0f, 0.0f }, oy[4] = { 0.0f, 0.0f, -1.2f, 1.2f };
            g.setColour (c.withAlpha (0.18f)); g.setFont (fBig);
            g.drawText (v, juce::Rectangle<float> (x + ox[i], baseY - fs + oy[i], wv + 2.0f, fs + 2.0f), juce::Justification::centredLeft, false);
        }
        g.setColour (c); g.setFont (fBig);
        g.drawText (v, juce::Rectangle<float> (x, baseY - fs, wv + 2.0f, fs + 2.0f), juce::Justification::centredLeft, false);
        if (unit.isNotEmpty())
        {
            g.setFont (fSmall); g.setColour (c.withAlpha (0.85f));
            g.drawText (unit, juce::Rectangle<float> (x + wv + 3.0f, baseY - fs * 0.5f - 1.0f, wu + 4.0f, fs * 0.5f + 2.0f), juce::Justification::centredLeft, false);
        }
    }

    //==========================================================================
    // the source chips in the corner of the display
    class SourceChips : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit SourceChips (sk::SkProcessorBase& p) : ref (p, pSource)
        {
            setTooltip (p.paramHelp (pSource)); setMouseCursor (juce::MouseCursor::PointingHandCursor);
            float w = 0.0f;
            for (int i = 0; i < 4; ++i) { widths[i] = juce::GlyphArrangement::getStringWidth (ui (10.0f, 0.16f), names[i]) + 20.0f; w += widths[i] + (i > 0 ? 4.0f : 0.0f); }
            total = w;
        }
        float totalWidth() const { return total; }
        void refresh() { const int v = juce::roundToInt (ref.value()); if (v != last) { last = v; repaint(); } }
        void paint (juce::Graphics& g) override
        {
            float x = 0.0f; const int cur = juce::roundToInt (ref.value());
            for (int i = 0; i < 4; ++i)
            {
                const juce::Rectangle<float> r (x, 0.0f, widths[i], 22.0f);
                g.setColour (juce::Colours::white.withAlpha (0.04f)); g.fillRoundedRectangle (r, 11.0f);
                if (i == cur)
                {
                    g.setColour (kLeaf.withAlpha (0.18f)); g.drawRoundedRectangle (r.expanded (2.0f), 13.0f, 3.0f);
                    g.setColour (kLeaf);
                }
                else g.setColour (C (0xff333847));
                g.drawRoundedRectangle (r.reduced (0.5f), 10.5f, 1.0f);
                g.setColour (i == cur ? juce::Colours::white : kInk3); g.setFont (ui (10.0f, 0.16f));
                g.drawText (names[i], r, juce::Justification::centred, false);
                x += widths[i] + 4.0f;
            }
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! e.mouseWasClicked()) return;
            float x = 0.0f;
            for (int i = 0; i < 4; ++i) { if ((float) e.x >= x && (float) e.x < x + widths[i]) { ref.proc.setParamFromUi (pSource, (float) i); return; } x += widths[i] + 4.0f; }
        }
    private:
        PRef ref; int last = -1; float widths[4] {}, total = 0.0f;
        const char* names[4] = { "AUTO", "STEREO", "QUAD", "MONO" };
    };

    //==========================================================================
    // the left fader: the input meter (two bars)
    class InMeter : public juce::Component
    {
    public:
        float l = 0.0f, r = 0.0f;
        InMeter() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setGradientFill (juce::ColourGradient (C (0xff1a1c22), b.getX(), 0.0f, C (0xff23262e), b.getRight(), 0.0f, false));
            g.fillRoundedRectangle (b, 14.0f);
            g.setColour (juce::Colours::black.withAlpha (0.8f)); g.drawRoundedRectangle (b.reduced (1.0f), 13.0f, 2.0f);
            g.setColour (C (0xff3a3f4c)); g.drawRoundedRectangle (b.reduced (0.5f), 13.5f, 1.0f);
            for (int k = 0; k < 2; ++k)
            {
                const juce::Rectangle<float> bar (8.0f + 7.0f * (float) k, 14.0f, 5.0f, b.getHeight() - 28.0f);
                g.setColour (kHole); g.fillRoundedRectangle (bar, 2.5f);
                const float v = juce::jlimit (0.0f, 1.0f, k == 0 ? l : r);
                const float h = bar.getHeight() * v;
                if (h < 1.0f) continue;
                const auto lit = bar.withTop (bar.getBottom() - h);
                juce::ColourGradient gr (kLeaf, 0.0f, bar.getBottom(), C (0xffff9d5c), 0.0f, bar.getY(), false);
                gr.addColour (0.8, C (0xffe5ff8a));
                g.setGradientFill (gr);
                g.fillRoundedRectangle (lit, 2.5f);
            }
        }
    };

    // the right fader: Level
    class OutFader : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit OutFader (sk::SkProcessorBase& p) : ref (p, pLevel)
        {
            setTooltip (p.paramHelp (pLevel)); setMouseCursor (juce::MouseCursor::UpDownResizeCursor); setWantsKeyboardFocus (true);
        }
        void refresh() { const float v = ref.value(); if (v != last) { last = v; repaint(); } }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setGradientFill (juce::ColourGradient (C (0xff1a1c22), b.getX(), 0.0f, C (0xff23262e), b.getRight(), 0.0f, false));
            g.fillRoundedRectangle (b, 14.0f);
            g.setColour (juce::Colours::black.withAlpha (0.8f)); g.drawRoundedRectangle (b.reduced (1.0f), 13.0f, 2.0f);
            g.setColour (C (0xff3a3f4c)); g.drawRoundedRectangle (b.reduced (0.5f), 13.5f, 1.0f);
            g.setColour (kHole); g.fillRoundedRectangle (12.0f, 14.0f, 4.0f, b.getHeight() - 28.0f, 2.0f);
            g.setColour (C (0xff3c4150));
            for (int i = 0; i <= 8; ++i) g.fillRect (5.0f, 20.0f + (float) i * 21.7f, 18.0f, 1.5f);
            const float top = 14.0f + (1.0f - ref.norm()) * 174.0f;
            const juce::Rectangle<float> h (3.0f, top, 22.0f, 13.0f);
            juce::Path hp; hp.addRoundedRectangle (h, 5.0f);
            juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 5, { 0, 3 }).drawForPath (g, hp);
            g.setGradientFill (juce::ColourGradient (C (0xff5b606d), 0.0f, h.getY(), C (0xff2c2f37), 0.0f, h.getBottom(), false));
            g.fillPath (hp);
            g.setColour (juce::Colours::white.withAlpha (0.3f)); g.drawLine (h.getX() + 4.0f, h.getY() + 0.8f, h.getRight() - 4.0f, h.getY() + 0.8f, 1.0f);
            g.setColour (kLeaf.withAlpha (0.35f)); g.fillRoundedRectangle (h.getX() + 2.0f, h.getY() + 3.5f, h.getWidth() - 4.0f, 6.0f, 3.0f);
            g.setColour (kLeaf); g.fillRoundedRectangle (h.getX() + 4.0f, h.getY() + 5.0f, h.getWidth() - 8.0f, 2.0f, 1.0f);
            if (hasKeyboardFocus (false)) { g.setColour (juce::Colours::white); g.drawRoundedRectangle (h.expanded (1.5f), 6.0f, 1.5f); }
        }
        void mouseDown (const juce::MouseEvent&) override { grabKeyboardFocus(); startN = ref.norm(); ref.begin(); dragging = true; }
        void mouseDrag (const juce::MouseEvent& e) override { if (dragging) ref.setNorm (startN - (float) e.getDistanceFromDragStartY() / 174.0f * (e.mods.isShiftDown() ? 0.2f : 1.0f)); }
        void mouseUp (const juce::MouseEvent&) override { if (dragging) ref.end(); dragging = false; }
        void mouseDoubleClick (const juce::MouseEvent&) override { ref.reset(); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { ref.step (w.deltaY > 0 ? 0.02f : -0.02f); }
        bool keyPressed (const juce::KeyPress& k) override
        {
            if (k == juce::KeyPress::upKey) { ref.step (0.02f); return true; }
            if (k == juce::KeyPress::downKey) { ref.step (-0.02f); return true; }
            return false;
        }
        void focusGained (FocusChangeType) override { repaint(); }
        void focusLost (FocusChangeType) override { repaint(); }
    private:
        PRef ref; float last = -1.0e9f, startN = 0.0f; bool dragging = false;
    };

    //==========================================================================
    // the bass crossover strip: a low-pass shape you drag sideways, with its labels under it
    class CrossStrip : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit CrossStrip (sk::SkProcessorBase& p) : ref (p, pCross)
        {
            setTooltip (p.paramHelp (pCross)); setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); setWantsKeyboardFocus (true);
        }
        void refresh() { const float v = ref.value(); if (v != last) { last = v; repaint(); } }
        bool hitTest (int, int y) override { return y < 30; }
        void paint (juce::Graphics& g) override
        {
            const juce::Rectangle<float> bar (0.0f, 0.0f, 178.0f, 30.0f);
            g.setColour (C (0xff3a3f4c)); g.fillRoundedRectangle (bar, 15.0f);
            g.setColour (C (0xff16181e)); g.fillRoundedRectangle (bar.reduced (1.0f), 14.0f);
            {
                juce::Path clip; clip.addRoundedRectangle (bar.reduced (1.0f), 14.0f);
                juce::Graphics::ScopedSaveState s (g);
                g.reduceClipRegion (clip);
                const float x = ref.norm() * 178.0f;
                juce::Path p;
                p.startNewSubPath (0, 8); p.lineTo (juce::jmax (2.0f, x - 14.0f), 8);
                p.quadraticTo (x, 8, x + 14.0f, 26); p.lineTo (178, 29); p.lineTo (0, 29); p.closeSubPath();
                g.setGradientFill (juce::ColourGradient (kBass.withAlpha (0.7f), 0.0f, 0.0f, kBass.withAlpha (0.0f), 0.0f, 30.0f, false));
                g.fillPath (p);
                juce::Path edge;
                edge.startNewSubPath (0, 8); edge.lineTo (juce::jmax (2.0f, x - 14.0f), 8); edge.quadraticTo (x, 8, x + 14.0f, 26); edge.lineTo (178, 29);
                g.setColour (C (0xff8fb0ff)); g.strokePath (edge, juce::PathStrokeType (1.5f));
                g.setColour (juce::Colours::white); g.fillRect (x - 1.0f, 2.0f, 2.0f, 26.0f);
            }
            if (hasKeyboardFocus (false)) { g.setColour (kLeaf); g.drawRoundedRectangle (bar.expanded (1.5f), 16.0f, 2.0f); }
            g.setFont (ui (9.0f, 0.12f));
            g.setColour (kInk3); g.drawText ("40 Hz", juce::Rectangle<float> (2.0f, 34.0f, 60.0f, 12.0f), juce::Justification::centredLeft, false);
            g.drawText ("140", juce::Rectangle<float> (118.0f, 34.0f, 60.0f, 12.0f), juce::Justification::centredRight, false);
            g.setColour (kBass);
            g.drawText ("XOVER " + juce::String (juce::roundToInt (ref.value())) + " Hz", juce::Rectangle<float> (50.0f, 34.0f, 80.0f, 12.0f), juce::Justification::centred, false);
        }
        void mouseDown (const juce::MouseEvent& e) override { grabKeyboardFocus(); ref.begin(); ref.setNorm ((float) e.x / 178.0f); dragging = true; }
        void mouseDrag (const juce::MouseEvent& e) override { if (dragging) ref.setNorm ((float) e.x / 178.0f); }
        void mouseUp (const juce::MouseEvent&) override { if (dragging) ref.end(); dragging = false; }
        void mouseDoubleClick (const juce::MouseEvent&) override { ref.reset(); }
        bool keyPressed (const juce::KeyPress& k) override
        {
            if (k == juce::KeyPress::rightKey || k == juce::KeyPress::upKey) { ref.step (0.02f); return true; }
            if (k == juce::KeyPress::leftKey || k == juce::KeyPress::downKey) { ref.step (-0.02f); return true; }
            return false;
        }
        void focusGained (FocusChangeType) override { repaint(); }
        void focusLost (FocusChangeType) override { repaint(); }
    private:
        PRef ref; float last = -1.0e9f; bool dragging = false;
    };

    //==========================================================================
    class BypassPill : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit BypassPill (sk::SkProcessorBase& p) : proc (p) { setTooltip ("Pass the sound through untouched."); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        bool on() const { auto* b = proc.state->getParameter ("bypass"); return b != nullptr && b->getValue() > 0.5f; }
        void refresh() { const bool o = on(); if (o != last) { last = o; repaint(); } }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            const bool o = on();
            if (o) { g.setColour (juce::Colour (0xffff7b5c).withAlpha (0.25f)); g.drawRoundedRectangle (b.expanded (1.0f), 16.0f, 3.5f); }
            g.setColour (C (0xff22252c)); g.fillRoundedRectangle (b, 15.0f);
            g.setColour (o ? C (0xffff7b5c) : C (0xff4a4f5e)); g.drawRoundedRectangle (b.reduced (0.75f), 14.25f, 1.5f);
            g.setColour (o ? C (0xffffb09d) : kInk2); g.setFont (ui (11.0f, 0.14f));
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

    //==========================================================================
    // the preset name in the bar: a click steps to the next preset
    class PresetName : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<void()> onClick;
        std::function<juce::String()> text;
        PresetName() { setTooltip ("Next preset. The arrows beside the bar open and save presets."); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (kInk2); g.setFont (ui (13.0f, 0.03f));
            g.drawText (text ? text() : juce::String(), getLocalBounds().toFloat(), juce::Justification::centred, true);
        }
        void mouseUp (const juce::MouseEvent& e) override { if (e.mouseWasClicked() && onClick) onClick(); }
    };

    //==========================================================================
    // the gear's panel: what the window has no dial for (Take from front, Surround low-cut) and the help switch
    class MiniSlider : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        MiniSlider (sk::SkProcessorBase& p, int index, const juce::String& name) : ref (p, index), label (name.toUpperCase()), info (p.info (index))
        {
            setTooltip (p.paramHelp (index)); setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); startTimerHz (15);
        }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setColour (kInk3); g.setFont (ui (9.0f, 0.12f));
            g.drawText (label, b.withHeight (12.0f), juce::Justification::centredLeft, false);
            g.setColour (kInk); g.setFont (lcd (12.0f));
            g.drawText (fmtValue (info, ref.value()) + (info.unit != nullptr ? juce::String (" ") + info.unit : juce::String()), b.withHeight (12.0f), juce::Justification::centredRight, false);
            const auto groove = juce::Rectangle<float> (4.0f, 21.0f, b.getWidth() - 8.0f, 4.0f);
            g.setColour (kHole); g.fillRoundedRectangle (groove, 2.0f);
            const float x = groove.getX() + ref.norm() * groove.getWidth();
            g.setColour (kLeaf.withAlpha (0.8f)); g.fillRoundedRectangle (groove.withRight (x), 2.0f);
            const juce::Rectangle<float> h (x - 6.0f, 15.0f, 12.0f, 16.0f);
            g.setGradientFill (juce::ColourGradient (C (0xff5b606d), 0.0f, h.getY(), C (0xff2c2f37), 0.0f, h.getBottom(), false));
            g.fillRoundedRectangle (h, 4.0f);
            g.setColour (kLeaf); g.fillRoundedRectangle (h.getCentreX () - 1.0f, h.getY () + 4.0f, 2.0f, 8.0f, 1.0f);
        }
        void mouseDown (const juce::MouseEvent& e) override { ref.begin(); dragging = true; set (e); }
        void mouseDrag (const juce::MouseEvent& e) override { if (dragging) set (e); }
        void mouseUp (const juce::MouseEvent&) override { if (dragging) ref.end(); dragging = false; }
        void mouseDoubleClick (const juce::MouseEvent&) override { ref.reset(); }
    private:
        void set (const juce::MouseEvent& e) { ref.setNorm (((float) e.x - 4.0f) / ((float) getWidth() - 8.0f)); }
        void timerCallback() override { repaint(); }
        PRef ref; juce::String label; sk::ParamInfo info; bool dragging = false;
    };

    class GearPanel : public juce::Component
    {
    public:
        explicit GearPanel (sk::SkProcessorBase& p)
            : s1 (p, pFrontTake, "Take from front"), s2 (p, pSurHp, "Surround low-cut")
        {
            addAndMakeVisible (s1); addAndMakeVisible (s2); addAndMakeVisible (help);
            help.accent = [] { return kLeaf; }; help.ink = [] { return kInk; }; help.edge = [] { return kRim; }; help.fill = [] { return C (0xff1b1d23); };
            setSize (232, 150);
        }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setGradientFill (juce::ColourGradient (kHouse1, 0.0f, 0.0f, kHouse2, 0.0f, b.getBottom(), false));
            g.fillRoundedRectangle (b, 14.0f);
            g.setColour (kRim); g.drawRoundedRectangle (b.reduced (0.5f), 14.0f, 1.0f);
            g.setColour (kInk); g.setFont (ui (13.0f, 0.06f));
            g.drawText ("MORE", juce::Rectangle<float> (16.0f, 10.0f, 120.0f, 18.0f), juce::Justification::centredLeft, false);
            g.setColour (kInk3); g.setFont (ui (9.0f, 0.12f));
            g.drawText ("HELP TIPS", juce::Rectangle<float> (54.0f, 114.0f, 120.0f, 26.0f), juce::Justification::centredLeft, false);
        }
        void resized() override { s1.setBounds (16, 36, getWidth() - 32, 34); s2.setBounds (16, 76, getWidth() - 32, 34); help.setBounds (16, 114, 26, 26); }
    private:
        MiniSlider s1, s2; sk::help::Button help;
    };

    //==========================================================================
    // the band display
    class Display : public juce::Component
    {
    public:
        struct Live { float bandIn[4] {}; float lfe = 0.0f, centre = 0.0f, sur = 0.0f, ambient = 0.0f; bool have = false; bool bypass = false; double t = 0.0; };
        Live live;
        Display (sk::SkProcessorBase& p) : proc (p), blobs (juce::Image::ARGB, (int) kDisplayW, (int) kDisplayH, true)
        {
            setInterceptsMouseClicks (false, false);
            juce::Random r (1234);
            for (int i = 0; i < kBars; ++i) { tex[i] = 0.45f + 0.55f * r.nextFloat(); ph[i] = r.nextFloat() * 6.28f; }
        }
        static float X (float f) { return (std::log10 (f) - std::log10 (20.0f)) / (std::log10 (20000.0f) - std::log10 (20.0f)) * (kDisplayW - 40.0f) + 20.0f; }

        void paint (juce::Graphics& g) override
        {
            const float W = kDisplayW, H = kDisplayH;
            juce::Path clip; clip.addRoundedRectangle (getLocalBounds().toFloat(), 30.0f);
            {
                juce::Graphics::ScopedSaveState s (g);
                g.reduceClipRegion (clip);
                g.setGradientFill (juce::ColourGradient (C (0xff171a22), 0.0f, 0.0f, C (0xff0e1015), 0.0f, H, false));
                g.fillRect (0.0f, 0.0f, W, H);
                // grid and frequency labels
                g.setFont (ui (10.0f));
                for (float f : { 20.f, 40.f, 80.f, 160.f, 320.f, 640.f, 1250.f, 2500.f, 5000.f, 10000.f })
                {
                    g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRect (X (f) - 0.5f, 34.0f, 1.0f, H - 54.0f);
                    const float kf = f / 1000.0f;
                    const juce::String t = f >= 1000.0f ? ((kf == (float) (int) kf ? juce::String ((int) kf) : juce::String (kf, 2).trimCharactersAtEnd ("0")) + "k") : juce::String ((int) f);
                    g.setColour (C (0xff5d6374)); g.drawText (t, juce::Rectangle<float> (X (f) + 4.0f, H - 19.0f, 40.0f, 12.0f), juce::Justification::centredLeft, false);
                }
                // the engine's three crossovers
                const struct { float f; const char* t; } splits[3] = { { 180.0f, "1|2 \xc2\xb7 180" }, { 900.0f, "2|3 \xc2\xb7 900" }, { 4500.0f, "3|4 \xc2\xb7 4500" } };
                for (auto& s2 : splits)
                {
                    g.setColour (kLeaf.withAlpha (0.45f));
                    for (float y = 44.0f; y < H - 20.0f; y += 7.0f) g.fillRect (X (s2.f) - 0.5f, y, 1.0f, 3.0f);
                    g.setColour (kLeaf.withAlpha (0.75f)); g.setFont (ui (10.0f));
                    g.drawText (juce::String::fromUTF8 (s2.t), juce::Rectangle<float> (X (s2.f) + 4.0f, 41.0f, 90.0f, 12.0f), juce::Justification::centredLeft, false);
                }
                drawSpectrum (g);
                g.setColour (juce::Colours::white.withAlpha (0.1f)); g.setFont (ui (30.0f).boldened());
                g.drawText ("CANOPY", juce::Rectangle<float> (0.0f, 58.0f, W, 36.0f), juce::Justification::centred, false);
                drawBlobs();
                g.setColour (juce::Colours::black);   // (an image is drawn with the current colour's alpha)
                g.drawImageAt (blobs, 0, 0);
                // legend
                const struct { const char* t; juce::Colour c; } leg[4] = { { "LFE", kBass }, { "CENTRE", kCentre }, { "SURROUND", kSur }, { "ROOM", kRoom } };
                float x = 20.0f;
                for (auto& l : leg)
                {
                    g.setColour (l.c.withAlpha (0.3f)); g.fillEllipse (x - 3.0f, 14.0f, 14.0f, 14.0f);
                    g.setColour (l.c); g.fillEllipse (x, 17.0f, 8.0f, 8.0f);
                    g.setColour (kInk3); g.setFont (ui (10.0f, 0.16f));
                    const float w = juce::GlyphArrangement::getStringWidth (ui (10.0f, 0.16f), l.t);
                    g.drawText (l.t, juce::Rectangle<float> (x + 14.0f, 15.0f, w + 6.0f, 12.0f), juce::Justification::centredLeft, false);
                    x += 14.0f + w + 16.0f;
                }
            }
            // the well: a dark ring and an inner shadow
            g.setColour (C (0xff3b4050)); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.75f), 30.0f, 1.5f);
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (clip);
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.65f), 0.0f, 0.0f, juce::Colours::transparentBlack, 0.0f, 20.0f, false));
            g.fillRect (0.0f, 0.0f, W, 20.0f);
        }

    private:
        static constexpr int kBars = 130;
        static float p (sk::SkProcessorBase& pr, int i) { return pr.getParam (i); }

        float bandAt (float f) const
        {
            static const float c[4] = { std::log10 (60.0f), std::log10 (400.0f), std::log10 (2000.0f), std::log10 (10000.0f) };
            const float lf = std::log10 (f);
            if (lf <= c[0]) return live.bandIn[0];
            if (lf >= c[3]) return live.bandIn[3];
            for (int k = 0; k < 3; ++k)
                if (lf < c[k + 1])
                {
                    const float u = (lf - c[k]) / (c[k + 1] - c[k]), s = u * u * (3.0f - 2.0f * u);
                    return live.bandIn[k] * (1.0f - s) + live.bandIn[k + 1] * s;
                }
            return 0.0f;
        }

        void drawSpectrum (juce::Graphics& g)
        {
            const float H = kDisplayH, bw = (kDisplayW - 40.0f) / (float) kBars;
            g.setColour (C (0xff787f96).withAlpha (0.32f));
            for (int i = 0; i < kBars; ++i)
            {
                const float f = 20.0f * std::pow (1000.0f, (float) i / (float) kBars);
                const float lvl = live.bypass ? 0.0f : std::pow (juce::jlimit (0.0f, 1.0f, bandAt (f)), 0.75f);
                const float tgt = lvl * (0.5f + 0.5f * tex[i]) * (0.88f + 0.12f * std::sin ((float) live.t * 3.0f + ph[i]));
                spec[i] += (tgt - spec[i]) * 0.3f;
                const float h = spec[i] * (H - 90.0f);
                if (h > 0.5f) g.fillRect (20.0f + (float) i * bw, H - 26.0f - h, bw * 0.75f, h);
            }
        }

        // four additive layers, the way a canvas 'lighter' blend adds them: the overlaps burn to yellow and white
        void drawBlobs()
        {
            const float H = kDisplayH, base = H - 26.0f;
            const float movement = p (proc, pMovement), bass = p (proc, pBass), centre = p (proc, pCentre), front = p (proc, pFront), punch = p (proc, pPunch),
                        sur = p (proc, pSurround), depth = p (proc, pDepth), decorr = p (proc, pDecorr), room = p (proc, pRoom), size = p (proc, pRoomSize),
                        decay = p (proc, pRoomDecay), cross = p (proc, pCross);
            const float wob = 1.0f + (float) std::sin (live.t * 0.8) * movement / 400.0f, aa = live.bypass ? 0.25f : 1.0f;
            auto lv = [] (float v) { return 0.8f + 0.2f * juce::jlimit (0.0f, 1.0f, std::sqrt (v) * 1.2f); };   // the audio breathes the heights by up to 20 %
            struct Layer { juce::Colour c; float mu, sg, A, alpha; } L[4] = {
                { C (0xff5b8cff), std::log10 (cross * 0.6f), 0.2f, (bass > 0.5f ? 0.18f + bass / 100.0f * 0.75f : 0.02f) * wob * lv (live.lfe), 0.85f * aa },
                { C (0xffffa45c), std::log10 (750.0f), 0.3f + punch / 900.0f, (centre / 100.0f * juce::jmin (1.5f, front / 100.0f) * 0.85f + 0.06f) * lv (live.centre), 0.8f * aa },
                { C (0xff4fe0a0), std::log10 (2800.0f - depth * 8.0f), 0.34f + decorr / 700.0f, (juce::jmin (1.2f, sur / 200.0f * 1.5f) * 0.8f * wob + 0.04f) * lv (live.sur), 0.72f * aa },
                { C (0xffa58cff), std::log10 (1100.0f), 0.5f + size / 400.0f, (room > 0.5f ? room / 100.0f * 0.7f * (0.6f + decay / 6.0f) : 0.0f) * lv (live.ambient), 0.6f * aa } };
            juce::Image::BitmapData bd (blobs, juce::Image::BitmapData::readWrite);
            const int W = (int) kDisplayW, Hi = (int) kDisplayH;
            const float fMin = std::log10 (20.0f), fMax = std::log10 (20000.0f);
            auto grad = [] (float t) { return t < 0.6f ? 0.933f + (0.533f - 0.933f) * (t / 0.6f) : 0.533f + (0.067f - 0.533f) * ((t - 0.6f) / 0.4f); };
            float yc[4], top[4];
            for (int k = 0; k < 4; ++k) top[k] = L[k].A * (H - 80.0f);
            for (int x = 0; x < W; ++x)
            {
                const float lx = fMin + ((float) x - 20.0f) / (kDisplayW - 40.0f) * (fMax - fMin);
                const bool inside = x >= 20 && x <= W - 20;
                for (int k = 0; k < 4; ++k) yc[k] = inside ? base - top[k] * gauss (lx, L[k].mu, L[k].sg) : 1.0e9f;
                for (int y = 0; y < Hi; ++y)
                {
                    float r = 0.0f, g2 = 0.0f, b = 0.0f, a = 0.0f;
                    if ((float) y < base)
                        for (int k = 0; k < 4; ++k)
                            if ((float) y >= yc[k] && top[k] > 1.0f)
                            {
                                const float t = ((float) y - (base - top[k])) / top[k];
                                const float al = grad (juce::jlimit (0.0f, 1.0f, t)) * L[k].alpha;
                                r += L[k].c.getFloatRed() * al; g2 += L[k].c.getFloatGreen() * al; b += L[k].c.getFloatBlue() * al; a += al;
                            }
                    auto* px = (juce::PixelARGB*) (bd.getLinePointer (y) + (size_t) x * (size_t) bd.pixelStride);
                    px->setARGB ((juce::uint8) juce::jmin (255, (int) (a * 255.0f)), (juce::uint8) juce::jmin (255, (int) (r * 255.0f)),
                                 (juce::uint8) juce::jmin (255, (int) (g2 * 255.0f)), (juce::uint8) juce::jmin (255, (int) (b * 255.0f)));
                }
            }
        }

        sk::SkProcessorBase& proc;
        juce::Image blobs;
        float tex[kBars] {}, ph[kBars] {};
        mutable float spec[kBars] {};
    };
}

//==============================================================================
juce::AudioProcessorEditor* CanopyTraits::createEditor (sk::SkProcessorBase& p)
{
    skc::grimoireAccent() = { juce::Colour (0xff9be03a), juce::Colour (0xffd6ff8a), juce::Colour (0xff9aa1b0), juce::Colour (0xffb4d870) };   // accent, accent hi, second, glow (menus, dialogs)
    auto content = std::make_unique<CanopyWindow> (static_cast<CanopyProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), CanopyWindow::kW, CanopyWindow::kH, 0.7f);
}

//==============================================================================
struct CanopyWindow::Impl
{
    CanopyProcessor& proc;
    sk::ui::LookAndFeel lnf;
    sk::help::TooltipWindow tooltips { nullptr, 650 };

    // the cards (stage coordinates)
    const juce::Rectangle<float> house { 20.0f, 84.0f, 960.0f, 530.0f };
    const juce::Rectangle<float> cCentre { 76.0f, 370.0f, 216.0f, 215.0f }, cSur { 300.0f, 370.0f, 216.0f, 215.0f },
                                 cRoom { 524.0f, 370.0f, 190.0f, 146.0f }, cBass { 722.0f, 370.0f, 196.0f, 146.0f }, cStrip { 524.0f, 524.0f, 394.0f, 62.0f };

    Display display;
    SourceChips chips;
    InMeter inMeter;
    OutFader outFader;
    CrossStrip cross;
    BypassPill bypass;
    PresetName presetName;
    IconBtn bLoad { IconBtn::up, "Presets: factory and your own." }, bSave { IconBtn::down, "Save this sound as a preset, or delete one of yours." },
            bPrev { IconBtn::left, "Previous preset" }, bNext { IconBtn::right, "Next preset" }, bGear { IconBtn::gear, "More settings and help." };
    PowerBtn pwRoom { kRoom, "Room on / off (Room is set to 0 and back)." }, pwBass { kBass, "LFE on / off (Bass is set to 0 and back)." };
    juce::TextButton licenceKey { "ENTER KEY" };
    std::vector<std::unique_ptr<BKnob>> knobs;
    std::vector<std::unique_ptr<Tile>> tiles;
    Tile* mapTile = nullptr;
    float prevRoom = -1.0f, prevBass = -1.0f;

    cny::Dsp::View view {};
    bool haveView = false;
    float bandSm[4] {}, lampSm[8] {}, lfeSm = 0.0f, centreSm = 0.0f, surSm = 0.0f, ambSm = 0.0f, inLSm = 0.0f, inRSm = 0.0f;

    explicit Impl (CanopyProcessor& p) : proc (p), display (p), chips (p), outFader (p), cross (p), bypass (p) {}

    bool isBypassed() const { return bypass.on(); }
};

CanopyWindow::CanopyWindow (CanopyProcessor& p) : d (std::make_unique<Impl> (p))
{
    auto& I = *d;
    skc::applyStyle();
    I.lnf.refresh();
    setLookAndFeel (&I.lnf);
    setSize (kW, kH);
    setWantsKeyboardFocus (false);

    auto place = [this] (juce::Component& c, juce::Rectangle<float> r) { c.setBounds (r.toNearestInt()); addAndMakeVisible (c); };
    auto& proc = static_cast<sk::SkProcessorBase&> (p);

    // ---- the display and its chips
    place (I.display, { 38.0f, 102.0f, kDisplayW, kDisplayH });
    I.chips.setBounds (juce::roundToInt (38.0f + kDisplayW - 18.0f - I.chips.totalWidth()), 102 + 14, juce::roundToInt (I.chips.totalWidth()) + 1, 22);
    addAndMakeVisible (I.chips);

    // ---- faders
    place (I.inMeter, { 38.0f, 370.0f, 28.0f, 215.0f });
    place (I.outFader, { 934.0f, 370.0f, 28.0f, 215.0f });

    // ---- header
    place (I.presetName, { 360.0f, 30.0f, 280.0f, 30.0f });
    I.presetName.text = [this] { auto& pr = d->proc; const int i = pr.getPresetIndex(); auto n = juce::isPositiveAndBelow (i, pr.numPresets()) ? pr.presetName (i) : juce::String ("Custom"); if (pr.presetIsEdited()) n << " *"; return n; };
    auto stepPreset = [this] (int s) { auto& pr = d->proc; const int n = pr.numPresets(); if (n > 0) { const int from = juce::isPositiveAndBelow (pr.getPresetIndex(), n) ? pr.getPresetIndex() : (s > 0 ? -1 : 0); pr.applyPreset ((from + s + n) % n); } };
    I.presetName.onClick = [stepPreset] { stepPreset (1); };
    I.bPrev.onClick = [stepPreset] { stepPreset (-1); };
    I.bNext.onClick = [stepPreset] { stepPreset (1); };
    place (I.bLoad, { 334.0f, 34.0f, 22.0f, 22.0f });
    place (I.bSave, { 644.0f, 34.0f, 22.0f, 22.0f });
    place (I.bPrev, { 680.0f, 34.0f, 22.0f, 22.0f });
    place (I.bNext, { 708.0f, 34.0f, 22.0f, 22.0f });
    place (I.bGear, { 964.0f, 34.0f, 22.0f, 22.0f });

    // preset menus (the kit's: factory, yours, save as new / over, delete)
    I.bLoad.onClick = [this]
    {
        auto& pr = d->proc; pr.refreshUserPresets();
        const int f = pr.numFactoryPresets(), total = pr.numPresets(), cur = pr.getPresetIndex();
        juce::PopupMenu m;
        m.addSectionHeader ("Factory");
        for (int i = 0; i < f; ++i) m.addItem (i + 1, pr.presetName (i), true, i == cur);
        if (total > f) { m.addSectionHeader ("Your presets"); for (int i = f; i < total; ++i) m.addItem (i + 1, pr.presetName (i), true, i == cur); }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&d->bLoad).withMaximumNumColumns (2),
                         [this] (int r) { if (r > 0) d->proc.applyPreset (r - 1); });
    };
    I.bSave.onClick = [this]
    {
        auto& pr = d->proc; const int cur = pr.getPresetIndex();
        juce::PopupMenu m;
        m.addItem (1, "Save as new preset...");
        if (pr.isUserPreset (cur)) { m.addItem (2, "Save over \"" + pr.presetName (cur) + "\""); m.addItem (3, "Delete \"" + pr.presetName (cur) + "\"..."); }
        m.addItem (4, "Show presets folder");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&d->bSave), [this, cur] (int r)
        {
            auto& pr2 = d->proc;
            if (r == 1)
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
            else if (r == 2) pr2.saveUserPreset (pr2.presetName (cur));
            else if (r == 3)
            {
                auto* w = new juce::AlertWindow ("Delete preset", "Delete \"" + pr2.presetName (cur) + "\"? This can't be undone.", juce::MessageBoxIconType::NoIcon, this);
                w->setLookAndFeel (&getLookAndFeel());
                w->addButton ("Delete", 1, juce::KeyPress (juce::KeyPress::returnKey));
                w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
                w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<CanopyWindow> (this), cur] (int res)
                { if (safe != nullptr && res == 1) safe->d->proc.deleteUserPreset (cur); }), true);
            }
            else if (r == 4) { auto folder = pr2.userPresetFolder(); folder.createDirectory(); folder.startAsProcess(); }
        });
    };
    I.bGear.onClick = [this]
    {
        auto content = std::make_unique<GearPanel> (d->proc);
        juce::CallOutBox::launchAsynchronously (std::move (content), d->bGear.getScreenBounds(), nullptr);
    };

    // a paid copy that has no key yet says so (the same dialog as every paid plugin)
    I.proc.recheckLicense();
    I.licenceKey.setColour (juce::TextButton::buttonColourId, C (0xff22252c));
    I.licenceKey.setColour (juce::TextButton::textColourOffId, C (0xffff9d8c));
    I.licenceKey.setTooltip ("This copy isn't activated: every 50 seconds the sound goes silent for 5 seconds. Click to enter your key.");
    I.licenceKey.onClick = [this]
    {
        sk::lic::showDialog (*this, d->proc.getName(), [this] (const juce::String& k) { return d->proc.activateLicense (k); }, [this] { d->licenceKey.setVisible (false); });
    };
    place (I.licenceKey, { 800.0f, 33.0f, 84.0f, 24.0f });
    I.licenceKey.setVisible (! I.proc.licensed.load());

    // ---- the four cards
    auto knob = [&] (int idx, const juce::String& name, juce::Rectangle<float> card, float x, float y, float dia, BKnob::Size sz, juce::Colour c, juce::StringArray ends = {})
    {
        auto k = std::make_unique<BKnob> (proc, idx, name, dia, sz, c, ends);
        k->placeDial (card.getX() + x, card.getY() + y);
        addAndMakeVisible (*k); d->knobs.push_back (std::move (k));
    };
    auto tile = [&] (const juce::String& title, juce::Colour c, juce::Colour b1, juce::Colour b2, juce::Colour glow, juce::Rectangle<float> card, float x, float y, float w, float h)
    {
        auto t = std::make_unique<Tile> (title, c, b1, b2, glow);
        t->setBounds ((int) (card.getX() + x), (int) (card.getY() + y), (int) w, (int) h);
        addAndMakeVisible (*t); d->tiles.push_back (std::move (t)); return d->tiles.back().get();
    };
    auto P = [this] (int i) { return d->proc.getParam (i); };

    // CENTRE
    knob (pCentre, "Centre", I.cCentre, 16, 54, 84, BKnob::lg, kCentre, { "0", "100" });
    tile ("CENTRE", kCentre, C (0xff3a2412), C (0xff1b1109), C (0x40ffa45c), I.cCentre, 112, 54, 88, 72)->content =
        [this, P] (juce::Graphics& g, juce::Rectangle<float> b) { drawReading (g, b, 28.0f, juce::String (juce::roundToInt (P (pCentre))), "%", kCentre); };
    knob (pFront, "Front", I.cCentre, 122, 142, 28, BKnob::sm, kCentre);
    knob (pPunch, "Punch", I.cCentre, 166, 142, 28, BKnob::sm, kCentre);
    // SURROUND
    knob (pSurround, "Surround", I.cSur, 16, 54, 84, BKnob::lg, kSur, { "0", "200" });
    I.mapTile = tile ("7.1", kSur, C (0xff10291f), C (0xff08130e), C (0x387be3a6), I.cSur, 112, 54, 88, 72);
    I.mapTile->content = [this] (juce::Graphics& g, juce::Rectangle<float> b)
    {
        static const struct { float x, y; int ch; } sp[8] = { { 20, 14, 0 }, { 44, 8, 2 }, { 68, 14, 1 }, { 12, 36, 4 }, { 76, 36, 5 }, { 24, 58, 6 }, { 64, 58, 7 }, { 44, 50, 3 } };
        const bool bus = d->haveView && d->view.surroundBus;
        for (auto& s : sp)
        {
            const bool here = s.ch < 2 || (bus && (s.ch < 6 || d->view.rears)) || ! d->haveView;
            const float v = d->lampSm[s.ch];
            g.setColour (kSur.withAlpha (here ? 0.15f + 0.85f * v : 0.06f));
            g.fillEllipse (b.getX() + s.x - 4.5f, b.getY() + s.y - 4.5f, 9.0f, 9.0f);
        }
        juce::Path leaf; leaf.startNewSubPath (44, 29); leaf.quadraticTo (50, 34, 44, 40); leaf.quadraticTo (38, 34, 44, 29); leaf.closeSubPath();
        g.setColour (C (0xffd6ff8a).withAlpha (0.9f)); g.fillPath (leaf, juce::AffineTransform::translation (b.getX(), b.getY()));
    };
    knob (pDepth, "Depth", I.cSur, 122, 142, 28, BKnob::sm, kSur);
    knob (pRearDark, "Rear dark", I.cSur, 166, 142, 28, BKnob::sm, kSur);
    // ROOM
    knob (pRoom, "Room", I.cRoom, 14, 50, 62, BKnob::md, kRoom);
    tile ("DECAY", kRoom, C (0xff251c45), C (0xff100c22), C (0x48a58cff), I.cRoom, 92, 48, 86, 50)->content =
        [P] (juce::Graphics& g, juce::Rectangle<float> b) { drawReading (g, b, 22.0f, juce::String (P (pRoomDecay), 2), "s", kRoom); };
    knob (pRoomSize, "Size", I.cRoom, 100, 104, 26, BKnob::sm, kRoom);
    knob (pRoomDecay, "Decay", I.cRoom, 146, 104, 26, BKnob::sm, kRoom);
    // BASS
    knob (pBass, "Bass", I.cBass, 14, 50, 62, BKnob::md, kBass);
    tile ("LFE", kBass, C (0xff13224a), C (0xff0a0f24), C (0x485b8cff), I.cBass, 92, 48, 92, 50)->content =
        [P] (juce::Graphics& g, juce::Rectangle<float> b) { drawReading (g, b, 22.0f, juce::String (juce::roundToInt (P (pCross))), "Hz", kBass); };
    // STRIP
    knob (pDecorr, "Decorr", I.cStrip, 210, 10, 26, BKnob::sm, kSur);
    knob (pMovement, "Move", I.cStrip, 256, 10, 26, BKnob::sm, kSur);
    I.cross.setBounds ((int) I.cStrip.getX() + 16, (int) I.cStrip.getY() + 10, 178, 50);
    addAndMakeVisible (I.cross);
    place (I.bypass, { I.cStrip.getRight() - 14.0f - 82.0f, I.cStrip.getY() + 16.0f, 82.0f, 30.0f });

    // the power buttons of Room and Bass: they set the dial to 0 and bring the old value back
    auto powerFor = [this] (PowerBtn& b, int idx, float& keep)
    {
        b.isOn = [this, idx] { return d->proc.getParam (idx) > 0.5f; };
        b.onClick = [this, idx, &keep]
        {
            PRef r (d->proc, idx);
            r.begin();
            if (d->proc.getParam (idx) > 0.5f) { keep = d->proc.getParam (idx); r.prm->setValueNotifyingHost (r.prm->convertTo0to1 (0.0f)); }
            else r.prm->setValueNotifyingHost (r.prm->convertTo0to1 (keep > 0.5f ? keep : d->proc.info (idx).def));
            r.end();
        };
    };
    powerFor (I.pwRoom, pRoom, I.prevRoom);
    powerFor (I.pwBass, pBass, I.prevBass);
    place (I.pwRoom, { I.cRoom.getRight() - 14.0f - 24.0f, I.cRoom.getY() + 14.0f, 24.0f, 24.0f });
    place (I.pwBass, { I.cBass.getRight() - 14.0f - 24.0f, I.cBass.getY() + 14.0f, 24.0f, 24.0f });

    startTimerHz (30);
}

CanopyWindow::~CanopyWindow() { stopTimer(); setLookAndFeel (nullptr); }

void CanopyWindow::timerCallback()
{
    auto& I = *d;
    if (I.proc.copyView (I.view)) I.haveView = true;
    const auto& v = I.view;
    for (int b = 0; b < 4; ++b) I.bandSm[b] += ((I.haveView ? v.bandIn[b] : 0.0f) - I.bandSm[b]) * 0.25f;
    for (int i = 0; i < 8; ++i)
    {
        const float t = I.haveView ? juce::jlimit (0.0f, 1.0f, std::sqrt (v.ch[i]) * 1.1f) : 0.0f;
        I.lampSm[i] += (t - I.lampSm[i]) * (t > I.lampSm[i] ? 0.5f : 0.12f);
    }
    auto sm = [] (float& s, float t) { s += (t - s) * 0.15f; };
    sm (I.lfeSm, I.lampSm[3]); sm (I.centreSm, I.lampSm[2]); sm (I.surSm, 0.5f * (I.lampSm[4] + I.lampSm[5])); sm (I.ambSm, I.haveView ? juce::jlimit (0.0f, 1.0f, v.ambient * 2.0f) : 0.0f);
    sm (I.inLSm, I.haveView ? juce::jlimit (0.0f, 1.0f, std::sqrt (v.inL)) : 0.0f);
    sm (I.inRSm, I.haveView ? juce::jlimit (0.0f, 1.0f, std::sqrt (v.inR)) : 0.0f);

    auto& dl = I.display.live;
    for (int b = 0; b < 4; ++b) dl.bandIn[b] = I.bandSm[b];
    dl.lfe = I.lfeSm; dl.centre = I.centreSm; dl.sur = I.surSm; dl.ambient = I.ambSm; dl.have = I.haveView;
    dl.bypass = I.isBypassed(); dl.t = juce::Time::getMillisecondCounterHiRes() * 0.001;
    I.display.repaint();
    I.inMeter.l = I.inLSm; I.inMeter.r = I.inRSm; I.inMeter.repaint();
    for (auto& k : I.knobs) k->refresh();
    for (auto& t : I.tiles) t->repaint();
    I.chips.refresh(); I.outFader.refresh(); I.cross.refresh(); I.bypass.refresh();
    I.pwRoom.repaint(); I.pwBass.repaint();
    I.presetName.repaint();
    if (I.licenceKey.isVisible() && I.proc.licensed.load()) I.licenceKey.setVisible (false);
}

//==============================================================================
void CanopyWindow::paint (juce::Graphics& g)
{
    auto& I = *d;
    // the ground
    g.fillAll (kGround2);
    g.setGradientFill (juce::ColourGradient (kGround, 500.0f, -60.0f, kGround2, 500.0f + 760.0f, -60.0f, true));
    g.fillRect (getLocalBounds());

    // brand
    g.setColour (kLeaf.withAlpha (0.18f)); g.fillEllipse (35.0f, 31.0f, 34.0f, 34.0f);
    g.setGradientFill (juce::ColourGradient (C (0xffd6ff8a), 40.0f + 9.6f, 36.0f + 7.2f, C (0xff5f9a1c), 40.0f + 24.0f, 36.0f + 24.0f, true));
    g.fillEllipse (40.0f, 36.0f, 24.0f, 24.0f);
    g.setColour (kInk2); g.setFont (ui (21.0f, 0.14f));
    g.drawText ("AUDIO SUMMONER", juce::Rectangle<float> (76.0f, 34.0f, 260.0f, 28.0f), juce::Justification::centredLeft, false);

    // the preset bar
    {
        const juce::Rectangle<float> r (330.0f, 30.0f, 340.0f, 30.0f);
        g.setColour (kRim); g.fillRoundedRectangle (r, 15.0f);
        g.setColour (C (0xff1d2027)); g.fillRoundedRectangle (r.reduced (1.0f), 14.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.6f), 0.0f, r.getY(), juce::Colours::transparentBlack, 0.0f, r.getY() + 8.0f, false));
        g.fillRoundedRectangle (r.reduced (1.0f).withHeight (9.0f), 8.0f);
    }

    // the housing
    {
        juce::Path body; body.addRoundedRectangle (I.house, 44.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.55f), 40, { 0, 34 }).drawForPath (g, body);
        g.setColour (kRimDark); g.fillRoundedRectangle (I.house.expanded (3.0f), 47.0f);
        g.setColour (C (0xff50566a)); g.fillRoundedRectangle (I.house.expanded (2.0f), 46.0f);
        g.setGradientFill (juce::ColourGradient (kHouse1, 0.0f, I.house.getY(), kHouse2, 0.0f, I.house.getBottom(), false));
        g.fillPath (body);
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (I.house.withHeight (46).toNearestInt());
        g.setColour (juce::Colours::white.withAlpha (0.1f)); g.drawRoundedRectangle (I.house.reduced (1.0f), 43.0f, 2.0f);
    }

    // the cards
    auto card = [&] (juce::Rectangle<float> r, float rad)
    {
        juce::Path p; p.addRoundedRectangle (r, rad);
        juce::DropShadow (juce::Colours::black.withAlpha (0.4f), 8, { 0, 6 }).drawForPath (g, p);
        g.setColour (kRimDark); g.fillRoundedRectangle (r.expanded (1.0f), rad + 1.0f);
        g.setGradientFill (juce::ColourGradient (kCard1, 0.0f, r.getY(), kCard2, 0.0f, r.getBottom(), false));
        g.fillPath (p);
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (p);
        g.reduceClipRegion (r.withHeight (rad).toNearestInt());
        g.setColour (juce::Colours::white.withAlpha (0.1f)); g.drawRoundedRectangle (r.reduced (0.75f), rad, 1.5f);
        g.restoreState(); g.saveState(); g.reduceClipRegion (p);
        g.setColour (juce::Colours::black.withAlpha (0.3f)); g.drawRoundedRectangle (r.reduced (1.0f), rad, 2.0f);
    };
    card (I.cCentre, 26.0f); card (I.cSur, 26.0f); card (I.cRoom, 26.0f); card (I.cBass, 26.0f); card (I.cStrip, 22.0f);
    g.setColour (kInk); g.setFont (ui (19.0f, 0.06f));
    for (auto& t : { std::make_pair (&I.cCentre, "CENTRE"), std::make_pair (&I.cSur, "SURROUND"), std::make_pair (&I.cRoom, "ROOM"), std::make_pair (&I.cBass, "BASS") })
        g.drawText (t.second, juce::Rectangle<float> (t.first->getX() + 18.0f, t.first->getY() + 14.0f, 160.0f, 26.0f), juce::Justification::centredLeft, false);

    // fader names
    g.setColour (kInk3); g.setFont (ui (10.0f, 0.14f));
    g.drawText ("IN", juce::Rectangle<float> (28.0f, 590.0f, 48.0f, 14.0f), juce::Justification::centred, false);
    g.drawText ("OUT", juce::Rectangle<float> (924.0f, 590.0f, 48.0f, 14.0f), juce::Justification::centred, false);

    grimoire::credit (g, juce::Rectangle<float> (20.0f, 618.0f, 960.0f, 18.0f), kInk3, juce::Justification::centred);
}
