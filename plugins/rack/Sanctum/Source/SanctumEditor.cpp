#include "SanctumEditor.h"
#include <cmath>
#include <algorithm>
#include <map>

using namespace snc;
using namespace snc::ui;

juce::AudioProcessorEditor* SanctumTraits::createEditor (sk::SkProcessorBase& p)
{
    auto content = std::make_unique<Window> (static_cast<SanctumProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), Window::kW, Window::kH, 0.7f);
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
    juce::Colour styleBase (KnobStyle s, juce::Colour cap)
    {
        switch (s)
        {
            case KnobStyle::machined: return juce::Colour (0xffb9b2a6);
            case KnobStyle::capped:   return juce::Colour (0xff1c1818);
            case KnobStyle::bakelite: return juce::Colour (0xff221a16);
            case KnobStyle::oxblood:  return juce::Colour (0xff6b1d17);
            case KnobStyle::copper:   return juce::Colour (0xffb06a3c);
            case KnobStyle::modular:  return juce::Colour (0xff1a1a1b);
            case KnobStyle::chicken:  return juce::Colour (0xff151313);
            case KnobStyle::ledring:  return juce::Colour (0xffb9b2a6);
            case KnobStyle::ivory:    return juce::Colour (0xffe6dcc4);
        }
        return cap;
    }

    juce::Image makeKnobBody (KnobStyle style, float bodyR, juce::Colour cap, float scale)
    {
        const float pad = 6.0f;
        const float size = (bodyR + pad) * 2.0f;
        const int px = juce::roundToInt (size * scale);
        juce::Image img (juce::Image::ARGB, px, px, true);
        juce::Graphics g (img);
        g.addTransform (juce::AffineTransform::scale (scale));
        const juce::Point<float> c (size * 0.5f, size * 0.5f);
        auto circ = [&] (float r) { return juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c); };
        const juce::Colour base = styleBase (style, cap);

        softShadowEllipse (g, circ (bodyR), 4.0f, { 1.6f, 3.0f }, 0.9f);

        const bool skirt = style != KnobStyle::machined && style != KnobStyle::copper && style != KnobStyle::modular;
        float faceR = bodyR;
        if (skirt)
        {
            // the flange at the foot
            g.setGradientFill (juce::ColourGradient (base.brighter (0.35f), c.x, c.y - bodyR, base.darker (0.6f), c.x, c.y + bodyR, false));
            g.fillEllipse (circ (bodyR));
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.drawEllipse (circ (bodyR - 0.4f), 0.8f);
            faceR = bodyR * 0.8f;
            softShadowEllipse (g, circ (faceR), 2.0f, { 0.8f, 1.4f }, 0.7f);
        }

        // the grip: ridges round the edge
        const int ridges = juce::jmax (18, (int) (faceR * 2.2f));
        g.setGradientFill (juce::ColourGradient (base.brighter (style == KnobStyle::machined ? 0.25f : 0.5f), c.x - faceR * 0.6f, c.y - faceR,
                                                 base.darker (style == KnobStyle::machined ? 0.9f : 0.7f), c.x + faceR * 0.5f, c.y + faceR, false));
        g.fillEllipse (circ (faceR));
        for (int i = 0; i < ridges; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / (float) ridges;
            const float lit = 0.5f + 0.5f * std::cos (a + 2.3f);   // ridges facing the light catch it
            g.setColour ((i % 2 == 0 ? juce::Colours::white : juce::Colours::black).withAlpha (i % 2 == 0 ? 0.10f + 0.18f * lit : 0.25f));
            g.drawLine (c.x + std::sin (a) * faceR * 0.80f, c.y - std::cos (a) * faceR * 0.80f, c.x + std::sin (a) * faceR * 0.98f, c.y - std::cos (a) * faceR * 0.98f, 0.9f);
        }

        // the top
        const float topR = faceR * (style == KnobStyle::capped ? 0.62f : 0.78f);
        const juce::Colour topCol = style == KnobStyle::capped ? cap : base;
        g.setGradientFill (juce::ColourGradient (topCol.brighter (0.55f), c.x - topR * 0.5f, c.y - topR * 0.7f, topCol.darker (0.55f), c.x + topR * 0.6f, c.y + topR, true));
        g.fillEllipse (circ (topR));
        if (style == KnobStyle::machined || style == KnobStyle::copper)
            for (int i = 1; i < 6; ++i) { g.setColour (juce::Colours::white.withAlpha (0.05f)); g.drawEllipse (circ (topR * (float) i / 6.0f), 0.5f); }   // turned rings
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawEllipse (circ (topR), 0.7f);
        // the catch of light
        const float gloss = style == KnobStyle::bakelite || style == KnobStyle::oxblood || style == KnobStyle::capped || style == KnobStyle::ivory ? 0.30f
                          : (style == KnobStyle::modular ? 0.12f : 0.18f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (gloss), c.x - topR * 0.35f, c.y - topR * 0.6f,
                                                 juce::Colours::white.withAlpha (0.0f), c.x - topR * 0.35f, c.y + topR * 0.1f, true));
        g.fillEllipse (juce::Rectangle<float> (topR * 1.3f, topR * 0.9f).withCentre ({ c.x - topR * 0.18f, c.y - topR * 0.38f }));
        return img;
    }

    const juce::Image& knobBody (KnobStyle style, float bodyR, juce::Colour cap, float scale)
    {
        static std::map<juce::String, juce::Image> cache;
        const juce::String key = juce::String ((int) style) + "/" + juce::String (bodyR, 1) + "/" + juce::String::toHexString ((juce::int64) cap.getARGB()) + "/" + juce::String (scale, 2);
        auto it = cache.find (key);
        if (it == cache.end())
        {
            if (cache.size() > 256) cache.clear();
            it = cache.emplace (key, makeKnobBody (style, bodyR, cap, scale)).first;
        }
        return it->second;
    }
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

void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (0.5f);
    const float size = juce::jmin (r.getWidth(), r.getHeight());
    const auto cen = r.getCentre();
    const float rad = size * 0.5f;
    const bool light = (bool) s.getProperties()["light"];
    const bool bip = (bool) s.getProperties()["bipolar"];
    const juce::Colour cap ((juce::uint32) (juce::int64) s.getProperties()["cap"]);
    const auto style = (KnobStyle) (int) s.getProperties()["style"];
    const juce::Colour acc = s.getProperties().contains ("accent") ? juce::Colour ((juce::uint32) (juce::int64) s.getProperties()["accent"]) : c::emberHi;
    const bool big = size >= 40.0f;
    const float ring = juce::jmax (4.5f, size * 0.15f);

    // the printed scale: ticks round the knob, and the value as a lit arc inside them
    const int ticks = big ? 11 : 7;
    const float ang = start + pos * (end - start);
    if (style == KnobStyle::ledring)
    {
        // a ring of LEDs round a small machined knob
        const int n = 15;
        const float rr = rad - ring * 0.45f, dot = juce::jmax (2.2f, ring * 0.42f);
        const float from = bip ? (start + end) * 0.5f : start;
        for (int i = 0; i < n; ++i)
        {
            const float a = start + (end - start) * (float) i / (float) (n - 1);
            const bool on = (a >= juce::jmin (from, ang) - 0.01f && a <= juce::jmax (from, ang) + 0.01f);
            const auto d = juce::Rectangle<float> (dot, dot).withCentre ({ cen.x + std::sin (a) * rr, cen.y - std::cos (a) * rr });
            if (on) { g.setColour (acc.withAlpha (0.3f)); g.fillEllipse (d.expanded (2.0f)); }
            g.setColour (on ? acc.brighter (0.3f) : juce::Colour (0xff2a2c2e));
            g.fillEllipse (d);
        }
        const float bodyR = rad - ring - 2.0f;
        const auto& img = knobBody (KnobStyle::machined, bodyR, acc, physScale (g));
        const float isz = (bodyR + 6.0f) * 2.0f;
        g.drawImage (img, juce::Rectangle<float> (isz, isz).withCentre (cen));
        const float sx = std::sin (ang), sy = -std::cos (ang);
        g.setColour (juce::Colour (0xff141010));
        g.drawLine (cen.x + sx * bodyR * 0.25f, cen.y + sy * bodyR * 0.25f, cen.x + sx * bodyR * 0.92f, cen.y + sy * bodyR * 0.92f, 1.8f);
        return;
    }
    g.setColour (light ? juce::Colour (0xff4a4946) : juce::Colour (0xffc4c2bc));   // printed on the plate: dark on silver, white on a black panel
    for (int i = 0; i < ticks; ++i)
    {
        const float a = start + (end - start) * (float) i / (float) (ticks - 1);
        const float r0 = rad - ring * 0.42f, r1 = rad - 0.5f;
        const bool major = i == 0 || i == ticks - 1 || i == ticks / 2;
        g.drawLine (cen.x + std::sin (a) * r0, cen.y - std::cos (a) * r0, cen.x + std::sin (a) * r1, cen.y - std::cos (a) * r1, major ? 1.2f : 0.7f);
    }
    if (style == KnobStyle::chicken)
    {
        // a pointer knob: a round hub and a tapered pointer that turns, no lit arc (as on old broadcast gear)
        const float R = rad - ring - 0.5f, hub = R * 0.62f;
        juce::Path p;
        p.addEllipse (cen.x - hub, cen.y - hub, hub * 2.0f, hub * 2.0f);
        juce::Path ptr;
        ptr.startNewSubPath (cen.x - hub * 0.55f, cen.y);
        ptr.lineTo (cen.x - R * 0.16f, cen.y - R * 0.98f);
        ptr.quadraticTo (cen.x, cen.y - R * 1.06f, cen.x + R * 0.16f, cen.y - R * 0.98f);
        ptr.lineTo (cen.x + hub * 0.55f, cen.y);
        ptr.closeSubPath();
        p.addPath (ptr);
        const auto rot = juce::AffineTransform::rotation (ang, cen.x, cen.y);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillPath (p, rot.translated (1.4f, 2.6f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4442), cen.x - R * 0.5f, cen.y - R, juce::Colour (0xff0c0a0a), cen.x + R * 0.5f, cen.y + R, false));
        g.fillPath (p, rot);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.strokePath (p, juce::PathStrokeType (0.8f), rot);
        g.setColour (juce::Colour (0xfff2ead8));
        const float sx = std::sin (ang), sy = -std::cos (ang);
        g.drawLine (cen.x + sx * hub * 0.5f, cen.y + sy * hub * 0.5f, cen.x + sx * R * 0.92f, cen.y + sy * R * 0.92f, 1.8f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.22f), cen.x - hub * 0.4f, cen.y - hub * 0.6f, juce::Colours::white.withAlpha (0.0f), cen.x, cen.y + hub * 0.2f, true));
        g.fillEllipse (cen.x - hub * 0.7f, cen.y - hub * 0.8f, hub * 1.1f, hub * 0.8f);
        return;
    }
    const float arcR = rad - ring * 0.70f, arcW = juce::jmax (1.6f, ring * 0.30f);
    juce::Path track, val;
    track.addCentredArc (cen.x, cen.y, arcR, arcR, 0.0f, start, end, true);
    g.setColour (light ? juce::Colour (0x40000000) : juce::Colour (0xff0c0909));
    g.strokePath (track, juce::PathStrokeType (arcW + 1.0f));
    const float from = bip ? (start + end) * 0.5f : start;
    val.addCentredArc (cen.x, cen.y, arcR, arcR, 0.0f, juce::jmin (from, ang), juce::jmax (from, ang), true);
    g.setColour (acc.withAlpha (0.35f));
    g.strokePath (val, juce::PathStrokeType (arcW + 2.0f));
    g.setColour (acc);
    g.strokePath (val, juce::PathStrokeType (arcW));

    // the body (cached), then the pointer, which turns
    const float bodyR = rad - ring - 1.0f;
    const float scale = physScale (g);
    const auto& img = knobBody (style, bodyR, cap, scale);
    const float isz = (bodyR + 6.0f) * 2.0f;
    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
    g.drawImage (img, juce::Rectangle<float> (isz, isz).withCentre (cen));

    const bool skirt = style != KnobStyle::machined && style != KnobStyle::copper && style != KnobStyle::modular;
    const float faceR = skirt ? bodyR * 0.8f : bodyR;
    const juce::Colour ptr = style == KnobStyle::machined ? juce::Colour (0xff141010)
                           : (style == KnobStyle::copper ? juce::Colour (0xff201008)
                           : (style == KnobStyle::ivory ? juce::Colour (0xff2a1a10) : juce::Colour (0xfff2ead8)));
    const float r0 = faceR * (style == KnobStyle::modular ? 0.12f : (big ? 0.22f : 0.30f)), r1 = faceR * 0.95f;
    const float sx = std::sin (ang), sy = -std::cos (ang);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawLine (cen.x + sx * r0 + 0.6f, cen.y + sy * r0 + 0.9f, cen.x + sx * r1 + 0.6f, cen.y + sy * r1 + 0.9f, big ? 2.6f : 2.0f);
    g.setColour (ptr);
    g.drawLine (cen.x + sx * r0, cen.y + sy * r0, cen.x + sx * r1, cen.y + sy * r1, big ? 2.4f : 1.8f);
    if (skirt)   // a white dot on the flange too
    {
        const float rd = bodyR * 0.9f;
        g.setColour (juce::Colour (0xffe8dfcd).withAlpha (0.85f));
        g.fillEllipse (juce::Rectangle<float> (2.0f, 2.0f).withCentre ({ cen.x + sx * rd, cen.y + sy * rd }));
    }
    if (s.isMouseOverOrDragging())
    {
        g.setColour (c::emberHi.withAlpha (0.25f));
        g.drawEllipse (juce::Rectangle<float> (bodyR * 2.0f + 3.0f, bodyR * 2.0f + 3.0f).withCentre (cen), 1.0f);
    }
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
Knob::Knob (SanctumProcessor& p, int prm, const juce::String& l, int d, juce::Colour cap, bool lt, KnobStyle style)
    : proc (p), param (prm), dial (d), label (l), light (lt)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (220);
    slider.getProperties().set ("light", light);
    slider.getProperties().set ("cap", (juce::int64) cap.getARGB());
    slider.getProperties().set ("style", (int) style);
    slider.setPopupMenuEnabled (false);
    addAndMakeVisible (slider);
    if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (proc.state->getParameter (proc.info (param).id)))
    {
        att = std::make_unique<juce::SliderParameterAttachment> (*rp, slider);
        slider.setDoubleClickReturnValue (true, (double) proc.info (param).def);
    }
    slider.onValueChange = [this] { repaint(); };
}

void Knob::resized()
{
    slider.getProperties().set ("bipolar", bipolar);
    slider.setBounds ((getWidth() - dial) / 2, 0, dial, dial);
}

juce::String Knob::format (const sk::ParamInfo& info, float v)
{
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

void Knob::paint (juce::Graphics& g)
{
    const auto& info = proc.info (param);
    const juce::Colour lc = ! ink.isTransparent() ? ink : (light ? c::lLab : juce::Colour (0xffd2d0c9));
    const juce::Colour vc = ! inkVal.isTransparent() ? inkVal : (light ? c::lVal : c::fg);
    g.setFont (sansText ? sans (8.5f) : sc (9.5f));
    inlaid (g, label, { 0.0f, (float) dial + 1.0f, (float) getWidth(), 13.0f }, juce::Justification::centred, lc, light);
    g.setFont (sansText ? sans (8.5f, false) : serif (9.0f));
    inlaid (g, format (info, proc.getParam (param)), { 0.0f, (float) dial + 13.0f, (float) getWidth(), 13.0f }, juce::Justification::centred, vc, light);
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
Picker::Picker (SanctumProcessor& p, int prm, bool lt) : proc (p), param (prm), light (lt)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void Picker::paint (juce::Graphics& g)
{
    // a small lit window behind glass
    const auto& info = proc.info (param);
    const int i = juce::jlimit (0, info.numChoices - 1, juce::roundToInt (proc.getParam (param)));
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    recess (g, r, 2.5f, juce::Colour (0xff120a08), light);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0x30d9622e), r.getCentreX(), r.getCentreY(), juce::Colour (0x00000000), r.getX(), r.getY(), true));
    g.fillRoundedRectangle (r.reduced (1.5f), 2.0f);
    g.setFont (serif (10.0f));
    g.setColour (c::muted);
    g.drawText ("<", getLocalBounds().removeFromLeft (16), juce::Justification::centred, false);
    g.drawText (">", getLocalBounds().removeFromRight (16), juce::Justification::centred, false);
    g.setColour (c::emberHi.withAlpha (0.35f));
    g.drawText (info.choices[i], getLocalBounds().reduced (16, 0).toFloat().expanded (0.6f, 0.0f), juce::Justification::centred, false);
    g.setColour (juce::Colour (0xfff7c49a));
    g.drawText (info.choices[i], getLocalBounds().reduced (16, 0), juce::Justification::centred, false);
    glass (g, r.reduced (1.0f), 2.0f);
}

void Picker::mouseUp (const juce::MouseEvent& e)
{
    if (! e.mouseWasClicked()) return;
    const auto& info = proc.info (param);
    const int n = info.numChoices;
    const int i = juce::jlimit (0, n - 1, juce::roundToInt (proc.getParam (param)));
    if (e.x < 18)                   proc.setParamFromUi (param, (float) ((i + n - 1) % n));
    else if (e.x > getWidth() - 18) proc.setParamFromUi (param, (float) ((i + 1) % n));
    else
    {
        juce::PopupMenu m;
        for (int k = 0; k < n; ++k) m.addItem (k + 1, info.choices[k], true, k == i);
        m.setLookAndFeel (&getLookAndFeel());
        juce::Component::SafePointer<Picker> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
        {
            if (safe != nullptr && r > 0) safe->proc.setParamFromUi (safe->param, (float) (r - 1));
        });
    }
    refresh();
}

void Picker::refresh()
{
    const int i = juce::roundToInt (proc.getParam (param));
    if (i != last) { last = i; repaint(); }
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

void Bar::resized() { slider.setBounds (0, 15, getWidth(), 18); }

void Bar::paint (juce::Graphics& g)
{
    g.setFont (sc (9.5f));
    inlaid (g, label, { 0.0f, 0.0f, (float) getWidth(), 14.0f }, juce::Justification::centredLeft, c::muted, false);
    g.setFont (serif (9.5f));
    inlaid (g, Knob::format (proc.info (param), proc.getParam (param)), { 0.0f, 0.0f, (float) getWidth(), 14.0f }, juce::Justification::centredRight, c::fg, false);
}

//==============================================================================
Bay::Bay (SanctumProcessor& p, juce::String n, juce::String f, juce::String num, Face fc, int inP)
    : proc (p), name (std::move (n)), function (std::move (f)), numeral (std::move (num)), face (fc), inParam (inP), inKey ("in", fc.light, Key::inKey)
{
    if (inParam >= 0)
    {
        inKey.isOn = [this] { return isIn(); };
        inKey.onClick = [this] { proc.setParamFromUi (inParam, isIn() ? 0.0f : 1.0f); };
        inKey.setTooltip ("Switches " + name + " in or out of the chain");
        addAndMakeVisible (inKey);
    }
}

bool Bay::isIn() const { return inParam < 0 || proc.getParam (inParam) > 0.5f; }

void Bay::resized() { inKey.setBounds ((kW - 56) / 2, kH - 34, 56, 22); }

Knob& Bay::knob (int param, const juce::String& label, int dial, int cx, int y, int cellW, juce::Colour cap)
{
    return knob (param, label, dial, cx, y, cellW, cap, face.knob);
}

Knob& Bay::knob (int param, const juce::String& label, int dial, int cx, int y, int cellW, juce::Colour cap, KnobStyle style)
{
    const juce::Rectangle<int> r (cx - cellW / 2, y, cellW, dial + 26);
    const bool dark = onInset (r) && face.insetDark;
    const bool lit = dark ? false : (onInset (r) ? true : face.light);
    auto k = std::make_unique<Knob> (proc, param, label, dial, face.cap.isTransparent() ? cap : face.cap, lit, style);
    if (! dark && ! (onInset (r) && ! face.insetDark)) { k->ink = face.ink; k->inkVal = face.inkVal; }
    k->sansText = face.sans;
    k->prop ("accent", (juce::int64) face.accent.getARGB());
    return add (std::move (k), r);
}

Key& Bay::toggle (int param, const juce::String& text, juce::Rectangle<int> r)
{
    auto k = std::make_unique<Key> (text, onInset (r) ? ! face.insetDark : face.light);
    k->isOn = [this, param] { return proc.getParam (param) > 0.5f; };
    k->onClick = [this, param] { proc.setParamFromUi (param, proc.getParam (param) > 0.5f ? 0.0f : 1.0f); };
    return add (std::move (k), r);
}

Key& Bay::option (int param, int index, const juce::String& text, juce::Rectangle<int> r)
{
    auto k = std::make_unique<Key> (text, onInset (r) ? ! face.insetDark : face.light);
    k->isOn = [this, param, index] { return juce::roundToInt (proc.getParam (param)) == index; };
    k->onClick = [this, param, index] { proc.setParamFromUi (param, (float) index); };
    return add (std::move (k), r);
}

void Bay::refresh()
{
    const bool in = isIn();
    if (in != lastIn) { lastIn = in; setAlpha (in ? 1.0f : 0.42f); repaint(); }   // a bypassed module dims (the house rule for inactive controls)
    for (auto& k : kids)
    {
        if (auto* key = dynamic_cast<Key*> (k.get())) key->refresh();
        else if (auto* pk = dynamic_cast<Picker*> (k.get())) pk->refresh();
    }
    inKey.refresh();
}

void Bay::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const juce::Colour fg = face.inkVal, mu = face.ink.withMultipliedAlpha (0.8f);

    // the plate: its own grain, made once at the scale it is shown at
    const float scale = physScale (g);
    if (plate.isNull() || std::abs (scale - plateScale) > 0.01f)
    {
        plate = face.mat == Mat::wood ? makeWood (kW, kH, scale, face.seed) : makeMaterial (kW, kH, scale, face.mat, face.top, face.bottom, face.seed);
        plateScale = scale;
    }
    {
        juce::Graphics::ScopedSaveState s (g);
        juce::Path p; p.addRoundedRectangle (r, 2.5f);
        g.reduceClipRegion (p);
        g.drawImage (plate, r);
        if (face.mat == Mat::gloss || face.mat == Mat::brushedH || face.mat == Mat::brushedV)
        {
            // a broad sheen: lacquer and metal catch the room's light in a band
            juce::Path band;
            band.startNewSubPath (0.0f, 40.0f); band.lineTo (r.getRight(), -30.0f); band.lineTo (r.getRight(), 60.0f); band.lineTo (0.0f, 150.0f); band.closeSubPath();
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (face.mat == Mat::gloss ? 0.07f : 0.045f), 0.0f, 20.0f,
                                                     juce::Colours::white.withAlpha (0.0f), 0.0f, 160.0f, false));
            g.fillPath (band);
        }
    }
    // the bevel: the top and left edges catch the light, the bottom and right fall away
    g.setColour (juce::Colours::white.withAlpha (face.light ? 0.6f : 0.13f));
    g.drawLine (2.0f, 0.8f, r.getRight() - 2.0f, 0.8f, 1.2f);
    g.drawLine (0.8f, 2.0f, 0.8f, r.getBottom() - 2.0f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (face.light ? 0.30f : 0.55f));
    g.drawLine (2.0f, r.getBottom() - 0.8f, r.getRight() - 2.0f, r.getBottom() - 0.8f, 1.4f);
    g.drawLine (r.getRight() - 0.8f, 2.0f, r.getRight() - 0.8f, r.getBottom() - 2.0f, 1.2f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (r.reduced (0.25f), 2.5f, 0.6f);

    // four rack screws in the corners, each turned its own way
    for (int i = 0; i < 4; ++i)
        screw (g, i % 2 == 0 ? 10.0f : r.getRight() - 10.0f, i < 2 ? 10.0f : r.getBottom() - 10.0f, face.light, (float) face.seed * 0.7f + (float) i * 1.3f);

    // the black panel let into the plate: a lip of shadow at the top and left, the plate's light along its foot
    paintDeco (g);
    if (! face.inset.isEmpty() && face.insetDark)
    {
        const auto ir = face.inset.toFloat();
        g.setColour (juce::Colours::white.withAlpha (face.light ? 0.6f : 0.1f));
        g.drawRoundedRectangle (ir.translated (0.4f, 0.9f).expanded (0.6f), 3.5f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (ir.expanded (0.8f), 3.5f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1e1e1f), 0.0f, ir.getY(), juce::Colour (0xff0e0e0f), 0.0f, ir.getBottom(), false));
        g.fillRoundedRectangle (ir, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawLine (ir.getX() + 3.0f, ir.getY() + 0.8f, ir.getRight() - 3.0f, ir.getY() + 0.8f, 0.8f);
    }

    if (tag.isNotEmpty())
    {
        // an enamel badge
        auto t = juce::Rectangle<float> (r.getRight() - 62.0f, 5.0f, 40.0f, 13.0f);
        softShadow (g, t, 2.0f, 1.0f, { 0.5f, 1.0f }, 0.6f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe6c88e), 0.0f, t.getY(), juce::Colour (0xffa8854c), 0.0f, t.getBottom(), false));
        g.fillRoundedRectangle (t, 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.drawLine (t.getX() + 2.0f, t.getY() + 0.6f, t.getRight() - 2.0f, t.getY() + 0.6f, 0.8f);
        g.setFont (sc (9.0f));
        inlaid (g, tag, t, juce::Justification::centred, c::bg, true);
    }

    // the power lamp
    lamp (g, { r.getCentreX() - 4.5f, 21.0f, 9.0f, 9.0f }, face.accent, isIn() ? 1.0f : 0.0f);

    g.setFont (face.sans ? sans (13.0f) : cinzel (14.0f));
    inlaid (g, name, { 0.0f, 33.0f, r.getWidth(), 18.0f }, juce::Justification::centred, fg, face.light);
    g.setFont (face.sans ? sans (9.0f, false) : ital (10.0f));
    inlaid (g, function, { 0.0f, 51.0f, r.getWidth(), 13.0f }, juce::Justification::centred, mu, face.light);
    auto groove = [&] (float y)   // an engraved line: a dark cut with light under it
    {
        g.setColour (juce::Colours::black.withAlpha (face.light ? 0.28f : 0.6f));
        g.fillRect (8.0f, y, r.getWidth() - 16.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (face.light ? 0.55f : 0.08f));
        g.fillRect (8.0f, y + 1.0f, r.getWidth() - 16.0f, 1.0f);
    };
    groove (68.0f);

    for (auto& [text, y] : labels)
    {
        g.setFont (sc (9.5f));
        if (face.deco == 1)   // a tab with the band's name, no grooves
        {
            inlaid (g, text.toUpperCase(), { 0.0f, (float) y + 1.5f, r.getWidth(), 14.0f }, juce::Justification::centred, face.inkVal, false);
            continue;
        }
        if (onInset ({ 10, y, kW - 20, 15 }) && face.insetDark)   // printed white on the black panel
        {
            inlaid (g, text, { 0.0f, (float) y + 1.5f, r.getWidth(), 14.0f }, juce::Justification::centred, juce::Colour (0xffe4e2dc), false);
            continue;
        }
        groove ((float) y);
        groove ((float) y + 15.0f);
        inlaid (g, text, { 0.0f, (float) y + 1.5f, r.getWidth(), 14.0f }, juce::Justification::centred, face.ink, face.light);
    }
    // the maker's wordmark, small, above the IN key (Marlowe prints it in its stripe)
    if (face.maker.isNotEmpty() && face.deco != 2)
    {
        g.setFont (sans (7.0f));
        inlaid (g, face.maker, { 0.0f, (float) kH - 47.0f, r.getWidth(), 10.0f }, juce::Justification::centred, mu, face.light);
    }

    if (extra) extra (g);

    // the bottom row: numeral, (the IN key), the module's own preset
    g.setFont (sc (10.0f));
    inlaid (g, numeral, { 10.0f, (float) kH - 34.0f, 30.0f, 22.0f }, juce::Justification::centredLeft, mu, face.light);
    inlaid (g, "< >", { (float) kW - 40.0f, (float) kH - 34.0f, 30.0f, 22.0f }, juce::Justification::centredRight, mu, face.light);
}

void Bay::paintDeco (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const float mid = r.getCentreX();
    switch (face.deco)
    {
        case 1:   // Halvorsen: white frames round each band, a dark tab for its name
            for (auto& [text, y] : labels)
            {
                g.setColour (juce::Colours::black.withAlpha (0.25f));
                g.drawRoundedRectangle ({ 12.5f, (float) y - 2.0f, 122.0f, 82.0f }, 4.0f, 1.0f);
                g.setColour (juce::Colours::white.withAlpha (0.32f));
                g.drawRoundedRectangle ({ 12.0f, (float) y - 3.0f, 122.0f, 82.0f }, 4.0f, 1.0f);
                g.setColour (juce::Colour (0xff20261f));
                g.fillRoundedRectangle ({ 34.0f, (float) y - 1.0f, 78.0f, 16.0f }, 2.0f);
            }
            break;
        case 2:   // Marlowe: a steel-blue stripe across the foot with the wordmark in it
        {
            const juce::Rectangle<float> band (0.0f, 386.0f, r.getWidth(), 32.0f);
            g.setGradientFill (juce::ColourGradient (face.accent.brighter (0.15f), 0.0f, band.getY(), face.accent.darker (0.35f), 0.0f, band.getBottom(), false));
            g.fillRect (band);
            g.setColour (juce::Colours::white.withAlpha (0.35f)); g.drawHorizontalLine ((int) band.getY(), 0.0f, r.getWidth());
            g.setColour (juce::Colours::black.withAlpha (0.35f)); g.drawHorizontalLine ((int) band.getBottom(), 0.0f, r.getWidth());
            g.setFont (sans (8.5f));
            g.setColour (juce::Colour (0xfff1ead8));
            g.drawText (face.maker, band, juce::Justification::centred, false);
            break;
        }
        case 3:   // Atelier: printed rings behind the Drive and stripes at the foot
        {
            const juce::Point<float> c (mid, 179.0f);
            for (float rr = 34.0f; rr < 90.0f; rr += 9.0f)
            {
                g.setColour (juce::Colours::black.withAlpha (0.10f));
                g.drawEllipse (juce::Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre (c), 3.0f);
            }
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (juce::Rectangle<int> (0, 330, (int) r.getWidth(), 92));
            g.setColour (face.accent.withAlpha (0.30f));
            for (float x = -100.0f; x < r.getWidth() + 100.0f; x += 16.0f)
            {
                juce::Path p;
                p.startNewSubPath (x, 422.0f); p.lineTo (x + 92.0f, 330.0f); p.lineTo (x + 99.0f, 330.0f); p.lineTo (x + 7.0f, 422.0f); p.closeSubPath();
                g.fillPath (p);
            }
            break;
        }
        case 4:   // Bramble: a brass plate on the walnut, four small pins
        {
            const auto ir = face.inset.toFloat();
            softShadow (g, ir, 3.0f, 3.0f, { 1.0f, 2.5f }, 0.7f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe8c88a), ir.getX(), ir.getY(), juce::Colour (0xff8e6a36), ir.getRight(), ir.getBottom(), false));
            g.fillRoundedRectangle (ir, 3.0f);
            g.setColour (juce::Colours::white.withAlpha (0.45f));
            g.drawLine (ir.getX() + 3.0f, ir.getY() + 0.8f, ir.getRight() - 3.0f, ir.getY() + 0.8f, 1.0f);
            for (int i = 0; i < 4; ++i)
            {
                const float x = i % 2 == 0 ? ir.getX() + 6.0f : ir.getRight() - 6.0f, y = i < 2 ? ir.getY() + 6.0f : ir.getBottom() - 6.0f;
                g.setColour (juce::Colour (0xff5a4020)); g.fillEllipse (x - 2.0f, y - 2.0f, 4.0f, 4.0f);
                g.setColour (juce::Colours::white.withAlpha (0.5f)); g.fillEllipse (x - 1.2f, y - 1.5f, 1.6f, 1.2f);
            }
            break;
        }
        case 5:   // Lumen Hall: a double gold border and a sunburst rising at the foot
        {
            g.setColour (face.accent.withAlpha (0.55f));
            g.drawRoundedRectangle (r.reduced (5.0f), 2.0f, 1.0f);
            g.setColour (face.accent.withAlpha (0.3f));
            g.drawRoundedRectangle (r.reduced (8.0f), 2.0f, 0.6f);
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (juce::Rectangle<int> (10, 352, (int) r.getWidth() - 20, 72));
            const juce::Point<float> c (mid, 424.0f);
            for (int i = 0; i <= 12; ++i)
            {
                const float a = -1.35f + 2.7f * (float) i / 12.0f;
                g.setColour (face.accent.withAlpha (i % 2 == 0 ? 0.45f : 0.22f));
                g.drawLine (c.x, c.y, c.x + std::sin (a) * 90.0f, c.y - std::cos (a) * 90.0f, i % 2 == 0 ? 1.2f : 0.7f);
            }
            g.setColour (face.accent.withAlpha (0.6f));
            g.drawEllipse (juce::Rectangle<float> (40.0f, 40.0f).withCentre (c), 1.2f);
            break;
        }
        default: break;
    }
}

//==============================================================================
Window::Window (SanctumProcessor& p) : proc (p)
{
    setLookAndFeel (&look);
    setSize (kW, kH);
    history.fill (-120.0f);
    buildHeader();
    buildBays();
    blend = std::make_unique<Bar> (proc, pBlend, "blend");
    addAndMakeVisible (*blend);
    blend->setBounds (690, 625, 110, 33);
    startTimerHz (30);
}

Window::~Window()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void Window::buildHeader()
{
    auto addKey = [this] (std::unique_ptr<Key> k, juce::Rectangle<int> r) -> Key&
    {
        auto& ref = *k;
        addAndMakeVisible (ref);
        ref.setBounds (r);
        keys.push_back (&ref);
        header.push_back (std::move (k));
        return ref;
    };
    auto toggleKey = [this, addKey] (int param, const juce::String& text, juce::Rectangle<int> r, const juce::String& tip) -> Key&
    {
        auto k = std::make_unique<Key> (text, false, Key::filled);
        k->fontSize = 11.5f;
        k->isOn = [this, param] { return proc.getParam (param) > 0.5f; };
        k->onClick = [this, param] { proc.setParamFromUi (param, proc.getParam (param) > 0.5f ? 0.0f : 1.0f); };
        k->setTooltip (tip);
        return addKey (std::move (k), r);
    };

    auto in = std::make_unique<Bar> (proc, pInput, "input");
    addAndMakeVisible (*in); in->setBounds (214, 25, 96, 33); header.push_back (std::move (in));
    auto out = std::make_unique<Bar> (proc, pOutput, "output");
    addAndMakeVisible (*out); out->setBounds (780, 25, 96, 33); header.push_back (std::move (out));

    auto prev = std::make_unique<Key> ("<", false, Key::filled);
    prev->fontSize = 13.0f;
    prev->onClick = [this] { const int n = proc.numPresets(); if (n > 0) proc.applyPreset ((juce::jmax (0, proc.getPresetIndex()) + n - 1) % n); };
    addKey (std::move (prev), { 322, 27, 28, 30 });
    auto next = std::make_unique<Key> (">", false, Key::filled);
    next->fontSize = 13.0f;
    next->onClick = [this] { const int n = proc.numPresets(); if (n > 0) proc.applyPreset ((proc.getPresetIndex() + 1) % n); };
    addKey (std::move (next), { 738, 27, 28, 30 });

    toggleKey (pDelta, "Delta", { 890, 27, 56, 30 }, "Hear only what the chain changes");
    toggleKey (pMatch, "Match", { 950, 27, 58, 30 }, "Hold the output at the input's loudness");
    auto mon = std::make_unique<Key> ("Mon", false, Key::filled);
    mon->fontSize = 11.5f;
    mon->textFn = [this] { return "Mon " + juce::String (kMonitor[juce::jlimit (0, 4, juce::roundToInt (proc.getParam (pMonitor)))]); };
    mon->onClick = [this] { proc.setParamFromUi (pMonitor, (float) ((juce::roundToInt (proc.getParam (pMonitor)) + 1) % 5)); };
    addKey (std::move (mon), { 1012, 27, 76, 30 });
    toggleKey (pLowLat, "Low Latency", { 1092, 27, 80, 30 }, "Drop Measure's look-ahead, so the plugin adds no delay");
    auto byp = std::make_unique<Key> ("Bypass All", false, Key::filled);
    byp->fontSize = 11.5f;
    byp->isOn = [this] { auto* b = proc.state->getParameter ("bypass"); return b != nullptr && b->getValue() > 0.5f; };
    byp->onClick = [this] { if (auto* b = proc.state->getParameter ("bypass")) { b->beginChangeGesture(); b->setValueNotifyingHost (b->getValue() > 0.5f ? 0.0f : 1.0f); b->endChangeGesture(); } };
    addKey (std::move (byp), { 1176, 27, 78, 30 });
}

void Window::buildBays()
{
    // Makers mock-up: every bay from a maker of its own (made-up names), as a real rack mixes brands:
    // its own plate, knobs, type, screen, colours and decoration. Sound and controls are the same.
    auto make = [] (juce::Colour top, juce::Colour bottom, bool light, Mat mat, KnobStyle knob, unsigned seed, juce::Colour accent,
                    juce::Colour ink, juce::Colour inkVal, juce::String maker)
    {
        Face f { top, bottom, light, mat, knob, seed };
        f.accent = accent; f.ink = ink; f.inkVal = inkVal; f.maker = std::move (maker);
        return f;
    };
    // I Veil: Ferro & Sons, modular silver with a black panel
    Face iron = make (juce::Colour (0xffdcdcd8), juce::Colour (0xffb7b8b4), true, Mat::brushedV, KnobStyle::modular, 3,
                      juce::Colour (0xffe8743a), c::lLab, c::lVal, "FERRO & SONS");
    iron.inset = { 8, 70, 130, 174 };
    // II Litany: Halvorsen Broadcast, grey-green hammertone, pointer knobs, framed bands
    Face oxblood = make (juce::Colour (0xff66725f), juce::Colour (0xff3f4a40), false, Mat::hammer, KnobStyle::chicken, 5,
                         juce::Colour (0xffe0503a), juce::Colour (0xffd9d4c2), juce::Colour (0xfff4efe0), "HALVORSEN BROADCAST");
    oxblood.deco = 1;
    // III Hush: Signal Works, black anodised, LED-ring knobs, a green pixel screen
    Face parch = make (juce::Colour (0xff232527), juce::Colour (0xff131415), false, Mat::paint, KnobStyle::ledring, 7,
                       juce::Colour (0xff52e08a), juce::Colour (0xff9aa3a8), juce::Colour (0xffe6eef0), "SIGNAL WORKS");
    parch.sans = true;
    // IV Binding: Marlowe Electronics, warm ivory 70s console, steel-blue caps and stripe, the VU
    Face ivory = make (juce::Colour (0xffece5d3), juce::Colour (0xffcdc3ab), true, Mat::paint, KnobStyle::capped, 11,
                       juce::Colour (0xff4a6680), c::lLab, c::lVal, "MARLOWE ELECTRONICS");
    ivory.deco = 2; ivory.cap = juce::Colour (0xff7d9dbb);
    // V Brand: Atelier Noir, mustard paint with printed rings and stripes, teal caps
    Face brass = make (juce::Colour (0xffdcaa42), juce::Colour (0xffb7852a), true, Mat::paint, KnobStyle::capped, 13,
                       juce::Colour (0xff2f7f86), juce::Colour (0xff2a1e0c), juce::Colour (0xff1a1206), "ATELIER NOIR");
    brass.deco = 3; brass.cap = juce::Colour (0xff3a9aa0);
    // VI Undertow: Bramble & Co., walnut with a brass plate, copper knobs
    Face bronze = make (juce::Colour (0xff5a341c), juce::Colour (0xff24130a), false, Mat::wood, KnobStyle::copper, 17,
                        juce::Colour (0xffffb04a), juce::Colour (0xffe8cfa0), juce::Colour (0xfff4e4c0), "BRAMBLE & CO.");
    bronze.deco = 4; bronze.inset = { 8, 160, 130, 92 }; bronze.insetDark = false;
    // VII Apse: Lumen Hall, deep teal lacquer, gold deco lines, ivory knobs
    Face violet = make (juce::Colour (0xff1b4450), juce::Colour (0xff0b1e24), false, Mat::gloss, KnobStyle::ivory, 19,
                        juce::Colour (0xffe8c46a), juce::Colour (0xffd8c08a), juce::Colour (0xfff2e6c8), "LUMEN HALL");
    violet.deco = 5;
    // VIII Measure: Kessler Instruments, instrument-grey crinkle, machined knobs, an amber screen
    Face soot = make (juce::Colour (0xffbfc2c2), juce::Colour (0xff9da1a2), true, Mat::crinkle, KnobStyle::machined, 23,
                      juce::Colour (0xffffb340), juce::Colour (0xff2a2c2e), juce::Colour (0xff111213), "KESSLER INSTRUMENTS");
    soot.sans = true;
    const auto ember = juce::Colour (0xffe07a44), gold = juce::Colour (0xffd8b47a), bone = juce::Colour (0xffe8dfcd), blood = juce::Colour (0xffc0503f);
    const auto copper = juce::Colour (0xffc07040);
    constexpr int W = Bay::kW, mid = W / 2;

    auto place = [this] (std::unique_ptr<Bay> b, int slot)
    {
        addAndMakeVisible (*b);
        b->setBounds (42 + slot * 150, 98, Bay::kW, Bay::kH);
        bays.push_back (std::move (b));
        return bays.back().get();
    };

    Bay* veil = nullptr;
    { // I Veil
        auto b = std::make_unique<Bay> (proc, "VEIL", "Filter", "I", iron, vlIn);
        b->knob (vlHp, "HIGH PASS", 50, mid, 76, 120, ember);
        b->knob (vlLp, "LOW PASS", 50, mid, 160, 120, ember);
        b->engraved ("slope", 248);
        for (int i = 0; i < 3; ++i) b->option (vlSlope, i, kSlope[i], { 22 + i * 36, 270, 32, 20 });
        b->knob (vlDrive, "DRIVE", 34, mid, 300, 110, c::ember, KnobStyle::oxblood);
        veil = place (std::move (b), 0);
    }
    veil->extra = [this] (juce::Graphics& g)
    {
        // the drive lamp: a filament that warms with what the drive adds
        const float heat = juce::jlimit (0.0f, 1.0f, view.veilHeat * 9.0f);
        lamp (g, { 112.0f, 312.0f, 8.0f, 8.0f }, juce::Colour (0xffff9a3c), heat);
        // the curve of the two filters, behind glass
        const juce::Rectangle<float> s (10.0f, 370.0f, 126.0f, 54.0f);
        recess (g, s, 3.0f, juce::Colour (0xff0b0909), false);
        g.setColour (juce::Colour (0xff2a1f1d));
        for (float f : { 100.0f, 1000.0f, 10000.0f })
        {
            const float x = s.getX() + 4.0f + (std::log10 (f) - std::log10 (20.0f)) / 3.0f * (s.getWidth() - 8.0f);
            g.drawVerticalLine ((int) x, s.getY() + 3.0f, s.getBottom() - 3.0f);
        }
        const float hp = proc.getParam (vlHp), lp = proc.getParam (vlLp);
        const int slope = juce::roundToInt (proc.getParam (vlSlope));
        const float order = slope == 0 ? 2.0f : (slope == 1 ? 4.0f : 8.0f);
        juce::Path curve;
        for (int i = 0; i <= 60; ++i)
        {
            const float t = (float) i / 60.0f, f = 20.0f * std::pow (1000.0f, t);
            const float hpg = -10.0f * std::log10 (1.0f + std::pow (hp / f, order));
            const float lpg = -10.0f * std::log10 (1.0f + std::pow (f / lp, order));
            const float db = juce::jmax (-30.0f, hpg + lpg);
            const float x = s.getX() + 4.0f + t * (s.getWidth() - 8.0f), y = s.getY() + 10.0f + (-db / 30.0f) * (s.getHeight() - 16.0f);
            if (i == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
        }
        g.setColour (c::ember.withAlpha (0.3f));
        g.strokePath (curve, juce::PathStrokeType (3.5f));
        g.setColour (juce::Colour (0xfff7a56a).interpolatedWith (juce::Colour (0xffffd28a), heat));
        g.strokePath (curve, juce::PathStrokeType (1.4f));
        glass (g, s, 3.0f);
    };

    { // II Litany
        auto b = std::make_unique<Bay> (proc, "LITANY", "Console EQ", "II", oxblood, eqIn);
        const char* bands[] = { "high", "presence", "body", "low" };
        const int gains[] = { eqHg, eqPg, eqBg, eqLg }, freqs[] = { eqHf, eqPf, eqBf, eqLf };
        const juce::Colour caps[] = { ember, gold, bone, blood };
        for (int i = 0; i < 4; ++i)
        {
            const int y = 74 + i * 84;
            b->engraved (bands[i], y);
            b->knob (gains[i], "GAIN", 32, 40, y + 19, 64, caps[i]);
            b->knob (freqs[i], "FREQ", 32, W - 40, y + 19, 64, caps[i]);
        }
        b->option (eqShape, 0, "Bell", { 24, 432, 46, 20 });
        b->option (eqShape, 1, "Shelf", { 76, 432, 46, 20 });
        place (std::move (b), 1);
    }
    Bay* hush = nullptr;
    { // III Hush
        auto b = std::make_unique<Bay> (proc, "HUSH", "De-esser", "III", parch, hsIn);
        b->knob (hsFreq, "FREQ", 50, mid, 76, 120, bone);
        b->knob (hsAmt, "AMOUNT", 50, mid, 160, 120, bone);
        b->engraved ("s cut", 248);
        b->toggle (hsAuto, "Auto", { 20, 432, 50, 20 });
        b->toggle (hsListen, "Listen", { 76, 432, 52, 20 });
        hush = place (std::move (b), 2);
    }
    hush->extra = [this] (juce::Graphics& g)
    {
        // what Hush takes off the top, up to 12 dB, on a green pixel screen
        const juce::Rectangle<float> s (12.0f, 266.0f, 122.0f, 34.0f);
        recess (g, s, 2.0f, juce::Colour (0xff050806), false);
        const int cols = 24, rows = 5;
        const float cw = (s.getWidth() - 10.0f) / (float) cols, ch = 3.0f;
        const int litCols = juce::roundToInt (juce::jlimit (0.0f, 1.0f, hushDb / 12.0f) * (float) cols);
        for (int x = 0; x < cols; ++x)
            for (int y = 0; y < rows; ++y)
            {
                const bool on = x < litCols;
                g.setColour (on ? juce::Colour (0xff6cf0a0) : juce::Colour (0xff0f2318));
                g.fillRect (s.getX() + 5.0f + (float) x * cw, s.getY() + 5.0f + (float) y * (ch + 1.0f), cw - 1.0f, ch);
            }
        g.setFont (sans (8.0f));
        g.setColour (juce::Colour (0xff6cf0a0));
        g.drawText ("CUT " + juce::String (hushDb, 1) + " dB", s.withTrimmedTop (22.0f).reduced (5.0f, 0.0f), juce::Justification::centredRight, false);
        glass (g, s, 2.0f);
    };

    Bay* binding = nullptr;
    { // IV Binding
        auto b = std::make_unique<Bay> (proc, "BINDING", "Compressor", "IV", ivory, cpIn);
        b->add (std::make_unique<Picker> (proc, cpChar, false), { 26, 150, 94, 20 });
        b->knob (cpThr, "THRESHOLD", 50, mid, 174, 120, capDark());
        b->knob (cpRatio, "RATIO", 32, 40, 252, 64, capDark());
        b->knob (cpAtt, "ATTACK", 32, W - 40, 252, 64, capDark());
        b->knob (cpRel, "RELEASE", 32, 40, 314, 64, capDark());
        b->knob (cpMake, "MAKEUP", 32, W - 40, 314, 64, capDark());
        b->toggle (cpAuto, "Auto", { 20, 432, 50, 20 });
        b->toggle (cpSchp, "SC HP", { 76, 432, 52, 20 });
        binding = place (std::move (b), 3);
    }
    binding->extra = [this] (juce::Graphics& g)
    {
        // the needle meter: a bezel, a warm-lit cream face, the scale, the needle and its shadow, glass over it
        const juce::Rectangle<float> bez (8.0f, 72.0f, 130.0f, 73.0f);
        softShadow (g, bez, 3.0f, 2.0f, { 1.0f, 2.0f }, 0.5f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a403a), 0.0f, bez.getY(), juce::Colour (0xff15100e), 0.0f, bez.getBottom(), false));
        g.fillRoundedRectangle (bez, 3.0f);
        const auto f = bez.reduced (4.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffbefcc), f.getCentreX(), f.getBottom() - 6.0f, juce::Colour (0xffcbb685), f.getCentreX(), f.getY() - 20.0f, true));
        g.fillRoundedRectangle (f, 2.0f);
        const juce::Point<float> piv (f.getCentreX(), f.getBottom() + 22.0f);
        const float R = 72.0f;
        {
            juce::Graphics::ScopedSaveState clip (g);
            g.reduceClipRegion (f.toNearestInt());
            juce::Path arc;
            arc.addCentredArc (piv.x, piv.y, R, R, 0.0f, -0.75f, 0.75f, true);
            g.setColour (c::lVal);
            g.strokePath (arc, juce::PathStrokeType (1.2f));
            juce::Path red;
            red.addCentredArc (piv.x, piv.y, R, R, 0.0f, 0.42f, 0.75f, true);
            g.setColour (c::blood);
            g.strokePath (red, juce::PathStrokeType (3.0f));
            g.setFont (serif (7.5f));
            g.setColour (c::lVal);
            const char* marks[] = { "20", "10", "5", "3", "0" };
            for (int i = 0; i < 5; ++i)
            {
                const float a = -0.75f + (float) i * 0.375f;
                g.drawLine (piv.x + std::sin (a) * (R - 3.0f), piv.y - std::cos (a) * (R - 3.0f), piv.x + std::sin (a) * (R + 2.0f), piv.y - std::cos (a) * (R + 2.0f), 1.0f);
                g.drawText (marks[i], juce::Rectangle<float> (16.0f, 9.0f).withCentre ({ piv.x + std::sin (a) * (R + 8.0f), piv.y - std::cos (a) * (R + 8.0f) }), juce::Justification::centred, false);
            }
            g.setFont (sc (8.5f));
            g.setColour (c::lLab);
            g.drawText ("gain reduction", f.withTrimmedTop (f.getHeight() - 14.0f), juce::Justification::centred, false);
            const float a = 0.75f - juce::jlimit (0.0f, 1.0f, grDb / 20.0f) * 1.5f;
            const juce::Point<float> tip (piv.x + std::sin (a) * (R - 4.0f), piv.y - std::cos (a) * (R - 4.0f));
            g.setColour (juce::Colours::black.withAlpha (0.18f));
            g.drawLine (piv.x + 2.5f, piv.y + 1.0f, tip.x + 2.5f, tip.y + 3.0f, 1.6f);
            g.setColour (juce::Colour (0xff1a1210));
            g.drawLine (piv.x, piv.y, tip.x, tip.y, 1.4f);
        }
        glass (g, f, 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawRoundedRectangle (f, 2.0f, 1.0f);
    };

    Bay* brandBay = nullptr;
    { // V Brand
        auto b = std::make_unique<Bay> (proc, "BRAND", "Saturator", "V", brass, brIn);
        for (int i = 0; i < 6; ++i) b->option (brType, i, kSatType[i], { 12 + (i % 2) * 63, 75 + (i / 2) * 23, 59, 20 });
        b->knob (brDrive, "DRIVE", 58, mid, 150, 120, blood, KnobStyle::oxblood);
        b->knob (brTone, "TONE", 34, 40, 250, 64, capDark());
        b->knob (brMix, "MIX", 34, W - 40, 250, 64, capDark());
        b->toggle (brAuto, "Auto Gain", { 30, 432, 86, 20 });
        brandBay = place (std::move (b), 4);
    }
    brandBay->extra = [this] (juce::Graphics& g)
    {
        // the heat: how far Brand moves the sound
        ladder (g, { 14.0f, 372.0f, 118.0f, 7.0f }, 10, juce::jlimit (0.0f, 1.0f, heat * 5.0f), false, true);
        g.setFont (sc (9.0f));
        inlaid (g, "heat", { 12.0f, 384.0f, 60.0f, 14.0f }, juce::Justification::centredLeft, c::lMuted, true);
    };
    Bay* under = nullptr;
    { // VI Undertow
        auto b = std::make_unique<Bay> (proc, "UNDERTOW", "Low End", "VI", bronze, unIn);
        auto& w = b->knob (unWeight, "WEIGHT", 58, mid, 164, 120, copper);
        w.bipolar = true;
        b->knob (unTune, "TUNE", 34, 40, 276, 64, copper);
        b->knob (unRoom, "MAKE ROOM", 34, W - 40, 276, 64, copper);
        under = place (std::move (b), 5);
    }
    under->extra = [this, copper] (juce::Graphics& g)
    {
        // the low end as a curve: what the module does from 20 Hz to 1 kHz right now
        const juce::Rectangle<float> s (9.0f, 74.0f, 128.0f, 80.0f);
        recess (g, s, 3.0f, juce::Colour (0xff090807), false);
        const float tune = proc.getParam (unTune), w = proc.getParam (unWeight) / 100.0f, room = proc.getParam (unRoom) / 100.0f;
        const bool on = proc.getParam (unIn) > 0.5f;
        auto xOf = [&] (float f) { return s.getX() + 5.0f + (std::log10 (f) - std::log10 (20.0f)) / std::log10 (50.0f) * (s.getWidth() - 10.0f); };
        auto yOf = [&] (float db) { return s.getCentreY() - 6.0f - db / 16.0f * (s.getHeight() * 0.5f - 10.0f); };
        g.setColour (juce::Colour (0xff2a221c));
        for (float f : { 50.0f, 100.0f, 200.0f, 500.0f }) g.drawVerticalLine ((int) xOf (f), s.getY() + 3.0f, s.getBottom() - 14.0f);
        g.setColour (juce::Colour (0xff4a3a2c));
        g.drawHorizontalLine ((int) yOf (0.0f), s.getX() + 4.0f, s.getRight() - 4.0f);
        const float shelfDb = on && w < 0.0f ? 3.0f * w + juce::jmin (0.0f, view.underDb) : 0.0f;
        const float liftDb = on && w > 0.0f ? 6.0f * w : 0.0f;
        const float mudDb = on ? -8.0f * room * (0.35f + 0.65f * level) : 0.0f;
        juce::Path curve, fill;
        for (int i = 0; i <= 64; ++i)
        {
            const float t = (float) i / 64.0f, f = 20.0f * std::pow (50.0f, t);
            float db = shelfDb / (1.0f + std::pow (f / (tune * 1.6f), 2.4f));
            const float o1 = std::log2 (f / tune), o2 = std::log2 (f / (tune * 3.5f));
            db += liftDb * std::exp (-o1 * o1 / (2.0f * 0.30f * 0.30f));
            db += mudDb * std::exp (-o2 * o2 / (2.0f * 0.45f * 0.45f));
            const float x = xOf (f), y = yOf (db);
            if (i == 0) { curve.startNewSubPath (x, y); fill.startNewSubPath (x, yOf (0.0f)); }
            else curve.lineTo (x, y);
            fill.lineTo (x, y);
        }
        fill.lineTo (xOf (1000.0f), yOf (0.0f));
        fill.closeSubPath();
        g.setColour (copper.withAlpha (0.22f));
        g.fillPath (fill);
        g.setColour (juce::Colour (0xffe09a5c).withAlpha (0.35f));
        g.strokePath (curve, juce::PathStrokeType (3.5f));
        g.setColour (juce::Colour (0xfff2bb82));
        g.strokePath (curve, juce::PathStrokeType (1.4f));
        g.setFont (serif (8.5f));
        g.setColour (c::muted);
        g.drawText (w < -0.005f ? "tighten" : (w > 0.005f ? "weight" : "flat"), juce::Rectangle<float> (s.getX() + 6.0f, s.getBottom() - 15.0f, 60.0f, 12.0f), juce::Justification::centredLeft, false);
        g.setColour (juce::Colour (0xfff2bb82));
        g.drawText ((view.underDb > 0.05f ? "+" : "") + juce::String (view.underDb, 1) + " dB", juce::Rectangle<float> (s.getRight() - 66.0f, s.getBottom() - 15.0f, 60.0f, 12.0f), juce::Justification::centredRight, false);
        glass (g, s, 3.0f);
        // either side of the Weight knob: which way it pulls
        g.setFont (ital (8.5f));
        inlaid (g, "tighten", { 13.0f, 228.0f, 40.0f, 12.0f }, juce::Justification::centredLeft, c::lLab, true);
        inlaid (g, "weight", { (float) Bay::kW - 53.0f, 228.0f, 40.0f, 12.0f }, juce::Justification::centredRight, c::lLab, true);
        // the low-end ladder: zero in the middle, held back to the left (down to -14 dB), added to the right (up to +6 dB)
        const juce::Rectangle<float> lr (14.0f, 362.0f, 118.0f, 8.0f);
        recess (g, lr.expanded (3.0f), 2.0f, juce::Colour (0xff0b0908), true);
        const int n = 13, zero = 9;
        const float cw = (lr.getWidth() - 2.0f * (float) (n - 1)) / (float) n;
        const float v = view.underDb;
        for (int i = 0; i < n; ++i)
        {
            bool lit = i == zero;
            if (i < zero) lit = v <= -0.5f - (float) (zero - 1 - i) * (13.5f / 8.0f);
            if (i > zero) lit = v >= 0.5f + (float) (i - zero - 1) * 2.0f;
            const juce::Colour col = i < zero ? juce::Colour (0xff8fb0c0) : (i == zero ? c::fg : c::ember);
            const auto cr = juce::Rectangle<float> (lr.getX() + (float) i * (cw + 2.0f), lr.getY(), cw, lr.getHeight());
            if (lit && i != zero) { g.setColour (col.withAlpha (0.25f)); g.fillRoundedRectangle (cr.expanded (1.5f), 1.5f); }
            g.setColour (lit ? col : col.withAlpha (0.12f));
            g.fillRoundedRectangle (cr, 1.0f);
        }
        g.setFont (sc (8.5f));
        inlaid (g, "held", { 12.0f, 374.0f, 40.0f, 12.0f }, juce::Justification::centredLeft, c::muted, false);
        inlaid (g, "added", { (float) Bay::kW - 52.0f, 374.0f, 40.0f, 12.0f }, juce::Justification::centredRight, c::muted, false);
    };
    Bay* apse = nullptr;
    { // VII Apse (in the Side Chapel)
        auto b = std::make_unique<Bay> (proc, "APSE", "Reverb", "VII", violet, rvIn);
        b->tag = "chapel";
        b->add (std::make_unique<Picker> (proc, rvRoom, false), { 18, 190, 110, 20 });
        b->knob (rvSize, "SIZE", 34, 40, 216, 64, capDark());
        b->knob (rvDecay, "DECAY", 34, W - 40, 216, 64, capDark());
        b->knob (rvPre, "PRE", 34, 40, 282, 64, capDark());
        b->knob (rvMix, "MIX", 34, W - 40, 282, 64, capDark());
        b->toggle (rvDuck, "Duck", { 20, 432, 50, 20 });
        b->toggle (rvFreeze, "Freeze", { 76, 432, 52, 20 });
        apse = place (std::move (b), 6);
    }
    apse->extra = [this] (juce::Graphics& g)
    {
        // an arched window: the tail, longer with Decay, taller as the room rings
        const juce::Rectangle<float> w (10.0f, 76.0f, 126.0f, 106.0f);
        juce::Path arch;
        arch.startNewSubPath (w.getX(), w.getBottom());
        arch.lineTo (w.getX(), w.getY() + 50.0f);
        arch.quadraticTo (w.getX(), w.getY(), w.getCentreX(), w.getY());
        arch.quadraticTo (w.getRight(), w.getY(), w.getRight(), w.getY() + 50.0f);
        arch.lineTo (w.getRight(), w.getBottom());
        arch.closeSubPath();
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.strokePath (arch, juce::PathStrokeType (5.0f), juce::AffineTransform::translation (0.8f, 1.5f));
        g.setGradientFill (juce::ColourGradient (c::glow, 0.0f, w.getY(), c::well, 0.0f, w.getBottom(), false));
        g.fillPath (arch);
        {
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (arch);
            const float decay = proc.getParam (rvDecay);
            const float rings = juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (ring + 1.0e-6f) + 54.0f) / 42.0f);
            const int n = 16;
            const float bw = (w.getWidth() - 16.0f) / (float) n;
            for (int i = 0; i < n; ++i)
            {
                const float t = (float) i / (float) n * 3.0f;
                const float h = std::exp (-t / juce::jmax (0.2f, decay)) * (0.1f + 0.8f * rings) * (w.getHeight() - 10.0f);
                g.setColour ((i % 4 == 0 ? c::gold : c::blood).withAlpha (0.8f));
                g.fillRect (w.getX() + 8.0f + (float) i * bw, w.getBottom() - 5.0f - h, bw - 2.0f, h);
            }
            glass (g, w, 0.0f);
        }
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe6c88e), w.getX(), w.getY(), juce::Colour (0xff7a5e30), w.getRight(), w.getBottom(), false));
        g.strokePath (arch, juce::PathStrokeType (3.0f));
    };

    Bay* measure = nullptr;
    { // VIII Measure
        auto b = std::make_unique<Bay> (proc, "MEASURE", "Loudness", "VIII", soot, lmIn);
        b->engraved ("target", 168);
        for (int i = 0; i < 4; ++i) b->option (lmTarget, i, kTarget[i], { 10 + i * 32, 188, 30, 20 });
        b->knob (lmGain, "GAIN", 44, 40, 214, 64, ember);
        b->knob (lmCeil, "CEILING", 44, W - 40, 214, 64, ember);
        b->knob (lmRel, "RELEASE", 32, 40, 292, 64, capDark());
        b->knob (lmLook, "LOOK", 32, W - 40, 292, 64, capDark());
        b->toggle (lmTp, "True Peak", { 30, 432, 86, 20 });
        measure = place (std::move (b), 7);
    }
    measure->extra = [this] (juce::Graphics& g)
    {
        const juce::Rectangle<float> s (8.0f, 74.0f, 130.0f, 86.0f);
        recess (g, s, 3.0f, juce::Colour (0xff0a0808), false);
        // faint scan lines, as on an old screen
        g.setColour (juce::Colours::white.withAlpha (0.018f));
        for (float y = s.getY() + 2.0f; y < s.getBottom() - 2.0f; y += 2.0f) g.drawHorizontalLine ((int) y, s.getX() + 2.0f, s.getRight() - 2.0f);
        const float target = view.target;
        auto toY = [&] (float db) { return s.getY() + 6.0f + (1.0f - dbToBar (db)) * 52.0f; };
        const float bw = (s.getWidth() - 10.0f) / (float) history.size();
        for (size_t i = 0; i < history.size(); ++i)
        {
            const float y = toY (history[i]);
            g.setColour (juce::Colour (0x40ffb340));
            g.fillRect (s.getX() + 4.5f + (float) i * bw, y - 1.0f, bw, s.getY() + 59.0f - y);
            g.setColour (juce::Colour (0xffffb340));
            g.fillRect (s.getX() + 5.0f + (float) i * bw, y, bw - 1.0f, s.getY() + 58.0f - y);
        }
        g.setColour (c::gold);
        const float ty = toY (target);
        for (float x = s.getX() + 5.0f; x < s.getRight() - 5.0f; x += 6.0f) g.drawLine (x, ty, x + 3.0f, ty, 1.0f);
        g.setColour (c::muted);
        g.setFont (sc (9.0f));
        g.drawText ("short term", juce::Rectangle<float> (s.getX() + 5.0f, s.getBottom() - 22.0f, 60.0f, 18.0f), juce::Justification::centredLeft, false);
        g.setFont (serif (14.0f));
        const juce::String lv = levelDb > -70.0f ? juce::String (levelDb, 1) : juce::String ("-inf");
        g.setColour (juce::Colour (0x59ffb340));
        g.drawText (lv, (int) s.getRight() - 79, (int) s.getBottom() - 24, 46, 20, juce::Justification::centredRight, false);
        g.setColour (juce::Colour (0xffffd08a));
        g.drawText (lv, (int) s.getRight() - 80, (int) s.getBottom() - 24, 46, 20, juce::Justification::centredRight, false);
        g.setColour (c::muted);
        g.setFont (serif (8.0f));
        g.drawText ("LUFS", (int) s.getRight() - 30, (int) s.getBottom() - 21, 22, 16, juce::Justification::centredLeft, false);
        glass (g, s, 3.0f);
        // the limiter: what it takes off, up to 6 dB
        ladder (g, { 14.0f, 368.0f, 118.0f, 7.0f }, 10, juce::jlimit (0.0f, 1.0f, limDb / 6.0f), false, true);
        g.setFont (sc (9.0f));
        inlaid (g, "LIMIT", { 12.0f, 380.0f, 60.0f, 14.0f }, juce::Justification::centredLeft, c::lMuted, true);
        g.setFont (serif (9.5f));
        inlaid (g, juce::String (limDb, 1) + " dB", { 12.0f, 380.0f, 122.0f, 14.0f }, juce::Justification::centredRight, c::lVal, true);
    };
}

juce::String Window::presetLine() const
{
    const int i = proc.getPresetIndex();
    const juce::String name = i >= 0 ? proc.presetName (i) : juce::String ("No preset");
    return roman (i + 1) + " / " + roman (proc.numPresets()) + "    " + name + (proc.presetIsEdited() ? " *" : "");
}

void Window::presetMenu()
{
    juce::PopupMenu m;
    const int cur = proc.getPresetIndex();
    for (int i = 0; i < proc.numPresets(); ++i) m.addItem (i + 1, proc.presetName (i), true, i == cur);
    m.setLookAndFeel (&look);
    juce::Component::SafePointer<Window> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (presetArea)), [safe] (int r)
    {
        if (safe != nullptr && r > 0) safe->proc.applyPreset (r - 1);
    });
}

void Window::timerCallback()
{
    if (proc.copyView (view))
    {
        const float pk = juce::jmax (view.peak[0], view.peak[1]);
        level += 0.25f * (juce::jlimit (0.0f, 1.0f, pk) - level);
        levelDb = view.lufs;
        hushDb = juce::jmax (0.0f, view.hushDb);
        limDb = juce::jmax (0.0f, view.limDb);
        heat += 0.3f * (view.brandHeat - heat);
        ring += 0.25f * (view.apseLevel - ring);
        grDb += (view.grDb > grDb ? 0.5f : 0.15f) * (view.grDb - grDb);   // the needle's own weight
    }
    histAcc += 1.0f / 30.0f;
    if (histAcc >= 0.1f)
    {
        histAcc = 0.0f;
        std::rotate (history.begin(), history.begin() + 1, history.end());
        history.back() = levelDb;
    }
    for (auto* k : keys) k->refresh();
    for (auto& b : bays) b->refresh();
    if (proc.getPresetIndex() != lastPreset || proc.presetIsEdited() != lastEdited)
    {
        lastPreset = proc.getPresetIndex(); lastEdited = proc.presetIsEdited();
        repaint (presetArea);
    }
    // only the moving parts: Veil's lamp and curve, Hush's ladder, Binding's needle, Brand's heat, Undertow's curve and ladder,
    // Apse's window, Measure's screen and limiter, the footer readouts
    bays[0]->repaint (100, 300, 30, 30);
    bays[0]->repaint (8, 366, Bay::kW - 16, 62);
    bays[3]->repaint (6, 70, Bay::kW - 12, 80);
    bays[5]->repaint (6, 70, Bay::kW - 12, 88);
    bays[5]->repaint (6, 356, Bay::kW - 12, 34);
    bays[7]->repaint (6, 70, Bay::kW - 12, 94);
    bays[7]->repaint (6, 362, Bay::kW - 12, 36);
    bays[2]->repaint (8, 266, Bay::kW - 16, 36);
    bays[4]->repaint (8, 366, Bay::kW - 16, 34);
    bays[6]->repaint (6, 72, Bay::kW - 12, 114);
    repaint (900, 624, 364, 36);
    repaint (800, 626, 96, 32);
}

void Window::makeTextures (float scale)
{
    texScale = scale;
    backTex  = makeMaterial (kW, kH, scale * 0.5f, Mat::paint, juce::Colour (0xff1a1214), juce::Colour (0xff0c0809), 31);
    headTex  = makeMaterial (1248, 56, scale, Mat::brushedH, juce::Colour (0xff2c2426), juce::Colour (0xff151012), 37);
    cheekTex = makeWood (26, 540, scale, 41);
    railTex  = makeMaterial (1196, 20, scale, Mat::brushedH, juce::Colour (0xff6a625a), juce::Colour (0xff2c2723), 43);
}

void Window::paint (juce::Graphics& g)
{
    const float scale = physScale (g);
    if (std::abs (scale - texScale) > 0.01f) makeTextures (scale);
    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);

    // the wall behind: dark, lit a little from above
    g.drawImage (backTex, getLocalBounds().toFloat());
    g.setGradientFill (juce::ColourGradient (c::glow.withAlpha (0.55f), (float) kW * 0.5f, -80.0f, juce::Colours::transparentBlack, (float) kW * 0.5f, (float) kH * 0.7f, true));
    g.fillAll();

    // header: a brushed panel standing out of the wall
    const juce::Rectangle<float> hdr (16.0f, 14.0f, 1248.0f, 56.0f);
    softShadow (g, hdr, 3.0f, 6.0f, { 0.0f, 5.0f }, 0.9f);
    {
        juce::Graphics::ScopedSaveState s (g);
        juce::Path p; p.addRoundedRectangle (hdr, 3.0f);
        g.reduceClipRegion (p);
        g.drawImage (headTex, hdr);
    }
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawLine (hdr.getX() + 3.0f, hdr.getY() + 0.8f, hdr.getRight() - 3.0f, hdr.getY() + 0.8f, 1.2f);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRoundedRectangle (hdr, 3.0f, 0.8f);
    for (float sx : { 24.0f, 1256.0f }) { screw (g, sx, 24.0f, false, 0.6f); screw (g, sx, 60.0f, false, 1.9f); }
    g.setFont (cinzel (21.0f));
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawText ("SANCTUM", 38, 19, 180, 28, juce::Justification::centredLeft, false);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff0d29a), 0.0f, 20.0f, juce::Colour (0xffa8854c), 0.0f, 44.0f, false));
    g.drawText ("SANCTUM", 38, 18, 180, 28, juce::Justification::centredLeft, false);
    g.setFont (ital (11.0f));
    inlaid (g, "the lunchbox", { 40.0f, 45.0f, 160.0f, 16.0f }, juce::Justification::centredLeft, c::muted, false);

    // the chain preset: a lit display behind glass
    const auto pa = presetArea.toFloat().withTrimmedLeft (24.0f).withTrimmedRight (24.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0c0807), 0.0f, pa.getY(), juce::Colour (0xff3a302c), 0.0f, pa.getBottom(), false));
    g.fillRoundedRectangle (pa.expanded (3.0f), 4.0f);
    recess (g, pa, 3.0f, juce::Colour (0xff140a07), false);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0x40d9622e), pa.getCentreX(), pa.getCentreY(), juce::Colour (0x00000000), pa.getX(), pa.getY(), true));
    g.fillRoundedRectangle (pa.reduced (1.0f), 3.0f);
    g.setFont (sc (14.0f));
    g.setColour (c::emberHi.withAlpha (0.35f));
    g.drawText (presetLine(), pa.withHeight (24.0f).translated (0.0f, 2.0f).expanded (1.0f, 0.0f), juce::Justification::centred, true);
    g.setColour (juce::Colour (0xfff7d2aa));
    g.drawText (presetLine(), pa.withHeight (24.0f).translated (0.0f, 2.0f), juce::Justification::centred, true);
    g.setColour (c::muted);
    g.setFont (serif (8.5f));
    g.drawText ("VEIL . LITANY . HUSH . BINDING . BRAND . UNDERTOW . APSE . MEASURE", pa.withTrimmedTop (24.0f), juce::Justification::centred, true);
    glass (g, pa, 3.0f);

    // the case: walnut cheeks, brushed rails, the deep well behind the bays
    softShadow (g, { 16.0f, 78.0f, 1248.0f, 540.0f }, 3.0f, 8.0f, { 0.0f, 6.0f }, 0.9f);
    auto cheek = [&] (float x)
    {
        const juce::Rectangle<float> r (x, 78.0f, 26.0f, 540.0f);
        juce::Graphics::ScopedSaveState s (g);
        juce::Path p; p.addRoundedRectangle (r, 4.0f);
        g.reduceClipRegion (p);
        g.drawImage (cheekTex, r);
        // round the wood: light on the left face, falling away to the right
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
    cheek (16.0f);
    cheek (1238.0f);
    const juce::Rectangle<float> well (42.0f, 98.0f, 1196.0f, 500.0f);
    g.setColour (juce::Colour (0xff050404));
    g.fillRect (well);
    // the top rail casts its shadow into the well
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.9f), 0.0f, well.getY(), juce::Colours::transparentBlack, 0.0f, well.getY() + 14.0f, false));
    g.fillRect (well.withHeight (14.0f));
    // the bays stand off the back: a shadow down and to the right of each
    for (int i = 0; i < 8; ++i)
        softShadow (g, { 42.0f + (float) i * 150.0f, 98.0f, (float) Bay::kW, (float) Bay::kH }, 2.5f, 3.0f, { 2.0f, 3.0f }, 0.9f);

    auto rail = [&] (float y, const juce::String& text)
    {
        const juce::Rectangle<float> r (42.0f, y, 1196.0f, 20.0f);
        g.drawImage (railTex, r);
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawLine (r.getX(), r.getY() + 0.6f, r.getRight(), r.getY() + 0.6f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawLine (r.getX(), r.getBottom() - 0.6f, r.getRight(), r.getBottom() - 0.6f, 1.2f);
        // the threaded holes along the rail, one each side of every bay
        for (int i = 0; i < 8; ++i)
            for (float hx : { 12.0f, (float) Bay::kW - 12.0f })
            {
                const float cx = 42.0f + (float) i * 150.0f + hx, cy = r.getCentreY();
                if (std::abs (cx - r.getCentreX()) < 210.0f) continue;   // the engraving runs there
                g.setColour (juce::Colours::black.withAlpha (0.75f));
                g.fillEllipse (cx - 2.6f, cy - 2.6f, 5.2f, 5.2f);
                g.setColour (juce::Colours::white.withAlpha (0.25f));
                g.drawEllipse (cx - 2.6f, cy - 2.0f, 5.2f, 5.2f, 0.5f);
            }
        g.setFont (sc (10.5f));
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.drawText (text, r.translated (0.0f, 1.0f), juce::Justification::centred, false);
        g.setColour (c::gold);
        g.drawText (text, r, juce::Justification::centred, false);
    };
    rail (78.0f, "s a n c t u m   .   e i g h t   b a y   l u n c h b o x");
    rail (598.0f, "left to right   .   the side chapel runs beside the chain");

    // footer: the Side Chapel, MATCH, the latency, the 7.1 out meter, on panels standing off the wall
    const juce::Rectangle<float> ft (16.0f, 626.0f, 880.0f, 32.0f);
    softShadow (g, ft, 3.0f, 3.0f, { 0.0f, 2.0f }, 0.6f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff261d1f), 0.0f, ft.getY(), juce::Colour (0xff140f10), 0.0f, ft.getBottom(), false));
    g.fillRoundedRectangle (ft, 3.0f);
    g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawLine (ft.getX() + 3.0f, ft.getY() + 0.6f, ft.getRight() - 3.0f, ft.getY() + 0.6f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.7f)); g.drawRoundedRectangle (ft, 3.0f, 0.8f);
    g.setFont (sc (13.0f));
    inlaid (g, "The Side Chapel", { 28.0f, 626.0f, 130.0f, 32.0f }, juce::Justification::centredLeft, c::gold, false);
    g.setFont (serif (10.0f));
    inlaid (g, "parallel: after III HUSH, through VII APSE, back before VIII MEASURE", { 164.0f, 626.0f, 520.0f, 32.0f }, juce::Justification::centredLeft, c::muted, false);
    const juce::String matchTxt = proc.getParam (pMatch) > 0.5f ? "match " + juce::String (view.matchDb, 1) + " dB" : juce::String ("match off");
    inlaid (g, matchTxt, { 806.0f, 628.0f, 84.0f, 14.0f }, juce::Justification::centredRight, c::muted, false);
    inlaid (g, "latency " + juce::String (view.latencyMs, 1) + " ms", { 806.0f, 642.0f, 84.0f, 14.0f }, juce::Justification::centredRight, c::muted, false);

    const juce::Rectangle<float> mt (904.0f, 626.0f, 360.0f, 32.0f);
    softShadow (g, mt, 3.0f, 3.0f, { 0.0f, 2.0f }, 0.6f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff261d1f), 0.0f, mt.getY(), juce::Colour (0xff140f10), 0.0f, mt.getBottom(), false));
    g.fillRoundedRectangle (mt, 3.0f);
    g.setColour (juce::Colours::black.withAlpha (0.7f)); g.drawRoundedRectangle (mt, 3.0f, 0.8f);
    g.setFont (sc (10.0f));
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
    g.setFont (serif (10.0f));
    inlaid (g, view.peakDb > -70.0f ? juce::String (view.peakDb, 1) + " dBTP" : juce::String ("-inf dBTP"), { 1166.0f, 626.0f, 90.0f, 32.0f }, juce::Justification::centredRight, c::fg, false);

    grimoire::credit (g, juce::Rectangle<float> (16.0f, 666.0f, 1248.0f, 18.0f), c::muted, juce::Justification::centred);
}
