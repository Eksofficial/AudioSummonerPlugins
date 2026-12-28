#include "SanctumEditor.h"
#include "SanctumAssets.h"
#include "SkRite.h"
#include <cmath>
#include <algorithm>
#include <map>

using namespace snc;
using namespace snc::ui;

// The window is the family's Rite frame (as Conflagration's): title, preset chip, gear, help, the buttons, the hint line and the footer.
// The rack stands in its stage. It is tall (the plates are), so the first window is shrunk to fit the screen.
juce::AudioProcessorEditor* SanctumTraits::createEditor (sk::SkProcessorBase& p)
{
    sanctumPalette();
    auto* w = sk::rite::makeEditor<RackEditor> (static_cast<SanctumProcessor&> (p));
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto a = d->userArea;
        const float maxSc = juce::jmin (0.90f * (float) a.getHeight() / (float) RackEditor::kDesignH, 0.96f * (float) a.getWidth() / (float) RackEditor::kDesignW);
        const float sc = (float) w->getWidth() / (float) RackEditor::kDesignW;
        if (maxSc > 0.3f && sc > maxSc) w->setSize (juce::roundToInt ((float) RackEditor::kDesignW * maxSc), juce::roundToInt ((float) RackEditor::kDesignH * maxSc));
    }
    return w;
}

//==============================================================================
// Fonts (sizes are design sizes; the Grimoire helpers add sk::kTextScale)
juce::Font snc::ui::cinzel (float h)
{
   #if SK_HAS_CINZEL
    static const juce::Typeface::Ptr face = juce::Typeface::createSystemTypefaceFor (SkFonts::CinzelBold_ttf, (size_t) SkFonts::CinzelBold_ttfSize);
    if (face != nullptr) return juce::Font (juce::FontOptions (face).withHeight (h * sk::kTextScale));
   #endif
    return juce::Font (juce::FontOptions ("Georgia", h * sk::kTextScale, juce::Font::bold));
}
juce::Font snc::ui::sc (float h)    { return grimoire::display (h); }
juce::Font snc::ui::serif (float h) { return grimoire::body (h); }
juce::Font snc::ui::ital (float h)  { return grimoire::italic (h); }
juce::Font snc::ui::sans (float h, bool bold) { return juce::Font (juce::FontOptions (juce::Font::getDefaultSansSerifFontName(), h * sk::kTextScale, bold ? juce::Font::bold : juce::Font::plain)); }

namespace
{
    juce::Colour capDark() { return juce::Colour (0xff4a3a34); }
    const char* const kRoman[] = { "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII", "XIII", "XIV", "XV",
                                   "XVI", "XVII", "XVIII", "XIX", "XX", "XXI", "XXII", "XXIII", "XXIV" };
    juce::String roman (int n) { return juce::isPositiveAndBelow (n - 1, 24) ? juce::String (kRoman[n - 1]) : juce::String (n); }

    float dbToBar (float db) { return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); }
    float physScale (juce::Graphics& g) { return juce::jlimit (1.0f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor()); }

    //==========================================================================
    // Light comes from the top left. Small helpers for depth.

    // text that sits in the plate: engraved on light plates (light under it), printed on dark ones (shadow under it)
    void inlaid (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Justification j, juce::Colour col, bool light)
    {
        g.setColour (light ? juce::Colours::white.withAlpha (0.55f) : juce::Colours::black.withAlpha (0.75f));
        g.drawText (t, r.translated (0.0f, 1.0f), j, false);
        g.setColour (col);
        g.drawText (t, r, j, false);
    }

    // a soft shadow under a rounded shape (a few stacked layers: cheaper than a blur, and it is drawn often)
    void softShadow (juce::Graphics& g, juce::Rectangle<float> r, float corner, float spread, juce::Point<float> off, float alpha)
    {
        const int n = 5;
        for (int i = n; i >= 1; --i)
        {
            const float t = (float) i / (float) n;
            g.setColour (juce::Colours::black.withAlpha (alpha * (1.0f - t) * 0.55f + 0.02f));
            g.fillRoundedRectangle (r.translated (off.x, off.y).expanded (spread * t), corner + spread * t);
        }
    }
    void softShadowEllipse (juce::Graphics& g, juce::Rectangle<float> r, float spread, juce::Point<float> off, float alpha)
    {
        const int n = 6;
        for (int i = n; i >= 1; --i)
        {
            const float t = (float) i / (float) n;
            g.setColour (juce::Colours::black.withAlpha (alpha * (1.0f - t) * 0.5f + 0.015f));
            g.fillEllipse (r.translated (off.x, off.y).expanded (spread * t));
        }
    }

    // a recess: a dark well with its inner shadow at the top and left and a catch of light on the bottom edge
    void recess (juce::Graphics& g, juce::Rectangle<float> r, float corner, juce::Colour fill, bool light)
    {
        g.setColour (fill);
        g.fillRoundedRectangle (r, corner);
        juce::Graphics::ScopedSaveState s (g);
        juce::Path p; p.addRoundedRectangle (r, corner);
        g.reduceClipRegion (p);
        for (int i = 0; i < 4; ++i)
        {
            g.setColour (juce::Colours::black.withAlpha (0.22f - 0.05f * (float) i));
            g.drawRoundedRectangle (r.translated (1.0f + (float) i * 0.6f, 1.2f + (float) i * 0.8f).expanded (1.0f), corner, 1.6f);
        }
        g.setColour (juce::Colours::white.withAlpha (light ? 0.45f : 0.07f));
        g.drawLine (r.getX() + corner, r.getBottom() - 0.5f, r.getRight() - corner, r.getBottom() - 0.5f, 1.0f);
    }

    // glass over a display: a soft reflection across the top
    void glass (juce::Graphics& g, juce::Rectangle<float> r, float corner)
    {
        juce::Graphics::ScopedSaveState s (g);
        juce::Path p; p.addRoundedRectangle (r, corner);
        g.reduceClipRegion (p);
        juce::Path refl;
        refl.startNewSubPath (r.getX(), r.getY());
        refl.lineTo (r.getRight(), r.getY());
        refl.lineTo (r.getRight(), r.getY() + r.getHeight() * 0.18f);
        refl.quadraticTo (r.getCentreX(), r.getY() + r.getHeight() * 0.46f, r.getX(), r.getY() + r.getHeight() * 0.34f);
        refl.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.10f), 0.0f, r.getY(), juce::Colours::white.withAlpha (0.01f), 0.0f, r.getY() + r.getHeight() * 0.45f, false));
        g.fillPath (refl);
    }

    // a screw with a cross head, sunk a little into the plate
    void screw (juce::Graphics& g, float cx, float cy, bool light, float angle)
    {
        const juce::Rectangle<float> r (cx - 5.0f, cy - 5.0f, 10.0f, 10.0f);
        g.setColour (juce::Colours::black.withAlpha (light ? 0.25f : 0.6f));
        g.fillEllipse (r.expanded (1.2f).translated (0.4f, 0.8f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe8e0d2), r.getX() + 2.0f, r.getY() + 1.5f, juce::Colour (0xff3e3833), r.getRight() - 1.0f, r.getBottom(), true));
        g.fillEllipse (r);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawEllipse (r.reduced (0.3f), 0.6f);
        const float c = std::cos (angle) * 3.4f, s = std::sin (angle) * 3.4f;
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawLine (cx - c, cy - s, cx + c, cy + s, 1.6f);
        g.drawLine (cx + s, cy - c, cx - s, cy + c, 1.6f);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawLine (cx - c + 0.5f, cy - s + 0.7f, cx + c + 0.5f, cy + s + 0.7f, 0.5f);
    }

    // an LED lens: dark glass when off, a lit bead with a halo when on
    void lamp (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour on, float level)
    {
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillEllipse (r.expanded (1.5f));
        g.setColour (juce::Colour (0xff3a3330));
        g.drawEllipse (r.expanded (1.5f), 0.8f);
        if (level > 0.02f)
        {
            for (int i = 3; i >= 1; --i) { g.setColour (on.withAlpha (0.10f * level)); g.fillEllipse (r.expanded (2.5f * (float) i)); }
            g.setGradientFill (juce::ColourGradient (on.brighter (0.9f).interpolatedWith (juce::Colours::white, 0.3f * level), r.getCentreX(), r.getCentreY() - 1.0f,
                                                     on.darker (0.4f), r.getRight(), r.getBottom(), true));
        }
        else
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a2a20), r.getCentreX(), r.getCentreY() - 1.0f, juce::Colour (0xff140c0a), r.getRight(), r.getBottom(), true));
        g.fillEllipse (r);
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.fillEllipse (r.getX() + r.getWidth() * 0.22f, r.getY() + r.getHeight() * 0.16f, r.getWidth() * 0.32f, r.getHeight() * 0.26f);
    }

    // a row of LEDs, lit from the left (or the bottom); the top cells turn ember, then blood
    void ladder (juce::Graphics& g, juce::Rectangle<float> r, int n, float lit, bool vertical, bool light)
    {
        recess (g, r.expanded (2.5f), 2.0f, juce::Colour (0xff0d0909), light);
        const float gap = 2.0f;
        const float cell = ((vertical ? r.getHeight() : r.getWidth()) - gap * (float) (n - 1)) / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const bool on = (float) i < lit * (float) n;
            const juce::Colour col = i >= n - 2 ? c::blood : (i >= n - 4 ? c::ember : c::gold);
            const float o = (float) i * (cell + gap);
            const auto cr = vertical ? juce::Rectangle<float> (r.getX(), r.getBottom() - o - cell, r.getWidth(), cell)
                                     : juce::Rectangle<float> (r.getX() + o, r.getY(), cell, r.getHeight());
            if (on) { g.setColour (col.withAlpha (0.25f)); g.fillRoundedRectangle (cr.expanded (1.5f), 1.5f); }
            g.setColour (on ? col.brighter (0.25f) : col.withAlpha (0.13f));
            g.fillRoundedRectangle (cr, 1.0f);
            if (on) { g.setColour (juce::Colours::white.withAlpha (0.25f)); g.fillRect (cr.withHeight (juce::jmax (1.0f, cr.getHeight() * 0.3f))); }
        }
    }

    //==========================================================================
    // Materials: a faceplate's grain made once into an image (value noise; brushed metal runs strokes along one axis)
    float hash (int x, int y, unsigned seed)
    {
        unsigned h = (unsigned) x * 374761393u + (unsigned) y * 668265263u + seed * 2246822519u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return (float) ((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
    }
    float vnoise (float x, float y, unsigned seed)
    {
        const int xi = (int) std::floor (x), yi = (int) std::floor (y);
        float fx = x - (float) xi, fy = y - (float) yi;
        fx = fx * fx * (3.0f - 2.0f * fx); fy = fy * fy * (3.0f - 2.0f * fy);
        const float a = hash (xi, yi, seed), b = hash (xi + 1, yi, seed), c2 = hash (xi, yi + 1, seed), d = hash (xi + 1, yi + 1, seed);
        return a + (b - a) * fx + (c2 - a) * fy + (a - b - c2 + d) * fx * fy;
    }

    juce::Image makeMaterial (int w, int h, float scale, Mat mat, juce::Colour top, juce::Colour bottom, unsigned seed)
    {
        const int pw = juce::jmax (1, juce::roundToInt ((float) w * scale)), ph = juce::jmax (1, juce::roundToInt ((float) h * scale));
        juce::Image img (juce::Image::ARGB, pw, ph, false);
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        std::vector<float> col ((size_t) pw), row ((size_t) ph);
        for (int x = 0; x < pw; ++x) col[(size_t) x] = hash (x, 7, seed) * 0.6f + vnoise ((float) x * 0.35f, 3.0f, seed) * 0.4f;
        for (int y = 0; y < ph; ++y) row[(size_t) y] = hash (11, y, seed) * 0.6f + vnoise (5.0f, (float) y * 0.35f, seed) * 0.4f;
        const float inv = 1.0f / scale;
        for (int y = 0; y < ph; ++y)
        {
            const float ty = (float) y / (float) juce::jmax (1, ph - 1);
            const juce::Colour base = top.interpolatedWith (bottom, ty);
            const float br = base.getFloatRed(), bgc = base.getFloatGreen(), bb = base.getFloatBlue();
            for (int x = 0; x < pw; ++x)
            {
                const float dx = (float) x * inv, dy = (float) y * inv;
                float v = 0.0f;   // brightness change, about -0.1..0.1
                switch (mat)
                {
                    case Mat::brushedV: v = (col[(size_t) x] - 0.5f) * 0.11f + (vnoise ((float) x * 0.9f, dy * 0.02f, seed + 1) - 0.5f) * 0.05f + (hash (x, y, seed) - 0.5f) * 0.025f; break;
                    case Mat::brushedH: v = (row[(size_t) y] - 0.5f) * 0.10f + (vnoise (dx * 0.02f, (float) y * 0.9f, seed + 1) - 0.5f) * 0.05f + (hash (x, y, seed) - 0.5f) * 0.025f; break;
                    case Mat::hammer:   { const float n = vnoise (dx * 0.42f, dy * 0.42f, seed) * 0.65f + vnoise (dx * 1.3f, dy * 1.3f, seed + 3) * 0.35f;
                                          v = (n - 0.5f) * 0.17f + (hash (x, y, seed) - 0.5f) * 0.02f; break; }
                    case Mat::paint:    v = (vnoise (dx * 0.08f, dy * 0.08f, seed) - 0.5f) * 0.05f + (hash (x, y, seed) - 0.5f) * 0.035f; break;
                    case Mat::gloss:    v = (vnoise (dx * 0.03f, dy * 0.03f, seed) - 0.5f) * 0.04f + (hash (x, y, seed) - 0.5f) * 0.01f; break;
                    case Mat::crinkle:  { const float n = vnoise (dx * 0.9f, dy * 0.9f, seed);
                                          v = (n - 0.5f) * 0.20f + (hash (x / 2, y / 2, seed) - 0.5f) * 0.06f; break; }
                    case Mat::wood:     break;
                }
                const float m = 1.0f + v * 1.6f;
                bd.setPixelColour (x, y, juce::Colour::fromFloatRGBA (juce::jlimit (0.0f, 1.0f, br * m + v * 0.05f),
                                                                       juce::jlimit (0.0f, 1.0f, bgc * m + v * 0.05f),
                                                                       juce::jlimit (0.0f, 1.0f, bb * m + v * 0.05f), 1.0f));
            }
        }
        return img;
    }

    // walnut: long wavy grain along the height
    juce::Image makeWood (int w, int h, float scale, unsigned seed)
    {
        const int pw = juce::roundToInt ((float) w * scale), ph = juce::roundToInt ((float) h * scale);
        juce::Image img (juce::Image::ARGB, pw, ph, false);
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        const juce::Colour light (0xff5a341c), dark (0xff24130a);
        for (int y = 0; y < ph; ++y)
            for (int x = 0; x < pw; ++x)
            {
                const float dx = (float) x / scale, dy = (float) y / scale;
                const float warp = vnoise (dx * 0.05f, dy * 0.006f, seed) * 9.0f;
                const float ring = 0.5f + 0.5f * std::sin ((dx + warp) * 1.25f);
                const float fine = vnoise (dx * 1.8f, dy * 0.05f, seed + 5);
                const float t = juce::jlimit (0.0f, 1.0f, ring * 0.55f + fine * 0.45f);
                bd.setPixelColour (x, y, dark.interpolatedWith (light, t * t));
            }
        return img;
    }

    //==========================================================================
    // Knob bodies, made once per style, size and colour (the light does not turn with the knob, so neither does the body)
}

//==============================================================================
Look::Look()
{
    setColour (juce::PopupMenu::backgroundColourId, c::raised);
    setColour (juce::PopupMenu::textColourId, c::fg);
    setColour (juce::PopupMenu::headerTextColourId, c::gold);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, c::ember);
    setColour (juce::PopupMenu::highlightedTextColourId, c::bg);
}

void Look::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    // a short fader: a slot sunk into the panel, the travel lit ember, a cap with a grip line
    const auto slot = juce::Rectangle<float> ((float) x, (float) y + (float) h * 0.5f - 2.5f, (float) w, 5.0f);
    recess (g, slot, 2.5f, juce::Colour (0xff080606), false);
    g.setColour (c::ember.withAlpha (s.isMouseOverOrDragging() ? 0.95f : 0.8f));
    g.fillRoundedRectangle (slot.reduced (1.5f).withRight (pos), 1.5f);
    const auto capR = juce::Rectangle<float> (9.0f, 15.0f).withCentre ({ pos, slot.getCentreY() });
    softShadow (g, capR, 2.0f, 2.0f, { 1.0f, 2.0f }, 0.7f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd8d0c2), capR.getX(), capR.getY(), juce::Colour (0xff5a524a), capR.getX(), capR.getBottom(), false));
    g.fillRoundedRectangle (capR, 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawRoundedRectangle (capR, 2.0f, 0.7f);
    g.setColour (c::ember);
    g.fillRect (capR.getCentreX() - 0.75f, capR.getY() + 2.5f, 1.5f, capR.getHeight() - 5.0f);
}

//==============================================================================
Key::Key (const juce::String& t, bool lt, Style s) : text (t), light (lt), style (s)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void Key::paint (juce::Graphics& g)
{
    // a push key with a body: raised when out, sunk and lit when in
    const bool on = isOn ? isOn() : false;
    const bool over = isMouseOver();
    const bool down = isMouseButtonDown();
    const auto full = getLocalBounds().toFloat();
    const juce::String t = textFn ? textFn() : text;
    const bool pressed = on || down;
    auto r = full.reduced (1.0f, 1.0f).withTrimmedBottom (2.0f);
    if (pressed) r = r.translated (0.0f, 1.0f);

    // the hole it sits in, and the key's own shadow when it stands up
    g.setColour (juce::Colours::black.withAlpha (light ? 0.30f : 0.65f));
    g.fillRoundedRectangle (full.withTrimmedBottom (0.5f), 3.0f);
    if (! pressed) { g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.translated (0.0f, 1.8f), 2.5f); }

    const bool lit = on && style != plain;
    juce::Colour faceTop, faceBot, txt;
    if (lit)        { faceTop = c::emberHi; faceBot = c::ember.darker (0.25f); txt = juce::Colour (0xff2a120a); }
    else if (light) { faceTop = juce::Colour (0xfff3f3f0); faceBot = juce::Colour (0xffc2c3bf); txt = on ? juce::Colour (0xffa83c14) : c::lLab; }
    else            { faceTop = over ? juce::Colour (0xff484848) : juce::Colour (0xff363636); faceBot = juce::Colour (0xff141414); txt = on ? c::emberHi : c::fg.withAlpha (0.85f); }
    if (lit) for (int i = 2; i >= 1; --i) { g.setColour (c::ember.withAlpha (0.18f)); g.fillRoundedRectangle (r.expanded (2.0f * (float) i), 3.0f + (float) i); }
    g.setGradientFill (juce::ColourGradient (faceTop, 0.0f, r.getY(), faceBot, 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, 2.5f);
    g.setColour (juce::Colours::white.withAlpha (lit ? 0.45f : (light ? 0.7f : 0.14f)));
    g.drawLine (r.getX() + 2.5f, r.getY() + 0.7f, r.getRight() - 2.5f, r.getY() + 0.7f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawRoundedRectangle (r, 2.5f, 0.8f);
    if (on && style == plain)   // a plain key that is in: a lit strip along its top
    {
        const auto strip = r.reduced (4.0f, 0.0f).withHeight (2.2f).translated (0.0f, 2.0f);
        g.setColour (c::ember.withAlpha (0.35f)); g.fillRoundedRectangle (strip.expanded (1.5f), 1.5f);
        g.setColour (c::emberHi); g.fillRoundedRectangle (strip, 1.0f);
    }
    g.setFont (sc (fontSize));
    inlaid (g, t, r.translated (0.0f, on && style == plain ? 1.0f : 0.0f), juce::Justification::centred, txt, light || lit);
}

void Key::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasClicked() && getLocalBounds().contains (e.getPosition()) && onClick) onClick();
    repaint();
}

void Key::refresh()
{
    const bool on = isOn ? isOn() : false;
    const juce::String t = textFn ? textFn() : text;
    if (on != lastOn || t != lastText) { lastOn = on; lastText = t; repaint(); }
}

//==============================================================================
Bar::Bar (SanctumProcessor& p, int prm, const juce::String& l) : proc (p), param (prm), label (l)
{
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setPopupMenuEnabled (false);
    addAndMakeVisible (slider);
    if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (proc.state->getParameter (proc.info (param).id)))
    {
        att = std::make_unique<juce::SliderParameterAttachment> (*rp, slider);
        slider.setDoubleClickReturnValue (true, (double) proc.info (param).def);
    }
    slider.onValueChange = [this] { repaint(); };
}

// 0.10: Blend sits on bay VII's own bar (Kristoff), so it reads as the Side Chapel's: a panel like the card bars beside it
void Bar::resized() { slider.setBounds (6, 13, getWidth() - 12, getHeight() - 15); }

void Bar::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    softShadow (g, b, 3.0f, 3.0f, { 0.0f, 2.0f }, 0.6f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2d2224), 0.0f, b.getY(), juce::Colour (0xff161011), 0.0f, b.getBottom(), false));
    g.fillRoundedRectangle (b, 3.0f);
    g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawLine (b.getX() + 3.0f, b.getY() + 0.8f, b.getRight() - 3.0f, b.getY() + 0.8f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.8f)); g.drawRoundedRectangle (b, 3.0f, 0.9f);
    const juce::Rectangle<float> top (7.0f, 2.0f, (float) getWidth() - 14.0f, 12.0f);
    g.setFont (sc (10.5f));
    inlaid (g, label, top, juce::Justification::centredLeft, c::gold, false);
    g.setFont (serif (11.0f));
    inlaid (g, formatValue (proc.info (param), proc.getParam (param)), top, juce::Justification::centredRight, c::fg, false);
}

//==============================================================================
// Values, images, parameter ids

juce::String snc::ui::formatValue (const sk::ParamInfo& info, float v)
{
    if (info.kind == 2 && info.choices != nullptr) return info.choices[juce::jlimit (0, info.numChoices - 1, juce::roundToInt (v))];
    if (info.kind == 1) return v > 0.5f ? "On" : "Off";
    const juce::String unit (info.unit);
    if (unit == "Hz")
    {
        if (v >= 1000.0f) return juce::String (v / 1000.0f, v >= 9950.0f ? 0 : 1) + " kHz";
        return juce::String (juce::roundToInt (v)) + " Hz";
    }
    if (unit == ":1") return juce::String (v, v >= 10.0f ? 0 : 1) + ":1";
    juce::String s = juce::String (v, info.decimals);
    if (info.signedDisplay && v > 0.0f) s = "+" + s;
    return unit.isEmpty() ? s : s + " " + unit;
}

const juce::Image& snc::ui::asset (const char* name)
{
    static std::map<std::string, juce::Image> cache;
    auto it = cache.find (name);
    if (it == cache.end())
    {
        int size = 0;
        const char* data = SanctumAssets::getNamedResource (name, size);
        juce::Image img = data != nullptr ? juce::ImageFileFormat::loadFrom (data, (size_t) size) : juce::Image();
        jassert (img.isValid());   // a name in SanctumArt.h with no file in Assets/
        it = cache.emplace (name, img).first;
    }
    return it->second;
}

namespace
{
    int paramIndex (const char* id)
    {
        static std::map<std::string, int> m;
        if (m.empty()) for (int i = 0; i < kNumParams; ++i) m[kParams[i].id] = i;
        const auto it = m.find (id);
        return it == m.end() ? -1 : it->second;
    }

    // each card's In switch, by the card's parameter prefix
    const char* const kPrefix[kNumModules] = { "", "vl", "eq", "hs", "cp", "br", "un", "rv", "lm", "vg", "se", "st", "ch", "ec",
                                               "gd", "sh", "cv", "sc", "sr", "wg", "ab", "pg", "fl" };

    // "needle_130_png" -> "needle_130_shadow_png"
    std::string withSuffix (const char* img, const char* suffix)
    {
        std::string s (img);
        return s.substr (0, s.size() - 4) + suffix + "_png";
    }

    std::vector<std::string> split (const char* list)
    {
        std::vector<std::string> out;
        if (list == nullptr) return out;
        juce::StringArray a; a.addTokens (list, ",", "");
        for (auto& t : a) out.push_back (t.toStdString());
        return out;
    }

    // a lit lamp image, drawn over the plate's dark lens: its size follows the lens (the images are made for a lens of radius 2.75 pt)
    void drawLamp (juce::Graphics& g, const juce::Image& img, float cx, float cy, float r, float b)
    {
        if (b <= 0.01f || ! img.isValid()) return;
        const float s = (float) img.getWidth() * 0.5f * (r / 2.75f);
        g.setOpacity (juce::jlimit (0.0f, 1.0f, b));
        g.drawImage (img, { cx - s * 0.5f, cy - s * 0.5f, s, s });
        g.setOpacity (1.0f);
    }
}

//==============================================================================
Part::Part (Card& c, SanctumProcessor& p, const art::Ctl& ct, int prm) : ctl (ct), param (prm), card (c), proc (p)
{
    rp = dynamic_cast<juce::RangedAudioParameter*> (proc.state->getParameter (proc.info (param).id));
    if (ctl.img != nullptr && ctl.kind != art::eye)
    {
        strip = asset (ctl.img);
        fw = ctl.frame > 0 ? ctl.frame : juce::jmax (1, strip.getWidth());
        frames = juce::jmax (1, strip.getHeight() / fw);
    }
    if (ctl.kind == art::button && ctl.lit != nullptr) lit = asset (ctl.lit);
    const float size = ctl.kind == art::eye ? ctl.r * 2.0f : (float) fw * 0.5f;
    if (ctl.kind == art::slider)   // the whole track, so the cap can travel along it
        setBounds (juce::Rectangle<float> ({ ctl.x, ctl.y }, { ctl.x + ctl.dx, ctl.y + ctl.dy }).expanded (size * 0.5f).getSmallestIntegerContainer());
    else
        setBounds (juce::Rectangle<float> (ctl.x - size * 0.5f, ctl.y - size * 0.5f, size, size).getSmallestIntegerContainer());
    setMouseCursor (ctl.kind == art::knob ? juce::MouseCursor::UpDownResizeCursor
                    : ctl.kind == art::slider ? (std::abs (ctl.dy) > std::abs (ctl.dx) ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::LeftRightResizeCursor)
                    : juce::MouseCursor::PointingHandCursor);
    const auto& info = proc.info (param);
    juce::String tip = juce::String (info.name);
    if (const char* h = snc::help (param)) if (*h != 0) tip << "\n" << h;
    setTooltip (tip);
}

juce::Point<float> Part::capAt (float norm) const
{
    return juce::Point<float> (ctl.x + ctl.dx * norm, ctl.y + ctl.dy * norm) - getPosition().toFloat();
}

bool Part::hitTest (int x, int y)
{
    const auto c = ctl.kind == art::slider ? capAt (rp != nullptr ? rp->getValue() : 0.0f) : getLocalBounds().toFloat().getCentre();
    return juce::Point<float> ((float) x, (float) y).getDistanceFrom (c) <= juce::jmax (8.0f, ctl.r);
}

int Part::frameNow() const
{
    const float v = proc.getParam (param);
    switch (ctl.kind)
    {
        case art::knob:   return juce::jlimit (0, frames - 1, juce::roundToInt ((rp != nullptr ? rp->getValue() : 0.0f) * (float) (frames - 1)));
        case art::slider: return juce::roundToInt ((rp != nullptr ? rp->getValue() : 0.0f) * 1000.0f);   // a position, not a frame
        case art::sel:
        {
            const int i = juce::roundToInt (v);
            if (juce::isPositiveAndBelow (i, (int) ctl.choiceFrames.size())) return juce::jlimit (0, frames - 1, ctl.choiceFrames[(size_t) i]);
            return juce::jlimit (0, frames - 1, i);
        }
        case art::toggle: case art::button: return v > 0.5f ? juce::jmin (1, frames - 1) : 0;
        default: return juce::roundToInt (v);
    }
}

void Part::paint (juce::Graphics& g)
{
    if (ctl.kind == art::eye || ! strip.isValid()) return;
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    const int f = frameNow();
    lastFrame = f;
    if (ctl.kind == art::slider)
    {
        const auto c = capAt ((float) f / 1000.0f);
        const float s = (float) fw * 0.5f;
        g.drawImage (strip, juce::Rectangle<float> (c.x - s * 0.5f, c.y - s * 0.5f, s, s));
        return;
    }
    g.drawImage (strip, 0, 0, getWidth(), getHeight(), 0, f * fw, fw, fw);
    if (ctl.kind == art::button && proc.getParam (param) > 0.5f)
        drawLamp (g, lit, (float) getWidth() * 0.5f, (float) getHeight() * 0.5f, 3.2f, 0.9f);
}

void Part::refresh()
{
    if (ctl.kind != art::eye && frameNow() != lastFrame) repaint();
}

juce::String Part::valueText() const { return formatValue (proc.info (param), proc.getParam (param)); }

void Part::gesture (bool begin)
{
    if (rp == nullptr) return;
    if (begin) rp->beginChangeGesture(); else rp->endChangeGesture();
}

void Part::set (float plain)
{
    if (rp != nullptr) rp->setValueNotifyingHost (rp->convertTo0to1 (plain));
}

void Part::mouseEnter (const juce::MouseEvent&) { if (ctl.kind != art::eye) card.showValue (this); }
void Part::mouseExit (const juce::MouseEvent&)  { if (! dragging) card.showValue (nullptr); }

void Part::mouseDown (const juce::MouseEvent& e)
{
    moved = false;
    if (rp == nullptr) return;
    const auto& info = proc.info (param);
    if (e.mods.isPopupMenu() && info.kind == 2)
    {
        juce::PopupMenu m;
        const int cur = juce::roundToInt (proc.getParam (param));
        for (int i = 0; i < info.numChoices; ++i) m.addItem (i + 1, info.choices[i], true, i == cur);
        juce::Component::SafePointer<Part> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
        {
            if (safe != nullptr && r > 0) safe->proc.setParamFromUi (safe->param, (float) (r - 1));
        });
        return;
    }
    startNorm = rp->getValue();
    startY = e.position.y;
    startX = e.position.x;
    if (ctl.kind == art::knob || ctl.kind == art::sel || ctl.kind == art::slider) { dragging = true; gesture (true); card.showValue (this); }
}

void Part::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging || rp == nullptr) return;
    const float dy = startY - e.position.y;
    if (std::abs (dy) > 2.0f || std::abs (e.position.x - startX) > 2.0f) moved = true;
    if (ctl.kind == art::slider)
    {
        // the cap follows the hand along its track (Shift: finer)
        const float len2 = juce::jmax (1.0f, ctl.dx * ctl.dx + ctl.dy * ctl.dy);
        const float along = ((e.position.x - startX) * ctl.dx + (e.position.y - startY) * ctl.dy) / len2;
        rp->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, startNorm + along * (e.mods.isShiftDown() ? 0.25f : 1.0f)));
    }
    else if (ctl.kind == art::knob)
    {
        const float range = e.mods.isShiftDown() ? 800.0f : 200.0f;
        rp->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, startNorm + dy / range));
    }
    else
    {
        const auto& info = proc.info (param);
        const int start = juce::roundToInt (rp->convertFrom0to1 (startNorm));
        set ((float) juce::jlimit (0, info.numChoices - 1, start + juce::roundToInt (dy / 16.0f)));
    }
    refresh();
    card.showValue (this);
    card.repaint();
}

void Part::mouseUp (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    const auto& info = proc.info (param);
    if (dragging)
    {
        if (! moved && ctl.kind == art::sel) set ((float) ((juce::roundToInt (proc.getParam (param)) + 1) % juce::jmax (1, info.numChoices)));
        gesture (false);
        dragging = false;
    }
    else if (! e.mouseWasDraggedSinceMouseDown())
    {
        if (ctl.kind == art::eye) proc.setParamFromUi (param, (float) ((juce::roundToInt (proc.getParam (param)) + 1) % juce::jmax (1, info.numChoices)));
        else proc.setParamFromUi (param, proc.getParam (param) > 0.5f ? 0.0f : 1.0f);
    }
    refresh();
    card.repaint();
    if (! isMouseOver()) card.showValue (nullptr);
}

void Part::mouseDoubleClick (const juce::MouseEvent&)
{
    if (rp == nullptr || (ctl.kind != art::knob && ctl.kind != art::slider)) return;
    rp->beginChangeGesture();
    rp->setValueNotifyingHost (rp->getDefaultValue());
    rp->endChangeGesture();
    refresh();
}

void Part::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (rp == nullptr || (ctl.kind != art::knob && ctl.kind != art::sel && ctl.kind != art::slider)) return;
    const float d = (w.isReversed ? -1.0f : 1.0f) * w.deltaY;
    if (std::abs (d) < 1.0e-4f) return;
    if (ctl.kind == art::knob || ctl.kind == art::slider) proc.setParamFromUi (param, rp->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, rp->getValue() + (d > 0 ? 0.02f : -0.02f))));
    else
    {
        const auto& info = proc.info (param);
        proc.setParamFromUi (param, (float) juce::jlimit (0, info.numChoices - 1, juce::roundToInt (proc.getParam (param)) + (d > 0 ? 1 : -1)));
    }
    refresh();
    card.showValue (this);
}

//==============================================================================
Card::Card (SanctumProcessor& p, Window& w, int b) : bay (b), proc (p), win (w)
{
    setSize (kW, kH);
    setTooltip ("Click the card's name for any card, Empty, or a move; drag the plate onto another bay to swap the two");
    build (mEmpty);
}

void Card::build (int module)
{
    shown = nullptr;
    parts.clear();
    meter.clear();
    spin.clear();
    id = module;
    panel = art::panel (module);
    plate = asset (panel != nullptr ? panel->plate : "plate_empty_jpg");
    inParam = module != mEmpty ? paramIndex ((juce::String (kPrefix[module]) + "_in").toRawUTF8()) : -1;
    if (panel != nullptr)
    {
        for (auto& c : panel->ctls)
        {
            const int n = c.kind == art::grid ? c.n * c.rows : (c.kind == art::ladder && c.each ? c.n : 1);
            meter.emplace_back ((size_t) n, 0.0f);
            spin.push_back (0.0f);
            if (c.param == nullptr) continue;
            const int prm = paramIndex (c.param);
            if (prm < 0) { jassertfalse; continue; }
            auto part = std::make_unique<Part> (*this, proc, c, prm);
            addAndMakeVisible (*part);
            parts.push_back (std::move (part));
        }
    }
    lastIn = isIn();
    repaint();
}

bool Card::isIn() const { return inParam < 0 || proc.getParam (inParam) > 0.5f; }

float Card::reading (const art::Ctl& c, int i, const snc::Dsp::View& v) const
{
    float x = 0.0f;
    switch (c.src)
    {
        case art::mod:   x = v.mod[id][juce::jlimit (0, 3, c.k + (c.each ? i : 0))]; break;
        case art::lufs:  x = v.lufs; break;
        case art::level: x = 20.0f * std::log10 (juce::jmax (1.0e-6f, juce::jmax (v.peak[0], v.peak[1]))); break;
        case art::cut:   x = v.cut[juce::jlimit (0, an::Absolve::NB - 1, c.n > 1 ? i % c.n : c.k)]; break;
        default: return 0.0f;
    }
    if (c.each) return x < -1.5f ? 0.0f : 0.35f + 0.65f * (0.5f + 0.5f * juce::jlimit (-1.0f, 1.0f, x));   // Choir: a voice on, and where its sweep is
    if (c.curve == 1) return juce::jlimit (0.0f, 1.0f, std::log1p (juce::jmax (0.0f, x)) / std::log1p (juce::jmax (1.0e-3f, c.hi)));
    return juce::jlimit (0.0f, 1.0f, (x - c.lo) / juce::jmax (1.0e-6f, c.hi - c.lo));
}

juce::Rectangle<int> Card::meterArea (const art::Ctl& c) const
{
    switch (c.kind)
    {
        case art::needle:
        {
            const float r = (float) asset (withSuffix (c.img, "_glass").c_str()).getWidth() * 0.25f + 4.0f;
            return juce::Rectangle<float> (c.x - r, c.y - r, 2.0f * r, 2.0f * r).getSmallestIntegerContainer();
        }
        case art::ladder: case art::grid:
        {
            const float pad = c.r * 3.2f + 2.0f;
            const float x1 = c.x + c.dx * (float) (c.n - 1), y1 = c.y + c.dy * (float) ((c.kind == art::grid ? c.rows : c.n) - 1);
            return juce::Rectangle<float> (juce::Point<float> (c.x, c.y), juce::Point<float> (x1, y1)).expanded (pad).getSmallestIntegerContainer();
        }
        case art::flame:   return juce::Rectangle<float> (c.x - 22.0f, c.y - 40.0f, 44.0f, 52.0f).getSmallestIntegerContainer();
        case art::dial:
            if (c.n <= 1) { const float r = (float) c.frame * 0.25f + 1.0f; return juce::Rectangle<float> (c.x - r, c.y - r, 2.0f * r, 2.0f * r).getSmallestIntegerContainer(); }
            [[fallthrough]];
        case art::spin:
        {
            const auto& im = asset (c.img);
            const float w = (float) im.getWidth() * 0.5f, h = (float) im.getHeight() / (float) juce::jmax (1, c.n) * 0.5f;
            return juce::Rectangle<float> (c.x - w * 0.5f, c.y - h * 0.5f, w, h).expanded (1.0f).getSmallestIntegerContainer();
        }
        case art::glow:
        {
            const auto& im = asset (c.img);
            const float w = (float) im.getWidth() * 0.5f, h = (float) im.getHeight() * 0.5f;
            return juce::Rectangle<float> (c.x - w * 0.5f, c.y - h * 0.5f, w, h).expanded (1.0f).getSmallestIntegerContainer();
        }
        case art::overlay: case art::eye: return getLocalBounds();
        default:
        {
            const float pad = juce::jmax (c.r, 2.75f) * 3.2f + 2.0f;
            return juce::Rectangle<float> (c.x - pad, c.y - pad, 2.0f * pad, 2.0f * pad).getSmallestIntegerContainer();
        }
    }
}

void Card::tick (const snc::Dsp::View& v, int module)
{
    if (module != id) build (module);
    t += 1.0f / 30.0f;
    const bool in = isIn();
    if (in != lastIn) { lastIn = in; repaint(); }
    for (auto& p : parts) p->refresh();
    if (panel == nullptr) return;
    const bool flag = id == mFlagellant;
    for (size_t i = 0; i < panel->ctls.size(); ++i)
    {
        const auto& c = panel->ctls[i];
        if (c.src == art::none && c.kind != art::eye) continue;
        bool changed = false;
        auto& m = meter[i];
        for (size_t j = 0; j < m.size(); ++j)
        {
            const float target = in ? reading (c, (int) j, v) : 0.0f;
            const float k = (c.kind == art::needle || c.kind == art::dial) ? (target > m[j] ? 0.45f : 0.15f) : (target > m[j] ? 0.6f : 0.25f);   // a needle's weight; a lamp's filament
            const float nv = m[j] + k * (target - m[j]);
            if (std::abs (nv - m[j]) > 0.002f) changed = true;
            m[j] = nv;
        }
        if (c.kind == art::eye) changed = proc.getParam (paramIndex (c.param)) > 0.5f;   // the eye's glow breathes
        if (c.kind == art::flame || (flag && c.kind == art::needle)) changed = true;     // the candle flickers, the needle trembles
        if (c.flicker && m[0] > 0.01f) changed = true;
        if (c.kind == art::spin && in)                                                  // the reels turn, faster when it's loud
        {
            const int n = juce::jmax (1, c.n);
            spin[i] = std::fmod (spin[i] + 0.35f + 0.9f * m[0], (float) n);
            changed = true;
        }
        if (changed) repaint (meterArea (c));
    }
}

void Card::drawMeter (juce::Graphics& g, const art::Ctl& c, size_t i)
{
    const auto& m = meter[i];
    switch (c.kind)
    {
        case art::needle:
        {
            float deg = c.a0 + (c.a1 - c.a0) * m[0];
            if (id == mFlagellant) deg += (0.35f + 2.0f * meter[i][0]) * (std::sin (t * 41.0f) * 0.6f + std::sin (t * 23.0f) * 0.4f);   // a nervous needle
            const float ang = juce::degreesToRadians (deg);
            const auto& nd = asset (c.img);
            const auto& sh = asset (withSuffix (c.img, "_shadow").c_str());
            const auto& cap = asset (withSuffix (c.img, "_cap").c_str());
            const auto& gl = asset (withSuffix (c.img, "_glass").c_str());
            auto tf = [&] (const juce::Image& im, float dx, float dy)
            {
                return juce::AffineTransform::translation (-(float) im.getWidth() * 0.5f, -c.pivot).scaled (0.5f).rotated (ang).translated (c.x + dx, c.y + dy);
            };
            g.drawImageTransformed (sh, tf (sh, 1.6f, 2.0f));
            g.drawImageTransformed (nd, tf (nd, 0.0f, 0.0f));
            const float cw = (float) cap.getWidth() * 0.5f, gw = (float) gl.getWidth() * 0.5f;
            g.drawImage (cap, { c.x - cw * 0.5f, c.y - cw * 0.5f, cw, cw });
            g.drawImage (gl, { c.x - gw * 0.5f, c.y - gw * 0.5f, gw, gw });
            break;
        }
        case art::lamp:
        {
            const auto lit = split (c.lit);
            if (! lit.empty()) drawLamp (g, asset (lit[0].c_str()), c.x, c.y, c.r, m[0]);
            break;
        }
        case art::ladder:
        {
            const auto lit = split (c.lit);
            for (int j = 0; j < c.n; ++j)
            {
                const int pos = c.invert ? c.n - 1 - j : j;
                const float b = c.each ? m[(size_t) j] : juce::jlimit (0.0f, 1.0f, m[0] * (float) c.n - (float) pos);
                drawLamp (g, asset (lit[(size_t) juce::jmin (j, (int) lit.size() - 1)].c_str()), c.x + c.dx * (float) j, c.y + c.dy * (float) j, c.r, b);
            }
            break;
        }
        case art::grid:
        {
            const auto lit = split (c.lit);
            for (int col = 0; col < c.n; ++col)
                for (int row = 0; row < c.rows; ++row)
                {
                    const float b = juce::jlimit (0.0f, 1.0f, m[(size_t) col] * (float) c.rows - (float) (c.rows - 1 - row));
                    drawLamp (g, asset (lit[(size_t) juce::jmin (row, (int) lit.size() - 1)].c_str()), c.x + c.dx * (float) col, c.y + c.dy * (float) row, c.r, b);
                }
            break;
        }
        case art::flame:
        {
            const float lv = 0.55f + 0.45f * m[0];
            const float fl = 1.0f + 0.07f * std::sin (t * 13.1f) + 0.05f * std::sin (t * 7.3f + 1.0f) + 0.03f * std::sin (t * 29.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffff8a2e).withAlpha (0.22f * lv * fl), c.x, c.y - 8.0f,
                                                     juce::Colour (0x00ff8a2e), c.x + 22.0f, c.y - 8.0f, true));
            g.fillEllipse (c.x - 22.0f, c.y - 30.0f, 44.0f, 44.0f);
            const auto& im = asset (c.img);
            const float w = (float) im.getWidth() * 0.5f, h = (float) im.getHeight() * 0.5f * fl;
            const float sway = 0.05f * std::sin (t * 3.7f) + 0.03f * std::sin (t * 9.1f);
            g.setOpacity (juce::jlimit (0.0f, 1.0f, lv));
            g.drawImageTransformed (im, juce::AffineTransform::translation (-(float) im.getWidth() * 0.5f, -(float) im.getHeight())
                                            .scaled (0.5f, 0.5f * fl).rotated (sway).translated (c.x, c.y + 6.0f));
            g.setOpacity (1.0f);
            juce::ignoreUnused (w, h);
            break;
        }
        case art::dial:
        {
            // a rendered needle behind its glass: one frame per position, the light fixed
            const auto& im = asset (c.img);
            const int fw = c.n > 1 ? im.getWidth() : juce::jmax (1, c.frame), n = c.n > 1 ? c.n : juce::jmax (1, im.getHeight() / fw);
            const int fh = c.n > 1 ? im.getHeight() / n : fw;
            float pos = m[0] * (float) (n - 1);
            if (c.flicker) pos += (0.25f + 1.2f * m[0]) * (std::sin (t * 41.0f) * 0.6f + std::sin (t * 23.0f) * 0.4f);   // it trembles under load
            const int f = juce::jlimit (0, n - 1, juce::roundToInt (pos));
            const float sw = (float) fw * 0.5f, sh = (float) fh * 0.5f;     // any moving hero: one rendered frame per position
            g.drawImage (im, juce::roundToInt (c.x - sw * 0.5f), juce::roundToInt (c.y - sh * 0.5f), juce::roundToInt (sw), juce::roundToInt (sh), 0, f * fh, fw, fh);
            break;
        }
        case art::spin:
        {
            const auto& im = asset (c.img);
            const int n = juce::jmax (1, c.n), fh = im.getHeight() / n, fw = im.getWidth();
            const int f = juce::jlimit (0, n - 1, (int) spin[i]);
            const float w = (float) fw * 0.5f, h = (float) fh * 0.5f;
            g.drawImage (im, juce::roundToInt (c.x - w * 0.5f), juce::roundToInt (c.y - h * 0.5f), juce::roundToInt (w), juce::roundToInt (h), 0, f * fh, fw, fh);
            break;
        }
        case art::glow:
        {
            // the plate as rendered with this lamp or flame lit, faded in by the reading
            float b = m[0];
            if (c.flicker) b *= 0.86f + 0.08f * std::sin (t * 13.1f + c.x) + 0.04f * std::sin (t * 7.3f + c.y) + 0.02f * std::sin (t * 29.0f);
            if (b <= 0.01f) break;
            const auto& im = asset (c.img);
            const float w = (float) im.getWidth() * 0.5f, h = (float) im.getHeight() * 0.5f;
            g.setOpacity (juce::jlimit (0.0f, 1.0f, b));
            g.drawImage (im, { c.x - w * 0.5f, c.y - h * 0.5f, w, h });
            g.setOpacity (1.0f);
            break;
        }
        case art::overlay:
            g.setOpacity (juce::jlimit (0.0f, 1.0f, 0.2f + 0.8f * m[0]));   // Flagellant's soot: Guilt blackens the plate
            g.drawImage (asset (c.img), getLocalBounds().toFloat());
            g.setOpacity (1.0f);
            break;
        case art::eye:
            if (proc.getParam (paramIndex (c.param)) > 0.5f)
            {
                g.setOpacity (0.65f + 0.35f * std::sin (t * 2.2f));   // Heresy on: the eye wakes
                g.drawImage (asset (c.img), getLocalBounds().toFloat());
                g.setOpacity (1.0f);
            }
            break;
        default: break;
    }
}

void Card::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (plate, r);
    if (panel != nullptr)
        for (size_t i = 0; i < panel->ctls.size(); ++i) drawMeter (g, panel->ctls[i], i);
    if (bay == snc::Dsp::kChapel)
    {
        // a brass tag along the top edge: this bay is the Side Chapel
        const juce::Rectangle<float> tag (r.getCentreX() - 36.0f, 2.0f, 72.0f, 12.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8a6a34), 0.0f, tag.getY(), juce::Colour (0xff3e2c14), 0.0f, tag.getBottom(), false));
        g.fillRoundedRectangle (tag, 1.5f);
        g.setColour (juce::Colours::black.withAlpha (0.7f)); g.drawRoundedRectangle (tag, 1.5f, 0.6f);
        g.setFont (sc (9.5f));
        g.setColour (juce::Colour (0xff1a1008));
        g.drawText ("CHAPEL", tag.translated (0.0f, 0.4f), juce::Justification::centred, false);
    }
}

void Card::paintOverChildren (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    if (! isIn()) { g.setColour (juce::Colours::black.withAlpha (0.38f)); g.fillRect (r); }   // a card switched out dims
    if (hover)
    {
        g.setColour (c::gold.withAlpha (0.8f));
        g.drawRoundedRectangle (r.reduced (1.5f), 3.0f, 2.0f);
        g.setColour (c::gold.withAlpha (0.12f));
        g.fillRoundedRectangle (r.reduced (1.5f), 3.0f);
    }
    if (shown != nullptr)
    {
        // the value, on a small dark plaque above the control
        const auto b = shown->getBounds().toFloat();
        g.setFont (serif (14.0f));
        const juce::String txt = shown->valueText();
        const float w = juce::jmax (48.0f, juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), txt) + 16.0f);
        auto pl = juce::Rectangle<float> (b.getCentreX() - w * 0.5f, b.getY() - 23.0f, w, 20.0f);
        pl = pl.withX (juce::jlimit (3.0f, r.getRight() - w - 3.0f, pl.getX())).withY (juce::jmax (3.0f, pl.getY()));
        g.setColour (juce::Colours::black.withAlpha (0.82f));
        g.fillRoundedRectangle (pl, 3.0f);
        g.setColour (c::gold.withAlpha (0.55f));
        g.drawRoundedRectangle (pl, 3.0f, 0.7f);
        g.setColour (juce::Colour (0xfff7d2aa));
        g.drawText (txt, pl, juce::Justification::centred, false);
    }
}

void Card::mouseDown (const juce::MouseEvent& e)
{
    dragStarted = false;
    if (e.mods.isPopupMenu() || id == mEmpty || nameArea.contains (e.getPosition())) menu();
}

void Card::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStarted || id == mEmpty || e.getDistanceFromDragStart() < 6 || e.mods.isPopupMenu()) return;
    dragStarted = true;
    auto snap = createComponentSnapshot (getLocalBounds(), true, 1.0f);
    snap.multiplyAllAlphas (0.75f);
    win.startDragging ("bay:" + juce::String (bay), this, juce::ScaledImage (snap, 1.0), false);
}

void Card::mouseUp (const juce::MouseEvent&) { dragStarted = false; }

bool Card::isInterestedInDragSource (const SourceDetails& d)
{
    return d.description.toString().startsWith ("bay:") && d.description.toString().fromFirstOccurrenceOf ("bay:", false, false).getIntValue() != bay;
}

void Card::itemDropped (const SourceDetails& d)
{
    hover = false;
    repaint();
    const int from = d.description.toString().fromFirstOccurrenceOf ("bay:", false, false).getIntValue();
    if (from != bay) win.swapBays (from, bay);
}

void Card::menu()
{
    juce::PopupMenu m, cards;
    m.addSectionHeader ("Bay " + juce::String (roman (bay + 1)) + (bay == snc::Dsp::kChapel ? "  .  the side chapel" : ""));
    int where[kNumModules];
    std::fill (std::begin (where), std::end (where), -1);
    for (int b = 0; b < 8; ++b) where[win.lastSlots[b]] = b;
    for (int k = 1; k < kNumModules; ++k)
    {
        juce::String name (kModule[k]);
        if (where[k] >= 0 && where[k] != bay) name << "   (bay " << roman (where[k] + 1) << ", trades places)";
        cards.addItem (100 + k, name, true, k == id);
    }
    m.addSubMenu ("Card", cards);
    m.addItem (100, "Empty", id != mEmpty, id == mEmpty);
    m.addSeparator();
    m.addItem (200, "Move left", bay > 0);
    m.addItem (201, "Move right", bay < 7);
    if (inParam >= 0) m.addItem (202, "In", true, isIn());
    m.setLookAndFeel (&getLookAndFeel());
    juce::Component::SafePointer<Card> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (nameArea)), [safe] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        auto& self = *safe;
        if (r >= 100 && r < 100 + kNumModules) self.win.putCard (self.bay, r - 100);
        else if (r == 200) self.win.swapBays (self.bay, self.bay - 1);
        else if (r == 201) self.win.swapBays (self.bay, self.bay + 1);
        else if (r == 202) self.proc.setParamFromUi (self.inParam, self.isIn() ? 0.0f : 1.0f);
    });
}

//==============================================================================
// A card's own presets
ModBar::ModBar (SanctumProcessor& p, Window& w, int b) : bay (b), proc (p), win (w)
{
    setTooltip ("This card's own presets. Click for the list and to save your own; the arrows step through them");
    setVisible (false);
}

int ModBar::count() const { return (int) modulePresets (id).size() + (int) user.size(); }

void ModBar::refreshUser()
{
    user.clear();
    if (id <= 0) return;
    auto files = win.moduleDir (id).findChildFiles (juce::File::findFiles, false, "*.txt");
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b) { return a.getFileName() < b.getFileName(); });
    for (auto& f : files)
    {
        User u;
        u.name = f.getFileNameWithoutExtension();
        for (auto& line : juce::StringArray::fromLines (f.loadFileAsString()))
        {
            const int eq = line.indexOfChar ('=');
            if (eq <= 0) continue;
            const int prm = paramIndex (line.substring (0, eq).trim().toRawUTF8());
            if (prm >= 0) u.values.emplace_back (prm, line.substring (eq + 1).getFloatValue());
        }
        user.push_back (std::move (u));
    }
}

int ModBar::current() const
{
    if (id <= 0) return -1;
    const auto ids = moduleParams (id);
    auto matches = [&] (const std::vector<std::pair<int, float>>& vals)
    {
        for (int prm : ids)
        {
            float want = kParams[prm].def;
            for (auto& kv : vals) if (kv.first == prm) want = kv.second;
            if (std::abs (proc.getParam (prm) - want) > (kParams[prm].hi - kParams[prm].lo) * 0.004f) return false;
        }
        return true;
    };
    if (matches ({})) return -2;
    const auto& f = modulePresets (id);
    for (size_t i = 0; i < f.size(); ++i) if (matches (f[i].values)) return (int) i;
    for (size_t i = 0; i < user.size(); ++i) if (matches (user[i].values)) return (int) (f.size() + i);
    return -1;
}

void ModBar::tick (int module)
{
    const bool vis = module > 0 && win.isParentOf (this) && win.visibleBays() > 0;
    if (module != id) { id = module; refreshUser(); shown = -3; }
    const int cur = id > 0 ? current() : -3;
    if (cur != shown) { shown = cur; repaint(); }
    juce::ignoreUnused (vis);
}

void ModBar::paint (juce::Graphics& g)
{
    if (id <= 0) return;
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    softShadow (g, b, 3.0f, 3.0f, { 0.0f, 2.0f }, 0.6f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2d2224), 0.0f, b.getY(), juce::Colour (0xff161011), 0.0f, b.getBottom(), false));
    g.fillRoundedRectangle (b, 3.0f);
    g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawLine (b.getX() + 3.0f, b.getY() + 0.8f, b.getRight() - 3.0f, b.getY() + 0.8f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.8f)); g.drawRoundedRectangle (b, 3.0f, 0.9f);
    g.setColour (c::gold);
    for (int side = 0; side < 2; ++side)
    {
        const float x = side == 0 ? b.getX() + 11.0f : b.getRight() - 11.0f, d = side == 0 ? 1.0f : -1.0f;
        juce::Path a;
        a.startNewSubPath (x + 3.5f * d, b.getCentreY() - 5.0f);
        a.lineTo (x - 2.0f * d, b.getCentreY());
        a.lineTo (x + 3.5f * d, b.getCentreY() + 5.0f);
        g.strokePath (a, juce::PathStrokeType (1.6f));
    }
    juce::String name = shown == -2 ? "Default" : (shown == -1 ? "Custom" : "");
    if (shown >= 0)
    {
        const auto& f = modulePresets (id);
        name = shown < (int) f.size() ? juce::String (f[(size_t) shown].name) : (shown - (int) f.size() < (int) user.size() ? user[(size_t) (shown - (int) f.size())].name : juce::String());
    }
    g.setColour (shown >= 0 ? juce::Colour (0xfff7d2aa) : c::muted);
    g.setFont (sc (14.0f));
    g.drawFittedText (name, getLocalBounds().reduced (22, 0), juce::Justification::centred, 1, 0.65f);
}

void ModBar::step (int d)
{
    const int n = count();
    if (n <= 0) return;
    const int cur = current();
    const int from = cur >= 0 ? cur : (d > 0 ? -1 : 0);
    const int to = (from + d + n) % n;
    const auto& f = modulePresets (id);
    win.applyModule (id, to < (int) f.size() ? f[(size_t) to].values : user[(size_t) (to - (int) f.size())].values);
}

void ModBar::mouseDown (const juce::MouseEvent& e)
{
    if (id <= 0) return;
    if (e.x < 22) step (-1);
    else if (e.x > getWidth() - 22) step (1);
    else menu();
}

void ModBar::menu()
{
    refreshUser();
    const int cur = current();
    const auto& f = modulePresets (id);
    juce::PopupMenu m;
    m.addSectionHeader (juce::String (kModule[id]) + " presets");
    m.addItem (1, "Default (every control reset)", true, cur == -2);
    for (size_t i = 0; i < f.size(); ++i) m.addItem (100 + (int) i, f[i].name, true, cur == (int) i);
    if (! user.empty())
    {
        m.addSectionHeader ("Your presets");
        for (size_t i = 0; i < user.size(); ++i) m.addItem (1000 + (int) i, user[i].name, true, cur == (int) (f.size() + i));
    }
    m.addSeparator();
    m.addItem (2, "Save this card as a preset...");
    const bool onUser = cur >= (int) f.size();
    if (onUser) m.addItem (3, "Delete \"" + user[(size_t) (cur - (int) f.size())].name + "\"");
    m.addItem (4, "Show the folder of your presets");
    m.setLookAndFeel (&getLookAndFeel());
    juce::Component::SafePointer<ModBar> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (juce::jmax (180, getWidth())), [safe, cur] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        auto& self = *safe;
        const auto& fp = modulePresets (self.id);
        if (r == 1) self.win.applyModule (self.id, {});
        else if (r >= 1000 && r - 1000 < (int) self.user.size()) self.win.applyModule (self.id, self.user[(size_t) (r - 1000)].values);
        else if (r >= 100 && r - 100 < (int) fp.size()) self.win.applyModule (self.id, fp[(size_t) (r - 100)].values);
        else if (r == 2) self.saveDialog();
        else if (r == 3 && cur >= (int) fp.size())
        {
            self.win.moduleDir (self.id).getChildFile (self.user[(size_t) (cur - (int) fp.size())].name + ".txt").deleteFile();
            self.refreshUser(); self.shown = -3;
        }
        else if (r == 4) { auto d = self.win.moduleDir (self.id); d.createDirectory(); d.startAsProcess(); }
    });
}

void ModBar::saveDialog()
{
    auto* w = new juce::AlertWindow ("Save " + juce::String (kModule[id]) + " preset", "Name this card's settings. They are kept in your presets folder and appear in this card's list, in any rack.", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&getLookAndFeel());
    w->addTextEditor ("name", "My " + juce::String (kModule[id]));
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<ModBar> (this), w] (int r)
    {
        if (safe == nullptr || r != 1) return;
        auto name = juce::File::createLegalFileName (w->getTextEditorContents ("name").trim());
        if (name.isEmpty()) return;
        auto dir = safe->win.moduleDir (safe->id);
        dir.createDirectory();
        juce::String txt;
        for (auto& kv : safe->win.readModule (safe->id)) txt << kParams[kv.first].id << "=" << juce::String (kv.second, 4) << "\n";
        dir.getChildFile (name + ".txt").replaceWithText (txt);
        safe->refreshUser(); safe->shown = -3;
    }), true);
}

//==============================================================================
Window::Window (SanctumProcessor& p) : proc (p)
{
    setLookAndFeel (&look);
    setSize (kW, kH);
    for (int b = 0; b < 8; ++b)
    {
        bays.push_back (std::make_unique<Card> (proc, *this, b));
        addAndMakeVisible (*bays.back());
        bars.push_back (std::make_unique<ModBar> (proc, *this, b));
        addAndMakeVisible (*bars.back());
        lastSlots[b] = -1;
    }
    blend = std::make_unique<Bar> (proc, pBlend, "blend");
    addChildComponent (*blend);   // on bay VII's bar, placed by layout()
    layout();
    startTimerHz (30);
}

Window::~Window()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void Window::scrollBays (int d)
{
    const int f = juce::jlimit (0, 8 - visibleBays(), first + d);
    if (f == first) return;
    first = f;
    layout();
    repaint();
}

void Window::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (std::abs (w.deltaY) > 0.0f) scrollBays (w.deltaY > 0.0f ? -1 : 1);
}

// every bay in its place: the six that show, side by side
void Window::layout()
{
    if (bays.size() < 8 || bars.size() < 8) return;   // (setSize in the constructor)
    first = juce::jlimit (0, 8 - visibleBays(), first);
    for (int b = 0; b < 8; ++b)
    {
        const bool vis = b >= first && b < first + visibleBays();
        bays[(size_t) b]->setVisible (vis);
        bars[(size_t) b]->setVisible (vis);
        if (! vis) continue;
        const float x = bayLeft() + (float) (b - first) * kPitch, y = kTop;
        bays[(size_t) b]->setTopLeftPosition (juce::roundToInt (x), juce::roundToInt (y));
        // bay VII, the Side Chapel: its bar shares the row with Blend, how much of the chapel comes back
        const int bw = b == snc::Dsp::kChapel ? Card::kW - kBlendW - 4 : Card::kW;
        bars[(size_t) b]->setBounds (juce::roundToInt (x), juce::roundToInt (y - 34.0f), bw, 28);
        if (b == snc::Dsp::kChapel && blend != nullptr) blend->setBounds (juce::roundToInt (x) + Card::kW - kBlendW, juce::roundToInt (y - 34.0f), kBlendW, 28);
    }
    if (blend != nullptr) blend->setVisible (first + visibleBays() > snc::Dsp::kChapel && first <= snc::Dsp::kChapel);
    texScale = 0.0f;
}

juce::File Window::moduleDir (int module) const
{
    return proc.userPresetFolder().getChildFile ("Modules").getChildFile (juce::String (kModule[juce::jlimit (0, kNumModules - 1, module)]));
}

std::vector<std::pair<int, float>> Window::readModule (int module) const
{
    std::vector<std::pair<int, float>> v;
    for (int prm : moduleParams (module)) v.emplace_back (prm, proc.getParam (prm));
    return v;
}

void Window::applyModule (int module, const std::vector<std::pair<int, float>>& values)
{
    for (int prm : moduleParams (module))
    {
        float want = kParams[prm].def;
        for (auto& kv : values) if (kv.first == prm) want = kv.second;
        if (std::abs (proc.getParam (prm) - want) > 1.0e-5f) proc.setParamFromUi (prm, want);
    }
}

void Window::timerCallback()
{
    proc.copyView (view);
    // what each bay holds: its slot, with a card in one bay only (the lowest wins, as the chain plays it)
    int want[8];
    bool used[kNumModules] {};
    bool chain = false;
    for (int b = 0; b < 8; ++b)
    {
        int id = juce::jlimit (0, kNumModules - 1, juce::roundToInt (proc.getParam (slot1 + b)));
        if (id != mEmpty && used[id]) id = mEmpty;
        used[id] = true;
        want[b] = id;
        if (want[b] != lastSlots[b]) { lastSlots[b] = want[b]; chain = true; }
    }
    for (int b = 0; b < 8; ++b) { bays[(size_t) b]->tick (view, want[b]); bars[(size_t) b]->tick (want[b]); }
    if (chain) repaint (0, 0, kW, 22);
    repaint (0, juce::roundToInt (kFoot), kW, kH - juce::roundToInt (kFoot));
}

void Window::swapBays (int a, int b)
{
    if (a == b || ! juce::isPositiveAndBelow (a, 8) || ! juce::isPositiveAndBelow (b, 8)) return;
    const int va = lastSlots[a], vb = lastSlots[b];
    proc.setParamFromUi (slot1 + a, (float) vb);
    proc.setParamFromUi (slot1 + b, (float) va);
}

void Window::putCard (int bay, int module)
{
    if (! juce::isPositiveAndBelow (bay, 8)) return;
    if (module != mEmpty)
        for (int b = 0; b < 8; ++b)
            if (b != bay && lastSlots[b] == module) { swapBays (b, bay); return; }   // it was in another bay: the two trade places
    proc.setParamFromUi (slot1 + bay, (float) module);
}

juce::String Window::chainLine() const
{
    juce::StringArray names;
    for (int b = 0; b < 8; ++b) names.add (juce::String (roman (b + 1)) + " " + juce::String (kModule[juce::jlimit (0, kNumModules - 1, lastSlots[b])]));
    return names.joinIntoString ("  .  ");
}

void Window::makeTextures (float scale)
{
    texScale = scale;
    cheekTex = makeWood (26, juce::roundToInt (kFoot) - 20, scale, 41);
    railTex  = makeMaterial (kW - 52, 20, scale, Mat::brushedH, juce::Colour (0xff6a625a), juce::Colour (0xff2c2723), 43);
}

void Window::paint (juce::Graphics& g)
{
    const float scale = physScale (g);
    // 0.11: the case is a Blender render (Kristoff: a 3D rack, not the flat look): walnut cheeks with brass screws, a brass top rail
    // with the tapped holes over each bay and a dark slot for the engraving, leather behind the bays, an iron footer plate.
    // art: art/blender/rack_frame.py, 2804 x 1216 for the 1402 x 608 window. The drawn case stays as the fallback.
    const juce::Image& frame = asset ("rack_frame_jpg");
    if (! frame.isValid() && std::abs (scale - texScale) > 0.01f) makeTextures (scale);
    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
    if (frame.isValid())
    {
        softShadow (g, { 0.0f, 20.0f, (float) kW, kFoot - 20.0f }, 3.0f, 8.0f, { 0.0f, 6.0f }, 0.9f);
        g.drawImage (frame, { 0.0f, 0.0f, (float) kW, (float) frame.getHeight() * (float) kW / (float) frame.getWidth() });
    }
    else
    {
        // the case: walnut cheeks, a brushed rail, the deep well behind the bays
        softShadow (g, { 0.0f, 20.0f, (float) kW, kFoot - 20.0f }, 3.0f, 8.0f, { 0.0f, 6.0f }, 0.9f);
        auto cheek = [&] (float x)
        {
            const juce::Rectangle<float> r (x, 20.0f, 26.0f, kFoot - 20.0f);
            juce::Graphics::ScopedSaveState s (g);
            juce::Path p; p.addRoundedRectangle (r, 4.0f);
            g.reduceClipRegion (p);
            g.drawImage (cheekTex, r);
            juce::ColourGradient cyl (juce::Colours::white.withAlpha (0.10f), r.getX(), 0.0f, juce::Colours::black.withAlpha (0.55f), r.getRight(), 0.0f, false);
            cyl.addColour (0.35, juce::Colours::white.withAlpha (0.16f));
            cyl.addColour (0.7, juce::Colours::black.withAlpha (0.15f));
            g.setGradientFill (cyl);
            g.fillRect (r);
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.08f), 0.0f, r.getY(), juce::Colours::black.withAlpha (0.25f), 0.0f, r.getBottom(), false));
            g.fillRect (r);
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.drawRoundedRectangle (r.reduced (0.4f), 4.0f, 0.8f);
        };
        cheek (0.0f);
        cheek ((float) kW - 26.0f);
        const juce::Rectangle<float> well (26.0f, 20.0f, (float) kW - 52.0f, kFoot - 20.0f);
        g.setColour (juce::Colour (0xff050404));
        g.fillRect (well);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.9f), 0.0f, well.getY(), juce::Colours::transparentBlack, 0.0f, well.getY() + 14.0f, false));
        g.fillRect (well.withHeight (14.0f));
    }
    // the bays stand off the back: a shadow down and to the right of each
    for (int b = first; b < first + visibleBays(); ++b)
        softShadow (g, { bayLeft() + (float) (b - first) * kPitch, kTop, (float) Card::kW, (float) Card::kH }, 2.5f, 3.0f, { 2.0f, 3.0f }, 0.9f);

    // the top rail's engraving (the rail and its holes are in the render; drawn only when the render is missing)
    {
        const juce::Rectangle<float> r (26.0f, 0.0f, (float) kW - 52.0f, 20.0f);
        if (! frame.isValid())
        {
            g.drawImage (railTex, r);
            g.setColour (juce::Colours::white.withAlpha (0.25f));
            g.drawLine (r.getX(), r.getY() + 0.6f, r.getRight(), r.getY() + 0.6f, 1.0f);
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.drawLine (r.getX(), r.getBottom() - 0.6f, r.getRight(), r.getBottom() - 0.6f, 1.2f);
            for (int b = first; b < first + visibleBays(); ++b)
                for (float hx : { 14.0f, (float) Card::kW - 14.0f })
                {
                    const float cx = bayLeft() + (float) (b - first) * kPitch + hx, cy = r.getCentreY();
                    if (std::abs (cx - r.getCentreX()) < 330.0f) continue;   // the engraving runs there
                    g.setColour (juce::Colours::black.withAlpha (0.75f));
                    g.fillEllipse (cx - 2.6f, cy - 2.6f, 5.2f, 5.2f);
                    g.setColour (juce::Colours::white.withAlpha (0.25f));
                    g.drawEllipse (cx - 2.6f, cy - 2.0f, 5.2f, 5.2f, 0.5f);
                }
        }
        const juce::String text = "bays " + roman (first + 1) + " to " + roman (first + visibleBays()) + " of viii   .   wheel or bays < > to scroll   .   drag a card to swap";
        g.setFont (sc (12.0f));
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.drawText (text, r.translated (0.0f, 1.0f), juce::Justification::centred, false);
        g.setColour (c::gold);
        g.drawText (text, r, juce::Justification::centred, false);
    }

    // footer: the Side Chapel, MATCH, the latency, the 7.1 out meter, on panels standing off the wall
    juce::Graphics::ScopedSaveState fs (g);
    g.addTransform (juce::AffineTransform::translation (28.0f + ((float) kW - 1320.0f) * 0.5f, kFoot - 622.0f));
    const juce::Rectangle<float> ft (16.0f, 626.0f, 880.0f, 32.0f);
    softShadow (g, ft, 3.0f, 3.0f, { 0.0f, 2.0f }, 0.6f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff261d1f), 0.0f, ft.getY(), juce::Colour (0xff140f10), 0.0f, ft.getBottom(), false));
    g.fillRoundedRectangle (ft, 3.0f);
    g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawLine (ft.getX() + 3.0f, ft.getY() + 0.6f, ft.getRight() - 3.0f, ft.getY() + 0.6f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.7f)); g.drawRoundedRectangle (ft, 3.0f, 0.8f);
    g.setFont (sc (13.0f));
    inlaid (g, "The Side Chapel", { 28.0f, 626.0f, 130.0f, 32.0f }, juce::Justification::centredLeft, c::gold, false);
    // 0.13: the footer reads at the cards' size (it was 10 px), and an empty chapel says so
    g.setFont (serif (12.5f));
    {
        auto nm = [this] (int b) { return juce::String (kModule[juce::jlimit (0, kNumModules - 1, lastSlots[b])]).toUpperCase(); };
        const juce::String line = lastSlots[snc::Dsp::kChapel] == mEmpty
            ? juce::String ("empty: a card in bay VII plays beside the chain, after III, back before VIII")
            : "after III " + nm (2) + ", through VII " + nm (6) + ", back before VIII " + nm (7) + ", " + formatValue (proc.info (pBlend), proc.getParam (pBlend)) + " of it";
        inlaid (g, line, { 164.0f, 626.0f, 618.0f, 32.0f }, juce::Justification::centredLeft, c::muted, false);
    }
    g.setFont (serif (11.5f));
    const juce::String matchTxt = proc.getParam (pMatch) > 0.5f ? "match " + juce::String (view.matchDb, 1) + " dB" : juce::String ("match off");
    inlaid (g, matchTxt, { 786.0f, 627.0f, 104.0f, 15.0f }, juce::Justification::centredRight, c::muted, false);
    inlaid (g, "latency " + juce::String (view.latencyMs, 1) + " ms", { 786.0f, 642.0f, 104.0f, 15.0f }, juce::Justification::centredRight, c::muted, false);

    const juce::Rectangle<float> mt (904.0f, 626.0f, 360.0f, 32.0f);
    softShadow (g, mt, 3.0f, 3.0f, { 0.0f, 2.0f }, 0.6f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff261d1f), 0.0f, mt.getY(), juce::Colour (0xff140f10), 0.0f, mt.getBottom(), false));
    g.fillRoundedRectangle (mt, 3.0f);
    g.setColour (juce::Colours::black.withAlpha (0.7f)); g.drawRoundedRectangle (mt, 3.0f, 0.8f);
    g.setFont (sc (11.0f));
    const int ch = view.channels;
    inlaid (g, ch >= 8 ? "out 7.1" : (ch >= 6 ? "out 5.1" : (ch == 1 ? "out mono" : "out stereo")), { 914.0f, 626.0f, 64.0f, 32.0f }, juce::Justification::centredLeft, c::muted, false);
    recess (g, { 980.0f, 631.0f, 180.0f, 22.0f }, 2.5f, juce::Colour (0xff080606), false);
    for (int i = 0; i < 8; ++i)
    {
        const juce::Rectangle<float> cell (984.0f + (float) i * 22.0f, 634.0f, 18.0f, 16.0f);
        g.setColour (c::ember.withAlpha (0.08f));
        g.fillRect (cell);
        const float v = i < ch ? dbToBar (20.0f * std::log10 (juce::jmax (1.0e-6f, view.peak[i]))) : 0.0f;
        const auto lit = cell.withTrimmedTop (cell.getHeight() * (1.0f - v));
        g.setColour (c::ember.withAlpha (0.3f)); g.fillRect (lit.expanded (1.0f, 0.5f));
        g.setGradientFill (juce::ColourGradient (c::emberHi.brighter (0.2f), 0.0f, cell.getY(), c::ember, 0.0f, cell.getBottom(), false));
        g.fillRect (lit);
    }
    glass (g, { 980.0f, 631.0f, 180.0f, 22.0f }, 2.5f);
    g.setFont (serif (12.0f));
    inlaid (g, view.peakDb > -70.0f ? juce::String (view.peakDb, 1) + " dBTP" : juce::String ("-inf dBTP"), { 1166.0f, 626.0f, 90.0f, 32.0f }, juce::Justification::centredRight, c::fg, false);
}

//==============================================================================
// The Rite frame around the rack
void snc::ui::sanctumPalette()
{
    auto& P = sk::rite::pal();   // the same ink and ember as Conflagration
    P.bg = grimoire::col::bg;
    P.panel = juce::Colour (0xff1c1214);
    P.line = juce::Colour (0xff3d2a28);
    P.ink = juce::Colour (0xffeee3d4);
    P.dim = juce::Colour (0xffa8977c);
    P.accent = juce::Colour (0xffe0642b);
    P.accent2 = juce::Colour (0xffffe2b8);
    P.glow = juce::Colour (0xffff9a55);
    sk::rite::applyLight();   // (the grimoire frame takes these colours; Sanctum has no Light mode: SK_NO_LIGHT)
}

static void drawSanctumMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col)
{
    // three bays of a rack, a knob in each
    g.setColour (col);
    const float w = r.getWidth() / 3.0f;
    for (int i = 0; i < 3; ++i)
    {
        const auto bay = juce::Rectangle<float> (r.getX() + (float) i * w + 0.8f, r.getY(), w - 1.6f, r.getHeight());
        g.drawRect (bay, 1.0f);
        g.fillEllipse (bay.getCentreX() - 1.4f, bay.getY() + bay.getHeight() * 0.35f, 2.8f, 2.8f);
        g.drawLine (bay.getCentreX() - 1.6f, bay.getBottom() - 3.5f, bay.getCentreX() + 1.6f, bay.getBottom() - 3.5f, 1.0f);
    }
}

RackEditor::RackEditor (SanctumProcessor& p)
    : sk::rite::Editor (p, { "Sanctum", "A rack of mixing cards in a lunchbox: any of 22 cards in any of eight bays, left to right, with the Side Chapel running beside the chain.\n\n"
                              "The preset at the top is a whole chain (the cards, in their bays, set). Each card has its own presets on the bar above it, and you can save your own for both.\n\n"
                              "Six of the eight bays show at a time: BAYS < > or the wheel scroll to the others. Drag the window's corner to make it all bigger. Click a card's name on its plate for the cards menu; drag a plate onto another bay to swap.",
                              drawSanctumMark, kDesignW, kDesignH, {}, {}, false, 0, "a rack of mixing cards" }),
      typed (p), win (p)
{
    addAndMakeVisible (win);
    groupPresets();
    menuSize (19.0f, 30);   // 0.10.2: the chain preset menu as big as the card menus (Kristoff)

    auto* l = button ("BAYS <", [this] { win.scrollBays (-1); });
    l->wantW = 92; l->setTooltip ("Scroll one bay to the left (or the wheel)");
    auto* r = button ("BAYS >", [this] { win.scrollBays (1); });
    r->wantW = 92; r->setTooltip ("Scroll one bay to the right (or the wheel)");

    auto toggle = [this] (int param, const juce::String& text, const juce::String& tip, int w) -> sk::rite::RiteButton*
    {
        claimMain (param);
        auto* b = button (text, [this, param] { typed.setParamFromUi (param, typed.getParam (param) > 0.5f ? 0.0f : 1.0f); });
        b->wantW = w; b->setTooltip (tip);
        toggles.push_back ({ b, param });
        return b;
    };
    toggle (pDelta, "DELTA", "Hear only what the chain changes", 96);
    toggle (pMatch, "MATCH", "Hold the output at the input's loudness", 96);
    toggle (pLowLat, "LOW LATENCY", "Drop Measure's look-ahead, so the plugin adds no delay", 150);
    claimMain (pMonitor);
    monB = button ("MONITOR", [this] { typed.setParamFromUi (pMonitor, (float) ((juce::roundToInt (typed.getParam (pMonitor)) + 1) % 5)); });
    monB->wantW = 170; monB->setTooltip ("How you listen: stereo, or a surround track folded to headphones (Binaural), to a matrix (Lo/Ro, Lt/Rt) or to one speaker");
    bypB = button ("BYPASS", [this]
    {
        if (auto* b = typed.state->getParameter ("bypass")) { b->beginChangeGesture(); b->setValueNotifyingHost (b->getValue() > 0.5f ? 0.0f : 1.0f); b->endChangeGesture(); }
    });
    bypB->wantW = 110; bypB->setTooltip ("Pass the sound through untouched");

    claimMain (pBlend);
    setting (pInput, "Input");
    setting (pOutput, "Output");
    setting (gMoon, "Moon");
    setting (gAge, "Age");
    resized();
    tick();
}

RackEditor::~RackEditor() = default;

void RackEditor::resized()
{
    sk::rite::Editor::resized();
    win.setBounds (stageR);
}

void RackEditor::tick()
{
    for (auto& t : toggles) t.b->setToggleState (typed.getParam (t.param) > 0.5f, juce::dontSendNotification);
    monB->setButtonText ("MONITOR: " + juce::String (kMonitor[juce::jlimit (0, 4, juce::roundToInt (typed.getParam (pMonitor)))]).toUpperCase());
    if (auto* b = typed.state->getParameter ("bypass")) bypB->setToggleState (b->getValue() > 0.5f, juce::dontSendNotification);
}

void RackEditor::status (juce::String& s) { s = win.chainLine(); }

void RackEditor::footer (juce::String& left, juce::String& right)
{
    left = "Bays " + roman (win.firstBay() + 1) + " to " + roman (win.firstBay() + win.visibleBays()) + " of viii";
    right = juce::String (win.channels() >= 8 ? "7.1" : (win.channels() >= 6 ? "5.1" : "Stereo")) + "  .  " + juce::String (win.latencyMs(), 1) + " ms";
}
