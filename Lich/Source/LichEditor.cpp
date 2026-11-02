#include "LichEditor.h"

using namespace lch;

namespace
{
    void lichPalette()
    {
        // Classic: crypt stone, grave-green soul fire, old bone
        skc::classic() = { juce::Colour (0xff0e0f0c), juce::Colour (0xff171a15), juce::Colour (0xff121510), juce::Colour (0xff2c3327),
                           juce::Colour (0xff3d4636), juce::Colour (0xffe6e8d8), juce::Colour (0xff8f9682), juce::Colour (0xff8fe36b),
                           juce::Colour (0xffd8c69a), juce::Colour (0xffe06a5a), juce::Colour (0xff1f2a1a), juce::Colour (0xfff4fff0),
                           juce::Colour (0xffb6ff8f), juce::Colour (0xff171a15), juce::Colour (0xff2a4420) };
        // Grimoire: this plugin's own colour
        skc::grimoireAccent() = { juce::Colour (0xff7fd65a), juce::Colour (0xffb5f08f), juce::Colour (0xffd8c69a), juce::Colour (0xff142410) };
    }
}

juce::AudioProcessorEditor* LichTraits::createEditor (sk::SkProcessorBase& p)
{
    lichPalette();
    return sk::ui::makeEditor<LichEditor> (static_cast<LichProcessor&> (p));
}

//==============================================================================
LichMap::LichMap (LichProcessor& p) : MapBase (p), typed (p)
{
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
}

void LichMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    jaw += (view.jaw - jaw) * 0.5f;
    circleAngle += (0.002f + 0.02f * view.dead * (0.3f + view.level)) * 1.0f;
    eyes += ((0.25f + 0.75f * juce::jmin (1.0f, view.level * 1.5f)) * (0.4f + 0.6f * view.rasp) - eyes) * 0.3f;
}

void LichMap::drawSkull (juce::Graphics& g, juce::Point<float> c, float s, int creature)
{
    auto P = [&] (float x, float y) { return juce::Point<float> (c.x + x * s, c.y + y * s); };
    auto poly = [&] (std::initializer_list<juce::Point<float>> pts, bool close = true)
    {
        juce::Path p;
        bool firstPt = true;
        for (auto q : pts) { if (firstPt) p.startNewSubPath (P (q.x, q.y)); else p.lineTo (P (q.x, q.y)); firstPt = false; }
        if (close) p.closeSubPath();
        return p;
    };
    const auto ink = skc::text.withAlpha (0.88f);
    const juce::PathStrokeType line (1.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::square);
    const juce::PathStrokeType thin (1.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::square);
    const auto soul = skc::brass;
    const auto stone = skc::bg.brighter (0.08f);
    const float rot = view.rotNow;
    using F = juce::Point<float>;

    // ---- behind the skull: a hood (Wraith) or long hair (Banshee) ----
    if (creature == 1)
    {
        auto hood = poly ({ F (-1.3f, 1.5f), F (-1.35f, -0.2f), F (-0.85f, -1.3f), F (0.0f, -1.55f), F (0.85f, -1.3f), F (1.35f, -0.2f), F (1.3f, 1.5f) }, false);
        g.setColour (ink.withAlpha (0.55f));
        g.strokePath (hood, line);
        for (int i = 0; i < 5; ++i)
        {
            const float x = -1.25f + 0.62f * (float) i;
            g.drawLine (juce::Line<float> (P (x, 1.5f), P (x + 0.3f, 1.66f + 0.06f * std::sin ((float) time * 2.0f + (float) i))), 1.2f);
        }
    }
    if (creature == 3)
    {
        g.setColour (ink.withAlpha (0.4f));
        for (int i = 0; i < 10; ++i)
        {
            const float side = i < 5 ? -1.0f : 1.0f, k = (float) (i % 5);
            const float sway = 0.1f * std::sin ((float) time * 1.3f + (float) i);
            auto h = poly ({ F (side * (0.5f + 0.1f * k), -0.9f), F (side * (1.0f + 0.1f * k), -0.3f), F (side * (0.9f + 0.12f * k) + sway, 0.7f),
                             F (side * (1.05f + 0.1f * k) + sway * 2.0f, 1.6f) }, false);
            g.strokePath (h, thin);
        }
    }

    if (creature == 8)   // goblin: long pointed ears
    {
        for (float side : { -1.0f, 1.0f })
        {
            const float tw = 0.05f * std::sin ((float) time * 1.7f + side);
            auto ear = poly ({ F (side * 0.92f, -0.55f), F (side * 1.95f, -1.05f + tw), F (side * 0.98f, -0.05f) });
            g.setColour (stone); g.fillPath (ear);
            g.setColour (ink); g.strokePath (ear, line);
            g.setColour (ink.withAlpha (0.45f));
            g.strokePath (poly ({ F (side * 1.05f, -0.42f), F (side * 1.6f, -0.86f + tw), F (side * 1.05f, -0.2f) }, false), thin);
        }
    }
    else if (creature == 9)   // insectoid: antennae
    {
        g.setColour (ink.withAlpha (0.8f));
        for (float side : { -1.0f, 1.0f })
        {
            const float tw = 0.12f * std::sin ((float) time * 3.1f + side * 1.3f);
            juce::Path a;
            a.startNewSubPath (P (side * 0.25f, -0.98f));
            a.quadraticTo (P (side * 0.55f, -1.9f), P (side * (1.15f + tw), -2.05f + tw * 0.5f));
            g.strokePath (a, line);
            g.fillEllipse (juce::Rectangle<float> (P (side * (1.15f + tw) - 0.06f, -2.11f + tw * 0.5f), P (side * (1.15f + tw) + 0.06f, -1.99f + tw * 0.5f)));
        }
    }
    else if (creature == 6)   // dragon: horns swept back
    {
        for (float side : { -1.0f, 1.0f })
        {
            auto h = poly ({ F (side * 0.62f, -0.95f), F (side * 1.25f, -1.2f), F (side * 1.85f, -1.75f), F (side * 1.28f, -1.38f), F (side * 0.78f, -1.12f) });
            g.setColour (skc::bg); g.fillPath (h);
            g.setColour (ink); g.strokePath (h, line);
            auto h2 = poly ({ F (side * 0.95f, -0.6f), F (side * 1.55f, -0.75f), F (side * 1.95f, -1.15f), F (side * 1.45f, -0.95f), F (side * 1.0f, -0.78f) });
            g.setColour (skc::bg); g.fillPath (h2);
            g.setColour (ink.withAlpha (0.7f)); g.strokePath (h2, thin);
        }
    }

    // ---- the carved skull ----
    auto skull = poly ({ F (-0.69f, -1.03f), F (0.69f, -1.03f), F (1.0f, -0.52f), F (0.93f, 0.21f), F (0.62f, 0.48f), F (0.52f, 0.83f),
                         F (-0.52f, 0.83f), F (-0.62f, 0.48f), F (-0.93f, 0.21f), F (-1.0f, -0.52f) });
    g.setColour (stone);
    g.fillPath (skull);
    g.setColour (ink);
    g.strokePath (skull, line);
    // the facets of the cranium and cheeks
    g.setColour (ink.withAlpha (0.45f));
    g.strokePath (poly ({ F (-0.69f, -1.03f), F (0.0f, -0.72f), F (0.69f, -1.03f) }, false), thin);
    g.strokePath (poly ({ F (-1.0f, -0.52f), F (0.0f, -0.72f), F (1.0f, -0.52f) }, false), thin);
    g.strokePath (poly ({ F (-0.93f, 0.21f), F (-0.45f, 0.3f), F (-0.62f, 0.48f) }, false), thin);
    g.strokePath (poly ({ F (0.93f, 0.21f), F (0.45f, 0.3f), F (0.62f, 0.48f) }, false), thin);
    g.strokePath (poly ({ F (0.0f, -0.72f), F (0.0f, -0.38f) }, false), thin);

    // ---- evil eyes: slanted sockets under a hard brow, slit pupils burning ----
    for (float side : { -1.0f, 1.0f })
    {
        auto sock = poly ({ F (side * 0.78f, -0.26f), F (side * 0.1f, 0.02f), F (side * 0.16f, 0.17f), F (side * 0.66f, 0.12f) });
        g.setColour (juce::Colours::black.withAlpha (0.92f));
        g.fillPath (sock);
        g.setColour (ink);
        g.strokePath (sock, thin);
        // the brow ridge, angled down to the middle
        g.strokePath (poly ({ F (side * 0.9f, -0.4f), F (side * 0.06f, -0.08f) }, false), juce::PathStrokeType (2.6f));
        const auto e = P (side * 0.4f, 0.03f);
        glow (g, e, 0.42f * s * (0.5f + eyes), soul, 0.2f + 0.65f * eyes);
        auto slit = poly ({ F (side * 0.52f, -0.06f), F (side * 0.24f, 0.07f), F (side * 0.3f, 0.1f), F (side * 0.55f, 0.0f) });
        g.setColour (soul.brighter (0.3f + 0.5f * eyes).withAlpha (0.55f + 0.45f * eyes));
        g.fillPath (slit);
    }

    // weeping spectral tears down cheekbones
    if (view.level > 0.04f || eyes > 0.2f)
    {
        const float tA = juce::jlimit (0.2f, 0.85f, view.level * 2.5f + eyes * 0.4f);
        for (float side : { -1.0f, 1.0f })
        {
            juce::Path tear;
            tear.startNewSubPath (P (side * 0.40f, 0.16f));
            tear.quadraticTo (P (side * 0.46f, 0.45f), P (side * 0.36f, 0.76f));
            g.setColour (soul.withAlpha (tA));
            g.strokePath (tear, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            glow (g, P (side * 0.36f, 0.76f), 0.16f * s * eyes, soul, 0.45f * tA);
        }
    }

    // nose
    auto nose = poly ({ F (0.0f, 0.26f), F (-0.14f, 0.52f), F (0.14f, 0.52f) });
    g.setColour (juce::Colours::black.withAlpha (0.85f)); g.fillPath (nose);
    g.setColour (ink); g.strokePath (nose, thin);

    // upper teeth, with two fangs
    g.setColour (ink);
    g.drawLine (juce::Line<float> (P (-0.45f, 0.59f), P (0.45f, 0.59f)), 1.4f);
    for (float x : { -0.31f, -0.16f, 0.0f, 0.16f, 0.31f })
        g.drawLine (juce::Line<float> (P (x, 0.59f), P (x, 0.81f)), 1.2f);
    for (float side : { -1.0f, 1.0f })
    {
        auto fang = poly ({ F (side * 0.31f, 0.81f), F (side * 0.24f, 0.81f), F (side * 0.275f, 0.98f) });
        g.setColour (stone); g.fillPath (fang);
        g.setColour (ink); g.strokePath (fang, thin);
    }

    // ---- the jaw (it speaks with you) ----
    const float open = 0.34f * jaw;
    if (jaw > 0.05f) glow (g, P (0.0f, 0.9f + open * 0.5f), 0.45f * s * jaw, soul, 0.3f * jaw);
    auto j = poly ({ F (-0.52f, 0.9f + open), F (0.52f, 0.9f + open), F (0.38f, 1.24f + open), F (-0.38f, 1.24f + open) });
    g.setColour (stone); g.fillPath (j);
    g.setColour (ink); g.strokePath (j, line);
    for (float x : { -0.24f, 0.0f, 0.24f })
        g.drawLine (juce::Line<float> (P (x, 0.9f + open), P (x, 1.06f + open)), 1.2f);

    // ---- what's on top: the crown, horns, stitches, an iron band ----
    if (creature == 2)   // The Demilich Crown
    {
        // 1. Heavy obsidian & bone coronet: 5 towering jagged prongs
        auto crown = poly ({ F (-0.84f, -0.88f), F (-0.95f, -1.55f), F (-0.65f, -1.20f), F (-0.42f, -1.90f),
                             F (-0.18f, -1.35f), F (0.0f, -2.25f),
                             F (0.18f, -1.35f),  F (0.42f, -1.90f), F (0.65f, -1.20f), F (0.95f, -1.55f), F (0.84f, -0.88f) });
        g.setColour (juce::Colour (0xff0c1014)); g.fillPath (crown);
        g.setColour (soul.withAlpha (0.95f)); g.strokePath (crown, line);

        // Circlet band and runic etching
        g.strokePath (poly ({ F (-0.84f, -0.98f), F (0.84f, -0.98f) }, false), thin);
        g.strokePath (poly ({ F (-0.80f, -1.10f), F (0.80f, -1.10f) }, false), thin);
        for (float rx : { -0.6f, -0.3f, 0.0f, 0.3f, 0.6f })
            g.drawLine (juce::Line<float> (P (rx, -1.10f), P (rx, -0.98f)), 1.0f);

        // 2. Three Faceted Soul Gems: center diamond + two temple gems
        const auto soulColor = juce::Colour (0xff20e8a8);
        const float gemPulse = 0.55f + 0.45f * jaw + 0.35f * eyes;

        // Center Soul Diamond
        auto cGem = poly ({ F (0.0f, -1.82f), F (-0.11f, -1.55f), F (0.0f, -1.28f), F (0.11f, -1.55f) });
        glow (g, P (0.0f, -1.55f), 0.35f * s * gemPulse, soulColor, 0.4f + 0.55f * gemPulse);
        g.setColour (soulColor.brighter (0.4f)); g.fillPath (cGem);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.strokePath (cGem, thin);
        g.drawLine (juce::Line<float> (P (0.0f, -1.82f), P (0.0f, -1.28f)), 0.8f);
        g.drawLine (juce::Line<float> (P (-0.11f, -1.55f), P (0.11f, -1.55f)), 0.8f);

        // Left and Right Temple Soul Gems
        for (float side : { -1.0f, 1.0f })
        {
            auto sGem = poly ({ F (side * 0.42f, -1.48f), F (side * 0.34f, -1.30f), F (side * 0.42f, -1.12f), F (side * 0.50f, -1.30f) });
            glow (g, P (side * 0.42f, -1.30f), 0.22f * s * gemPulse, soulColor, 0.3f + 0.4f * gemPulse);
            g.setColour (soulColor.brighter (0.3f)); g.fillPath (sGem);
            g.setColour (juce::Colours::white.withAlpha (0.75f)); g.strokePath (sGem, thin);
        }

        // 3. Orbiting Soul Wisps circling the crown
        for (int w = 0; w < 3; ++w)
        {
            const float wAngle = (float) time * 2.2f + (float) w * 2.0944f;
            const float wx = std::cos (wAngle) * 0.96f;
            const float wy = -1.52f + std::sin (wAngle) * 0.32f;
            glow (g, P (wx, wy), 0.18f * s, soulColor, 0.55f + 0.25f * std::sin (wAngle * 2.0f));
            g.setColour (juce::Colours::white);
            g.fillEllipse (juce::Rectangle<float> (P (wx - 0.03f, wy - 0.03f), P (wx + 0.03f, wy + 0.03f)));
        }
    }
    else if (creature == 5)   // horns
    {
        for (float side : { -1.0f, 1.0f })
        {
            auto h = poly ({ F (side * 0.55f, -0.98f), F (side * 0.95f, -1.18f), F (side * 1.12f, -1.5f), F (side * 1.0f, -1.85f),
                             F (side * 0.92f, -1.48f), F (side * 0.72f, -1.24f), F (side * 0.42f, -1.03f) });
            g.setColour (skc::bg); g.fillPath (h);
            g.setColour (ink); g.strokePath (h, line);
        }
    }
    else if (creature == 0)   // ghoul: stitched along the facet, and it drools
    {
        g.drawLine (juce::Line<float> (P (-0.35f, -0.88f), P (0.0f, -0.42f)), 1.2f);
        for (int i = 0; i < 5; ++i)
        {
            const auto a = P (-0.32f + 0.075f * (float) i, -0.84f + 0.095f * (float) i);
            g.drawLine (a.x - 0.05f * s, a.y - 0.04f * s, a.x + 0.05f * s, a.y + 0.04f * s, 1.0f);
        }
        const float drip = std::fmod ((float) time * 0.35f, 1.0f);
        g.setColour (soul.withAlpha (0.6f * (1.0f - drip)));
        g.fillEllipse (juce::Rectangle<float> (P (0.2f, 1.24f + open + drip * 0.4f), P (0.26f, 1.32f + open + drip * 0.4f)));
    }
    else if (creature == 4)   // revenant: an iron band nailed round the skull
    {
        auto band = poly ({ F (-0.97f, -0.62f), F (0.97f, -0.62f), F (0.99f, -0.46f), F (-0.99f, -0.46f) });
        g.setColour (skc::rust.withAlpha (0.35f)); g.fillPath (band);
        g.setColour (ink); g.strokePath (band, thin);
        for (float x : { -0.7f, -0.25f, 0.25f, 0.7f }) g.fillRect (juce::Rectangle<float> (P (x - 0.03f, -0.57f), P (x + 0.03f, -0.51f)));
    }

    else if (creature == 6)   // dragon: a ridge of spikes, smoke from the nose
    {
        for (int i = 0; i < 5; ++i)
        {
            const float x = -0.4f + 0.2f * (float) i;
            auto sp = poly ({ F (x - 0.08f, -1.02f), F (x, -1.25f - 0.07f * (2 - std::abs (i - 2))), F (x + 0.08f, -1.02f) });
            g.setColour (skc::bg); g.fillPath (sp);
            g.setColour (ink); g.strokePath (sp, thin);
        }
        if (view.level > 0.05f)
            for (int i = 0; i < 4; ++i)
            {
                const float ph = std::fmod ((float) time * 0.6f + 0.25f * (float) i, 1.0f);
                g.setColour (skc::text.withAlpha (0.25f * (1.0f - ph) * juce::jmin (1.0f, view.level * 2.0f)));
                const auto q = P ((i % 2 == 0 ? -0.1f : 0.1f) * (1.0f + 3.0f * ph), 0.45f - 0.9f * ph);
                g.fillEllipse (q.x - 3.0f - 6.0f * ph, q.y - 3.0f - 6.0f * ph, 6.0f + 12.0f * ph, 6.0f + 12.0f * ph);
            }
    }
    else if (creature == 7)   // orc / troll: tusks up from the jaw, a heavy brow
    {
        for (float side : { -1.0f, 1.0f })
        {
            auto t = poly ({ F (side * 0.4f, 0.98f + open), F (side * 0.5f, 0.42f + open * 0.3f), F (side * 0.28f, 0.94f + open) });
            g.setColour (skc::steel.withAlpha (0.9f).interpolatedWith (stone, 0.5f)); g.fillPath (t);
            g.setColour (ink); g.strokePath (t, thin);
        }
        g.strokePath (poly ({ F (-0.92f, -0.46f), F (0.0f, -0.2f), F (0.92f, -0.46f) }, false), juce::PathStrokeType (3.4f));
    }
    else if (creature == 9)   // insectoid: mandibles, and many little eyes
    {
        for (float side : { -1.0f, 1.0f })
        {
            const float clack = 0.08f * jaw;
            auto m = poly ({ F (side * 0.42f, 1.05f + open), F (side * (0.62f + clack), 1.32f + open), F (side * (0.18f - clack), 1.55f + open), F (side * (0.4f + clack), 1.3f + open) });
            g.setColour (stone); g.fillPath (m);
            g.setColour (ink); g.strokePath (m, thin);
        }
        for (int i = 0; i < 6; ++i)
        {
            const auto e = P (-0.42f + 0.168f * (float) i, -0.55f + 0.05f * std::abs ((float) i - 2.5f));
            glow (g, e, 0.1f * s * (0.5f + eyes), soul, 0.2f + 0.5f * eyes);
            g.setColour (soul.brighter (0.3f).withAlpha (0.5f + 0.5f * eyes));
            g.fillEllipse (e.x - 0.035f * s, e.y - 0.035f * s, 0.07f * s, 0.07f * s);
        }
    }
    else if (creature == 10)   // eldritch: a third eye, tentacles where the jaw ends
    {
        const auto e = P (0.0f, -0.55f);
        glow (g, e, 0.3f * s * (0.5f + eyes), soul, 0.3f + 0.6f * eyes);
        auto eye = poly ({ F (-0.17f, -0.55f), F (0.0f, -0.66f), F (0.17f, -0.55f), F (0.0f, -0.44f) });
        g.setColour (juce::Colours::black); g.fillPath (eye);
        g.setColour (soul.brighter (0.4f)); g.strokePath (eye, thin);
        g.fillEllipse (e.x - 0.035f * s, e.y - 0.07f * s, 0.07f * s, 0.14f * s);
        g.setColour (ink.withAlpha (0.75f));
        for (int i = 0; i < 6; ++i)
        {
            const float x = -0.34f + 0.136f * (float) i;
            const float sw = 0.14f * std::sin ((float) time * 1.6f + (float) i * 1.1f);
            juce::Path t;
            t.startNewSubPath (P (x, 1.18f + open));
            t.cubicTo (P (x + sw, 1.45f + open), P (x - sw, 1.65f + open), P (x + sw * 1.5f, 1.9f + open + 0.05f * (float) (i % 3)));
            g.strokePath (t, juce::PathStrokeType (2.0f - 0.15f * (float) (i % 3), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
    else if (creature == 11)   // construct: a riveted plate and a speaker grille
    {
        auto plate = poly ({ F (-0.62f, -0.98f), F (0.62f, -0.98f), F (0.62f, -0.62f), F (-0.62f, -0.62f) });
        g.setColour (skc::steel.withAlpha (0.25f)); g.fillPath (plate);
        g.setColour (ink); g.strokePath (plate, thin);
        for (float x : { -0.55f, 0.55f }) for (float y : { -0.92f, -0.68f })
            g.fillEllipse (juce::Rectangle<float> (P (x - 0.03f, y - 0.03f), P (x + 0.03f, y + 0.03f)));
        for (int i = 0; i < 4; ++i)
        {
            const float y = 0.95f + open + 0.07f * (float) i;
            g.drawLine (juce::Line<float> (P (-0.28f, y), P (0.28f, y)), 1.0f);
        }
        g.drawLine (juce::Line<float> (P (0.0f, -0.98f), P (0.0f, -1.35f)), 1.4f);
        glow (g, P (0.0f, -1.38f), 0.12f * s, soul, 0.3f + 0.6f * (std::fmod ((float) time, 1.0f) < 0.5f ? 1.0f : 0.2f));
    }

    // ---- rot: cracks across the stone ----
    if (rot > 0.02f)
    {
        juce::Random r (99);
        const int n = (int) (1 + rot * 9.0f);
        g.setColour (skc::rust.withAlpha (0.5f + 0.4f * rot));
        for (int i = 0; i < n; ++i)
        {
            juce::Path cr;
            float x = r.nextFloat() * 1.2f - 0.6f, y = r.nextFloat() * 0.7f - 0.95f;
            cr.startNewSubPath (P (x, y));
            for (int k = 0; k < 4; ++k)
            {
                x += (r.nextFloat() - 0.5f) * 0.22f; y += 0.06f + r.nextFloat() * 0.1f;
                cr.lineTo (P (x, y));
            }
            g.strokePath (cr, thin);
        }
    }
}

// The ritual circle the skull sits in: it turns slowly with the dead, and rot chips it away.
void LichMap::drawCircle (juce::Graphics& g, juce::Point<float> c, float r)
{
    const auto soul = skc::brass;
    const float spin = circleAngle;
    const float rot = view.rotNow;
    juce::Random chips (31);
    const int segs = 72;
    for (int ring = 0; ring < 2; ++ring)
    {
        const float rr = ring == 0 ? r : r * 0.88f;
        g.setColour (ring == 0 ? soul.withAlpha (0.55f) : skc::text.withAlpha (0.3f));
        for (int i = 0; i < segs; ++i)
        {
            if (chips.nextFloat() < rot * 0.45f) continue;   // chipped away
            const float a0 = spin * (ring == 0 ? 1.0f : -0.6f) + juce::MathConstants<float>::twoPi * (float) i / (float) segs;
            const float a1 = a0 + juce::MathConstants<float>::twoPi / (float) segs;
            g.drawLine (c.x + std::cos (a0) * rr, c.y + std::sin (a0) * rr, c.x + std::cos (a1) * rr, c.y + std::sin (a1) * rr, ring == 0 ? 1.3f : 0.8f);
        }
    }
    // tick marks and runes between the two rings
    g.setColour (soul.withAlpha (0.8f));
    for (int i = 0; i < 8; ++i)
    {
        const float a = spin + juce::MathConstants<float>::twoPi * (float) i / 8.0f;
        auto at = [&] (float rr, float da) { return juce::Point<float> (c.x + std::cos (a + da) * rr, c.y + std::sin (a + da) * rr); };
        g.drawLine (juce::Line<float> (at (r * 0.88f, 0.0f), at (r, 0.0f)), 1.2f);
        // a small rune halfway to the next tick
        const float m = 0.39f, rm = r * 0.94f, h = r * 0.045f;
        juce::Path rune;
        switch (i % 4)
        {
            case 0: rune.startNewSubPath (at (rm - h, m)); rune.lineTo (at (rm + h, m)); rune.startNewSubPath (at (rm, m - 0.04f)); rune.lineTo (at (rm + h, m)); break;
            case 1: rune.startNewSubPath (at (rm - h, m - 0.04f)); rune.lineTo (at (rm + h, m)); rune.lineTo (at (rm - h, m + 0.04f)); break;
            case 2: rune.startNewSubPath (at (rm - h, m)); rune.lineTo (at (rm + h, m)); rune.startNewSubPath (at (rm, m - 0.035f)); rune.lineTo (at (rm, m + 0.035f)); break;
            default: rune.startNewSubPath (at (rm + h, m - 0.035f)); rune.lineTo (at (rm - h, m)); rune.lineTo (at (rm + h, m + 0.035f)); break;
        }
        g.strokePath (rune, juce::PathStrokeType (1.1f));
    }
}

void LichMap::paint (juce::Graphics& g)
{
    beginClip (g);
    const auto b = getLocalBounds().toFloat();
    const int creature = juce::jlimit (0, kNumCreatures - 1, (int) std::lround (param (pCreature)));
    // possession shakes it
    juce::Random shake ((juce::int64) (time * 60.0));
    const float sh = 6.0f * view.possessed;
    const auto c = juce::Point<float> (b.getCentreX() + sh * (shake.nextFloat() - 0.5f), b.getCentreY() + 14.0f + sh * (shake.nextFloat() - 0.5f));
    const float s = 74.0f * std::pow (2.0f, -param (pThroat) / 48.0f);
    const auto soul = skc::brass;

    drawCircle (g, c, s * 1.5f);
    {
        // candles
        for (float side : { -1.0f, 1.0f })
        {
            const float x = c.x + side * 170.0f, y = b.getBottom() - 40.0f;
            g.setColour (skc::text.withAlpha (0.6f));
            g.drawRect (juce::Rectangle<float> (x - 5.0f, y - 30.0f, 10.0f, 30.0f), 1.0f);
            const float fl = 0.8f + 0.2f * std::sin ((float) time * 9.0f + side * 3.0f);
            glow (g, { x, y - 40.0f }, 22.0f * fl, soul, 0.35f);
            juce::Path f;
            f.startNewSubPath (x, y - 50.0f * fl);
            f.quadraticTo (x + 5.0f, y - 38.0f, x, y - 32.0f);
            f.quadraticTo (x - 5.0f, y - 38.0f, x, y - 50.0f * fl);
            g.setColour (soul.withAlpha (0.8f));
            g.fillPath (f);
        }
    }

    // the dead, drifting round it
    for (int i = 0; i < Dsp::NDEAD; ++i)
    {
        const float present = juce::jlimit (0.0f, 1.0f, view.dead * 1.2f) * (0.35f + 0.65f * view.deadLevel[(size_t) i]);
        if (present < 0.02f) continue;
        const float a = -2.6f + 1.73f * (float) i + 0.15f * std::sin ((float) time * 0.4f + (float) i);
        const juce::Point<float> p (c.x + std::cos (a) * 205.0f, c.y + std::sin (a) * 118.0f + 6.0f * std::sin ((float) time * 1.1f + (float) i * 2.0f));
        juce::Path w;
        w.startNewSubPath (p.x - 12.0f, p.y + 22.0f);
        w.lineTo (p.x - 12.0f, p.y);
        w.cubicTo (p.x - 12.0f, p.y - 18.0f, p.x + 12.0f, p.y - 18.0f, p.x + 12.0f, p.y);
        w.lineTo (p.x + 12.0f, p.y + 22.0f);
        for (int k = 0; k < 4; ++k)
            w.quadraticTo (p.x + 12.0f - 3.0f - 6.0f * (float) k, p.y + 16.0f + 4.0f * std::sin ((float) time * 3.0f + (float) k), p.x + 6.0f - 6.0f * (float) k, p.y + 22.0f);
        glow (g, p, 30.0f, soul, 0.15f * present);
        g.setColour (skc::text.withAlpha (0.55f * present));
        g.strokePath (w, juce::PathStrokeType (1.2f));
        g.fillEllipse (p.x - 5.0f, p.y - 4.0f, 3.0f, 4.0f);
        g.fillEllipse (p.x + 2.0f, p.y - 4.0f, 3.0f, 4.0f);
    }

    // the doubles: faint copies of the skull, each a little to the side
    if (view.doubles > 0.01f)
    {
        const int n = juce::jlimit (1, 8, view.doubleCount);
        for (int k = 0; k < n; ++k)
        {
            const float side = (k % 2 == 0 ? -1.0f : 1.0f) * (float) (k / 2 + 1);
            const float dx = side * s * 0.32f + 4.0f * std::sin ((float) time * 0.7f + (float) k);
            const float dy = -std::abs (side) * s * 0.06f + 3.0f * std::cos ((float) time * 0.5f + (float) k * 1.7f);
            g.beginTransparencyLayer (juce::jlimit (0.0f, 0.3f, 0.06f + 0.22f * view.doubles) / (1.0f + 0.25f * std::abs (side)));
            drawSkull (g, { c.x + dx, c.y + dy }, s * (0.92f - 0.03f * std::abs (side)), creature);
            g.endTransparencyLayer();
        }
    }

    if (view.secondCreature >= 0 && param (pSecondLevel) > 0.5f)
    {
        g.beginTransparencyLayer (0.12f + 0.3f * view.second);
        drawSkull (g, { c.x - s * 0.55f, c.y - s * 0.42f }, s * 0.8f, view.secondCreature);
        g.endTransparencyLayer();
    }

    drawSkull (g, c, s, creature);

    if (view.whisper > 0.0f)
    {
        // the whisper closing in, just before the words
        const float r = s * (2.6f - 1.4f * view.whisper);
        g.setColour (skc::text.withAlpha (0.35f * view.whisper));
        g.drawEllipse (c.x - r, c.y - r * 0.8f, r * 2.0f, r * 1.6f, 1.0f);
    }

    // the drag cursor: pitch up/down, rot sideways
    {
        const float x = b.getX() + 24.0f + (b.getWidth() - 48.0f) * param (pRot) / 100.0f;
        const float y = b.getBottom() - 30.0f - (b.getHeight() - 70.0f) * (param (pPitch) + 24.0f) / 36.0f;
        g.setColour (skc::brass.withAlpha (0.7f));
        g.drawEllipse (x - 5.0f, y - 5.0f, 10.0f, 10.0f, 1.2f);
    }
    g.setColour (skc::dim);
    g.setFont (skc::sans (9.0f, true));
    g.drawText (juce::String (kCreatures[creature]).toUpperCase(), juce::Rectangle<float> (b.getRight() - 160.0f, b.getBottom() - 22.0f, 148.0f, 12.0f),
                juce::Justification::centredRight, false);
    {
        juce::String st;
        if (view.gated) st = "GATED";
        else if (view.f0 > 0.0f) st = juce::String ((int) std::lround (view.f0)) + " Hz";
        if (view.possessed > 0.3f) st = "POSSESSED";
        if (st.isNotEmpty())
            g.drawText (st, juce::Rectangle<float> (b.getRight() - 160.0f, b.getBottom() - 36.0f, 148.0f, 12.0f), juce::Justification::centredRight, false);
    }
    if (view.rotNow > 0.01f)
        g.drawText ("ROT " + juce::String ((int) std::lround (view.rotNow * 100.0f)) + " %", juce::Rectangle<float> (12.0f, b.getBottom() - 22.0f, 150.0f, 12.0f),
                    juce::Justification::centredLeft, false);
    infoBox (g, { 12.0f, 10.0f, 250.0f, 22.0f }, "Drag up/down: pitch  -  sideways: rot", false);
    endClip (g);
}

void LichMap::mouseDown (const juce::MouseEvent& e)
{
    dragStart = e.position;
    dragBegin (pPitch, pRot);
}

void LichMap::mouseDrag (const juce::MouseEvent& e)
{
    dragSet (pPitch, dragV0 - (e.position.y - dragStart.y) / 8.0f);
    dragSet (pRot, dragH0 + (e.position.x - dragStart.x) / 3.0f);
}

void LichMap::mouseUp (const juce::MouseEvent&) { dragEnd(); }
void LichMap::mouseDoubleClick (const juce::MouseEvent&) { resetParams ({ pPitch, pRot }); }

//==============================================================================
LichEditor::LichEditor (LichProcessor& p)
    : Editor (p, { "Li", "ch", "your voice, undead",
                   "LICH", "UNDEAD VOICE", { "CREATURE", "VOICES", "SPELLS", "BEYOND", "OUTPUT" }, sk::ui::Emblem::skull, 1 }),
      typed (p), map (p)
{
    setMap (map);

    knob (pPitch);
    knob (pThroat);
    knob (pGrowl);
    knob (pDoubles);
    knob (pDead, "Dead");

    heading (0, "CREATURE");
    choices (0, pCreature, 3);
    heading (0, "THROAT");
    row (0, pRibcage);
    row (0, pRasp);
    heading (0, "GROWL");
    row (0, pGrowl, "Amount");
    choices (0, pGrowlType, 3);
    note (0, "Pitch moves the voice and, most of the way, its throat too (a lower voice is a bigger creature). Throat moves only the throat: down for bigger, up for smaller.", 3);

    heading (1, "SUB");
    row (1, pSub, "Level");
    choices (1, pSubOct, 2);
    heading (1, "DOUBLES");
    row (1, pDoubles, "Level");
    row (1, pDoubleCount, "Count");
    row (1, pLoose);
    heading (1, "HARMONY");
    row (1, pHarmony, "Level");
    choices (1, pInterval, 3);
    heading (1, "SPIRIT & THE DEAD");
    row (1, pSpirit);
    row (1, pDead);

    heading (2, "CHORUS");
    row (2, pChorus, "Level");
    row (2, pChorusRate, "Rate");
    heading (2, "TREMBLE");
    row (2, pTremble, "Depth");
    row (2, pTrembleRate, "Rate");
    heading (2, "HEX");
    row (2, pHex, "Level");
    row (2, pHexFreq, "Tone");
    heading (2, "GRAVE ECHO");
    row (2, pEcho, "Level");
    row (2, pEchoTime, "Time");
    row (2, pEchoFb, "Repeats");

    heading (3, "SECOND VOICE");
    choices (3, pSecond, 4);
    row (3, pSecondPitch, "Pitch");
    row (3, pSecondLevel, "Level");
    heading (3, "PRE-WHISPER (adds 0.4 s latency)");
    row (3, pPreWhisper, "Amount");
    heading (3, "POSSESSION");
    row (3, pPossess, "Amount");
    heading (3, "ROT");
    row (3, pRot);
    choices (3, pDecay, 3);
    button (3, "RESTORE", [this] { typed.sendCommand (cmdRestore); });

    heading (4, "INPUT");
    choices (4, pInput, 2);
    heading (4, "CLEAN INPUT");
    row (4, pGate);
    row (4, pDeEss);
    toggle (4, pAutoLevel);
    heading (4, "OUTPUT");
    row (4, pWidth, "Spread");
    row (4, pMix);
    row (4, pOutput);
    row (4, pCeiling);
    outputSection (4);
    button (4, "RESEED", [this] { typed.reroll(); });

    finish();
}

void LichEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("CREATURE"); values.add (fmt (pCreature));
    labels.add ("PITCH");    values.add (fmt (pPitch));
    Dsp::View v;
    const bool have = typed.copyView (v);
    rightLabel = "ROT";
    rightValue = have ? juce::String ((int) std::lround (v.rotNow * 100.0f)) + " %" : fmt (pRot);
}
