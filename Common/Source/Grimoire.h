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
#include <cmath>
#include <functional>

// Plugins may set GRIMOIRE_DEFAULT_STYLE=1 to open in Grimoire when the user
// has not picked a style yet (an explicit choice is always respected).
#ifndef GRIMOIRE_DEFAULT_STYLE
 #define GRIMOIRE_DEFAULT_STYLE 0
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
        inline const juce::Colour bg       { 0xff120d0f };
        inline const juce::Colour bg2      { 0xff1a1316 };
        inline const juce::Colour glow     { 0xff2b1915 };
        inline const juce::Colour line     { 0xff3a2a26 };
        inline const juce::Colour lineSoft { 0xff2a1f1d };
        inline const juce::Colour fg       { 0xffe8dfcd };
        inline const juce::Colour muted    { 0xffa8977c };
        inline const juce::Colour ember    { 0xffd9622e };
        inline const juce::Colour emberHi  { 0xfff08a52 };
        inline const juce::Colour ink      { 0xff1a0e08 };
        inline const juce::Colour bone     { 0xffc9a46a };   // second accent (old gold)
        inline const juce::Colour blood    { 0xffa8463c };   // third accent
        // Stone and bronze (opt-in material, SkStone.h): carved dark stone, aged bronze, restrained amber light.
        inline const juce::Colour stone      { 0xff221c1f };
        inline const juce::Colour stoneHi    { 0xff3b3337 };   // lit stone
        inline const juce::Colour stoneLo    { 0xff0f0b0c };   // stone in shadow, grooves
        inline const juce::Colour bronze     { 0xffb8743f };   // edges, engraved lines
        inline const juce::Colour bronzeHi   { 0xffe0955a };   // lit bronze
        inline const juce::Colour bronzeDeep { 0xff5f3820 };   // bronze in shadow
        inline const juce::Colour amber      { 0xffff9a4a };   // light: glows, the lit part of a groove
    }

    //==========================================================================
    // Style preference
    enum class Style { classic = 0, grimoire = 1 };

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

    inline Style& currentRef()
    {
        static Style s = []
        {
            juce::PropertiesFile f (settingsOptions());
            return f.getIntValue ("uiStyle", GRIMOIRE_DEFAULT_STYLE) == 1 ? Style::grimoire : Style::classic;
        }();
        return s;
    }

    inline bool on() { return currentRef() == Style::grimoire; }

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
        currentRef() = s;
        juce::PropertiesFile f (settingsOptions());
        f.setValue ("uiStyle", (int) s);
        f.saveIfNeeded();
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
        if (t != nullptr)
            return juce::Font (juce::FontOptions (t).withHeight (height));
        return juce::Font (juce::FontOptions (fallback, height, italic ? juce::Font::italic : juce::Font::plain));
    }

    // Engraved small capitals (headings, labels, buttons)
    inline juce::Font display (float height)
    {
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

    // Soot background with the warm glow at the top, like the site's body.
    inline void background (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (col::bg);
        g.fillRect (r);
        g.setGradientFill (juce::ColourGradient (col::glow.withAlpha (0.95f), r.getCentreX(), r.getY() - r.getHeight() * 0.05f,
                                                 col::glow.withAlpha (0.0f), r.getCentreX() + r.getWidth() * 0.45f, r.getY() - r.getHeight() * 0.05f, true));
        g.fillRect (r.withHeight (r.getHeight() * 0.55f));
    }

    // A panel: slightly lifted soot with a hairline border.
    inline void panel (juce::Graphics& g, juce::Rectangle<float> r, float radius = 3.0f)
    {
        g.setColour (col::bg2);
        g.fillRoundedRectangle (r, radius);
        g.setColour (col::line);
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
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
        r = r.reduced (0.5f);
        if (primary)
        {
            g.setColour (hover ? col::emberHi : col::ember);
            g.fillRoundedRectangle (r, 2.0f);
            g.setColour (col::ink);
        }
        else
        {
            if (hover)
            {
                g.setColour (col::ember.withAlpha (0.18f));
                g.fillRoundedRectangle (r, 2.0f);
            }
            g.setColour (col::ember);
            g.drawRoundedRectangle (r, 2.0f, 1.0f);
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
            g.setColour (col::muted.withAlpha (0.85f));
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

        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat().reduced (0.5f);
            const bool grim = on();
            const auto left = b.withWidth (b.getWidth() * 0.5f);
            const auto right = b.withTrimmedLeft (b.getWidth() * 0.5f);

            if (grim)
            {
                g.setColour (col::line);
                g.drawRoundedRectangle (b, 2.0f, 1.0f);
                g.setColour (col::ember);
                g.fillRoundedRectangle (right.reduced (2.0f), 2.0f);
                g.setFont (display (12.0f));
                g.setColour (isMouseOver() ? col::fg : col::muted);
                g.drawText ("Classic", left, juce::Justification::centred, false);
                g.setColour (col::ink);
                g.drawText ("Grimoire", right, juce::Justification::centred, false);
            }
            else
            {
                const juce::Colour edge (0xff3a3d46), dimText (0xff8b909b), on (0xffd5d8de);
                g.setColour (edge);
                g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.0f);
                g.setColour (juce::Colour (0xff2c2f36));
                g.fillRoundedRectangle (left.reduced (2.0f), (b.getHeight() - 4.0f) * 0.5f);
                g.setFont (juce::Font (juce::FontOptions (10.0f)).boldened());
                g.setColour (on);
                g.drawText ("CLASSIC", left, juce::Justification::centred, false);
                g.setColour (isMouseOver() ? juce::Colour (0xfff08a52) : dimText);
                g.drawText ("GRIMOIRE", right, juce::Justification::centred, false);
            }
        }

        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! getLocalBounds().contains (e.getPosition()))
                return;
            const bool wantGrim = e.x >= getWidth() / 2;
            if (wantGrim != on())
                setStyle (wantGrim ? Style::grimoire : Style::classic);
        }
    };
}
