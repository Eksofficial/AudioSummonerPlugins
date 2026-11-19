#include "LiturgyEditor.h"
#include <algorithm>
#include <cmath>

using namespace ltg;

namespace
{
    constexpr float kPi = juce::MathConstants<float>::pi;
    constexpr float kTwoPi = juce::MathConstants<float>::twoPi;

    void liturgyPalette()
    {
        // Classic: dark ink, cold steel, old gold gears and ember
        skc::classic() = { juce::Colour (0xff0b1013), juce::Colour (0xff121a1f), juce::Colour (0xff0e161b), juce::Colour (0xff263640),
                           juce::Colour (0xff35495a), juce::Colour (0xffdcecf2), juce::Colour (0xff86a0ad), juce::Colour (0xff5fc7c0),
                           juce::Colour (0xffc9a46a), juce::Colour (0xffd9622e), juce::Colour (0xff1f3a40), juce::Colour (0xffe8fbff),
                           juce::Colour (0xffff8a4a), juce::Colour (0xff121a1f), juce::Colour (0xff1f4a4c) };
        // Grimoire: a cold steel-teal / verdigris (ember belongs to Warband), old gold as the second colour
        skc::grimoireAccent() = { juce::Colour (0xff4fa99a), juce::Colour (0xff7fd1bf), juce::Colour (0xffc9a46a), juce::Colour (0xff0d2a2a) };
    }

    juce::Colour gold()  { return skc::steel; }   // old gold in both styles (second colour / classic steel slot)
    juce::Colour ember() { return grimoire::on() ? grimoire::col::ember : skc::rust; }

    juce::Point<float> polar (juce::Point<float> c, float r, float a) { return { c.x + std::sin (a) * r, c.y - std::cos (a) * r }; }

    // a toothed wheel
    juce::Path gearPath (juce::Point<float> c, float rIn, float rOut, int teeth, float ang)
    {
        juce::Path p;
        const float w = kTwoPi / (float) teeth;
        for (int k = 0; k < teeth; ++k)
        {
            const float a0 = ang + (float) k * w;
            const auto q0 = polar (c, rIn, a0), q1 = polar (c, rOut, a0 + 0.18f * w);
            const auto q2 = polar (c, rOut, a0 + 0.5f * w), q3 = polar (c, rIn, a0 + 0.68f * w);
            if (k == 0) p.startNewSubPath (q0); else p.lineTo (q0);
            p.lineTo (q1);
            p.lineTo (q2);
            p.lineTo (q3);
        }
        p.closeSubPath();
        return p;
    }

    // 1.9 page 2: the sigil's geometry (map coordinates when blown up)
    constexpr float kR0 = 44.0f, kR1 = 156.0f, kGapDeg = 3.2f;

    struct SectorDef { const char* name; std::vector<int> params; };
    const std::vector<SectorDef>& sectorDefs()
    {
        static const std::vector<SectorDef> s =
        {
            { "THE VOICE", { pSource, pLead, pRobot, pShift, pFormant, pDepth } },
            { "THE KEY",   { pIntone, pOctave } },
            { "THE CHOIR", { pVocoder, pCant, pCadence, pGate, pChoir, pDetune, pUnison, pSpread } },
            { "THE RUIN",  { pMetal, pCrush, pMight, pTone, pGlitch, pGlitchRate, pGlitchChance } },
            { "THE VAULT", { pChamber, pPreDelay, pMix, pOutput, pCeiling } },
        };
        return s;
    }
    const char* const kGlitchNames[5] = { "STUTTER", "FREEZE", "SKIP", "BIT BURST", "DROPOUT" };

    const char* stateWord (float a)
    {
        return a < 0.2f ? "human" : (a < 0.6f ? "stirring" : (a < 0.9f ? "awake" : "machine"));
    }
}

juce::AudioProcessorEditor* LiturgyTraits::createEditor (sk::SkProcessorBase& p)
{
    liturgyPalette();
    return sk::ui::makeEditor<LiturgyEditor> (static_cast<LiturgyProcessor&> (p));
}

//==============================================================================
LiturgyMap::LiturgyMap (LiturgyProcessor& p) : MapBase (p), typed (p)
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    enableExpand();   // 1.9: the button in the corner opens page 2 (THE SIGIL)

    // the beads: every continuous parameter, grouped in five sectors round the circle
    int n = 0;
    for (const auto& sd : sectorDefs()) n += (int) sd.params.size();
    beadStep = (360.0f - kGapDeg * (float) sectorDefs().size()) / (float) n;
    float a = kGapDeg * 0.5f;
    int si = 0;
    for (const auto& sd : sectorDefs())
    {
        for (int prm : sd.params) { beads.push_back ({ prm, a + beadStep * 0.5f, si }); a += beadStep; }
        a += kGapDeg;
        ++si;
    }

    tgDelta   = std::make_unique<sk::ui::ToggleRow> (p, pDelta, "Delta Solo: hear only what is changed");
    tgPhones  = std::make_unique<sk::ui::ToggleRow> (p, p.headphonesParam(), "Headphones (binaural)");
    rowLfe    = std::make_unique<sk::ui::Row> (p, p.lfeParam(), "LFE Send");
    tgLock    = std::make_unique<sk::ui::ToggleRow> (p, p.lockParam(), "Lock Randomness (a bounce repeats)");
    rowSpread = std::make_unique<sk::ui::Row> (p, pSpread, "Choir Spread");
    rowPre    = std::make_unique<sk::ui::Row> (p, pPreDelay, "Vault Pre-delay");
    rowTone   = std::make_unique<sk::ui::Row> (p, pTone, "Machine Tone");
    for (int t = 0; t < 5; ++t) typeChips[(size_t) t] = std::make_unique<LiturgyChip> (p, pGtStutter + t, kGlitchNames[t]);
    for (juce::Component* c : { (juce::Component*) tgDelta.get(), (juce::Component*) tgPhones.get(), (juce::Component*) rowLfe.get(), (juce::Component*) tgLock.get(),
                                (juce::Component*) rowSpread.get(), (juce::Component*) rowPre.get(), (juce::Component*) rowTone.get() })
        addChildComponent (*c);
    for (auto& c : typeChips) addChildComponent (*c);
}

juce::Rectangle<int> LiturgyMap::expandSpot() const
{
    // the plate has the gear in its right corner, so the button stands left of it; blown up it takes the corner
    return expanded ? juce::Rectangle<int> (getWidth() - 30, 6, 22, 22) : juce::Rectangle<int> (getWidth() - 58, 6, 22, 22);
}

void LiturgyMap::resized()
{
    MapBase::resized();
    layoutPage2();
}

juce::Point<float> LiturgyMap::centre() const { return { getWidth() * 0.5f, getHeight() * 0.5f }; }

void LiturgyMap::tick()
{
    if (typed.copyView (view)) haveView = true;
    const float dt = 1.0f / 30.0f;
    const float inLevel = haveView ? view.in : inNow;
    inSm += (inLevel - inSm) * 0.3f;
    cantSm += (view.cant - cantSm) * 0.35f;
    choirSm += (view.choir - choirSm) * 0.2f;
    awakeSm += ((haveView ? view.awaken : param (pAwakening) * 0.01f) - awakeSm) * 0.2f;
    glitchSm += (view.glitch - glitchSm) * 0.5f;
    for (int i = 0; i < kCogs; ++i)
        bandSm[(size_t) i] += (view.band[(size_t) i] - bandSm[(size_t) i]) * 0.35f;

    // speed follows the voice; the ring wheels counter-turn
    const float speed = 0.12f + 2.2f * inSm * (0.3f + awakeSm);
    angle[0] += dt * speed * 0.45f;
    for (int i = 1; i < 5; ++i)
        angle[(size_t) i] += dt * speed * ((i & 1) ? -1.0f : 1.0f) * (0.9f + 0.25f * (float) (i % 2));
    ringSpin += dt * (0.03f + 0.15f * inSm);

    if (view.syllables != lastSyl) { lastSyl = view.syllables; pulse = 1.0f; }
    pulse *= 0.82f;
    if (view.glitchCount != lastGlitch)
    {
        if (view.glitchCount < lastGlitch) { typeCount.fill (0); typeHot.fill (0.0f); }   // the engine was reset
        else if (juce::isPositiveAndBelow (view.glitchType, 5)) { ++typeCount[(size_t) view.glitchType]; typeHot[(size_t) view.glitchType] = 1.0f; }
        lastGlitch = view.glitchCount;
        tear = 1.0f;
    }
    tear *= 0.9f;
    for (auto& h : typeHot) h *= 0.93f;

    if (expanded)
    {
        const int surround = proc.getOutputMode() >= 2 ? 1 : 0;   // LFE Send needs 5.1 / 7.1, headphones need stereo
        if (surround != lastSurround)
        {
            lastSurround = surround;
            rowLfe->setDimmed (surround == 0, "5.1 / 7.1 only");
            tgPhones->setAlpha (surround != 0 ? 0.4f : 1.0f);
            tgPhones->setInterceptsMouseClicks (surround == 0, surround == 0);
        }
    }
}

void LiturgyMap::paint (juce::Graphics& g)
{
    if (expanded) { paintPage2 (g); return; }
    beginClip (g);
    grid (g);

    // the plate is 860 x 212: the gears stand on an ellipse in the middle (the lists stand at the sides)
    const juce::Point<float> c { getWidth() * 0.5f, 94.0f };
    const float rx = 160.0f, ry = 66.0f;
    const float t = (float) time;
    const float bigOut = 40.0f, bigIn = 34.0f;
    const float smallOut = 25.0f, smallIn = 20.0f;
    const auto accent = skc::brass;
    const auto gld = gold();
    const auto emb = ember();
    auto E = [&] (float f, float a) { return juce::Point<float> (c.x + f * rx * std::sin (a), c.y - f * ry * std::cos (a)); };

    // the choir: a quiet halo behind everything
    glow (g, c, ry * 1.5f, accent, 0.05f + 0.22f * choirSm + 0.06f * inSm);

    // the ring: dashed track, 48 ticks turning slowly
    {
        juce::Path e, dashed;
        e.addEllipse (c.x - rx, c.y - ry, rx * 2.0f, ry * 2.0f);
        const float dashes[] = { 4.0f, 5.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, e, dashes, 2);
        g.setColour (accent.withAlpha (0.28f));
        g.fillPath (dashed);
    }
    for (int i = 0; i < 48; ++i)
    {
        const float a = ringSpin + (float) i * kTwoPi / 48.0f;
        const float f1 = 1.0f + ((i % 4 == 0) ? 0.1f : 0.05f);
        g.setColour (accent.withAlpha ((i % 4 == 0) ? 0.5f : 0.22f));
        g.drawLine (E (1.0f, a).x, E (1.0f, a).y, E (f1, a).x, E (f1, a).y, 1.0f);
    }

    // glitch: slices torn sideways across the ring
    const float jitter = tear > 0.05f ? std::sin (t * 90.0f) * 5.0f * tear : 0.0f;
    if (tear > 0.08f)
        for (int k = 0; k < 6; ++k)
        {
            const float y = c.y - ry + std::fmod ((float) k * 61.0f + t * 233.0f, ry * 2.0f);
            const float off = std::sin (t * 71.0f + (float) k * 5.1f) * 26.0f * tear;
            g.setColour (skc::spark.withAlpha (0.28f * tear));
            g.fillRect (c.x - rx * 0.8f + off, y, rx * 1.6f, 1.6f);
        }

    // the twelve vocoder bands: bars between the great gear and the ring
    for (int i = 0; i < kCogs; ++i)
    {
        const float a = (float) i * kTwoPi / (float) kCogs + kTwoPi / 24.0f + ringSpin * 0.5f;
        const float e = juce::jlimit (0.0f, 1.0f, bandSm[(size_t) i]);
        const float rd = std::hypot (rx * std::sin (a), ry * std::cos (a));
        const float f0 = (bigOut + 7.0f) / rd;
        const float f1 = f0 + juce::jmax (4.0f / rd, (0.93f - f0) * e);
        const auto p0 = E (f0, a), p1 = E (f1, a);
        g.setColour (accent.withAlpha (0.12f + 0.2f * e));
        g.drawLine (p0.x, p0.y, p1.x, p1.y, 4.0f);
        g.setColour (juce::Colour (skc::line).interpolatedWith (skc::spark, 0.2f + 0.8f * e).withAlpha (0.4f + 0.6f * e));
        g.drawLine (p0.x, p0.y, p1.x, p1.y, 1.5f);
    }

    // four small gears on the ring (the diagonals)
    for (int i = 1; i < 5; ++i)
    {
        const float az = kPi * 0.25f + (float) (i - 1) * kPi * 0.5f;
        auto p = E (1.0f, az);
        p.x += jitter * (float) ((i % 3) - 1);
        const int teeth = (i & 1) ? 9 : 11;
        const float hot = juce::jlimit (0.0f, 1.0f, pulse * cantSm * 1.5f + 0.5f * inSm);
        glow (g, p, smallOut * 1.9f, hot > 0.4f ? emb : accent, 0.04f + 0.3f * hot);
        const auto gp = gearPath (p, smallIn, smallOut, teeth, angle[(size_t) i]);
        g.setColour (skc::panel);
        g.fillPath (gp);
        g.setColour (gld.interpolatedWith (emb, juce::jlimit (0.0f, 1.0f, pulse * cantSm * 2.0f)).withAlpha (0.55f + 0.45f * hot));
        g.strokePath (gp, juce::PathStrokeType (1.3f));
        g.setColour (gld.withAlpha (0.55f));
        for (int s = 0; s < 3; ++s)
        {
            const float a = angle[(size_t) i] + (float) s * kTwoPi / 3.0f;
            const auto q = polar (p, smallIn - 3.0f, a);
            g.drawLine (p.x, p.y, q.x, q.y, 1.1f);
        }
        g.drawEllipse (p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f, 1.0f);
        g.setColour (emb.withAlpha (0.35f + 0.65f * hot));
        g.fillEllipse (p.x - 2.5f, p.y - 2.5f, 5.0f, 5.0f);
    }

    // the great gear, with Awakening written in it
    {
        glow (g, c, bigOut * 1.8f, accent, 0.06f + 0.3f * inSm + 0.2f * pulse * cantSm);
        const auto gp = gearPath (c, bigIn, bigOut, 18, angle[0]);
        g.setColour (skc::bg);
        g.fillPath (gp);
        g.setColour (gld);
        g.strokePath (gp, juce::PathStrokeType (1.6f));
        // an Awakening arc inside the rim, ember where the machine has taken over
        juce::Path track, fill;
        const float r0 = bigIn - 6.0f, a0 = -kPi * 0.75f, a1 = kPi * 0.75f;
        track.addCentredArc (c.x, c.y, r0, r0, 0.0f, a0, a1, true);
        g.setColour (skc::line);
        g.strokePath (track, juce::PathStrokeType (2.5f));
        fill.addCentredArc (c.x, c.y, r0, r0, 0.0f, a0, a0 + (a1 - a0) * juce::jlimit (0.0f, 1.0f, awakeSm), true);
        g.setColour (gld.interpolatedWith (emb, awakeSm));
        g.strokePath (fill, juce::PathStrokeType (2.5f));

        const int awake = juce::roundToInt (param (pAwakening));
        g.setColour (skc::dim);
        g.setFont (skc::sans (8.0f, true).withExtraKerningFactor (0.2f));
        g.drawText ("AWAKE", juce::Rectangle<float> (c.x - 30.0f, c.y - 21.0f, 60.0f, 10.0f), juce::Justification::centred, false);
        g.setColour (skc::spark);
        g.setFont (grimoire::on() ? grimoire::display (26.0f) : skc::title (22.0f));
        g.drawText (juce::String (awake), juce::Rectangle<float> (c.x - 30.0f, c.y - 12.0f, 60.0f, 26.0f), juce::Justification::centred, false);
        g.setColour (gld);
        g.setFont (grimoire::on() ? grimoire::italic (11.0f) : skc::sans (9.0f));
        g.drawText (stateWord (param (pAwakening) * 0.01f), juce::Rectangle<float> (c.x - 30.0f, c.y + 14.0f, 60.0f, 12.0f), juce::Justification::centred, false);
    }

    if (! haveView || proc.getEnvFrameCount() == 0)
        infoBox (g, { c.x - 130.0f, 3.0f, 260.0f, 20.0f }, "Speak into it: the gears turn with your voice");
    else
        infoBox (g, { c.x - 101.0f, 3.0f, 202.0f, 20.0f }, "Drag: up/down turns Awakening");

    endClip (g);
}

void LiturgyMap::mouseDown (const juce::MouseEvent& e)
{
    dragStart = e.position;
    if (expanded)
    {
        const float r = e.position.getDistanceFrom (sigilCentre());
        if (r < kR0) { dragBead = -2; dragBegin (pAwakening, -1); return; }   // the middle gear: Awakening, by dragging up and down
        const int b = beadAt (e.position);
        if (b < 0) return;
        dragBead = b;
        dragBegin (beads[(size_t) b].param, -1);
        setBeadFromRadius (b, r);
        return;
    }
    dragBegin (pAwakening, -1);
}

void LiturgyMap::mouseDrag (const juce::MouseEvent& e)
{
    if (expanded)
    {
        if (dragBead == -2) dragSet (pAwakening, dragV0 + (dragStart.y - e.position.y) / 2.2f);
        else if (dragBead >= 0) setBeadFromRadius (dragBead, e.position.getDistanceFrom (sigilCentre()));
        return;
    }
    dragSet (pAwakening, dragV0 + (dragStart.y - e.position.y) / 2.2f);
}

void LiturgyMap::mouseUp (const juce::MouseEvent&)
{
    if (expanded && dragBead == -1) return;
    dragEnd();
    dragBead = -1;
}

void LiturgyMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (expanded)
    {
        if (e.position.getDistanceFrom (sigilCentre()) < kR0) { resetParams ({ pAwakening }); return; }
        const int b = beadAt (e.position);
        if (b >= 0) resetParams ({ beads[(size_t) b].param });
        return;
    }
    resetParams ({ pAwakening });
}

void LiturgyMap::mouseMove (const juce::MouseEvent& e)
{
    if (! expanded) return;
    const int b = beadAt (e.position);
    if (b != hoverBead) { hoverBead = b; repaint(); }
}

void LiturgyMap::mouseExit (const juce::MouseEvent&) { if (hoverBead != -1) { hoverBead = -1; repaint(); } }

void LiturgyMap::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (expanded && e.position.getDistanceFrom (sigilCentre()) >= kR0) return;   // on page 2 only the middle gear takes the wheel
    dragBegin (pAwakening, -1);
    dragSet (pAwakening, param (pAwakening) + w.deltaY * 25.0f);
    dragEnd();
}

//==============================================================================
// 1.9 page 2: THE SIGIL
juce::Point<float> LiturgyMap::sigilCentre() const
{
    return { 272.0f, 28.0f + ((float) getHeight() - 28.0f - 62.0f) * 0.5f };
}

float LiturgyMap::beadNorm (int param) const
{
    if (auto* p = proc.state->getParameter (proc.info (param).id)) return p->getValue();
    return 0.0f;
}

int LiturgyMap::beadAt (juce::Point<float> p) const
{
    const auto d = p - sigilCentre();
    const float r = d.getDistanceFromOrigin();
    if (r < kR0 - 2.0f || r > kR1 + 16.0f) return -1;
    float a = std::atan2 (d.x, -d.y) * 180.0f / kPi;
    if (a < 0.0f) a += 360.0f;
    int best = -1;
    float bd = 1.0e9f;
    for (size_t i = 0; i < beads.size(); ++i)
    {
        const float da = std::abs (std::fmod (a - beads[i].angle + 540.0f, 360.0f) - 180.0f);
        if (da < bd) { bd = da; best = (int) i; }
    }
    return bd <= beadStep * 0.6f ? best : -1;
}

void LiturgyMap::setBeadFromRadius (int bead, float radius)
{
    const float norm = juce::jlimit (0.0f, 1.0f, (radius - kR0) / (kR1 - kR0));
    const int idx = beads[(size_t) bead].param;
    if (auto* p = proc.state->getParameter (proc.info (idx).id))
        dragSet (idx, p->convertFrom0to1 (norm));   // (convertFrom0to1 keeps a skewed range right)
}

void LiturgyMap::layoutPage2()
{
    const int px = 540, pw = juce::jmax (100, getWidth() - px - 10), H = getHeight();
    rFlow   = { px, 30, pw, 160 };
    rTears  = { px, 194, pw, 70 };
    rRites  = { px, 268, pw, 126 };
    rFinish = { px, 400, pw, juce::jmax (100, H - 400 - 8) };
    const bool on = expanded;
    auto place = [on] (juce::Component& c, juce::Rectangle<int> r) { c.setBounds (r); c.setVisible (on); };
    {
        const int x = rRites.getX() + 12, w = rRites.getWidth() - 24, y = rRites.getY() + 26;
        place (*tgDelta, { x, y, w, 22 });
        place (*tgPhones, { x, y + 24, w, 22 });
        place (*rowLfe, { x, y + 48, w, 22 });
        place (*tgLock, { x, y + 72, w, 22 });
    }
    {
        const int x = rFinish.getX() + 12, w = rFinish.getWidth() - 24, y = rFinish.getY() + 26;
        place (*rowSpread, { x, y, w, 22 });
        place (*rowPre, { x, y + 24, w, 22 });
        place (*rowTone, { x, y + 48, w, 22 });
        const int cw = (w - 4 * 4) / 5;
        for (int t = 0; t < 5; ++t) place (*typeChips[(size_t) t], { x + t * (cw + 4), y + 86, cw, 22 });
    }
}

void LiturgyMap::paintPage2 (juce::Graphics& g)
{
    beginClip (g);
    grid (g);

    const auto c = sigilCentre();
    const auto accent = skc::brass, hi = skc::spark, gld = gold(), emb = ember();
    const auto capFont = (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.18f);

    g.setColour (accent);
    g.setFont (capFont);
    g.drawText ("THE SIGIL", 18, 6, 120, 18, juce::Justification::centredLeft, false);
    g.setColour (skc::dim);
    g.setFont (grimoire::on() ? grimoire::italic (11.0f) : skc::sans (9.5f));
    g.drawText ("drag a bead along its spoke, double-click resets, glow is live", 120, 6, 400, 18, juce::Justification::centredLeft, false);

    // the guide rings (quarters) and the ticks on the rim
    for (int k = 1; k <= 4; ++k)
    {
        const float r = kR0 + (kR1 - kR0) * (float) k * 0.25f;
        juce::Path e;
        e.addEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        if (k == 4) { g.setColour (skc::line); g.strokePath (e, juce::PathStrokeType (1.2f)); }
        else
        {
            juce::Path dashed;
            const float dashes[] = { 2.0f, 5.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, e, dashes, 2);
            g.setColour (skc::line.withAlpha (0.8f));
            g.fillPath (dashed);
        }
    }
    for (int i = 0; i < 72; ++i)
    {
        const float a = (float) i * kTwoPi / 72.0f;
        const auto p0 = polar (c, kR1 + 10.0f, a), p1 = polar (c, kR1 + ((i % 6) ? 13.0f : 17.0f), a);
        g.setColour (accent.withAlpha ((i % 6) ? 0.2f : 0.5f));
        g.drawLine (p0.x, p0.y, p1.x, p1.y, 1.0f);
    }

    // spokes, the sigil (the shape the beads make), the beads
    auto liveOf = [this] (int prm) -> float
    {
        switch (prm)
        {
            case pVocoder: return view.vocoder;
            case pCant:    return cantSm;
            case pChoir:   return choirSm;
            case pGlitch:  return glitchSm;
            default:       return 0.0f;
        }
    };
    juce::Path poly;
    std::vector<juce::Point<float>> pts;
    for (size_t i = 0; i < beads.size(); ++i)
    {
        const float a = beads[i].angle * kPi / 180.0f;
        const float nrm = beadNorm (beads[i].param);
        pts.push_back (polar (c, kR0 + (kR1 - kR0) * nrm, a));
        if (i == 0) poly.startNewSubPath (pts.back()); else poly.lineTo (pts.back());
    }
    poly.closeSubPath();
    g.setColour (gld.withAlpha (0.13f));
    g.fillPath (poly);
    for (size_t i = 0; i < beads.size(); ++i)
    {
        const float a = beads[i].angle * kPi / 180.0f;
        const auto s0 = polar (c, kR0 + 4.0f, a), s1 = polar (c, kR1, a);
        g.setColour (skc::line);
        g.drawLine (s0.x, s0.y, s1.x, s1.y, 1.0f);
        g.setColour (hi.withAlpha (0.55f));
        g.drawLine (s0.x, s0.y, pts[i].x, pts[i].y, 1.4f);
    }
    g.setColour (gld.withAlpha (0.75f));
    g.strokePath (poly, juce::PathStrokeType (1.2f));
    for (size_t i = 0; i < beads.size(); ++i)
    {
        const auto p = pts[i];
        const float act = liveOf (beads[i].param);
        if (act > 0.02f) glow (g, p, 14.0f, hi, 0.4f * juce::jlimit (0.0f, 1.0f, act));
        const bool full = beadNorm (beads[i].param) > 0.995f;
        const bool on = (int) i == hoverBead || (int) i == dragBead;
        juce::Path d;
        d.addQuadrilateral (p.x, p.y - 6.0f, p.x + 5.0f, p.y, p.x, p.y + 6.0f, p.x - 5.0f, p.y);
        g.setColour (full ? gld : hi);
        g.fillPath (d);
        g.setColour (on ? skc::text : skc::bg);
        g.strokePath (d, juce::PathStrokeType (on ? 1.4f : 1.0f));
    }

    // the names round the rim
    g.setFont (skc::sans (9.0f));
    for (size_t i = 0; i < beads.size(); ++i)
    {
        const float a = beads[i].angle * kPi / 180.0f;
        const auto q = polar (c, kR1 + 22.0f, a);
        const float sx = std::sin (a), cy = std::cos (a);
        const bool lit = (int) i == hoverBead || (int) i == dragBead;
        g.setColour (lit ? skc::text : skc::dim);
        const juce::String name = proc.info (beads[i].param).name;
        if (sx > 0.12f)       g.drawText (name, juce::Rectangle<float> (q.x, q.y - 6.0f, 90.0f, 12.0f), juce::Justification::centredLeft, false);
        else if (sx < -0.12f) g.drawText (name, juce::Rectangle<float> (q.x - 90.0f, q.y - 6.0f, 90.0f, 12.0f), juce::Justification::centredRight, false);
        else                  g.drawText (name, juce::Rectangle<float> (q.x - 45.0f, q.y - (cy > 0.0f ? 12.0f : 0.0f), 90.0f, 12.0f), juce::Justification::centred, false);
    }

    // the five sectors: an arc and a name outside the rim
    {
        float a = kGapDeg * 0.5f;
        for (const auto& sd : sectorDefs())
        {
            const float span = beadStep * (float) sd.params.size();
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, kR1 + 34.0f, kR1 + 34.0f, 0.0f, (a + 1.0f) * kPi / 180.0f, (a + span - 1.0f) * kPi / 180.0f, true);
            g.setColour (gld.withAlpha (0.5f));
            g.strokePath (arc, juce::PathStrokeType (1.0f));
            const auto q = polar (c, kR1 + 50.0f, (a + span * 0.5f) * kPi / 180.0f);
            g.setFont (capFont.withHeight (grimoire::on() ? 12.0f : 9.5f));
            const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), sd.name) + 10.0f;
            g.setColour (skc::mapBg);
            g.fillRect (juce::Rectangle<float> (q.x - tw * 0.5f, q.y - 8.0f, tw, 16.0f));
            g.setColour (accent);
            g.drawText (sd.name, juce::Rectangle<float> (q.x - tw * 0.5f, q.y - 8.0f, tw, 16.0f), juce::Justification::centred, false);
            a += span + kGapDeg;
        }
    }

    // the middle gear: Awakening
    {
        g.setColour (skc::mapBg);
        g.fillEllipse (c.x - kR0 - 4.0f, c.y - kR0 - 4.0f, (kR0 + 4.0f) * 2.0f, (kR0 + 4.0f) * 2.0f);
        glow (g, c, 72.0f, accent, 0.06f + 0.3f * inSm + 0.2f * pulse * cantSm);
        const auto gp = gearPath (c, 34.0f, 40.0f, 18, angle[0]);
        g.setColour (skc::bg);
        g.fillPath (gp);
        g.setColour (gld);
        g.strokePath (gp, juce::PathStrokeType (1.6f));
        juce::Path track, fill;
        const float r0 = 28.0f, a0 = -kPi * 0.75f, a1 = kPi * 0.75f;
        track.addCentredArc (c.x, c.y, r0, r0, 0.0f, a0, a1, true);
        g.setColour (skc::line);
        g.strokePath (track, juce::PathStrokeType (2.5f));
        fill.addCentredArc (c.x, c.y, r0, r0, 0.0f, a0, a0 + (a1 - a0) * juce::jlimit (0.0f, 1.0f, awakeSm), true);
        g.setColour (gld.interpolatedWith (emb, awakeSm));
        g.strokePath (fill, juce::PathStrokeType (2.5f));
        g.setColour (skc::dim);
        g.setFont (skc::sans (8.0f, true).withExtraKerningFactor (0.2f));
        g.drawText ("AWAKE", juce::Rectangle<float> (c.x - 30.0f, c.y - 21.0f, 60.0f, 10.0f), juce::Justification::centred, false);
        g.setColour (skc::spark);
        g.setFont (grimoire::on() ? grimoire::display (26.0f) : skc::title (22.0f));
        g.drawText (juce::String (juce::roundToInt (param (pAwakening))), juce::Rectangle<float> (c.x - 30.0f, c.y - 12.0f, 60.0f, 26.0f), juce::Justification::centred, false);
        g.setColour (gld);
        g.setFont (grimoire::on() ? grimoire::italic (11.0f) : skc::sans (9.0f));
        g.drawText (stateWord (param (pAwakening) * 0.01f), juce::Rectangle<float> (c.x - 30.0f, c.y + 14.0f, 60.0f, 12.0f), juce::Justification::centred, false);
    }

    // what the pointer is on: its name, value and help
    {
        const int hb = dragBead >= 0 ? dragBead : hoverBead;
        juce::Rectangle<int> info (18, getHeight() - 52, 500, 46);
        if (hb >= 0)
        {
            const int prm = beads[(size_t) hb].param;
            g.setColour (skc::text);
            g.setFont (grimoire::on() ? grimoire::display (15.0f) : skc::title (12.0f));
            g.drawText (juce::String (proc.info (prm).name) + "   " + skc::formatValue (proc.info (prm), proc.getParam (prm)), info.removeFromTop (20), juce::Justification::centredLeft, false);
            g.setColour (skc::dim);
            g.setFont (grimoire::on() ? grimoire::italic (11.0f) : skc::sans (9.5f));
            g.drawFittedText (proc.paramHelp (prm), info, juce::Justification::topLeft, 2, 0.9f);
        }
        else
        {
            g.setColour (skc::dim);
            g.setFont (grimoire::on() ? grimoire::italic (11.0f) : skc::sans (9.5f));
            g.drawFittedText ("Point at a bead for its value and what it does. Drag the middle gear up and down to turn Awakening.", info, juce::Justification::topLeft, 2, 0.9f);
        }
    }

    // the panels on the right
    auto panel = [&] (juce::Rectangle<int> r, const juce::String& title)
    {
        g.setColour (skc::panel.withAlpha (0.92f));
        g.fillRect (r);
        g.setColour (skc::border);
        g.drawRect (r, 1);
        g.setColour (accent);
        g.setFont (capFont);
        g.drawText (title, r.getX() + 12, r.getY() + 4, r.getWidth() - 24, 18, juce::Justification::centredLeft, false);
    };

    // THE FLOW: how much of each path is in the mix right now (the engine's own weights and your settings)
    panel (rFlow, "THE FLOW");
    {
        struct Box { const char* name; float v; float act; juce::Colour col; };
        const float cw = ((float) rFlow.getWidth() - 24.0f - 40.0f) / 3.0f;
        auto rectOf = [&] (int col, int row)
        {
            return juce::Rectangle<float> ((float) rFlow.getX() + 12.0f + (float) col * (cw + 20.0f), (float) rFlow.getY() + 26.0f + (float) row * 40.0f, cw, 34.0f);
        };
        auto box = [&] (int col, int row, const Box& b)
        {
            const auto r = rectOf (col, row);
            const float v = juce::jlimit (0.0f, 1.0f, b.v);
            g.setColour (skc::bg);
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (skc::line);
            g.drawRoundedRectangle (r, 3.0f, 1.0f);
            g.setColour (skc::text);
            g.setFont (skc::sans (9.5f, true).withExtraKerningFactor (0.08f));
            g.drawText (b.name, r.withTrimmedLeft (6.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
            g.setColour (skc::dim);
            g.setFont (skc::sans (10.0f));
            g.drawText (juce::String (juce::roundToInt (v * 100.0f)) + " %", r.withTrimmedRight (6.0f).withHeight (18.0f), juce::Justification::centredRight, false);
            const juce::Rectangle<float> bar (r.getX() + 6.0f, r.getBottom() - 11.0f, r.getWidth() - 12.0f, 4.0f);
            g.setColour (skc::line);
            g.fillRect (bar);
            g.setColour (b.col.interpolatedWith (skc::text, 0.5f * juce::jlimit (0.0f, 1.0f, b.act)));
            g.fillRect (bar.withWidth (bar.getWidth() * v));
        };
        box (0, 0, { "YOUR VOICE", view.wOwn, 0.0f, hi });
        box (0, 1, { "GENERATED", view.wGen, 0.0f, gld });
        box (0, 2, { "TUNED LEAD", view.wLead, 0.0f, hi });
        box (1, 0, { "VOCODER", param (pVocoder) * 0.01f, view.vocoder, hi });
        box (1, 1, { "CANT", param (pCant) * 0.01f, cantSm, hi });
        box (1, 2, { "RITE CHOIR", view.wChoirIn, choirSm, hi });
        box (2, 0, { "METAL", param (pMetal) * 0.01f, 0.0f, hi });
        box (2, 1, { "GLITCH", param (pGlitch) * 0.01f, glitchSm, emb });
        box (2, 2, { "VAULT", param (pChamber) * 0.01f, 0.0f, hi });
        g.setColour (accent.withAlpha (0.6f));
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 2; ++col)
            {
                const auto a = rectOf (col, row), b = rectOf (col + 1, row);
                g.drawLine (a.getRight(), a.getCentreY(), b.getX(), b.getCentreY(), 1.0f);
            }
        g.setColour (skc::dim);
        g.setFont (grimoire::on() ? grimoire::italic (10.5f) : skc::sans (9.0f));
        g.drawFittedText ("Awakening " + juce::String (juce::roundToInt (param (pAwakening))) + " % (" + stateWord (param (pAwakening) * 0.01f) + "): the tuned lead is "
                              + juce::String (juce::roundToInt (view.wLead * 100.0f)) + " % in, the choir copies " + juce::String (juce::roundToInt (view.wChoirIn * 100.0f)) + " %",
                          rFlow.getX() + 12, rFlow.getBottom() - 20, rFlow.getWidth() - 24, 14, juce::Justification::centredLeft, 1, 0.8f);
    }

    // THE TEARS: the glitches the window has seen, by type
    panel (rTears, "THE TEARS");
    {
        const int cw = (rTears.getWidth() - 24 - 4 * 4) / 5;
        for (int t = 0; t < 5; ++t)
        {
            const juce::Rectangle<float> r ((float) (rTears.getX() + 12 + t * (cw + 4)), (float) rTears.getY() + 24.0f, (float) cw, 40.0f);
            const float hot = typeHot[(size_t) t];
            g.setColour (skc::bg.interpolatedWith (emb, 0.18f * hot));
            g.fillRect (r);
            g.setColour (skc::line.interpolatedWith (emb, hot));
            g.drawRect (r, 1.0f);
            g.setColour (skc::dim.interpolatedWith (skc::text, hot));
            g.setFont (skc::sans (8.5f, true).withExtraKerningFactor (0.05f));
            g.drawText (kGlitchNames[t], r.withHeight (16.0f).translated (0.0f, 3.0f), juce::Justification::centred, false);
            g.setColour (juce::Colour (skc::text).interpolatedWith (emb, hot));
            g.setFont (grimoire::on() ? grimoire::display (16.0f) : skc::title (13.0f));
            g.drawText (juce::String (typeCount[(size_t) t]), r.withTrimmedTop (16.0f), juce::Justification::centred, false);
            if (param (pGtStutter + t) < 0.5f)
            {
                g.setColour (skc::panel.withAlpha (0.6f));
                g.fillRect (r);
            }
        }
    }

    panel (rRites, "THE RITES");
    panel (rFinish, "THE FINISHING");
    g.setColour (skc::dim);
    g.setFont (skc::sans (11.5f));
    g.drawText ("Glitch types", rFinish.getX() + 12, rFinish.getY() + 26 + 70, 200, 14, juce::Justification::centredLeft, false);

    endClip (g);
}

//==============================================================================
void LiturgyCaption::paint (juce::Graphics& g)
{
    g.setColour (skc::brass);
    g.setFont ((grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.18f));
    g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false);
}

void LiturgyGear::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    g.setColour (down ? skc::text : (over ? skc::text.withAlpha (0.9f) : skc::brass));
    for (int i = 0; i < 8; ++i)
    {
        const float a = (float) i / 8.0f * kTwoPi;
        g.drawLine (c.x + 6.0f * std::sin (a), c.y - 6.0f * std::cos (a), c.x + 9.0f * std::sin (a), c.y - 9.0f * std::cos (a), 2.4f);
    }
    g.drawEllipse (c.x - 6.0f, c.y - 6.0f, 12.0f, 12.0f, 1.6f);
    g.drawEllipse (c.x - 2.5f, c.y - 2.5f, 5.0f, 5.0f, 1.2f);
}

LiturgyChip::LiturgyChip (sk::SkProcessorBase& p, int param, const juce::String& label) : juce::Button (label)
{
    setClickingTogglesState (true);
    setTooltip (p.paramHelp (param));
    attachment = std::make_unique<juce::ButtonParameterAttachment> (*p.state->getParameter (p.info (param).id), *this, nullptr);
}

void LiturgyChip::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();
    g.setColour (on ? gold().withAlpha (0.22f) : skc::panel);
    g.fillRoundedRectangle (b, 3.0f);
    g.setColour (on ? gold() : (over ? skc::dim : skc::border));
    g.drawRoundedRectangle (b, 3.0f, 1.0f);
    g.setColour (on ? skc::text : skc::dim);
    g.setFont (skc::sans (9.5f, on));
    g.drawFittedText (getButtonText(), getLocalBounds().reduced (2, 0), juce::Justification::centred, 1, 0.7f);
}

//==============================================================================
namespace
{
    using PBase = sk::SkProcessorBase;

    float nrm (PBase& p, int idx)
    {
        const auto& in = p.info (idx);
        return juce::jlimit (0.0f, 1.0f, (p.getParam (idx) - in.lo) / (in.hi - in.lo));
    }
    float hsh (int i, float seed) { const float v = std::sin ((float) i * 12.9898f + seed) * 43758.5453f; return v - std::floor (v); }

    // The small pictures at the top of the cards (viewBox 150 x 46). Each one moves with every parameter on its card;
    // all deterministic (a fixed hash, no random state).
    void drawArt (int which, juce::Graphics& g, juce::Rectangle<float> box, PBase& p)
    {
        const float s = box.getHeight() / 46.0f;
        g.addTransform (juce::AffineTransform::scale (s).translated (box.getCentreX() - 75.0f * s, box.getY()));
        const auto gld = skc::brass, dimGld = skc::brass.withAlpha (0.45f);

        switch (which)
        {
            case 0:   // the note: Root and Octave set the height of the note on the staff (and its name), Intone how dead flat the line is
            {
                const float in = nrm (p, pIntone);
                const int key = juce::jlimit (0, 11, juce::roundToInt (p.getParam (pRoot)));
                const int oct = juce::jlimit (1, 4, juce::roundToInt (p.getParam (pOctave)));
                const float y0 = 38.0f - 30.0f * (float ((oct - 1) * 12 + key) / 47.0f);
                g.setColour (skc::line.withAlpha (0.55f));
                for (int k = 0; k < 4; ++k) g.drawLine (10.0f, 12.0f + 9.0f * (float) k, 140.0f, 12.0f + 9.0f * (float) k, 1.0f);
                auto wob = [&] (float x) { return y0 + (1.0f - in) * (5.0f * std::sin (x * 0.21f + 1.0f) + 3.0f * std::sin (x * 0.47f)); };
                juce::Path w;
                for (float x = 10.0f; x <= 140.0f; x += 2.0f) { if (x == 10.0f) w.startNewSubPath (x, wob (x)); else w.lineTo (x, wob (x)); }
                g.setColour (gld.withAlpha (0.35f + 0.65f * in));
                g.strokePath (w, juce::PathStrokeType (1.0f + 0.8f * in));
                const float by = wob (75.0f);
                g.setColour (gld.withAlpha (0.25f));
                g.fillEllipse (75.0f - 7.0f, by - 7.0f, 14.0f, 14.0f);
                g.setColour (skc::spark);
                g.fillEllipse (75.0f - 3.5f, by - 3.5f, 7.0f, 7.0f);
                g.setColour (skc::dim);
                g.setFont (skc::sans (9.0f, true));
                g.drawText (juce::String (kRoots[key]) + juce::String (oct), juce::Rectangle<float> (8.0f, 0.0f, 30.0f, 11.0f), juce::Justification::centredLeft, false);
                break;
            }
            case 1:   // the chant: Unison stacks the waves, Detune spreads them apart, the Choir is the halo, the Vocoder lifts the bands
            {
                const float vo = nrm (p, pVocoder), ch = nrm (p, pChoir), dt = nrm (p, pDetune);
                const int n = juce::jlimit (1, 7, juce::roundToInt (p.getParam (pUnison)));
                g.setColour (gld.withAlpha (0.03f + 0.2f * ch));
                g.fillEllipse (15.0f, 0.0f, 120.0f, 34.0f);
                g.setColour (gld.withAlpha (0.02f + 0.12f * ch));
                g.fillEllipse (35.0f, 5.0f, 80.0f, 24.0f);
                for (int k = 0; k < n; ++k)
                {
                    const float off = n > 1 ? ((float) k / (float) (n - 1) - 0.5f) * 2.0f : 0.0f;
                    juce::Path w;
                    for (float x = 10.0f; x <= 140.0f; x += 2.5f)
                    {
                        const float y = 15.0f + 6.0f * std::sin ((x - 10.0f) * 0.14f * (1.0f + off * dt * 0.25f) + off * dt * 2.0f);
                        if (x == 10.0f) w.startNewSubPath (x, y); else w.lineTo (x, y);
                    }
                    g.setColour (gld.withAlpha (0.55f));
                    g.strokePath (w, juce::PathStrokeType (1.0f));
                }
                for (int i = 0; i < 14; ++i)
                {
                    const float e = juce::jlimit (0.1f, 1.0f, 0.25f + 0.75f * hsh (i, 2.0f)) * vo;
                    const float h = 2.0f + 14.0f * e;
                    g.setColour (juce::Colour (skc::line).interpolatedWith (skc::spark, e).withAlpha (0.4f + 0.6f * e));
                    g.fillRect (12.0f + 9.5f * (float) i, 44.0f - h, 5.0f, h);
                }
                break;
            }
            case 2:   // the cant: Cadence packs in more syllables, Cant makes them taller, Gate is the line they must clear
            {
                const float ca = nrm (p, pCant), cd = nrm (p, pCadence), gt = nrm (p, pGate);
                const int n = 4 + juce::roundToInt (cd * 8.0f);
                const float w = 124.0f / (float) n, thr = gt * 0.7f, full = 4.0f + 30.0f * ca;
                for (int i = 0; i < n; ++i)
                {
                    const float lvl = 0.25f + 0.75f * hsh (i, 6.0f), h = full * lvl;
                    g.setColour ((lvl > thr ? juce::Colour (skc::spark).withAlpha (0.85f) : juce::Colour (skc::dim).withAlpha (0.35f)));
                    g.fillRoundedRectangle (13.0f + (float) i * w, 42.0f - h, juce::jmax (2.0f, w - 2.5f), h, 1.2f);
                }
                const float dashes[] = { 3.0f, 3.0f };
                g.setColour (skc::rust.withAlpha (0.75f));
                g.drawDashedLine (juce::Line<float> (6.0f, 42.0f - full * thr, 144.0f, 42.0f - full * thr), dashes, 2, 1.0f);
                g.setColour (dimGld);
                g.drawLine (8.0f, 43.0f, 142.0f, 43.0f, 1.0f);
                break;
            }
            case 3:   // the metal: Metal rings the comb, Depth swells the sub wave under it, Crush steps the wave into stairs
            {
                const float de = nrm (p, pDepth), me = nrm (p, pMetal), cr = nrm (p, pCrush);
                for (int i = 0; i < 12; ++i)
                {
                    const float k = 1.0f - 0.06f * (float) i;
                    g.setColour (gld.withAlpha (juce::jlimit (0.0f, 1.0f, 0.2f + 0.8f * me * k)));
                    g.drawLine (14.0f + 11.0f * (float) i, 3.0f, 14.0f + 11.0f * (float) i, 3.0f + (2.0f + 16.0f * me) * k, 1.6f);
                }
                const float hold = 1.0f + std::floor (cr * 7.0f), lev = 2.0f + std::floor ((1.0f - cr) * 14.0f);
                juce::Path w;
                for (float x = 10.0f; x <= 140.0f; x += 1.0f)
                {
                    const float xs = std::floor ((x - 10.0f) / hold) * hold;
                    const float v = std::round (std::sin (xs * 0.07f) * lev * 0.5f) / (lev * 0.5f);
                    const float y = 34.0f - (3.0f + 9.0f * de) * v;
                    if (x == 10.0f) w.startNewSubPath (x, y); else w.lineTo (x, y);
                }
                g.setColour (skc::spark.withAlpha (0.4f + 0.6f * juce::jmax (de, 0.35f)));
                g.strokePath (w, juce::PathStrokeType (1.3f + 0.8f * de));
                break;
            }
            case 4:   // the glitch: Rate cuts the line into more slots, Chance picks which are torn, Glitch tears them further
            {
                const float gl = nrm (p, pGlitch), rt = nrm (p, pGlitchRate), cn = nrm (p, pGlitchChance);
                const int n = 4 + juce::roundToInt (rt * 12.0f);
                const float w = 130.0f / (float) n;
                for (int i = 0; i < n; ++i)
                {
                    const float x0 = 10.0f + (float) i * w;
                    const bool fired = hsh (i, 3.0f) < cn && gl > 0.02f;
                    const float dy = fired ? (hsh (i, 8.0f) - 0.5f) * 2.0f * gl * 9.0f : 0.0f;
                    const float dx = fired ? (hsh (i, 9.0f) - 0.5f) * gl * w : 0.0f;
                    juce::Path seg;
                    for (float xx = 0.0f; xx <= w; xx += 1.5f)
                    {
                        const float y = 24.0f + dy + 8.0f * std::sin ((x0 + xx) * 0.18f);
                        if (xx == 0.0f) seg.startNewSubPath (x0 + dx + xx, y); else seg.lineTo (x0 + dx + xx, y);
                    }
                    g.setColour (fired ? juce::Colour (skc::spark) : dimGld);
                    g.strokePath (seg, juce::PathStrokeType (fired ? 1.5f : 1.0f));
                    if (fired)
                    {
                        const float bh = 4.0f + 12.0f * gl;
                        g.setColour (skc::spark.withAlpha (0.12f + 0.3f * gl));
                        g.fillRect (x0 + dx, 24.0f + dy - bh * 0.5f, w, bh);
                        g.setColour (skc::rust.withAlpha (0.8f));
                        g.fillRect (x0 + dx + hsh (i, 1.0f) * w * 0.6f, 24.0f + dy + bh * 0.5f + 2.0f, 2.0f, 2.0f);
                    }
                }
                break;
            }
            default:  // the vault: Chamber is the echoes round the arch (Room: the arch is a cathedral), Mix the dry and wet bars,
            {         // Output lifts them, Ceiling is the lid that clips them
                const float ch = nrm (p, pChamber), mix = nrm (p, pMix), out = nrm (p, pOutput), ce = nrm (p, pCeiling);
                const bool cath = juce::roundToInt (p.getParam (pRoom)) == 1;
                const float rx = cath ? 15.0f : 9.0f, topY = 44.0f - (cath ? 18.0f : 12.0f);
                auto arch = [&] (float cx, float topy, float r, juce::Colour col)
                {
                    juce::Path a;
                    a.startNewSubPath (cx - r, 44.0f);
                    a.lineTo (cx - r, topy);
                    a.addCentredArc (cx, topy, r, r, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, false);
                    a.lineTo (cx + r, 44.0f);
                    g.setColour (col);
                    g.strokePath (a, juce::PathStrokeType (1.0f));
                };
                arch (38.0f, topY, rx, gld);
                const int echoes = juce::roundToInt (ch * 4.0f);
                for (int i = 0; i < echoes; ++i)
                    arch (38.0f, topY - 2.5f * (float) (i + 1), rx + 3.5f * (float) (i + 1), gld.withAlpha ((0.2f + 0.6f * ch) * (1.0f - 0.18f * (float) i)));
                const float lid = 36.0f * (0.3f + 0.7f * ce), H = 36.0f * (0.2f + 0.8f * out);
                auto bar = [&] (float x, float h, juce::Colour col)
                {
                    const bool clipped = h > lid;
                    h = juce::jmin (h, lid);
                    g.setColour (col);
                    g.fillRect (x, 44.0f - h, 22.0f, h);
                    if (clipped) { g.setColour (skc::rust); g.fillRect (x, 44.0f - h, 22.0f, 2.0f); }
                };
                bar (88.0f, H * (1.0f - mix), juce::Colour (skc::dim).withAlpha (0.5f));
                bar (116.0f, H * mix, gld);
                const float dashes[] = { 3.0f, 3.0f };
                g.setColour (skc::rust.withAlpha (0.8f));
                g.drawDashedLine (juce::Line<float> (84.0f, 44.0f - lid, 144.0f, 44.0f - lid), dashes, 2, 1.0f);
                g.setColour (dimGld);
                g.drawLine (84.0f, 44.5f, 144.0f, 44.5f, 1.0f);
                break;
            }
        }
    }

    // The gear's pop-up: the rarely used options.
    class SettingsPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit SettingsPanel (sk::SkProcessorBase& p) : proc (p)
        {
            delta = std::make_unique<sk::ui::ToggleRow> (p, pDelta, "Delta Solo");
            headphones = std::make_unique<sk::ui::ToggleRow> (p, p.headphonesParam(), "Headphones (Binaural)");
            lfe = std::make_unique<sk::ui::Row> (p, p.lfeParam(), "LFE Send");
            lock = std::make_unique<sk::ui::ToggleRow> (p, p.lockParam(), "Lock Randomness (repeatable)");
            shift = std::make_unique<sk::ui::Row> (p, pShift, "Shift");
            formant = std::make_unique<sk::ui::Row> (p, pFormant, "Formant");
            int y = 30;
            for (juce::Component* c : { (juce::Component*) shift.get(), (juce::Component*) formant.get(), (juce::Component*) delta.get(),
                                        (juce::Component*) headphones.get(), (juce::Component*) lfe.get(), (juce::Component*) lock.get() })
            {
                c->setBounds (14, y, 272, 22);
                addAndMakeVisible (*c);
                y += 26;
            }
            setSize (300, y + 8);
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
            g.drawText ("MORE", 14, 8, 272, 16, juce::Justification::centredLeft, false);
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
        std::unique_ptr<sk::ui::ToggleRow> delta, headphones, lock;
        std::unique_ptr<sk::ui::Row> lfe, shift, formant;
    };
}

//==============================================================================
LiturgyEditor::LiturgyEditor (LiturgyProcessor& p)
    : Editor (p, { "Litur", "gy", "a cold machine voice, intoned on one note",
                   "LITURGY", "MACHINE CHOIR", { "CHANT" }, sk::ui::Emblem::eye, 3, "BOOK IV", 4, 6 }),
      map (p)
{
    setMap (map);

    // ---- the plate (860 x 212): option lists left and right, Awakening under the gears, the gear in the corner
    auto list = [this] (int param, int cols, juce::Rectangle<int> r)
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, param, cols);
        cg->setListStyle (true);
        plate (std::move (cg), r);
    };
    plate (std::make_unique<LiturgyCaption> ("SCALE"), { 18, 6, 200, 18 });
    list (pScale, 2, { 14, 24, 208, 75 });
    plate (std::make_unique<LiturgyCaption> ("GLITCH SYNC"), { 18, 106, 200, 18 });
    list (pGlitchSync, 3, { 14, 124, 208, 50 });
    plate (std::make_unique<LiturgyCaption> ("CARRIER"), { 654, 6, 150, 18 });
    list (pCarrier, 1, { 650, 24, 176, 100 });
    plate (std::make_unique<LiturgyCaption> ("ROOM"), { 654, 130, 150, 18 });
    list (pRoom, 2, { 650, 148, 176, 25 });
    // 1.7: the bottom line of the plate: Robot, Awakening, Generated (your voice against the synth stack), Tuned Voice
    plate (std::make_unique<sk::ui::Row> (proc, pRobot, "Robot"), { 14, 184, 208, 22 });
    plate (std::make_unique<sk::ui::Row> (proc, pAwakening, "Awakening"), { 232, 184, 200, 22 });
    plate (std::make_unique<sk::ui::Row> (proc, pSource, "Generated"), { 440, 184, 202, 22 });
    plate (std::make_unique<sk::ui::Row> (proc, pLead, "Tuned Voice"), { 650, 184, 176, 22 });
    {
        auto gb = std::make_unique<LiturgyGear>();
        gb->onClick = [this] { openSettings(); };
        gear = plate (std::move (gb), { 830, 5, 22, 22 });
    }

    auto art = [this] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, which] (juce::Graphics& g, juce::Rectangle<float> box)
                                                                               { drawArt (which, g, box, proc); });
    };

    // ---- the row of six cards (74 px header and picture, dial = diameter + 46, rows 33, last row ends by 262)
    wideCard (0, "THE NOTE", "where it sings", art (0));
    dial (0, pIntone, "Intone", 46);
    row (0, pRoot);
    row (0, pOctave);
    row (0, pVoice, "Voice");

    wideCard (0, "THE CHANT", "your voice, many", art (1));
    dial (0, pVocoder, "Vocoder", 46);
    row (0, pChoir, "Rite Choir");
    row (0, pDetune);
    row (0, pUnison);

    wideCard (0, "THE CANT", "speech, no words", art (2));
    dial (0, pCant, "Cant", 46);
    row (0, pCadence);
    row (0, pGate);
    button (0, "REROLL", [this] { proc.reroll(); })->setTooltip ("Draw new made-up syllables for the Cant.");

    wideCard (0, "THE METAL", "weight and ring", art (3));
    dial (0, pMetal, "Metal", 46);
    row (0, pDepth);
    row (0, pCrush);
    row (0, pMight);

    wideCard (0, "THE GLITCH", "the data tears", art (4));
    dial (0, pGlitch, "Glitch", 62);
    row (0, pGlitchRate, "Rate");
    row (0, pGlitchChance, "Chance");

    wideCard (0, "THE VAULT", "room, and out", art (5));
    dial (0, pChamber, "Chamber", 46);
    row (0, pMix);
    row (0, pOutput);
    row (0, pCeiling);

    finish();
}

void LiturgyEditor::openSettings()
{
    if (gear != nullptr)
        juce::CallOutBox::launchAsynchronously (std::make_unique<SettingsPanel> (proc), getLocalArea (gear, gear->getLocalBounds()), this);
}

void LiturgyEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    const double sr = proc.getSampleRate();
    const double ms = sr > 0.0 ? 1000.0 * proc.getLatencySamples() / sr : 0.0;
    labels.add ("LATENCY");   values.add (juce::String (ms, 1) + " ms");
    labels.add ("INTONE");    values.add (fmt (pIntone));
    labels.add ("CEILING");   values.add (fmt (pCeiling));

    const int key = juce::jlimit (0, 11, (int) std::lround (proc.getParam (pRoot)));
    const int oct = juce::jlimit (1, 4, (int) std::lround (proc.getParam (pOctave)));
    const int scale = juce::jlimit (0, 4, (int) std::lround (proc.getParam (pScale)));
    rightLabel = "KEY";
    rightValue = juce::String (kRoots[key]) + juce::String (oct) + " " + kScales[scale];
}
