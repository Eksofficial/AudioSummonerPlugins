#include "BeastiaryEditor.h"

using namespace bst;

namespace
{
    constexpr float maxMetres = 140.0f;

    void beastiaryPalette()
    {
        // Classic: moss, bone and amber eyes
        skc::classic() = { juce::Colour (0xff11130e), juce::Colour (0xff191c15), juce::Colour (0xff1c2117), juce::Colour (0xff323929),
                           juce::Colour (0xff434c36), juce::Colour (0xffe3e0cc), juce::Colour (0xff98977c), juce::Colour (0xffd0a640),
                           juce::Colour (0xff9fb08f), juce::Colour (0xffc0583a), juce::Colour (0xff36422a), juce::Colour (0xfffff0b0),
                           juce::Colour (0xffe0803a), juce::Colour (0xff191c15), juce::Colour (0xff3d4626) };
        // Grimoire: this plugin's own colour (ember belongs to Warband)
        skc::grimoireAccent() = { juce::Colour (0xff8dba4a), juce::Colour (0xffb4dc6e), juce::Colour (0xffc9c29a), juce::Colour (0xff18200f) };
    }
}

juce::AudioProcessorEditor* BeastiaryTraits::createEditor (sk::SkProcessorBase& p)
{
    beastiaryPalette();
    return sk::ui::makeEditor<BeastiaryEditor> (static_cast<BeastiaryProcessor&> (p));
}

//==============================================================================
BeastMap::BeastMap (BeastiaryProcessor& p) : MapBase (p), typed (p)
{
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
}

juce::Point<float> BeastMap::centre() const { return { getWidth() * 0.5f, getHeight() * 0.53f }; }

juce::Point<float> BeastMap::toScreen (float xm, float ym) const
{
    const auto c = centre();
    const float maxR = getHeight() * 0.47f - 8.0f;
    const float r = std::hypot (xm, ym);
    if (r < 1.0e-4f) return c;
    const float rp = maxR * std::sqrt (juce::jmin (r, maxMetres) / maxMetres);
    return { c.x + xm / r * rp, c.y - ym / r * rp };
}

void BeastMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    pulse = 0.9f * pulse + 0.1f * view.excite;
    trailTimer += 1.0f / 30.0f;
    const bool stamp = trailTimer > 0.22f;
    if (stamp) trailTimer = 0.0f;

    for (int i = 0; i < NB; ++i)
    {
        const auto& b = view.b[(size_t) i];
        if (b.gain < 0.01f) { act[(size_t) i] *= 0.8f; continue; }
        const auto p = toScreen (b.x, b.y);
        if (! placed[(size_t) i])
        {
            shown[(size_t) i] = prev[(size_t) i] = p;
            for (auto& t : trail[(size_t) i]) t = p;
            placed[(size_t) i] = true;
        }
        prev[(size_t) i] = shown[(size_t) i];
        shown[(size_t) i] += (p - shown[(size_t) i]) * 0.35f;
        const auto d = shown[(size_t) i] - prev[(size_t) i];
        if (d.getDistanceFromOrigin() > 0.15f)
        {
            const float h = std::atan2 (d.x, -d.y);
            float diff = h - heading[(size_t) i];
            while (diff > juce::MathConstants<float>::pi) diff -= juce::MathConstants<float>::twoPi;
            while (diff < -juce::MathConstants<float>::pi) diff += juce::MathConstants<float>::twoPi;
            heading[(size_t) i] += diff * 0.25f;
        }
        else
        {
            // idle: face the listener
            const auto c = centre() - shown[(size_t) i];
            const float h = std::atan2 (c.x, -c.y);
            float diff = h - heading[(size_t) i];
            while (diff > juce::MathConstants<float>::pi) diff -= juce::MathConstants<float>::twoPi;
            while (diff < -juce::MathConstants<float>::pi) diff += juce::MathConstants<float>::twoPi;
            heading[(size_t) i] += diff * 0.08f;
        }
        const float target = std::pow (juce::jlimit (0.0f, 1.0f, b.act), 0.7f);
        act[(size_t) i] += (target - act[(size_t) i]) * (target > act[(size_t) i] ? 0.6f : 0.15f);

        if (stamp && d.getDistanceFromOrigin() > 0.2f)
        {
            trail[(size_t) i][(size_t) trailPos[(size_t) i]] = shown[(size_t) i];
            trailPos[(size_t) i] = (trailPos[(size_t) i] + 1) % trailLen;
        }
    }
}

void BeastMap::drawBeast (juce::Graphics& g, int i, juce::Point<float> p, float h, float s, float a, float alpha, bool flying)
{
    const auto tf = juce::AffineTransform::rotation (h).translated (p.x, p.y);

    if (flying)
    {
        // shadow on the ground below, then the flyer with flapping wings
        juce::Path shadow;
        shadow.addEllipse (-s * 2.2f, -s * 0.8f, s * 4.4f, s * 1.6f);
        g.setColour (juce::Colours::black.withAlpha (0.35f * alpha));
        g.fillPath (shadow, juce::AffineTransform::rotation (h).translated (p.x + 10.0f, p.y + 14.0f));

        const float flap = 0.35f + 0.65f * std::abs (std::sin ((float) time * (3.0f + 0.2f * (float) (i % 5)) + (float) i));
        juce::Path wings;
        wings.startNewSubPath (0.0f, -s * 0.4f);
        wings.quadraticTo (-s * 2.0f, -s * 1.6f * flap, -s * 3.6f * flap, s * 0.3f);
        wings.quadraticTo (-s * 1.6f, s * 0.1f, 0.0f, s * 0.6f);
        wings.quadraticTo (s * 1.6f, s * 0.1f, s * 3.6f * flap, s * 0.3f);
        wings.quadraticTo (s * 2.0f, -s * 1.6f * flap, 0.0f, -s * 0.4f);
        wings.closeSubPath();
        g.setColour (skc::rust.withAlpha (0.55f * alpha));
        g.fillPath (wings, tf);
    }

    juce::Path body;
    body.addEllipse (-s * 0.85f, -s * 0.6f, s * 1.7f, s * 2.6f);
    juce::Path head;
    head.addTriangle (-s * 0.75f, -s * 0.5f, s * 0.75f, -s * 0.5f, 0.0f, -s * 2.1f);
    // ears
    head.addTriangle (-s * 0.7f, -s * 0.9f, -s * 0.25f, -s * 1.0f, -s * 0.8f, -s * 1.6f);
    head.addTriangle (s * 0.7f, -s * 0.9f, s * 0.25f, -s * 1.0f, s * 0.8f, -s * 1.6f);

    const juce::Colour bodyCol = grimoire::on() ? skc::steel.darker (0.35f) : skc::steel.darker (0.2f);
    g.setColour (bodyCol.withAlpha (alpha * (0.55f + 0.35f * a)));
    g.fillPath (body, tf);
    g.fillPath (head, tf);

    // eyes glow as the creature answers
    const juce::Point<float> e1 = juce::Point<float> (-s * 0.3f, -s * 1.15f).transformedBy (tf);
    const juce::Point<float> e2 = juce::Point<float> ( s * 0.3f, -s * 1.15f).transformedBy (tf);
    if (a > 0.05f)
    {
        glow (g, e1, s * (1.0f + 2.5f * a), skc::brass, 0.55f * a * alpha);
        glow (g, e2, s * (1.0f + 2.5f * a), skc::brass, 0.55f * a * alpha);
    }
    g.setColour (skc::spark.withAlpha (alpha * (0.25f + 0.75f * a)));
    const float er = juce::jmax (1.0f, s * 0.2f);
    g.fillEllipse (e1.x - er, e1.y - er, er * 2.0f, er * 2.0f);
    g.fillEllipse (e2.x - er, e2.y - er, er * 2.0f, er * 2.0f);
}

void BeastMap::paint (juce::Graphics& g)
{
    beginClip (g);
    grid (g);
    const auto c = centre();
    const float maxR = getHeight() * 0.47f - 8.0f;
    const bool brood = view.formation == 4;

    // ground: scattered grass tufts / bones, fixed
    juce::Random tr (5150);
    for (int i = 0; i < 60; ++i)
    {
        const float x = tr.nextFloat() * (float) getWidth(), y = tr.nextFloat() * (float) getHeight();
        const float s = 2.0f + tr.nextFloat() * 3.0f;
        g.setColour (skc::tree.withAlpha (0.55f));
        g.drawLine (x, y, x - s * 0.5f, y - s, 1.0f);
        g.drawLine (x, y, x + s * 0.4f, y - s * 1.1f, 1.0f);
    }

    // distance rings
    for (float m : { 5.0f, 15.0f, 40.0f, 100.0f })
    {
        const float r = maxR * std::sqrt (m / maxMetres);
        dashedRing (g, c, r, 0.22f - m / 1200.0f);
        ringLabel (g, { c.x + r * 0.71f + 4.0f, c.y - r * 0.71f }, juce::String (juce::roundToInt (m)) + " M");
    }

    // follow pulse: the hunting ring tightens with your input
    if (haveView)
    {
        const float distM = view.dist * (1.0f - 0.5f * param (pFollow) / 100.0f * juce::jmin (pulse, 1.0f));
        const float r = maxR * std::sqrt (juce::jmin (distM, maxMetres) / maxMetres);
        g.setColour (skc::rust.withAlpha (0.10f + 0.35f * pulse));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f + 2.0f * pulse);
    }

    // paw prints
    if (haveView && ! brood)
        for (int i = 0; i < NB; ++i)
        {
            if (view.b[(size_t) i].gain < 0.3f) continue;
            for (int k = 0; k < trailLen; ++k)
            {
                const int idx = (trailPos[(size_t) i] + k) % trailLen;
                const auto t = trail[(size_t) i][(size_t) idx];
                const float a = (float) k / trailLen * 0.35f;
                const float off = (k % 2) ? 2.0f : -2.0f;
                g.setColour (skc::dim.withAlpha (a));
                g.fillEllipse (t.x + off - 1.2f, t.y - 1.2f, 2.4f, 2.4f);
            }
        }

    // the pack
    if (haveView)
    {
        // draw far ones first
        std::array<int, NB> order {};
        for (int i = 0; i < NB; ++i) order[(size_t) i] = i;
        std::sort (order.begin(), order.end(), [this] (int a, int b)
        {
            return std::hypot (view.b[(size_t) a].x, view.b[(size_t) a].y) > std::hypot (view.b[(size_t) b].x, view.b[(size_t) b].y);
        });

        for (int i : order)
        {
            const auto& b = view.b[(size_t) i];
            if (b.gain < 0.01f) continue;
            const float r = std::hypot (b.x, b.y);
            const float near = 1.0f - juce::jlimit (0.0f, 1.0f, std::sqrt (r / maxMetres));
            const float scale = (4.6f + 2.6f * juce::jlimit (0.0f, 2.0f, -b.size)) * (0.55f + 0.55f * near) * (b.size > 0.5f ? 0.7f : 1.0f);
            const float a = act[(size_t) i];
            if (a > 0.08f) glow (g, shown[(size_t) i], scale * (3.0f + 4.0f * a), skc::brass, 0.25f * a * b.gain);
            drawBeast (g, i, shown[(size_t) i], heading[(size_t) i], scale, a, b.gain, brood);
        }
    }

    drawListener (g, c);

    // legend and hint
    legend (g, { 12.0f, 12.0f }, { { skc::steel.darker (0.2f), 3.5f, false, juce::String (kFormations[juce::jlimit (0, 5, view.formation)]) + (brood ? " overhead" : "") },
                                   { skc::spark, 2.0f, false, "Eyes light as each answers" } });
    infoBox (g, { (float) getWidth() - 214.0f, 12.0f, 202.0f, 24.0f }, "Drag: up/down distance, sideways prowl");

    if (! haveView || proc.getEnvFrameCount() == 0)
        infoBox (g, { c.x - 130.0f, c.y + 52.0f, 260.0f, 24.0f }, "Feed it a growl, roar or screech");

    endClip (g);
}

void BeastMap::mouseDown (const juce::MouseEvent& e) { dragStart = e.position; dragBegin (pDistance, pProwl); }

void BeastMap::mouseDrag (const juce::MouseEvent& e)
{
    dragSet (pDistance, dragV0 + (dragStart.y - e.position.y) * 0.25f);
    dragSet (pProwl, dragH0 + (e.position.x - dragStart.x) * 0.3f);
}

void BeastMap::mouseUp (const juce::MouseEvent&) { dragEnd(); }
void BeastMap::mouseDoubleClick (const juce::MouseEvent&) { resetParams ({ pDistance, pProwl }); }

//==============================================================================
BeastiaryEditor::BeastiaryEditor (BeastiaryProcessor& p)
    : Editor (p, { "Beast", "iary", "one growl, summoned into a pack",
                   "BEASTIARY", "CREATURE PACK SUMMONER", { "PACK", "CREATURE", "SPACE", "OUTPUT" }, sk::ui::Emblem::claw }),
      map (p)
{
    setMap (map);

    knob (pPack, "Pack");
    knob (pSize);
    knob (pHunger);
    knob (pBreath);

    // (Pack, Size, Hunger and Breath live on the big knobs only)
    heading (0, "THE PACK");
    row (0, pDistance);
    row (0, pDepth);
    row (0, pGlide);
    row (0, pWidth);
    heading (0, "MOVEMENT");
    choices (0, pFormation, 3);
    row (0, pProwl);
    row (0, pFollow);
    row (0, pReaction);

    heading (1, "VOICE");
    row (1, pThroat);
    row (1, pVariety);
    row (1, pWobble);
    heading (1, "SAVAGERY");
    row (1, pWet);
    wingsRow = row (1, pWings);
    feetRow = row (1, pFeet);

    heading (2, "LAIR");
    row (2, pReverb);
    row (2, pDecay);
    row (2, pAir);

    heading (3, "OUTPUT");
    row (3, pLevel);
    row (3, pDry);
    row (3, pCeiling);
    heading (3, "PERSONALITIES");
    button (3, "REROLL CREATURES", [this] { proc.reroll(); });

    outputSection (3);

    finish();
}

void BeastiaryEditor::tick()
{
    if (wingsRow != nullptr)
        wingsRow->setLabel ((int) std::round (proc.getParam (pFormation)) == 4 ? "Wings (brood)" : "Wings");
    if (feetRow != nullptr)
        feetRow->setDimmed ((int) std::round (proc.getParam (pFormation)) == 4, "brood flies");
}

void BeastiaryEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("SIZE");      values.add (fmt (pSize));
    labels.add ("HUNGER");    values.add (fmt (pHunger));
    labels.add ("CEILING");   values.add (fmt (pCeiling));
    rightLabel = "THE PACK";
    rightValue = juce::String ((int) std::round (proc.getParam (pPack))) + " " + fmt (pFormation).toLowerCase();
}
