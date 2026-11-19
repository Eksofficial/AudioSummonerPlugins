#include "VisageEditor.h"
#include <algorithm>
#include <cmath>

using namespace vsg;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    // Ring-song's palette: an old black card, cream text, verdigris for what is live, worn gold for the border
    const juce::Colour kGold (0xffb9a56b);

    void visagePalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff0b0b09);
        P.panel = juce::Colour (0xff15160f);
        P.line = juce::Colour (0xff4b4730);
        P.ink = juce::Colour (0xfff0e3c4);
        P.dim = juce::Colour (0xffa39a7c);
        P.accent = juce::Colour (0xff77ad88);
        P.accent2 = juce::Colour (0xfff0e3c4);
        P.glow = juce::Colour (0xff8fd0a4);
    }

    // the little mark beside the title: a mask with two slits for eyes
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        const auto m = r.reduced (3.0f, 1.0f);
        g.drawEllipse (m, 1.5f);
        g.fillRoundedRectangle (m.getX() + m.getWidth() * 0.18f, m.getY() + m.getHeight() * 0.36f, m.getWidth() * 0.26f, 2.0f, 1.0f);
        g.fillRoundedRectangle (m.getX() + m.getWidth() * 0.56f, m.getY() + m.getHeight() * 0.36f, m.getWidth() * 0.26f, 2.0f, 1.0f);
        g.fillRoundedRectangle (m.getX() + m.getWidth() * 0.38f, m.getY() + m.getHeight() * 0.68f, m.getWidth() * 0.24f, 2.0f, 1.0f);
    }

    const char* const kAbout =
        "Visage speaks your voice through a worn object: a helmet, a porcelain mask, an iron cage, a hollow statue, a rusted pipe, a barrel or a skull. The object muffles it, rings and booms with it, leaks breath through its gaps, and its loose parts rattle when you speak.\n\n"
        "Object chooses what you speak through. Size is how big it is (small is tinny, big is deep). Closed is how shut it is (open lets the voice through, closed is boxed in). Body is how much it rings and booms with your voice. "
        "Rattle is how much its loose parts rattle at the start of words and hard sounds. Rust is how old it is: detuned, uneven, scraping. Breath is how much air and hard consonants leak through the gap. Tone is its colour. Dry is your own voice.\n\n"
        "NEW WEAR picks a different set of rattles and a different drift of rust; Lock Randomness keeps them.\n\n"
        "On the card: the object is drawn where the face should be. It glows with its ringing, breath leaks through its gap, and sparks fly when its parts rattle.";
}

juce::AudioProcessorEditor* VisageTraits::createEditor (sk::SkProcessorBase& p)
{
    visagePalette();
    return sk::rite::makeEditor<VisageEditor> (static_cast<VisageProcessor&> (p));
}

//==============================================================================
static constexpr float kArtX = 175.0f, kArtY = 76.0f;   // the figure on the card (stage coordinates)
static constexpr float kCardW = 520.0f, kCardH = 420.0f;

VisageStage::VisageStage (VisageProcessor& p) : Stage (p), typed (p) {}

void VisageStage::build()
{
    built = true;
    const auto& P = sk::rite::pal();
    namespace art = vsg::art;

    // the stipple: dark moss to pale verdigris
    figure = juce::Image (juce::Image::ARGB, (int) art::W * 2, (int) art::H * 2, true);
    {
        juce::Graphics g (figure);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        const juce::Colour dark (0xff2e5140), light (0xffb4d6bd);
        for (const auto& d : art::makeDots())
        {
            g.setColour (dark.interpolatedWith (light, d.tone).withAlpha (0.5f + 0.45f * d.tone));
            g.fillEllipse (d.x - d.r, d.y - d.r, d.r * 2.0f, d.r * 2.0f);
        }
    }

    // the card: black ground with grain, then a hand-inked border in worn gold
    card = juce::Image (juce::Image::ARGB, (int) kCardW * 2, (int) kCardH * 2, true);
    {
        juce::Graphics g (card);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        g.fillAll (P.bg);
        art::R rng; rng.s = 99991u;
        for (int i = 0; i < 40; ++i)   // soft smudges
        {
            g.setColour (juce::Colour (0xffe8dcc0).withAlpha (0.010f + 0.012f * rng.uni()));
            const float rr = 30.0f + 70.0f * rng.uni();
            g.fillEllipse (rng.uni() * kCardW - rr, rng.uni() * kCardH - rr, rr * 2.0f, rr * 1.4f);
        }
        for (int i = 0; i < 9000; ++i)   // grain
        {
            const bool moss = rng.uni() < 0.3f;
            g.setColour ((moss ? juce::Colour (0xff6c8d76) : juce::Colour (0xffe8dcc0)).withAlpha (0.03f + 0.10f * rng.uni()));
            const float s = 0.5f + 0.7f * rng.uni();
            g.fillRect (rng.uni() * kCardW, rng.uni() * kCardH, s, s);
        }

        auto wobbly = [&] (float inset, float amp)
        {
            juce::Path p;
            const float x0 = inset, y0 = inset, x1 = kCardW - inset, y1 = kCardH - inset;
            auto pt = [&] (float x, float y) { return juce::Point<float> (x + amp * (rng.uni() - 0.5f) * 2.0f, y + amp * (rng.uni() - 0.5f) * 2.0f); };
            bool first = true;
            auto add = [&] (float x, float y) { const auto q = pt (x, y); if (first) { p.startNewSubPath (q); first = false; } else p.lineTo (q); };
            for (float x = x0; x < x1; x += 5.0f) add (x, y0);
            for (float y = y0; y < y1; y += 5.0f) add (x1, y);
            for (float x = x1; x > x0; x -= 5.0f) add (x, y1);
            for (float y = y1; y > y0; y -= 5.0f) add (x0, y);
            p.closeSubPath();
            return p;
        };
        g.setColour (kGold.withAlpha (0.85f));
        g.strokePath (wobbly (5.0f, 0.7f), juce::PathStrokeType (1.7f, juce::PathStrokeType::curved));
        g.setColour (kGold.withAlpha (0.55f));
        g.strokePath (wobbly (11.0f, 0.5f), juce::PathStrokeType (0.9f, juce::PathStrokeType::curved));
        g.setColour (kGold.withAlpha (0.4f));   // beads between the two lines
        for (float x = 20.0f; x < kCardW - 18.0f; x += 11.0f)
        {
            g.fillEllipse (x - 0.8f, 8.0f - 0.8f, 1.6f, 1.6f);
            g.fillEllipse (x - 0.8f, kCardH - 8.0f - 0.8f, 1.6f, 1.6f);
        }
        for (float y = 20.0f; y < kCardH - 18.0f; y += 11.0f)
        {
            g.fillEllipse (8.0f - 0.8f, y - 0.8f, 1.6f, 1.6f);
            g.fillEllipse (kCardW - 8.0f - 0.8f, y - 0.8f, 1.6f, 1.6f);
        }
        for (int c = 0; c < 4; ++c)   // corner curls
        {
            const float sx = (c & 1) ? -1.0f : 1.0f, sy = (c & 2) ? -1.0f : 1.0f;
            const float ox = (c & 1) ? kCardW - 12.0f : 12.0f, oy = (c & 2) ? kCardH - 12.0f : 12.0f;
            juce::Path sp;
            for (float a = 0.0f; a < 3.4f * kPi; a += 0.2f)
            {
                const float r = 1.5f + 1.9f * a;
                const juce::Point<float> q (ox + sx * (14.0f + std::cos (a) * r * 0.9f), oy + sy * (14.0f + std::sin (a) * r * 0.9f));
                if (a == 0.0f) sp.startNewSubPath (q); else sp.lineTo (q);
            }
            g.setColour (kGold.withAlpha (0.7f));
            g.strokePath (sp, juce::PathStrokeType (1.1f));
            g.fillEllipse (ox + sx * 2.0f - 1.5f, oy + sy * 2.0f - 1.5f, 3.0f, 3.0f);
            g.fillEllipse (ox + sx * 34.0f - 1.1f, oy - 1.1f, 2.2f, 2.2f);
            g.fillEllipse (ox - 1.1f, oy + sy * 34.0f - 1.1f, 2.2f, 2.2f);
        }
        auto diamond = [&] (float x, float y)
        {
            juce::Path d; d.addQuadrilateral (x, y - 4.0f, x + 3.0f, y, x, y + 4.0f, x - 3.0f, y);
            g.setColour (kGold.withAlpha (0.75f)); g.fillPath (d);
        };
        diamond (kCardW * 0.5f, 8.0f); diamond (kCardW * 0.5f, kCardH - 8.0f);
        diamond (8.0f, kCardH * 0.5f); diamond (kCardW - 8.0f, kCardH * 0.5f);
    }
}


void VisageStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (pBody, param (pBody) + w.deltaY * 25.0f);
}

void VisageStage::update (float dt)
{
    if (typed.copyView (view)) haveView = true;
    if (! haveView) return;
    bodySm += (view.body - bodySm) * 0.25f;
    breathSm += (view.breath - breathSm) * 0.25f;
    levelSm += (view.level - levelSm) * 0.25f;
    const float prev = rattleSm;
    rattleSm += (view.rattle - rattleSm) * 0.5f;
    // sparks: more of them the harder the loose parts rattle
    if (rattleSm > 0.06f && rattleSm > prev - 0.02f)
    {
        const int n = 1 + (int) (rattleSm * 4.0f);
        for (int i = 0; i < n; ++i)
            for (auto& s : sparks)
                if (s.life <= 0.0f)
                {
                    const float a = rnd() * kTwoPi, sp = 22.0f + 60.0f * rnd();
                    s.x = (float) vsg::art::hollowX + 3.0f * (rnd() - 0.5f); s.y = (float) vsg::art::hollowY;
                    s.vx = std::cos (a) * sp; s.vy = std::sin (a) * sp - 18.0f; s.life = 0.35f + 0.5f * rnd();
                    break;
                }
    }
    for (auto& s : sparks)
        if (s.life > 0.0f) { s.x += s.vx * dt; s.y += s.vy * dt; s.vy += 70.0f * dt; s.life -= dt; }
}

// the object, drawn in light over the hollow of the hood
void VisageStage::drawObject (juce::Graphics& g, juce::Point<float> c, int obj, float bodyL, float breathL, float shake)
{
    const auto& P = sk::rite::pal();
    const float w = 15.0f, h = 23.0f;                         // the hollow's own size
    const auto line = P.accent2.withAlpha (0.55f + 0.4f * bodyL);
    const auto soft = P.accent.withAlpha (0.45f + 0.4f * bodyL);
    const float sh = shake * (rnd() - 0.5f) * 2.0f;
    g.setColour (line);
    switch (obj)
    {
        case 0:   // helmet: a dome, a brim and a visor slit with breath coming out
        {
            juce::Path d; d.startNewSubPath (c.x - w - 2.0f, c.y + h * 0.55f);
            d.cubicTo (c.x - w - 4.0f, c.y - h * 1.2f, c.x + w + 4.0f, c.y - h * 1.2f, c.x + w + 2.0f, c.y + h * 0.55f);
            d.closeSubPath();
            g.setColour (P.bg.withAlpha (0.9f)); g.fillPath (d);
            g.setColour (line); g.strokePath (d, juce::PathStrokeType (1.4f));
            g.setColour (soft); g.drawLine (c.x - w, c.y - 3.0f + sh, c.x + w, c.y - 3.0f + sh, 1.2f);
            g.setColour (P.glow.withAlpha (0.25f + 0.75f * breathL)); g.fillRoundedRectangle (c.x - w + 3.0f, c.y - 5.0f + sh, (w - 3.0f) * 2.0f, 2.6f, 1.3f);
            break;
        }
        case 1:   // mask: an oval with two eye holes and a mouth
        {
            const juce::Rectangle<float> m (c.x - w + 1.0f, c.y - h + 2.0f, (w - 1.0f) * 2.0f, h * 1.85f);
            g.setColour (P.bg.withAlpha (0.9f)); g.fillEllipse (m);
            g.setColour (line); g.drawEllipse (m, 1.4f);
            g.setColour (soft); g.fillEllipse (c.x - 8.0f, c.y - 8.0f, 5.0f, 3.2f); g.fillEllipse (c.x + 3.0f, c.y - 8.0f, 5.0f, 3.2f);
            g.setColour (P.glow.withAlpha (0.2f + 0.8f * breathL)); g.fillEllipse (c.x - 3.0f, c.y + 6.0f + sh, 6.0f, 3.0f + 5.0f * breathL);
            break;
        }
        case 2:   // cage: iron bars that shake
        {
            for (int i = -3; i <= 3; ++i)
            {
                const float x = c.x + (float) i * (w * 0.62f) + sh * 0.6f * (float) ((i & 1) ? 1 : -1);
                g.setColour (soft); g.drawLine (x, c.y - h, x, c.y + h * 0.8f, 1.3f);
            }
            g.setColour (line); g.drawLine (c.x - w - 4.0f, c.y - h, c.x + w + 4.0f, c.y - h, 1.5f); g.drawLine (c.x - w - 4.0f, c.y + h * 0.8f, c.x + w + 4.0f, c.y + h * 0.8f, 1.5f);
            break;
        }
        case 3:   // statue: a hollow stone head with cracks
        {
            const juce::Rectangle<float> m (c.x - w, c.y - h, w * 2.0f, h * 1.9f);
            g.setColour (P.bg.withAlpha (0.9f)); g.fillRoundedRectangle (m, 6.0f);
            g.setColour (line); g.drawRoundedRectangle (m, 6.0f, 1.4f);
            g.setColour (soft);
            juce::Path k; k.startNewSubPath (c.x - 4.0f, c.y - h); k.lineTo (c.x - 1.0f, c.y - 8.0f); k.lineTo (c.x - 6.0f, c.y); k.lineTo (c.x - 2.0f, c.y + 10.0f);
            g.strokePath (k, juce::PathStrokeType (1.0f));
            g.fillEllipse (c.x - 9.0f, c.y - 8.0f, 4.0f, 3.0f); g.fillEllipse (c.x + 5.0f, c.y - 8.0f, 4.0f, 3.0f);
            g.setColour (P.glow.withAlpha (0.15f + 0.85f * bodyL)); g.fillRoundedRectangle (c.x - 4.0f, c.y + 8.0f, 8.0f, 3.0f, 1.5f);
            break;
        }
        case 4:   // pipe: a tube with rings, the voice comes out of its end
        {
            const juce::Rectangle<float> m (c.x - 9.0f, c.y - h, 18.0f, h * 1.9f);
            g.setColour (P.bg.withAlpha (0.9f)); g.fillRect (m);
            g.setColour (line); g.drawRect (m, 1.4f);
            g.setColour (soft);
            for (int i = 0; i < 4; ++i) g.drawLine (m.getX() - 2.0f, m.getY() + 6.0f + 11.0f * (float) i, m.getRight() + 2.0f, m.getY() + 6.0f + 11.0f * (float) i, 1.1f);
            g.setColour (P.glow.withAlpha (0.2f + 0.8f * bodyL)); g.drawEllipse (c.x - 9.0f, c.y + h * 0.9f - 3.0f, 18.0f, 6.0f, 1.3f);
            break;
        }
        case 5:   // barrel: staves and two hoops
        {
            const juce::Rectangle<float> m (c.x - w, c.y - h + 2.0f, w * 2.0f, h * 1.8f);
            g.setColour (P.bg.withAlpha (0.9f)); g.fillRoundedRectangle (m, 8.0f);
            g.setColour (line); g.drawRoundedRectangle (m, 8.0f, 1.4f);
            g.setColour (soft);
            for (int i = -2; i <= 2; ++i) g.drawLine (c.x + (float) i * 5.5f, m.getY() + 2.0f, c.x + (float) i * 5.0f, m.getBottom() - 2.0f, 0.9f);
            g.setColour (P.accent2.withAlpha (0.5f + 0.5f * shake)); g.drawLine (m.getX(), m.getY() + 9.0f + sh, m.getRight(), m.getY() + 9.0f + sh, 1.6f); g.drawLine (m.getX(), m.getBottom() - 9.0f - sh, m.getRight(), m.getBottom() - 9.0f - sh, 1.6f);
            break;
        }
        default:  // skull: sockets and a jaw that rattles
        {
            const juce::Rectangle<float> m (c.x - w + 2.0f, c.y - h + 2.0f, (w - 2.0f) * 2.0f, h * 1.3f);
            g.setColour (P.bg.withAlpha (0.9f)); g.fillEllipse (m);
            g.setColour (line); g.drawEllipse (m, 1.4f);
            g.setColour (soft); g.fillEllipse (c.x - 9.0f, c.y - 9.0f, 6.0f, 6.0f); g.fillEllipse (c.x + 3.0f, c.y - 9.0f, 6.0f, 6.0f);
            const juce::Rectangle<float> jaw (c.x - 8.0f, c.y + 6.0f + 3.0f * shake + sh, 16.0f, 8.0f);
            g.setColour (line); g.drawRoundedRectangle (jaw, 2.0f, 1.3f);
            g.setColour (P.glow.withAlpha (0.2f + 0.8f * breathL)); g.fillRect (c.x - 5.0f, jaw.getY() + 3.0f, 10.0f, 2.0f);
            break;
        }
    }
}

void VisageStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    if (! built) build();
    const auto& P = pal();
    const juce::Point<float> hollow (kArtX + vsg::art::hollowX, kArtY + vsg::art::hollowY);

    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));

    // a faint green breath behind the figure: brighter while the voice rings in the object
    glow (g, { hollow.x, hollow.y + 70.0f }, 160.0f, P.glow, 0.04f + 0.14f * (haveView ? bodySm : 0.0f));

    // the figure, then the object over the hollow
    g.drawImageTransformed (figure, juce::AffineTransform::scale (0.5f).translated (kArtX, kArtY));
    const int obj = haveView ? view.object : 0;
    glow (g, hollow, 26.0f, P.glow, 0.05f + 0.45f * bodySm);
    drawObject (g, hollow, obj, bodySm, breathSm, rattleSm);

    // sparks from the loose parts
    for (const auto& s : sparks)
        if (s.life > 0.0f)
        {
            const float a = juce::jlimit (0.0f, 1.0f, s.life * 2.2f);
            g.setColour (P.accent2.withAlpha (a * 0.85f));
            g.fillEllipse (kArtX + s.x - 1.1f, kArtY + s.y - 1.1f, 2.2f, 2.2f);
        }
}

//==============================================================================
VisageEditor::VisageEditor (VisageProcessor& p)
    : Editor (p, { "Visage", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);

    static const struct { int param; const char* label; } dials[8] = {
        { pObject, "Object" }, { pSize, "Size" }, { pClosed, "Closed" }, { pBody, "Body" },
        { pRattle, "Rattle" }, { pRust, "Rust" }, { pBreath, "Breath" }, { pTone, "Tone" } };
    for (int i = 0; i < 8; ++i) nodes8[(size_t) i] = node (dials[i].param, dials[i].label, 45.0f * (float) i, 152.0f);
    nodes8[0]->choiceBoxW = 58.0f;   // "HELMET", "STATUE" are wider than the default value box

    button ("NEW WEAR", [this] { typed.reroll(); })->setTooltip ("A different set of rattles and a different drift of rust. Lock Randomness keeps the ones you have.");

    setting (pDry, "Dry");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
}

void VisageEditor::tick()
{
    if (stage.haveView)
    {
        nodes8[3]->lit = stage.view.body;      // Body glows with the ringing
        nodes8[4]->lit = stage.view.rattle;    // Rattle with the loose parts
        nodes8[6]->lit = stage.view.breath;    // Breath with the leak
        for (int i : { 3, 4, 6 }) nodes8[(size_t) i]->repaint();
    }
}

void VisageEditor::status (juce::String& s)
{
    if (! stage.haveView) { s = "Put it on a voice and speak"; return; }
    const auto& v = stage.view;
    s = juce::String (kObjectNames[std::max (0, std::min (6, v.object))]);
    if (v.rattle > 0.05f) s += ", rattling";
    else if (v.level > 0.05f) s += ", speaking";
    else s += ", listening";
}
