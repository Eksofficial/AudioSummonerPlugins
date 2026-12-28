#pragma once

// Audio Summoner "Grimoire" UI style, shared by every plugin.
//
// Mirrors audiosummoner.com: soot and bone with ember accents, engraved
// IM Fell English display type, Spectral body text, hairline rules with a
// four-point star ornament, and summoning-circle knobs.
//
// The chosen style (Classic or Grimoire) is a user preference stored in
// "Audio Summoner/AudioSummoner.settings", shared by all the plugins, so a
// choice made in one plugin becomes the default for the others.

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_data_structures/juce_data_structures.h>
#include "Brand.h"
#include "SkText.h"
#include <cmath>
#include <functional>

// Plugins may set GRIMOIRE_DEFAULT_STYLE=1 to open in Grimoire when the user
// has not picked a style yet (an explicit choice is always respected).
#ifndef GRIMOIRE_DEFAULT_STYLE
 #define GRIMOIRE_DEFAULT_STYLE 0
#endif
// GRIMOIRE_SWITCH: a kit plugin whose window is a Grimoire / fab window (Atlas) keeps the standalones' Dark | Light switch instead of the kit's
// single Grimoire style, and opens in Dark.
#ifdef GRIMOIRE_SWITCH
 #undef GRIMOIRE_DEFAULT_STYLE
 #define GRIMOIRE_DEFAULT_STYLE 0
#endif

#ifdef SK_GRIMOIRE_FONTS
 #include <GrimoireSkinFonts.h>   // Cormorant Garamond in place of the house faces (opt-in: summoner_grimoire_hand / _keep)
#endif

#ifdef SK_GRIMOIRE_R2
 #include "SummonerKit/SkLight.h"
#endif

#if __has_include (<GrimoireFonts.h>)
 #include <GrimoireFonts.h>
 #define GRIMOIRE_HAS_FONTS 1
#else
 #define GRIMOIRE_HAS_FONTS 0
#endif

namespace grimoire
{
    //==========================================================================
    // Palette (the website's CSS variables)
    namespace col
    {
        // (not const since 2026-11-27: the standalones' second style, Slate, swaps them; see applyPalette)
        inline juce::Colour bg       { 0xff120d0f };
        inline juce::Colour bg2      { 0xff1a1316 };
        inline juce::Colour glow     { 0xff2b1915 };
        inline juce::Colour line     { 0xff3a2a26 };
        inline juce::Colour lineSoft { 0xff2a1f1d };
        inline juce::Colour fg       { 0xffe8dfcd };
        inline juce::Colour muted    { 0xffa8977c };
        inline juce::Colour ember    { 0xffd9622e };
        inline juce::Colour emberHi  { 0xfff08a52 };
        inline juce::Colour ink      { 0xff1a0e08 };
        inline juce::Colour bone     { 0xffc9a46a };   // second accent (old gold)
        inline juce::Colour blood    { 0xffa8463c };   // third accent
    }

    //==========================================================================
    // Style preference
    // `classic` (the old Classic style, graphite and navy) is now Slate: the Grimoire drawing in the soft skin's charcoal panels with the same ember accent.
    // The value 0 and the saved setting are unchanged; the old Classic drawing is no longer used by any plugin.
    enum class Style { classic = 0, grimoire = 1 };

    // The palette of each style (the website's Grimoire, or Slate: cool charcoal, like the kit plugins' soft skin).
    inline void applyPalette (Style s)
    {
        if (s == Style::classic)
        {
            // Dark (was Slate): charcoal with a little of the Grimoire's soot and bone in it (2026-12-21: it was cool blue-grey)
            col::bg = juce::Colour (0xff161316); col::bg2 = juce::Colour (0xff211c1e); col::glow = juce::Colour (0xff2a2321);
            col::line = juce::Colour (0xff3d3532); col::lineSoft = juce::Colour (0xff2e2826);
            col::fg = juce::Colour (0xffe9e4da); col::muted = juce::Colour (0xff9d9588); col::ink = juce::Colour (0xff15130f);
           #ifdef GRIMOIRE_LIGHT
            col::ember = juce::Colour (0xffd9622e); col::emberHi = juce::Colour (0xfff08a52);   // back from the light skin's darker accents
            col::bone = juce::Colour (0xffc9a46a); col::blood = juce::Colour (0xffa8463c);
           #endif
        }
       #ifdef GRIMOIRE_LIGHT
        else
        {
            // Opt-in light skin (a plugin defines GRIMOIRE_LIGHT): parchment and dark ink, with the accents darkened so they read on a light ground.
            col::bg = juce::Colour (0xfff2ebda); col::bg2 = juce::Colour (0xfffbf7ec); col::glow = juce::Colour (0xffe6d9ba);
            col::line = juce::Colour (0xffa89770); col::lineSoft = juce::Colour (0xffd9ccae);
            col::fg = juce::Colour (0xff2b2018); col::muted = juce::Colour (0xff66553f); col::ink = juce::Colour (0xfffdf6e6);
            col::ember = juce::Colour (0xffb04416); col::emberHi = juce::Colour (0xffcc5a22);
            col::bone = juce::Colour (0xff80601f); col::blood = juce::Colour (0xff9a3a30);
           #ifdef SK_GRIMOIRE_STAND
            col::bg = juce::Colour (0xffeae0c8); col::bg2 = juce::Colour (0xfff4edda); col::glow = juce::Colour (0xfff6efd9);
            col::line = juce::Colour (0xffb39a66); col::lineSoft = juce::Colour (0xffd6c8a4);
            col::bone = juce::Colour (0xff946f2b);
           #endif
        }
       #else
        else
        {
            col::bg = juce::Colour (0xff120d0f); col::bg2 = juce::Colour (0xff1a1316); col::glow = juce::Colour (0xff2b1915);
            col::line = juce::Colour (0xff3a2a26); col::lineSoft = juce::Colour (0xff2a1f1d);
            col::fg = juce::Colour (0xffe8dfcd); col::muted = juce::Colour (0xffa8977c); col::ink = juce::Colour (0xff1a0e08);
        }
       #endif
    }

    inline juce::PropertiesFile::Options settingsOptions()
    {
        juce::PropertiesFile::Options o;
        o.applicationName     = "AudioSummoner";
        o.filenameSuffix      = ".settings";
        o.folderName          = "Audio Summoner";
        o.osxLibrarySubFolder = "Application Support";
        o.commonToAllUsers    = false;
        return o;
    }

   #if defined (GRIMOIRE_NO_CLASSIC) && ! defined (GRIMOIRE_SWITCH)
    // The kit's plugins (everything except the standalones) have no Classic style: always Grimoire, nothing read or saved.
    inline Style& currentRef()
    {
        static Style s = Style::grimoire;
        return s;
    }
   #else
   #ifdef GRIMOIRE_LIGHT
    // The light skin shares the kit's setting (AudioSummoner/light-mode.txt, `light=1`), so one choice covers every plugin that has it.
    inline juce::File lightFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AudioSummoner").getChildFile ("light-mode.txt");
    }
   #endif
    inline Style& currentRef()
    {
        static Style s = []
        {
            juce::PropertiesFile f (settingsOptions());
            Style st = f.getIntValue ("uiStyle", GRIMOIRE_DEFAULT_STYLE) == 1 ? Style::grimoire : Style::classic;
           #ifdef GRIMOIRE_LIGHT
            if (lightFile().existsAsFile()) st = lightFile().loadFileAsString().contains ("light=1") ? Style::grimoire : Style::classic;
           #endif
            applyPalette (st);
            return st;
        }();
        return s;
    }
   #endif

    // Disabled / inactive controls: on the light skin they stay readable (about 4:1 instead of 2:1).
    // A cool grey turned warm, keeping its lightness (the Dark skins of the standalones use it on their own hard-coded greys).
    inline juce::Colour warm (juce::Colour c, float amount = 0.75f)
    {
        const float l = (c.getFloatRed() + c.getFloatGreen() + c.getFloatBlue()) / 3.0f;
        const auto w = juce::Colour::fromFloatRGBA (juce::jmin (1.0f, l * 1.06f + 0.01f), l * 0.97f, l * 0.91f, c.getFloatAlpha());
        return c.interpolatedWith (w, amount);
    }

    inline float dimmed (float alpha)
    {
       #ifdef GRIMOIRE_LIGHT
        if (currentRef() != Style::classic) return juce::jmax (alpha, 0.62f);
       #endif
        return alpha;
    }

    // Always true: both styles are drawn by the Grimoire code (Slate only changes the palette and rounds the panels). Kept for the plugins' old branches.
    inline bool on() { (void) currentRef(); return true; }
    inline bool slate() { return currentRef() == Style::classic; }

    // Every open editor of this plugin registers here to restyle on a switch.
    struct Listener
    {
        virtual ~Listener() = default;
        virtual void styleChanged() = 0;
    };

    inline juce::Array<Listener*>& listeners()
    {
        static juce::Array<Listener*> l;
        return l;
    }

    inline void setStyle (Style s)
    {
       #if defined (GRIMOIRE_NO_CLASSIC) && ! defined (GRIMOIRE_SWITCH)
        juce::ignoreUnused (s);
        return;
       #endif
        currentRef() = s;
        applyPalette (s);
        juce::PropertiesFile f (settingsOptions());
        f.setValue ("uiStyle", (int) s);
        f.saveIfNeeded();
       #ifdef GRIMOIRE_LIGHT
        lightFile().getParentDirectory().createDirectory();
        lightFile().replaceWithText (s == Style::grimoire ? "light=1" : "light=0");
       #endif
        for (auto* l : listeners())
            l->styleChanged();
    }

    // RAII registration for an editor
    struct ScopedListener
    {
        explicit ScopedListener (Listener& l) : target (l) { listeners().addIfNotAlreadyThere (&target); }
        ~ScopedListener() { listeners().removeAllInstancesOf (&target); }
        Listener& target;
    };

    //==========================================================================
    // Fonts
    namespace detail
    {
        inline juce::Typeface::Ptr face (const char* data, int size)
        {
            return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
        }
    }

    inline juce::Font fontFrom (const juce::Typeface::Ptr& t, float height, const char* fallback, bool italic = false)
    {
        height *= sk::kTextScale;   // SkText.h: all text is 10% larger
        if (t != nullptr)
            return juce::Font (juce::FontOptions (t).withHeight (height));
        return juce::Font (juce::FontOptions (fallback, height, italic ? juce::Font::italic : juce::Font::plain));
    }

    // Engraved small capitals (headings, labels, buttons)
    inline juce::Font display (float height)
    {
       #ifdef SK_GRIMOIRE_FONTS
        static const auto cg = detail::face (GrimoireSkinFonts::CormorantGaramondSemiBold_ttf, GrimoireSkinFonts::CormorantGaramondSemiBold_ttfSize);
        return fontFrom (cg, height * 1.12f, "Georgia");
       #endif
       #if GRIMOIRE_HAS_FONTS
        static const auto t = detail::face (GrimoireFonts::IMFellEnglishSC_ttf, GrimoireFonts::IMFellEnglishSC_ttfSize);
       #else
        static const juce::Typeface::Ptr t;
       #endif
        return fontFrom (t, height, "Palatino Linotype");
    }

    // Italic captions and hints
    inline juce::Font italic (float height)
    {
       #ifdef SK_GRIMOIRE_FONTS
        static const auto cg = detail::face (GrimoireSkinFonts::CormorantGaramondMediumItalic_ttf, GrimoireSkinFonts::CormorantGaramondMediumItalic_ttfSize);
        return fontFrom (cg, height * 1.12f, "Georgia");
       #endif
       #if GRIMOIRE_HAS_FONTS
        static const auto t = detail::face (GrimoireFonts::IMFellEnglishItalic_ttf, GrimoireFonts::IMFellEnglishItalic_ttfSize);
       #else
        static const juce::Typeface::Ptr t;
       #endif
        return fontFrom (t, height, "Palatino Linotype", true);
    }

    // Body text and numbers
    inline juce::Font body (float height, bool medium = false)
    {
       #ifdef SK_GRIMOIRE_FONTS
        juce::ignoreUnused (medium);
        static const auto cg = detail::face (GrimoireSkinFonts::CormorantGaramondSemiBold_ttf, GrimoireSkinFonts::CormorantGaramondSemiBold_ttfSize);
        return fontFrom (cg, height * 1.04f, "Georgia");
       #endif
       #if GRIMOIRE_HAS_FONTS
        static const auto reg = detail::face (GrimoireFonts::SpectralRegular_ttf, GrimoireFonts::SpectralRegular_ttfSize);
        static const auto med = detail::face (GrimoireFonts::SpectralMedium_ttf, GrimoireFonts::SpectralMedium_ttfSize);
        return fontFrom (medium ? med : reg, height, "Georgia");
       #else
        juce::ignoreUnused (medium);
        return fontFrom (nullptr, height, "Georgia");
       #endif
    }

    //==========================================================================
    // Drawing helpers

    // A box with a corner radius. Under the grimoire look (summoner_grimoire_stand) its corners are cut; pills, dots and thin tracks stay
    // round. Without the look these are fillRoundedRectangle and drawRoundedRectangle.
   #if defined (SK_GRIMOIRE_STAND) || defined (SK_GRIMOIRE_R2)
    #define SK_GRIMOIRE_CUT_BOX 1   // (the standalones, and every window that joined later: summoner_grimoire_cards, _rite, _window)
   #endif
    inline juce::Path boxPath (juce::Rectangle<float> r, float radius)
    {
        juce::Path p;
        const float m = juce::jmin (r.getWidth(), r.getHeight());
       #ifdef SK_GRIMOIRE_CUT_BOX
        if (radius > 0.0f && m >= 10.0f && radius < m * 0.45f)
        {
           #if defined (SK_GRIMOIRE_R2) && ! defined (SK_GRIMOIRE_STAND)
            const float c = juce::jmin (juce::jlimit (3.0f, 10.0f, radius * 1.6f), m * 0.2f);   // (the kit's windows have many small keys and steps: a deep cut turns them into pills)
           #else
            const float c = juce::jmin (juce::jlimit (3.0f, 10.0f, radius * 1.6f), m * 0.3f);
           #endif
            p.startNewSubPath (r.getX() + c, r.getY()); p.lineTo (r.getRight() - c, r.getY()); p.lineTo (r.getRight(), r.getY() + c);
            p.lineTo (r.getRight(), r.getBottom() - c); p.lineTo (r.getRight() - c, r.getBottom()); p.lineTo (r.getX() + c, r.getBottom());
            p.lineTo (r.getX(), r.getBottom() - c); p.lineTo (r.getX(), r.getY() + c); p.closeSubPath();
            return p;
        }
       #else
        juce::ignoreUnused (m);
       #endif
        p.addRoundedRectangle (r, radius);
        return p;
    }
    inline void fillBox (juce::Graphics& g, juce::Rectangle<float> r, float radius)
    {
       #ifdef SK_GRIMOIRE_CUT_BOX
        g.fillPath (boxPath (r, radius));
       #else
        g.fillRoundedRectangle (r, radius);
       #endif
    }
    inline void fillBox (juce::Graphics& g, float x, float y, float w, float h, float radius) { fillBox (g, { x, y, w, h }, radius); }
    inline void drawBox (juce::Graphics& g, juce::Rectangle<float> r, float radius, float thickness = 1.0f)
    {
       #ifdef SK_GRIMOIRE_CUT_BOX
        g.strokePath (boxPath (r, radius), juce::PathStrokeType (thickness));
       #else
        g.drawRoundedRectangle (r, radius, thickness);
       #endif
    }
    inline void drawBox (juce::Graphics& g, float x, float y, float w, float h, float radius, float thickness) { drawBox (g, { x, y, w, h }, radius, thickness); }

   #ifdef GRIMOIRE_LIGHT
    // The light skin's shared parts (docs/design-system/light-skin.md): paper grain, a double rule, raised keys.
    inline bool lightOn() { return currentRef() != Style::classic; }
    inline const juce::Image& paperGrain()
    {
        static const juce::Image img = []
        {
            juce::Image im (juce::Image::ARGB, 192, 192, true);
            juce::Random rnd (7);
            for (int y = 0; y < 192; ++y)
                for (int x = 0; x < 192; ++x)
                {
                    const float n = rnd.nextFloat();
                    if (n < 0.28f)      im.setPixelAt (x, y, juce::Colour (0xff6b5440).withAlpha (0.015f + 0.05f * rnd.nextFloat()));
                    else if (n > 0.93f) im.setPixelAt (x, y, juce::Colours::white.withAlpha (0.10f * rnd.nextFloat()));
                }
            return im;
        }();
        return img;
    }
    // a double rule round the window (call after the content, inside the window bounds)
    inline void lightFrame (juce::Graphics& g, juce::Rectangle<float> r)
    {
       #ifdef SK_GRIMOIRE_STAND
        juce::ignoreUnused (g, r);
        return;   // (the look has no frame round the window)
       #endif
        if (! lightOn()) return;
        g.setColour (col::muted);
        g.drawRect (r.reduced (5.0f), 1.6f);
        g.setColour (col::muted.withAlpha (0.55f));
        g.drawRect (r.reduced (9.0f), 0.8f);
    }
    // a raised key: soft shadow, a cream face, an edge; ember when on
    inline void lightRaised (juce::Graphics& g, juce::Rectangle<float> r, float radius, bool on, bool over, bool down)
    {
        if (down) r = r.translated (0.0f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (down ? 0.05f : 0.12f));
        fillBox (g, r.translated (0.0f, 1.6f), radius);
        const auto top = on ? col::ember.brighter (over ? 0.25f : 0.12f) : col::bg2;
        const auto bot = on ? col::ember.darker (0.12f) : juce::Colour (0xffeee5cf);
        g.setGradientFill (juce::ColourGradient (top, 0.0f, r.getY(), bot, 0.0f, r.getBottom(), false));
        fillBox (g, r, radius);
        g.setColour (on ? col::ember.darker (0.35f) : (over ? col::ember : juce::Colour (0xff8c7a58)));
        drawBox (g, r.reduced (0.5f), radius, 1.0f);
    }
   #endif

    // Soot background with the warm glow at the top, like the site's body.
    inline void background (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (col::bg);
        g.fillRect (r);
        g.setGradientFill (juce::ColourGradient (col::glow.withAlpha (0.95f), r.getCentreX(), r.getY() - r.getHeight() * 0.05f,
                                                 col::glow.withAlpha (0.0f), r.getCentreX() + r.getWidth() * 0.45f, r.getY() - r.getHeight() * 0.05f, true));
        g.fillRect (r.withHeight (r.getHeight() * 0.55f));
       #ifdef GRIMOIRE_LIGHT
        if (lightOn()) { g.setTiledImageFill (paperGrain(), 0, 0, 1.0f); g.fillRect (r); }
       #endif
    }

    // A panel: slightly lifted soot with a hairline border.
    inline void panel (juce::Graphics& g, juce::Rectangle<float> r, float radius = 3.0f)
    {
       #ifdef SK_GRIMOIRE_STAND
        {
            // a cut card with a fine line (gold on parchment, with a fainter second one inside)
            const bool day = ! slate();
            g.setColour (juce::Colours::black.withAlpha (day ? 0.07f : 0.20f)); fillBox (g, r.translated (0.0f, 2.5f).expanded (1.0f), 7.0f);
            g.setColour (col::bg2); fillBox (g, r, 7.0f);
            if (day) { g.setColour (col::bone.withAlpha (0.2f)); drawBox (g, r.reduced (3.5f), 5.5f, 0.8f); }
            g.setColour (day ? col::bone.withAlpha (0.65f) : col::line); drawBox (g, r.reduced (0.5f), 7.0f, 1.0f);
            juce::ignoreUnused (radius);
            return;
        }
       #endif
        if (slate())
        {
            // Slate: a rounded charcoal panel with a soft shadow and a faint lit rim (the kit's soft skin)
            const float rad = juce::jmax (radius, 9.0f);
            for (int i = 3; i >= 1; --i) { g.setColour (juce::Colours::black.withAlpha (0.10f)); g.fillRoundedRectangle (r.expanded ((float) i * 1.2f).translated (0.0f, 1.5f + (float) i), rad + (float) i * 1.2f); }
            g.setGradientFill (juce::ColourGradient (col::bg2.brighter (0.05f), 0.0f, r.getY(), col::bg2.darker (0.06f), 0.0f, r.getBottom(), false));
            g.fillRoundedRectangle (r, rad);
            g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
            return;
        }
        g.setColour (col::bg2);
        g.fillRoundedRectangle (r, radius);
        g.setColour (col::line);
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    }

    // Slate only: over the plugin's flat background, a wash of the accent that deepens from about 40 % down (the kit plugins' gradient). Call right after the background fill.
    inline void backdropWash (juce::Graphics& g, juce::Rectangle<float> r)
    {
        if (! slate()) return;
        const auto t = col::ember.darker (0.7f);
        juce::ColourGradient grad (t.withAlpha (0.0f), 0.0f, r.getY(), t.withAlpha (0.40f), 0.0f, r.getBottom(), false);
        grad.addColour (0.42, t.withAlpha (0.0f));
        g.setGradientFill (grad);
        g.fillRect (r);
    }

    // Four-point star (the site's ✦)
    inline void star (juce::Graphics& g, float cx, float cy, float r, juce::Colour c)
    {
        juce::Path p;
        const float k = r * 0.28f;
        p.startNewSubPath (cx, cy - r);
        p.quadraticTo (cx + k * 0.35f, cy - k * 0.35f, cx + r, cy);
        p.quadraticTo (cx + k * 0.35f, cy + k * 0.35f, cx, cy + r);
        p.quadraticTo (cx - k * 0.35f, cy + k * 0.35f, cx - r, cy);
        p.quadraticTo (cx - k * 0.35f, cy - k * 0.35f, cx, cy - r);
        p.closeSubPath();
        g.setColour (c);
        g.fillPath (p);
    }

    // Hairline that fades in, a star, and fades out (the site's section ornament).
    inline void ornament (juce::Graphics& g, float x0, float x1, float y, juce::Colour starColour = col::ember)
    {
        const float cx = (x0 + x1) * 0.5f;
        g.setGradientFill (juce::ColourGradient (col::line.withAlpha (0.0f), x0, y, col::line, cx - 12.0f, y, false));
        g.fillRect (x0, y, cx - 12.0f - x0, 1.0f);
        g.setGradientFill (juce::ColourGradient (col::line, cx + 12.0f, y, col::line.withAlpha (0.0f), x1, y, false));
        g.fillRect (cx + 12.0f, y, x1 - cx - 12.0f, 1.0f);
        star (g, cx, y + 0.5f, 5.0f, starColour);
    }

    // Section heading: engraved small caps with a rule running to the right.
    inline void heading (juce::Graphics& g, const juce::String& text, float x, float y, float w,
                         juce::Colour accent = col::ember)
    {
        star (g, x + 4.0f, y + 7.0f, 3.5f, accent);
        g.setColour (col::fg);
        g.setFont (display (13.0f));
        g.drawText (text, juce::Rectangle<float> (x + 13.0f, y - 1.0f, w, 16.0f), juce::Justification::centredLeft, false);
        const float tw = juce::GlyphArrangement::getStringWidth (display (13.0f), text);
        const float lx = x + 13.0f + tw + 10.0f;
        if (x + w > lx)
        {
            g.setGradientFill (juce::ColourGradient (col::line, lx, y, col::line.withAlpha (0.0f), x + w, y, false));
            g.fillRect (lx, y + 7.0f, x + w - lx, 1.0f);
        }
    }

    // Summoning-circle knob. 'proportion' 0..1. 'big' adds the faint pentagram.
    inline void sigilKnob (juce::Graphics& g, juce::Point<float> c, float r, float proportion,
                           bool hot, bool big, juce::Colour accent = col::ember)
    {
        constexpr float startA = juce::MathConstants<float>::pi * 1.2f;
        constexpr float endA   = juce::MathConstants<float>::pi * 2.8f;
        const float angle = startA + juce::jlimit (0.0f, 1.0f, proportion) * (endA - startA);
        const float stroke = big ? 2.5f : 2.0f;

        // Outer tick ring (24 ticks, alternating length)
        g.setColour (col::fg.withAlpha (0.22f));
        for (int i = 0; i < 24; ++i)
        {
            const float a = (float) i / 24.0f * juce::MathConstants<float>::twoPi;
            const float r0 = r + 3.0f, r1 = r + ((i % 2) ? 5.5f : 8.0f) * (big ? 1.0f : 0.7f);
            g.drawLine (c.x + r0 * std::sin (a), c.y - r0 * std::cos (a), c.x + r1 * std::sin (a), c.y - r1 * std::cos (a), 1.0f);
        }

        // Track and value arc
        juce::Path track;
        track.addCentredArc (c.x, c.y, r, r, 0.0f, startA, endA, true);
        g.setColour (col::line);
        g.strokePath (track, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (proportion > 0.001f)
        {
            juce::Path val;
            val.addCentredArc (c.x, c.y, r, r, 0.0f, startA, angle, true);
            g.setColour (hot ? accent.brighter (0.25f) : accent);
            g.strokePath (val, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Inner disc with a hairline ring
        const float ir = r - (big ? 9.0f : 6.0f);
        g.setColour (col::bg2);
        g.fillEllipse (c.x - ir, c.y - ir, ir * 2.0f, ir * 2.0f);
        g.setColour (col::fg.withAlpha (0.18f));
        g.drawEllipse (c.x - ir, c.y - ir, ir * 2.0f, ir * 2.0f, 1.0f);

        if (big)
        {
            juce::Path pent;
            for (int i = 0; i <= 5; ++i)
            {
                const float a = (float) ((i * 2) % 5) / 5.0f * juce::MathConstants<float>::twoPi - juce::MathConstants<float>::halfPi;
                const float x = c.x + std::cos (a) * ir * 0.72f, y = c.y + std::sin (a) * ir * 0.72f;
                if (i == 0) pent.startNewSubPath (x, y); else pent.lineTo (x, y);
            }
            g.setColour (accent.withAlpha (0.28f));
            g.strokePath (pent, juce::PathStrokeType (1.0f));
        }

        // Pointer
        g.setColour (hot ? col::emberHi : col::fg);
        g.drawLine (c.x + ir * 0.25f * std::sin (angle), c.y - ir * 0.25f * std::cos (angle),
                    c.x + ir * 0.92f * std::sin (angle), c.y - ir * 0.92f * std::cos (angle), big ? 2.2f : 1.8f);
        g.setColour (accent);
        g.fillEllipse (c.x + (ir + 0.5f) * std::sin (angle) - 2.0f, c.y - (ir + 0.5f) * std::cos (angle) - 2.0f, 4.0f, 4.0f);
    }

    // Site-style button: ember hairline, or filled ember when 'primary'.
    inline void button (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text,
                        bool primary, bool hover, float fontHeight = 13.0f)
    {
       #ifdef GRIMOIRE_LIGHT
        if (lightOn())
        {
            lightRaised (g, r.reduced (1.5f), 5.0f, primary, hover, false);
            g.setColour (primary ? col::ink : col::fg);
            g.setFont (display (fontHeight));
            g.drawFittedText (text, r.toNearestInt(), juce::Justification::centred, 1, 0.8f);
            return;
        }
       #endif
        r = r.reduced (0.5f);
        if (primary)
        {
            g.setColour (hover ? col::emberHi : col::ember);
            fillBox (g, r, 2.0f);
            g.setColour (col::ink);
        }
        else
        {
            if (hover)
            {
                g.setColour (col::ember.withAlpha (0.18f));
                fillBox (g, r, 2.0f);
            }
            g.setColour (col::ember);
            drawBox (g, r, 2.0f, 1.0f);
            g.setColour (col::fg);
        }
        g.setFont (display (fontHeight));
        g.drawFittedText (text, r.toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }

    // Plugin title, engraved, with one word in ember (like "Sounds, summoned").
    inline void title (juce::Graphics& g, const juce::String& first, const juce::String& emberPart,
                       juce::Rectangle<float> r, float height)
    {
        juce::AttributedString s;
        s.setJustification (juce::Justification::centredLeft);
        s.append (first, display (height), col::fg);
        if (emberPart.isNotEmpty())
            s.append (emberPart, display (height), col::ember);
        s.draw (g, r);
    }

    // The maker's credit line shown in every plugin.
    inline void credit (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour classicColour,
                        juce::Justification just = juce::Justification::centredRight)
    {
        const juce::String text = brand::creditText();   // "Made by Audio Summoner, with the help of AI  |  v1.2.3"
        if (on())
        {
           #ifdef GRIMOIRE_LIGHT
            g.setColour (slate() ? col::muted.withAlpha (0.85f) : col::muted);   // full strength on the light skin: it is small text on paper
           #else
            g.setColour (col::muted.withAlpha (0.85f));
           #endif
           #if defined (SK_GRIMOIRE_R2) && ! defined (SK_GRIMOIRE_STAND)
            if (sk::lightmode::on()) g.setColour (juce::Colour (0xff66553f));   // small text on parchment, full strength (docs/design-system/light-skin.md)
           #endif
            g.setFont (italic (13.0f));
        }
        else
        {
            g.setColour (classicColour);
            g.setFont (juce::Font (juce::FontOptions (10.0f)));
        }
        g.drawFittedText (text, r.toNearestInt(), just, 1, 0.8f);

        // the line is a link to the website (a brand::Hook in the editor opens it)
        auto hit = r.withWidth (juce::jmin (r.getWidth(), juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text) + 6.0f));
        if (just.testFlags (juce::Justification::horizontallyCentred)) hit.setCentre (r.getCentreX(), hit.getCentreY());
        else if (just.testFlags (juce::Justification::right)) hit.setX (r.getRight() - hit.getWidth());
        brand::mark (brand::credit, hit.expanded (2.0f));
    }

    //==========================================================================
    // Small two-way switch "Classic | Grimoire" placed in each plugin's header.
    class StyleSwitch : public juce::Component
    {
    public:
        StyleSwitch() { setRepaintsOnMouseActivity (true); setMouseCursor (juce::MouseCursor::PointingHandCursor); }

        // the switch's corner: a pill in Dark, square in Light; the grimoire look cuts both
        static float sw (float pill)
        {
           #ifdef SK_GRIMOIRE_STAND
            juce::ignoreUnused (pill);
            return 3.0f;
           #else
            return slate() ? pill : 2.0f;
           #endif
        }

        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat().reduced (0.5f);
            const bool grim = ! slate();
            const auto left = b.withWidth (b.getWidth() * 0.5f);
            const auto right = b.withTrimmedLeft (b.getWidth() * 0.5f);
            g.setColour (col::line);
            drawBox (g, b, sw (b.getHeight() * 0.5f), 1.0f);
            g.setColour (col::ember);
            fillBox (g, (grim ? right : left).reduced (2.0f), sw ((b.getHeight() - 4.0f) * 0.5f));
            g.setFont (display (12.0f));
            g.setColour (grim ? (isMouseOver() ? col::fg : col::muted) : col::ink);
            g.drawText ("Dark", left, juce::Justification::centred, false);
            g.setColour (grim ? col::ink : (isMouseOver() ? col::fg : col::muted));
           #ifdef GRIMOIRE_LIGHT
            g.drawText ("Light", right, juce::Justification::centred, false);
           #else
            g.drawText ("Grimoire", right, juce::Justification::centred, false);
           #endif
        }

        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! getLocalBounds().contains (e.getPosition()))
                return;
            const bool wantGrim = e.x >= getWidth() / 2;
            if (wantGrim != ! slate())
                setStyle (wantGrim ? Style::grimoire : Style::classic);
        }
    };
}
