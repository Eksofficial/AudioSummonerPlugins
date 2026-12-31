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
#include <algorithm>
#include <functional>
#include <vector>
#include <cstring>
#include "Grimoire.h"
#include "SkMotion.h"
#include "SkTactile.h"
#include "SkAnim.h"
#include "SkParams.h"
#include "SkProcessor.h"
#include "SkTipTitles.h"   // the tip card's heading from the parameter (SkHelp.h)
#include "SkCardFx.h"
#include "SkLight.h"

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
    inline juce::Colour screenBg, screenText, screenDim;   // light mode: the dark screens' own background and text
    inline juce::Colour screenPanel, screenBorder, screenLine, screenBrass;   // (parchment: the rest of the dark screens' palette, swapped in while a plate paints)
    inline juce::Colour plateBg() { return sk::lightmode::on() ? screenBg : bg; }
    inline juce::Colour tree, spark, alert, menuBg, menuHi;

    // Set by Batch II editors: the Codex frame (see the top of this file).
    inline bool codex = false;
    // Set by editors on the Hand frame (EditorSpec::frame = 2): the Codex layout with every heading drawn as a card.
    // bookNo (1 to 4) makes each book's cards, corners, seal and ribbon slightly different from the others.
    inline bool hand = false;
    // Set by editors on the wide Hand (EditorSpec::frame = 3): the map is a wide plate across the top and the cards stand in
    // a row under it, each with a numeral, a small picture, its controls and its name along the foot.
    inline bool wideHand = false;
    // Opt-in (a plugin sets it before its editor opens): the soft skin, matt dark-grey rounded panels with dark inset screens and one accent glow (Lich).
    inline bool soft = false;
    inline int softTheme = 0;       // 0 = cool blue on grey, 1 = charcoal slate in the plugin's own accent (Lich red, Vessel lilac)
    inline juce::Colour softBackColour;   // (with softBackTint) the plugin's own back colour; transparent = the Book's (bookTint)
    inline bool softBackTint = false;  // the window behind everything keeps the Book's own colour (Beastiary's wine red) instead of neutral charcoal
    inline bool softPlate = false;     // the soft skin's plate: a dark textured screen tinted by the plugin's accent (set by useSoftSkin)
    inline float softRadius = 24.0f;   // how round the soft panels are
    inline int bookNo = 2;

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

    inline void applyStyleDark();

    // Parchment light skin (docs/design-system/light-skin.md): opt-in with SK_LIGHT_PARCHMENT, and only while Light mode is on.
   #ifdef SK_LIGHT_PARCHMENT
    // (false while painting on a dark card inside a light window: the kit has then swapped skc::text to the light text, and the dark drawing applies)
    inline bool parch() { return sk::lightmode::on() && text.getPerceivedBrightness() < 0.5f; }
   #else
    inline bool parch() { return false; }
   #endif
    // Disabled / inactive controls keep about 4:1 in the parchment skin (the dark skin's 0.3 to 0.45 is too faint on paper).
    inline float dimmedAlpha (float a)
    {
       #ifdef SK_LIGHT_PARCHMENT
        if (sk::lightmode::on()) return juce::jmax (a, 0.62f);
       #endif
        return a;
    }
    inline juce::Colour parchEdge() { return juce::Colour (0xff8c7a58); }     // outlines of controls, slider tracks (about 3:1 on the paper)
    inline juce::Colour parchInk()  { return juce::Colour (0xfffdf6e6); }     // text on an accent fill
    // a raised key: soft shadow, a lit top, `edge` outline; filled with the plugin's accent when on
    inline void raisedKey (juce::Graphics& g, juce::Rectangle<float> r, float radius, bool on, bool over, bool down,
                           juce::Colour accent = brass, juce::Colour face = panel)
    {
        if (down) r = r.translated (0.0f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (down ? 0.05f : 0.12f));
        g.fillRoundedRectangle (r.translated (0.0f, 1.6f), radius);
        const auto top = on ? accent.brighter (over ? 0.25f : 0.12f) : face;
        const auto bot = on ? accent.darker (0.12f) : juce::Colour (0xffeee5cf);
        g.setGradientFill (juce::ColourGradient (top, 0.0f, r.getY(), bot, 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, radius);
        g.setColour (on ? accent.darker (0.35f) : (over ? accent : parchEdge()));
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    }
    // fine paper grain, tiled over the window
    inline const juce::Image& parchGrain()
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
}
#ifdef SK_GRIMOIRE_HAND
 #include "SkGrimoireHand.h"   // the grimoire look for a Hand window (opt-in)
#endif
namespace skc
{
    // the double rule round a window (replaces the gilt corners)
    inline void parchFrame (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (dim);                  g.drawRect (r.reduced (5.0f), 1.6f);
        g.setColour (dim.withAlpha (0.55f)); g.drawRect (r.reduced (9.0f), 0.8f);
    }
    // Light mode (SkLight.h): the same palette with its darks turned into light greys and its light text into dark grey; accents stay
    inline void applyStyle()
    {
        applyStyleDark();
        screenBg = bg; screenText = text; screenDim = dim;   // (set in Dark too: a part that always sits on the plate can use them in both looks)
        screenPanel = panel; screenBorder = border; screenLine = line; screenBrass = brass;
        if (! sk::lightmode::on()) return;
        // like the console plugins' light look: a light body with lighter cards and dark text, while the screens (the plate, the picture
        // boxes) stay dark in the plugin's own colours with their light text
       #ifdef SK_GRIMOIRE_HAND
        {
            const auto& L = sk::gm::kLight; const auto& S = sk::gm::kSlate;
            screenBg = juce::Colour (S.bg); screenText = juce::Colour (S.ink); screenDim = juce::Colour (S.dim);
            screenPanel = juce::Colour (S.card); screenBorder = juce::Colour (S.track); screenLine = juce::Colour (S.track);
            bg = juce::Colour (L.bg); panel = juce::Colour (L.card); border = juce::Colour (L.track); line = juce::Colour (L.track);
            menuBg = juce::Colour (L.panel); menuHi = juce::Colour (L.card).darker (0.08f);
            text = juce::Colour (L.ink); dim = juce::Colour (L.dim); tree = sk::lightmode::toLight (tree);
            brass = sk::gm::deeper (brass); alert = sk::gm::deeper (alert);
            return;
        }
       #endif
        tree = sk::lightmode::toLight (tree);
        bg = sk::lightmode::tone (0.66f); panel = sk::lightmode::tone (0.80f); border = sk::lightmode::tone (0.50f); line = sk::lightmode::tone (0.55f);
        menuBg = sk::lightmode::tone (0.80f); menuHi = sk::lightmode::tone (0.68f);
        text = sk::lightmode::tone (0.06f); dim = sk::lightmode::tone (0.30f);
       #ifdef SK_LIGHT_PARCHMENT
        brass = brass.darker (0.45f); alert = alert.darker (0.35f);   // the pale accents read on parchment (opt-in, SkLight.h)
       #endif
    }
    inline void applyStyleDark()
    {
        if (soft && softTheme == 1)
        {
            bg = juce::Colour (0xff131519); panel = juce::Colour (0xff1f2328); mapBg = juce::Colour (0xff1f2328); border = juce::Colour (0xff2e343b);
            line = juce::Colour (0xff343b43); text = juce::Colour (0xffd9dde2); dim = juce::Colour (0xff7d848c);
            const auto& ac = grimoireAccent();   // the plugin's own colour (Lich's red, Vessel's lilac)
            brass = ac.accent; alert = ac.accentHi; steel = juce::Colour (0xff9aa1ab); rust = ac.accent;
            tree = juce::Colour (0xff2a2f35); spark = ac.accentHi.brighter (0.4f); menuBg = juce::Colour (0xff1a1d21); menuHi = juce::Colour (0xff3a2a29);
            return;
        }
        if (soft)
        {
            bg = juce::Colour (0xff161719); panel = juce::Colour (0xff2b2c30); mapBg = juce::Colour (0xff1a1b1e); border = juce::Colour (0xff3d3e43);
            line = juce::Colour (0xff3d3e43); text = juce::Colour (0xffe9eaed); dim = juce::Colour (0xff8f9299);
            brass = juce::Colour (0xff7c9cff); alert = juce::Colour (0xffa8bdff); steel = juce::Colour (0xff9aa1ad); rust = juce::Colour (0xffe0786b);
            tree = juce::Colour (0xff34353a); spark = juce::Colour (0xffdfe6ff); menuBg = juce::Colour (0xff222327); menuHi = juce::Colour (0xff34363c);
            return;
        }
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

    // One line for a plugin's createEditor: the soft skin in the plugin's own accent (call after its palette is set).
    inline void useSoftSkin() { soft = true; softTheme = 1; softRadius = 10.0f; softPlate = true; softBackTint = true; }

    // Faint procedural runes, engraved into a surface: lines of short "words" cut from a small alphabet of stroke shapes (the same every time for the same
    // place), each a dark groove with a lit lower edge. `tint` is the plugin's accent mixed in very slightly; `strength` 1 is the card's own, 1.6 the plate's.
    inline void softRunes (juce::Graphics& g, juce::Rectangle<float> r, juce::uint32 seed, float strength = 1.0f, juce::Colour tint = juce::Colours::transparentBlack)
    {
        if (sk::lightmode::on()) return;   // light mode has no engraved runes
        auto h32 = [] (juce::uint32 x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; };
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (r.toNearestInt());
        juce::Path groove;
        // a sigil in the manner of old alchemical marks: a stem (mostly) carrying two or three signs (ring, ring with a dot or a cross, triangle either
        // way, cup, cap, crossbar, plus, diamond, zigzag, trident) and sometimes a curl or a small loop on one side. Drawn on a 1 wide, 2 tall grid.
        auto addRune = [&] (juce::uint32 gs, juce::Point<float> c, float sz, float ang)
        {
            juce::uint32 q = h32 (gs * 2654435761u + 11u);
            auto rq = [&] { q = h32 (q + 0x9e3779b9u); return (float) (q >> 8) / 16777216.0f; };
            juce::Path one;
            auto L = [&] (float x1, float y1, float x2, float y2) { one.startNewSubPath (x1, y1); one.lineTo (x2, y2); };
            auto arc = [&] (float cx, float cy, float rr, float a0, float a1)   // degrees, y down
            {
                one.startNewSubPath (cx + rr * std::cos (juce::degreesToRadians (a0)), cy + rr * std::sin (juce::degreesToRadians (a0)));
                for (int i = 1; i <= 14; ++i)
                {
                    const float a = juce::degreesToRadians (a0 + (a1 - a0) * (float) i / 14.0f);
                    one.lineTo (cx + rr * std::cos (a), cy + rr * std::sin (a));
                }
            };
            auto poly = [&] (std::initializer_list<float> v)
            {
                const float* p = v.begin(); one.startNewSubPath (p[0], p[1]);
                for (size_t i = 2; i + 1 < v.size(); i += 2) one.lineTo (p[i], p[i + 1]);
            };
            if (rq() < 0.88f) { const float y0 = rq() * 0.25f; L (0, y0, 0, 1.75f + rq() * 0.25f); }
            const int nn = 2 + (int) (rq() * 1.99f);
            float ys[3] = { 0.35f, 1.0f, 1.65f };
            if (nn == 2) { const int drop = (int) (rq() * 2.99f) % 3; for (int i = drop; i < 2; ++i) ys[i] = ys[i + 1]; }
            for (int k = 0; k < nn; ++k)
            {
                const float y = ys[k];
                switch ((int) (rq() * 13.0f) % 13)
                {
                    case 0:  arc (0, y, 0.26f, 0, 360); break;
                    case 1:  arc (0, y, 0.26f, 0, 360); arc (0, y, 0.05f, 0, 360); break;
                    case 2:  arc (0, y, 0.28f, 0, 360); L (-0.28f, y, 0.28f, y); L (0, y - 0.28f, 0, y + 0.28f); break;
                    case 3:  poly ({ -0.32f, y - 0.2f, 0.32f, y - 0.2f, 0, y + 0.28f, -0.32f, y - 0.2f }); break;
                    case 4:  poly ({ -0.32f, y + 0.2f, 0.32f, y + 0.2f, 0, y - 0.28f, -0.32f, y + 0.2f }); break;
                    case 5:  arc (0, y - 0.1f, 0.34f, 10, 170); break;
                    case 6:  arc (0, y + 0.1f, 0.34f, 190, 350); break;
                    case 7:  L (-0.4f, y, 0.4f, y); break;
                    case 8:  L (-0.22f, y, 0.22f, y); L (0, y - 0.22f, 0, y + 0.22f); break;
                    case 9:  { const float s9 = rq() < 0.5f ? 1.0f : -1.0f;
                               one.startNewSubPath (s9 * 0.22f + s9 * 0.03f, y);
                               for (int i = 1; i <= 30; ++i) { const float t = (float) i / 30.0f, rr = 0.03f + 0.2f * t;
                                   one.lineTo (s9 * 0.22f + s9 * rr * std::cos (t * 9.0f), y + rr * std::sin (t * 9.0f)); } } break;
                    case 10: poly ({ 0, y - 0.28f, 0.26f, y, 0, y + 0.28f, -0.26f, y, 0, y - 0.28f }); break;
                    case 11: poly ({ -0.3f, y - 0.2f, 0.3f, y - 0.07f, -0.3f, y + 0.07f, 0.3f, y + 0.2f }); break;
                    default: arc (0, y - 0.05f, 0.32f, 180, 360); L (-0.32f, y - 0.05f, -0.32f, y - 0.3f); L (0.32f, y - 0.05f, 0.32f, y - 0.3f); break;
                }
            }
            if (rq() < 0.4f)
            {
                const float y = ys[(int) (rq() * (float) nn) % nn], s9 = rq() < 0.5f ? 1.0f : -1.0f;
                L (0, y, s9 * 0.2f, y); arc (s9 * 0.34f, y, 0.14f, 0, 360);
            }
            one.applyTransform (juce::AffineTransform::translation (0.0f, -1.0f).scaled (sz * 0.5f, sz * 0.5f).rotated (ang).translated (c.x, c.y));
            groove.addPath (one);
        };
        juce::uint32 rs = h32 (seed);
        auto rnd = [&] { rs = h32 (rs + 0x9e3779b9u); return (float) (rs >> 8) / 16777216.0f; };
        // a few lone runes (or a pair) scattered over the panel, each turned any way
        const int n = juce::jmax (4, (int) (r.getWidth() * r.getHeight() / 7700.0f));
        for (int k = 0; k < n; ++k)
        {
            const juce::Point<float> c (r.getX() + 24.0f + rnd() * (r.getWidth() - 48.0f), r.getY() + 24.0f + rnd() * (r.getHeight() - 48.0f));
            const int pair = rnd() < 0.3f ? 2 : 1;
            const float ang0 = rnd() * juce::MathConstants<float>::twoPi;
            for (int q = 0; q < pair; ++q)
            {
                const juce::uint32 gs = (juce::uint32) (rnd() * 16777216.0f);
                addRune (gs, { c.x + (float) q * 54.0f * std::cos (ang0), c.y + (float) q * 54.0f * std::sin (ang0) }, 39.0f + rnd() * 23.4f, rnd() * juce::MathConstants<float>::twoPi);
            }
        }
        // and, on some panels, a ritual circle cut into a corner: two rings, ticks, a ring of runes, cropped by the edge
        if ((h32 (seed + 77u) & 1u) == 0u && r.getWidth() > 100.0f)
        {
            const float rad = 34.0f;
            const juce::Point<float> c ((h32 (seed + 5u) & 1u) ? r.getX() + 6.0f : r.getRight() - 6.0f, (h32 (seed + 9u) & 1u) ? r.getY() + 6.0f : r.getBottom() - 6.0f);
            groove.addEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f);
            groove.addEllipse (c.x - rad * 0.74f, c.y - rad * 0.74f, rad * 1.48f, rad * 1.48f);
            for (int t = 0; t < 24; ++t)
            {
                const float a = juce::MathConstants<float>::twoPi * (float) t / 24.0f;
                groove.startNewSubPath (c.x + std::cos (a) * rad * 0.74f, c.y + std::sin (a) * rad * 0.74f);
                groove.lineTo (c.x + std::cos (a) * rad, c.y + std::sin (a) * rad);
            }
            for (int t = 0; t < 8; ++t)
            {
                const float a = juce::MathConstants<float>::twoPi * ((float) t + 0.5f) / 8.0f;
                addRune ((juce::uint32) (rnd() * 16777216.0f), { c.x + std::cos (a) * rad * 0.87f, c.y + std::sin (a) * rad * 0.87f }, 7.0f, a + juce::MathConstants<float>::halfPi);
            }
        }
        g.setColour (juce::Colours::white.withAlpha (0.05f * strength));
        g.strokePath (groove, juce::PathStrokeType (1.5f), juce::AffineTransform::translation (0.7f, 0.9f));
        g.setColour (juce::Colours::black.withAlpha (0.24f * strength));
        g.strokePath (groove, juce::PathStrokeType (1.5f));
        if (tint.getAlpha() > 0)
        {
            g.setColour (tint.withAlpha (0.04f * strength));
            g.strokePath (groove, juce::PathStrokeType (0.9f));
        }
    }

    // The soft skin's two surfaces: a matt grey panel standing on the window (a soft shadow, a faint lit rim) and a dark screen set into it.
    inline void softPanel (juce::Graphics& g, juce::Rectangle<float> r, float rad = 24.0f, bool runes = true, bool shadow = true)
    {
       #ifdef SK_GRIMOIRE_HAND
        juce::ignoreUnused (runes);
        sk::gm::hand::card (g, r, juce::jmin (rad, 11.0f), sk::gm::day() ? panel : panel.darker (0.03f), shadow);
        return;
       #endif
        if (shadow)   // (ArtBox, SkUI.h, paints the panel's face alone: translucent shadows would pile up on whatever was there before)
        for (int i = 4; i >= 1; --i)
        {
            g.setColour (juce::Colours::black.withAlpha (0.10f));
            g.fillRoundedRectangle (r.expanded ((float) i * 1.5f).translated (0.0f, 3.0f + (float) i), rad + (float) i * 1.5f);
        }
        g.setGradientFill (juce::ColourGradient (panel.brighter (softTheme == 1 ? 0.04f : 0.07f), 0.0f, r.getY(), panel.darker (0.08f), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        if (runes && r.getWidth() > 90.0f && r.getHeight() > 120.0f)
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip; clip.addRoundedRectangle (r, rad);
            g.reduceClipRegion (clip);
            softRunes (g, r.reduced (4.0f), (juce::uint32) (r.getX() * 31.0f + r.getY() * 17.0f + r.getWidth() * 7.0f), 1.2f, brass);   // (1.2: 20 % bolder than the first trial)
        }
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
    }
    inline void softInset (juce::Graphics& g, juce::Rectangle<float> r, float rad = 16.0f)
    {
       #ifdef SK_GRIMOIRE_HAND
        const auto p = sk::gm::cut (r, juce::jmin (rad, sk::gm::hand::kScreenCut));
        g.setColour (sk::gm::day() ? juce::Colour (sk::gm::kSlate.bg) : juce::Colour (0xff0f1112)); g.fillPath (p);
        g.setColour (sk::gm::day() ? juce::Colour (sk::gm::kLight.gold).withAlpha (0.6f) : juce::Colours::black.withAlpha (0.55f)); g.strokePath (p, juce::PathStrokeType (1.0f));
        return;
       #endif
        g.setColour (softTheme == 1 ? juce::Colour (0xff15171b) : juce::Colour (0xff131416)); g.fillRoundedRectangle (r, rad);
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.2f);
        g.setColour (juce::Colours::white.withAlpha (0.05f)); g.drawRoundedRectangle (r.expanded (0.5f), rad + 0.5f, 1.0f);
    }

    // A faint texture in the accent, a different one for each Book (I contour waves, II chevrons, III a dot grid, IV hatching): the screens' character.
    inline void softTexture (juce::Graphics& g, juce::Rectangle<float> r, int book)
    {
       #ifdef SK_GRIMOIRE_HAND
        if (sk::lightmode::on()) return;   // the light look's screens are flat slate
       #endif
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (r.toNearestInt());
        g.setColour (brass.withAlpha (0.07f));
        if (book == 1)
            for (float y = r.getY(); y < r.getBottom() + 12.0f; y += 11.0f)
            {
                juce::Path w; w.startNewSubPath (r.getX(), y);
                for (float x = r.getX(); x <= r.getRight(); x += 6.0f) w.lineTo (x, y + 3.0f * std::sin ((x - r.getX()) * 0.035f + y * 0.05f));
                g.strokePath (w, juce::PathStrokeType (1.0f));
            }
        else if (book == 3)
            for (float y = r.getY() + 7.0f; y < r.getBottom(); y += 14.0f)
                for (float x = r.getX() + 7.0f; x < r.getRight(); x += 14.0f) g.fillEllipse (x - 1.0f, y - 1.0f, 2.0f, 2.0f);
        else if (book == 4)
            for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += 9.0f) g.drawLine (x, r.getBottom(), x + r.getHeight(), r.getY(), 1.0f);
        else
            for (float x = r.getX() - 200.0f; x < r.getRight(); x += 14.0f) { g.drawLine (x, r.getBottom(), x + 200.0f, r.getY(), 1.0f); g.drawLine (x + 200.0f, r.getBottom(), x, r.getY(), 1.0f); }
    }

    inline juce::Font sans (float height, bool bold = false)
    {
        if (grimoire::on())
            return grimoire::body (height + 2.0f, bold);
        const juce::Font f (juce::FontOptions { height * sk::kTextScale });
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
            return juce::Font (juce::FontOptions (face).withHeight (height * sk::kTextScale));
       #endif
        return juce::Font (juce::FontOptions ("Georgia", height * sk::kTextScale, juce::Font::bold));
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
    // ringKnob in carved stone (only while card effects are on in a plugin that opts in, SkCardFx.h controls3d): the same ticks, arc and pointer; the
    // arc runs in a cut groove and glows, the cap is a stone disc that casts a shadow, the pointer is a groove lit from inside.
    inline void ringKnob3d (juce::Graphics& g, juce::Point<float> c, float r, float pos, bool hot)
    {
        constexpr float a0 = juce::MathConstants<float>::pi * 1.2f, a1 = juce::MathConstants<float>::pi * 2.8f;
        pos = juce::jlimit (0.0f, 1.0f, pos);
        const float a = a0 + pos * (a1 - a0), ar = r + 3.0f, cr = r - 4.0f, sa = std::sin (a), ca = std::cos (a);
        const auto black = juce::Colours::black, white = juce::Colours::white;
        const auto col = hot ? skc::brass.brighter (0.25f) : skc::brass;
        auto stroke = [&g] (const juce::Path& p, float w) { g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); };
        for (int i = 0; i < 24; ++i)
        {
            const float ta = juce::MathConstants<float>::twoPi * (float) i / 24.0f;
            const float t0 = r + 8.0f, t1 = t0 + (i % 6 == 0 ? 4.0f : 2.5f);
            g.setColour (skc::border.brighter (0.2f));
            g.drawLine (c.x + t0 * std::sin (ta), c.y - t0 * std::cos (ta), c.x + t1 * std::sin (ta), c.y - t1 * std::cos (ta), 1.0f);
        }
        juce::Path track;
        track.addCentredArc (c.x, c.y, ar, ar, 0.0f, a0, a1, true);
        g.setColour (black.withAlpha (0.55f)); stroke (track, 5.5f);
        g.setColour (skc::border.darker (0.3f)); stroke (track, 3.5f);
        if (pos > 0.002f)
        {
            juce::Path v;
            v.addCentredArc (c.x, c.y, ar, ar, 0.0f, a0, a, true);
            g.setColour (col.withAlpha (0.10f)); stroke (v, 10.0f);
            g.setColour (col.withAlpha (0.22f)); stroke (v, 6.5f);
            g.setColour (col); stroke (v, 3.2f);
            g.setColour (col.brighter (1.0f).withAlpha (0.7f)); stroke (v, 1.1f);
        }
        for (int i = 0; i < 5; ++i)   // the cap's shadow on the card
        {
            const float sr = cr + 3.5f - (float) i * 0.9f;
            g.setColour (black.withAlpha (0.07f + 0.03f * (float) i));
            g.fillEllipse (c.x + 1.0f - sr, c.y + 3.0f - sr, sr * 2.0f, sr * 2.0f);
        }
        const auto cap = juce::Rectangle<float> (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f);
        g.drawImage (sk::fx::stoneDisc (juce::roundToInt (cr * 4.0f), skc::panel.brighter (0.15f)), cap);
        g.setGradientFill (juce::ColourGradient (white.withAlpha (hot ? 0.16f : 0.10f), c.x, c.y - cr, black.withAlpha (0.35f), c.x, c.y + cr, false));
        g.fillEllipse (cap);
        {
            juce::Path lip;   // a lit top edge
            lip.addCentredArc (c.x, c.y + 0.3f, cr - 0.6f, cr - 0.6f, 0.0f, -1.2f, 1.2f, true);
            g.setColour (white.withAlpha (0.12f));
            g.strokePath (lip, juce::PathStrokeType (0.9f));
        }
        const float p0 = cr * 0.2f, p1 = cr * 0.82f;
        g.setColour (black.withAlpha (0.7f)); g.drawLine (c.x + p0 * sa, c.y - p0 * ca, c.x + p1 * sa, c.y - p1 * ca, 3.2f);
        g.setColour (col.withAlpha (0.35f)); g.drawLine (c.x + p0 * sa, c.y - p0 * ca, c.x + p1 * sa, c.y - p1 * ca, 3.0f);
        g.setColour (col.brighter (0.5f)); g.drawLine (c.x + p0 * sa, c.y - p0 * ca, c.x + p1 * sa, c.y - p1 * ca, 1.2f);
        const float dx = c.x + ar * sa, dy = c.y - ar * ca;
        g.setColour (black.withAlpha (0.5f)); g.fillEllipse (dx - 3.4f, dy - 2.4f, 7.6f, 7.6f);
        g.setColour (skc::text.darker (0.15f)); g.fillEllipse (dx - 3.5f, dy - 3.5f, 7.0f, 7.0f);
        g.setColour (skc::bg); g.drawEllipse (dx - 3.5f, dy - 3.5f, 7.0f, 7.0f, 1.2f);
    }

    // The codex slider in carved stone (as ringKnob3d): the same track, fill and diamond thumb; the track is a cut groove, the fill glows, the thumb is
    // a stone diamond with a lit centre that casts a shadow (the shadow stays on the track when the thumb bumps at a detent).
    inline void slider3d (juce::Graphics& g, int x, int w, float cy, float sliderPos, float minPos, float lift, juce::Slider& s)
    {
        const auto black = juce::Colours::black, white = juce::Colours::white;
        const auto range = s.getRange();
        float from = minPos;
        if (range.getStart() < 0.0 && range.getEnd() > 0.0)
            from = (float) s.getPositionOfValue (0.0);
        const auto col = s.isMouseOverOrDragging() ? skc::brass.brighter (0.2f) : skc::brass;
        g.setColour (black.withAlpha (0.5f));
        g.fillRoundedRectangle ((float) x, cy - 2.0f, (float) w, 4.0f, 2.0f);
        g.setColour (skc::panel.darker (0.5f));
        g.fillRect ((float) x, cy - 1.0f, (float) w, 2.0f);
        g.setColour (white.withAlpha (0.06f));
        g.fillRect ((float) x + 1.0f, cy + 2.0f, (float) w - 2.0f, 0.8f);
        const auto fill = juce::Rectangle<float> (juce::jmin (from, sliderPos), cy - 1.5f, std::abs (sliderPos - from), 3.0f);
        if (fill.getWidth() > 0.5f)
        {
            g.setColour (col.withAlpha (0.12f)); g.fillRoundedRectangle (fill.expanded (0.0f, 3.5f), 4.0f);
            g.setColour (col.withAlpha (0.25f)); g.fillRoundedRectangle (fill.expanded (0.0f, 1.5f), 2.5f);
            g.setColour (col); g.fillRoundedRectangle (fill, 1.5f);
            g.setColour (col.brighter (1.0f).withAlpha (0.55f)); g.fillRect (fill.getX(), cy - 0.4f, fill.getWidth(), 0.8f);
        }
        if (s.isDoubleClickReturnEnabled())
        {
            const float dx = (float) s.getPositionOfValue (s.getDoubleClickReturnValue());
            g.setColour (skc::dim.withAlpha (0.9f));
            g.fillRect (juce::Rectangle<float> (dx - 0.5f, cy - 6.0f, 1.0f, 3.0f));
        }
        const float k = s.isMouseOverOrDragging() ? 7.0f : 6.0f, ty = cy - lift;
        {
            juce::Path sh;
            const float sk = k + 1.0f, sy = cy + 2.2f;
            sh.addQuadrilateral (sliderPos + 0.8f, sy - sk, sliderPos + 0.8f + sk, sy, sliderPos + 0.8f, sy + sk, sliderPos + 0.8f - sk, sy);
            g.setColour (black.withAlpha (0.45f));
            g.fillPath (sh);
        }
        juce::Path d;
        d.addQuadrilateral (sliderPos, ty - k, sliderPos + k, ty, sliderPos, ty + k, sliderPos - k, ty);
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (d);
            g.drawImage (sk::fx::stoneDisc (juce::roundToInt (k * 5.2f), skc::panel.brighter (0.15f)),
                         juce::Rectangle<float> (sliderPos - k * 1.3f, ty - k * 1.3f, k * 2.6f, k * 2.6f));
            g.setGradientFill (juce::ColourGradient (white.withAlpha (0.12f), sliderPos, ty - k, black.withAlpha (0.4f), sliderPos, ty + k, false));
            g.fillPath (d);
        }
        g.setColour (black.withAlpha (0.6f));
        g.strokePath (d, juce::PathStrokeType (1.0f));
        g.setColour (col.withAlpha (0.35f)); g.fillEllipse (sliderPos - 3.5f, ty - 3.5f, 7.0f, 7.0f);
        g.setColour (col.brighter (0.5f)); g.fillEllipse (sliderPos - 1.6f, ty - 1.6f, 3.2f, 3.2f);
    }

    inline void ringKnob (juce::Graphics& g, juce::Point<float> c, float r, float pos, bool hot)
    {
        if (sk::fx::stoneControls()) { ringKnob3d (g, c, r, pos, hot); return; }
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
    // The Hand frame (EditorSpec::frame = 2). Each book differs a little from the others:
    //   Book I   oxblood soot, blood wax, plain corners, round pips, square ribbon end
    //   Book II  slate soot, gold wax, corners with a dot, diamond pips, arched cards, swallow-tail ribbon
    //   Book III olive soot, ember wax, double corners, triangle pips, square cards, pointed ribbon
    //   Book IV  violet soot, bone wax, diamond corners, leaf pips, leaf-cornered cards, deep notch ribbon
    inline juce::Colour bookTint()
    {
        switch (skc::bookNo)
        {
            case 1:  return juce::Colour (0xff3a1a14);
            case 3:  return juce::Colour (0xff2c2a14);
            case 4:  return juce::Colour (0xff321a38);
            default: return juce::Colour (0xff23202a);
        }
    }

    // the wax of the seal and the ribbon (Grimoire style; Classic keeps its brass)
    inline juce::Colour waxColour()
    {
        if (! grimoire::on()) return skc::brass;
        switch (skc::bookNo)
        {
            case 1:  return juce::Colour (0xffc0503f);
            case 3:  return juce::Colour (0xffd9622e);
            case 4:  return skc::text;
            default: return skc::brass;
        }
    }

    inline void bookCorners (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float len = 12.0f, float th = 1.5f)
    {
        g.setColour (c);
        const float x0 = r.getX(), y0 = r.getY(), x1 = r.getRight(), y1 = r.getBottom();
        const int bk = skc::bookNo;
        if (bk == 4) len *= 0.6f;
        auto arms = [&] (float x, float y, float dx, float dy, float l)
        {
            g.drawLine (x, y, x + dx * l, y, th);
            g.drawLine (x, y, x, y + dy * l, th);
        };
        arms (x0, y0, 1.0f, 1.0f, len);  arms (x1, y0, -1.0f, 1.0f, len);
        arms (x0, y1, 1.0f, -1.0f, len); arms (x1, y1, -1.0f, -1.0f, len);
        const juce::Point<float> pts[4] = { { x0, y0 }, { x1, y0 }, { x0, y1 }, { x1, y1 } };
        const float sx[4] = { 1.0f, -1.0f, 1.0f, -1.0f }, sy[4] = { 1.0f, 1.0f, -1.0f, -1.0f };
        for (int i = 0; i < 4; ++i)
        {
            const auto p = pts[i];
            if (bk == 2)
                g.fillRect (p.x + sx[i] * 4.0f - 1.5f, p.y + sy[i] * 4.0f - 1.5f, 3.0f, 3.0f);
            else if (bk == 3)
            {
                const float l2 = juce::jmax (4.0f, len - 5.0f);
                g.drawLine (p.x + sx[i] * 3.5f, p.y + sy[i] * 3.5f, p.x + sx[i] * (3.5f + l2), p.y + sy[i] * 3.5f, 1.0f);
                g.drawLine (p.x + sx[i] * 3.5f, p.y + sy[i] * 3.5f, p.x + sx[i] * 3.5f, p.y + sy[i] * (3.5f + l2), 1.0f);
            }
            else if (bk == 4)
            {
                juce::Path d;
                d.addQuadrilateral (p.x, p.y - 4.5f, p.x + 4.5f, p.y, p.x, p.y + 4.5f, p.x - 4.5f, p.y);
                g.fillPath (d);
            }
        }
    }

    inline juce::String romanNumeral (int n)
    {
        static const char* r[] = { "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X" };
        return r[juce::jlimit (0, 9, n - 1)];
    }

    // a small pip: the book's mark, drawn left of a card's numeral
    inline void bookPip (juce::Graphics& g, juce::Point<float> c, float s, juce::Colour col)
    {
        g.setColour (col);
        juce::Path p;
        switch (skc::bookNo)
        {
            case 1:  g.fillEllipse (c.x - s * 0.5f, c.y - s * 0.5f, s, s); return;
            case 3:  p.addTriangle (c.x, c.y - s * 0.6f, c.x + s * 0.6f, c.y + s * 0.5f, c.x - s * 0.6f, c.y + s * 0.5f); break;
            case 4:  p.addQuadrilateral (c.x - s * 0.6f, c.y, c.x, c.y - s * 0.6f, c.x + s * 0.6f, c.y, c.x, c.y + s * 0.6f);
                     p.applyTransform (juce::AffineTransform::scale (1.0f, 0.75f, c.x, c.y)); break;
            default: p.addQuadrilateral (c.x - s * 0.6f, c.y, c.x, c.y - s * 0.6f, c.x + s * 0.6f, c.y, c.x, c.y + s * 0.6f); break;
        }
        g.fillPath (p);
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
           #ifdef SK_GRIMOIRE_HAND
            setColour (juce::PopupMenu::highlightedTextColourId, sk::lightmode::on() ? skc::text : juce::Colours::white);   // (white on parchment could not be read)
           #else
            setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
           #endif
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
           #ifdef SK_GRIMOIRE_R2
            setColour (juce::ScrollBar::thumbColourId, skc::brass.withAlpha (0.7f));
           #endif
            setColour (juce::TooltipWindow::backgroundColourId, skc::menuBg);
            setColour (juce::TooltipWindow::textColourId, skc::text);
            setColour (juce::TooltipWindow::outlineColourId, skc::brass.withAlpha (0.6f));
        }

        juce::Font getPopupMenuFont() override { return skc::sans (13.0f); }
        juce::Font getAlertWindowTitleFont() override { return skc::title (15.0f); }
        juce::Font getAlertWindowMessageFont() override { return skc::sans (12.5f); }
        juce::Font getAlertWindowFont() override { return skc::sans (12.5f); }
       #ifdef SK_GRIMOIRE_HAND
        // the dialogs (the licence key, save a preset) in the grimoire lettering, with its keys
        juce::Font getTextButtonFont (juce::TextButton& b, int h) override { return b.findParentComponentOfClass<juce::AlertWindow>() != nullptr ? grimoire::body (14.0f) : juce::LookAndFeel_V4::getTextButtonFont (b, h); }
        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& c, bool over, bool down) override
        {
            if (! (b.findParentComponentOfClass<juce::AlertWindow>() != nullptr)) { juce::LookAndFeel_V4::drawButtonBackground (g, b, c, over, down); return; }
            const auto r = b.getLocalBounds().toFloat().reduced (1.5f);
            sk::gm::hand::key (g, r, false, over, down);
        }
       #endif
       #if defined (SK_GRIMOIRE_R2) && defined (SK_GRIMOIRE_HAND)
        // the gear pop-ups: their box in the window's own colours (it was the system's dark blue, in Light too)
        void drawCallOutBoxBackground (juce::CallOutBox&, juce::Graphics& g, const juce::Path& path, juce::Image&) override
        {
            g.setColour (skc::panel); g.fillPath (path);
            g.setColour (skc::brass.withAlpha (0.8f)); g.strokePath (path, juce::PathStrokeType (1.2f));
        }
        float getCallOutBoxCornerSize (const juce::CallOutBox&) override { return 3.0f; }
       #endif

        void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float sliderPos, float minPos, float,
                               juce::Slider::SliderStyle, juce::Slider& s) override
        {
            const float cy = (float) y + (float) h * 0.5f;
            const float room = juce::jmax (3.0f, (float) h * 0.5f - 1.0f);   // (the thumb and its halo must fit the slider's height, or they are cut off while moving)
            {
                // glides to a new value (presets, automation), glows under the mouse, rings when it moved by itself
                const auto mo = sk::motion::animate (s, sliderPos, 0.3f);
                sliderPos = mo.v;
                sk::motion::drawHalo (g, { sliderPos, cy }, 7.0f, skc::brass, mo.hot, mo.flash);
            }
            // ten detents along the track: the one the thumb crosses flashes and the thumb gives a small bump (SkTactile.h)
            auto& tac = sk::tactile::of (s);
            tac.detents ((float) s.valueToProportionOfLength (s.getValue()), s.isMouseButtonDown());
            if (! skc::parch()) sk::tactile::drawDetents (g, tac, (float) x, (float) (x + w), cy, skc::dim, skc::brass.brighter (0.3f));
            const float lift = tac.bump * 2.2f;
            if (skc::codex)
            {
                // Batch II: a hairline track, a gilt fill and a diamond thumb
                if (sk::fx::stoneControls()) { slider3d (g, x, w, cy, sliderPos, minPos, lift, s); return; }
               #ifdef SK_GRIMOIRE_HAND
                {
                    const auto range = s.getRange();
                    float from = minPos;
                    if (range.getStart() < 0.0 && range.getEnd() > 0.0) from = (float) s.getPositionOfValue (0.0);
                    sk::gm::hand::slider (g, (float) x, (float) w, cy - lift, sliderPos, from, juce::jmin (s.isMouseOverOrDragging() ? 6.4f : 5.6f, room - lift));
                    return;
                }
               #endif
                if (skc::parch())
                {
                    // parchment: an outlined track, the accent as the fill (from zero for a bipolar range) and a cream diamond
                    const juce::Rectangle<float> track ((float) x, cy - 3.5f, (float) w, 7.0f);
                    g.setColour (skc::panel); g.fillRoundedRectangle (track, 3.5f);
                    const auto range = s.getRange();
                    float from = minPos;
                    if (range.getStart() < 0.0 && range.getEnd() > 0.0) from = (float) s.getPositionOfValue (0.0);
                    if (std::abs (sliderPos - from) > 0.5f)
                    {
                        g.setColour (s.isMouseOverOrDragging() ? skc::brass.brighter (0.15f) : skc::brass);
                        g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (from, sliderPos), track.getY() + 1.0f, juce::jmax (4.0f, std::abs (sliderPos - from)), track.getHeight() - 2.0f), 2.5f);
                    }
                    g.setColour (skc::parchEdge()); g.drawRoundedRectangle (track.reduced (0.5f), 3.5f, 1.0f);
                    const float k = juce::jmin (s.isMouseOverOrDragging() ? 8.5f : 8.0f, room - lift - 1.5f), ty = cy - lift;
                    juce::Path d;
                    d.addQuadrilateral (sliderPos, ty - k, sliderPos + k, ty, sliderPos, ty + k, sliderPos - k, ty);
                    g.setColour (juce::Colours::black.withAlpha (0.14f)); g.fillPath (d, juce::AffineTransform::translation (0.0f, 1.5f));
                    g.setColour (skc::bg.brighter (0.3f)); g.fillPath (d);
                    g.setColour (skc::text); g.strokePath (d, juce::PathStrokeType (1.2f));
                    return;
                }
                g.setColour (skc::border);
                g.fillRect ((float) x, cy - 1.0f, (float) w, 2.0f);
                const auto range = s.getRange();
                float from = minPos;
                if (range.getStart() < 0.0 && range.getEnd() > 0.0)
                    from = (float) s.getPositionOfValue (0.0);
                if (skc::soft && std::abs (sliderPos - from) > 1.0f)
                {
                    // a soft glow under the filled part, and a halo round the thumb
                    g.setColour (skc::brass.withAlpha (0.064f));   // (the glow is 60 % fainter than its first version)
                    g.fillRoundedRectangle (juce::jmin (from, sliderPos) - 1.0f, cy - 5.0f, std::abs (sliderPos - from) + 2.0f, 10.0f, 5.0f);
                    { const float hr = juce::jmin (11.0f, room); g.setColour (skc::brass.withAlpha (0.04f)); g.fillEllipse (sliderPos - hr, cy - hr, hr * 2.0f, hr * 2.0f); }
                    g.setColour (skc::brass.withAlpha (0.056f)); g.fillEllipse (sliderPos - 7.0f, cy - 7.0f, 14.0f, 14.0f);
                }
                g.setColour (s.isMouseOverOrDragging() ? skc::brass.brighter (0.2f) : skc::brass);
                g.fillRect (juce::jmin (from, sliderPos), cy - 1.5f, std::abs (sliderPos - from), 3.0f);
                if (s.isDoubleClickReturnEnabled())
                {
                    const float dx = (float) s.getPositionOfValue (s.getDoubleClickReturnValue());
                    g.setColour (skc::dim.withAlpha (0.9f));
                    g.fillRect (juce::Rectangle<float> (dx - 0.5f, cy - 6.0f, 1.0f, 3.0f));
                }
                juce::Path d;
                const float k = juce::jmin (s.isMouseOverOrDragging() ? 7.0f : 6.0f, room - lift);
                d.addQuadrilateral (sliderPos, cy - lift - k, sliderPos + k, cy - lift, sliderPos, cy - lift + k, sliderPos - k, cy - lift);
                g.setColour (skc::bg);
                g.fillPath (d);
                g.setColour (skc::brass);
                g.strokePath (d, juce::PathStrokeType (1.5f));
                g.fillEllipse (sliderPos - 1.5f, cy - lift - 1.5f, 3.0f, 3.0f);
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
            g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ sliderPos, cy - lift }));
        }

        int getSliderThumbRadius (juce::Slider&) override { return skc::parch() ? 9 : 7; }   // (room for the diamond at the ends of the track)

        void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider& s) override
        {
            const auto c = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).getCentre();
            const float r = (float) juce::jmin (w, h) * 0.5f - 12.0f;
            const bool hot = s.isMouseOverOrDragging();
            {
                const auto mo = sk::motion::animate (s, pos, 0.002f);
                pos = mo.v;
                sk::motion::drawHalo (g, c, r + 4.0f, skc::brass, mo.hot, mo.flash);
            }

            // a dial at its maximum gives off a few small runes (SkTactile.h); they are drawn last, over whichever knob this plugin has
            auto& tac = sk::tactile::of (s);
            {
                const double steps = (s.getMaximum() - s.getMinimum()) / juce::jmax (1.0e-9, s.getInterval());
                tac.maxed (steps > 12.0 && s.valueToProportionOfLength (s.getValue()) >= 0.995);
            }
            struct RuneOverlay
            {
                juce::Graphics& g; sk::tactile::State& st; juce::Point<float> c; float r;
                ~RuneOverlay() { sk::tactile::drawRunes (g, st, c, r, juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, 11.0f, skc::brass, skc::text); }
            } runeOverlay { g, tac, c, r };

           #ifdef SK_GRIMOIRE_HAND
            sk::gm::hand::knob (g, c, r, pos, hot);
            return;
           #endif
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
            : info (p.info (paramIndex)), label (labelText.isEmpty() ? juce::String (info.name) : labelText), linkProc (p), linkIndex (paramIndex)
        {
            if (p.linkOn()) linkRing.start (*this);   // Summoner Link: a line under the slider shows how far Puppeteer moves it
            setTooltip (p.paramHelp (paramIndex));
            sk::help::setTipTitle (*this, juce::String (p.info (paramIndex).name));   // the tip card's heading
            slider.setTooltip (getTooltip());
            slider.setSliderStyle (juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            slider.onValueChange = [this] { vtick.changed (skc::formatValue (info, slider.getValue())); repaint(); };
            addAndMakeVisible (slider);
            attachment = std::make_unique<juce::SliderParameterAttachment> (*p.state->getParameter (info.id), slider, nullptr);
            slider.setDoubleClickReturnValue (true, info.def);
            sk::motion::SliderFeel::attach (slider);   // shift = fine
            vtick.last = skc::formatValue (info, slider.getValue());
        }

        // click the value to type it
        bool onValue (const juce::MouseEvent& e) const { return e.x >= getWidth() - valueW && (! stacked || e.y < 16); }
        void mouseMove (const juce::MouseEvent& e) override
        {
            setMouseCursor (! dimmed && onValue (e) ? juce::MouseCursor::IBeamCursor : juce::MouseCursor::NormalCursor);
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! dimmed && onValue (e) && e.mouseWasClicked())
                sk::motion::typeValue (*this, slider, skc::tr (label), [this] (double v) { return juce::String (v, info.decimals); });
        }

        // the wide Hand's narrow cards: the label and the value on one line, the slider under them
        void setStacked (bool st) { if (st != stacked) { stacked = st; resized(); repaint(); } }
        void resized() override
        {
            if (stacked) slider.setBounds (0, 15, getWidth(), juce::jmax (8, getHeight() - 15));
            else slider.setBounds (labelW, 0, getWidth() - labelW - valueW - 6, getHeight());
        }
        void setLabel (const juce::String& t) { if (t != label) { label = t; repaint(); } }

        void setDimmed (bool shouldDim, const juce::String& why = {})
        {
            if (shouldDim != dimmed || why != note)
            {
                dimmed = shouldDim; note = why;
                setAlpha (dimmed ? skc::dimmedAlpha (0.4f) : 1.0f);
                repaint();
            }
        }

        void paint (juce::Graphics& g) override
        {
            if (stacked)
            {
                g.setFont (skc::sans (11.5f));
                g.setColour (skc::dim);
               #if defined (SK_GRIMOIRE_R2) && defined (SK_GRIMOIRE_HAND)
                // the name gets all the room its value leaves (a short row on a plate has little)
                const int took = dimmed && note.isNotEmpty() ? valueW + 20
                    : juce::jmin (valueW, 5 + (int) juce::GlyphArrangement::getStringWidth (skc::sans (11.5f, true), skc::formatValue (info, slider.getValue())));
                g.drawFittedText (skc::tr (label), 0, 0, getWidth() - took, 15, juce::Justification::centredLeft, 1, sk::gm::hand::kSqueeze);
               #elif defined (SK_GRIMOIRE_HAND)
                g.drawFittedText (skc::tr (label), 0, 0, getWidth() - valueW, 15, juce::Justification::centredLeft, 1, sk::gm::hand::kSqueeze);   // squeezed, not cut off
               #else
                g.drawText (skc::tr (label), 0, 0, getWidth() - valueW, 15, juce::Justification::centredLeft, true);
               #endif
                g.setColour (skc::text);
                if (dimmed && note.isNotEmpty())
                {
                    g.setFont (skc::sans (10.5f));
                    g.drawFittedText (skc::tr (note), getWidth() - valueW - 20, 0, valueW + 20, 15, juce::Justification::centredRight, 1, 0.7f);
                }
                else
                {
                    g.setFont (skc::sans (11.5f, true));
                    g.setColour (vtick.colour (skc::text, skc::brass.brighter (0.5f)));   // value tick (SkAnim.h): it hops and brightens when it changes
                    g.drawText (skc::formatValue (info, slider.getValue()), getWidth() - valueW, (int) vtick.offset(), valueW, 15, juce::Justification::centredRight, false);
                }
                return;
            }
            g.setFont (skc::sans (11.5f));
            g.setColour (skc::dim);
           #ifdef SK_GRIMOIRE_HAND
            g.drawFittedText (skc::tr (label), 0, 0, labelW - 2, getHeight(), juce::Justification::centredLeft, 1, sk::gm::hand::kSqueeze);   // squeezed, not cut off
           #else
            g.drawText (skc::tr (label), 0, 0, labelW - 6, getHeight(), juce::Justification::centredLeft, true);
           #endif
            g.setColour (skc::text);
            if (dimmed && note.isNotEmpty())
            {
                g.setFont (skc::sans (10.5f));
                g.drawFittedText (skc::tr (note), getWidth() - valueW - 20, 0, valueW + 20, getHeight(), juce::Justification::centredRight, 1, 0.7f);
            }
            else
            {
                g.setFont (skc::sans (11.5f, true));
                g.setColour (vtick.colour (skc::text, skc::brass.brighter (0.5f)));
                g.drawText (skc::formatValue (info, slider.getValue()), getWidth() - valueW, (int) vtick.offset(), valueW, getHeight(),
                            juce::Justification::centredRight, false);
            }
        }

        // Summoner Link (only on a linked plugin): Puppeteer's offset as a bright line along the foot of the slider
        void paintOverChildren (juce::Graphics& g) override
        {
            if (linkOff == 0.0f) return;
            const auto sb = slider.getBounds();
            const double p0 = slider.valueToProportionOfLength (slider.getValue());
            const double p1 = juce::jlimit (0.0, 1.0, p0 + (double) linkOff);
            const float x0 = (float) sb.getX() + (float) slider.getPositionOfValue (slider.proportionOfLengthToValue (p0));
            const float x1 = (float) sb.getX() + (float) slider.getPositionOfValue (slider.proportionOfLengthToValue (p1));
            const float y = (float) sb.getBottom() - 2.0f;
            g.setColour (skc::brass.brighter (0.4f).withAlpha (0.9f));
            g.drawLine (juce::jmin (x0, x1), y, juce::jmax (x0, x1), y, 2.0f);
            g.fillEllipse (x1 - 2.0f, y - 2.0f, 4.0f, 4.0f);
        }

        juce::Slider slider;

    private:
        struct LinkRing : juce::Timer
        {
            Row* r = nullptr;
            void start (Row& row) { r = &row; startTimerHz (30); }
            void timerCallback() override
            {
                const float o = r->linkProc.linkOffset (r->linkIndex);
                if (std::abs (o - r->linkOff) > 0.002f || (o == 0.0f) != (r->linkOff == 0.0f)) { r->linkOff = o; r->repaint(); }
            }
        };
        static constexpr int labelW = 100, valueW = 58;
        const ParamInfo& info;
        juce::String label, note;
        bool dimmed = false, stacked = false;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
        SkProcessorBase& linkProc;
        int linkIndex = 0;
        float linkOff = 0.0f;
        LinkRing linkRing;
        sk::anim::ValueTick vtick { *this };
    };

    // A gear pop-up that lets go in time (opt-in): keep one as a member of the editor and open() its panel. JUCE deletes a CallOutBox a moment
    // after its window: with the pop-up open while the host removes the plugin, the rows in it would let go of parameters that are gone (a crash
    // or a hang). Here the panel itself goes with the editor, and only an empty box is left for JUCE to delete.
    class GearPopup
    {
    public:
        ~GearPopup() { close(); }
        void open (std::unique_ptr<juce::Component> panel, juce::Rectangle<int> area, juce::Component* parent)
        {
            auto h = std::make_unique<Holder>();
            h->setSize (panel->getWidth(), panel->getHeight());
            h->addAndMakeVisible (*panel);
            h->panel = std::move (panel);
            close();
            holder = h.get();
            juce::CallOutBox::launchAsynchronously (std::move (h), area, parent);
        }
        void close()
        {
            if (holder == nullptr) return;
            holder->panel.reset();
            if (auto* box = holder->findParentComponentOfClass<juce::CallOutBox>()) box->dismiss();
        }

    private:
        struct Holder : public juce::Component { std::unique_ptr<juce::Component> panel; };
        juce::Component::SafePointer<Holder> holder;
    };

    //==========================================================================
    class ToggleRow : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        ToggleRow (SkProcessorBase& p, int paramIndex, const juce::String& labelText)
            : label (labelText.isEmpty() ? juce::String (p.info (paramIndex).name) : labelText)
        {
            setTooltip (p.paramHelp (paramIndex));
            sk::help::setTipTitle (*this, juce::String (p.info (paramIndex).name));   // the tip card's heading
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
           #if defined (SK_GRIMOIRE_R2) && defined (SK_GRIMOIRE_HAND)
            g.drawFittedText (skc::tr (label), 0, 0, getWidth() - 49, getHeight(), juce::Justification::centredLeft, 1, sk::gm::hand::kSqueeze);   // squeezed, not cut off
           #else
            g.drawText (skc::tr (label), 0, 0, getWidth() - 60, getHeight(), juce::Justification::centredLeft, true);
           #endif
        }

    private:
        struct Pill : public juce::Button
        {
            Pill() : juce::Button ("pill") {}
            void paintButton (juce::Graphics& g, bool over, bool) override
            {
                const auto b = getLocalBounds().toFloat().reduced (0.5f);
                const bool on = getToggleState();
                if (seen && on != wasOn) ring.fire();   // toggle snap (SkAnim.h): the knob springs across and a ring leaves it
                wasOn = on; seen = true;
                pos.to (on ? 1.0f : 0.0f);
                g.setColour (skc::parch() ? (on ? skc::brass : skc::panel) : (on ? skc::brass.withAlpha (0.35f) : skc::panel));
                g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
                g.setColour (skc::parch() ? (on ? skc::brass.darker (0.35f) : skc::parchEdge()) : (on ? skc::brass : (over ? skc::dim : skc::border)));
                g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.0f);
                const float d = b.getHeight() - 6.0f;
                const float kx = b.getX() + 3.0f + (b.getWidth() - 6.0f - d) * pos.get();
                if (ring.get() > 0.01f)
                {
                    const float rr = d * 0.5f + (1.0f - ring.get()) * 9.0f * sk::anim::k();
                    g.setColour (skc::brass.withAlpha (0.6f * ring.get()));
                    g.drawEllipse (kx + d * 0.5f - rr, b.getCentreY() - rr, rr * 2.0f, rr * 2.0f, 1.2f);
                }
                g.setColour (skc::parch() ? (on ? skc::parchInk() : skc::dim) : (on ? skc::brass : skc::dim));
                g.fillEllipse (kx, b.getY() + 3.0f, d, d);
            }
            sk::anim::Spring pos { *this };
            sk::anim::Pulse ring { *this, 0.55f };
            bool wasOn = false, seen = false;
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
            sk::help::setTipTitle (*this, juce::String (p.info (paramIndex).name));   // the tip card's heading
            proc.state->addParameterListener (proc.info (idx).id, this);
        }
        ~ChoiceGrid() override { proc.state->removeParameterListener (proc.info (idx).id, this); }

        int current() const { return (int) std::round (proc.getParam (idx)); }

        void setNote (const juce::String& text)
        {
            if (text != note)
            {
                note = text;
                setAlpha (note.isEmpty() ? 1.0f : skc::dimmedAlpha (0.45f));
                setInterceptsMouseClicks (note.isEmpty(), false);
                repaint();
            }
        }

        // the wide Hand's option list: a diamond, the name and a hairline under each, instead of buttons
        void setListStyle (bool on) { if (on != listStyle) { listStyle = on; repaint(); } }

        // where the mark of the choice is now, as a (fractional) cell index: it slides from the old choice to the new (choice slide, SkAnim.h)
        juce::Rectangle<float> slideRect (float fi, int n) const
        {
            fi = juce::jlimit (0.0f, (float) juce::jmax (0, n - 1), fi);
            const int i0 = (int) std::floor (fi), i1 = juce::jmin (n - 1, i0 + 1);
            const float f = fi - (float) i0;
            const auto a = cell (i0).toFloat(), b = cell (i1).toFloat();
            return { a.getX() + (b.getX() - a.getX()) * f, a.getY() + (b.getY() - a.getY()) * f, a.getWidth(), a.getHeight() };
        }

        void paint (juce::Graphics& g) override
        {
            const int sel = current();
            const int n = proc.info (idx).numChoices;
            slide.to ((float) sel);
            if (listStyle && lastSel != sel) { if (lastSel >= 0) pick.fire(); lastSel = sel; }
            if (listStyle)
            {
                for (int i = 0; i < n; ++i)
                {
                    const auto r = cell (i).toFloat();
                    const bool on = i == sel;
                    const auto c = juce::Point<float> (r.getX() + 8.0f, r.getCentreY());
                    juce::Path d;
                    d.addQuadrilateral (c.x, c.y - 4.0f, c.x + 4.0f, c.y, c.x, c.y + 4.0f, c.x - 4.0f, c.y);
                    if (on)
                    {
                        // a choice is not a switch: the lit diamond stays where it is and a ring pulses out of it when it is picked (SkAnim.h)
                        g.setColour (skc::brass.withAlpha (0.35f)); g.fillEllipse (c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f); g.setColour (skc::brass); g.fillPath (d);
                        if (pick.get() > 0.01f)
                        {
                            const float rr = 6.0f + (1.0f - pick.get()) * 14.0f * sk::anim::k();
                            g.setColour (skc::brass.withAlpha (0.75f * pick.get()));
                            g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 1.3f);
                        }
                    }
                    else { g.setColour (i == hover ? skc::dim : skc::border); g.strokePath (d, juce::PathStrokeType (1.0f)); }
                    g.setColour (on ? skc::text : (i == hover ? skc::text.withAlpha (0.8f) : skc::dim));
                    g.setFont (grimoire::on() ? grimoire::display (14.0f) : skc::sans (11.5f, on));
                    g.drawFittedText (skc::tr (proc.info (idx).choices[i]), r.withTrimmedLeft (22.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
                    g.setColour (skc::border.withAlpha (0.7f));
                    g.fillRect (r.getX() + 2.0f, r.getBottom() - 1.0f, r.getWidth() - 4.0f, 1.0f);
                }
                return;
            }
            const float rad = skc::codex ? 1.5f : 4.0f;
            for (int i = 0; i < n; ++i)
            {
                const auto r = cell (i).toFloat().reduced (2.0f);
                g.setColour (skc::panel);
                g.fillRoundedRectangle (r, rad);
                g.setColour (i == sel ? skc::brass : (i == hover ? skc::dim : skc::border));
                g.drawRoundedRectangle (r, rad, 1.0f);
            }
            const auto hl = slideRect (slide.get(), n).reduced (2.0f);   // the brass block slides to the new choice
            g.setColour (skc::brass);
            g.fillRoundedRectangle (hl, rad);
            for (int i = 0; i < n; ++i)
            {
                const auto r = cell (i).toFloat().reduced (2.0f);
                const float ov = juce::jlimit (0.0f, 1.0f, 1.0f - std::hypot ((hl.getX() - r.getX()) / juce::jmax (1.0f, r.getWidth()), (hl.getY() - r.getY()) / juce::jmax (1.0f, r.getHeight())) * 1.6f);
                g.setColour (skc::dim.interpolatedWith (skc::bg, ov));
                g.setFont (skc::sans (10.5f, i == sel));
               #if defined (SK_GRIMOIRE_R2) && defined (SK_GRIMOIRE_HAND)
                g.drawFittedText (skc::tr (proc.info (idx).choices[i]), r.toNearestInt().reduced (2, 0), juce::Justification::centred, 1, sk::gm::hand::kSqueeze);
               #else
                g.drawFittedText (skc::tr (proc.info (idx).choices[i]), r.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.75f);
               #endif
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
        bool listStyle = false;
        juce::String note;
        sk::anim::Spring slide { *this, 1.3f };
        sk::anim::Pulse pick { *this, 0.6f };
        int lastSel = -1;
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
            const bool pc = skc::parch();
           #ifdef SK_GRIMOIRE_HAND
            {
                for (auto r : { left, right, mid }) sk::gm::hand::key (g, r.withTrimmedBottom (1.0f), false, false, false);
                g.setColour (skc::text);
                juce::Path l, r, d;
                l.addTriangle (left.getCentreX() + 4, left.getCentreY() - 5.5f, left.getCentreX() + 4, left.getCentreY() + 4.5f, left.getCentreX() - 4, left.getCentreY() - 0.5f);
                r.addTriangle (right.getCentreX() - 4, right.getCentreY() - 5.5f, right.getCentreX() - 4, right.getCentreY() + 4.5f, right.getCentreX() + 4, right.getCentreY() - 0.5f);
                d.addTriangle (mid.getRight() - 18, mid.getCentreY() - 3, mid.getRight() - 8, mid.getCentreY() - 3, mid.getRight() - 13, mid.getCentreY() + 3);
                g.fillPath (l); g.fillPath (r); g.fillPath (d);
                juce::String name = juce::isPositiveAndBelow (index, proc.numPresets()) ? skc::tr (proc.presetName (index)) : juce::String ("Custom");
                if (edited) name << " *";
                const float iconW = mid.getHeight() - 8.0f;
                sk::sigilui::draw (g, juce::isPositiveAndBelow (index, proc.numPresets()) ? proc.presetName (index) : juce::String ("Custom"),
                                   { mid.getX() + 8.0f, mid.getY() + 3.0f, iconW, iconW }, skc::brass, 1.0f);
                g.setColour (skc::text);
                g.setFont (skc::title (13.0f));
                g.drawText (name, mid.withTrimmedLeft (16.0f + iconW).withTrimmedRight (24.0f).withTrimmedBottom (1.0f), juce::Justification::centredLeft, true);
                return;
            }
           #endif
            if (pc) { skc::raisedKey (g, left, 6.0f, false, false, false); skc::raisedKey (g, right, 6.0f, false, false, false); skc::raisedKey (g, mid, 6.0f, true, false, false); }
            else
            for (auto r : { left, right, mid })
            {
                g.setColour (skc::panel);
                g.fillRoundedRectangle (r, 6.0f);
                g.setColour (skc::line);
                g.drawRoundedRectangle (r, 6.0f, 1.0f);
            }
            g.setColour (pc ? skc::text : skc::brass);
            juce::Path l, r, d;
            l.addTriangle (left.getCentreX() + 4, left.getCentreY() - 5, left.getCentreX() + 4, left.getCentreY() + 5, left.getCentreX() - 4, left.getCentreY());
            r.addTriangle (right.getCentreX() - 4, right.getCentreY() - 5, right.getCentreX() - 4, right.getCentreY() + 5, right.getCentreX() + 4, right.getCentreY());
            d.addTriangle (mid.getRight() - 18, mid.getCentreY() - 3, mid.getRight() - 8, mid.getCentreY() - 3, mid.getRight() - 13, mid.getCentreY() + 3);
            g.fillPath (l); g.fillPath (r);
            if (pc) g.setColour (skc::parchInk());
            g.fillPath (d);

            juce::String name = juce::isPositiveAndBelow (index, proc.numPresets()) ? skc::tr (proc.presetName (index)) : juce::String ("Custom");
            if (edited) name << " *";
            // the preset's sigil (Matterize's idea): a few pixels, different for every preset
            const float iconW = mid.getHeight() - 6.0f;
            sk::sigilui::draw (g, juce::isPositiveAndBelow (index, proc.numPresets()) ? proc.presetName (index) : juce::String ("Custom"),
                               { mid.getX() + 6.0f, mid.getY() + 3.0f, iconW, iconW }, pc ? skc::parchInk() : skc::brass, 1.0f);
            g.setColour (pc ? skc::parchInk() : skc::text);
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
                int to = n > 0 ? (from + step + n) % n : 0;
                if (const int side = proc.side(); side >= 0)   // a plugin with two sides: the arrows stay on the one that is on
                    for (int k = 0; k < n && proc.presetSideOf (to) != side; ++k) to = (to + step + n) % n;
                if (onSelect && n > 0) onSelect (to);
                return;
            }

            proc.refreshUserPresets();   // pick up presets added or removed outside the plugin
            const int f = proc.numFactoryPresets(), total = proc.numPresets();
            const int cur = proc.getPresetIndex();
            const bool onUser = proc.isUserPreset (cur);

            juce::PopupMenu menu;
            if (const int side = proc.side(); side >= 0)
            {
                // a plugin with two sides: the presets of the one that is on, and the other's in a menu of their own
                juce::PopupMenu other;
                for (int s : { side, 1 - side })
                {
                    auto& m = s == side ? menu : other;
                    m.addSectionHeader (proc.sideName (s) + " presets");
                    for (int i = 0; i < f; ++i) if (proc.presetSideOf (i) == s) sk::sigilui::menuItem (m, i + 1, skc::tr (proc.presetName (i)), i == cur, skc::brass, proc.presetName (i));
                    bool first = true;
                    for (int i = f; i < total; ++i)
                        if (proc.presetSideOf (i) == s)
                        {
                            if (first) m.addSectionHeader ("Your " + proc.sideName (s) + " presets");
                            first = false;
                            sk::sigilui::menuItem (m, i + 1, skc::tr (proc.presetName (i)), i == cur, skc::brass, proc.presetName (i));
                        }
                }
                menu.addSeparator();
                menu.addSubMenu (proc.sideName (1 - side) + " presets", other);
            }
            else
            {
            menu.addSectionHeader ("Factory");
            for (int i = 0; i < f; ++i) sk::sigilui::menuItem (menu, i + 1, skc::tr (proc.presetName (i)), i == cur, skc::brass, proc.presetName (i));
            if (total > f)
            {
                menu.addSectionHeader ("Your presets");
                for (int i = f; i < total; ++i) sk::sigilui::menuItem (menu, i + 1, skc::tr (proc.presetName (i)), i == cur, skc::brass, proc.presetName (i));
            }
            }
            menu.addSeparator();
            menu.addItem (kSaveAs, "Save as new preset...");
            if (onUser)
            {
                menu.addItem (kSaveOver, "Save over \"" + proc.presetName (cur) + "\"");
                menu.addItem (kDelete, "Delete \"" + proc.presetName (cur) + "\"...");
            }
            if (const int k = proc.importablePresets(); k > 0) menu.addItem (kImport, "Bring in " + proc.importName() + " presets (" + juce::String (k) + ")");
            menu.addItem (kReveal, "Show presets folder");

            menu.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth() - 76),
                                [safe = juce::Component::SafePointer<PresetBar> (this)] (int result)
                                {
                                    if (safe != nullptr && result > 0) safe->menuChosen (result);
                                });
        }

    private:
        enum { kSaveAs = 100001, kSaveOver, kDelete, kReveal, kImport };

        void menuChosen (int result)
        {
            const int cur = proc.getPresetIndex();
            if (result == kSaveAs) askName();
            else if (result == kSaveOver) { proc.saveUserPreset (proc.presetName (cur)); repaint(); }
            else if (result == kDelete) confirmDelete (cur);
            else if (result == kImport) { proc.importPresets(); repaint(); }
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
            if (tab) turn.to (on ? 1.0f : 0.0f);   // tab turn (SkAnim.h): the underline grows from the middle, in 0.15 s
            const float tu = turn.get();
            if (! tab) corners.set (over, down);   // four small runes in the corners wake on hover (SkTactile.h); drawn last
           #ifdef SK_GRIMOIRE_HAND
            if (! tab)
            {
                sk::gm::hand::key (g, b.withTrimmedBottom (1.0f), on, over, down);
                g.setColour (sk::gm::hand::keyInk (on));
                g.setFont (skc::title (11.5f));
                g.drawFittedText (sk::gm::hand::titled (skc::tr (getButtonText())), b.toNearestInt().reduced (8, 0), juce::Justification::centred, 1, 0.75f);
                return;
            }
           #endif
            juce::ScopeGuard cornersLast { [&] { if (! tab && ! skc::parch()) corners.paint (g, b, skc::dim, skc::brass, on); } };
            if (tab && skc::codex)
            {
                // Batch II bookmark tabs
                const auto t = b.reduced (1.5f, 0.0f);
                if (tu < 0.999f)
                {
                    g.setColour (over ? skc::brass.withAlpha (0.14f) : skc::panel);
                    g.fillRoundedRectangle (t.withTrimmedTop (3.0f), 2.0f);
                }
                if (tu > 0.001f)
                {
                    juce::Path m;
                    m.addRoundedRectangle (t.getX(), t.getY() + 3.0f * (1.0f - tu), t.getWidth(), t.getHeight() - 3.0f * (1.0f - tu), 3.0f, 3.0f, true, true, false, false);
                    g.setColour (skc::brass.withAlpha (tu));
                    g.fillPath (m);
                }
                g.setColour ((over ? skc::text : skc::dim).interpolatedWith (skc::bg, tu));
                g.setFont (grimoire::on() ? grimoire::display (12.5f) : skc::title (10.5f));
                g.drawFittedText (skc::tr (getButtonText()), t.toNearestInt(), juce::Justification::centred, 1, 0.7f);
                return;
            }
            if (! tab && skc::parch())
            {
                skc::raisedKey (g, b, 6.0f, on, over, down);
                g.setColour (on ? skc::parchInk() : skc::text);
                g.setFont (grimoire::on() ? grimoire::display (12.0f) : skc::sans (11.0f, true));
                g.drawFittedText (skc::tr (getButtonText()), b.toNearestInt().reduced (10, 0), juce::Justification::centred, 1, 0.8f);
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
                if (tu > 0.001f) g.fillRect (b.getCentreX() - 14.0f * tu, b.getBottom() - 2.0f, 28.0f * tu, 2.0f);
                return;
            }
            if (grimoire::on() && on)
            {
                // a switched-on button is lit: a filled brass face, a bright edge and a soft glow (not just an outline)
                g.setColour (skc::brass.withAlpha (0.16f)); g.fillRoundedRectangle (b.expanded (2.0f), 4.0f);
                g.setColour (skc::brass.withAlpha (down ? 0.5f : 0.32f)); g.fillRoundedRectangle (b, 2.0f);
                g.setColour (skc::brass.brighter (0.25f)); g.drawRoundedRectangle (b, 2.0f, 1.6f);
                g.setColour (skc::text);
                g.setFont (grimoire::display (12.0f));
                g.drawFittedText (skc::tr (getButtonText()), b.toNearestInt().reduced (14, 0), juce::Justification::centred, 1, 0.8f);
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
        sk::tactile::CornerFx corners { *this };
        sk::anim::Ramp turn { *this, 0.15f };
    };

    //==========================================================================
    // Summoner Link, for the console dials (Temper, Prism, Vane, Chantry, Chisel, Nimbus, Anvil): Puppeteer's offset as a mint arc round the dial,
    // from the setting n (0..1) to n + off, with a dot at the end. Nothing is drawn when off is 0.
    inline void drawLinkArc (juce::Graphics& g, float cx, float cy, float radius, float n, float off)
    {
        if (off == 0.0f) return;
        const float p1 = juce::jlimit (0.0f, 1.0f, n + off);
        const float a0 = juce::degreesToRadians (-135.0f + 270.0f * n), a1 = juce::degreesToRadians (-135.0f + 270.0f * p1);
        juce::Path arc;
        arc.addCentredArc (cx, cy, radius, radius, 0.0f, juce::jmin (a0, a1), juce::jmax (a0, a1), true);
        const juce::Colour c (0xff58f0d0);
        g.setColour (c.withAlpha (0.28f)); g.strokePath (arc, juce::PathStrokeType (5.0f));
        g.setColour (c); g.strokePath (arc, juce::PathStrokeType (2.0f));
        g.fillEllipse (cx + radius * std::sin (a1) - 2.5f, cy - radius * std::cos (a1) - 2.5f, 5.0f, 5.0f);
    }

    //==========================================================================
    // A big headline knob with its name and value under it.
    class Knob : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Knob (SkProcessorBase& p, int paramIndex, const juce::String& labelText)
            : info (p.info (paramIndex)), label (labelText.isEmpty() ? juce::String (info.name) : labelText), linkProc (p), linkIndex (paramIndex)
        {
            if (p.linkOn()) linkRing.start (*this);   // Summoner Link: an outer arc shows how far Puppeteer moves the dial
            setTooltip (p.paramHelp (paramIndex));
            sk::help::setTipTitle (*this, juce::String (p.info (paramIndex).name));   // the tip card's heading
            slider.setTooltip (getTooltip());
            slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            slider.setMouseDragSensitivity (220);
            slider.onValueChange = [this] { vtick.changed (skc::formatValue (info, slider.getValue())); repaint(); };
            addAndMakeVisible (slider);
            attachment = std::make_unique<juce::SliderParameterAttachment> (*p.state->getParameter (info.id), slider, nullptr);
            slider.setDoubleClickReturnValue (true, info.def);
            sk::motion::SliderFeel::attach (slider);   // shift = fine
        }

        // click the value to type it
        void mouseMove (const juce::MouseEvent& e) override
        {
            setMouseCursor (e.y >= getHeight() - 18 ? juce::MouseCursor::IBeamCursor : juce::MouseCursor::NormalCursor);
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (e.y >= getHeight() - 18 && e.mouseWasClicked())
                sk::motion::typeValue (*this, slider, skc::tr (label), [this] (double v) { return juce::String (v, info.decimals); });
        }

        void resized() override { slider.setBounds (getLocalBounds().withTrimmedTop (5).withHeight (getHeight() - 38).reduced (4, 0)); }

        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds();
            g.setColour (skc::text);
            g.setFont (grimoire::on() ? grimoire::display (14.0f) : skc::title (10.5f));
            g.drawFittedText (skc::tr (label), b.getX(), b.getBottom() - 32, b.getWidth(), 16, juce::Justification::centred, 1, 0.7f);
            g.setColour (vtick.colour (skc::brass, skc::brass.brighter (0.6f)));   // value tick (SkAnim.h)
            g.setFont (skc::sans (10.5f, true));
            g.drawText (skc::formatValue (info, slider.getValue()), b.getX(), b.getBottom() - 16 + (int) vtick.offset(), b.getWidth(), 14,
                        juce::Justification::centred, false);
        }

        // Summoner Link (only on a linked plugin): Puppeteer's offset as a bright outer arc from the setting
        void paintOverChildren (juce::Graphics& g) override
        {
            if (linkOff == 0.0f) return;
            const auto sb = slider.getBounds().toFloat();
            const auto rp = slider.getRotaryParameters();
            const float p0 = (float) slider.valueToProportionOfLength (slider.getValue());
            const float p1 = juce::jlimit (0.0f, 1.0f, p0 + linkOff);
            const float a0 = rp.startAngleRadians + p0 * (rp.endAngleRadians - rp.startAngleRadians);
            const float a1 = rp.startAngleRadians + p1 * (rp.endAngleRadians - rp.startAngleRadians);
            const float r = juce::jmin (sb.getWidth(), sb.getHeight()) * 0.5f - 1.0f;
            const auto c = sb.getCentre();
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, r, r, 0.0f, juce::jmin (a0, a1), juce::jmax (a0, a1), true);
            g.setColour (skc::brass.brighter (0.4f).withAlpha (0.25f));
            g.strokePath (arc, juce::PathStrokeType (4.0f));
            g.setColour (skc::brass.brighter (0.4f));
            g.strokePath (arc, juce::PathStrokeType (1.6f));
            g.fillEllipse (c.x + r * std::sin (a1) - 2.0f, c.y - r * std::cos (a1) - 2.0f, 4.0f, 4.0f);
        }

        juce::Slider slider;

    private:
        struct LinkRing : juce::Timer
        {
            Knob* k = nullptr;
            void start (Knob& knob) { k = &knob; startTimerHz (30); }
            void timerCallback() override
            {
                const float o = k->linkProc.linkOffset (k->linkIndex);
                if (std::abs (o - k->linkOff) > 0.002f || (o == 0.0f) != (k->linkOff == 0.0f)) { k->linkOff = o; k->repaint(); }
            }
        };
        const ParamInfo& info;
        juce::String label;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
        SkProcessorBase& linkProc;
        int linkIndex = 0;
        float linkOff = 0.0f;
        LinkRing linkRing;
        sk::anim::ValueTick vtick { *this };
    };

    //==========================================================================
    // A few lines of help text on a page (how to play, what a section does).
    class Note : public juce::Component
    {
    public:
        explicit Note (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
        // the height the text needs at this width (the wide Hand's narrow cards)
        int heightFor (int w) const
        {
            juce::AttributedString a;
            a.append (text, grimoire::on() ? grimoire::italic (12.5f) : skc::sans (10.5f), skc::dim);
            juce::TextLayout tl;
            tl.createLayout (a, (float) juce::jmax (20, w - 4));
            return (int) std::ceil (tl.getHeight()) + 2;
        }
        void paint (juce::Graphics& g) override
        {
            g.setColour (skc::dim);
            g.setFont (grimoire::on() ? grimoire::italic (12.5f) : skc::sans (10.5f));
            g.drawFittedText (text, getLocalBounds().withTrimmedLeft (4), juce::Justification::topLeft, 12, 1.0f);
        }
    private:
        juce::String text;
    };

    //==========================================================================
    // The soft skin's card picture, a component of its own. The wide Hand's pictures used to be painted by the Page with the rest of the
    // card, and the whole row was repainted whenever anything changed; with a translucent bar, a blur and a texture over a panel that a
    // partial repaint did not always clear first, old bars stayed under the new ones (a bar drawn twice, blocks left behind). This box is opaque
    // and paints everything inside it, from the panel's own face up, every time, so nothing old can show through; and only this box is repainted.
    class ArtBox : public juce::Component
    {
    public:
        ArtBox (std::function<void (juce::Graphics&, juce::Rectangle<float>)> a, juce::Rectangle<float> cardRect, juce::Rectangle<float> boxRect)
            : art (std::move (a)), card (cardRect), box (boxRect)
        {
            setOpaque (true);
            setInterceptsMouseClicks (false, false);
           #ifdef SK_CACHE_CHROME
            setBufferedToImage (true);   // the picture is by far the dearest thing to paint (its glow): keep it until repaint() is called on the box,
           #endif                        // not every time the drifting motes above it move
            setBounds (box.getSmallestIntegerContainer());
        }

        void paint (juce::Graphics& g) override
        {
            g.addTransform (juce::AffineTransform::translation (-(float) getX(), -(float) getY()));   // the card's own (page) coordinates
            g.reduceClipRegion (getBounds());
            skc::softPanel (g, card, skc::softRadius, true, false);   // the panel's face and runes under the picture, without its shadow
            const float ir = skc::softRadius * 0.6f;
            skc::softInset (g, box, ir);
            juce::Graphics::ScopedSaveState ss (g);
           #ifdef SK_GRIMOIRE_HAND
            const auto kept = std::make_tuple (skc::bg, skc::text, skc::dim, skc::brass);
            const juce::ScopeGuard giveBack { [&] { std::tie (skc::bg, skc::text, skc::dim, skc::brass) = kept; } };
            if (sk::lightmode::on()) { skc::bg = skc::screenBg; skc::text = skc::screenText; skc::dim = skc::screenDim; skc::brass = skc::screenBrass; }
            const auto clip = sk::gm::cut (box.reduced (1.0f), sk::gm::hand::kScreenCut - 1.0f);
           #else
            juce::Path clip; clip.addRoundedRectangle (box.reduced (1.0f), ir - 1.0f);
           #endif
            g.reduceClipRegion (clip);
            if (skc::softPlate) skc::softTexture (g, box, skc::bookNo);
            // the picture glows a little (a soft bloom in the accent): drawn off screen at 2x, blurred and laid over itself
            juce::Image img (juce::Image::ARGB, juce::jmax (1, (int) box.getWidth() * 2), juce::jmax (1, (int) box.getHeight() * 2), true);
            {
                juce::Graphics ig (img);
                ig.addTransform (juce::AffineTransform::scale (2.0f));
                art (ig, juce::Rectangle<float> (0.0f, 0.0f, box.getWidth(), box.getHeight()));
            }
            g.addTransform (juce::AffineTransform::scale (0.5f).translated (box.getX(), box.getY()));
           #if defined (SK_CACHE_CHROME) && ! JUCE_WINDOWS
            paintGlow (g, img, skc::brass.withAlpha (0.55f));
           #else
            juce::GlowEffect glow;
            glow.setGlowProperties (4.0f, skc::brass.withAlpha (0.55f));
            glow.applyEffect (img, g, 2.0f, 1.0f);
           #endif
        }

       #if defined (SK_CACHE_CHROME) && ! JUCE_WINDOWS
        // juce::GlowEffect outside Windows runs its 16 x 16 blur as 256 taps on four channels of every pixel (about 7 ms a picture). The blur
        // is a Gaussian and only its alpha is used, so a row pass and a column pass on one channel give the same glow for a small part of that.
        static void paintGlow (juce::Graphics& g, const juce::Image& img, juce::Colour colour)
        {
            constexpr int size = 16, centre = size / 2;                 // (radius 4 at 2x, as GlowEffect makes it)
            float w[size], sum = 0.0f;
            for (int i = 0; i < size; ++i) { w[i] = std::exp (-(float) ((i - centre) * (i - centre)) / (2.0f * 8.0f * 8.0f)); sum += w[i]; }
            for (auto& v : w) v /= sum;
            const int W = img.getWidth(), H = img.getHeight();
            std::vector<float> a ((size_t) (W * H), 0.0f), rows (a.size(), 0.0f);
            juce::Image mask (juce::Image::SingleChannel, W, H, true);
            {
                const juce::Image::BitmapData in (img, juce::Image::BitmapData::readOnly);
                for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) a[(size_t) (y * W + x)] = (float) in.getPixelColour (x, y).getAlpha();
                for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x)
                {
                    float t = 0.0f;
                    for (int i = juce::jmax (0, centre - x); i < juce::jmin (size, W + centre - x); ++i) t += w[i] * a[(size_t) (y * W + x + i - centre)];
                    rows[(size_t) (y * W + x)] = t;
                }
                juce::Image::BitmapData out (mask, juce::Image::BitmapData::writeOnly);
                for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x)
                {
                    float t = 0.0f;
                    for (int i = juce::jmax (0, centre - y); i < juce::jmin (size, H + centre - y); ++i) t += w[i] * rows[(size_t) ((y + i - centre) * W + x)];
                    *out.getPixelPointer (x, y) = (juce::uint8) juce::jlimit (0, 255, juce::roundToInt (t));
                }
            }
            g.setColour (colour);
            g.drawImageAt (mask, 0, 0, true);
            g.setOpacity (1.0f);
            g.drawImageAt (img, 0, 0, false);
        }
       #endif

    private:
        std::function<void (juce::Graphics&, juce::Rectangle<float>)> art;
        juce::Rectangle<float> card, box;
    };

    class Page : public juce::Component
    {
    public:
        void addHeading (const juce::String& text, int y) { headings.push_back ({ text, y }); }
        int cursor = 0;

        // The Hand frame: every heading starts a card that runs to the next one
        void startCard (const juce::String& name, int y, int headerH = 26) { endCard (y); cards.push_back ({ name, y, -1, headerH, 0, -1 }); }
        // A card of its own place and size (a wide page, EditorSpec::widePage, lays cards out in columns)
        void addCard (const juce::String& name, int x, int y, int w, int h, int headerH = 26) { cards.push_back ({ name, y, y + h, headerH, x, w }); }
        void endCard (int y) { if (! cards.empty() && cards.back().y1 < 0) cards.back().y1 = y + 2; }
        void clearCards() { cards.clear(); artBoxes.clear(); }
        int posterArtH = 44;   // the card picture's height (Editor::setPosterArtHeight; 43 keeps it clear of the controls below)
        // the soft skin's pictures repaint on their own (each its own box); false if this page has none
        bool repaintArt() { for (auto& a : artBoxes) a->repaint(); return ! artBoxes.empty(); }
        // The wide Hand: a card of a row, full height, with a picture at the top and its name along the foot
        void addPoster (const juce::String& name, const juce::String& sub, int x, int w, int h,
                        std::function<void (juce::Graphics&, juce::Rectangle<float>)> art)
        {
            Card c { name, 0, h, 26, x, w, sub, std::move (art), true };
            if (skc::soft && c.art)
            {
                const auto r = juce::Rectangle<float> ((float) c.x, (float) c.y0, (float) c.w, (float) (c.y1 - c.y0)).reduced (3.0f, 3.0f);
                const auto box = juce::Rectangle<float> (r.getX() + 12.0f, r.getY() + 28.0f, r.getWidth() - 24.0f, (float) posterArtH);
                artBoxes.push_back (std::make_unique<ArtBox> (c.art, r, box));
                addAndMakeVisible (*artBoxes.back());
                c.hasArtBox = true;
                c.artIdx = (int) artBoxes.size() - 1;
            }
            cards.push_back (std::move (c));
        }

        // ---- the card effects (SkCardFx.h, CardLayer): where the wide Hand's cards are, their outlines and pictures
        struct FxCard { juce::Rectangle<float> face; juce::Path shape; juce::Rectangle<float> art; juce::String name, sub; ArtBox* box = nullptr; };
        int numFxCards() const { int n = 0; for (auto& c : cards) if (c.poster) ++n; return n; }
        FxCard fxCard (int index) const
        {
            FxCard f;
            int k = 0;
            for (auto& c : cards)
            {
                if (! c.poster) continue;
                if (k++ != index) continue;
                f.name = c.name; f.sub = c.sub;
                const auto full = juce::Rectangle<float> ((float) c.x, (float) c.y0, (float) c.w, (float) (c.y1 - c.y0));
                if (skc::soft)
                {
                    f.face = full.reduced (3.0f, 3.0f);
                    f.shape.addRoundedRectangle (f.face, skc::softRadius);
                    if (c.art) f.art = { f.face.getX() + 12.0f, f.face.getY() + 28.0f, f.face.getWidth() - 24.0f, (float) posterArtH };
                    if (c.artIdx >= 0 && c.artIdx < (int) artBoxes.size()) f.box = artBoxes[(size_t) c.artIdx].get();
                }
                else
                {
                    const auto r = full.reduced (1.0f);
                    f.face = r;
                    switch (skc::bookNo)
                    {
                        case 1:  f.shape.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 6.0f); break;
                        case 3:  f.shape.addRectangle (r); break;
                        case 4:  f.shape.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 22.0f, 22.0f, true, false, false, true); break;
                        default: f.shape.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 40.0f, 40.0f, true, true, false, false); break;
                    }
                    if (c.art) f.art = { r.getX() + 8.0f, r.getY() + 26.0f, r.getWidth() - 16.0f, 44.0f };
                }
                break;
            }
            return f;
        }

        void paint (juce::Graphics& g) override
        {
            if (skc::hand)
            {
                for (size_t i = 0; i < cards.size(); ++i) paintCard (g, cards[i], (int) i + 1);
                return;
            }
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
        struct Card
        {
            juce::String name; int y0, y1, hdr, x, w;
            juce::String sub;                                                   // the wide Hand: the line under the name
            std::function<void (juce::Graphics&, juce::Rectangle<float>)> art;   // the wide Hand: the small picture
            bool poster = false;
            bool hasArtBox = false;   // the soft skin: the picture is an ArtBox child, not drawn here
            int artIdx = -1;          // (which ArtBox)
        };

        void paintSoftPoster (juce::Graphics& g, const Card& c, int number)
        {
            const auto r = juce::Rectangle<float> ((float) c.x, (float) c.y0, (float) c.w, (float) (c.y1 - c.y0)).reduced (3.0f, 3.0f);
            skc::softPanel (g, r, skc::softRadius);
            // the Roman number at the top, engraved (a lit lower edge, the letters set in), between two pips as in the Books
            {
                const bool gr = grimoire::on();
                const juce::Font nf = gr ? grimoire::display (14.0f) : skc::title (11.0f);
                const auto num = romanNumeral (number);
                const float nw = juce::GlyphArrangement::getStringWidth (nf, num), cx = r.getCentreX(), ny = r.getY() + 15.0f;
                const juce::Rectangle<float> tb (cx - 40.0f, ny - 9.0f, 80.0f, 18.0f);
               #ifdef SK_GRIMOIRE_HAND
                juce::ignoreUnused (tb);
                sk::gm::diamond (g, { cx - nw * 0.5f - 11.0f, ny }, 3.4f, skc::brass);
                sk::gm::diamond (g, { cx + nw * 0.5f + 11.0f, ny }, 3.4f, skc::brass);
                g.setFont (nf);
                g.setColour (sk::gm::day() ? juce::Colour (sk::gm::kLight.gold) : skc::brass);
                g.drawText (num, juce::Rectangle<float> (cx - 40.0f, ny - 9.0f, 80.0f, 18.0f), juce::Justification::centred, false);
               #else
                bookPip (g, { cx - nw * 0.5f - 11.0f, ny }, 6.0f, skc::brass.withAlpha (0.8f));
                bookPip (g, { cx + nw * 0.5f + 11.0f, ny }, 6.0f, skc::brass.withAlpha (0.8f));
                g.setFont (nf);
                g.setColour (juce::Colours::white.withAlpha (0.13f)); g.drawText (num, tb.translated (0.0f, 1.0f), juce::Justification::centred, false);
                g.setColour (juce::Colours::black.withAlpha (0.55f)); g.drawText (num, tb.translated (0.0f, -0.6f), juce::Justification::centred, false);
                g.setColour (skc::brass.darker (0.15f)); g.drawText (num, tb, juce::Justification::centred, false);
               #endif
            }
            if (c.art && ! c.hasArtBox)
            {
                const auto box = juce::Rectangle<float> (r.getX() + 12.0f, r.getY() + 28.0f, r.getWidth() - 24.0f, (float) posterArtH);
                const float ir = skc::softRadius * 0.6f;
                skc::softInset (g, box, ir);
                juce::Graphics::ScopedSaveState ss (g);
                juce::Path clip; clip.addRoundedRectangle (box.reduced (1.0f), ir - 1.0f);
                g.reduceClipRegion (clip);
                if (skc::softPlate) skc::softTexture (g, box, skc::bookNo);
                // the picture glows a little (a soft bloom in the accent): drawn off screen at 2x, blurred and laid over itself
                juce::Image img (juce::Image::ARGB, juce::jmax (1, (int) box.getWidth() * 2), juce::jmax (1, (int) box.getHeight() * 2), true);
                {
                    juce::Graphics ig (img);
                    ig.addTransform (juce::AffineTransform::scale (2.0f));
                    c.art (ig, juce::Rectangle<float> (0.0f, 0.0f, box.getWidth(), box.getHeight()));
                }
                juce::GlowEffect glow;
                glow.setGlowProperties (4.0f, skc::brass.withAlpha (0.55f));
                g.addTransform (juce::AffineTransform::scale (0.5f).translated (box.getX(), box.getY()));
                glow.applyEffect (img, g, 2.0f, 1.0f);
            }
           #ifdef SK_GRIMOIRE_HAND
            sk::gm::hand::cardFoot (g, r, skc::tr (c.name), skc::tr (c.sub));
            return;
           #endif
            g.setColour (skc::text);
            g.setFont (skc::sans (11.0f).withExtraKerningFactor (0.14f));
            g.drawFittedText (skc::softTheme >= 1 ? skc::tr (c.name).toLowerCase() : skc::tr (c.name).toUpperCase(), juce::Rectangle<float> (r.getX() + 8.0f, r.getBottom() - 36.0f, r.getWidth() - 16.0f, 16.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
            g.setColour (skc::dim);
            g.setFont (skc::sans (9.0f));
            g.drawFittedText (skc::tr (c.sub), juce::Rectangle<float> (r.getX() + 8.0f, r.getBottom() - 20.0f, r.getWidth() - 16.0f, 14.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
        }

        void paintPoster (juce::Graphics& g, const Card& c, int number)
        {
            if (skc::soft) { paintSoftPoster (g, c, number); return; }
            const bool gr = grimoire::on();
            const auto r = juce::Rectangle<float> ((float) c.x, (float) c.y0, (float) c.w, (float) (c.y1 - c.y0)).reduced (1.0f);
            juce::Path p;
            switch (skc::bookNo)
            {
                case 1:  p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 6.0f); break;
                case 3:  p.addRectangle (r); break;
                case 4:  p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 22.0f, 22.0f, true, false, false, true); break;
                default: p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 40.0f, 40.0f, true, true, false, false); break;
            }
            const auto top = gr ? skc::panel.interpolatedWith (bookTint(), 0.5f) : skc::panel.brighter (0.04f);
            g.setGradientFill (juce::ColourGradient (top, 0.0f, r.getY(), skc::panel.darker (0.3f), 0.0f, r.getBottom(), false));
            g.fillPath (p);
            g.setColour (skc::border);
            g.strokePath (p, juce::PathStrokeType (1.0f));
            if (skc::bookNo == 3) { g.setColour (skc::border.withAlpha (0.6f)); g.drawRect (r.reduced (3.0f), 1.0f); }
            // pip, numeral, pip
            const float cx = r.getCentreX(), ny = r.getY() + (skc::bookNo == 2 ? 15.0f : 13.0f);
            const auto num = romanNumeral (number);
            const juce::Font nf = gr ? grimoire::display (13.0f) : skc::title (10.5f);
            const float nw = juce::GlyphArrangement::getStringWidth (nf, num);
            bookPip (g, { cx - nw * 0.5f - 10.0f, ny }, 6.0f, skc::brass);
            bookPip (g, { cx + nw * 0.5f + 10.0f, ny }, 6.0f, skc::brass);
            g.setFont (nf);
            g.setColour (skc::brass);
            g.drawText (num, juce::Rectangle<float> (cx - 30.0f, ny - 8.0f, 60.0f, 16.0f), juce::Justification::centred, false);
            // the picture
            if (c.art)
            {
                const auto box = juce::Rectangle<float> (r.getX() + 8.0f, r.getY() + 26.0f, r.getWidth() - 16.0f, 44.0f);
                g.setGradientFill (juce::ColourGradient (skc::bg.interpolatedWith (skc::panel, 0.4f), box.getCentreX(), box.getBottom(),
                                                         skc::bg.darker (0.3f), box.getX(), box.getY(), true));
                g.fillRect (box);
                {
                    juce::Graphics::ScopedSaveState ss (g);
                    g.reduceClipRegion (box.toNearestInt());
                    c.art (g, box);
                }
                g.setColour (skc::border);
                g.drawRect (box, 1.0f);
            }
            // the name along the foot
            {
                juce::Graphics::ScopedSaveState ss (g);
                g.reduceClipRegion (p);
                const auto foot = juce::Rectangle<float> (r.getX(), r.getBottom() - 46.0f, r.getWidth(), 46.0f);
                g.setColour (skc::bg.withAlpha (0.9f));
                g.fillRect (foot);
                g.setColour (skc::border);
                g.fillRect (foot.getX(), foot.getY(), foot.getWidth(), 1.0f);
                g.setColour (skc::text);
                g.setFont (gr ? grimoire::display (15.0f) : skc::title (11.5f).withExtraKerningFactor (0.1f));
                g.drawFittedText (skc::tr (c.name).toUpperCase(), foot.withTrimmedTop (4.0f).withHeight (22.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
                g.setColour (skc::dim);
                g.setFont (gr ? grimoire::italic (12.0f) : skc::sans (9.5f));
                g.drawFittedText (skc::tr (c.sub), foot.withTrimmedTop (26.0f).withHeight (16.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
            }
        }

        void paintCard (juce::Graphics& g, const Card& c, int number)
        {
            if (c.poster) { paintPoster (g, c, number); return; }
            const bool gr = grimoire::on();
            const auto r = juce::Rectangle<float> (1.0f + (float) c.x, (float) c.y0, (float) (c.w > 0 ? c.w : getWidth()) - 2.0f, (float) juce::jmax (30, c.y1 - c.y0));
            juce::Path p;
            switch (skc::bookNo)
            {
                case 1:  p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 3.0f); break;
                case 3:  p.addRectangle (r); break;
                case 4:  p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 14.0f, 14.0f, true, false, false, true); break;
                default: p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 12.0f, 12.0f, true, true, false, false); break;
            }
            const auto top = gr ? skc::panel.interpolatedWith (bookTint(), 0.5f) : skc::panel.brighter (0.04f);
            g.setGradientFill (juce::ColourGradient (top, 0.0f, r.getY(), skc::panel.darker (0.25f), 0.0f, r.getBottom(), false));
            g.fillPath (p);
            g.setColour (skc::border);
            g.strokePath (p, juce::PathStrokeType (1.0f));
            if (skc::bookNo == 3)
            {
                g.setColour (skc::border.withAlpha (0.6f));
                g.drawRect (r.reduced (3.0f), 1.0f);
            }
            // header: pip, numeral, name, hairline
            const float hy = r.getY() + (float) c.hdr * 0.5f - 1.0f;
            const float x0 = r.getX() + (skc::bookNo == 2 ? 14.0f : 10.0f);
            bookPip (g, { x0 + 3.0f, hy }, 6.0f, skc::brass);
            const juce::Font f = gr ? grimoire::display (13.0f) : skc::title (10.5f);
            g.setFont (f);
            g.setColour (skc::brass);
            const auto num = romanNumeral (number);
            g.drawText (num, juce::Rectangle<float> (x0 + 12.0f, hy - 8.0f, 30.0f, 16.0f), juce::Justification::centredLeft, false);
            const float nx = x0 + 12.0f + juce::GlyphArrangement::getStringWidth (f, num) + 8.0f;
            const juce::String raw = skc::tr (c.name);
            const juce::String t = gr ? raw.toLowerCase().substring (0, 1).toUpperCase() + raw.toLowerCase().substring (1) : raw;
            g.setColour (skc::text);
            g.drawFittedText (t, juce::Rectangle<float> (nx, hy - 8.0f, r.getRight() - nx - 8.0f, 16.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
            g.setColour (skc::brass.withAlpha (0.35f));
            g.fillRect (r.getX() + 8.0f, r.getY() + (float) c.hdr - 3.0f, r.getWidth() - 16.0f, 1.0f);
        }

        std::vector<std::pair<juce::String, int>> headings;
        std::vector<Card> cards;
        std::vector<std::unique_ptr<ArtBox>> artBoxes;
    };

    //==========================================================================
    // Base for every map: ground, auto-ranging levels, the listener and boxes.
    // Opt-in (a map calls enableExpand() in its constructor): a small button on the map blows it up to fill the editor, and shrinks it back.
    // The Editor lays an expanded map out over the whole window (see mapBoundsFor).
    class ExpandButton : public juce::Button
    {
    public:
        ExpandButton() : juce::Button ("Expand map")
        {
            setTooltip ("Blow the map up to fill the window; press again to shrink it back.");
        }
        bool expanded = false;
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto r = getLocalBounds().toFloat().reduced (1.0f);
            g.setColour (skc::bg.withAlpha (over ? 0.95f : 0.78f));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (over || down ? skc::text : skc::brass);
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
            const float c = 5.0f, a = 4.0f;
            const auto q = r.reduced (4.5f);
            juce::Path p;
            if (! expanded)   // corners pointing out
            {
                p.startNewSubPath (q.getRight() - a, q.getY()); p.lineTo (q.getRight(), q.getY()); p.lineTo (q.getRight(), q.getY() + a);
                p.startNewSubPath (q.getX() + a, q.getBottom()); p.lineTo (q.getX(), q.getBottom()); p.lineTo (q.getX(), q.getBottom() - a);
                p.startNewSubPath (q.getRight(), q.getY()); p.lineTo (q.getCentreX() + 1.0f, q.getCentreY() - 1.0f);
                p.startNewSubPath (q.getX(), q.getBottom()); p.lineTo (q.getCentreX() - 1.0f, q.getCentreY() + 1.0f);
            }
            else              // corners pointing in
            {
                p.startNewSubPath (q.getRight() - a - c, q.getY() + c); p.lineTo (q.getRight() - c, q.getY() + c); p.lineTo (q.getRight() - c, q.getY() + a + c);
                p.startNewSubPath (q.getX() + a + c, q.getBottom() - c); p.lineTo (q.getX() + c, q.getBottom() - c); p.lineTo (q.getX() + c, q.getBottom() - a - c);
            }
            g.strokePath (p, juce::PathStrokeType (1.4f));
        }
    };

    //==========================================================================
    // The card effects on a page of wide Hand cards (opt-in: Editor::enableCardFx; SkCardFx.h). A transparent layer over the card
    // faces and under every control (the page's child just above the pictures); it takes no clicks. Off: hidden, no timer.
    class CardLayer : public juce::Component, private juce::Timer
    {
    public:
        CardLayer (SkProcessorBase& p, juce::Component& editorIn, Page& page, const std::vector<int>& finishes, const std::vector<int>& wakeOn = {})
            : proc (p), editor (editorIn), wakeParams (wakeOn), wakeMode (! wakeOn.empty())
        {
            setInterceptsMouseClicks (false, false);
            n = page.numFxCards();
            float minW = 1.0e9f;
            for (int i = 0; i < n; ++i) { geo.push_back (page.fxCard (i)); minW = juce::jmin (minW, geo.back().face.getWidth()); }
            cards.resize ((size_t) n);
            for (int i = 0; i < n; ++i)
            {
                auto& c = cards[(size_t) i];
                c.face.index = i;
                c.face.big = geo[(size_t) i].face.getWidth() > minW * 1.5f;
                c.finish = i < (int) finishes.size() ? (sk::fx::Finish) finishes[(size_t) i]
                                                     : sk::fx::guessFinish (geo[(size_t) i].name, geo[(size_t) i].sub, i, c.face.big);
                if (auto* b = geo[(size_t) i].box) c.home = b->getBounds().toFloat();
            }
            // the pictures were added card by card between the controls: send them to the back (they overlap nothing), then this layer
            // goes just above them, under every control
            int boxes = 0;
            std::vector<juce::Component*> arts;
            for (int i = 0; i < page.getNumChildComponents(); ++i)
                if (dynamic_cast<ArtBox*> (page.getChildComponent (i)) != nullptr) arts.push_back (page.getChildComponent (i));
            for (auto it = arts.rbegin(); it != arts.rend(); ++it) (*it)->toBack();
            boxes = (int) arts.size();
            page.addChildComponent (this, boxes);
            setBounds (page.getLocalBounds());
            editor.addMouseListener (this, true);
            lastSum = paramSum();
            lastPreset = sk::motion::presetClock().load();
        }
        ~CardLayer() override { stopTimer(); editor.removeMouseListener (this); }

        // follow the switch (the editor calls this ten times a second)
        void sync (int m)
        {
            if (m == fxMode) return;
            fxMode = m;
            setVisible (m != sk::fx::off);
            if (m != sk::fx::off)
            {
                sk::fx::Stone::get(); lastSum = paramSum(); startTimerHz (30);
                if (wakeMode)   // (the screenshot tool: SK_CARD_WAKE=n draws card n awake)
                    if (const char* w = std::getenv ("SK_CARD_WAKE"))
                        if (const int k = std::atoi (w); juce::isPositiveAndBelow (k, n) && mainAtTop (k)) { cards[(size_t) k].wake = 1.0f; cards[(size_t) k].awake = -1.0e6f; }
                if (! demoDone && std::getenv ("SK_CARD_DEMO") != nullptr)   // (the screenshot tool: a few seconds of the extras at once)
                    if (auto* pg = getParentComponent()) { demoDone = true; extras.demo (getLocalBounds().toFloat(), *pg, *this); }
            }
            else
            {
                stopTimer();
                extras = {};
                for (int i = 0; i < n; ++i) { auto& c = cards[(size_t) i]; c = Card { c.face.index, c.face.big, c.finish, c.home }; placeArt (i); }
            }
            repaint();
        }

        void paint (juce::Graphics& g) override
        {
            auto* pg = getParentComponent();
            if (pg == nullptr) return;
            for (int i = 0; i < n; ++i)
            {
                const auto& gc = geo[(size_t) i];
                if (! g.clipRegionIntersects (gc.face.toNearestInt().expanded (2))) continue;
                auto f = cards[(size_t) i].face;
                f.strength = 0.55f;   // (Full draws the cards as Calm does: Full only adds the rare shine)
                f.level = drawnLevel;
                const float top = gc.art.isEmpty() ? gc.face.getY() + 30.0f : gc.art.getBottom() + 4.0f;
                const float w = wakeMode ? cards[(size_t) i].wake : 1.0f;   // (wake mode: only a card that woke shows, fading in and out)
                if (w <= 0.002f) continue;
                if (w < 0.998f) g.beginTransparencyLayer (w);
                sk::fx::paintFace (g, gc.face, gc.shape, gc.art, gc.face.translated ((float) pg->getX(), (float) pg->getY()),
                                   cards[(size_t) i].finish, f, top, gc.face.getBottom() - 46.0f);
                if (w < 0.998f) g.endTransparencyLayer();
            }
            // the extras the switch turned on (embers, a ritual circle round a dial, cracks): over the faces, under every control
            extras.paint (g);
        }

    private:
        struct Card
        {
            Card() = default;
            Card (int idx, bool big, sk::fx::Finish fin, juce::Rectangle<float> h) : finish (fin), home (h) { face.index = idx; face.big = big; }
            sk::fx::Face face;
            sk::fx::Finish finish = sk::fx::none;
            juce::Rectangle<float> home;                     // the picture's place (soft skin: it wobbles with a pop)
            float ang = 0.0f, angV = 0.0f, sc = 0.0f, scV = 0.0f;
            float delay = -1.0f;                             // a pop waiting to start (a preset pops the cards one after another)
            float quiet = 9.0f;                              // seconds since a control on it last moved (a drag pops once, then glows)
            float sincePop = 99.0f;                          // seconds since it last popped
            float wake = 0.0f, awake = 99.0f;                // (wake mode) how much it shows, and seconds since it was last pointed at or turned with its main control at the top
        };

        double paramSum() const
        {
            double sum = 0.0;
            for (int i = 0; i < proc.numParams(); ++i) sum += (double) proc.getParam (i) * (1.0 + 0.0001 * (double) i);
            return sum;
        }

        void timerCallback() override
        {
            // 30 frames a second while something moves (a pop, a shine, the pointer on a card, embers), ten at rest
            constexpr float dt = 1.0f / 30.0f;                                            // (the springs' step)
            const float rdt = (float) juce::jmax (1, getTimerInterval()) * 0.001f;     // (real time since the last frame)
            if (! isShowing()) return;
            const bool calmMode = fxMode == sk::fx::calm;
            ++frame;
            {
                // the bone or obsidian: repaint once it is ready, and when the switch picks another
                const int tex = sk::fx::handTexture();
                const bool ready = sk::fx::Stone::get().ready.load();
                if (tex != texShown || (ready && ! stoneShown)) { texShown = tex; stoneShown = ready; repaint(); }
            }

            // the input level (relative to the last few seconds' peak), for the rims
            {
                const float env = proc.envAgo (0.0f, false);
                peak = juce::jmax (env, peak * 0.992f);
                const float lv = juce::jlimit (0.0f, 1.0f, env / juce::jmax (0.02f, peak));
                level = lv > level ? lv : sk::motion::approach (level, lv, rdt, 0.25f);
            }

            // the embers: a burst when the input turns suddenly loud (the input's peak over the last frame)
            {
                float inPeak = 0.0f;
                const int hops = juce::jlimit (1, 12, (int) (rdt * 100.0f) + 1);   // (10 ms each)
                for (int k = 0; k < hops; ++k) inPeak = juce::jmax (inPeak, proc.envAgo (10.0f * (float) k, false));
                if (auto* pg = getParentComponent()) extras.step (rdt, getLocalBounds().toFloat(), *pg, *this, inPeak);
            }

            // a preset pops every card, one after another (at most every ten seconds); a control moved under the pointer pops its card
            // (once per gesture, and at most every thirty seconds for each card): rare, so they stay a surprise
            const double sum = paramSum();
            const auto pc = sk::motion::presetClock().load();
            presetQuiet += rdt;
            if (pc != lastPreset)
            {
                lastPreset = pc;
                if (presetQuiet > 10.0f) for (int i = 0; i < n; ++i) cards[(size_t) i].delay = 0.07f * (float) i;
                presetQuiet = 0.0f;
            }
            else if (sum != lastSum)
            {
                const int target = dragCard >= 0 ? dragCard : hovered;
                if (juce::isPositiveAndBelow (target, n))
                {
                    auto& c = cards[(size_t) target];
                    if (c.quiet > 0.6f && c.sincePop > 30.0f && c.delay < 0.0f) c.delay = 0.0f;
                    c.quiet = 0.0f;
                }
            }
            lastSum = sum;

            // the rare shine (Full only): one card at a time, every twelve seconds
            if (! calmMode && n > 0)
            {
                sweepWait -= rdt;
                if (sweepWait <= 0.0f)
                {
                    cards[(size_t) sweepNext].face.sweep = 0.0f;
                    sweepNext = (sweepNext + 2) % n;
                    sweepWait = 45.0f;
                }
            }

            rimWait -= rdt;
            const bool levelMoved = std::abs (level - drawnLevel) > 0.06f && rimWait <= 0.0f;   // (the rims follow the level five times a second)
            if (levelMoved) rimWait = 0.2f;
            if (levelMoved) drawnLevel = level;

            anyLive = false;
            for (int i = 0; i < n; ++i)
            {
                auto& c = cards[(size_t) i];
                auto& f = c.face;
                bool live = false;
                c.quiet += rdt;
                c.sincePop += rdt;
                if (c.delay >= 0.0f)
                {
                    c.delay -= rdt;
                    if (c.delay < 0.0f) { kick (c, 0.4f, 0.5f); c.sincePop = 0.0f; }   // (Calm's pop in Full too)
                    live = true;
                }
                const float target = (i == hovered) ? 1.0f : 0.0f;
                if (std::abs (f.hover - target) > 0.002f) { f.hover += (target - f.hover) * 0.22f; live = true; }
                else f.hover = target;
                if (i == hovered) { const auto d = mouse - f.light; if (std::abs (d.x) + std::abs (d.y) > 0.002f) { f.light += d * 0.35f; live = true; } }
                if (f.sweep >= 0.0f) { f.sweep += dt / (f.big ? 1.6f : 1.1f); if (f.sweep > 1.0f) f.sweep = -1.0f; live = true; }
                f.pop = juce::jmax (0.0f, f.pop - dt * 2.2f);
                c.angV += (-120.0f * c.ang - 9.0f * c.angV) * dt;  c.ang += c.angV * dt;
                c.scV  += (-160.0f * c.sc  - 11.0f * c.scV) * dt;  c.sc  += c.scV * dt;
                if (f.pop > 0.0f || std::abs (c.ang) > 1.0e-4f || std::abs (c.angV) > 1.0e-3f || std::abs (c.sc) > 1.0e-4f) live = true;
                if (wakeMode)
                {
                    // a card wakes while the pointer is on it or a control on it is being turned, and only while its main control is at
                    // the top of its range; it fades out three seconds after
                    c.awake = ((i == hovered || i == dragCard) && mainAtTop (i)) ? 0.0f : c.awake + rdt;
                    const float want = c.awake < 3.0f ? 1.0f : 0.0f;
                    if (std::abs (c.wake - want) > 0.002f)
                    {
                        c.wake = want > c.wake ? juce::jmin (1.0f, c.wake + rdt / 0.35f) : juce::jmax (0.0f, c.wake - rdt / 1.2f);
                        repaint (geo[(size_t) i].face.expanded (2.0f).toNearestInt());
                        live = true;
                    }
                    else c.wake = want;
                    if (c.wake <= 0.0f) { placeArt (i); anyLive = anyLive || live; continue; }   // (asleep: nothing to draw)
                }
                placeArt (i);
                if (live) { f.t += dt; repaintAround (i); }
                else if (levelMoved) repaintRim (i);
                anyLive = anyLive || live;
            }
            const int want = (anyLive || extras.active() || hovered >= 0 || dragCard >= 0) ? 30 : 10;
            if (getTimerInterval() != 1000 / want) startTimerHz (want);
        }

        // (wake mode) the card's main control is at the top of its range
        bool mainAtTop (int i) const
        {
            if (! juce::isPositiveAndBelow (i, (int) wakeParams.size())) return false;
            const int p = wakeParams[(size_t) i];
            if (p == -2) return true;                    // (cardFxWakeOnPointer) any value: the pointer alone wakes it
            if (! juce::isPositiveAndBelow (p, proc.numParams())) return false;
            const auto& in = proc.info (p);
            return proc.getParam (p) >= in.hi - juce::jmax (1.0e-4f, 0.001f * (in.hi - in.lo));
        }

        static void kick (Card& c, float strength, float wobble)
        {
            c.face.pop = juce::jmax (c.face.pop, strength);
            c.angV += (c.angV >= 0.0f ? -1.0f : 1.0f) * 2.2f * strength * wobble;
            c.scV += 2.4f * strength * wobble;
        }

        void placeArt (int i)
        {
            auto* b = geo[(size_t) i].box;
            if (b == nullptr) return;
            const auto& c = cards[(size_t) i];
            const float s = 1.0f + c.sc * 0.5f;
            const auto ctr = c.home.getCentre();
            const bool active = std::abs (c.ang) + std::abs (c.sc) > 1.0e-3f;
            const auto tf = active ? juce::AffineTransform::rotation (c.ang * 0.12f, ctr.x, ctr.y).scaled (s, s, ctr.x, ctr.y) : juce::AffineTransform();
            if (tf != b->getTransform()) b->setTransform (tf);
        }

        // a card's face, all round its picture but not the picture itself (by far the dearest part of a card to paint)
        void repaintAround (int i)
        {
            const auto r = geo[(size_t) i].face.expanded (2.0f).toNearestInt();
            const auto a = geo[(size_t) i].art.expanded (1.0f).getSmallestIntegerContainer();
            if (a.isEmpty() || ! r.contains (a)) { repaint (r); return; }
            repaint (r.withBottom (a.getY()));
            repaint (r.withTop (a.getBottom()));
            repaint (r.withTop (a.getY()).withBottom (a.getBottom()).withRight (a.getX()));
            repaint (r.withTop (a.getY()).withBottom (a.getBottom()).withLeft (a.getRight()));
        }
        // only the rim (the level moved)
        void repaintRim (int i)
        {
            const auto r = geo[(size_t) i].face.expanded (1.0f).toNearestInt();
            constexpr int e = 9;
            repaint (r.withHeight (e)); repaint (r.withTop (r.getBottom() - e));
            repaint (r.withWidth (e));  repaint (r.withLeft (r.getRight() - e));
        }

        // (the editor's mouse, through addMouseListener: this layer itself takes no clicks)
        void track (const juce::MouseEvent& e)
        {
            auto* parent = getParentComponent();
            hovered = -1;
            if (parent == nullptr || ! parent->isShowing()) return;
            const auto p = e.getEventRelativeTo (this).position;
            if (! getLocalBounds().toFloat().contains (p)) return;
            for (int i = 0; i < n; ++i)
            {
                const auto r = geo[(size_t) i].face;
                if (r.contains (p)) { hovered = i; mouse = { (p.x - r.getX()) / r.getWidth(), (p.y - r.getY()) / r.getHeight() }; return; }
            }
        }
        void mouseMove  (const juce::MouseEvent& e) override { track (e); }
        void mouseEnter (const juce::MouseEvent& e) override { track (e); }
        void mouseDrag  (const juce::MouseEvent& e) override { track (e); }
        void mouseDown  (const juce::MouseEvent& e) override { track (e); dragCard = hovered; }
        void mouseUp    (const juce::MouseEvent& e) override { dragCard = -1; track (e); }
        void mouseExit  (const juce::MouseEvent& e) override
        {
            if (! editor.getLocalBounds().contains (e.getEventRelativeTo (&editor).getPosition())) hovered = -1;
        }

        SkProcessorBase& proc;
        juce::Component& editor;
        std::vector<int> wakeParams;                     // (wake mode) each card's main control
        bool wakeMode = false;
        std::vector<Page::FxCard> geo;
        std::vector<Card> cards;
        int n = 0, hovered = -1, dragCard = -1, sweepNext = 1, fxMode = -1, frame = 0;
        float sweepWait = 6.0f, peak = 0.02f, level = 0.0f, drawnLevel = 0.0f, presetQuiet = 99.0f, rimWait = 0.0f;
        bool anyLive = false;
        double lastSum = 0.0;
        juce::int64 lastPreset = 0;
        juce::Point<float> mouse { 0.5f, 0.5f };
        bool stoneShown = false, demoDone = false;
        int texShown = -1;
        sk::fx::Extras extras;
    };

    class MapBase : public juce::Component, protected juce::Timer
    {
    public:
        explicit MapBase (SkProcessorBase& p) : proc (p) { motes.seed (0xA11CE5u, sk::motion::currentLook().style); startTimerHz (30); }
        ~MapBase() override { stopTimer(); }

        // the map can be blown up to fill the editor (call from the constructor)
        void enableExpand()
        {
            addAndMakeVisible (expandBtn);
            expandBtn.onClick = [this] { setExpanded (! expanded); };
        }
        bool isExpanded() const { return expanded; }
        void setExpanded (bool on)
        {
            if (on == expanded) return;
            expanded = on;
            expandBtn.expanded = on;
            getProperties().set ("skExpanded", on);
            if (on) toFront (false); else toBack();   // (shrunk, the map goes back under the lists on the plate)
            if (auto* parent = getParentComponent()) parent->resized();   // the editor lays an expanded map over the whole window
            resized();
            expandBtn.toFront (false);
            repaint();
        }
        void resized() override { if (expandBtn.isShowing() || expandBtn.getParentComponent() == this) expandBtn.setBounds (expandSpot()); }

    protected:
        // where the expand button sits in the map's own coordinates (the top right corner by default)
        virtual juce::Rectangle<int> expandSpot() const { return { getWidth() - 28, 6, 22, 22 }; }
        bool expanded = false;
        ExpandButton expandBtn;

    public:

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

        // light mode: the plate (and what sits on it) is a dark screen, so it paints with the dark look's text; given back after the children
        void paintOverChildren (juce::Graphics&) override
        {
            if (plateSwapped)
            {
                skc::text = swapText; skc::dim = swapDim; plateSwapped = false;
               #ifdef SK_LIGHT_PARCHMENT
                skc::bg = swapBg; skc::panel = swapPanel; skc::border = swapBorder; skc::line = swapLine; skc::brass = swapBrass;
               #endif
            }
        }
        bool plateSwapped = false;
        juce::Colour swapText, swapDim, swapBg, swapPanel, swapBorder, swapLine, swapBrass;

        float param (int i) const { return proc.getParam (i); }

       #ifdef SK_CACHE_CHROME
        juce::Image ground;
        juce::String groundKey;
       #endif

        void paintGroundOf (juce::Graphics& g)
        {
           #ifdef SK_GRIMOIRE_HAND
            if (sk::lightmode::on())
            {
                const auto b = getLocalBounds().toFloat();
                g.setColour (skc::screenBg); g.fillRect (b);
                g.setGradientFill (juce::ColourGradient (skc::brass.withAlpha (0.13f), b.getCentreX(), b.getCentreY(), skc::brass.withAlpha (0.0f), b.getCentreX() + 190.0f, b.getCentreY(), true));
                g.fillRect (b);
            }
            else
           #endif
            if (skc::softPlate)
            {
                const auto b = getLocalBounds().toFloat();
                g.setGradientFill (juce::ColourGradient (skc::plateBg().interpolatedWith (skc::brass, 0.16f), b.getCentreX(), b.getCentreY(), skc::plateBg().interpolatedWith (skc::brass, 0.04f).darker (0.3f), b.getX(), b.getY(), true));
                g.fillRect (b);
                skc::softTexture (g, b, skc::bookNo);
            }
        }

        void beginClip (juce::Graphics& g)
        {
            juce::Path clip;
           #ifdef SK_GRIMOIRE_HAND
            clip = sk::gm::cut (getLocalBounds().toFloat(), 14.0f);
           #else
            clip.addRoundedRectangle (getLocalBounds().toFloat(), skc::codex ? 3.0f : 10.0f);
           #endif
            g.saveState();
            g.reduceClipRegion (clip);
            g.setColour (skc::mapBg);
            g.fillAll();
            if (sk::lightmode::on() && ! plateSwapped)
            {
                plateSwapped = true; swapText = skc::text; swapDim = skc::dim; skc::text = skc::screenText; skc::dim = skc::screenDim;
               #ifdef SK_LIGHT_PARCHMENT
                // parchment: the plate is wholly dark, so its dials, graphs and values draw with the dark palette too (restored after the children)
                swapBg = skc::bg; swapPanel = skc::panel; swapBorder = skc::border; swapLine = skc::line; swapBrass = skc::brass;
                skc::bg = skc::screenBg; skc::panel = skc::screenPanel; skc::border = skc::screenBorder; skc::line = skc::screenLine; skc::brass = skc::screenBrass;
               #endif
            }
           #ifdef SK_CACHE_CHROME
            {
                // opt-in: the plate's ground never moves but the map is redrawn thirty times a second: keep it as a picture
                const float z = juce::jlimit (0.5f, 4.0f, (float) g.getInternalContext().getPhysicalPixelScaleFactor());
                const juce::String key = juce::String (getWidth()) + " " + juce::String (getHeight()) + " " + juce::String (z, 3) + " " + juce::String ((int) sk::lightmode::on())
                                         + " " + skc::plateBg().toString() + skc::brass.toString() + skc::screenBg.toString() + " " + juce::String (skc::bookNo);
                if (key != groundKey || ! ground.isValid())
                {
                    groundKey = key;
                    ground = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt ((float) getWidth() * z)), juce::jmax (1, juce::roundToInt ((float) getHeight() * z)), true);
                    juce::Graphics ig (ground);
                    ig.addTransform (juce::AffineTransform::scale (z));
                    paintGroundOf (ig);
                }
                g.setOpacity (1.0f);
                g.drawImageTransformed (ground, juce::AffineTransform::scale (1.0f / z));
            }
           #else
            paintGroundOf (g);
           #endif
            if (sk::motion::on())
            {
                // this plugin's own graphics, quiet, a little livelier with the sound
                const auto& lk = sk::motion::currentLook();
                sk::motion::drawMotes (g, motes, juce::jmin (16, lk.count), getLocalBounds().toFloat(),
                                       skc::brass.interpolatedWith (skc::text, lk.tint), outSm);
            }
            // the card effects' stone and fog (opt-in: Editor::enableCardFx; off by default)
            if (sk::fx::plateWanted() && ! sk::fx::wakeOnly())
                if (const int m = sk::fx::mode(); m != sk::fx::off) plateFx.under (g, getLocalBounds().toFloat(), (float) time, inSm, m == sk::fx::calm);
        }

        void endClip (juce::Graphics& g)
        {
            if (sk::fx::plateWanted() && ! sk::fx::wakeOnly())
                if (const int m = sk::fx::mode(); m != sk::fx::off) plateFx.over (g, getLocalBounds().toFloat(), inSm, m == sk::fx::calm);
            g.restoreState();
           #ifdef SK_GRIMOIRE_HAND
            {
                // the plate's frame: a cut line, warmer with the output, and a hollow diamond on each long edge
                const auto b = getLocalBounds().toFloat();
                const bool day = sk::lightmode::on();
                const auto edge = day ? juce::Colour (sk::gm::kLight.gold) : skc::brass;
                g.setColour (edge.withAlpha (juce::jlimit (0.0f, 1.0f, 0.6f + 0.4f * (sk::motion::on() ? outSm : 0.0f))));
                g.strokePath (sk::gm::cut (b.reduced (0.6f), 14.0f), juce::PathStrokeType (1.1f));
                g.setColour (edge.withAlpha (0.18f));
                g.strokePath (sk::gm::cut (b.reduced (4.0f), 12.0f), juce::PathStrokeType (0.8f));
                for (float y : { 4.6f, b.getHeight() - 4.6f })
                    sk::gm::hollowDiamond (g, { b.getCentreX(), y }, 4.2f, edge, day ? skc::screenBg : skc::bg);
                return;
            }
           #endif
            if (sk::motion::on() && outSm > 0.04f)
            {
                // the frame warms with the output level
                g.setColour (skc::brass.withAlpha (0.4f * outSm));
                g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), skc::codex ? 3.0f : 10.0f, 2.0f);
            }
            if (skc::soft) { if (skc::softPlate) { g.setColour (juce::Colours::black.withAlpha (0.55f)); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 10.0f, 1.4f); } return; }   // (the soft skin's plate is drawn by the editor)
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
           #ifdef SK_GRIMOIRE_HAND
            g.setColour (sk::lightmode::on() ? juce::Colour (sk::gm::kSlate.well) : skc::bg.withAlpha (0.9f));
            g.fillPath (sk::gm::cut (r, 6.0f));
            g.setColour (sk::gm::hand::lineColour (0.6f)); g.strokePath (sk::gm::cut (r.reduced (0.5f), 6.0f), juce::PathStrokeType (1.0f));
           #else
            g.setColour (skc::bg.withAlpha (0.82f));
            g.fillRoundedRectangle (r, 6.0f);
           #endif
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
        sk::fx::PlateFx plateFx;   // (the card effects' stone and fog: drawn only when the window opted in and the switch is on)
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
        int frame = 0;            // 0 = war table (the original plugins), 1 = Batch II codex, 2 = the Hand (the codex with cards), 3 = the wide Hand (a wide plate, a row of cards)
        juce::String book = "BOOK II";   // the codex ribbon (Batch III: "BOOK III")
        int bookNo = 2;                  // 1 to 4: which book's look the Hand frame (frame 2) wears
        int wideCards = 5;               // the wide Hand (frame 3): how many cards stand in the row under the plate
        // Opt-in (frames 1 and 2): a wide page. No map and no knob altar: the tab strip runs across the whole window, the
        // plugin's own `setHost()` component fills the area under it (860 x 432, laid out with `Page::addCard` cards), and
        // `setStrip()` gives it a permanent row at the foot of the window (760 x 40). `onTab` says which tab was chosen.
        bool widePage = false;
        // Opt-in (frame 3): more layouts, as an id. 0 = the wide Hand, (1 was the Rite Hand, deleted 2026-11-24), 2 = the Triptych (a left panel, a centre
        // scene and a right panel, `side()` and `side2()`, and a drawer of cards under them), 3 = the Tome (a left page that is the scene, a right page
        // of chapters (the tabs, with cards) and, under them, a margin (`side()`) that stays whatever the chapter).
        int layout = 0;
        // Opt-in (the Hand frames): the smallest the window may be dragged to, as a share of its design size. 0.7 (the default) is the kit's old limit; a plugin
        // whose text is too small at 0.7 can raise it (0.85 keeps the smallest text at 11 px or more).
        float minScale = 0.7f;
        // Opt-in (frame 3, Biome): a window of its own design size with an open middle. The header, footer and credit are the kit's; no plate,
        // tabs or cards: the plugin places its own controls in layoutStage() and draws behind them in paintStage().
        juce::Point<int> stage {};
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
           #ifdef SK_GRIMOIRE_HAND
            sk::gm::hand::key (g, b.withTrimmedBottom (1.0f), false, over, down, isEnabled() ? 1.0f : 0.75f);
           #else
            if (skc::parch()) skc::raisedKey (g, b, 6.0f, false, over, down);
            else if (grimoire::on())
            {
                if (over || down) { g.setColour (skc::brass.withAlpha (down ? 0.3f : 0.15f)); g.fillRoundedRectangle (b, 2.0f); }
                g.setColour (skc::brass.withAlpha (isEnabled() ? 1.0f : skc::dimmedAlpha (0.35f)));
                g.drawRoundedRectangle (b, 2.0f, 1.0f);
            }
            else
            {
                g.setColour (over ? skc::panel.brighter (0.1f) : skc::panel);
                g.fillRoundedRectangle (b, 5.0f);
                g.setColour (skc::border);
                g.drawRoundedRectangle (b, 5.0f, 1.0f);
            }
           #endif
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
           #ifdef SK_GRIMOIRE_HAND
            g.setColour (skc::text.withAlpha (isEnabled() ? 1.0f : skc::dimmedAlpha (0.35f)));
           #else
            g.setColour (((grimoire::on() && ! skc::parch()) ? skc::brass : skc::text).withAlpha (isEnabled() ? 1.0f : skc::dimmedAlpha (0.3f)));
           #endif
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
        float minScale() const { return spec.minScale; }
        bool isStage() const { return ! spec.stage.isOrigin(); }                 // EditorSpec::stage
        int designW() const { return isStage() ? spec.stage.x : kW; }
        int designH() const { return isStage() ? spec.stage.y : kH; }
        // (stage) for edits that do not come through this window's mouse (a web view): an undo step per edit, or per drag with hold
        void touched() { touchTicks = 30; }
        void holdUndo (bool hold) { undoHeld = hold; touchTicks = 30; }   // EditorSpec::minScale (the smallest window, as a share of the design size)
        static inline const juce::Rectangle<int> mapRect   { 20, 64, 540, 472 };
        static inline const juce::Rectangle<int> panelRect { 578, 64, 302, 472 };
        static constexpr int knobH = 108, pagesY = 64 + knobH + 42, pagesH = 536 - pagesY;
        // Batch II codex frame: pages on the left, the map on the right, gem knobs under the map
        static inline const juce::Rectangle<int> cxPanel { 20, 64, 302, 472 };
        static inline const juce::Rectangle<int> cxMap   { 340, 64, 540, 340 };
        static inline const juce::Rectangle<int> cxKnobs { 340, 412, 540, 124 };
        // wide page (EditorSpec::widePage): the tab strip and the plugin's host area span the window; the strip sits in the footer band
        static inline const juce::Rectangle<int> cxWide  { 20, 64, 860, 472 };
        static inline const juce::Rectangle<int> wideHost { 20, 104, 860, 432 };
        static inline const juce::Rectangle<int> wideStrip { 20, 550, 760, 40 };
        // the wide Hand (EditorSpec::frame = 3): a wide plate on top, a row of cards under it
        static inline const juce::Rectangle<int> plateRect { 20, 62, 860, 212 };
        static constexpr int kPosterGap = 9, kPosterY = 282, kPosterH = 308;

        Editor (SkProcessorBase& p, EditorSpec s)
            : proc (p), spec (std::move (s)), presetBar (p)
        {
            skc::codex = spec.frame == 1 || spec.frame == 2 || spec.frame == 3;
            skc::hand = spec.frame == 2 || spec.frame == 3;
            skc::wideHand = spec.frame == 3;
            skc::bookNo = juce::jlimit (1, 4, spec.bookNo);
            wide = spec.widePage && (spec.frame == 1 || spec.frame == 2);
            licenseButton.onClick = [this]
            {
                sk::lic::showDialog (*this, juce::String (proc.getName()),
                                     [this] (const juce::String& k) { return proc.activateLicense (k); },
                                     [this] { licenseButton.setVisible (false); });
            };
            if (skc::wideHand) licenseButton.setButtonText ("UNLICENSED");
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
           #ifndef GRIMOIRE_NO_CLASSIC
            addAndMakeVisible (styleSwitch);   // (kit plugins have no Classic style)
           #endif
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
                addChildComponent (pages[(size_t) i]);
            }

            presetBar.onSelect = [this] (int i) { proc.applyPreset (i); presetBar.setState (i, false); };
            presetBar.setState (proc.getPresetIndex(), proc.presetIsEdited());
        }

        ~Editor() override
        {
            stopTimer();
            setLookAndFeel (nullptr);
            sk::fx::Stone::joinAll();   // (see Stone: no thread may outlive the editor, or the host hangs on unload)
        }

        //======================================================================
        // Building helpers for derived editors (call in the constructor).
        void setMap (juce::Component& m) { map = &m; addAndMakeVisible (m); }
        // an expanded map (see MapBase::enableExpand) fills the window below the header
        juce::Rectangle<int> mapBoundsFor (juce::Rectangle<int> normal) const
        {
            return map != nullptr && (bool) map->getProperties().getWithDefault ("skExpanded", false) ? getLocalBounds().withTrimmedTop (58).reduced (10, 6) : normal;
        }

        // ---- the wide Hand (frame 3) ----
        // Opt-in (call before the first card): rows stand 30 px apart instead of 33, so a card holds a dial and three rows, or six rows (at 33 the sixth overlaps the card's name).
        void setTightRows (bool on = true) { tightRows = on; }
        // Opt-in (call before the first card): with several pages the strip of page tabs under the plate is not drawn and the cards keep the
        // full height; the plugin puts its own switch on the plate and calls selectTab(). (A second set of cards: Legion's two Hands.)
        void hideTabStrip (bool on = true) { tabsHidden = on; }
        // Opt-in (call before the first card): the card pictures this many px tall (default 44, which touches the controls by 1 px)
        // `page` (opt-in): only that page's pictures, when two pages differ
        void setPosterArtHeight (int h, int page = -1) { for (int i = 0; i < maxTabs; ++i) if (page < 0 || page == i) pages[(size_t) i].posterArtH = h; }
        // Opt-in: leave `px` of room before the next row of the current card (a taller picture, a big figure drawn by the plugin)
        void skipRoom (int page, int px) { posterCur[(size_t) page].y += px; }
        // A card of the row: its name and subtitle along the foot, an optional small picture at the top (draw into the rectangle).
        // The rows, choices, toggles, notes and buttons added next stand in this card, stacked; dial() puts a dial in it.
        void wideCard (int page, const juce::String& name, const juce::String& subtitle,
                       std::function<void (juce::Graphics&, juce::Rectangle<float>)> art = {}, int span = 1)
        {
            // `span` = how many of the row's units the card takes (spec.wideCards counts units): the grand layout's big card takes two
            auto& cu = posterCur[(size_t) page];
            const int n = juce::jmax (1, spec.wideCards);
            const int unit = (rowRect().getWidth() - (n - 1) * kPosterGap) / n;
            const int w = unit * span + kPosterGap * (span - 1);
            cu.x = cu.count * (unit + kPosterGap);
            cu.w = w;
            cu.y = art ? 74 : 34;
            cu.count += span;
            pages[(size_t) page].addPoster (name, subtitle, cu.x, w, posterPageH(), std::move (art));
        }

        Knob* dial (int page, int param, const juce::String& label = {}, int diameter = 56)
        {
            auto& cu = posterCur[(size_t) page];
            auto k = std::make_unique<Knob> (proc, param, label);
            const int h = diameter + 40;
            k->setBounds (cu.x + 10, cu.y + 2, cu.w - 20, h);
            pages[(size_t) page].addAndMakeVisible (*k);
            cu.y += h + 6;
            auto* raw = k.get();
            posterOwned.push_back (std::move (k));
            return raw;
        }

        // anything on the plate (the map): option lists, captions ... `r` is in the plate's own coordinates. Add after setMap().
        template <class C>
        C* plate (std::unique_ptr<C> c, juce::Rectangle<int> r)
        {
            // The widgets are children of the map (which sits on the plate), so `r` is simply the map's own coordinates.
            // (A blown-up map hides them: see resized().)
            auto* raw = c.get();
            if (map != nullptr)
            {
                c->setBounds (r);
                map->addAndMakeVisible (*c);
                plateKids.push_back (raw);
            }
            else
            {
                c->setBounds (r.translated (plateRect.getX(), plateRect.getY()));
                addAndMakeVisible (*c);
            }
            owned.push_back (std::unique_ptr<juce::Component> (c.release()));
            return raw;
        }

        // The Triptych's left panel (the Tome's margin): anything on the first side plate; `r` is in the side plate's own coordinates.
        template <class C>
        C* side (std::unique_ptr<C> c, juce::Rectangle<int> r)
        {
            auto* raw = c.get();
            c->setBounds (r.translated (sideRect().getX(), sideRect().getY()));
            addAndMakeVisible (*c);
            owned.push_back (std::unique_ptr<juce::Component> (c.release()));
            return raw;
        }

        // The Triptych's right panel: like side(), in the right panel's own coordinates.
        template <class C>
        C* side2 (std::unique_ptr<C> c, juce::Rectangle<int> r)
        {
            auto* raw = c.get();
            c->setBounds (r.translated (side2Rect().getX(), side2Rect().getY()));
            addAndMakeVisible (*c);
            owned.push_back (std::unique_ptr<juce::Component> (c.release()));
            return raw;
        }
        // A slider row on a side plate: the label and the value on one line, the slider under them. `r` is in the plate's coordinates; right = the right panel.
        Row* sideRow (int param, juce::Rectangle<int> r, const juce::String& label = {}, bool right = false)
        {
            auto* row = right ? side2 (std::make_unique<Row> (proc, param, label), r) : side (std::make_unique<Row> (proc, param, label), r);
            row->setStacked (true);
            return row;
        }

        // Wide page only: the plugin's own area under the tabs (wideHost) and its permanent row (wideStrip)
        void setHost (juce::Component& c) { host = &c; addAndMakeVisible (c); }
        void setStrip (juce::Component& c) { strip = &c; addAndMakeVisible (c); }
        std::function<void (int)> onTab;

        void heading (int page, const juce::String& text)
        {
            auto& pg = pages[(size_t) page];
            if (skc::wideHand) { wideCard (page, text, {}); return; }
            if (skc::hand)
            {
                handItems[(size_t) page].push_back ({ nullptr, text, 0, 0, true });
                pg.endCard (pg.cursor);
                if (pg.cursor > 0) pg.cursor += 6;
                pg.startCard (text, pg.cursor);
                pg.cursor += 26;
                return;
            }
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

        ChoiceGrid* choices (int page, int param, int cols, int rowH = 25)   // rowH: opt-in, for a card that is short of room
        {
            const int n = proc.info (param).numChoices;
            const int h = rowH * ((n + cols - 1) / cols);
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
        C* custom (int page, std::unique_ptr<C> c, int h) { return place (page, std::move (c), h, h + 4, false); }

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
            if (skc::hand)
                for (int i = 0; i < maxTabs; ++i)
                {
                    auto& pg = pages[(size_t) i];
                    pg.endCard (pg.cursor);
                    if (pg.cursor > kHandPageH) tightenPage (i);
                }
            ambient.toBack();
            showTab (0);
            setSize (designW(), designH());
            sk::motion::decorateSliders (*this);   // shift = fine control on every slider
            startTimerHz (10);
            finished = true;
        }

        // ---- card effects (opt-in; SkCardFx.h): finishes that say what each card does, stone, an ominous glow that follows the sound,
        // a pop when a control changes under your hand or a preset loads. Off by default: the Full / Calm / Off switch is shared by every
        // plugin. `ownGear` = the plugin wraps its gear pop-up's content with withFxSwitch(); false = the kit puts a small key in the header.
        // `finishes` = one sk::fx::Finish per card to override the guess from the card names (none = no finish).
        void enableCardFx (bool ownGear = true, std::vector<int> finishes = {})
        {
            if (! skc::wideHand) return;
            fxWanted = true;
            fxOwnGear = ownGear;
            fxFinishes = std::move (finishes);
            sk::fx::plateWanted() = true;
            if (! ownGear)
            {
                fxKey.setTooltip ("Card effects: Full, Calm or Off");
                fxKey.onClick = [this]
                {
                    auto box = std::make_unique<FxBox> (fxColours());
                    juce::CallOutBox::launchAsynchronously (std::move (box), getLocalArea (&fxKey, fxKey.getLocalBounds()), this);
                };
                addAndMakeVisible (fxKey);
                resized();
            }
        }
        // Opt-in light mode (SkLight.h): a key in the header that turns the window's dark greys into light greys and back. Call before finish().
        void enableLightMode()
        {
            lightWanted = true;
            lightKey.setTooltip ("Light mode: the dark greys become light greys (kept for every Audio Summoner plugin that has it).");
            lightKey.onClick = [this] { sk::lightmode::set (! sk::lightmode::on()); styleChanged(); };
            addAndMakeVisible (lightKey);
            resized();
        }
        // Opt-in (Beastiary): the card effects show only on a card that wakes: one the pointer is on or whose control is being turned, while
        // its main control (one parameter per card, in card order; -1 = never) is at the top of its range; it fades out three seconds after.
        // The rest of the window and the plate stay as they are with the effects off. Call before enableCardFx().
        void cardFxWakeOn (std::vector<int> mainParams) { fxWake = std::move (mainParams); sk::fx::wakeOnly() = true; }
        // Opt-in: the same, with no control rule: a card wakes while the pointer is on it or one of its controls is turned.
        void cardFxWakeOnPointer() { cardFxWakeOn (std::vector<int> (64, -2)); }
        // a gear pop-up's content with the card-effects switch at its foot (unchanged when the window has not called enableCardFx)
        std::unique_ptr<juce::Component> withFxSwitch (std::unique_ptr<juce::Component> c)
        {
            if (! fxWanted) return c;
            return std::make_unique<sk::fx::WithSwitch> (std::move (c), fxColours(), [] (float h) { return skc::sans (h); });
        }
        static sk::fx::EffectsSwitch::Colours fxColours() { return { skc::text, skc::dim, skc::brass, skc::line, skc::panel.darker (0.2f) }; }

    protected:
        // Per-plugin hooks
        virtual void tick() {}
        virtual void layoutStage() {}                    // EditorSpec::stage
        virtual void paintStage (juce::Graphics&) {}
        bool undoHeld = false;
        virtual void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
        {
            juce::ignoreUnused (labels, values, rightLabel, rightValue);
        }

        juce::String fmt (int param) const { return skc::formatValue (proc.info (param), proc.getParam (param)); }

        SkProcessorBase& proc;

    private:
        template <class C>
        C* place (int page, std::unique_ptr<C> c, int h, int advance, bool insideCard = true)
        {
            auto& pg = pages[(size_t) page];
            if (skc::wideHand)
            {
                auto& cu = posterCur[(size_t) page];
                int hh = h, adv = advance;
                if (auto* r = dynamic_cast<Row*> (c.get())) { r->setStacked (true); hh = tightRows ? 27 : 30; adv = tightRows ? 30 : 33; }
                else if (auto* n = dynamic_cast<Note*> (c.get())) { hh = n->heightFor (cu.w - 20); adv = hh + 4; }
                c->setBounds (cu.x + 10, cu.y, cu.w - 20, hh);
                pg.addAndMakeVisible (*c);
                cu.y += adv;
                auto* raw = c.get();
                owned.push_back (std::unique_ptr<juce::Component> (c.release()));
                return raw;
            }
            const int inset = skc::hand && insideCard ? 10 : 0;   // the Hand frame keeps rows inside their card (a plugin's own panel keeps the full width)
            c->setBounds (inset, pg.cursor, panelRect.getWidth() - 2 * inset, h);
            pg.addAndMakeVisible (*c);
            if (skc::hand) handItems[(size_t) page].push_back ({ c.get(), {}, h, advance, insideCard });
            pg.cursor += advance;
            jassert (pg.cursor <= ((skc::codex || knobs.empty()) ? 440 : pagesH + 4));
            auto* raw = c.get();
            owned.push_back (std::unique_ptr<juce::Component> (c.release()));
            return raw;
        }

        // A Hand page whose cards are taller than the page (Lich's OUT, say) squeezes its card headers, gaps and row
        // spacing a little, one step at a time, until it fits; the rows keep their height.
        void tightenPage (int index)
        {
            auto& pg = pages[(size_t) index];
            const auto& items = handItems[(size_t) index];
            struct Level { int hdr, gap, shave; };
            static const Level levels[] = { { 24, 4, 1 }, { 22, 3, 2 }, { 22, 2, 3 } };
            auto spacing = [] (const HandItem& it, const Level& L) { return juce::jmax (it.h + 1, it.adv - L.shave); };
            auto total = [&] (const Level& L)
            {
                int y = 0;
                for (auto& it : items)
                {
                    if (it.c == nullptr) { if (y > 0) y += L.gap; y += L.hdr; }
                    else y += spacing (it, L);
                }
                return y + 2;
            };
            const Level* use = &levels[2];
            for (auto& L : levels) if (total (L) <= kHandPageH) { use = &L; break; }
            pg.clearCards();
            int y = 0;
            for (auto& it : items)
            {
                if (it.c == nullptr)
                {
                    pg.endCard (y);
                    if (y > 0) y += use->gap;
                    pg.startCard (it.name, y, use->hdr);
                    y += use->hdr;
                }
                else
                {
                    const int inset = it.inside ? 10 : 0;
                    it.c->setBounds (inset, y, panelRect.getWidth() - 2 * inset, it.h);
                    y += spacing (it, *use);
                }
            }
            pg.endCard (y);
            pg.cursor = y;
        }

        void showTab (int index)
        {
            if (wide)
            {
                for (int i = 0; i < numTabs; ++i) tabs[(size_t) i]->setToggleState (i == index, juce::dontSendNotification);
                started = true;
                // the plugin swaps its own pages in onTab: whatever it makes visible fades in (55 ms, as the narrow pages do)
                std::vector<juce::Component*> before;
                std::function<void (juce::Component&, int)> gather = [&] (juce::Component& c, int depth)
                {
                    for (auto* k : c.getChildren()) { if (k->isVisible()) { before.push_back (k); if (depth < 3) gather (*k, depth + 1); } }
                };
                gather (*this, 0);
                if (onTab) onTab (index);
                if (sk::motion::on())
                {
                    std::function<void (juce::Component&, int)> fade = [&] (juce::Component& c, int depth)
                    {
                        for (auto* k : c.getChildren())
                        {
                            if (! k->isVisible()) continue;
                            if (std::find (before.begin(), before.end(), k) == before.end() && k->getWidth() * k->getHeight() > 1500)
                                juce::Desktop::getInstance().getAnimator().fadeIn (k, 55);   // newly shown: do not look inside it
                            else if (depth < 3) fade (*k, depth + 1);
                        }
                    };
                    fade (*this, 0);
                }
                return;
            }
            for (int i = 0; i < numTabs; ++i)
            {
                tabs[(size_t) i]->setToggleState (i == index, juce::dontSendNotification);
                if (i != index) pages[(size_t) i].setVisible (false);
            }
            // the new page fades in (55 ms, twice as fast as the tab turn demo)
            if (sk::motion::on() && started && ! pages[(size_t) index].isVisible())
                juce::Desktop::getInstance().getAnimator().fadeIn (&pages[(size_t) index], 55);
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
            if (undoHeld || juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) return;   // mid-gesture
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

        double lastParamSum = 0.0;

        #ifdef SK_ART_STILL

        juce::uint32 lastArtSkin = 0;

        #endif
        int artTick = 0;

        void timerCallback() override
        {
            if (fxWanted && finished)
            {
                const int m = sk::fx::mode();
                if (m != sk::fx::off && ! fxBuilt) buildCardFx();   // (built the first time the switch is on: until then the window is untouched)
                for (auto& l : cardLayers) l->sync (m);
                if ((m != sk::fx::off) != fxControlsOn) { fxControlsOn = (m != sk::fx::off); repaint(); }   // knobs and sliders change look (controls3d)
            }
            trackUndo();
            presetBar.setState (proc.getPresetIndex(), proc.presetIsEdited());
            const int mode = proc.getOutputMode();
            const bool surround = mode >= 2;
            if (lfeRow != nullptr) lfeRow->setDimmed (! surround, "5.1 / 7.1 only");
            if (headphonesRow != nullptr)
            {
                headphonesRow->setAlpha (surround ? skc::dimmedAlpha (0.4f) : 1.0f);
                headphonesRow->setInterceptsMouseClicks (! surround, ! surround);
            }
            tick();
            if (skc::wideHand)
            {
                // the pictures on the cards follow the settings: repaint the row when any value moved
                double sum = 0.0;
                for (int i = 0; i < proc.numParams(); ++i) sum += (double) proc.getParam (i) * (1.0 + 0.0001 * (double) i);
                // (the soft skin's pictures are boxes of their own: only they are repainted, not the whole row; live ones (levels, meters) about ten times a second)
                const bool changed = sum != lastParamSum;
                lastParamSum = sum;
                bool boxed = false;
               #ifdef SK_ART_STILL   // opt-in: the pictures follow the settings only (no levels or meters in them): redrawn when a value or the skin changes
                const auto skin = skc::brass.getARGB() ^ (skc::bg.getARGB() << 1) ^ (juce::uint32) sk::lightmode::on();
                const bool live = skin != lastArtSkin;
                lastArtSkin = skin;
               #else
                const bool live = ++artTick % 3 == 0;
               #endif
                if (changed || live) for (auto& pg : pages) boxed = pg.repaintArt() || boxed;
                if (changed && ! boxed) repaint (0, posterY() - 4, kW, kH - posterY() + 4);
            }
            repaint (0, footY - 6, kW, kH - footY + 6);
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
            presetBar.setBounds (designW() - 20 - 270, 18, 270, 30);
            helpButton.setBounds (designW() - 20 - 270 - 4 - 26, 20, 26, 26);
            const bool fxKeyShown = fxWanted && ! fxOwnGear;   // (card effects without a gear of the plugin's own: a small key left of "?")
            const int lightW = lightWanted ? 30 : 0;
            if (lightWanted) lightKey.setBounds (helpButton.getX() - 4 - 26, 20, 26, 26);
            if (fxKeyShown) fxKey.setBounds (helpButton.getX() - 4 - 26 - lightW, 20, 26, 26);
            bypassButton.setBounds (helpButton.getX() - 6 - 66 - (fxKeyShown ? 30 : 0) - lightW, 18, 66, 30);
            redoButton.setBounds (bypassButton.getX() - 8 - 30, 18, 30, 30);
            undoButton.setBounds (redoButton.getX() - 4 - 30, 18, 30, 30);
            if (hasExtraButton) extraButton.setBounds (undoButton.getX() - 6 - 100, 22, 100, 22);   // opt-in (setExtraButton): left of undo
            const int licRight = hasExtraButton ? extraButton.getX() : undoButton.getX();
            if (skc::wideHand) licenseButton.setBounds (licRight - 4 - (hasExtraButton ? 100 : 140), 22, hasExtraButton ? 100 : 140, 22);   // the wide Hand's footer is full: the licence button sits in the header (100 wide beside an extra button, so it clears the title block)
            else licenseButton.setBounds (20, kH - 33, 200, 22);
            styleSwitch.setBounds (430, footY + 9, 140, 24);

            if (isStage()) { layoutStage(); return; }

            if (skc::wideHand)
            {
                if (map != nullptr) map->setBounds (mapBoundsFor (sceneRect()));
                {
                    const bool blown = map != nullptr && (bool) map->getProperties().getWithDefault ("skExpanded", false);
                    for (auto* k : plateKids) if (k != nullptr) k->setVisible (! blown);
                }
                const int th = posterTabsH();
                const int tabW = juce::jmin (110, rowRect().getWidth() / juce::jmax (1, numTabs));
                for (int i = 0; i < numTabs; ++i)
                {
                    tabs[(size_t) i]->setVisible (numTabs > 1 && ! tabsHidden);
                    tabs[(size_t) i]->setBounds (rowRect().getX() + i * tabW, posterY() - 2, tabW, 22);
                }
                for (auto& page : pages)
                    page.setBounds (rowRect().getX(), posterY() + th, rowRect().getWidth(), posterPageH());
                return;
            }

            if (skc::codex)
            {
                if (wide)
                {
                    const int tw = cxWide.getWidth() / numTabs;
                    for (int i = 0; i < numTabs; ++i)
                        tabs[(size_t) i]->setBounds (cxWide.getX() + i * tw, cxWide.getY(), i == numTabs - 1 ? cxWide.getRight() - (cxWide.getX() + i * tw) : tw, 28);
                    if (host != nullptr) host->setBounds (wideHost);
                    if (strip != nullptr) strip->setBounds (wideStrip);
                    return;
                }
                if (map != nullptr) map->setBounds (cxMap);
                const int nk = (int) knobs.size();
                if (nk > 0)
                {
                    const int kw = cxKnobs.getWidth() / nk;
                    for (int i = 0; i < nk; ++i)
                        knobs[(size_t) i]->setBounds (cxKnobs.getX() + i * kw, cxKnobs.getY(), kw, cxKnobs.getHeight());
                }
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

        void paintSoftChrome (juce::Graphics& g)
        {
           #ifdef SK_GRIMOIRE_HAND
            paintHandChrome (g);
            return;
           #endif
            const auto r = getLocalBounds().toFloat();
            g.setColour (skc::bg); g.fillRect (r);
            if (skc::softBackTint)
            {
                // the window keeps the Book's colour: a deep wine (Book I), slate, olive or violet, with a soft light behind the plate and a faint woven lattice
                const auto tint0 = skc::softBackColour.getAlpha() > 0 ? skc::softBackColour : skc::grimoireAccent().accent.darker (0.65f);
                const auto tint = sk::lightmode::on() ? sk::lightmode::toLight (tint0) : tint0;   // (the plugin's own colour, deepened, unless it names one)
                // a merge of the two: slate at the top, fading to the Book's colour from halfway down (wine at the foot), a very faint lattice
                {
                    juce::ColourGradient grad (skc::bg, 0.0f, 0.0f, skc::bg.interpolatedWith (tint, 0.5f), 0.0f, r.getHeight(), false);
                    grad.addColour (0.42, skc::bg);
                    if (skc::parch()) grad = juce::ColourGradient (skc::bg, 0.0f, 0.0f, skc::bg, 0.0f, r.getHeight(), false);   // parchment: flat paper
                    else if (sk::lightmode::on())   // light mode: the same fall, in light slate, a little deeper at the foot
                    {
                        grad = juce::ColourGradient (sk::lightmode::tone (0.72f), 0.0f, 0.0f, sk::lightmode::tone (0.52f), 0.0f, r.getHeight(), false);
                        grad.addColour (0.42, sk::lightmode::tone (0.66f));
                    }
                    g.setGradientFill (grad);
                    g.fillRect (r);
                }
                g.setColour (tint.brighter (0.9f).withAlpha (0.025f));
                for (float x = -r.getHeight(); x < r.getWidth(); x += 13.0f) { g.drawLine (x, 0.0f, x + r.getHeight(), r.getHeight(), 1.0f); g.drawLine (x + r.getHeight(), 0.0f, x, r.getHeight(), 1.0f); }
            }
            if (skc::parch()) { g.setTiledImageFill (skc::parchGrain(), 0, 0, 1.0f); g.fillRect (r); }
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.035f), r.getCentreX(), 0.0f, juce::Colours::transparentBlack, r.getCentreX(), 260.0f, false));
            g.fillRect (r);
            if (skc::soft)
            {
                // the plugin's emblem in a round badge, in its accent
                const juce::Rectangle<float> badge (20.0f, 10.0f, 46.0f, 46.0f);
                skc::softPanel (g, badge, 23.0f);
                g.setColour (skc::brass.withAlpha (0.35f)); g.drawEllipse (badge.reduced (4.0f), 1.0f);
                drawEmblem (g, spec.emblem, badge.reduced (13.0f), skc::brass);
            }
            const juce::String t = (spec.grimoireTitleA + spec.grimoireTitleB).toUpperCase();
            g.setColour (skc::text); g.setFont (skc::sans (21.0f).withExtraKerningFactor (0.3f));
            g.drawText (t, 74, 8, 300, 28, juce::Justification::centredLeft, false);
            g.setColour (skc::dim); g.setFont (skc::sans (9.5f).withExtraKerningFactor (0.12f));
            g.drawFittedText (spec.grimoireTagline, 75, 34, 215, 20, juce::Justification::centredLeft, 1, 0.55f);
            if (skc::wideHand) skc::softPanel (g, sceneRect().toFloat(), skc::softRadius + 2.0f, false);   // (no runes on the plate)
            // the old gilt borders, kept: a bracket in each corner of the window and of the plate, in the plugin's accent
            if (skc::parch())
            {
                skc::parchFrame (g, r);
                if (skc::wideHand) { g.setColour (skc::parchEdge()); g.drawRoundedRectangle (sceneRect().toFloat().reduced (0.5f), skc::softRadius + 2.0f, 1.0f); }
            }
            else
            {
            g.setColour (skc::brass.withAlpha (0.22f)); g.drawRect (r.reduced (6.5f), 1.0f);   // (the hairline frame)
            bookCorners (g, r.reduced (6.0f), skc::brass.withAlpha (0.8f), 18.0f, 1.5f);
            if (skc::wideHand) bookCorners (g, sceneRect().toFloat().expanded (3.0f), skc::brass.withAlpha (0.75f), 14.0f, 1.4f);
            }
        }

       #ifdef SK_GRIMOIRE_HAND
        // the grimoire look: the ground (dark keeps the Book's colours, light is parchment), the mark, the name and a fading rule
        void paintHandChrome (juce::Graphics& g)
        {
           #ifdef SK_CACHE_CHROME
            // opt-in: the ground, its lattice of 200-odd hairlines, the mark and the name never move, but they were drawn again every time a
            // mote, a map or a value changed above them (most of the window's time). Kept as a picture at the screen's own pixel scale.
            const float z = juce::jlimit (0.5f, 4.0f, (float) g.getInternalContext().getPhysicalPixelScaleFactor());
            const juce::String key = juce::String (getWidth()) + " " + juce::String (getHeight()) + " " + juce::String (z, 3) + " " + juce::String ((int) sk::lightmode::on())
                                     + " " + skc::bg.toString() + skc::brass.toString() + skc::text.toString() + skc::dim.toString() + skc::softBackColour.toString()
                                     + skc::grimoireAccent().accent.toString() + " " + juce::String (licenseButton.isVisible() ? licenseButton.getX() : -1);
            if (key != chromeKey || ! chrome.isValid())
            {
                chromeKey = key;
                chrome = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt ((float) getWidth() * z)), juce::jmax (1, juce::roundToInt ((float) getHeight() * z)), true);
                juce::Graphics ig (chrome);
                ig.addTransform (juce::AffineTransform::scale (z));
                drawHandChrome (ig);
            }
            g.setOpacity (1.0f);
            g.drawImageTransformed (chrome, juce::AffineTransform::scale (1.0f / z));
        }

        juce::Image chrome;
        juce::String chromeKey;

        void drawHandChrome (juce::Graphics& g)
        {
           #endif
            const auto r = getLocalBounds().toFloat();
            const bool day = sk::lightmode::on();
            if (day) sk::gm::paintGround (g, r.getWidth(), r.getHeight());
            else
            {
                const auto tint = skc::softBackColour.getAlpha() > 0 ? skc::softBackColour : skc::grimoireAccent().accent.darker (0.65f);
                juce::ColourGradient grad (skc::bg, 0.0f, 0.0f, skc::bg.interpolatedWith (tint, 0.5f), 0.0f, r.getHeight(), false);
                grad.addColour (0.42, skc::bg);
                g.setGradientFill (grad); g.fillRect (r);
                g.setColour (tint.brighter (0.9f).withAlpha (0.025f));
                for (float x = -r.getHeight(); x < r.getWidth(); x += 13.0f) { g.drawLine (x, 0.0f, x + r.getHeight(), r.getHeight(), 1.0f); g.drawLine (x + r.getHeight(), 0.0f, x, r.getHeight(), 1.0f); }
            }
            const auto gold = day ? juce::Colour (sk::gm::kLight.gold) : skc::brass;
            const juce::Point<float> m (43.0f, 32.0f);
            const float half = 21.0f;
            g.setColour (day ? juce::Colour (sk::gm::kLight.panel) : juce::Colour (0xff1c2025)); g.fillPath (sk::gm::diamondPath (m, half));
            g.setColour (gold.withAlpha (0.95f)); g.strokePath (sk::gm::diamondPath (m, half), juce::PathStrokeType (1.4f));
            g.setColour (gold.withAlpha (0.35f)); g.strokePath (sk::gm::diamondPath (m, half - 3.2f), juce::PathStrokeType (0.8f));
            for (float dy : { -half, half }) sk::gm::diamond (g, { m.x, m.y + dy }, 2.5f, gold);
            g.setColour (skc::text.withAlpha (0.85f)); g.drawEllipse (m.x - 11.0f, m.y - 11.0f, 22.0f, 22.0f, 1.1f);
            drawEmblem (g, spec.emblem, juce::Rectangle<float> (16.0f, 16.0f).withCentre (m), skc::brass);
            const float room = licenseButton.isVisible() && licenseButton.getX() > 160 ? (float) licenseButton.getX() - 83.0f : 300.0f;
            g.setColour (skc::text); g.setFont (skc::title (26.0f));
            g.drawText (spec.grimoireTitleA + spec.grimoireTitleB, juce::Rectangle<float> (74.0f, 6.0f, room, 34.0f), juce::Justification::centredLeft, false);
            g.setColour (skc::dim); g.setFont (grimoire::italic (11.5f));
            g.drawFittedText (spec.grimoireTagline, juce::Rectangle<float> (75.0f, 38.0f, room, 16.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
            sk::gm::hand::fadingRule (g, 16.0f, r.getWidth() - 16.0f, 57.0f, gold.withAlpha (0.45f));
            sk::gm::hand::fadingRule (g, 16.0f, r.getWidth() - 16.0f, isStage() ? r.getHeight() - 32.0f : 592.0f, gold.withAlpha (0.4f));
        }
       #endif

        void paintCodexChrome (juce::Graphics& g)
        {
            if (skc::soft) { paintSoftChrome (g); return; }
            const auto r = getLocalBounds().toFloat();
            if (grimoire::on())
            {
                g.setColour (grimoire::col::bg);
                g.fillRect (r);
                // the glow comes up from behind the map
                const auto glowC = skc::hand ? skc::grimoireAccent().glow.interpolatedWith (bookTint(), 0.35f) : skc::grimoireAccent().glow;
                const auto mr = skc::wideHand ? sceneRect() : cxMap;
                g.setGradientFill (juce::ColourGradient (glowC.withAlpha (0.95f), (float) mr.getCentreX(), (float) mr.getCentreY(),
                                                         glowC.withAlpha (0.0f), (float) mr.getCentreX() + 470.0f, (float) mr.getCentreY(), true));
                g.fillRect (r);
            }
            else
                g.fillAll (skc::bg);

            // a gilt inner frame round the whole window
            g.setColour (skc::border.withAlpha (0.7f));
            g.drawRect (r.reduced (6.5f), 1.0f);
            if (skc::hand) bookCorners (g, r.reduced (6.0f), skc::brass.withAlpha (0.8f), 18.0f, 1.5f);
            else giltCorners (g, r.reduced (6.0f), skc::brass.withAlpha (0.8f), 18.0f, 1.5f);

            // the seal: the emblem inside a double ring, "II" on its rim
            const juce::Point<float> sc (42.0f, 33.0f);
            g.setColour (skc::panel);
            g.fillEllipse (sc.x - 21.0f, sc.y - 21.0f, 42.0f, 42.0f);
            const auto wax = skc::hand ? waxColour() : skc::brass;
            g.setColour (wax);
            g.drawEllipse (sc.x - 21.0f, sc.y - 21.0f, 42.0f, 42.0f, 1.4f);
            g.setColour (wax.withAlpha (0.5f));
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
                g.drawText (spec.grimoireTagline, 75, 36, licenseButton.isVisible() && licenseButton.getX() > 160 ? juce::jmin (380, licenseButton.getX() - 83) : 380, 18, juce::Justification::centredLeft, true);   // (cut with … before the UNLICENSED key, not under it)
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
            // the ribbon grows only if the (scaled) text would not fit inside it
            const float ribTextW = juce::GlyphArrangement::getStringWidth (skc::sans (8.5f, true).withExtraKerningFactor (0.15f), spec.book);
            const juce::Rectangle<float> rib (74.0f + tw + 12.0f, 13.0f, juce::jmax (50.0f + 6.0f * (float) juce::jmax (0, spec.book.length() - 7), ribTextW + 22.0f), 16.0f);
            juce::Path rp;
            rp.startNewSubPath (rib.getX(), rib.getY());
            rp.lineTo (rib.getRight(), rib.getY());
            const float notch = ! skc::hand ? 5.0f : (skc::bookNo == 1 ? 0.0f : skc::bookNo == 3 ? -6.0f : skc::bookNo == 4 ? 9.0f : 5.0f);
            if (notch != 0.0f) rp.lineTo (rib.getRight() - notch, rib.getCentreY());
            rp.lineTo (rib.getRight(), rib.getBottom());
            rp.lineTo (rib.getX(), rib.getBottom());
            rp.closeSubPath();
            const auto ribC = skc::hand ? waxColour() : skc::brass;
            g.setColour (ribC.withAlpha (0.2f));
            g.fillPath (rp);
            g.setColour (ribC);
            g.strokePath (rp, juce::PathStrokeType (1.0f));
            g.setFont (skc::sans (8.5f, true).withExtraKerningFactor (0.15f));
            g.drawText (spec.book, rib.withTrimmedRight (5.0f), juce::Justification::centred, false);

            // the gem-knob altar under the map
            if (! knobs.empty())
            {
                const auto kr = cxKnobs.toFloat();
                g.setColour (skc::panel);
                g.fillRoundedRectangle (kr, 3.0f);
                g.setColour (skc::border);
                g.drawRoundedRectangle (kr.reduced (0.5f), 3.0f, 1.0f);
                if (skc::hand) bookCorners (g, kr.reduced (1.0f), skc::brass.withAlpha (0.7f), 9.0f, 1.2f);
                else giltCorners (g, kr.reduced (1.0f), skc::brass.withAlpha (0.7f), 9.0f, 1.2f);
                const int nk = (int) knobs.size();
                g.setColour (skc::border);
                for (int i = 1; i < nk; ++i)
                {
                    const float x = kr.getX() + kr.getWidth() * (float) i / (float) nk;
                    for (float y = kr.getY() + 14.0f; y < kr.getBottom() - 14.0f; y += 4.0f) g.fillRect (x, y, 1.0f, 1.5f);
                }
            }
            // a hairline under the bookmark tabs
            if (skc::wideHand)
            {
                bookCorners (g, sceneRect().toFloat().expanded (3.0f), skc::brass.withAlpha (0.75f), 14.0f, 1.4f);   // the plate's gilt corners
                if (layoutId() >= 2)   // the side plate(s) beside the scene card (the Tome's margin under its page of cards)
                {
                    juce::Rectangle<int> plates[2] = { sideRect(), side2Rect() };
                    for (int i = 0; i < (layoutId() == 2 ? 2 : 1); ++i)
                    {
                        const auto sr = plates[i].toFloat();
                        g.setColour (skc::panel.withAlpha (0.55f)); g.fillRoundedRectangle (sr, 3.0f);
                        g.setColour (skc::border); g.drawRoundedRectangle (sr.reduced (0.5f), 3.0f, 1.0f);
                        bookCorners (g, sr.expanded (3.0f), skc::brass.withAlpha (0.75f), 14.0f, 1.4f);
                    }
                }
                return;
            }
            g.setColour (skc::brass.withAlpha (0.6f));
            g.fillRect (cxPanel.getX(), cxPanel.getY() + 28, wide ? cxWide.getWidth() : cxPanel.getWidth(), 1);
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

            // footer (the wide Hand puts it in one line with the credit, under the cards)
            const int fy = isStage() ? designH() - 32 : skc::wideHand ? 592 : footY;
            const int fo = skc::wideHand ? 6 : 10;   // (the wide Hand lifts its footer row off the frame)
            if (! skc::wideHand) g.fillRect (20, footY, kW - 40, 1);
            g.setFont (skc::sans (11.0f));
            juce::StringArray labels, values;
            juce::String rl, rv;
            footer (labels, values, rl, rv);
            int x = 20;
            for (int i = 0; i < labels.size() && x < (skc::wideHand ? 290 : 410); ++i)
            {
                g.setColour (skc::dim);
               #ifdef SK_GRIMOIRE_HAND
                labels.set (i, sk::gm::hand::titled (labels[i]));
               #endif
                g.drawText (labels[i], x, fy + fo, 200, 22, juce::Justification::centredLeft, false);
                const int lw = (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), labels[i]);
                g.setColour (skc::text);
                g.drawText (values[i], x + lw + 6, fy + fo, 120, 22, juce::Justification::centredLeft, false);
                const int vw = (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), values[i]);
                x += lw + 6 + vw + 18;
            }
            {
                // the output format the host has given us
                static const char* names[4] = { "STEREO", "BINAURAL", "5.1", "7.1" };
                const juce::String fmtName = names[juce::jlimit (0, 3, proc.getOutputMode())];
                const float badgeX = isStage() ? (float) (designW() - 320) : wide ? (float) (kW - 20 - 62) : 586.0f;   // (a wide page keeps the footer band for its strip)
                const juce::Rectangle<float> badge (badgeX, (float) fy + fo + 2.0f, 62.0f, 18.0f);
               #ifdef SK_GRIMOIRE_HAND
                sk::gm::hand::key (g, badge, false, false, false);
                g.setColour (skc::text);
               #else
                g.setColour (skc::brass.withAlpha (0.15f));
                g.fillRoundedRectangle (badge, 3.0f);
                g.setColour (skc::brass);
                g.drawRoundedRectangle (badge.reduced (0.5f), 3.0f, 1.0f);
               #endif
                g.setFont (skc::sans (9.5f, true));
               #ifdef SK_GRIMOIRE_HAND
                g.drawText (sk::gm::hand::titled (fmtName), badge, juce::Justification::centred, false);
               #else
                g.drawText (fmtName, badge, juce::Justification::centred, false);
               #endif
                if (locked())
                {
                    // a small padlock: renders repeat exactly
                    const float lx = wide ? badge.getX() - 74.0f : badge.getRight() + 10.0f, ly = badge.getY() + 3.0f;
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
               #ifdef SK_GRIMOIRE_HAND
                rl = sk::gm::hand::titled (rl);
               #endif
                int vw = (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), rv) + 1;
                g.setColour (skc::brass);
               #if defined (SK_GRIMOIRE_R2) && defined (SK_GRIMOIRE_HAND)
                // it stops short of the format key
                vw = juce::jmin (vw, kW - 20 - (locked() ? 726 : 660) + (isStage() ? 60 : 0) - 8 - (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), rl));
                g.drawFittedText (rv, designW() - 20 - vw, fy + fo, vw, 22, juce::Justification::centredRight, 1, 0.75f);
               #else
                g.drawText (rv, designW() - 20 - vw, fy + fo, vw, 22, juce::Justification::centredRight, false);
               #endif
                g.setColour (skc::dim);
                g.drawText (rl, designW() - 20 - vw - 126, fy + fo, 120, 22, juce::Justification::centredRight, false);
            }

            grimoire::credit (g, juce::Rectangle<float> (20.0f, (float) designH() - 30.0f, (float) designW() - 40.0f, 18.0f), skc::dim.withAlpha (0.8f),
                              juce::Justification::centred);
            if (isStage()) paintStage (g);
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
    public:
        // opt-in: one more button in the header, left of undo (Coven's FIX ALL)
        void setExtraButton (const juce::String& text, const juce::String& tip, std::function<void()> fn)
        {
            extraButton.setButtonText (text);
            extraButton.setTooltip (tip);
            extraButton.onClick = std::move (fn);
            addAndMakeVisible (extraButton);
            hasExtraButton = true;
            resized();
        }
        TextButton extraButton { "" };
        bool hasExtraButton = false;
        // the Light mode key (enableLightMode): a half-filled disc left of "?"
        struct LightKey : public juce::Button
        {
            LightKey() : juce::Button ("Light mode") {}
            void paintButton (juce::Graphics& g, bool over, bool down) override
            {
                const auto b = getLocalBounds().toFloat().reduced (1.0f);
               #ifdef SK_GRIMOIRE_HAND
                sk::gm::hand::key (g, b.withTrimmedBottom (1.0f), false, over, down);
               #else
                g.setColour (skc::panel.withAlpha (down ? 1.0f : 0.85f)); g.fillEllipse (b);
                g.setColour (over ? skc::brass : (skc::parch() ? skc::parchEdge() : skc::line)); g.drawEllipse (b.reduced (0.5f), 1.0f);
               #endif
                const auto d = b.reduced (7.0f);
                g.setColour (skc::text); g.drawEllipse (d, 1.4f);
                juce::Path half; half.addPieSegment (d, juce::MathConstants<float>::pi, juce::MathConstants<float>::twoPi, 0.0f);
                g.fillPath (half);
            }
        };
        // card effects (enableCardFx)
        struct FxKey : public juce::Button
        {
            FxKey() : juce::Button ("Card effects") {}
            void paintButton (juce::Graphics& g, bool over, bool down) override
            {
                const auto b = getLocalBounds().toFloat().reduced (1.0f);
                g.setColour (skc::panel.withAlpha (down ? 1.0f : 0.85f));
                g.fillEllipse (b);
                g.setColour (over ? skc::brass : skc::line);
                g.drawEllipse (b.reduced (0.5f), 1.0f);
                sk::fx::glint (g, b.getCentre(), b.getWidth() * 0.32f, (over ? skc::brass.brighter (0.3f) : skc::brass).withAlpha (sk::fx::mode() == sk::fx::off ? 0.55f : 1.0f));
            }
        };
        struct FxBox : public juce::Component
        {
            // three rows: Full / Calm / Off, the texture (stone, bone, obsidian), and the extras (embers, circle, cracks)
            explicit FxBox (sk::fx::EffectsSwitch::Colours c)
                : sw (c, [] (float h) { return skc::sans (h); }, {}, sk::fx::ownSwitch().isNotEmpty() ? sk::fx::EffectsSwitch::onOffRow : sk::fx::EffectsSwitch::modeRow),
                  tex (c, [] (float h) { return skc::sans (h); }, {}, sk::fx::EffectsSwitch::textureRow),
                  ext (c, [] (float h) { return skc::sans (h); }, {}, sk::fx::EffectsSwitch::extrasRow)
            {
                const bool own = sk::fx::ownSwitch().isNotEmpty();   // (one ON / OFF row)
                for (auto* r : { &sw, &tex, &ext })
                {
                    if (own && r != &sw) continue;
                    addAndMakeVisible (*r);
                    r->onChange = [this] (int) { repaint(); if (auto* k = findParentComponentOfClass<juce::CallOutBox>()) k->repaint(); };
                }
                setSize (290, 16 + (own ? 1 : 3) * 30);
            }
            void resized() override
            {
                auto b = getLocalBounds().reduced (10, 8);
                sw.setBounds (b.removeFromTop (30).withSizeKeepingCentre (b.getWidth(), 26));
                tex.setBounds (b.removeFromTop (30).withSizeKeepingCentre (b.getWidth(), 26));
                ext.setBounds (b.removeFromTop (30).withSizeKeepingCentre (b.getWidth(), 26));
            }
            sk::fx::EffectsSwitch sw, tex, ext;
        };
        FxKey fxKey;
        LightKey lightKey;
        bool lightWanted = false;
        bool fxWanted = false, fxOwnGear = true, finished = false, fxBuilt = false;
        bool fxControlsOn = false;
        std::vector<int> fxFinishes;
        std::vector<int> fxWake;                         // (cardFxWakeOn) each card's main control
        std::vector<std::unique_ptr<CardLayer>> cardLayers;
        void buildCardFx()
        {
            fxBuilt = true;
            cardLayers.clear();
            for (auto& pg : pages)
                if (pg.numFxCards() > 0) cardLayers.push_back (std::make_unique<CardLayer> (proc, *this, pg, fxFinishes, fxWake));
            const int m = sk::fx::mode();
            for (auto& l : cardLayers) l->sync (m);
        }
    private:
        sk::help::Button helpButton;
        sk::help::TooltipWindow tooltips { this, 650 };
        brand::Hook brandHook { *this };
        sk::motion::Ambient ambient { [] { return skc::brass; }, [this] { return juce::jlimit (0.0f, 1.0f, std::sqrt (proc.envAgo (0.0f, true)) * 1.4f); },
                                      [] { return skc::text; } };
        bool started = false;
        int touchTicks = 0;
        juce::Component* map = nullptr;
        juce::Component* host = nullptr;
        juce::Component* strip = nullptr;
        bool wide = false;
        static constexpr int maxTabs = 8;
        int numTabs = 1;
        std::array<std::unique_ptr<TextButton>, maxTabs> tabs;
        std::array<Page, maxTabs> pages;
        struct HandItem { juce::Component* c; juce::String name; int h, adv; bool inside; };   // c == nullptr: a card heading
        std::array<std::vector<HandItem>, maxTabs> handItems;
        static constexpr int kHandPageH = 432;
        struct PosterCur { int x = 0, w = 0, y = 0, count = 0; };
        std::array<PosterCur, maxTabs> posterCur;
        std::vector<std::unique_ptr<juce::Component>> posterOwned;
        int posterTabsH() const { return numTabs > 1 && ! tabsHidden ? 24 : 0; }
        int posterPageH() const { return posterH() - posterTabsH(); }
        // the layouts of the wide Hand (frame 3), see EditorSpec::layout: where the scene, the side plates and the row of cards stand
        int layoutId() const { return ! skc::wideHand ? 0 : spec.layout; }
        juce::Rectangle<int> sceneRect() const
        {
            switch (layoutId()) { case 2: return { 240, 62, 420, 332 }; case 3: return { 20, 62, 426, 526 }; default: return plateRect; }
        }
        juce::Rectangle<int> sideRect() const   // the first side plate (the margin of the Tome)
        {
            switch (layoutId()) { case 2: return { 20, 62, 212, 332 }; case 3: return { 454, 400, 426, 188 }; default: return { 438, 62, 442, 292 }; }
        }
        juce::Rectangle<int> side2Rect() const { return { 668, 62, 212, 332 }; }   // the Triptych's right panel
        juce::Rectangle<int> rowRect() const   // where the row of cards (the pages) stands: x and width
        {
            return layoutId() == 3 ? juce::Rectangle<int> (454, 62, 426, 326) : plateRect;
        }
        int posterY() const { switch (layoutId()) { case 2: return 402; case 3: return 64; default: return kPosterY; } }
        int posterH() const { switch (layoutId()) { case 2: return 186; case 3: return 324; default: return kPosterH; } }
        std::vector<std::unique_ptr<Knob>> knobs;
        std::vector<std::unique_ptr<juce::Component>> owned;
        bool tightRows = false, tabsHidden = false;
        std::vector<juce::Component*> plateKids;   // plate() widgets (children of the map)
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
        ScaledEditor (SkProcessorBase& p, std::unique_ptr<juce::Component> c, int designW, int designH, float minScale = 0.7f)
            : juce::AudioProcessorEditor (&p), proc (p), content (std::move (c)), dw (designW), dh (designH)
        {
            minScale = juce::jlimit (0.7f, 1.5f, minScale);
            const float sc = juce::jlimit (minScale, 2.5f, p.uiScale);   // (read before any resize below overwrites it)
            content->setBounds (0, 0, dw, dh);
            addAndMakeVisible (*content);
            setResizable (true, true);
            setResizeLimits ((int) (dw * minScale), (int) (dh * minScale), (int) (dw * 2.5f), (int) (dh * 2.5f));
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
        auto content = std::make_unique<E> (p);
        const float minScale = content->minScale();
        return new ScaledEditor (p, std::move (content), Editor::kW, Editor::kH, minScale);
    }
}
