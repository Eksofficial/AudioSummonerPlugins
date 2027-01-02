#pragma once

// The grimoire skin, shared by the Rite windows (SkRite.h, SkRite2.h). Opt-in: a plugin calls summoner_grimoire(<Name>) in its
// plugin.cmake, which defines SK_GRIMOIRE and links the two fonts; every other plugin is drawn as before. docs/design-system/grimoire-skin.md.
//
//   - nearly flat slate (dark), or parchment (light, the kit's light-mode switch). Screens stay dark in both.
//   - panels and keys with cut corners and a fine gold line, hollow diamonds on the long rules
//   - Cormorant Garamond (SIL OFL, Common/Fonts/OFL-CormorantGaramond.txt)
//
// Everything here is drawing only. The controls, their places and what they do are the plugin's own.

#include "SkUI.h"
#include "SkLight.h"
#include <GrimoireSkinFonts.h>
#include <map>
#include <tuple>

namespace sk::gm
{
    struct Theme { juce::uint32 bg, panel, card, well, track, ink, dim, gold, ember, emberHi, fill, fillInk; };
    inline const Theme kDark  { 0xff1f2028, 0xff171a21, 0xff21252d, 0xff101318, 0xff4c4d52, 0xffe8dcbc, 0xffa9a08c, 0xffbf9f5f, 0xffc23b2b, 0xffe8683f, 0xffe0d4b4, 0xff1f2028 };
   #ifdef SK_GRIMOIRE_SLEEK
    // Opt-in (SK_GRIMOIRE_SLEEK): matte soft panels, pills and round marks in place of the cut corners and diamonds; the light look is soft grey.
    inline const Theme kLight { 0xffdddde1, 0xffe9e9ec, 0xffe4e4e8, 0xff101012, 0xffc4c4ca, 0xff232327, 0xff6c6c74, 0xff9a9aa2, 0xffb01f38, 0xffd02c46, 0xff34343a, 0xfff4f4f6 };
   #else
    inline const Theme kLight { 0xffeae0c8, 0xfff8f2e3, 0xffefe5cc, 0xff1d2129, 0xffb4a685, 0xff2b2018, 0xff66553f, 0xff946f2b, 0xffc0491a, 0xffc0491a, 0xff33271f, 0xfff8f2e3 };
   #endif
    // what a screen draws with in the light look: the dark theme on slate
    inline const Theme kSlate { 0xff1d2129, 0xff1d2129, 0xff262b35, 0xff101318, 0xff4c4d52, 0xffe8dcbc, 0xffa9a08c, 0xffbf9f5f, 0xffc23b2b, 0xffe8683f, 0xffe0d4b4, 0xff1f2028 };

    inline bool day() { return sk::lightmode::on(); }
   #ifdef SK_GRIMOIRE_KEEP
    // Dark keeps the plugin's own colours (sk::rite::keepPalette sets them); Light is the parchment, as everywhere.
    inline Theme& ownDark() { static Theme t = kDark; return t; }
    inline const Theme& theme() { return day() ? kLight : ownDark(); }
    inline const Theme& screenTheme() { return day() ? kSlate : ownDark(); }
   #else
    inline const Theme& theme() { return day() ? kLight : kDark; }
    inline const Theme& screenTheme() { return day() ? kSlate : kDark; }
   #endif
    inline juce::Colour col (juce::uint32 argb, float alpha = 1.0f) { return juce::Colour (argb).withMultipliedAlpha (alpha); }
    inline juce::Colour gold (float alpha = 1.0f) { return col (theme().gold, alpha); }
    inline juce::Colour ink (float alpha = 1.0f) { return col (theme().ink, alpha); }
    inline juce::Colour dim (float alpha = 1.0f) { return col (theme().dim, alpha); }

    inline float luminance (juce::Colour c)
    {
        auto f = [] (float x) { return x <= 0.03928f ? x / 12.92f : std::pow ((x + 0.055f) / 1.055f, 2.4f); };
        return 0.2126f * f (c.getFloatRed()) + 0.7152f * f (c.getFloatGreen()) + 0.0722f * f (c.getFloatBlue());
    }
    // a plugin's accent is a shade deeper on paper (the dark screens keep the pale one)
    inline juce::Colour deeper (juce::Colour c) { while (luminance (c) > 0.22f) c = c.darker (0.06f); return c; }

    //==========================================================================
    // Faces and kept pictures live here and go when JUCE shuts down (as function statics they would be released while Windows
    // unloads the plugin, under its loader lock).
    struct Kept : juce::DeletedAtShutdown
    {
        juce::Typeface::Ptr book, italic;
        std::map<std::tuple<int, int, int, int, int>, juce::Image> grounds;
        static inline Kept* one = nullptr;
        static Kept& get() { if (one == nullptr) one = new Kept(); return *one; }
        ~Kept() override { one = nullptr; }
    };
    inline juce::Font book (float px)
    {
        auto& f = Kept::get().book;
        if (f == nullptr) f = juce::Typeface::createSystemTypefaceFor (GrimoireSkinFonts::CormorantGaramondSemiBold_ttf, (size_t) GrimoireSkinFonts::CormorantGaramondSemiBold_ttfSize);
        return juce::Font (juce::FontOptions (f).withPointHeight (px));
    }
    inline juce::Font italic (float px)
    {
        auto& f = Kept::get().italic;
        if (f == nullptr) f = juce::Typeface::createSystemTypefaceFor (GrimoireSkinFonts::CormorantGaramondMediumItalic_ttf, (size_t) GrimoireSkinFonts::CormorantGaramondMediumItalic_ttfSize);
        return juce::Font (juce::FontOptions (f).withPointHeight (px));
    }

    //==========================================================================
    inline juce::Path cut (juce::Rectangle<float> r, float c)
    {
        c = juce::jmax (0.0f, juce::jmin (c, r.getHeight() * 0.5f, r.getWidth() * 0.5f));
        juce::Path p;
       #ifdef SK_GRIMOIRE_SLEEK
        p.addRoundedRectangle (r, juce::jmin (c * 1.8f, r.getHeight() * 0.5f, r.getWidth() * 0.5f)); return p;
       #endif
        p.startNewSubPath (r.getX() + c, r.getY()); p.lineTo (r.getRight() - c, r.getY()); p.lineTo (r.getRight(), r.getY() + c);
        p.lineTo (r.getRight(), r.getBottom() - c); p.lineTo (r.getRight() - c, r.getBottom()); p.lineTo (r.getX() + c, r.getBottom());
        p.lineTo (r.getX(), r.getBottom() - c); p.lineTo (r.getX(), r.getY() + c); p.closeSubPath();
        return p;
    }
    inline juce::Path diamondPath (juce::Point<float> c, float r)
    {
        juce::Path p;
       #ifdef SK_GRIMOIRE_SLEEK
        p.addEllipse (c.x - r * 0.75f, c.y - r * 0.75f, r * 1.5f, r * 1.5f); return p;
       #endif
        p.addQuadrilateral (c.x, c.y - r, c.x + r, c.y, c.x, c.y + r, c.x - r, c.y); return p;
    }
    inline void diamond (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour fill) { g.setColour (fill); g.fillPath (diamondPath (c, r)); }
    inline void hollowDiamond (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour line, juce::Colour ground)
    {
        const auto p = diamondPath (c, r);
        g.setColour (ground); g.fillPath (p);
        g.setColour (line); g.strokePath (p, juce::PathStrokeType (1.0f));
        g.fillPath (diamondPath (c, r * 0.3f));
    }
    // a fine gold line that fades out at both ends, with a hollow diamond in the middle
    inline void rule (juce::Graphics& g, float x0, float x1, float y, float alpha = 0.6f, float r = 3.6f)
    {
        const float mid = (x0 + x1) * 0.5f, gap = r > 0.0f ? r + 3.0f : 0.0f;
        g.setGradientFill (juce::ColourGradient (gold (0.0f), x0, y, gold (alpha), x0 + (mid - x0) * 0.6f, y, false));
        g.fillRect (juce::Rectangle<float> (x0, y - 0.5f, mid - gap - x0, 1.0f));
        g.setGradientFill (juce::ColourGradient (gold (0.0f), x1, y, gold (alpha), x1 - (x1 - mid) * 0.6f, y, false));
        g.fillRect (juce::Rectangle<float> (mid + gap, y - 0.5f, x1 - mid - gap, 1.0f));
        if (r > 0.0f) hollowDiamond (g, { mid, y }, r, gold (juce::jmin (1.0f, alpha + 0.2f)), col (theme().bg, 0.0f));
    }

    // a panel: cut corners, a soft shadow, a gold line and a fainter one inside; lit, the inner line takes the accent
    inline void panel (juce::Graphics& g, juce::Rectangle<float> r, float c, juce::Colour fill, float line = 0.62f, float inner = 0.2f,
                       juce::Colour lit = {}, bool shadow = true)
    {
       #ifdef SK_GRIMOIRE_SLEEK
        {
            juce::ignoreUnused (inner);
            if (shadow) { g.setColour (juce::Colours::black.withAlpha (day() ? 0.10f : 0.40f)); g.fillPath (cut (r.translated (0.0f, 3.0f).expanded (1.0f), c + 1.0f)); }
            g.setGradientFill (juce::ColourGradient (fill.brighter (0.05f), r.getX(), r.getY(), fill.darker (0.08f), r.getX(), r.getBottom(), false)); g.fillPath (cut (r, c));
            g.setColour ((day() ? juce::Colours::white : juce::Colours::white.withAlpha (0.07f)).withMultipliedAlpha (line + 0.4f)); g.strokePath (cut (r.reduced (0.5f), c), juce::PathStrokeType (1.0f));
            if (! lit.isTransparent()) { g.setColour (lit.withAlpha (0.85f)); g.strokePath (cut (r.reduced (1.5f), c), juce::PathStrokeType (1.2f)); }
            return;
        }
       #endif
        if (shadow)
        {
            g.setColour (juce::Colours::black.withAlpha (day() ? 0.05f : 0.12f)); g.fillPath (cut (r.expanded (2.5f).translated (0.0f, 2.5f), c + 2.0f));
            g.setColour (juce::Colours::black.withAlpha (day() ? 0.08f : 0.18f)); g.fillPath (cut (r.expanded (1.0f).translated (0.0f, 2.0f), c + 1.0f));
        }
        g.setColour (fill); g.fillPath (cut (r, c));
        if (inner > 0.0f) { g.setColour (gold (inner)); g.strokePath (cut (r.reduced (3.5f), c - 1.5f), juce::PathStrokeType (0.8f)); }
        g.setColour (gold (line)); g.strokePath (cut (r.reduced (0.5f), c), juce::PathStrokeType (1.0f));
        if (! lit.isTransparent()) { g.setColour (lit.withAlpha (0.85f)); g.strokePath (cut (r.reduced (2.2f), c - 1.0f), juce::PathStrokeType (1.3f)); }
    }
   #ifdef SK_GRIMOIRE_SLEEK
    // a quiet matte knob: a ring of small marks, a soft cap, one white line. Angles run clockwise from the top.
    inline void softKnob (juce::Graphics& g, juce::Point<float> c, float r, float from, float to, float angle, float alpha = 1.0f, int marks = 15)
    {
        auto at = [c] (float d, float a) { return juce::Point<float> (c.x + std::sin (a) * d, c.y - std::cos (a) * d); };
        g.setColour (col (theme().dim, 0.55f * alpha));
        for (int i = 0; i < marks; ++i) { const float a = from + (to - from) * (float) i / (float) (marks - 1); g.drawLine ({ at (r + 5.0f, a), at (r + 8.5f, a) }, 1.0f); }
        for (float k : { 7.0f, 4.0f, 2.0f }) { g.setColour (juce::Colours::black.withAlpha ((day() ? 0.05f : 0.16f) * alpha)); g.fillEllipse (c.x - r - k * 0.5f, c.y - r - k * 0.5f + 3.0f, r * 2.0f + k, r * 2.0f + k); }
        const auto face = col (theme().card);
        g.setGradientFill (juce::ColourGradient (face.brighter (day() ? 0.3f : 0.16f).withMultipliedAlpha (alpha), c.x, c.y - r, face.darker (day() ? 0.08f : 0.35f).withMultipliedAlpha (alpha), c.x, c.y + r, false));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        g.setColour (juce::Colours::black.withAlpha ((day() ? 0.12f : 0.5f) * alpha)); g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.2f);
        g.setColour (juce::Colours::white.withAlpha ((day() ? 0.6f : 0.07f) * alpha)); g.drawEllipse (c.x - r * 0.78f, c.y - r * 0.78f, r * 1.56f, r * 1.56f, 1.0f);
        g.setColour (col (theme().ink, alpha)); g.drawLine ({ at (r - juce::jmax (6.0f, r * 0.28f), angle), at (r - 2.0f, angle) }, 2.0f);
    }
   #endif

    // a key (button, segment, tab): raised, cut corners; chosen, a solid fill with the words in fillInk
    inline juce::Colour keyInk (bool chosen) { return col (chosen ? theme().fillInk : theme().ink); }
    inline void key (juce::Graphics& g, juce::Rectangle<float> r, bool chosen, bool over = false, bool down = false, float alpha = 1.0f)
    {
        const auto& t = theme();
        const float c = juce::jmin (7.0f, r.getHeight() * 0.28f, r.getWidth() * 0.16f);
       #ifdef SK_GRIMOIRE_SLEEK
        {
            g.setColour (juce::Colours::black.withAlpha ((day() ? 0.14f : 0.45f) * alpha)); g.fillPath (cut (r.translated (0.0f, down ? 0.8f : 2.2f), c));
            auto base = col (chosen ? t.fill : t.card); if (over && ! chosen) base = base.brighter (0.07f);
            g.setGradientFill (juce::ColourGradient (base.brighter (0.06f).withMultipliedAlpha (alpha), r.getX(), r.getY(), base.darker (0.10f).withMultipliedAlpha (alpha), r.getX(), r.getBottom(), false));
            g.fillPath (cut (r, c));
            g.setColour ((chosen ? col (t.emberHi, 0.75f) : juce::Colours::white.withAlpha (day() ? 0.8f : over ? 0.16f : 0.08f)).withMultipliedAlpha (alpha)); g.strokePath (cut (r.reduced (0.5f), c), juce::PathStrokeType (1.0f));
            return;
        }
       #endif
        g.setColour (juce::Colours::black.withAlpha ((day() ? 0.10f : 0.22f) * alpha)); g.fillPath (cut (r.translated (0.0f, down ? 0.6f : 1.8f), c));
        auto fill = col (chosen ? t.fill : t.card);
        if (over && ! chosen) fill = day() ? col (t.panel) : fill.brighter (0.08f);
        g.setColour (fill.withMultipliedAlpha (alpha)); g.fillPath (cut (r, c));
        g.setColour (gold ((over ? 0.95f : 0.6f) * alpha)); g.strokePath (cut (r.reduced (0.5f), c), juce::PathStrokeType (1.0f));
        if (chosen) { g.setColour (col (t.fillInk, 0.28f * alpha)); g.strokePath (cut (r.reduced (3.0f), c - 1.0f), juce::PathStrokeType (0.8f)); }
    }

    // a key with its word, and a small line over the word when there is one
    inline void tab (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& word, bool chosen, bool over, const juce::String& small = {})
    {
        const auto q = r.withTrimmedBottom (1.5f);
        key (g, q, chosen, over);
        auto t = q.reduced (4.0f, 0.0f);
        if (small.isNotEmpty())
        {
            g.setColour (keyInk (chosen).withAlpha (0.7f));
            g.setFont (book (9.0f).withExtraKerningFactor (0.1f));
            g.drawText (small, t.removeFromTop (q.getHeight() * 0.44f).translated (0.0f, 1.5f), juce::Justification::centred, false);
        }
        g.setColour (keyInk (chosen));
        g.setFont (book (13.5f));
        g.drawFittedText (word, t.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }

    // the same with a picture at the left (picture (g, area, ink, second colour)); the small line sits clear of the key's edge
    template <class Picture>
    inline void tab (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& word, bool chosen, bool over, const juce::String& small, juce::Colour accent, Picture&& picture)
    {
        const auto q = r.withTrimmedBottom (1.5f); const auto ink = keyInk (chosen);
        key (g, q, chosen, over);
        picture (g, q.withWidth (q.getHeight()).reduced (2.5f).translated (3.0f, 0.0f), ink, chosen ? ink.withAlpha (0.6f) : accent);
        auto t = q.withTrimmedLeft (q.getHeight() + 3.0f).withTrimmedRight (4.0f);
        if (small.isNotEmpty())
        {
            g.setColour (ink.withAlpha (0.7f)); g.setFont (book (8.0f).withExtraKerningFactor (0.1f));
            g.drawText (small, t.withHeight (9.0f).translated (0.0f, 3.0f), juce::Justification::centredLeft, false);
            t = t.withTrimmedTop (10.0f).withTrimmedBottom (1.0f);
        }
        g.setColour (ink); g.setFont (book (small.isNotEmpty() ? 12.5f : 13.5f));
        g.drawFittedText (word, t.toNearestInt(), small.isNotEmpty() ? juce::Justification::centredLeft : juce::Justification::centred, 1, 0.7f);
    }

    //==========================================================================
    // A thrown blot of ink: a ragged round, long points and drops. The same for the same seed.
    // topReach below 1 shortens the points and drops that fly upwards, so a big blot stays clear of the header above it.
    inline void inkBlot (juce::Graphics& g, juce::Point<float> c, float rad, juce::Colour k, int seed, float topReach = 1.0f)
    {
        juce::Random rnd (seed);
        const float tau = juce::MathConstants<float>::twoPi;
        juce::Path p;
        for (int i = 0; i < 140; ++i)
        {
            const float a = tau * (float) i / 140.0f, rr = rad * (0.88f + 0.1f * rnd.nextFloat());
            const juce::Point<float> v (c.x + rr * std::sin (a), c.y - rr * std::cos (a));
            if (i == 0) p.startNewSubPath (v); else p.lineTo (v);
        }
        p.closeSubPath();
        for (int i = 0; i < 22; ++i)   // the points
        {
            const float a = tau * ((float) i + rnd.nextFloat() * 0.8f) / 22.0f, w = 0.05f + 0.06f * rnd.nextFloat(), len0 = rad * (1.04f + 0.42f * rnd.nextFloat() * rnd.nextFloat());
            const float len = rad + (len0 - rad) * (1.0f - (1.0f - topReach) * juce::jmax (0.0f, std::cos (a)));
            auto at = [&] (float rr, float aa) { return juce::Point<float> (c.x + rr * std::sin (aa), c.y - rr * std::cos (aa)); };
            juce::Path s; s.startNewSubPath (at (rad * 0.82f, a - w * 1.6f)); s.quadraticTo (at (rad * 0.98f, a - w * 0.25f), at (len, a));
            s.quadraticTo (at (rad * 0.98f, a + w * 0.25f), at (rad * 0.82f, a + w * 1.6f)); s.closeSubPath();
            p.addPath (s);
        }
        g.setColour (k); g.fillPath (p);
        for (int i = 0; i < 90; ++i)   // the drops
        {
            const float a = tau * rnd.nextFloat(), rr0 = rad * (0.96f + 0.42f * rnd.nextFloat() * rnd.nextFloat()), big = rnd.nextFloat();
            const float rr = rr0 > rad ? rad + (rr0 - rad) * (1.0f - (1.0f - topReach) * juce::jmax (0.0f, std::cos (a))) : rr0;
            const float d = 0.8f + (big > 0.94f ? rad * 0.07f : rad * 0.022f) * rnd.nextFloat();
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ c.x + rr * std::sin (a), c.y - rr * std::cos (a) }));
        }
    }
    inline juce::Colour blotColour() { return juce::Colour (day() ? 0xff141116 : 0xff08070a).withAlpha (day() ? 0.97f : 0.93f); }

    // the window's ground: flat slate with a faint trace of smoke, or parchment
    inline void paintGround (juce::Graphics& g, float w, float h)
    {
        const auto& t = theme();
        g.fillAll (col (t.bg));
        auto cloud = [&] (juce::Colour c, float x, float y, float r, float squash)
        {
            juce::Graphics::ScopedSaveState s (g);
            g.addTransform (juce::AffineTransform::scale (1.0f, squash, x, y));
            g.setGradientFill (juce::ColourGradient (c, x, y, c.withAlpha (0.0f), x + r, y, true));
            g.fillEllipse (x - r, y - r, r * 2.0f, r * 2.0f);
        };
       #ifdef SK_GRIMOIRE_KEEP
        if (! day())
        {
            // the plugin's own ground: a soft rise of its accent in the middle, the edges a little darker
            cloud (juce::Colour (t.ember).withAlpha (0.07f), w * 0.5f, h * 0.52f, w * 0.72f, 1.0f);
            juce::ColourGradient edge (juce::Colours::transparentBlack, w * 0.5f, h * 0.5f, juce::Colours::black.withAlpha (0.20f), 0.0f, 0.0f, true);
            edge.addColour (0.6, juce::Colours::transparentBlack);
            g.setGradientFill (edge); g.fillRect (0.0f, 0.0f, w, h);
            return;
        }
       #endif
        if (! day())
        {
            // nearly flat slate: a trace of violet and of wine, and the edges a little darker
            cloud (juce::Colour (0xff423e58).withAlpha (0.16f), w * 0.5f, h * 0.55f, w * 0.75f, 1.0f);
            cloud (juce::Colour (0xff4a2c38).withAlpha (0.08f), w * 0.85f, h * 0.10f, w * 0.55f, 0.8f);
            juce::ColourGradient edge (juce::Colours::transparentBlack, w * 0.5f, h * 0.5f, juce::Colours::black.withAlpha (0.20f), 0.0f, 0.0f, true);
            edge.addColour (0.6, juce::Colours::transparentBlack);
            g.setGradientFill (edge); g.fillRect (0.0f, 0.0f, w, h);
        }
        else
        {
            cloud (juce::Colour (0xfff6efd9).withAlpha (0.85f), w * 0.5f, h * 0.62f, w * 0.62f, 0.9f);
            cloud (juce::Colour (0xffb39a70).withAlpha (0.34f), 0.0f, 0.0f, w * 0.75f, 1.0f);
            cloud (juce::Colour (0xffb39a70).withAlpha (0.30f), w, h, w * 0.75f, 1.0f);
            cloud (juce::Colour (0xffb39a70).withAlpha (0.20f), 0.0f, h * 0.78f, w * 0.45f, 0.8f);
            cloud (juce::Colour (0xffc9b48c).withAlpha (0.24f), w, h * 0.22f, w * 0.40f, 1.2f);
            g.setTiledImageFill (skc::parchGrain(), 0, 0, 0.55f); g.fillRect (0.0f, 0.0f, w, h);
        }
    }

    // The ground and whatever stands still on it (`still`), drawn once at the size on screen and kept. `kind` tells two windows apart.
    inline void ground (juce::Graphics& g, int w, int h, int kind, const std::function<void (juce::Graphics&)>& still)
    {
        const float z = juce::jlimit (0.5f, 6.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        auto& made = Kept::get().grounds;
        const auto k = std::make_tuple (w, h, juce::roundToInt (z * 1000.0f), day() ? 1 : 0, kind);
        auto i = made.find (k);
        if (i == made.end())
        {
            if (made.size() > 6) made.clear();
            juce::Image m (juce::Image::ARGB, juce::jmax (1, juce::roundToInt ((float) w * z)), juce::jmax (1, juce::roundToInt ((float) h * z)), true);
            {
                juce::Graphics q (m);
                q.addTransform (juce::AffineTransform::scale (z));
                paintGround (q, (float) w, (float) h);
                if (still) still (q);
            }
            i = made.emplace (k, std::move (m)).first;
        }
        g.drawImageTransformed (i->second, juce::AffineTransform::scale (1.0f / z));
    }

    //==========================================================================
    // the mark beside the title: a gold diamond, a ring, and the plugin's own picture in it
    inline void markFrame (juce::Graphics& g, juce::Point<float> c, float half)
    {
        g.setColour (day() ? col (theme().panel) : col (theme().panel, 0.7f)); g.fillPath (diamondPath (c, half));
        g.setColour (gold (0.95f)); g.strokePath (diamondPath (c, half), juce::PathStrokeType (1.4f));
        g.setColour (gold (0.35f)); g.strokePath (diamondPath (c, half - 3.0f), juce::PathStrokeType (0.8f));
        for (float dy : { -half, half }) diamond (g, { c.x, c.y + dy }, 2.4f, gold());
        g.setColour (ink (0.85f)); g.drawEllipse (c.x - half * 0.52f, c.y - half * 0.52f, half * 1.04f, half * 1.04f, 1.1f);
    }
    // the header every window has: the mark, the name and a line under it
    inline void header (juce::Graphics& g, const juce::String& title, const juce::String& sub,
                        const std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)>& mark, juce::Colour accent, float room)
    {
        const juce::Point<float> c (37.0f, 30.0f);
        markFrame (g, c, 19.0f);
        if (mark) mark (g, juce::Rectangle<float> (16.0f, 16.0f).withCentre (c), accent);
        g.setColour (ink());
        auto f = book (27.0f);
        for (float px = 27.0f; px > 14.0f && juce::GlyphArrangement::getStringWidth (f, title) > room; px -= 0.5f) f = book (px);
        g.setFont (f);
        g.drawText (title, juce::Rectangle<float> (65.0f, 7.0f, room + 4.0f, 32.0f), juce::Justification::centredLeft, false);
        g.setColour (dim());
        g.setFont (italic (10.5f));
        g.drawFittedText (sub, juce::Rectangle<float> (65.0f, 38.0f, room + 6.0f, 13.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
    }
    // the credit at the foot (a link to the website, Brand.h) and what stands at its right
    inline void footer (juce::Graphics& g, float w, float y, const juce::String& right)
    {
        const auto text = juce::String ("Made by Audio Summoner, with the help of AI  |  ") + brand::versionLabel();
        g.setColour (dim (0.95f));
        g.setFont (italic (10.5f));
        const auto r = juce::Rectangle<float> (18.0f, y - 8.0f, w - 36.0f, 16.0f);
        g.drawText (text, r, juce::Justification::centredLeft, false);
        brand::mark (brand::credit, r.withWidth (juce::GlyphArrangement::getStringWidth (italic (10.5f), text) + 6.0f));
        g.drawText (right, r, juce::Justification::centredRight, false);
    }
    inline juce::String layout (int channels) { return channels == 1 ? "Mono" : channels == 6 ? "5.1" : channels == 8 ? "7.1" : channels == 2 ? "Stereo" : juce::String (channels) + " channels"; }
    // the window's status words, without the long gaps between their parts
    inline juce::String tidy (juce::String s)
    {
        const juce::String dot = juce::String::charToString ((juce::juce_wchar) 0xb7);
        return s.replace ("   .   ", "  " + dot + "  ").replace (" . ", " " + dot + " ");
    }
}
