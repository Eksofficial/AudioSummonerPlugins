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
    skc::useSoftSkin();   // the soft skin (SkUI.h)
    skc::softBackTint = true;   // the window behind everything fades to a wine red from halfway down
    skc::softBackColour = juce::Colour (0xff4a1224);
    return sk::ui::makeEditor<BeastiaryEditor> (static_cast<BeastiaryProcessor&> (p));
}

//==============================================================================
BeastMap::BeastMap (BeastiaryProcessor& p) : MapBase (p), typed (p)
{
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
}

// The plate is 860 x 212: option lists stand left and right, the pack plot fills the middle (a top view ellipse).
namespace { constexpr float kRx = 175.0f, kRy = 88.0f; }

juce::Point<float> BeastMap::centre() const { return { getWidth() * 0.5f, 108.0f }; }

juce::Point<float> BeastMap::toScreen (float xm, float ym) const
{
    const auto c = centre();
    const float r = std::hypot (xm, ym);
    if (r < 1.0e-4f) return c;
    const float rp = std::sqrt (juce::jmin (r, maxMetres) / maxMetres);
    return { c.x + xm / r * rp * kRx, c.y - ym / r * rp * kRy };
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

void BeastMap::drawBeast (juce::Graphics& g, int i, juce::Point<float> p, float s, float a, float alpha)
{
    // a creature seen from above: a dark body and a pair of eyes that glow as it answers
    const float k = juce::jlimit (0.6f, 1.5f, s / 6.5f);
    const juce::Rectangle<float> body (p.x - 9.0f * k, p.y - 5.0f * k, 18.0f * k, 10.0f * k);
    if (sk::access::on())   // an ink body with paper eyes; a creature that answers wears a ring (a size, not only a light)
    {
        g.setColour (skc::text.withAlpha (juce::jmax (0.6f, alpha)));
        g.fillEllipse (body);
        if (a > 0.3f) { g.setColour (skc::brass); g.drawEllipse (body.expanded (3.5f * k), 2.5f); }
        g.setColour (skc::bg);
        const float er2 = (1.6f + 1.2f * a) * k;
        g.fillEllipse (p.x - 3.4f * k - er2, p.y - 1.0f * k - er2, er2 * 2.0f, er2 * 2.0f);
        g.fillEllipse (p.x + 3.4f * k - er2, p.y - 1.0f * k - er2, er2 * 2.0f, er2 * 2.0f);
        return;
    }
    g.setColour (skc::bg.darker (0.4f).withAlpha (alpha));
    g.fillEllipse (body);
    g.setColour (skc::border.brighter (0.3f).withAlpha (alpha * 0.9f));
    g.drawEllipse (body, 1.0f);

    const juce::Point<float> e1 (p.x - 3.4f * k, p.y - 1.0f * k), e2 (p.x + 3.4f * k, p.y - 1.0f * k);
    if (a > 0.05f)
    {
        glow (g, e1, k * (4.0f + 8.0f * a), skc::brass, 0.55f * a * alpha);
        glow (g, e2, k * (4.0f + 8.0f * a), skc::brass, 0.55f * a * alpha);
    }
    const float breathe = 0.5f + 0.5f * std::sin ((float) time * 2.4f + (float) i * 1.9f);
    g.setColour (skc::spark.withAlpha (juce::jlimit (0.0f, 1.0f, alpha * (0.5f + 0.25f * breathe + 0.5f * a))));
    const float er = 1.5f * k;
    g.fillEllipse (e1.x - er, e1.y - er, er * 2.0f, er * 2.0f);
    g.fillEllipse (e2.x - er, e2.y - er, er * 2.0f, er * 2.0f);
}

void BeastMap::paint (juce::Graphics& g)
{
    beginClip (g);
    if (sk::access::on())   // the accessible look: the plate is light, and the plot is a dark screen in the middle, in the plugin's own colours (the lists stand on the light plate)
    {
        const juce::Rectangle<float> scr (232.0f, 3.0f, (float) getWidth() - 464.0f, (float) getHeight() - 6.0f);
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip; clip.addRoundedRectangle (scr, 12.0f);
            g.reduceClipRegion (clip);
            skc::ScreenScope screenColours;
            g.setColour (skc::ScreenScope::screenGround()); g.fillRect (scr);
            paintPlot (g);
        }
        g.setColour (skc::line); g.drawRoundedRectangle (scr.reduced (1.0f), 12.0f, 2.0f);
        const int n = juce::roundToInt (param (pPack));
        g.setColour (skc::text);
        g.setFont (grimoire::on() ? grimoire::display (sk::access::text (12.5f)) : skc::sans (10.5f));
        g.drawFittedText (juce::String (n) + (n == 1 ? " creature, " : " creatures, ") + juce::String (kFormations[juce::jlimit (0, 5, juce::roundToInt (param (pFormation)))]).toLowerCase()
                              + ", " + juce::String (param (pDistance), 1) + " m away", juce::Rectangle<int> (20, getHeight() - 52, 200, 40), juce::Justification::bottomLeft, 2, 0.8f);
        endClip (g);
        return;
    }
    paintPlot (g);
    endClip (g);
}

void BeastMap::paintPlot (juce::Graphics& g)
{
    const auto c = centre();
    const bool brood = view.formation == 4;

    const bool acc = sk::access::on();   // the accessible look: solid 2 px strokes, no glow, creatures drawn as ink bodies with paper eyes and a ring when they answer

    // a warm pool of light under the plot
    if (! acc)
    {
        const auto glowC = skc::grimoireAccent().glow;
        g.setGradientFill (juce::ColourGradient (glowC.withAlpha (0.8f), c.x, c.y, glowC.withAlpha (0.0f), c.x + kRx + 20.0f, c.y, true));
        g.fillEllipse (c.x - kRx - 15.0f, c.y - kRy - 10.0f, (kRx + 15.0f) * 2.0f, (kRy + 10.0f) * 2.0f);
    }

    // cross hairs, then the distance rings as ellipses
    {
        const float dots[] = { 1.0f, 5.0f };
        g.setColour (acc ? skc::line : skc::border.withAlpha (0.55f));
        g.drawDashedLine (juce::Line<float> (c.x, 18.0f, c.x, (float) getHeight() - 6.0f), dots, 2, acc ? 2.0f : 1.0f);
        g.drawDashedLine (juce::Line<float> (c.x - kRx - 12.0f, c.y, c.x + kRx + 12.0f, c.y), dots, 2, acc ? 2.0f : 1.0f);
    }
    for (float m : { 5.0f, 15.0f, 40.0f, 100.0f })
    {
        const float f = std::sqrt (m / maxMetres);
        juce::Path e, dashed;
        e.addEllipse (c.x - kRx * f, c.y - kRy * f, kRx * f * 2.0f, kRy * f * 2.0f);
        const float dashes[] = { 4.0f, 5.0f };
        juce::PathStrokeType (acc ? 2.0f : 1.0f).createDashedStroke (dashed, e, dashes, 2);
        g.setColour (acc ? skc::line : skc::brass.withAlpha (0.22f - m / 1200.0f));
        g.fillPath (dashed);
        ringLabel (g, { c.x + kRx * f * 0.71f + 4.0f, c.y - kRy * f * 0.71f }, juce::String (juce::roundToInt (m)) + " M");
    }
    g.setColour (acc ? skc::brass : skc::brass.withAlpha (0.5f));
    g.setFont (grimoire::on() ? grimoire::display (sk::access::text (11.0f)) : skc::title (9.5f));
    g.drawText ("FRONT", juce::Rectangle<float> (c.x - 40.0f, 5.0f, 80.0f, 16.0f), juce::Justification::centred, false);

    // overhead: the flyers keep to an arch above you
    if (brood)
    {
        juce::Path arch, dashed;
        arch.addCentredArc (c.x, c.y - 14.0f, 70.0f, 30.0f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        const float dashes[] = { 2.0f, 4.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, arch, dashes, 2);
        g.setColour (acc ? skc::brass : skc::brass.withAlpha (0.55f));
        g.fillPath (dashed);
    }

    // follow pulse: the hunting ring tightens with your input
    if (haveView)
    {
        const float distM = view.dist * (1.0f - 0.5f * param (pFollow) / 100.0f * juce::jmin (pulse, 1.0f));
        const float f = std::sqrt (juce::jmin (distM, maxMetres) / maxMetres);
        g.setColour (acc ? skc::rust.withAlpha (0.45f + 0.55f * pulse) : skc::rust.withAlpha (0.10f + 0.35f * pulse));
        g.drawEllipse (c.x - kRx * f, c.y - kRy * f, kRx * f * 2.0f, kRy * f * 2.0f, (acc ? 2.0f : 1.0f) + 2.0f * pulse);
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
                g.setColour (acc ? skc::dim.withAlpha (0.35f + 2.0f * a) : skc::dim.withAlpha (a));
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
            float scale = (4.6f + 2.6f * juce::jlimit (0.0f, 2.0f, -b.size)) * (0.55f + 0.55f * near) * (b.size > 0.5f ? 0.7f : 1.0f);
            if (brood) scale *= 0.8f;
            const float a = act[(size_t) i];
            auto at = shown[(size_t) i];
            if (brood) at.y -= 14.0f;
            if (a > 0.08f && ! acc) glow (g, at, scale * (3.0f + 4.0f * a), skc::brass, 0.25f * a * b.gain);
            drawBeast (g, i, at, scale, a, b.gain);
        }
    }

    // you: a bright point in a gold ring, in a slow ring of runes
    if (sk::fx::plateWanted() && ! sk::fx::wakeOnly() && sk::fx::mode() != sk::fx::off) sk::fx::sigil (g, c, (float) time, inSm);   // (card effects on)
    g.setColour (acc ? skc::brass : skc::brass.withAlpha (0.8f));
    g.drawEllipse (c.x - 10.0f, c.y - 10.0f, 20.0f, 20.0f, acc ? 2.0f : 0.8f);
    if (inNow > 0.02f)
    {
        const float pr = 12.0f + 18.0f * inNow;
        g.setColour (acc ? skc::brass.withAlpha (0.4f + 0.6f * inNow) : skc::brass.withAlpha (0.45f * inNow));
        g.drawEllipse (c.x - pr, c.y - pr, pr * 2.0f, pr * 2.0f, acc ? 2.0f : 1.2f);
    }
    g.setColour (skc::text);
    g.fillEllipse (c.x - 5.0f, c.y - 5.0f, 10.0f, 10.0f);

    // the read-out, bottom left (the accessible look draws it on the light plate, outside the screen)
    if (! sk::access::on())
    {
        const int n = juce::roundToInt (param (pPack));
        const juce::String line = juce::String (n) + (n == 1 ? " creature, " : " creatures, ")
                                + juce::String (kFormations[juce::jlimit (0, 5, juce::roundToInt (param (pFormation)))]).toLowerCase()
                                + ", " + juce::String (param (pDistance), 1) + " m away";
        g.setColour (acc ? skc::text : skc::text.withAlpha (0.85f));
        g.setFont (grimoire::on() ? grimoire::display (12.5f) : skc::sans (10.5f));
        g.drawFittedText (line, juce::Rectangle<int> (20, getHeight() - 30, 230, 18), juce::Justification::centredLeft, 1, 0.8f);
    }

    // the hint, bottom centre
    g.setColour (skc::dim);
    g.setFont (grimoire::on() ? grimoire::italic (12.0f) : skc::sans (10.0f));
    g.drawFittedText ("Drag the plate: up and down for distance,\nsideways for prowl.",
                      juce::Rectangle<int> ((int) c.x - 170, getHeight() - 38, 340, 34), juce::Justification::centredBottom, 2, 0.8f);

    if (! haveView || proc.getEnvFrameCount() == 0)
        infoBox (g, { c.x - 130.0f, 26.0f, 260.0f, 22.0f }, "Feed it a growl, roar or screech");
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
void BeastCaption::paint (juce::Graphics& g)
{
    g.setColour (skc::brass);
    g.setFont ((grimoire::on() ? grimoire::display (sk::access::text (13.0f)) : skc::title (10.5f)).withExtraKerningFactor (0.18f));
    g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false);
}

void BeastGear::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const auto col = down ? skc::text : (over ? skc::text.withAlpha (0.9f) : skc::brass);
    g.setColour (col);
    for (int i = 0; i < 8; ++i)
    {
        const float a = (float) i / 8.0f * juce::MathConstants<float>::twoPi;
        g.drawLine (c.x + 6.0f * std::sin (a), c.y - 6.0f * std::cos (a), c.x + 9.0f * std::sin (a), c.y - 9.0f * std::cos (a), 2.4f);
    }
    g.drawEllipse (c.x - 6.0f, c.y - 6.0f, 12.0f, 12.0f, 1.6f);
    g.drawEllipse (c.x - 2.5f, c.y - 2.5f, 5.0f, 5.0f, 1.2f);
}

//==============================================================================
namespace
{
    using sk::ui::Knob;
    using sk::ui::Row;

    // One card's controls, laid out to fit under the picture: a dial, stacked rows, an optional note.
    class CardBody : public juce::Component
    {
    public:
        CardBody (sk::SkProcessorBase& p, int dialParam, std::vector<std::pair<int, juce::String>> rowsIn, const juce::String& noteText)
        {
            knob = std::make_unique<Knob> (p, dialParam, juce::String());
            addAndMakeVisible (*knob);
            for (auto& r : rowsIn)
            {
                rows.push_back (std::make_unique<Row> (p, r.first, r.second));
                rows.back()->setStacked (true);
                addAndMakeVisible (*rows.back());
            }
            if (noteText.isNotEmpty())
            {
                note = std::make_unique<sk::ui::Note> (noteText);
                addAndMakeVisible (*note);
            }
        }

        void resized() override
        {
            constexpr int knobH = 80, rowH = 30, adv = 33;
            knob->setBounds (0, 0, getWidth(), knobH);
            int y = knobH;
            for (auto& r : rows) { r->setBounds (0, y, getWidth(), rowH); y += adv; }
            if (note != nullptr) note->setBounds (0, y, getWidth(), juce::jmin (note->heightFor (getWidth()), getHeight() - y));
        }

    private:
        std::unique_ptr<Knob> knob;
        std::vector<std::unique_ptr<Row>> rows;
        std::unique_ptr<sk::ui::Note> note;
    };

    // The small pictures at the top of the cards (viewBox 150 x 46), reading a few parameters.
    void drawArt (int which, juce::Graphics& g, juce::Rectangle<float> box, sk::SkProcessorBase& p)
    {
        const float s = box.getHeight() / 46.0f;
        g.addTransform (juce::AffineTransform::scale (s).translated (box.getCentreX() - 75.0f * s, box.getY()));
        const bool acc = sk::access::on();   // the accessible look: solid 2 px strokes, nothing fainter than 3:1 (alpha 0.45 and up), echoes kept apart by weight
        const auto gold = skc::brass, dimGold = acc ? skc::line : skc::brass.withAlpha (0.45f);
        const float sw = acc ? 2.0f : 1.0f;
        auto A = [acc] (juce::Colour c, float a) { return acc ? c.withAlpha (0.45f + 0.55f * juce::jlimit (0.0f, 1.0f, a)) : c.withAlpha (a); };
        constexpr float halfPi = juce::MathConstants<float>::halfPi;

        // every parameter on the card moves something; all deterministic (a fixed hash, no random state)
        auto n01 = [&p] (int idx) { const auto& in = p.info (idx); return juce::jlimit (0.0f, 1.0f, (p.getParam (idx) - in.lo) / (in.hi - in.lo)); };
        auto hsh = [] (int i, float seed) { const float v = std::sin ((float) i * 12.9898f + seed) * 43758.5453f; return v - std::floor (v); };

        switch (which)
        {
            case 0:   // the pack: Pack Size = how many pairs of eyes, Size = how big, Throat = how tall, Variety = how unequal
            {
                const int n = juce::jlimit (1, 32, juce::roundToInt (p.getParam (pPack)));
                const float sz = 0.6f + 0.9f * n01 (pSize);
                const float tall = 1.0f + 0.9f * (n01 (pThroat) - 0.5f) * 2.0f * 0.5f;
                const float var = n01 (pVariety);
                const float crowd = n > 12 ? 0.75f : 1.0f;
                for (int i = 0; i < n; ++i)
                {
                    const float x = 10.0f + hsh (i, 1.0f) * 130.0f, y = 7.0f + hsh (i, 7.0f) * 32.0f;
                    const float k = sz * crowd * (1.0f + var * 0.8f * (hsh (i, 3.0f) * 2.0f - 1.0f));
                    const float rw = 1.8f * k, rh = rw * tall, gap = 4.0f * k;
                    g.setColour (A (skc::spark, 0.5f + 0.2f * (float) (i % 3)));
                    g.fillEllipse (x - gap - rw, y - rh, rw * 2.0f, rh * 2.0f);
                    g.fillEllipse (x + gap - rw, y - rh, rw * 2.0f, rh * 2.0f);
                }
                break;
            }
            case 1:   // jagged teeth: Hunger = sharper and more of them, Vibrato = the line wavers, Reaction = ragged, uneven
            {
                const float hu = n01 (pHunger), wob = n01 (pWobble), rag = n01 (pReaction);
                const float amp = 4.0f + 7.0f * hu;
                const int segs = 8 + juce::roundToInt (8.0f * hu);
                const float dx = 120.0f / (float) segs;
                juce::Path z;
                for (int i = 0; i <= segs; ++i)
                {
                    const float jx = (i == 0 || i == segs) ? 0.0f : (hsh (i, 2.0f) - 0.5f) * dx * 0.8f * rag;
                    const float a = amp * (1.0f - 0.6f * rag * hsh (i, 5.0f));
                    const float x = 10.0f + dx * (float) i + jx;
                    const float y = 26.0f + ((i % 2) ? a : -a) + 3.0f * wob * std::sin ((float) i * 0.9f + 0.5f);
                    if (i == 0) z.startNewSubPath (x, y); else z.lineTo (x, y);
                }
                g.setColour (dimGold);
                g.drawLine (10.0f, 30.0f, 130.0f, 30.0f, sw);
                g.setColour (gold);
                g.strokePath (z, juce::PathStrokeType (acc ? 2.2f : 1.4f, juce::PathStrokeType::mitered));
                break;
            }
            case 2:   // the orbit: Distance = ring size, Depth = dots scatter inward, Prowl = turn and trailing arcs,
            {         // Follow = the tightening ring, Move Time = ghosts lagging behind the leader
                const float f = 0.5f + 0.5f * std::sqrt (juce::jlimit (0.0f, 1.0f, (p.getParam (pDistance) - 1.0f) / 119.0f));
                const float dep = n01 (pDepth), pr = n01 (pProwl), fo = n01 (pFollow), gl = n01 (pGlide);
                g.setColour (dimGold);
                g.drawEllipse (75.0f - 58.0f, 25.0f - 17.5f, 116.0f, 35.0f, sw);
                g.drawEllipse (75.0f - 30.0f, 25.0f - 10.0f, 60.0f, 20.0f, sw);
                const float rf = f * (1.0f - 0.45f * fo);
                g.setColour (A (skc::rust, 0.15f + 0.6f * fo));
                g.drawEllipse (75.0f - 58.0f * rf, 25.0f - 17.5f * rf, 116.0f * rf, 35.0f * rf, sw);
                g.setColour (skc::text);
                g.fillEllipse (72.0f, 22.0f, 6.0f, 6.0f);
                const float ph = pr * 0.6f;
                auto at = [&] (int k, float a) { const float r = f * (1.0f - 0.35f * dep * hsh (k, 9.0f));
                                                 return juce::Point<float> (75.0f + 58.0f * r * std::cos (a), 25.0f + 17.5f * r * std::sin (a)); };
                for (int k = 0; k < 6; ++k)
                {
                    const float a = (float) k / 6.0f * juce::MathConstants<float>::twoPi + ph;
                    const auto d = at (k, a);
                    if (pr > 0.03f)
                    {
                        juce::Path tr;
                        for (int j = 0; j <= 4; ++j)
                        {
                            const auto q = at (k, a - pr * 0.8f * (float) j / 4.0f);
                            if (j == 0) tr.startNewSubPath (q); else tr.lineTo (q);
                        }
                        g.setColour (A (skc::rust, 0.45f));
                        g.strokePath (tr, juce::PathStrokeType (sw));
                    }
                    g.setColour (skc::rust);
                    g.fillEllipse (d.x - 2.4f, d.y - 2.4f, 4.8f, 4.8f);
                }
                for (int j = 1; j <= 3; ++j)   // ghosts of the leader, further back with a longer Move Time
                {
                    const auto q = at (0, ph - gl * 0.5f * (float) j);
                    g.setColour (A (skc::dim, 0.55f - 0.15f * (float) j));
                    g.fillEllipse (q.x - 2.0f, q.y - 2.0f, 4.0f, 4.0f);
                }
                break;
            }
            case 3:   // arches: Decay = how big the room, Reverb = how many echoes and how strong, Air Damping = how fast they fade and dull
            {
                const float rv = n01 (pReverb), dn = std::sqrt (n01 (pDecay)), air = n01 (pAir);
                auto arch = [&] (float cx, float baseY, float topY, float rx, float ry, juce::Colour col)
                {
                    juce::Path a;
                    a.startNewSubPath (cx - rx, baseY);
                    a.lineTo (cx - rx, topY);
                    a.addCentredArc (cx, topY, rx, ry, 0.0f, -halfPi, halfPi, false);
                    a.lineTo (cx + rx, baseY);
                    g.setColour (col);
                    g.strokePath (a, juce::PathStrokeType (acc ? 2.0f : 1.0f));
                };
                const float rx = 11.0f + 11.0f * dn, leg = 14.0f + 6.0f * dn;
                arch (40.0f, 44.0f, 44.0f - leg, rx, rx, A (gold, 1.0f - 0.45f * air));
                arch (40.0f, 44.0f, 44.0f - leg + 4.0f, rx * 0.45f, rx * 0.55f, dimGold);
                const int echoes = 2 + juce::roundToInt (2.0f * dn);
                for (int i = 0; i < echoes; ++i)
                {
                    const float er = (8.0f + 4.5f * (float) i) * (0.7f + 0.3f * dn);
                    const float al = (0.12f + 0.7f * rv) * juce::jmax (0.0f, 1.0f - (0.12f + 0.25f * air) * (float) i * (float) i * 0.5f - 0.08f * (float) i);
                    arch (108.0f, 44.0f, 44.0f - 10.0f, er, er, A (skc::brass, juce::jlimit (0.0f, 1.0f, al)));
                }
                break;
            }
            default:  // the wolf and the moon: Level = moon size, Width = how far the howl fans, Dry = how solid the wolf,
            {         // Ceiling = a lid that clips the howl and the moon
                const float lv = n01 (pLevel), wd = n01 (pWidth), dry = n01 (pDry), cl = n01 (pCeiling);
                const float ceilY = 1.0f + 10.0f * (1.0f - cl);
                const float mr = 5.0f + 5.0f * lv;
                if (cl < 0.995f)
                {
                    g.setColour (A (skc::rust, 0.55f));
                    const float dashes[] = { 3.0f, 3.0f };
                    g.drawDashedLine (juce::Line<float> (58.0f, ceilY, 146.0f, ceilY), dashes, 2, sw);
                }
                {
                    juce::Graphics::ScopedSaveState ss (g);
                    g.reduceClipRegion (juce::Rectangle<int> (0, juce::roundToInt (ceilY), 150, 46));
                    g.setColour (A (gold, 0.4f + 0.6f * lv));
                    g.drawEllipse (104.0f - mr, 16.0f - mr, mr * 2.0f, mr * 2.0f, sw);
                    const float sx = 0.35f + 0.65f * wd, hy = 0.6f + 0.4f * wd;
                    const auto howl = juce::AffineTransform::scale (sx, hy, 62.0f, 20.0f);
                    juce::Path h1, h2;
                    h1.startNewSubPath (66, 14); h1.quadraticTo (74, 10, 80, 16);
                    h2.startNewSubPath (68, 8);  h2.quadraticTo (82, 0, 94, 10);
                    g.setColour (A (skc::spark, 1.0f - 0.5f * dry));
                    g.strokePath (h1, juce::PathStrokeType (sw), howl);
                    g.setColour (A (skc::spark, 0.6f * (1.0f - 0.5f * dry)));
                    g.strokePath (h2, juce::PathStrokeType (sw), howl);
                }
                juce::Path w;
                w.startNewSubPath (30, 44); w.lineTo (36, 22); w.lineTo (46, 14); w.lineTo (58, 18); w.lineTo (56, 26);
                w.lineTo (62, 30); w.lineTo (56, 34); w.lineTo (58, 44); w.closeSubPath();
                g.setColour (acc ? skc::bg : skc::bg.darker (0.4f));
                g.fillPath (w);
                g.setColour (A (gold, 0.35f + 0.65f * dry));
                g.strokePath (w, juce::PathStrokeType (sw + dry));
                break;
            }
        }
    }

    // The gear's pop-up: the listening and rendering settings, and the creature personalities.
    class SettingsPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit SettingsPanel (sk::SkProcessorBase& p) : proc (p)
        {
            headphones = std::make_unique<sk::ui::ToggleRow> (p, p.headphonesParam(), "Headphones (Binaural)");
            lfe = std::make_unique<Row> (p, p.lfeParam(), "LFE Send");
            lock = std::make_unique<sk::ui::ToggleRow> (p, p.lockParam(), "Lock Randomness (repeatable)");
            reroll = std::make_unique<sk::ui::TextButton> ("REROLL CREATURES");
            reroll->onClick = [this] { proc.reroll(); };
            reroll->setTooltip ("Draw new personalities for the creatures.");
            int y = 30;
            for (juce::Component* c : { (juce::Component*) headphones.get(), (juce::Component*) lfe.get(), (juce::Component*) lock.get() })
            {
                c->setBounds (14, y, 272, 22);
                addAndMakeVisible (*c);
                y += 26;
            }
            reroll->setBounds (14, y + 6, 272, 28);
            addAndMakeVisible (*reroll);

            // the pack's extra behaviours (all off by default)
            extrasY = y + 6 + 28 + 14;
            answer = std::make_unique<Row> (p, pAnswer, "Answer Each Other");
            charge = std::make_unique<Row> (p, pCharge, "Charge / Flee");
            flyTime = std::make_unique<Row> (p, pFlyTime, "Fly-by Time");
            flyPath = std::make_unique<sk::ui::ChoiceGrid> (p, pFlyPath, 3);
            chargeNow = std::make_unique<sk::ui::TextButton> ("CHARGE NOW");
            chargeNow->onClick = [this] { proc.sendCommand (cmdRush); };
            chargeNow->setTooltip ("Send the pack rushing at you now (away, if Charge / Flee is below 0). Automate the Charge Cue switch to do it on cue.");
            flyNow = std::make_unique<sk::ui::TextButton> ("FLY-BY NOW");
            flyNow->onClick = [this] { proc.sendCommand (cmdFly); };
            flyNow->setTooltip ("Send the pack running past you now. Automate the Fly-by switch to do it on cue.");
            int y2 = extrasY + 24;
            for (juce::Component* c : { (juce::Component*) answer.get(), (juce::Component*) charge.get(), (juce::Component*) flyTime.get() })
            {
                c->setBounds (14, y2, 272, 22);
                addAndMakeVisible (*c);
                y2 += 26;
            }
            flyPath->setBounds (14, y2, 272, 26);
            addAndMakeVisible (*flyPath);
            y2 += 26 + 8;
            chargeNow->setBounds (14, y2, 132, 28);
            flyNow->setBounds (154, y2, 132, 28);
            addAndMakeVisible (*chargeNow);
            addAndMakeVisible (*flyNow);
            setSize (300, y2 + 28 + 14);
            update();
            sk::motion::decorateSliders (*this);
            startTimerHz (5);
        }
        ~SettingsPanel() override { stopTimer(); }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::panel);
            g.setColour (skc::brass);
            g.setFont ((grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.15f));
            g.drawText ("LISTENING & RENDERING", 14, 8, 272, 16, juce::Justification::centredLeft, false);
            g.drawText ("PACK BEHAVIOUR (OFF BY DEFAULT)", 14, extrasY, 272, 16, juce::Justification::centredLeft, false);
        }

    private:
        void timerCallback() override { update(); }
        void update()
        {
            const bool surround = proc.getOutputMode() >= 2;
            lfe->setDimmed (! surround, "5.1 / 7.1 only");
            headphones->setAlpha (surround ? 0.4f : 1.0f);
            headphones->setInterceptsMouseClicks (! surround, ! surround);
        }

        sk::SkProcessorBase& proc;
        std::unique_ptr<sk::ui::ToggleRow> headphones, lock;
        std::unique_ptr<Row> lfe;
        std::unique_ptr<sk::ui::TextButton> reroll, chargeNow, flyNow;
        std::unique_ptr<Row> answer, charge, flyTime;
        std::unique_ptr<sk::ui::ChoiceGrid> flyPath;
        int extrasY = 150;
    };
}

//==============================================================================
BeastiaryEditor::BeastiaryEditor (BeastiaryProcessor& p)
    : Editor (p, { "Beast", "iary", "a pack circling you",
                   "BEASTIARY", "CREATURE PACK SUMMONER", { "PACK" }, sk::ui::Emblem::claw, 3, "BOOK I", 1, 5 }),
      map (p)
{
    setMap (map);

    // the plate: Formation on the left, Harmony on the right, the gear in the corner (plate coordinates)
    auto list = [this] (int param, int cols, juce::Rectangle<int> r)
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, param, cols);
        cg->setListStyle (true);
        plate (std::move (cg), r);
    };
    plate (std::make_unique<BeastCaption> ("FORMATION"), { 20, 14, 200, 18 });
    list (pFormation, 2, { 20, 38, 200, 99 });
    plate (std::make_unique<BeastCaption> ("HARMONY"), { 636, 14, 140, 18 });
    list (pHarmony, 1, { 636, 38, 200, 150 });
    gear = plate (std::make_unique<BeastGear>(), { 812, 6, 24, 24 });
    gear->onClick = [this] { openSettings(); };

    auto art = [this] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, which] (juce::Graphics& g, juce::Rectangle<float> box)
                                                                               { drawArt (which, g, box, proc); });
    };
    auto body = [this] (int dialParam, std::vector<std::pair<int, juce::String>> rows, const juce::String& noteText)
    {
        custom (0, std::make_unique<CardBody> (proc, dialParam, std::move(rows), noteText), 181);   // 78 + 181 + 4 < 308 - 46
    };

    wideCard (0, "THE PACK", "how many, how big", art (0));
    body (pPack, { { pSize, {} }, { pThroat, {} }, { pVariety, "Variety" } }, {});

    wideCard (0, "THE HUNGER", "how it sounds", art (1));
    body (pHunger, { { pWobble, {} }, { pReaction, "Reaction" } }, "Snarl, grit and bite.");

    wideCard (0, "THE HUNT", "where it stands", art (2));
    row (0, pDistance);
    row (0, pDepth);
    row (0, pProwl);
    row (0, pFollow);
    row (0, pGlide);

    wideCard (0, "THE DEN", "what it rings in", art (3));
    body (pReverb, { { pDecay, "Decay" }, { pAir, {} } }, "Distance sets level and air.");

    wideCard (0, "THE HOWL", "what leaves", art (4));
    body (pLevel, { { pWidth, {} }, { pDry, {} }, { pCeiling, {} } }, {});

    enableAccess();   // the Aa key: the Accessible look (SkAccess.h)
    finish();   // (no card effects in Beastiary since 1.30.0)
}

void BeastiaryEditor::openSettings()
{
    juce::CallOutBox::launchAsynchronously (withFxSwitch (std::make_unique<SettingsPanel> (proc)), getLocalArea (gear, gear->getLocalBounds()), this);
}

void BeastiaryEditor::tick()
{
    // the card pictures follow a few parameters
    const std::array<float, 5> now { proc.getParam (pPack), proc.getParam (pHunger), proc.getParam (pDistance), proc.getParam (pProwl), proc.getParam (pReverb) };
    bool changed = false;
    for (size_t i = 0; i < now.size(); ++i) if (now[i] != lastArt[i]) { lastArt[i] = now[i]; changed = true; }
    if (changed) repaint (20, kPosterY + 26, 860, 46);
}

void BeastiaryEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("SIZE");      values.add (fmt (pSize));
    labels.add ("HUNGER");    values.add (fmt (pHunger));
    labels.add ("CEILING");   values.add (fmt (pCeiling));
    rightLabel = "THE PACK";
    rightValue = juce::String ((int) std::round (proc.getParam (pPack))) + " " + fmt (pFormation).toLowerCase();
}
