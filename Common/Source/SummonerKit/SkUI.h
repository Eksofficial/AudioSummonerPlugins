#pragma once

// Summoner Kit UI: Warband's war-table editor generalised for the newer
// plugins. Same layout language (map on the left, tabbed slider pages on the
// right, preset bar and bypass up top, footer readout), plus a strip of
// Grimoire sigil knobs for each plugin's headline controls.
//
// Batch II plugins (Castbound, Leviathan, Loot, Lich, Portal) open in the "Codex" frame
// instead (EditorSpec::frame = 1): pages on the left, the map on the right
// with a row of faceted gem knobs under it, square gilt-cornered panels,
// bookmark tabs, diamond slider thumbs and a "Book II" seal by the title.
// The original plugins never set it, so they look exactly as before.

#include "SkLicenseUI.h"
#include "SkHelp.h"
#include "SkSigilUI.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <cstring>
#include "Grimoire.h"
#include "SkMotion.h"
#include "SkParams.h"
#include "SkProcessor.h"

#if __has_include (<SkFonts.h>)
 #include <SkFonts.h>
 #define SK_HAS_CINZEL 1
#else
 #define SK_HAS_CINZEL 0
#endif

//==============================================================================
// Palette. Classic is chosen per plugin; Grimoire is the shared soot / bone /
// ember look. Switched at run time by skc::applyStyle().
namespace skc
{
    struct Palette
    {
        juce::Colour bg, panel, mapBg, border, line, text, dim, brass, steel, rust, tree, spark, alert, menuBg, menuHi;
    };

    inline juce::Colour bg, panel, mapBg, border, line, text, dim, brass, steel, rust;
    inline juce::Colour tree, spark, alert, menuBg, menuHi;

    // Set by Batch II editors: the Codex frame (see the top of this file).
    inline bool codex = false;
    // Set by editors with frame 2: the Book II chassis (modules, jacks and cables, a glass for the map). Implies codex.
    inline bool chassis = false;
    // Set by editors with frame 3: the rack (module rows with knobs, jacks and leylines, a glass for the map). Implies codex.
    inline bool rack = false;

    inline Palette& classic()
    {
        static Palette p { juce::Colour (0xff15120e), juce::Colour (0xff1d1914), juce::Colour (0xff241e15), juce::Colour (0xff3a3124),
                           juce::Colour (0xff4a3f2e), juce::Colour (0xffe6dcc6), juce::Colour (0xff9b8f78), juce::Colour (0xffc8a15a),
                           juce::Colour (0xff8fa7b8), juce::Colour (0xffc47a4a), juce::Colour (0xff4a5634), juce::Colour (0xfffff1c8),
                           juce::Colour (0xffd9773f), juce::Colour (0xff1d1914), juce::Colour (0xff4a3a22) };
        return p;
    }

    // Each plugin's own colour inside the Grimoire style. Ember stays Warband's:
    // the six siblings each get their own accent, second colour and glow.
    struct Accent { juce::Colour accent, accentHi, second, glow; };

    inline Accent& grimoireAccent()
    {
        static Accent a { grimoire::col::ember, grimoire::col::emberHi, grimoire::col::bone, grimoire::col::glow };
        return a;
    }

    inline void applyStyle()
    {
        if (grimoire::on())
        {
            namespace gc = grimoire::col;
            const auto& a = grimoireAccent();
            bg = gc::bg; panel = gc::bg2; border = gc::line;
            mapBg = juce::Colour (0xff170f10).interpolatedWith (a.accent, 0.035f);
            line = juce::Colour (0xff4a3832).interpolatedWith (a.accent, 0.12f); text = gc::fg; dim = gc::muted;
            brass = a.accent; alert = a.accentHi; steel = a.second;
            rust = juce::Colour (0xffc0503f); tree = juce::Colour (0xff4a2e24).interpolatedWith (a.accent, 0.15f);
            spark = juce::Colour (0xfff7e3c0); menuBg = gc::bg2; menuHi = gc::bg2.interpolatedWith (a.accent, 0.3f);
        }
        else
        {
            const auto& p = classic();
            bg = p.bg; panel = p.panel; mapBg = p.mapBg; border = p.border; line = p.line; text = p.text; dim = p.dim;
            brass = p.brass; steel = p.steel; rust = p.rust; tree = p.tree; spark = p.spark; alert = p.alert;
            menuBg = p.menuBg; menuHi = p.menuHi;
        }
    }

    inline juce::Font sans (float height, bool bold = false)
    {
        if (grimoire::on())
            return grimoire::body (height + 2.0f, bold);
        const juce::Font f (juce::FontOptions { height });
        return bold ? f.boldened() : f;
    }

    inline juce::Font title (float height)
    {
        if (grimoire::on())
            return grimoire::display (height * 1.15f);
       #if SK_HAS_CINZEL
        static const juce::Typeface::Ptr face = juce::Typeface::createSystemTypefaceFor (SkFonts::CinzelBold_ttf,
                                                                                        (size_t) SkFonts::CinzelBold_ttfSize);
        if (face != nullptr)
            return juce::Font (juce::FontOptions (face).withHeight (height));
       #endif
        return juce::Font (juce::FontOptions ("Georgia", height, juce::Font::bold));
    }

    // Opt-in text hook: a plugin that sets `translate` (Inferno: the Classic style is Italian, Grimoire
    // English) has its labels, choices, units, headings, tabs, buttons and preset names passed through it
    // each time they are painted, so a style switch changes them at once. Null (the default) = untouched.
    inline juce::String (*translate) (const juce::String&) = nullptr;
    inline juce::String tr (const juce::String& s) { return translate != nullptr ? translate (s) : s; }

    inline juce::String formatValue (const sk::ParamInfo& p, double v)
    {
        if (p.kind == 1) return tr (v > 0.5 ? "On" : "Off");
        if (p.kind == 2) return tr (p.choices[juce::jlimit (0, p.numChoices - 1, (int) std::round (v))]);

        juce::String s (v, p.decimals);
        if (p.signedDisplay && v > 0.04) s = "+" + s;
        if (p.unit[0] == 0) return s;
        if (std::strcmp (p.unit, "cents") == 0) return s + " ct";
        if (std::strcmp (p.unit, "deg") == 0) return s + juce::String (juce::CharPointer_UTF8 ("\xc2\xb0"));
        return s + (p.unit[0] == '%' ? " %" : juce::String (" ") + tr (p.unit));
    }
}

namespace sk::ui
{
    //==========================================================================
    // Each plugin's emblem, drawn beside its title (and usable as an icon).
    enum class Emblem { none, claw, swords, ghost, rune, flame, bolt, dice, comet, tentacle, gem, skull, bell, portal, hat, chest, sword, eye, gate, leaf, stairs, banner, dog, circles };

    inline void drawEmblem (juce::Graphics& g, Emblem e, juce::Rectangle<float> r, juce::Colour c)
    {
        const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight();
        auto P = [&] (float u, float v) { return juce::Point<float> (x + u * w, y + v * h); };
        juce::Path p;
        const juce::PathStrokeType stroke (w * 0.075f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (c);
        switch (e)
        {
            case Emblem::claw:      // three raking claw marks
                for (int i = 0; i < 3; ++i)
                {
                    const float o = (float) i * 0.24f;
                    juce::Path s;
                    s.startNewSubPath (P (0.18f + o, 0.08f));
                    s.quadraticTo (P (0.16f + o, 0.55f), P (0.34f + o, 0.92f));
                    s.quadraticTo (P (0.26f + o, 0.5f), P (0.18f + o, 0.08f));
                    s.closeSubPath();
                    g.fillPath (s);
                }
                return;
            case Emblem::swords:    // crossed swords
                for (int k = 0; k < 2; ++k)
                {
                    const float m = k == 0 ? 1.0f : -1.0f;
                    auto Q = [&] (float u, float v) { return P (0.5f + (u - 0.5f) * m, v); };
                    juce::Path b;
                    b.startNewSubPath (Q (0.12f, 0.08f)); b.lineTo (Q (0.20f, 0.06f)); b.lineTo (Q (0.80f, 0.70f));
                    b.lineTo (Q (0.72f, 0.76f)); b.closeSubPath();
                    g.fillPath (b);
                    g.drawLine (juce::Line<float> (Q (0.60f, 0.82f), Q (0.86f, 0.56f)), w * 0.08f);   // guard
                    g.drawLine (juce::Line<float> (Q (0.78f, 0.74f), Q (0.92f, 0.90f)), w * 0.09f);   // grip
                }
                return;
            case Emblem::ghost:     // a hooded wisp with two hollow eyes
            {
                p.startNewSubPath (P (0.18f, 0.92f));
                p.lineTo (P (0.18f, 0.45f));
                p.cubicTo (P (0.18f, 0.05f), P (0.82f, 0.05f), P (0.82f, 0.45f));
                p.lineTo (P (0.82f, 0.92f));
                p.quadraticTo (P (0.73f, 0.78f), P (0.66f, 0.92f));
                p.quadraticTo (P (0.58f, 0.78f), P (0.50f, 0.92f));
                p.quadraticTo (P (0.42f, 0.78f), P (0.34f, 0.92f));
                p.quadraticTo (P (0.26f, 0.78f), P (0.18f, 0.92f));
                p.closeSubPath();
                p.addEllipse (juce::Rectangle<float> (P (0.32f, 0.36f), P (0.44f, 0.52f)));
                p.addEllipse (juce::Rectangle<float> (P (0.56f, 0.36f), P (0.68f, 0.52f)));
                p.setUsingNonZeroWinding (false);
                g.fillPath (p);
                return;
            }
            case Emblem::rune:      // a spell rune: circle, inverted triangle, staff
            {
                p.addEllipse (r.reduced (w * 0.06f));
                p.startNewSubPath (P (0.22f, 0.30f)); p.lineTo (P (0.78f, 0.30f)); p.lineTo (P (0.50f, 0.80f)); p.closeSubPath();
                p.startNewSubPath (P (0.50f, 0.10f)); p.lineTo (P (0.50f, 0.90f));
                g.strokePath (p, stroke);
                return;
            }
            case Emblem::flame:     // a hearth flame
            {
                p.startNewSubPath (P (0.50f, 0.04f));
                p.cubicTo (P (0.62f, 0.28f), P (0.86f, 0.40f), P (0.82f, 0.66f));
                p.cubicTo (P (0.80f, 0.86f), P (0.64f, 0.96f), P (0.50f, 0.96f));
                p.cubicTo (P (0.36f, 0.96f), P (0.20f, 0.86f), P (0.18f, 0.66f));
                p.cubicTo (P (0.16f, 0.46f), P (0.32f, 0.38f), P (0.36f, 0.20f));
                p.cubicTo (P (0.44f, 0.30f), P (0.42f, 0.42f), P (0.46f, 0.50f));
                p.cubicTo (P (0.54f, 0.36f), P (0.48f, 0.20f), P (0.50f, 0.04f));
                p.closeSubPath();
                juce::Path inner;
                inner.startNewSubPath (P (0.50f, 0.52f));
                inner.cubicTo (P (0.62f, 0.66f), P (0.64f, 0.88f), P (0.50f, 0.90f));
                inner.cubicTo (P (0.36f, 0.88f), P (0.38f, 0.66f), P (0.50f, 0.52f));
                inner.closeSubPath();
                g.fillPath (p);
                g.setColour (c.darker (0.8f));
                g.fillPath (inner);
                return;
            }
            case Emblem::bolt:      // a lightning bolt under a cloud
            {
                p.addEllipse (juce::Rectangle<float> (P (0.10f, 0.14f), P (0.50f, 0.42f)));
                p.addEllipse (juce::Rectangle<float> (P (0.32f, 0.04f), P (0.80f, 0.40f)));
                p.addEllipse (juce::Rectangle<float> (P (0.56f, 0.16f), P (0.92f, 0.42f)));
                g.fillPath (p);
                juce::Path b;
                b.startNewSubPath (P (0.52f, 0.40f)); b.lineTo (P (0.34f, 0.70f)); b.lineTo (P (0.50f, 0.70f));
                b.lineTo (P (0.40f, 0.98f)); b.lineTo (P (0.70f, 0.58f)); b.lineTo (P (0.54f, 0.58f)); b.lineTo (P (0.64f, 0.40f));
                b.closeSubPath();
                g.fillPath (b);
                return;
            }
            case Emblem::dice:      // two tumbling dice
            {
                for (int k = 0; k < 2; ++k)
                {
                    const float ox = k == 0 ? 0.04f : 0.46f, oy = k == 0 ? 0.30f : 0.06f, s = 0.5f;
                    const float rot = k == 0 ? -0.25f : 0.2f;
                    juce::Path d;
                    d.addRoundedRectangle (0.0f, 0.0f, s * w, s * h, w * 0.08f);
                    const auto tr = juce::AffineTransform::rotation (rot, s * w * 0.5f, s * h * 0.5f).translated (x + ox * w, y + oy * h);
                    g.strokePath (d, juce::PathStrokeType (w * 0.06f), tr);
                    const int pips = k == 0 ? 3 : 2;
                    for (int i = 0; i < pips; ++i)
                    {
                        const float u = pips == 3 ? 0.22f + 0.28f * (float) i : 0.3f + 0.4f * (float) i;
                        juce::Point<float> c (u * s * w, u * s * h);
                        c.applyTransform (tr);
                        g.fillEllipse (c.x - w * 0.04f, c.y - w * 0.04f, w * 0.08f, w * 0.08f);
                    }
                }
                return;
            }
            case Emblem::comet:     // a spell flying: an orb with a trailing tail
            {
                g.fillEllipse (juce::Rectangle<float> (P (0.56f, 0.10f), P (0.92f, 0.46f)));
                juce::Path t;
                t.startNewSubPath (P (0.60f, 0.16f));
                t.quadraticTo (P (0.30f, 0.30f), P (0.06f, 0.94f));
                t.quadraticTo (P (0.44f, 0.56f), P (0.86f, 0.42f));
                t.closeSubPath();
                g.setColour (c.withAlpha (0.55f));
                g.fillPath (t);
                g.setColour (c);
                g.drawLine (juce::Line<float> (P (0.50f, 0.28f), P (0.16f, 0.66f)), w * 0.05f);
                return;
            }
            case Emblem::tentacle:  // waves with a tentacle rising out of them
            {
                p.startNewSubPath (P (0.34f, 0.80f));
                p.cubicTo (P (0.30f, 0.50f), P (0.62f, 0.44f), P (0.58f, 0.24f));
                p.cubicTo (P (0.56f, 0.12f), P (0.44f, 0.10f), P (0.42f, 0.20f));
                g.strokePath (p, juce::PathStrokeType (w * 0.11f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                for (int i = 0; i < 2; ++i)
                {
                    juce::Path wv;
                    const float yy = 0.80f + 0.12f * (float) i;
                    wv.startNewSubPath (P (0.04f, yy));
                    for (int k = 0; k < 4; ++k)
                        wv.quadraticTo (P (0.04f + 0.23f * (float) k + 0.115f, yy - 0.08f), P (0.04f + 0.23f * (float) (k + 1), yy));
                    g.strokePath (wv, stroke);
                }
                return;
            }
            case Emblem::gem:       // a cut gem
            {
                p.startNewSubPath (P (0.24f, 0.14f)); p.lineTo (P (0.76f, 0.14f)); p.lineTo (P (0.96f, 0.38f));
                p.lineTo (P (0.50f, 0.94f)); p.lineTo (P (0.04f, 0.38f)); p.closeSubPath();
                g.fillPath (p);
                g.setColour (c.darker (0.9f));
                juce::Path f;
                f.startNewSubPath (P (0.04f, 0.38f)); f.lineTo (P (0.96f, 0.38f));
                f.startNewSubPath (P (0.24f, 0.14f)); f.lineTo (P (0.36f, 0.38f)); f.lineTo (P (0.50f, 0.14f)); f.lineTo (P (0.64f, 0.38f)); f.lineTo (P (0.76f, 0.14f));
                f.startNewSubPath (P (0.36f, 0.38f)); f.lineTo (P (0.50f, 0.94f)); f.lineTo (P (0.64f, 0.38f));
                g.strokePath (f, juce::PathStrokeType (w * 0.035f));
                return;
            }
            case Emblem::skull:     // a skull with hollow eyes
            {
                p.startNewSubPath (P (0.30f, 0.92f));
                p.lineTo (P (0.30f, 0.74f));
                p.cubicTo (P (0.08f, 0.66f), P (0.08f, 0.10f), P (0.50f, 0.08f));
                p.cubicTo (P (0.92f, 0.10f), P (0.92f, 0.66f), P (0.70f, 0.74f));
                p.lineTo (P (0.70f, 0.92f));
                p.closeSubPath();
                p.addEllipse (juce::Rectangle<float> (P (0.24f, 0.36f), P (0.44f, 0.56f)));
                p.addEllipse (juce::Rectangle<float> (P (0.56f, 0.36f), P (0.76f, 0.56f)));
                juce::Path n; n.startNewSubPath (P (0.50f, 0.60f)); n.lineTo (P (0.44f, 0.70f)); n.lineTo (P (0.56f, 0.70f)); n.closeSubPath();
                p.addPath (n);
                for (float u : { 0.40f, 0.50f, 0.60f }) p.addRectangle (juce::Rectangle<float> (P (u - 0.012f, 0.80f), P (u + 0.012f, 0.92f)));
                p.setUsingNonZeroWinding (false);
                g.fillPath (p);
                return;
            }
            case Emblem::bell:      // a temple bell
            {
                p.startNewSubPath (P (0.12f, 0.80f));
                p.cubicTo (P (0.26f, 0.70f), P (0.24f, 0.18f), P (0.50f, 0.16f));
                p.cubicTo (P (0.76f, 0.18f), P (0.74f, 0.70f), P (0.88f, 0.80f));
                p.closeSubPath();
                g.fillPath (p);
                g.fillEllipse (juce::Rectangle<float> (P (0.42f, 0.80f), P (0.58f, 0.94f)));
                g.drawLine (juce::Line<float> (P (0.50f, 0.04f), P (0.50f, 0.16f)), w * 0.08f);
                return;
            }
            case Emblem::portal:    // a swirling gate
            {
                g.drawEllipse (juce::Rectangle<float> (P (0.10f, 0.06f), P (0.90f, 0.94f)), w * 0.075f);
                juce::Path s;
                for (int i = 0; i <= 40; ++i)
                {
                    const float t = (float) i / 40.0f, a = t * 9.0f, rr = 0.34f * (1.0f - t);
                    const auto q = P (0.5f + rr * std::cos (a), 0.5f + rr * 1.1f * std::sin (a));
                    if (i == 0) s.startNewSubPath (q); else s.lineTo (q);
                }
                g.strokePath (s, stroke);
                return;
            }
            case Emblem::hat:       // a gnome's pointed hat
            {
                p.startNewSubPath (P (0.14f, 0.82f));
                p.quadraticTo (P (0.40f, 0.50f), P (0.56f, 0.06f));
                p.quadraticTo (P (0.72f, 0.40f), P (0.86f, 0.82f));
                p.closeSubPath();
                g.fillPath (p);
                g.fillRoundedRectangle (juce::Rectangle<float> (P (0.04f, 0.78f), P (0.96f, 0.94f)), w * 0.04f);
                return;
            }
            case Emblem::chest:     // a treasure chest
            {
                g.fillRect (juce::Rectangle<float> (P (0.08f, 0.44f), P (0.92f, 0.90f)));
                p.startNewSubPath (P (0.08f, 0.40f)); p.quadraticTo (P (0.5f, 0.0f), P (0.92f, 0.40f)); p.closeSubPath();
                g.fillPath (p);
                g.setColour (c.darker (0.9f));
                g.fillRect (juce::Rectangle<float> (P (0.42f, 0.38f), P (0.58f, 0.62f)));
                g.drawLine (juce::Line<float> (P (0.08f, 0.44f), P (0.92f, 0.44f)), w * 0.05f);
                return;
            }
            case Emblem::sword:     // a sword, point up
            {
                p.startNewSubPath (P (0.5f, 0.02f)); p.lineTo (P (0.6f, 0.16f)); p.lineTo (P (0.58f, 0.66f)); p.lineTo (P (0.42f, 0.66f)); p.lineTo (P (0.4f, 0.16f)); p.closeSubPath();
                g.fillPath (p);
                g.fillRect (juce::Rectangle<float> (P (0.22f, 0.66f), P (0.78f, 0.74f)));
                g.fillRect (juce::Rectangle<float> (P (0.45f, 0.74f), P (0.55f, 0.92f)));
                g.fillEllipse (juce::Rectangle<float> (P (0.42f, 0.90f), P (0.58f, 1.0f)));
                return;
            }
            case Emblem::eye:       // two eyes in the dark
            {
                g.fillEllipse (juce::Rectangle<float> (P (0.14f, 0.40f), P (0.42f, 0.58f)));
                g.fillEllipse (juce::Rectangle<float> (P (0.58f, 0.40f), P (0.86f, 0.58f)));
                g.setColour (c.darker (0.9f));
                g.fillEllipse (juce::Rectangle<float> (P (0.24f, 0.43f), P (0.32f, 0.55f)));
                g.fillEllipse (juce::Rectangle<float> (P (0.68f, 0.43f), P (0.76f, 0.55f)));
                return;
            }
            case Emblem::gate:      // a portcullis under an arch
            {
                p.startNewSubPath (P (0.12f, 0.95f)); p.lineTo (P (0.12f, 0.42f)); p.quadraticTo (P (0.5f, -0.02f), P (0.88f, 0.42f)); p.lineTo (P (0.88f, 0.95f));
                g.strokePath (p, stroke);
                for (float u : { 0.3f, 0.5f, 0.7f })
                    g.drawLine (juce::Line<float> (P (u, 0.22f), P (u, 0.78f)), w * 0.06f);
                for (float v : { 0.42f, 0.62f })
                    g.drawLine (juce::Line<float> (P (0.16f, v), P (0.84f, v)), w * 0.05f);
                for (float u : { 0.3f, 0.5f, 0.7f })
                    g.fillRect (juce::Rectangle<float> (P (u - 0.03f, 0.78f), P (u + 0.03f, 0.86f)));
                return;
            }
            case Emblem::banner:    // a war banner on its pole (Legion)
            {
                g.fillRect (juce::Rectangle<float> (P (0.20f, 0.06f), P (0.27f, 0.98f)));
                g.fillEllipse (juce::Rectangle<float> (P (0.17f, 0.0f), P (0.30f, 0.10f)));
                p.startNewSubPath (P (0.27f, 0.12f));
                p.quadraticTo (P (0.55f, 0.06f), P (0.88f, 0.14f));
                p.lineTo (P (0.88f, 0.56f));
                p.lineTo (P (0.70f, 0.46f));
                p.lineTo (P (0.52f, 0.60f));
                p.quadraticTo (P (0.40f, 0.52f), P (0.27f, 0.56f));
                p.closeSubPath();
                g.fillPath (p);
                return;
            }
            case Emblem::stairs:    // steps going down into the dark
            {
                g.drawRect (juce::Rectangle<float> (P (0.08f, 0.08f), P (0.92f, 0.92f)), w * 0.06f);
                for (int i = 0; i < 4; ++i)
                {
                    const float u = 0.14f + 0.18f * (float) i;
                    g.fillRect (juce::Rectangle<float> (P (u, 0.22f + 0.17f * (float) i), P (0.86f, 0.30f + 0.17f * (float) i)));
                }
                return;
            }
            case Emblem::leaf:      // a leaf on its twig
            {
                p.startNewSubPath (P (0.50f, 0.06f));
                p.cubicTo (P (0.86f, 0.24f), P (0.88f, 0.64f), P (0.50f, 0.84f));
                p.cubicTo (P (0.12f, 0.64f), P (0.14f, 0.24f), P (0.50f, 0.06f));
                p.closeSubPath();
                g.fillPath (p);
                g.setColour (c.darker (0.9f));
                g.drawLine (juce::Line<float> (P (0.50f, 0.16f), P (0.50f, 0.82f)), w * 0.06f);
                for (int i = 0; i < 3; ++i)
                {
                    const float v = 0.34f + 0.15f * (float) i;
                    g.drawLine (juce::Line<float> (P (0.50f, v + 0.08f), P (0.31f, v - 0.02f)), w * 0.04f);
                    g.drawLine (juce::Line<float> (P (0.50f, v + 0.08f), P (0.69f, v - 0.02f)), w * 0.04f);
                }
                g.setColour (c);
                g.drawLine (juce::Line<float> (P (0.50f, 0.82f), P (0.44f, 0.97f)), w * 0.07f);
                return;
            }
            case Emblem::dog:       // a long dog: head, floppy ear, a long back, stubby legs, a wagging tail
            {
                g.fillRect (juce::Rectangle<float> (P (0.24f, 0.38f), P (0.88f, 0.56f)));
                p.startNewSubPath (P (0.04f, 0.44f));
                p.lineTo (P (0.12f, 0.30f)); p.lineTo (P (0.30f, 0.26f)); p.lineTo (P (0.36f, 0.56f)); p.lineTo (P (0.12f, 0.58f));
                p.closeSubPath();
                g.fillPath (p);
                for (float u : { 0.28f, 0.40f, 0.70f, 0.82f })
                    g.fillRect (juce::Rectangle<float> (P (u, 0.54f), P (u + 0.07f, 0.80f)));
                g.drawLine (juce::Line<float> (P (0.88f, 0.42f), P (0.97f, 0.22f)), w * 0.06f);
                g.setColour (c.darker (0.9f));
                g.fillRect (juce::Rectangle<float> (P (0.27f, 0.32f), P (0.35f, 0.54f)));
                g.fillRect (juce::Rectangle<float> (P (0.15f, 0.36f), P (0.19f, 0.40f)));
                return;
            }
            case Emblem::circles:   // a funnel of nested rings, narrowing to a dot (Inferno)
            {
                for (int i = 0; i < 4; ++i)
                {
                    const float rr = 0.44f - 0.10f * (float) i, cy = 0.46f + 0.05f * (float) i;
                    g.drawEllipse (juce::Rectangle<float> (P (0.5f - rr, cy - rr * 0.55f), P (0.5f + rr, cy + rr * 0.55f)), w * 0.06f);
                }
                g.fillEllipse (juce::Rectangle<float> (P (0.44f, 0.69f), P (0.56f, 0.77f)));
                return;
            }
            default: return;
        }
    }

    // Batch II gem knob: a faceted octagon inside a ring of pips that light up.
    // Ring knob (Book II/III/IV frame): a thin value arc round a dark disc, a bead on the arc, the pointer inside.
    inline void ringKnob (juce::Graphics& g, juce::Point<float> c, float r, float pos, bool hot)
    {
        constexpr float a0 = juce::MathConstants<float>::pi * 1.2f, a1 = juce::MathConstants<float>::pi * 2.8f;   // the design system's 288 degree sweep
        pos = juce::jlimit (0.0f, 1.0f, pos);
        const float a = a0 + pos * (a1 - a0), ar = r + 3.0f;
        // 24 outer ticks, as the design system's engraved dial (the value arc sits just inside them)
        for (int i = 0; i < 24; ++i)
        {
            const float ta = juce::MathConstants<float>::twoPi * (float) i / 24.0f;
            const float t0 = r + 8.0f, t1 = t0 + (i % 6 == 0 ? 4.0f : 2.5f);
            g.setColour (skc::border.brighter (0.2f));
            g.drawLine (c.x + t0 * std::sin (ta), c.y - t0 * std::cos (ta), c.x + t1 * std::sin (ta), c.y - t1 * std::cos (ta), 1.0f);
        }
        g.setColour (skc::panel);
        g.fillEllipse (c.x - r + 4.0f, c.y - r + 4.0f, (r - 4.0f) * 2.0f, (r - 4.0f) * 2.0f);
        g.setColour (skc::line.withAlpha (0.7f));
        g.drawEllipse (c.x - r + 4.0f, c.y - r + 4.0f, (r - 4.0f) * 2.0f, (r - 4.0f) * 2.0f, 1.0f);
        juce::Path track, val;
        track.addCentredArc (c.x, c.y, ar, ar, 0.0f, a0, a1, true);
        g.setColour (skc::border);
        g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (pos > 0.002f)
        {
            val.addCentredArc (c.x, c.y, ar, ar, 0.0f, a0, a, true);
            g.setColour ((hot ? skc::brass.brighter (0.25f) : skc::brass).withAlpha (0.25f));
            g.strokePath (val, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (hot ? skc::brass.brighter (0.25f) : skc::brass);
            g.strokePath (val, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (skc::text);
        g.fillEllipse (c.x + ar * std::sin (a) - 3.5f, c.y - ar * std::cos (a) - 3.5f, 7.0f, 7.0f);
        g.setColour (skc::bg);
        g.drawEllipse (c.x + ar * std::sin (a) - 3.5f, c.y - ar * std::cos (a) - 3.5f, 7.0f, 7.0f, 1.2f);
        g.setColour (skc::text.withAlpha (0.9f));
        g.drawLine (c.x + (r - 4.0f) * 0.30f * std::sin (a), c.y - (r - 4.0f) * 0.30f * std::cos (a),
                    c.x + (r - 4.0f) * 0.72f * std::sin (a), c.y - (r - 4.0f) * 0.72f * std::cos (a), 2.0f);
    }

    inline void gemKnob (juce::Graphics& g, juce::Point<float> c, float r, float pos, bool hot)
    {
        constexpr float a0 = juce::MathConstants<float>::pi * 1.2f, a1 = juce::MathConstants<float>::pi * 2.8f;
        const float a = a0 + juce::jlimit (0.0f, 1.0f, pos) * (a1 - a0);
        const int pips = 25;
        for (int i = 0; i < pips; ++i)
        {
            const float t = (float) i / (float) (pips - 1);
            const float pa = a0 + t * (a1 - a0);
            const bool lit = t <= pos + 0.001f && pos > 0.001f;
            const float pr = r + 6.0f, ps = (i % 6 == 0) ? 2.6f : 1.8f;
            g.setColour (lit ? (hot ? skc::brass.brighter (0.3f) : skc::brass) : skc::border);
            g.fillEllipse (c.x + pr * std::sin (pa) - ps * 0.5f, c.y - pr * std::cos (pa) - ps * 0.5f, ps, ps);
        }
        // the gem body
        juce::Path oct;
        const float br = r - 1.0f;
        for (int i = 0; i < 8; ++i)
        {
            const float oa = juce::MathConstants<float>::twoPi * ((float) i + 0.5f) / 8.0f;
            const float px = c.x + br * std::sin (oa), py = c.y - br * std::cos (oa);
            if (i == 0) oct.startNewSubPath (px, py); else oct.lineTo (px, py);
        }
        oct.closeSubPath();
        g.setGradientFill (juce::ColourGradient (skc::panel.brighter (0.35f), c.x - br, c.y - br, skc::bg, c.x + br, c.y + br, false));
        g.fillPath (oct);
        g.setColour (hot ? skc::brass : skc::line);
        g.strokePath (oct, juce::PathStrokeType (1.2f));
        // the table (inner facet) and spokes
        juce::Path tab;
        const float tr = br * 0.48f;
        for (int i = 0; i < 8; ++i)
        {
            const float oa = juce::MathConstants<float>::twoPi * ((float) i + 0.5f) / 8.0f;
            const float px = c.x + tr * std::sin (oa), py = c.y - tr * std::cos (oa);
            if (i == 0) tab.startNewSubPath (px, py); else tab.lineTo (px, py);
            g.setColour (skc::line.withAlpha (0.6f));
            g.drawLine (px, py, c.x + br * std::sin (oa), c.y - br * std::cos (oa), 0.8f);
        }
        tab.closeSubPath();
        g.setColour (skc::brass.withAlpha (0.08f + 0.22f * pos));
        g.fillPath (tab);
        g.setColour (skc::line);
        g.strokePath (tab, juce::PathStrokeType (0.8f));
        // pointer
        g.setColour (skc::text);
        g.drawLine (c.x + tr * 0.4f * std::sin (a), c.y - tr * 0.4f * std::cos (a),
                    c.x + (br - 3.0f) * std::sin (a), c.y - (br - 3.0f) * std::cos (a), 2.0f);
        g.setColour (skc::brass);
        g.fillEllipse (c.x + (br - 3.0f) * std::sin (a) - 2.5f, c.y - (br - 3.0f) * std::cos (a) - 2.5f, 5.0f, 5.0f);
    }

    // Batch II gilt corners: small L-brackets at the four corners of a box.
    inline void giltCorners (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float len = 12.0f, float th = 1.5f)
    {
        g.setColour (c);
        const float x0 = r.getX(), y0 = r.getY(), x1 = r.getRight(), y1 = r.getBottom();
        g.fillRect (x0, y0, len, th);           g.fillRect (x0, y0, th, len);
        g.fillRect (x1 - len, y0, len, th);     g.fillRect (x1 - th, y0, th, len);
        g.fillRect (x0, y1 - th, len, th);      g.fillRect (x0, y1 - len, th, len);
        g.fillRect (x1 - len, y1 - th, len, th); g.fillRect (x1 - th, y1 - len, th, len);
        auto diamond = [&] (float cx, float cy)
        {
            juce::Path d;
            d.addQuadrilateral (cx, cy - 3.0f, cx + 3.0f, cy, cx, cy + 3.0f, cx - 3.0f, cy);
            g.fillPath (d);
        };
        diamond (x0 + len + 5.0f, y0 + th * 0.5f); diamond (x1 - len - 5.0f, y0 + th * 0.5f);
        diamond (x0 + len + 5.0f, y1 - th * 0.5f); diamond (x1 - len - 5.0f, y1 - th * 0.5f);
    }

    //==========================================================================
    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel() { refresh(); }

        void refresh()
        {
            setColour (juce::PopupMenu::backgroundColourId, skc::menuBg);
            setColour (juce::PopupMenu::textColourId, skc::text);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, skc::menuHi);
            setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
            setColour (juce::PopupMenu::headerTextColourId, skc::brass);
            // the save / delete dialogs
            setColour (juce::AlertWindow::backgroundColourId, skc::panel);
            setColour (juce::AlertWindow::textColourId, skc::text);
            setColour (juce::AlertWindow::outlineColourId, skc::brass);
            setColour (juce::TextEditor::backgroundColourId, skc::bg);
            setColour (juce::TextEditor::textColourId, skc::text);
            setColour (juce::TextEditor::outlineColourId, skc::border);
            setColour (juce::TextEditor::focusedOutlineColourId, skc::brass);
            setColour (juce::TextEditor::highlightColourId, skc::brass.withAlpha (0.35f));
            setColour (juce::CaretComponent::caretColourId, skc::brass);
            setColour (juce::TextButton::buttonColourId, skc::panel);
            setColour (juce::TextButton::buttonOnColourId, skc::brass);
            setColour (juce::TextButton::textColourOffId, skc::text);
            setColour (juce::TextButton::textColourOnId, skc::bg);
            setColour (juce::ComboBox::outlineColourId, skc::brass);
            setColour (juce::TooltipWindow::backgroundColourId, skc::menuBg);
            setColour (juce::TooltipWindow::textColourId, skc::text);
            setColour (juce::TooltipWindow::outlineColourId, skc::brass.withAlpha (0.6f));
        }

        juce::Font getPopupMenuFont() override { return skc::sans (13.0f); }
        juce::Font getAlertWindowTitleFont() override { return skc::title (15.0f); }
        juce::Font getAlertWindowMessageFont() override { return skc::sans (12.5f); }
        juce::Font getAlertWindowFont() override { return skc::sans (12.5f); }

        void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float sliderPos, float minPos, float,
                               juce::Slider::SliderStyle, juce::Slider& s) override
        {
            const float cy = (float) y + (float) h * 0.5f;
            {
                // glides to a new value (presets, automation), glows under the mouse, rings when it moved by itself
                const auto mo = sk::motion::animate (s, sliderPos, 0.3f);
                sliderPos = mo.v;
                sk::motion::drawHalo (g, { sliderPos, cy }, 7.0f, skc::brass, mo.hot, mo.flash);
            }
            if (skc::codex)
            {
                // Batch II: a hairline track, a gilt fill and a diamond thumb
                g.setColour (skc::border);
                g.fillRect ((float) x, cy - 1.0f, (float) w, 2.0f);
                const auto range = s.getRange();
                float from = minPos;
                if (range.getStart() < 0.0 && range.getEnd() > 0.0)
                    from = (float) s.getPositionOfValue (0.0);
                g.setColour (s.isMouseOverOrDragging() ? skc::brass.brighter (0.2f) : skc::brass);
                g.fillRect (juce::jmin (from, sliderPos), cy - 1.5f, std::abs (sliderPos - from), 3.0f);
                if (s.isDoubleClickReturnEnabled())
                {
                    const float dx = (float) s.getPositionOfValue (s.getDoubleClickReturnValue());
                    g.setColour (skc::dim.withAlpha (0.9f));
                    g.fillRect (juce::Rectangle<float> (dx - 0.5f, cy - 6.0f, 1.0f, 3.0f));
                }
                juce::Path d;
                const float k = s.isMouseOverOrDragging() ? 7.0f : 6.0f;
                d.addQuadrilateral (sliderPos, cy - k, sliderPos + k, cy, sliderPos, cy + k, sliderPos - k, cy);
                g.setColour (skc::bg);
                g.fillPath (d);
                g.setColour (skc::brass);
                g.strokePath (d, juce::PathStrokeType (1.5f));
                g.fillEllipse (sliderPos - 1.5f, cy - 1.5f, 3.0f, 3.0f);
                return;
            }
            g.setColour (skc::border);
            g.fillRoundedRectangle ((float) x, cy - 2.0f, (float) w, 4.0f, 2.0f);
            // bipolar sliders fill from the centre
            const auto range = s.getRange();
            float from = minPos;
            if (range.getStart() < 0.0 && range.getEnd() > 0.0)
                from = (float) s.getPositionOfValue (0.0);
            g.setColour (s.isMouseOverOrDragging() ? skc::brass.brighter (0.2f) : skc::brass);
            g.fillRoundedRectangle (juce::jmin (from, sliderPos), cy - 2.0f, std::abs (sliderPos - from), 4.0f, 2.0f);
            // notch at the default value (double-click returns there)
            if (s.isDoubleClickReturnEnabled())
            {
                const float dx = (float) s.getPositionOfValue (s.getDoubleClickReturnValue());
                g.setColour (skc::dim.withAlpha (0.9f));
                g.fillRect (juce::Rectangle<float> (dx - 0.75f, cy - 6.5f, 1.5f, 3.5f));
                g.fillRect (juce::Rectangle<float> (dx - 0.75f, cy + 3.0f, 1.5f, 3.5f));
            }
            g.setColour (skc::text);
            g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ sliderPos, cy }));
        }

        int getSliderThumbRadius (juce::Slider&) override { return 6; }

        void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider& s) override
        {
            const auto c = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).getCentre();
            const bool compact = (bool) s.getProperties().getWithDefault ("compact", false);   // a rack module's knob: smaller ring, own colour
            juce::Colour acc = skc::brass;
            if (s.getProperties().contains ("accent")) acc = juce::Colour ((juce::uint32) (int) s.getProperties()["accent"]);
            const float r = (float) juce::jmin (w, h) * 0.5f - (compact ? 7.0f : 12.0f);
            const bool hot = s.isMouseOverOrDragging();
            {
                const auto mo = sk::motion::animate (s, pos, 0.002f);
                pos = mo.v;
                sk::motion::drawHalo (g, c, r + 4.0f, acc, mo.hot, mo.flash);
            }

            if (skc::rack)
            {
                grimoire::sigilKnob (g, c, r, pos, hot, ! compact, acc);
                return;
            }

            if (skc::codex)
            {
                ringKnob (g, c, r, pos, hot);
                return;
            }

            if (grimoire::on())
            {
                grimoire::sigilKnob (g, c, r, pos, hot, true, skc::brass);
                return;
            }

            constexpr float a0 = juce::MathConstants<float>::pi * 1.2f, a1 = juce::MathConstants<float>::pi * 2.8f;
            const float a = a0 + pos * (a1 - a0);
            g.setColour (skc::panel);
            g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
            juce::Path track, val;
            track.addCentredArc (c.x, c.y, r + 4.0f, r + 4.0f, 0.0f, a0, a1, true);
            val.addCentredArc (c.x, c.y, r + 4.0f, r + 4.0f, 0.0f, a0, a, true);
            g.setColour (skc::border);
            g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (hot ? skc::brass.brighter (0.2f) : skc::brass);
            g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (skc::line);
            g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);
            g.setColour (skc::text);
            g.drawLine (c.x + r * 0.25f * std::sin (a), c.y - r * 0.25f * std::cos (a),
                        c.x + r * 0.85f * std::sin (a), c.y - r * 0.85f * std::cos (a), 2.0f);
        }
    };

    //==========================================================================
    // One labelled slider row: label, track, value (Warband's WtRow).
    class Row : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Row (SkProcessorBase& p, int paramIndex, const juce::String& labelText)
            : info (p.info (paramIndex)), label (labelText.isEmpty() ? juce::String (info.name) : labelText)
        {
            setTooltip (p.paramHelp (paramIndex));
            slider.setTooltip (getTooltip());
            slider.setSliderStyle (juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            slider.onValueChange = [this] { repaint(); };
            addAndMakeVisible (slider);
            attachment = std::make_unique<juce::SliderParameterAttachment> (*p.state->getParameter (info.id), slider, nullptr);
            slider.setDoubleClickReturnValue (true, info.def);
            sk::motion::SliderFeel::attach (slider);   // shift = fine
        }

        // click the value to type it
        void mouseMove (const juce::MouseEvent& e) override
        {
            setMouseCursor (! dimmed && e.x >= getWidth() - valueW ? juce::MouseCursor::IBeamCursor : juce::MouseCursor::NormalCursor);
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! dimmed && e.x >= getWidth() - valueW && e.mouseWasClicked())
                sk::motion::typeValue (*this, slider, skc::tr (label), [this] (double v) { return juce::String (v, info.decimals); });
        }

        void resized() override { slider.setBounds (labelW, 0, getWidth() - labelW - valueW - 6, getHeight()); }
        void setLabel (const juce::String& t) { if (t != label) { label = t; repaint(); } }

        void setDimmed (bool shouldDim, const juce::String& why = {})
        {
            if (shouldDim != dimmed || why != note)
            {
                dimmed = shouldDim; note = why;
                setAlpha (dimmed ? 0.4f : 1.0f);
                repaint();
            }
        }

        void paint (juce::Graphics& g) override
        {
            g.setFont (skc::sans (11.5f));
            g.setColour (skc::dim);
            g.drawText (skc::tr (label), 0, 0, labelW - 6, getHeight(), juce::Justification::centredLeft, true);
            g.setColour (skc::text);
            if (dimmed && note.isNotEmpty())
            {
                g.setFont (skc::sans (10.5f));
                g.drawFittedText (skc::tr (note), getWidth() - valueW - 20, 0, valueW + 20, getHeight(), juce::Justification::centredRight, 1, 0.7f);
            }
            else
            {
                g.setFont (skc::sans (11.5f, true));
                g.drawText (skc::formatValue (info, slider.getValue()), getWidth() - valueW, 0, valueW, getHeight(),
                            juce::Justification::centredRight, false);
            }
        }

        juce::Slider slider;

    private:
        static constexpr int labelW = 100, valueW = 58;
        const ParamInfo& info;
        juce::String label, note;
        bool dimmed = false;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
    };

    //==========================================================================
    class ToggleRow : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        ToggleRow (SkProcessorBase& p, int paramIndex, const juce::String& labelText)
            : label (labelText.isEmpty() ? juce::String (p.info (paramIndex).name) : labelText)
        {
            setTooltip (p.paramHelp (paramIndex));
            button.setTooltip (getTooltip());
            button.setClickingTogglesState (true);
            addAndMakeVisible (button);
            attachment = std::make_unique<juce::ButtonParameterAttachment> (*p.state->getParameter (p.info (paramIndex).id), button, nullptr);
            button.onStateChange = [this] { repaint(); };
        }

        void resized() override { button.setBounds (getWidth() - 46, (getHeight() - 18) / 2, 46, 18); }

        void paint (juce::Graphics& g) override
        {
            g.setFont (skc::sans (11.5f));
            g.setColour (skc::dim);
            g.drawText (skc::tr (label), 0, 0, getWidth() - 60, getHeight(), juce::Justification::centredLeft, true);
        }

    private:
        struct Pill : public juce::Button
        {
            Pill() : juce::Button ("pill") {}
            void paintButton (juce::Graphics& g, bool over, bool) override
            {
                const auto b = getLocalBounds().toFloat().reduced (0.5f);
                const bool on = getToggleState();
                g.setColour (on ? skc::brass.withAlpha (0.35f) : skc::panel);
                g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
                g.setColour (on ? skc::brass : (over ? skc::dim : skc::border));
                g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.0f);
                const float d = b.getHeight() - 6.0f;
                g.setColour (on ? skc::brass : skc::dim);
                g.fillEllipse (on ? b.getRight() - 3.0f - d : b.getX() + 3.0f, b.getY() + 3.0f, d, d);
            }
        };

        juce::String label;
        Pill button;
        std::unique_ptr<juce::ButtonParameterAttachment> attachment;
    };

    //==========================================================================
    // Buttons for a choice parameter (Warband's Timing Shape grid, generalised).
    class ChoiceGrid : public juce::Component, public juce::SettableTooltipClient,
                       private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
    {
    public:
        ChoiceGrid (SkProcessorBase& p, int paramIndex, int columns)
            : proc (p), idx (paramIndex), cols (juce::jmax (1, columns))
        {
            setTooltip (p.paramHelp (paramIndex));
            proc.state->addParameterListener (proc.info (idx).id, this);
        }
        ~ChoiceGrid() override { proc.state->removeParameterListener (proc.info (idx).id, this); }

        int current() const { return (int) std::round (proc.getParam (idx)); }

        void setNote (const juce::String& text)
        {
            if (text != note)
            {
                note = text;
                setAlpha (note.isEmpty() ? 1.0f : 0.45f);
                setInterceptsMouseClicks (note.isEmpty(), false);
                repaint();
            }
        }

        void paint (juce::Graphics& g) override
        {
            const int sel = current();
            const int n = proc.info (idx).numChoices;
            for (int i = 0; i < n; ++i)
            {
                const auto r = cell (i).toFloat().reduced (2.0f);
                const bool on = i == sel;
                const float rad = skc::codex ? 1.5f : 4.0f;
                g.setColour (on ? skc::brass : skc::panel);
                g.fillRoundedRectangle (r, rad);
                g.setColour (on ? skc::brass : (i == hover ? skc::dim : skc::border));
                g.drawRoundedRectangle (r, rad, 1.0f);
                g.setColour (on ? skc::bg : skc::dim);
                g.setFont (skc::sans (10.5f, on));
                g.drawFittedText (skc::tr (proc.info (idx).choices[i]), r.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.75f);
            }
            if (note.isNotEmpty())
            {
                const auto b = getLocalBounds().toFloat().reduced (20.0f, 8.0f);
                g.setColour (skc::bg.withAlpha (0.92f));
                g.fillRoundedRectangle (b, 4.0f);
                g.setColour (skc::text);
                g.setFont (skc::sans (11.0f, true));
                g.drawFittedText (note, b.toNearestInt(), juce::Justification::centred, 1, 0.7f);
            }
        }

        void mouseMove (const juce::MouseEvent& e) override { setHover (indexAt (e.getPosition())); }
        void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            const int i = indexAt (e.getPosition());
            if (i >= 0) proc.setParamFromUi (idx, (float) i);
            repaint();
        }

    private:
        void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
        void handleAsyncUpdate() override { repaint(); }

        int rows() const { return (proc.info (idx).numChoices + cols - 1) / cols; }
        juce::Rectangle<int> cell (int i) const
        {
            const int w = getWidth() / cols, h = getHeight() / juce::jmax (1, rows());
            return { (i % cols) * w, (i / cols) * h, w, h };
        }
        int indexAt (juce::Point<int> p) const
        {
            for (int i = 0; i < proc.info (idx).numChoices; ++i)
                if (cell (i).contains (p)) return i;
            return -1;
        }
        void setHover (int i) { if (i != hover) { hover = i; repaint(); } }

        SkProcessorBase& proc;
        int idx, cols, hover = -1;
        juce::String note;
    };

    //==========================================================================
    class PresetBar : public juce::Component
    {
    public:
        explicit PresetBar (SkProcessorBase& p) : proc (p) {}
        std::function<void (int)> onSelect;

        void setState (int newIndex, bool isEdited)
        {
            if (newIndex != index || isEdited != edited) { index = newIndex; edited = isEdited; repaint(); }
        }

        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            const auto left = b.withWidth (30.0f).reduced (0.5f);
            const auto right = b.withTrimmedLeft (b.getWidth() - 30.0f).reduced (0.5f);
            const auto mid = b.withTrimmedLeft (38.0f).withTrimmedRight (38.0f).reduced (0.5f);
            for (auto r : { left, right, mid })
            {
                g.setColour (skc::panel);
                g.fillRoundedRectangle (r, 6.0f);
                g.setColour (skc::line);
                g.drawRoundedRectangle (r, 6.0f, 1.0f);
            }
            g.setColour (skc::brass);
            juce::Path l, r, d;
            l.addTriangle (left.getCentreX() + 4, left.getCentreY() - 5, left.getCentreX() + 4, left.getCentreY() + 5, left.getCentreX() - 4, left.getCentreY());
            r.addTriangle (right.getCentreX() - 4, right.getCentreY() - 5, right.getCentreX() - 4, right.getCentreY() + 5, right.getCentreX() + 4, right.getCentreY());
            d.addTriangle (mid.getRight() - 18, mid.getCentreY() - 3, mid.getRight() - 8, mid.getCentreY() - 3, mid.getRight() - 13, mid.getCentreY() + 3);
            g.fillPath (l); g.fillPath (r); g.fillPath (d);

            juce::String name = juce::isPositiveAndBelow (index, proc.numPresets()) ? skc::tr (proc.presetName (index)) : juce::String ("Custom");
            if (edited) name << " *";
            // the preset's sigil (Matterize's idea): a few pixels, different for every preset
            const float iconW = mid.getHeight() - 6.0f;
            sk::sigilui::draw (g, juce::isPositiveAndBelow (index, proc.numPresets()) ? proc.presetName (index) : juce::String ("Custom"),
                               { mid.getX() + 6.0f, mid.getY() + 3.0f, iconW, iconW }, skc::brass, 1.0f);
            g.setColour (skc::text);
            g.setFont (skc::title (13.0f));
            g.drawText (name, mid.withTrimmedLeft (12.0f + iconW).withTrimmedRight (24.0f), juce::Justification::centredLeft, true);
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const int w = getWidth(), n = proc.numPresets();
            if (e.x < 34 || e.x > w - 34)
            {
                const int step = e.x < 34 ? -1 : 1;
                const int from = juce::isPositiveAndBelow (index, n) ? index : (step > 0 ? -1 : 0);
                if (onSelect && n > 0) onSelect ((from + step + n) % n);
                return;
            }

            proc.refreshUserPresets();   // pick up presets added or removed outside the plugin
            const int f = proc.numFactoryPresets(), total = proc.numPresets();
            const int cur = proc.getPresetIndex();
            const bool onUser = proc.isUserPreset (cur);

            juce::PopupMenu menu;
            menu.addSectionHeader ("Factory");
            for (int i = 0; i < f; ++i) sk::sigilui::menuItem (menu, i + 1, skc::tr (proc.presetName (i)), i == cur, skc::brass, proc.presetName (i));
            if (total > f)
            {
                menu.addSectionHeader ("Your presets");
                for (int i = f; i < total; ++i) sk::sigilui::menuItem (menu, i + 1, skc::tr (proc.presetName (i)), i == cur, skc::brass, proc.presetName (i));
            }
            menu.addSeparator();
            menu.addItem (kSaveAs, "Save as new preset...");
            if (onUser)
            {
                menu.addItem (kSaveOver, "Save over \"" + proc.presetName (cur) + "\"");
                menu.addItem (kDelete, "Delete \"" + proc.presetName (cur) + "\"...");
            }
            menu.addItem (kReveal, "Show presets folder");

            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth() - 76),
                                [safe = juce::Component::SafePointer<PresetBar> (this)] (int result)
                                {
                                    if (safe != nullptr && result > 0) safe->menuChosen (result);
                                });
        }

    private:
        enum { kSaveAs = 100001, kSaveOver, kDelete, kReveal };

        void menuChosen (int result)
        {
            const int cur = proc.getPresetIndex();
            if (result == kSaveAs) askName();
            else if (result == kSaveOver) { proc.saveUserPreset (proc.presetName (cur)); repaint(); }
            else if (result == kDelete) confirmDelete (cur);
            else if (result == kReveal)
            {
                auto folder = proc.userPresetFolder();
                folder.createDirectory();
                folder.startAsProcess();
            }
            else if (onSelect) onSelect (result - 1);
        }

        void askName()
        {
            auto* w = new juce::AlertWindow ("Save preset", "Name your preset. It will appear under \"Your presets\".", juce::MessageBoxIconType::NoIcon, this);
            w->setLookAndFeel (&getLookAndFeel());
            const auto suggestion = proc.isUserPreset (proc.getPresetIndex()) ? proc.presetName (proc.getPresetIndex()) : juce::String ("My ") + proc.presetName (juce::jmax (0, proc.getPresetIndex()));
            w->addTextEditor ("name", suggestion);
            w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<PresetBar> (this), w] (int r)
            {
                if (safe == nullptr || r != 1) return;
                const auto name = w->getTextEditorContents ("name").trim();
                if (name.isEmpty()) return;
                if (! safe->proc.saveUserPreset (name))
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Couldn't save",
                                                            "The preset couldn't be written to " + safe->proc.userPresetFolder().getFullPathName());
                safe->repaint();
            }), true);
        }

        void confirmDelete (int cur)
        {
            auto* w = new juce::AlertWindow ("Delete preset", "Delete \"" + proc.presetName (cur) + "\"? This can't be undone.", juce::MessageBoxIconType::NoIcon, this);
            w->setLookAndFeel (&getLookAndFeel());
            w->addButton ("Delete", 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<PresetBar> (this), cur] (int r)
            {
                if (safe != nullptr && r == 1) { safe->proc.deleteUserPreset (cur); safe->repaint(); }
            }), true);
        }

        SkProcessorBase& proc;
        int index = 0;
        bool edited = false;
    };

    //==========================================================================
    class TextButton : public juce::Button
    {
    public:
        explicit TextButton (const juce::String& buttonText, bool isTab = false) : juce::Button (buttonText), tab (isTab) {}

        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto b = getLocalBounds().toFloat().reduced (0.5f);
            const bool on = getToggleState();
            if (tab && skc::chassis)
            {
                // Book II chassis: the tab is a module strip. The page it opens sits under it.
                const auto r = b.reduced (0.5f);
                g.setColour (on ? skc::panel.brighter (0.10f) : skc::panel.interpolatedWith (skc::bg, 0.35f));
                g.fillRoundedRectangle (r, 3.0f);
                g.setColour (on ? skc::brass.withAlpha (0.8f) : (over ? skc::line : skc::border));
                g.drawRoundedRectangle (r, 3.0f, 1.0f);
                g.setColour (on ? skc::text : (over ? skc::text : skc::dim));
                g.setFont (grimoire::display (14.5f));
                g.drawFittedText (getButtonText(), r.toNearestInt().withTrimmedLeft (22).withTrimmedRight (34), juce::Justification::centredLeft, 1, 0.8f);
                juce::Path chev;   // opens down when this module is the open one, points right otherwise
                const float cx = r.getRight() - 30.0f, cy = r.getCentreY();
                if (on) chev.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
                else    chev.addTriangle (cx - 2.0f, cy - 4.0f, cx - 2.0f, cy + 4.0f, cx + 3.0f, cy);
                g.setColour (on ? skc::brass : skc::dim);
                g.fillPath (chev);
                const float lx = r.getRight() - 12.0f;   // the LED
                g.setColour (on ? skc::brass.withAlpha (0.25f) : juce::Colours::transparentBlack);
                g.fillEllipse (lx - 6.0f, cy - 6.0f, 12.0f, 12.0f);
                g.setColour (on ? skc::brass : skc::border);
                g.fillEllipse (lx - 2.5f, cy - 2.5f, 5.0f, 5.0f);
                return;
            }
            if (tab && skc::codex)
            {
                // Batch II bookmark tabs
                const auto t = b.reduced (1.5f, 0.0f);
                if (on)
                {
                    juce::Path m;
                    m.addRoundedRectangle (t.getX(), t.getY(), t.getWidth(), t.getHeight(), 3.0f, 3.0f, true, true, false, false);
                    g.setColour (skc::brass);
                    g.fillPath (m);
                }
                else
                {
                    g.setColour (over ? skc::brass.withAlpha (0.14f) : skc::panel);
                    g.fillRoundedRectangle (t.withTrimmedTop (3.0f), 2.0f);
                }
                g.setColour (on ? skc::bg : (over ? skc::text : skc::dim));
                g.setFont (grimoire::on() ? grimoire::display (12.5f) : skc::title (10.5f));
                g.drawFittedText (skc::tr (getButtonText()), t.toNearestInt(), juce::Justification::centred, 1, 0.7f);
                return;
            }
            if (tab)
            {
                g.setColour (on ? skc::brass : (over ? skc::text : skc::dim));
                g.setFont (skc::title (11.5f));
                // drawFittedText only shrinks a name that does not fit, so short names look as before; a long one
                // (SOUNDS, CAMPAIGN, UNLOCKS) shrinks inside its own cell instead of touching the next tab
                // (seven or eight tabs, under 46 px each, shrink further and keep a 2 px gap)
                if (b.getWidth() < 46.0f)
                    g.drawFittedText (skc::tr (getButtonText()), b.reduced (2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.5f);
                else
                    g.drawFittedText (skc::tr (getButtonText()), b.reduced (5.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
                if (on) g.fillRect (b.getCentreX() - 14.0f, b.getBottom() - 2.0f, 28.0f, 2.0f);
                return;
            }
            if (grimoire::on() && ! on)
            {
                // Grimoire button, in this plugin's colour
                if (down) { g.setColour (skc::alert); g.fillRoundedRectangle (b, 2.0f); g.setColour (skc::bg); }
                else
                {
                    if (over) { g.setColour (skc::brass.withAlpha (0.18f)); g.fillRoundedRectangle (b, 2.0f); }
                    g.setColour (skc::brass);
                    g.drawRoundedRectangle (b, 2.0f, 1.0f);
                    g.setColour (skc::text);
                }
                g.setFont (grimoire::display (12.0f));
                g.drawFittedText (skc::tr (getButtonText()), b.toNearestInt(), juce::Justification::centred, 1, 0.8f);
                return;
            }
            g.setColour (down ? skc::brass.withAlpha (0.3f) : skc::panel);
            g.fillRoundedRectangle (b, 6.0f);
            g.setColour (on ? skc::alert : (over ? skc::brass : skc::line));
            g.drawRoundedRectangle (b, 6.0f, 1.0f);
            g.setColour (on ? skc::alert : skc::brass);
            g.setFont (skc::sans (11.0f, true));
            g.drawText (skc::tr (getButtonText()), b, juce::Justification::centred, false);
        }

    private:
        bool tab;
    };

    //==========================================================================
    // A big headline knob with its name and value under it.
    class Knob : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Knob (SkProcessorBase& p, int paramIndex, const juce::String& labelText)
            : info (p.info (paramIndex)), label (labelText.isEmpty() ? juce::String (info.name) : labelText)
        {
            setTooltip (p.paramHelp (paramIndex));
            slider.setTooltip (getTooltip());
            slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            slider.setMouseDragSensitivity (220);
            slider.onValueChange = [this] { repaint(); };
            addAndMakeVisible (slider);
            attachment = std::make_unique<juce::SliderParameterAttachment> (*p.state->getParameter (info.id), slider, nullptr);
            slider.setDoubleClickReturnValue (true, info.def);
            sk::motion::SliderFeel::attach (slider);   // shift = fine
        }

        // click the value to type it
        void mouseMove (const juce::MouseEvent& e) override
        {
            setMouseCursor (e.y >= getHeight() - (compact ? 14 : 18) ? juce::MouseCursor::IBeamCursor : juce::MouseCursor::NormalCursor);
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (e.y >= getHeight() - (compact ? 14 : 18) && e.mouseWasClicked())
                sk::motion::typeValue (*this, slider, skc::tr (label), [this] (double v) { return juce::String (v, info.decimals); });
        }

        // Opt-in (rack modules): a smaller dial in the module's own colour, with the label and value tucked under it.
        void setCompact (juce::Colour accent)
        {
            compact = true;
            accentColour = accent;
            slider.getProperties().set ("compact", true);
            slider.getProperties().set ("accent", (int) accent.getARGB());
            resized();
        }

        void resized() override
        {
            if (compact) slider.setBounds (getLocalBounds().withTrimmedBottom (28));
            else slider.setBounds (getLocalBounds().withTrimmedTop (5).withHeight (getHeight() - 38).reduced (4, 0));
        }

        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds();
            if (compact)
            {
                g.setColour (skc::text);
                g.setFont (grimoire::display (13.0f).withExtraKerningFactor (0.04f));
                g.drawFittedText (skc::tr (label), b.getX(), b.getBottom() - 28, b.getWidth(), 14, juce::Justification::centred, 1, 0.7f);
                g.setColour (accentColour);
                g.setFont (skc::sans (10.0f, true));
                g.drawText (skc::formatValue (info, slider.getValue()), b.getX(), b.getBottom() - 14, b.getWidth(), 13, juce::Justification::centred, false);
                return;
            }
            g.setColour (skc::text);
            g.setFont (grimoire::on() ? grimoire::display (14.0f) : skc::title (10.5f));
            g.drawFittedText (skc::tr (label), b.getX(), b.getBottom() - 32, b.getWidth(), 16, juce::Justification::centred, 1, 0.7f);
            g.setColour (skc::brass);
            g.setFont (skc::sans (10.5f, true));
            g.drawText (skc::formatValue (info, slider.getValue()), b.getX(), b.getBottom() - 16, b.getWidth(), 14,
                        juce::Justification::centred, false);
        }

        juce::Slider slider;

    private:
        bool compact = false;
        juce::Colour accentColour;
        const ParamInfo& info;
        juce::String label;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
    };

    //==========================================================================
    // A few lines of help text on a page (how to play, what a section does).
    class Note : public juce::Component
    {
    public:
        explicit Note (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (skc::dim);
            g.setFont (grimoire::on() ? grimoire::italic (12.5f) : skc::sans (10.5f));
            g.drawFittedText (text, getLocalBounds().withTrimmedLeft (4), juce::Justification::topLeft, 12, 1.0f);
        }
    private:
        juce::String text;
    };

    class Page : public juce::Component
    {
    public:
        void addHeading (const juce::String& text, int y) { headings.push_back ({ text, y }); }
        int cursor = 0;

        void paint (juce::Graphics& g) override
        {
            for (auto& h0 : headings)
            {
                const std::pair<juce::String, int> h { skc::tr (h0.first), h0.second };
                if (skc::codex)
                {
                    // Batch II: a diamond, the heading, and a dotted rule
                    const float y = (float) h.second + 8.0f;
                    juce::Path d;
                    d.addQuadrilateral (4.0f, y - 4.0f, 8.0f, y, 4.0f, y + 4.0f, 0.0f, y);
                    g.setColour (skc::brass);
                    g.fillPath (d);
                    const auto f = grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f);
                    g.setFont (f);
                    g.setColour (skc::text);
                    const juce::String t = grimoire::on() ? h.first.toLowerCase().substring (0, 1).toUpperCase() + h.first.toLowerCase().substring (1) : h.first;
                    g.drawText (t, juce::Rectangle<float> (14.0f, y - 8.0f, (float) getWidth(), 16.0f), juce::Justification::centredLeft, false);
                    const float x0 = 14.0f + juce::GlyphArrangement::getStringWidth (f, t) + 8.0f;
                    g.setColour (skc::border);
                    for (float x = x0; x < (float) getWidth(); x += 4.0f) g.fillRect (x, y, 1.5f, 1.0f);
                    continue;
                }
                if (grimoire::on())
                {
                    grimoire::heading (g, h.first.toLowerCase().substring (0, 1).toUpperCase() + h.first.toLowerCase().substring (1),
                                       0.0f, (float) h.second, (float) getWidth(), skc::brass);
                    continue;
                }
                g.setColour (skc::brass);
                g.setFont (skc::title (11.0f));
                g.drawText (h.first, 0, h.second, getWidth(), 16, juce::Justification::centredLeft, false);
                g.setColour (skc::border);
                g.fillRect (0, h.second + 17, getWidth(), 1);
            }
        }

    private:
        std::vector<std::pair<juce::String, int>> headings;
    };

    //==========================================================================
    // Base for every map: ground, auto-ranging levels, the listener and boxes.
    class MapBase : public juce::Component, protected juce::Timer
    {
    public:
        explicit MapBase (SkProcessorBase& p) : proc (p) { motes.seed (0xA11CE5u, sk::motion::currentLook().style); startTimerHz (30); }
        ~MapBase() override { stopTimer(); }

    protected:
        void timerCallback() override
        {
            time += 1.0 / 30.0;
            float inPeak = 0.0f, outPeak = 0.0f;
            for (int k = 0; k < 300; k += 3)
            {
                inPeak  = juce::jmax (inPeak,  proc.envAgo ((float) k * 10.0f, false));
                outPeak = juce::jmax (outPeak, proc.envAgo ((float) k * 10.0f, true));
            }
            inRef  = juce::jmax (0.02f, inPeak);
            outRef = juce::jmax (0.02f, outPeak);
            inNow  = juce::jlimit (0.0f, 1.0f, proc.envAgo (0.0f, false) / inRef);
            outNow = juce::jlimit (0.0f, 1.0f, proc.envAgo (0.0f, true) / outRef);
            {
                // the map breathes with the sound: smoothed levels, drifting dust, a ripple at each onset
                constexpr float dt = 1.0f / 30.0f;
                inSm  = inNow  > inSm  ? inNow  : sk::motion::approach (inSm,  inNow,  dt, 0.18f);
                outSm = outNow > outSm ? outNow : sk::motion::approach (outSm, outNow, dt, 0.25f);
                if (sk::motion::on())
                {
                    motes.step (dt, outSm, sk::motion::currentLook().tempo);
                    rippleCool -= dt;
                    for (auto& r : ripple) if (r < 1.0f) r += dt / 1.4f;
                    if (inNow > 0.5f && inPrev < 0.25f && rippleCool <= 0.0f)
                    {
                        for (auto& r : ripple) if (r >= 1.0f) { r = 0.0f; break; }
                        rippleCool = 0.2f;
                    }
                }
                inPrev = inNow;
            }
            tick();
            repaint();
        }

        virtual void tick() {}

        float param (int i) const { return proc.getParam (i); }

        void beginClip (juce::Graphics& g)
        {
            juce::Path clip;
            clip.addRoundedRectangle (getLocalBounds().toFloat(), skc::codex ? 3.0f : 10.0f);
            g.saveState();
            g.reduceClipRegion (clip);
            g.setColour (skc::mapBg);
            g.fillAll();
            if (sk::motion::on())
            {
                // this plugin's own graphics, quiet, a little livelier with the sound
                const auto& lk = sk::motion::currentLook();
                sk::motion::drawMotes (g, motes, juce::jmin (16, lk.count), getLocalBounds().toFloat(),
                                       skc::brass.interpolatedWith (skc::text, lk.tint), outSm);
            }
        }

        void endClip (juce::Graphics& g)
        {
            g.restoreState();
            if (sk::motion::on() && outSm > 0.04f)
            {
                // the frame warms with the output level
                g.setColour (skc::brass.withAlpha (0.4f * outSm));
                g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), skc::codex ? 3.0f : 10.0f, 2.0f);
            }
            if (skc::chassis || skc::rack)
            {
                // the glass: a hairline edge with a shadow falling in from the top and the sides
                const auto b = getLocalBounds().toFloat();
                g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.45f), 0.0f, 0.0f, juce::Colours::transparentBlack, 0.0f, 22.0f, false));
                g.fillRect (b.withHeight (22.0f));
                g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.28f), 0.0f, 0.0f, juce::Colours::transparentBlack, 14.0f, 0.0f, false));
                g.fillRect (b.withWidth (14.0f));
                g.setColour (skc::border);
                g.drawRoundedRectangle (b.reduced (0.5f), 5.0f, 1.0f);
                return;
            }
            if (skc::codex)
            {
                const auto b = getLocalBounds().toFloat();
                g.setColour (skc::border);
                g.drawRoundedRectangle (b.reduced (0.5f), 3.0f, 1.0f);
                g.setColour (skc::border.withAlpha (0.6f));
                g.drawRect (b.reduced (4.5f), 1.0f);
                giltCorners (g, b.reduced (1.0f), skc::brass, 14.0f, 1.6f);
                return;
            }
            g.setColour (skc::border);
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 10.0f, 1.0f);
        }

        void grid (juce::Graphics& g, float step = 30.0f, float alpha = 0.06f)
        {
            const auto b = getLocalBounds().toFloat();
            g.setColour (skc::brass.withAlpha (alpha));
            for (float x = 0.0f; x < b.getWidth(); x += step) g.fillRect (x, 0.0f, 1.0f, b.getHeight());
            for (float y = 0.0f; y < b.getHeight(); y += step) g.fillRect (0.0f, y, b.getWidth(), 1.0f);
        }

        void dashedRing (juce::Graphics& g, juce::Point<float> c, float r, float alpha, float a0 = -juce::MathConstants<float>::pi,
                         float a1 = juce::MathConstants<float>::pi)
        {
            juce::Path arc, dashed;
            arc.addCentredArc (c.x, c.y, r, r, 0.0f, a0, a1, true);
            const float dashes[] = { 4.0f, 5.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, arc, dashes, 2);
            g.setColour (skc::brass.withAlpha (alpha));
            g.fillPath (dashed);
        }

        void ringLabel (juce::Graphics& g, juce::Point<float> at, const juce::String& t)
        {
            g.setColour (skc::dim);
            g.setFont (skc::sans (9.0f, true));
            g.drawText (t, juce::Rectangle<float> (at.x, at.y - 6.0f, 70.0f, 12.0f), juce::Justification::centredLeft, false);
        }

        // Warband's listener with the Grimoire summoning circle.
        void drawListener (juce::Graphics& g, juce::Point<float> l, float facing = 0.0f, const juce::String& name = "YOU")
        {
            if (grimoire::on())
            {
                const float sr = 30.0f;
                g.setColour (skc::text.withAlpha (0.18f));
                g.drawEllipse (l.x - sr, l.y - sr, sr * 2.0f, sr * 2.0f, 1.0f);
                for (int i = 0; i < 24; ++i)
                {
                    const float a = (float) i / 24.0f * juce::MathConstants<float>::twoPi + (float) time * 0.06f;
                    const float r1 = sr + ((i % 2) ? 4.0f : 7.0f);
                    g.drawLine (l.x + sr * std::sin (a), l.y - sr * std::cos (a), l.x + r1 * std::sin (a), l.y - r1 * std::cos (a), 1.0f);
                }
                juce::Path pent;
                for (int i = 0; i <= 5; ++i)
                {
                    const float a = (float) ((i * 2) % 5) / 5.0f * juce::MathConstants<float>::twoPi - juce::MathConstants<float>::halfPi - (float) time * 0.04f;
                    const float x = l.x + std::cos (a) * sr * 0.85f, y = l.y + std::sin (a) * sr * 0.85f;
                    if (i == 0) pent.startNewSubPath (x, y); else pent.lineTo (x, y);
                }
                g.setColour (skc::brass.withAlpha (0.35f + 0.4f * inNow));
                g.strokePath (pent, juce::PathStrokeType (1.0f));
            }
            if (sk::motion::on())
                for (const float r : ripple)
                    if (r < 1.0f)
                    {
                        const float rr = 16.0f + r * 120.0f;
                        g.setColour (skc::brass.withAlpha (0.32f * (1.0f - r) * (1.0f - r)));
                        g.drawEllipse (l.x - rr, l.y - rr, rr * 2.0f, rr * 2.0f, 1.2f);
                    }
            if (inNow > 0.02f)
            {
                const float pr = 14.0f + 22.0f * inNow;
                g.setColour (skc::brass.withAlpha (0.45f * inNow));
                g.drawEllipse (l.x - pr, l.y - pr, pr * 2.0f, pr * 2.0f, 1.2f);
            }
            juce::Path you;
            you.addTriangle (-10.0f, 8.0f, 10.0f, 8.0f, 0.0f, -9.0f);
            g.setColour (skc::brass);
            g.fillPath (you, juce::AffineTransform::rotation (facing).translated (l.x, l.y));
            g.setFont (skc::sans (9.5f, true));
            g.drawText (name, juce::Rectangle<float> (l.x - 40.0f, l.y + 12.0f, 80.0f, 12.0f), juce::Justification::centred, false);
        }

        // A dark box with text (hints) at the given rectangle.
        void infoBox (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, bool centred = true)
        {
            g.setColour (skc::bg.withAlpha (0.82f));
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (skc::dim);
            g.setFont (skc::sans (10.0f));
            g.drawFittedText (text, r.toNearestInt().reduced (8, 0), centred ? juce::Justification::centred : juce::Justification::centredLeft, 2, 0.8f);
        }

        struct LegendItem { juce::Colour c; float r; bool ring; juce::String text; };

        void legend (juce::Graphics& g, juce::Point<float> at, std::initializer_list<LegendItem> items)
        {
            g.setFont (skc::sans (10.0f));
            float w = 10.0f;
            for (auto& it : items) w += it.r * 2.0f + 5.0f + juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), it.text) + 12.0f;
            const juce::Rectangle<float> leg (at.x, at.y, w, 24.0f);
            g.setColour (skc::bg.withAlpha (0.82f));
            g.fillRoundedRectangle (leg, 6.0f);
            float x = leg.getX() + 10.0f;
            for (auto& it : items)
            {
                g.setColour (it.c);
                if (it.ring) g.drawEllipse (x, leg.getCentreY() - it.r, it.r * 2.0f, it.r * 2.0f, 1.6f);
                else g.fillEllipse (x, leg.getCentreY() - it.r, it.r * 2.0f, it.r * 2.0f);
                g.setColour (skc::dim);
                const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), it.text);
                g.drawText (it.text, juce::Rectangle<float> (x + it.r * 2.0f + 5.0f, leg.getY(), tw + 4.0f, leg.getHeight()), juce::Justification::centredLeft, false);
                x += it.r * 2.0f + 5.0f + tw + 12.0f;
            }
        }

        void glow (juce::Graphics& g, juce::Point<float> p, float radius, juce::Colour c, float alpha)
        {
            if (alpha <= 0.005f) return;
            g.setGradientFill (juce::ColourGradient (c.withAlpha (juce::jlimit (0.0f, 1.0f, alpha)), p.x, p.y, c.withAlpha (0.0f), p.x + radius, p.y, true));
            g.fillEllipse (p.x - radius, p.y - radius, radius * 2.0f, radius * 2.0f);
        }

        // Starts a drag gesture over two parameters (vertical, horizontal).
        void dragBegin (int vParam, int hParam)
        {
            dragV = vParam; dragH = hParam;
            dragV0 = vParam >= 0 ? param (vParam) : 0.0f;
            dragH0 = hParam >= 0 ? param (hParam) : 0.0f;
            for (int i : { dragV, dragH })
                if (i >= 0) if (auto* p = proc.state->getParameter (proc.info (i).id)) p->beginChangeGesture();
        }
        void dragSet (int index, float plain)
        {
            if (index < 0) return;
            const auto& in = proc.info (index);
            if (auto* p = proc.state->getParameter (in.id)) p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (in.lo, in.hi, plain)));
        }
        void dragEnd()
        {
            for (int i : { dragV, dragH })
                if (i >= 0) if (auto* p = proc.state->getParameter (proc.info (i).id)) p->endChangeGesture();
            dragV = dragH = -1;
        }
        void resetParams (std::initializer_list<int> ids)
        {
            for (int i : ids)
                if (auto* p = proc.state->getParameter (proc.info (i).id))
                {
                    p->beginChangeGesture();
                    p->setValueNotifyingHost (p->getDefaultValue());
                    p->endChangeGesture();
                }
        }

        SkProcessorBase& proc;
        double time = 0.0;
        float inRef = 0.05f, outRef = 0.05f, inNow = 0.0f, outNow = 0.0f;
        float inSm = 0.0f, outSm = 0.0f, inPrev = 0.0f, rippleCool = 0.0f;   // (motion: smoothed levels, onset ripples)
        std::array<float, 4> ripple { 1.0f, 1.0f, 1.0f, 1.0f };
        sk::motion::Motes motes;
        int dragV = -1, dragH = -1;
        float dragV0 = 0.0f, dragH0 = 0.0f;
        juce::Point<float> dragStart;
    };

    //==========================================================================
    struct EditorSpec
    {
        juce::String grimoireTitleA, grimoireTitleB, grimoireTagline;
        juce::String classicTitle, classicTagline;
        juce::StringArray tabs;   // up to 8 (the tab strip divides the panel: six need short names, seven or eight squeeze them)
        Emblem emblem = Emblem::none;
        int frame = 0;            // 0 = war table (the original plugins), 1 = Batch II codex, 2 = Book II chassis, 3 = the rack
        juce::String book = "BOOK II";   // the codex ribbon (Batch III: "BOOK III")
    };

    // The leylines of the rack: mana flowing from each module's Out jack to the next one's In jack. A soft glow, a dark bed and a
    // coloured core run along each curve, and motes of light travel down it, faster and brighter with the sound. With
    // animation off (SkMotion) the motes stand still.
    class Leylines : public juce::Component, private juce::Timer
    {
    public:
        struct Link { juce::Point<float> from, to; juce::Colour a, b; };

        explicit Leylines (std::function<float()> levelFn) : level (std::move (levelFn))
        {
            setInterceptsMouseClicks (false, false);
            setOpaque (false);
            startTimerHz (30);
        }
        ~Leylines() override { stopTimer(); }

        void setLinks (std::vector<Link> l) { links = std::move (l); repaint(); }

        void paint (juce::Graphics& g) override
        {
            const float lv = level != nullptr ? juce::jlimit (0.0f, 1.0f, level()) : 0.0f;
            int idx = 0;
            for (const auto& l : links)
            {
                const float bow = 8.0f + (float) (idx % 2) * 5.0f;
                juce::Path p;
                p.startNewSubPath (l.from);
                p.cubicTo (bow, l.from.y + 12.0f, bow, l.to.y - 12.0f, l.to.x, l.to.y);
                const auto mid = l.a.interpolatedWith (l.b, 0.5f);

                g.setColour (mid.withAlpha (0.10f + 0.16f * lv));   // the glow
                g.strokePath (p, juce::PathStrokeType (11.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour (skc::bg);                                // the bed
                g.strokePath (p, juce::PathStrokeType (4.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setGradientFill (juce::ColourGradient (l.a.withAlpha (0.55f + 0.4f * lv), l.from, l.b.withAlpha (0.55f + 0.4f * lv), l.to, false));
                g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

                const float len = p.getLength();
                constexpr int motes = 6;
                for (int k = 0; k < motes; ++k)
                {
                    const float t = std::fmod (phase + (float) k / (float) motes + 0.17f * (float) idx, 1.0f);
                    const auto pt = p.getPointAlongPath (t * len);
                    const float a = std::sin (t * juce::MathConstants<float>::pi);
                    const float rr = 2.4f + 1.6f * lv;
                    const auto c = mid.interpolatedWith (skc::spark, 0.55f);
                    g.setGradientFill (juce::ColourGradient (c.withAlpha (0.55f * a), pt.x, pt.y, c.withAlpha (0.0f), pt.x + rr * 3.2f, pt.y, true));
                    g.fillEllipse (pt.x - rr * 3.2f, pt.y - rr * 3.2f, rr * 6.4f, rr * 6.4f);
                    g.setColour (skc::spark.withAlpha (0.9f * a));
                    g.fillEllipse (pt.x - rr * 0.5f, pt.y - rr * 0.5f, rr, rr);
                }
                ++idx;
            }
        }

    private:
        void timerCallback() override
        {
            if (! sk::motion::on() || links.empty()) return;
            const float lv = level != nullptr ? juce::jlimit (0.0f, 1.0f, level()) : 0.0f;
            phase = std::fmod (phase + (0.30f + 0.9f * lv) / 30.0f, 1.0f);
            repaint();
        }

        std::function<float()> level;
        std::vector<Link> links;
        float phase = 0.0f;
    };

    // The shared editor frame (Warband's layout, with a sigil-knob strip).
    // Small curved-arrow button (Undo / Redo).
    class ArrowButton : public juce::Button
    {
    public:
        ArrowButton (bool redoArrow) : juce::Button (redoArrow ? "Redo" : "Undo"), redo (redoArrow) {}
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto b = getLocalBounds().toFloat().reduced (0.5f);
            if (grimoire::on())
            {
                if (over || down) { g.setColour (skc::brass.withAlpha (down ? 0.3f : 0.15f)); g.fillRoundedRectangle (b, 2.0f); }
                g.setColour (skc::brass.withAlpha (isEnabled() ? 1.0f : 0.35f));
                g.drawRoundedRectangle (b, 2.0f, 1.0f);
            }
            else
            {
                g.setColour (over ? skc::panel.brighter (0.1f) : skc::panel);
                g.fillRoundedRectangle (b, 5.0f);
                g.setColour (skc::border);
                g.drawRoundedRectangle (b, 5.0f, 1.0f);
            }
            const auto c = b.getCentre();
            const float d = redo ? -1.0f : 1.0f;   // mirror for Redo
            auto P = [&] (float x, float y) { return juce::Point<float> (c.x + d * x, c.y + y); };
            juce::Path arc;
            arc.startNewSubPath (P (-4.0f, -3.5f));
            arc.lineTo (P (1.5f, -3.5f));
            arc.quadraticTo (P (7.0f, -3.5f), P (7.0f, 1.5f));
            arc.quadraticTo (P (7.0f, 6.5f), P (1.5f, 6.5f));
            arc.lineTo (P (-3.0f, 6.5f));
            juce::Path head;
            head.addTriangle (P (-8.5f, -3.5f), P (-3.5f, -8.0f), P (-3.5f, 1.0f));
            g.setColour ((grimoire::on() ? skc::brass : skc::text).withAlpha (isEnabled() ? 1.0f : 0.3f));
            g.strokePath (arc, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.fillPath (head);
        }
    private:
        bool redo;
    };

    class Editor : public juce::Component, private juce::Timer, private grimoire::Listener
    {
    public:
        static constexpr int kW = 900, kH = 624, footY = 546;
        static constexpr int rkW = 1140, rkH = 680;   // the rack (frame 3) is a larger window
        int W() const { return skc::rack ? rkW : kW; }
        int H() const { return skc::rack ? rkH : kH; }
        static inline const juce::Rectangle<int> mapRect   { 20, 64, 540, 472 };
        static inline const juce::Rectangle<int> panelRect { 578, 64, 302, 472 };
        static constexpr int knobH = 108, pagesY = 64 + knobH + 42, pagesH = 536 - pagesY;
        // Batch II codex frame: pages on the left, the map on the right, gem knobs under the map
        static inline const juce::Rectangle<int> cxPanel { 20, 64, 302, 472 };
        static inline const juce::Rectangle<int> cxMap   { 340, 64, 540, 340 };
        static inline const juce::Rectangle<int> cxKnobs { 340, 412, 540, 124 };

        Editor (SkProcessorBase& p, EditorSpec s)
            : proc (p), spec (std::move (s)), presetBar (p)
        {
            skc::codex = spec.frame >= 1;
            skc::chassis = spec.frame == 2;
            skc::rack = spec.frame == 3;
            if (skc::chassis || skc::rack) grimoire::currentRef() = grimoire::Style::grimoire;   // the chassis is always Dusk (not saved: the Classic / Grimoire choice of other plugins is left alone)
            licenseButton.onClick = [this]
            {
                sk::lic::showDialog (*this, juce::String (proc.getName()),
                                     [this] (const juce::String& k) { return proc.activateLicense (k); },
                                     [this] { licenseButton.setVisible (false); });
            };
            licenseButton.setTooltip ("This copy isn't activated: every 50 seconds the sound goes silent for 5 seconds. Click to enter your key.");
            proc.recheckLicense();
            addChildComponent (licenseButton);
            licenseButton.setVisible (! proc.licensed.load());
            undoButton.onClick = [this] { stepUndo (true); };
            redoButton.onClick = [this] { stepUndo (false); };
            undoButton.setTooltip ("Undo (Ctrl/Cmd + Z)");
            redoButton.setTooltip ("Redo (Ctrl/Cmd + Shift + Z)");
            addAndMakeVisible (undoButton);
            addAndMakeVisible (redoButton);
            setWantsKeyboardFocus (true);
            addMouseListener (this, true);   // to know when you touched something (for Undo)
            skc::applyStyle();
            lnf.refresh();
            setLookAndFeel (&lnf);
            sk::motion::currentLook() = sk::motion::lookFor (proc.getName());   // this plugin's animated graphics (see SkMotion.h)
            ambient.setLook (sk::motion::currentLook());
            addAndMakeVisible (ambient);   // (first: it sits behind everything)
            addChildComponent (styleSwitch);
            styleSwitch.setVisible (! (skc::chassis || skc::rack));
            if (skc::rack)
            {
                leylines = std::make_unique<Leylines> ([this] { return juce::jlimit (0.0f, 1.0f, std::sqrt (proc.envAgo (0.0f, true)) * 1.4f); });
                addAndMakeVisible (*leylines);
                addAndMakeVisible (settingsButton);
                settingsButton.onClick = [this] { setSettingsOpen (! settingsOpen); };
                settingsButton.setTooltip ("The other controls of this plugin: pages of sliders and switches.");
            }
            addAndMakeVisible (presetBar);
            helpButton.accent = [] { return skc::brass; };
            helpButton.ink    = [] { return skc::text; };
            helpButton.edge   = [] { return skc::line; };
            helpButton.fill   = [] { return skc::panel; };
            addAndMakeVisible (helpButton);
            addAndMakeVisible (bypassButton);
            bypassButton.setClickingTogglesState (true);
            bypassAtt = std::make_unique<juce::ButtonParameterAttachment> (*proc.state->getParameter ("bypass"), bypassButton, nullptr);

            numTabs = juce::jlimit (1, maxTabs, spec.tabs.size());
            for (int i = 0; i < numTabs; ++i)
            {
                tabs[(size_t) i] = std::make_unique<TextButton> (spec.tabs[i], true);
                tabs[(size_t) i]->onClick = [this, i] { showTab (i); };
                addAndMakeVisible (*tabs[(size_t) i]);
                if (skc::chassis)
                {
                    addChildComponent (viewports[(size_t) i]);
                    viewports[(size_t) i].setViewedComponent (&pages[(size_t) i], false);
                    viewports[(size_t) i].setScrollBarsShown (true, false);
                    viewports[(size_t) i].setScrollBarThickness (6);
                    pages[(size_t) i].setVisible (true);
                }
                else addChildComponent (pages[(size_t) i]);
            }

            presetBar.onSelect = [this] (int i) { proc.applyPreset (i); presetBar.setState (i, false); };
            presetBar.setState (proc.getPresetIndex(), proc.presetIsEdited());
        }

        ~Editor() override
        {
            stopTimer();
            setLookAndFeel (nullptr);
        }

        //======================================================================
        // Building helpers for derived editors (call in the constructor).
        void setMap (juce::Component& m) { map = &m; addAndMakeVisible (m); }

        void heading (int page, const juce::String& text)
        {
            auto& pg = pages[(size_t) page];
            if (pg.cursor > 0) pg.cursor += 6;
            pg.addHeading (text, pg.cursor);
            pg.cursor += 24;
        }

        Row* row (int page, int param, const juce::String& label = {})
        {
            auto r = std::make_unique<Row> (proc, param, label);
            return place (page, std::move (r), 22, 26);
        }

        ToggleRow* toggle (int page, int param, const juce::String& label = {})
        {
            auto r = std::make_unique<ToggleRow> (proc, param, label);
            return place (page, std::move (r), 22, 26);
        }

        ChoiceGrid* choices (int page, int param, int cols)
        {
            const int n = proc.info (param).numChoices;
            const int h = 25 * ((n + cols - 1) / cols);
            auto r = std::make_unique<ChoiceGrid> (proc, param, cols);
            return place (page, std::move (r), h, h + 6);
        }

        Note* note (int page, const juce::String& text, int lines)
        {
            auto r = std::make_unique<Note> (text);
            const int h = lines * 15 + 2;
            return place (page, std::move (r), h, h + 4);
        }

        // any component of the plugin's own on a page (owned by the editor)
        template <class C>
        C* custom (int page, std::unique_ptr<C> c, int h) { return place (page, std::move (c), h, h + 4); }

        TextButton* button (int page, const juce::String& text, std::function<void()> onClick)
        {
            auto r = std::make_unique<TextButton> (text);
            r->onClick = std::move (onClick);
            return place (page, std::move (r), 28, 34);
        }

        Knob* knob (int param, const juce::String& label = {})
        {
            auto k = std::make_unique<Knob> (proc, param, label);
            addAndMakeVisible (*k);
            knobs.push_back (std::move (k));
            return knobs.back().get();
        }

        // ---- frame 3, the rack: modules (a row each: name, four or so knobs, a small glass) ----
        struct RackModule
        {
            juce::String name, sub;
            juce::Colour colour;
            std::vector<std::unique_ptr<Knob>> knobs;
            juce::Rectangle<int> rect, glass;
        };

        int addModule (const juce::String& name, const juce::String& sub, juce::Colour colour)
        {
            auto m = std::make_unique<RackModule>();
            m->name = name; m->sub = sub; m->colour = colour;
            rackMods.push_back (std::move (m));
            return (int) rackMods.size() - 1;
        }

        Knob* moduleKnob (int mod, int param, const juce::String& label = {})
        {
            auto k = std::make_unique<Knob> (proc, param, label);
            k->setCompact (rackMods[(size_t) mod]->colour);
            addAndMakeVisible (*k);
            rackMods[(size_t) mod]->knobs.push_back (std::move (k));
            return rackMods[(size_t) mod]->knobs.back().get();
        }

        // The pages (tabs) of a rack plugin sit behind the SETTINGS button.
        void setSettingsOpen (bool open)
        {
            settingsOpen = open;
            settingsButton.setButtonText (open ? "MODULES" : "SETTINGS");
            for (auto& m : rackMods) for (auto& k : m->knobs) k->setVisible (! open);
            for (int i = 0; i < numTabs; ++i)
            {
                tabs[(size_t) i]->setVisible (open);
                pages[(size_t) i].setVisible (open && i == rackTab);
            }
            if (leylines != nullptr) leylines->setVisible (! open);
            layoutRack();
            repaint();
        }

        // The shared "Listening" controls: headphones (binaural) and the LFE send.
        void outputSection (int page)
        {
            heading (page, "LISTENING & RENDERING");
            headphonesRow = toggle (page, proc.headphonesParam(), "Headphones (Binaural)");
            lfeRow = row (page, proc.lfeParam(), "LFE Send");
            toggle (page, proc.lockParam(), "Lock Randomness (repeatable)");
        }

        bool locked() const { return proc.getParam (proc.lockParam()) > 0.5f; }

        // Show one of the pages (e.g. the settings of the game you're playing).
        void selectTab (int index) { if (juce::isPositiveAndBelow (index, numTabs)) showTab (index); }

        void finish()
        {
            ambient.toBack();
            showTab (0);
            if (skc::rack) setSettingsOpen (false);
            setSize (W(), H());
            sk::motion::decorateSliders (*this);   // shift = fine control on every slider
            startTimerHz (10);
        }

    protected:
        // Per-plugin hooks
        virtual void tick() {}
        // frame 3: draw the small glass of module `mod` into `r`
        virtual void paintModuleGlass (juce::Graphics& g, juce::Rectangle<float> r, int mod) { juce::ignoreUnused (g, r, mod); }
        virtual void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
        {
            juce::ignoreUnused (labels, values, rightLabel, rightValue);
        }

        juce::String fmt (int param) const { return skc::formatValue (proc.info (param), proc.getParam (param)); }

        SkProcessorBase& proc;

    private:
        template <class C>
        C* place (int page, std::unique_ptr<C> c, int h, int advance)
        {
            auto& pg = pages[(size_t) page];
            c->setBounds (0, pg.cursor, panelRect.getWidth(), h);
            pg.addAndMakeVisible (*c);
            pg.cursor += advance;
            jassert (pg.cursor <= ((skc::codex || knobs.empty()) ? 440 : pagesH + 4));
            auto* raw = c.get();
            owned.push_back (std::unique_ptr<juce::Component> (c.release()));
            return raw;
        }

        void showTab (int index)
        {
            if (skc::rack)
            {
                rackTab = index;
                for (int i = 0; i < numTabs; ++i)
                {
                    tabs[(size_t) i]->setToggleState (i == index, juce::dontSendNotification);
                    pages[(size_t) i].setAlpha (1.0f);
                    pages[(size_t) i].setVisible (settingsOpen && i == index);
                }
                started = true;
                return;
            }
            if (skc::chassis)
            {
                activeTab = index;
                for (int i = 0; i < numTabs; ++i)
                {
                    tabs[(size_t) i]->setToggleState (i == index, juce::dontSendNotification);
                    viewports[(size_t) i].setVisible (i == index);
                }
                started = true;
                layoutChassis();
                repaint();
                return;
            }
            for (int i = 0; i < numTabs; ++i)
            {
                tabs[(size_t) i]->setToggleState (i == index, juce::dontSendNotification);
                if (i != index) pages[(size_t) i].setVisible (false);
            }
            // the new page fades in (90 ms)
            if (sk::motion::on() && started && ! pages[(size_t) index].isVisible())
                juce::Desktop::getInstance().getAnimator().fadeIn (&pages[(size_t) index], 90);
            else
            {
                pages[(size_t) index].setAlpha (1.0f);
                pages[(size_t) index].setVisible (true);
            }
            started = true;
        }

        // ---- Undo / Redo: parameter snapshots, taken when a gesture in here ends ----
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
            if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) return;   // mid-gesture
            if (juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0) { touchTicks = 30; return; }
            if (cur != snap)
            {
                if (touchTicks > 0)
                {
                    proc.undoStack.push_back (snap);
                    if (proc.undoStack.size() > 100) proc.undoStack.erase (proc.undoStack.begin());
                    proc.redoStack.clear();
                }
                snap = cur;   // (automation and host changes fold in silently)
            }
            if (touchTicks > 0) --touchTicks;
            undoButton.setEnabled (! proc.undoStack.empty());
            redoButton.setEnabled (! proc.redoStack.empty());
        }

        void stepUndo (bool back)
        {
            auto& from = back ? proc.undoStack : proc.redoStack;
            auto& to = back ? proc.redoStack : proc.undoStack;
            if (from.empty()) return;
            const auto target = from.back();
            from.pop_back();
            to.push_back (snapshot());
            for (int i = 0; i < (int) target.size(); ++i)
                if (target[(size_t) i] != proc.getParam (i)) proc.setParamFromUi (i, target[(size_t) i]);
            proc.undoSnap = snapshot();
            touchTicks = 0;
            undoButton.setEnabled (! proc.undoStack.empty());
            redoButton.setEnabled (! proc.redoStack.empty());
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.eventComponent != &undoButton && e.eventComponent != &redoButton) touchTicks = 30;
        }

        bool keyPressed (const juce::KeyPress& k) override
        {
            const auto m = k.getModifiers();
            if (m.isCommandDown() && (k.getKeyCode() == 'Z' || k.getKeyCode() == 'z')) { stepUndo (! m.isShiftDown()); return true; }
            if (m.isCommandDown() && (k.getKeyCode() == 'Y' || k.getKeyCode() == 'y')) { stepUndo (false); return true; }
            return false;
        }

        void timerCallback() override
        {
            trackUndo();
            presetBar.setState (proc.getPresetIndex(), proc.presetIsEdited());
            const int mode = proc.getOutputMode();
            const bool surround = mode >= 2;
            if (lfeRow != nullptr) lfeRow->setDimmed (! surround, "5.1 / 7.1 only");
            if (headphonesRow != nullptr)
            {
                headphonesRow->setAlpha (surround ? 0.4f : 1.0f);
                headphonesRow->setInterceptsMouseClicks (! surround, ! surround);
            }
            tick();
            if (skc::rack) repaint(); else repaint (0, footY - 6, kW, kH - footY + 6);
        }

        void styleChanged() override
        {
            skc::applyStyle();
            lnf.refresh();
            repaint();
            for (auto* c : getChildren()) c->repaint();
            for (auto& p : pages)
                for (auto* c : p.getChildren()) c->repaint();
        }

        void resized() override
        {
            ambient.setBounds (getLocalBounds());
            ambient.setGlow (skc::codex ? juce::Point<float> (42.0f, 33.0f) : juce::Point<float> (33.0f, 30.0f), 44.0f);
            presetBar.setBounds (W() - 20 - 270, 18, 270, 30);
            helpButton.setBounds (W() - 20 - 270 - 4 - 26, 20, 26, 26);
            bypassButton.setBounds (helpButton.getX() - 6 - 66, 18, 66, 30);
            redoButton.setBounds (bypassButton.getX() - 8 - 30, 18, 30, 30);
            licenseButton.setBounds (20, H() - 33, 200, 22);
            undoButton.setBounds (redoButton.getX() - 4 - 30, 18, 30, 30);
            styleSwitch.setBounds (430, footY + 9, 140, 24);

            if (skc::rack) { layoutRack(); return; }

            if (skc::codex)
            {
                if (map != nullptr) map->setBounds (cxMap);
                const int nk = (int) knobs.size();
                if (nk > 0)
                {
                    const int kw = cxKnobs.getWidth() / nk;
                    for (int i = 0; i < nk; ++i)
                        knobs[(size_t) i]->setBounds (cxKnobs.getX() + i * kw, cxKnobs.getY(), kw, cxKnobs.getHeight());
                }
                if (skc::chassis) { layoutChassis(); return; }
                const int tabW = cxPanel.getWidth() / numTabs;
                for (int i = 0; i < numTabs; ++i)
                    tabs[(size_t) i]->setBounds (cxPanel.getX() + i * tabW, cxPanel.getY(), tabW, 28);
                for (auto& page : pages)
                    page.setBounds (cxPanel.getX(), cxPanel.getY() + 40, cxPanel.getWidth(), cxPanel.getHeight() - 40);
                return;
            }

            if (map != nullptr) map->setBounds (mapRect);

            const int nk = (int) knobs.size();
            if (nk > 0)
            {
                const int kw = panelRect.getWidth() / nk;
                for (int i = 0; i < nk; ++i)
                    knobs[(size_t) i]->setBounds (panelRect.getX() + i * kw, panelRect.getY(), kw, knobH);
            }

            const int tabsY = panelRect.getY() + (nk > 0 ? knobH + 8 : 0);
            const int tabW = panelRect.getWidth() / numTabs;
            for (int i = 0; i < numTabs; ++i)
                tabs[(size_t) i]->setBounds (panelRect.getX() + i * tabW, tabsY, tabW, 26);
            for (auto& page : pages)
                page.setBounds (panelRect.getX(), tabsY + 36, panelRect.getWidth(), panelRect.getBottom() - tabsY - 36);
        }

        // ---- the rack (frame 3) ----
        static constexpr int rkModX = 48, rkModTop = 76, rkModH = 112, rkModStep = 122, rkModW = 520;

        void layoutRack()
        {
            if (map != nullptr) map->setBounds (584, 76, 540, 340);
            const int nk = (int) knobs.size();
            for (int i = 0; i < nk; ++i)
                knobs[(size_t) i]->setBounds (584 + i * (540 / nk), 436, 540 / nk, 124);

            const int nm = (int) rackMods.size();
            std::vector<Leylines::Link> links;
            for (int i = 0; i < nm; ++i)
            {
                auto& m = *rackMods[(size_t) i];
                m.rect = { rkModX, rkModTop + i * rkModStep, rkModW, rkModH };
                const int kn = (int) m.knobs.size();
                for (int j = 0; j < kn; ++j)
                    m.knobs[(size_t) j]->setBounds (m.rect.getX() + 14 + j * 84, m.rect.getY() + 34, 84, 76);
                const int gx = m.rect.getX() + 14 + kn * 84 + 8;
                m.glass = { gx, m.rect.getY() + 40, m.rect.getRight() - 12 - gx, 64 };
                if (i + 1 < nm)
                    links.push_back ({ { (float) rkModX, (float) (m.rect.getY() + 84 - 60) }, { (float) rkModX, (float) (rkModTop + (i + 1) * rkModStep + 40 - 60) },
                                      m.colour, rackMods[(size_t) i + 1]->colour });
            }
            if (leylines != nullptr) { leylines->setBounds (0, 60, 64, 520); leylines->setLinks (std::move (links)); }

            const int tabW = 320 / juce::jmax (1, numTabs);
            for (int i = 0; i < numTabs; ++i)
                tabs[(size_t) i]->setBounds (rkModX + i * tabW, rkModTop, tabW, 28);
            for (auto& page : pages)
                page.setBounds (rkModX, rkModTop + 40, 320, 440);
            settingsButton.setBounds (rkModX, 566, 130, 28);
            licenseButton.setBounds (190, 568, 200, 22);
        }

        void paintRackModules (juce::Graphics& g)
        {
            const auto jack = [&] (float x, float y, juce::Colour c)
            {
                g.setColour (skc::bg.darker (0.6f));
                g.fillEllipse (x - 8.0f, y - 8.0f, 16.0f, 16.0f);
                g.setColour (c.interpolatedWith (skc::line, 0.4f));
                g.drawEllipse (x - 7.5f, y - 7.5f, 15.0f, 15.0f, 1.4f);
                g.setColour (c.withAlpha (0.85f));
                g.fillEllipse (x - 2.5f, y - 2.5f, 5.0f, 5.0f);
            };

            if (! knobs.empty())   // the master plate under the glass
            {
                const auto kr = juce::Rectangle<float> (584.0f, 430.0f, 540.0f, 136.0f);
                g.setColour (skc::panel);
                g.fillRoundedRectangle (kr, 4.0f);
                g.setColour (skc::border);
                g.drawRoundedRectangle (kr.reduced (0.5f), 4.0f, 1.0f);
                const int nk = (int) knobs.size();
                g.setColour (skc::border);
                for (int i = 1; i < nk; ++i)
                {
                    const float x = kr.getX() + kr.getWidth() * (float) i / (float) nk;
                    for (float y = kr.getY() + 14.0f; y < kr.getBottom() - 14.0f; y += 4.0f) g.fillRect (x, y, 1.0f, 1.5f);
                }
            }

            if (settingsOpen)
            {
                const auto pr = juce::Rectangle<float> ((float) rkModX, (float) rkModTop, 320.0f, 480.0f);
                g.setColour (skc::panel);
                g.fillRoundedRectangle (pr, 4.0f);
                g.setColour (skc::border);
                g.drawRoundedRectangle (pr.reduced (0.5f), 4.0f, 1.0f);
                g.setColour (skc::brass.withAlpha (0.6f));
                g.fillRect (rkModX, rkModTop + 28, 320, 1);
                return;
            }

            for (const auto& mp : rackMods)
            {
                const auto& m = *mp;
                const int mi = (int) (&mp - rackMods.data());
                const auto rc = m.rect.toFloat();
                g.setGradientFill (juce::ColourGradient (skc::panel.brighter (0.05f), rc.getX(), rc.getY(), skc::bg.interpolatedWith (skc::panel, 0.5f), rc.getX(), rc.getBottom(), false));
                g.fillRoundedRectangle (rc, 4.0f);
                g.setColour (grimoire::col::bone.withAlpha (0.26f));
                g.drawRoundedRectangle (rc.reduced (0.5f), 4.0f, 1.0f);
                g.setColour (skc::bg.darker (0.3f));   // the header strip
                g.fillRoundedRectangle (rc.getX() + 1.0f, rc.getY() + 1.0f, rc.getWidth() - 2.0f, 32.0f, 3.0f);
                g.setColour (grimoire::col::bone.withAlpha (0.18f));
                g.fillRect (rc.getX() + 1.0f, rc.getY() + 33.0f, rc.getWidth() - 2.0f, 1.0f);

                g.setColour (m.colour.withAlpha (0.25f));   // the LED
                g.fillEllipse (rc.getX() + 20.0f, rc.getY() + 8.0f, 16.0f, 16.0f);
                g.setColour (m.colour);
                g.fillEllipse (rc.getX() + 25.0f, rc.getY() + 13.0f, 6.0f, 6.0f);
                const auto nf = grimoire::display (16.0f).withExtraKerningFactor (0.1f);
                g.setFont (nf);
                g.setColour (m.colour);
                g.drawText (skc::tr (m.name), (int) rc.getX() + 44, (int) rc.getY() + 4, 200, 24, juce::Justification::centredLeft, false);
                const int nw = (int) juce::GlyphArrangement::getStringWidth (nf, skc::tr (m.name));
                g.setFont (grimoire::italic (13.0f));
                g.setColour (skc::dim);
                g.drawText (skc::tr (m.sub), (int) rc.getX() + 44 + nw + 12, (int) rc.getY() + 4, 260, 24, juce::Justification::centredLeft, false);
                const juce::Rectangle<float> badge (rc.getRight() - 34.0f, rc.getY() + 6.0f, 22.0f, 22.0f);
                g.setColour (grimoire::col::bone.withAlpha (0.2f));
                g.fillRoundedRectangle (badge, 3.0f);
                g.setColour (grimoire::col::bone.withAlpha (0.65f));
                g.drawRoundedRectangle (badge.reduced (0.5f), 3.0f, 1.0f);
                g.setColour (grimoire::col::bone.brighter (0.2f));
                g.setFont (grimoire::display (13.0f));
                g.drawText (juce::String (mi + 1), badge, juce::Justification::centred, false);

                if (m.glass.getWidth() > 50)   // the small glass
                {
                    const auto gr = m.glass.toFloat();
                    g.setColour (juce::Colour (0xff09070a));
                    g.fillRoundedRectangle (gr, 5.0f);
                    g.saveState();
                    g.reduceClipRegion (m.glass);
                    paintModuleGlass (g, gr, mi);
                    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.55f), gr.getX(), gr.getY(), juce::Colours::transparentBlack, gr.getX(), gr.getY() + 14.0f, false));
                    g.fillRect (gr.withHeight (14.0f));
                    g.restoreState();
                    g.setColour (grimoire::col::bone.withAlpha (0.3f));
                    g.drawRoundedRectangle (gr.reduced (0.5f), 5.0f, 1.0f);
                }

                jack ((float) rkModX, rc.getY() + 40.0f, m.colour);   // the jacks on the edge
                jack ((float) rkModX, rc.getY() + 84.0f, m.colour);
            }
        }

        // ---- Book II chassis (frame 2) ----
        // The pages become modules: one strip per page down the left, the open one showing its controls under its strip
        // (scrolling if there are more than fit). Each strip has an In and an Out jack on its left edge; cables run Out -> next In.
        static constexpr int chX = 24, chW = 302, chTop = 64, chBottom = 536, chHead = 28, chGap = 5;

        void layoutChassis()
        {
            int y = chTop;
            for (int i = 0; i < numTabs; ++i)
            {
                tabs[(size_t) i]->setBounds (chX, y, chW, chHead);
                modTop[(size_t) i] = y;
                y += chHead;
                modBottom[(size_t) i] = y;
                bodyRect[(size_t) i] = {};
                pages[(size_t) i].setSize (chW, juce::jmax (40, pages[(size_t) i].cursor + 4));
                if (i == activeTab)
                {
                    const int later = (numTabs - 1 - i) * (chHead + chGap);
                    const int room = chBottom - y - later;   // (a gap after the card, then the strips below it, end exactly at chBottom)
                    const int h = juce::jmax (40, room - 8);   // the open module fills what the other strips leave, so the column ends level with the knob row
                    bodyRect[(size_t) i] = { chX, y, chW, h + 8 };
                    viewports[(size_t) i].setBounds (chX, y + 4, chW + 8, h);   // 8 px wider than the card: the scroll bar sits in the gap, not over the controls
                    viewports[(size_t) i].getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, skc::line);
                    y += h + 8;
                    modBottom[(size_t) i] = y;
                }
                y += chGap;
            }
        }

        void paintChassisModules (juce::Graphics& g)
        {
            // the open module's card
            for (int i = 0; i < numTabs; ++i)
            {
                const auto br = bodyRect[(size_t) i].toFloat();
                if (br.isEmpty()) continue;
                g.setColour (skc::panel);
                g.fillRoundedRectangle (br, 3.0f);
                g.setColour (skc::border);
                g.drawRoundedRectangle (br.reduced (0.5f), 3.0f, 1.0f);
                g.setColour (juce::Colours::white.withAlpha (0.04f));
                g.fillRect (br.getX() + 3.0f, br.getY() + 1.0f, br.getWidth() - 6.0f, 1.0f);
            }
            // jacks and cables (drawn under the strips' left edge, which the jacks overlap)
            const float jx = (float) chX;
            for (int i = 0; i < numTabs; ++i)
            {
                const float yIn = (float) modTop[(size_t) i] + 9.0f, yOut = (float) modBottom[(size_t) i] - 9.0f;
                if (i < numTabs - 1)
                {
                    const float yn = (float) modTop[(size_t) i + 1] + 9.0f, bow = jx - 17.0f - (float) (i % 2) * 3.0f;
                    juce::Path c;
                    c.startNewSubPath (jx, yOut);
                    c.cubicTo (bow, yOut + 8.0f, bow, yn - 8.0f, jx, yn);
                    g.setColour (skc::bg);
                    g.strokePath (c, juce::PathStrokeType (5.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                    g.setColour ((i == activeTab || i + 1 == activeTab) ? skc::brass.withAlpha (0.85f) : skc::line);
                    g.strokePath (c, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                }
                for (float y : { yIn, yOut })
                {
                    g.setColour (skc::bg);
                    g.fillEllipse (jx - 7.0f, y - 7.0f, 14.0f, 14.0f);
                    g.setColour (i == activeTab ? skc::brass : skc::border);
                    g.drawEllipse (jx - 6.5f, y - 6.5f, 13.0f, 13.0f, 1.2f);
                    g.setColour (i == activeTab ? skc::brass : skc::dim.withAlpha (0.6f));
                    g.fillEllipse (jx - 2.5f, y - 2.5f, 5.0f, 5.0f);
                }
            }
        }

        void paintCodexChrome (juce::Graphics& g)
        {
            const auto r = getLocalBounds().toFloat();
            if (grimoire::on())
            {
                g.setColour (grimoire::col::bg);
                g.fillRect (r);
                // the glow comes up from behind the map
                const auto glowC = skc::grimoireAccent().glow;
                const auto glowBox = skc::rack ? juce::Rectangle<int> (584, 76, 540, 340) : cxMap;
                g.setGradientFill (juce::ColourGradient (glowC.withAlpha (0.95f), (float) glowBox.getCentreX(), (float) glowBox.getCentreY(),
                                                         glowC.withAlpha (0.0f), (float) glowBox.getCentreX() + 470.0f, (float) glowBox.getCentreY(), true));
                g.fillRect (r);
            }
            else
                g.fillAll (skc::bg);

            if (skc::chassis || skc::rack)
            {
                // the chassis: one hairline plate with soft corners and a light top edge
                g.setColour (skc::border.withAlpha (0.8f));
                g.drawRoundedRectangle (r.reduced (5.5f), 10.0f, 1.0f);
                g.setColour (juce::Colours::white.withAlpha (0.05f));
                g.fillRect (16.0f, 7.0f, r.getWidth() - 32.0f, 1.0f);
            }
            else
            {
            // a gilt inner frame round the whole window
            g.setColour (skc::border.withAlpha (0.7f));
            g.drawRect (r.reduced (6.5f), 1.0f);
            giltCorners (g, r.reduced (6.0f), skc::brass.withAlpha (0.8f), 18.0f, 1.5f);
            }

            // the seal: the emblem inside a double ring, "II" on its rim
            const juce::Point<float> sc (42.0f, 33.0f);
            g.setColour (skc::panel);
            g.fillEllipse (sc.x - 21.0f, sc.y - 21.0f, 42.0f, 42.0f);
            g.setColour (skc::brass);
            g.drawEllipse (sc.x - 21.0f, sc.y - 21.0f, 42.0f, 42.0f, 1.4f);
            g.setColour (skc::brass.withAlpha (0.5f));
            g.drawEllipse (sc.x - 17.0f, sc.y - 17.0f, 34.0f, 34.0f, 0.8f);
            drawEmblem (g, spec.emblem, { sc.x - 11.0f, sc.y - 11.0f, 22.0f, 22.0f }, skc::brass);

            // title, with a "Book II" ribbon, and the tagline beneath
            float tw = 0.0f;
            if (grimoire::on())
            {
                juce::AttributedString t;
                t.setJustification (juce::Justification::centredLeft);
                t.append (spec.grimoireTitleA, grimoire::display (30.0f), skc::text);
                t.append (spec.grimoireTitleB, grimoire::display (30.0f), skc::brass);
                t.draw (g, { 74.0f, 4.0f, 300.0f, 36.0f });
                tw = juce::GlyphArrangement::getStringWidth (grimoire::display (30.0f), spec.grimoireTitleA + spec.grimoireTitleB);
                g.setColour (skc::dim);
                g.setFont (grimoire::italic (14.0f));
                g.drawText (spec.grimoireTagline, 75, 36, 380, 18, juce::Justification::centredLeft, false);
            }
            else
            {
                const auto tf = skc::title (21.0f).withExtraKerningFactor (0.16f);
                g.setColour (skc::brass);
                g.setFont (tf);
                g.drawText (spec.classicTitle, 74, 6, 300, 30, juce::Justification::centredLeft, false);
                tw = juce::GlyphArrangement::getStringWidth (tf, spec.classicTitle);
                g.setColour (skc::dim);
                g.setFont (skc::sans (9.5f).withExtraKerningFactor (0.22f));
                g.drawText (spec.classicTagline, 75, 36, 380, 16, juce::Justification::centredLeft, false);
            }
            const juce::Rectangle<float> rib (74.0f + tw + 12.0f, 13.0f, 50.0f + 6.0f * (float) juce::jmax (0, spec.book.length() - 7), 16.0f);
            juce::Path rp;
            rp.startNewSubPath (rib.getX(), rib.getY());
            rp.lineTo (rib.getRight(), rib.getY());
            rp.lineTo (rib.getRight() - 5.0f, rib.getCentreY());
            rp.lineTo (rib.getRight(), rib.getBottom());
            rp.lineTo (rib.getX(), rib.getBottom());
            rp.closeSubPath();
            g.setColour (skc::brass.withAlpha (0.2f));
            g.fillPath (rp);
            g.setColour (skc::brass);
            g.strokePath (rp, juce::PathStrokeType (1.0f));
            g.setFont (skc::sans (8.5f, true).withExtraKerningFactor (0.15f));
            g.drawText (spec.book, rib.withTrimmedRight (5.0f), juce::Justification::centred, false);

            // the gem-knob altar under the map
            if (! knobs.empty() && ! skc::rack)
            {
                const auto kr = cxKnobs.toFloat();
                g.setColour (skc::panel);
                g.fillRoundedRectangle (kr, 3.0f);
                g.setColour (skc::border);
                g.drawRoundedRectangle (kr.reduced (0.5f), 3.0f, 1.0f);
                if (! skc::chassis) giltCorners (g, kr.reduced (1.0f), skc::brass.withAlpha (0.7f), 9.0f, 1.2f);
                const int nk = (int) knobs.size();
                g.setColour (skc::border);
                for (int i = 1; i < nk; ++i)
                {
                    const float x = kr.getX() + kr.getWidth() * (float) i / (float) nk;
                    for (float y = kr.getY() + 14.0f; y < kr.getBottom() - 14.0f; y += 4.0f) g.fillRect (x, y, 1.0f, 1.5f);
                }
            }
            if (skc::rack) { paintRackModules (g); return; }
            if (skc::chassis) { paintChassisModules (g); return; }
            // a hairline under the bookmark tabs
            g.setColour (skc::brass.withAlpha (0.6f));
            g.fillRect (cxPanel.getX(), cxPanel.getY() + 28, cxPanel.getWidth(), 1);
        }

        void paint (juce::Graphics& g) override
        {
            brand::mark (brand::logo, { 16.0f, 10.0f, 44.0f, 48.0f });   // the seal is a link to the website (see Brand.h)
            if (skc::codex)
                paintCodexChrome (g);
            else if (grimoire::on())
            {
                // the Grimoire background, with this plugin's glow
                const auto r = getLocalBounds().toFloat();
                g.setColour (grimoire::col::bg);
                g.fillRect (r);
                const auto glowC = skc::grimoireAccent().glow;
                g.setGradientFill (juce::ColourGradient (glowC.withAlpha (0.95f), r.getCentreX(), r.getY() - r.getHeight() * 0.05f,
                                                         glowC.withAlpha (0.0f), r.getCentreX() + r.getWidth() * 0.45f, r.getY() - r.getHeight() * 0.05f, true));
                g.fillRect (r.withHeight (r.getHeight() * 0.55f));

                const float tx = 20.0f + titleIndent();
                drawEmblem (g, spec.emblem, { 20.0f, 15.0f, 30.0f, 30.0f }, skc::brass);
                juce::AttributedString t;
                t.setJustification (juce::Justification::centredLeft);
                t.append (spec.grimoireTitleA, grimoire::display (32.0f), skc::text);
                t.append (spec.grimoireTitleB, grimoire::display (32.0f), skc::brass);
                t.draw (g, { tx, 12.0f, 260.0f, 40.0f });
                const float tw = tx - 20.0f + juce::GlyphArrangement::getStringWidth (grimoire::display (32.0f), spec.grimoireTitleA + spec.grimoireTitleB);
                g.setColour (skc::dim);
                g.setFont (grimoire::italic (16.0f));
                g.drawText (spec.grimoireTagline, (int) (20.0f + tw + 14.0f), 22, 300, 24, juce::Justification::centredLeft, false);
            }
            else
            {
                g.fillAll (skc::bg);
                drawEmblem (g, spec.emblem, { 20.0f, 17.0f, 26.0f, 26.0f }, skc::brass);
                g.setColour (skc::brass);
                const auto tf = skc::title (24.0f).withExtraKerningFactor (0.18f);
                g.setFont (tf);
                const int tx = 20 + (int) titleIndent();
                g.drawText (spec.classicTitle, tx, 14, 300, 36, juce::Justification::centredLeft, false);
                const float tw = (float) (tx - 20) + juce::GlyphArrangement::getStringWidth (tf, spec.classicTitle);
                g.setColour (skc::dim);
                g.setFont (skc::sans (10.0f).withExtraKerningFactor (0.22f));
                g.drawText (spec.classicTagline, (int) (20.0f + tw + 14.0f), 27, 260, 16, juce::Justification::centredLeft, false);
            }

            // knob strip frame and tab rule
            const int nk = (int) knobs.size();
            const int tabsY = panelRect.getY() + (nk > 0 ? knobH + 8 : 0);
            if (skc::codex) {}
            else if (nk > 0)
            {
                const auto kr = juce::Rectangle<float> ((float) panelRect.getX(), (float) panelRect.getY(), (float) panelRect.getWidth(), (float) knobH);
                if (grimoire::on()) grimoire::panel (g, kr, 3.0f);
                else
                {
                    g.setColour (skc::panel);
                    g.fillRoundedRectangle (kr, 8.0f);
                    g.setColour (skc::border);
                    g.drawRoundedRectangle (kr.reduced (0.5f), 8.0f, 1.0f);
                }
            }
            g.setColour (skc::border);
            if (! skc::codex) g.fillRect (panelRect.getX(), tabsY + 27, panelRect.getWidth(), 1);

            // footer
            const int fy = skc::rack ? rkH - 78 : footY;   // the footer line
            g.fillRect (20, fy, W() - 40, 1);
            g.setFont (skc::sans (11.0f));
            juce::StringArray labels, values;
            juce::String rl, rv;
            footer (labels, values, rl, rv);
            int x = 20;
            for (int i = 0; i < labels.size() && x < 410; ++i)
            {
                g.setColour (skc::dim);
                g.drawText (labels[i], x, fy + 10, 200, 22, juce::Justification::centredLeft, false);
                const int lw = (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), labels[i]);
                g.setColour (skc::text);
                g.drawText (values[i], x + lw + 6, fy + 10, 120, 22, juce::Justification::centredLeft, false);
                const int vw = (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), values[i]);
                x += lw + 6 + vw + 18;
            }
            {
                // the output format the host has given us
                static const char* names[4] = { "STEREO", "BINAURAL", "5.1", "7.1" };
                const juce::String fmtName = names[juce::jlimit (0, 3, proc.getOutputMode())];
                const juce::Rectangle<float> badge (skc::rack ? 584.0f : 586.0f, (float) fy + 12.0f, 62.0f, 18.0f);
                g.setColour (skc::brass.withAlpha (0.15f));
                g.fillRoundedRectangle (badge, 3.0f);
                g.setColour (skc::brass);
                g.drawRoundedRectangle (badge.reduced (0.5f), 3.0f, 1.0f);
                g.setFont (skc::sans (9.5f, true));
                g.drawText (fmtName, badge, juce::Justification::centred, false);
                if (locked())
                {
                    // a small padlock: renders repeat exactly
                    const float lx = badge.getRight() + 10.0f, ly = badge.getY() + 3.0f;
                    juce::Path shackle;
                    shackle.addCentredArc (lx + 4.0f, ly + 5.0f, 3.0f, 3.5f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
                    g.strokePath (shackle, juce::PathStrokeType (1.3f));
                    g.fillRoundedRectangle (lx, ly + 5.0f, 8.0f, 7.0f, 1.0f);
                    g.drawText ("LOCKED", juce::Rectangle<float> (lx + 12.0f, badge.getY(), 50.0f, badge.getHeight()), juce::Justification::centredLeft, false);
                }
                g.setFont (skc::sans (11.0f));
            }
            if (rv.isNotEmpty())
            {
                const int vw = (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), rv) + 1;
                g.setColour (skc::brass);
                g.drawText (rv, W() - 20 - vw, fy + 10, vw, 22, juce::Justification::centredRight, false);
                g.setColour (skc::dim);
                g.drawText (rl, W() - 20 - vw - 126, fy + 10, 120, 22, juce::Justification::centredRight, false);
            }

            grimoire::credit (g, juce::Rectangle<float> (20.0f, (float) H() - 30.0f, (float) W() - 40.0f, 18.0f), skc::dim.withAlpha (0.8f),
                              juce::Justification::centred);
        }

        float titleIndent() const { return spec.emblem == Emblem::none ? 0.0f : 40.0f; }

        EditorSpec spec;
        LookAndFeel lnf;
        grimoire::StyleSwitch styleSwitch;
        grimoire::ScopedListener styleListener { *this };
        PresetBar presetBar;
        TextButton bypassButton { "BYPASS" };
        ArrowButton undoButton { false }, redoButton { true };
        TextButton licenseButton { "UNLICENSED - ENTER KEY" };
        sk::help::Button helpButton;
        sk::help::TooltipWindow tooltips { this, 650 };
        brand::Hook brandHook { *this };
        sk::motion::Ambient ambient { [] { return skc::brass; }, [this] { return juce::jlimit (0.0f, 1.0f, std::sqrt (proc.envAgo (0.0f, true)) * 1.4f); },
                                      [] { return skc::text; } };
        bool started = false;
        int touchTicks = 0;
        juce::Component* map = nullptr;
        static constexpr int maxTabs = 8;
        int numTabs = 1;
        std::array<std::unique_ptr<TextButton>, maxTabs> tabs;
        std::array<Page, maxTabs> pages;
        std::array<juce::Viewport, maxTabs> viewports;   // chassis only: each page scrolls inside its module
        std::vector<std::unique_ptr<RackModule>> rackMods;   // rack only
        std::unique_ptr<Leylines> leylines;
        TextButton settingsButton { "SETTINGS" };
        bool settingsOpen = false;
        int rackTab = 0;
        std::array<int, maxTabs> modTop {}, modBottom {};
        std::array<juce::Rectangle<int>, maxTabs> bodyRect;
        int activeTab = 0;
        std::vector<std::unique_ptr<Knob>> knobs;
        std::vector<std::unique_ptr<juce::Component>> owned;
        std::unique_ptr<juce::ButtonParameterAttachment> bypassAtt;
        Row* lfeRow = nullptr;
        ToggleRow* headphonesRow = nullptr;
    };

    //==========================================================================
    // The plugin window: holds the editor at its design size and scales it to
    // whatever size you drag the window to (fixed shape; 70 % .. 250 %). The
    // size is remembered with the project.
    class ScaledEditor : public juce::AudioProcessorEditor
    {
    public:
        ScaledEditor (SkProcessorBase& p, std::unique_ptr<juce::Component> c, int designW, int designH)
            : juce::AudioProcessorEditor (&p), proc (p), content (std::move (c)), dw (designW), dh (designH)
        {
            const float sc = juce::jlimit (0.7f, 2.5f, p.uiScale);   // (read before any resize below overwrites it)
            content->setBounds (0, 0, dw, dh);
            addAndMakeVisible (*content);
            setResizable (true, true);
            setResizeLimits ((int) (dw * 0.7f), (int) (dh * 0.7f), (int) (dw * 2.5f), (int) (dh * 2.5f));
            if (auto* cons = getConstrainer()) cons->setFixedAspectRatio ((double) dw / (double) dh);
            setSize (juce::roundToInt (dw * sc), juce::roundToInt (dh * sc));
            ready = true;
        }

        void resized() override
        {
            const float sc = (float) getWidth() / (float) dw;
            content->setTransform (juce::AffineTransform::scale (sc));
            if (ready) proc.uiScale = sc;
        }

        juce::Component& inner() { return *content; }

    private:
        SkProcessorBase& proc;
        std::unique_ptr<juce::Component> content;
        int dw, dh;
        bool ready = false;
    };

    template <class E, class P>
    juce::AudioProcessorEditor* makeEditor (P& p)
    {
        auto c = std::make_unique<E> (p);
        const int w = c->getWidth() > 0 ? c->getWidth() : Editor::kW, h = c->getHeight() > 0 ? c->getHeight() : Editor::kH;   // (a rack is larger)
        return new ScaledEditor (p, std::move (c), w, h);
    }
}
