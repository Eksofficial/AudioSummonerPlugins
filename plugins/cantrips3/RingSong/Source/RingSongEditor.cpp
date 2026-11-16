#include "RingSongEditor.h"
#include <algorithm>
#include <cmath>

using namespace rsg;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    // an old black card: cream text, verdigris for what is live, worn gold for the border
    const juce::Colour kGold (0xffb9a56b);

    void ringPalette()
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

    // the little mark beside the title: a hood with nothing in it
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        juce::Path p;
        const float cx = r.getCentreX(), t = r.getY(), b = r.getBottom();
        p.startNewSubPath (r.getX() + 1.0f, b);
        p.cubicTo (r.getX() + 0.5f, t + r.getHeight() * 0.35f, cx - 4.0f, t, cx, t);
        p.cubicTo (cx + 4.0f, t, r.getRight() - 0.5f, t + r.getHeight() * 0.35f, r.getRight() - 1.0f, b);
        g.strokePath (p, juce::PathStrokeType (1.5f));
        g.fillEllipse (cx - 3.0f, t + r.getHeight() * 0.28f, 6.0f, 8.0f);   // the dark
        g.setColour (juce::Colours::black.withAlpha (0.9f));
        g.fillEllipse (cx - 2.2f, t + r.getHeight() * 0.28f + 1.0f, 4.4f, 6.0f);
    }

    const char* const kAbout =
        "Ring-song grows a whispering choir out of your own voice, in a tongue nobody speaks. It does not follow your pitch: it listens only to the shape of your sound, in time and across the spectrum, and each voice repeats that shape in its own way.\n\n"
        "The choir: Chorus is how many voices (one to eight). Each is breath, and with Chant up it also hums a steady low note of its own (fifths and octaves of Pitch). "
        "Tongue bends and smears the vowels so it stops being your words; Stagger makes each voice repeat you a little late; Swell makes them linger after you stop. "
        "Choir is their level, Duck steps them back while you speak, Spread is how wide they stand, Dry is your own voice.\n\n"
        "NEW CHOIR picks a different set of voices (the delays, bends, pans and notes); Lock Randomness keeps them.\n\n"
        "On the card: the figure's face is a hollow with two lights in it. Each voice is a curl of dots drifting out of the hood on the side it stands.";
}

juce::AudioProcessorEditor* RingSongTraits::createEditor (sk::SkProcessorBase& p)
{
    ringPalette();
    return sk::rite::makeEditor<RingSongEditor> (static_cast<RingSongProcessor&> (p));
}

//==============================================================================
static constexpr float kArtX = 175.0f, kArtY = 76.0f;   // the figure on the card (stage coordinates)
static constexpr float kCardW = 520.0f, kCardH = 420.0f;

RingSongStage::RingSongStage (RingSongProcessor& p) : Stage (p), typed (p) {}

void RingSongStage::build()
{
    built = true;
    const auto& P = sk::rite::pal();
    namespace art = rsg::art;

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

void RingSongStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (pChoir, param (pChoir) + w.deltaY * 12.0f);
}

void RingSongStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    if (! haveView) return;
    for (size_t v = 0; v < lvl.size(); ++v)
        lvl[v] += ((v < (size_t) view.voices ? view.voice[v] : 0.0f) - lvl[v]) * 0.3f;
    choirSm += (view.choir - choirSm) * 0.3f;
    drySm += (view.dry - drySm) * 0.2f;
}

void RingSongStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    if (! built) build();
    const auto& P = pal();
    const float t = (float) time;
    const juce::Point<float> hollow (kArtX + art::hollowX, kArtY + art::hollowY);

    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));

    // a faint green breath behind the figure: brighter while the choir sings
    glow (g, { hollow.x, hollow.y + 70.0f }, 160.0f, P.glow, 0.04f + 0.14f * choirSm);

    // the voices: a curl of dots out of the hood, on the side each stands
    if (haveView)
        for (int v = 0; v < kMaxVoices; ++v)
        {
            const float a = lvl[(size_t) v];
            if (a < 0.02f) continue;
            const float base = view.pan[(size_t) v] * 1.25f + ((v % 4) - 1.5f) * 0.14f;   // from straight up, clockwise
            const float curl = (v % 2 ? 1.0f : -1.0f) * (0.8f + 0.12f * (float) v);
            const float speed = 0.10f + 0.035f * (float) v;
            const int n = 26;
            for (int i = 0; i < n; ++i)
            {
                const float s = std::fmod ((float) i / (float) n + t * speed + 0.13f * (float) v, 1.0f);
                const float r = 46.0f + 118.0f * s;
                const auto q = onCircle (hollow, r, base + curl * s * s);
                const float fade = std::sin (kPi * s);
                g.setColour (P.accent.withAlpha (juce::jlimit (0.0f, 1.0f, a * 1.3f) * fade * 0.8f));
                const float d = 1.1f + 1.3f * a * fade;
                g.fillEllipse (q.x - d * 0.5f, q.y - d * 0.5f, d, d);
            }
        }

    // the figure, and the two lights in the dark
    g.drawImageTransformed (figure, juce::AffineTransform::scale (0.5f).translated (kArtX, kArtY));
    const float tw = 0.85f + 0.15f * std::sin (t * 1.7f);
    const float eye = (0.22f + 0.78f * choirSm) * tw;
    for (int e = -1; e <= 1; e += 2)
    {
        const juce::Point<float> q (hollow.x + 6.0f * (float) e, hollow.y - 5.0f);
        glow (g, q, 8.0f, P.glow, 0.75f * eye);
        g.setColour (P.accent2.withAlpha (0.35f + 0.65f * eye));
        g.fillEllipse (q.x - 1.3f, q.y - 1.3f, 2.6f, 2.6f);
    }
}

//==============================================================================
RingSongEditor::RingSongEditor (RingSongProcessor& p)
    : Editor (p, { "Ring-song", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);

    static const struct { int param; const char* label; } dials[8] = {
        { pChorus, "Chorus" }, { pChant, "Chant" }, { pPitch, "Pitch" }, { pTongue, "Tongue" },
        { pSwell, "Swell" }, { pStagger, "Stagger" }, { pChoir, "Choir" }, { pDuck, "Duck" } };
    for (int i = 0; i < 8; ++i) nodes8[(size_t) i] = node (dials[i].param, dials[i].label, 45.0f * (float) i);

    button ("NEW CHOIR", [this] { typed.reroll(); })->setTooltip ("A different set of voices: their delays, bends, places and notes. Lock Randomness keeps the choir you have.");

    setting (pSpread, "Spread");
    setting (pDry, "Dry");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
}

void RingSongEditor::tick()
{
    if (stage.haveView)
    {
        nodes8[6]->lit = stage.view.choir;   // Choir glows with the choir
        nodes8[6]->repaint();
    }
}

void RingSongEditor::status (juce::String& s)
{
    if (! stage.haveView) { s = "Put it on a voice and speak, or just listen"; return; }
    const auto& v = stage.view;
    if (v.choir > 0.03f) { s = juce::String (v.voices) + (v.voices == 1 ? " voice whispering" : " voices whispering"); return; }
    s = "Listening";
}
