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
    constexpr float kR0 = 44.0f, kR1 = 140.0f, kGapDeg = 3.2f;
    constexpr float kB0 = 58.0f;   // 1.20: where a bead at 0 stands: clear of the middle gear (it was at kR0, under it, so a setting at 0 could not be seen or grabbed)

    struct SectorDef { const char* name; std::vector<int> params; };
    const std::vector<SectorDef>& sectorDefs()
    {
        static const std::vector<SectorDef> s =
        {
            { "THE VOICE", { pSource, pLead, pRobot, pShift, pFormant, pDepth } },
            { "THE KEY",   { pIntone, pOctave } },
            { "THE CHOIR", { pVocoder, pCant, pCadence, pGate, pChoir, pDetune, pUnison, pSpread, pSingerSize } },
            { "THE RUIN",  { pMetal, pCrush, pMight, pTone, pGlitch, pGlitchRate, pGlitchChance } },
            { "THE ARMOUR", { pHelmet } },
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
    skc::useSoftSkin();   // the soft skin (SkUI.h)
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
    rowShift  = std::make_unique<sk::ui::Row> (p, pShift, "Shift");        // (these two were in the gear's pop-up)
    rowFormant = std::make_unique<sk::ui::Row> (p, pFormant, "Formant");
    rowSinger = std::make_unique<sk::ui::Row> (p, pSinger, "Singer");       // 1.20
    rowSingerSize = std::make_unique<sk::ui::Row> (p, pSingerSize, "Singer Size");
    for (int t = 0; t < 5; ++t) typeChips[(size_t) t] = std::make_unique<LiturgyChip> (p, pGtStutter + t, kGlitchNames[t], &typeCount[(size_t) t], &typeHot[(size_t) t]);
    for (juce::Component* c : { (juce::Component*) tgDelta.get(), (juce::Component*) tgPhones.get(), (juce::Component*) rowLfe.get(), (juce::Component*) tgLock.get(),
                                (juce::Component*) rowSpread.get(), (juce::Component*) rowPre.get(), (juce::Component*) rowTone.get(),
                                (juce::Component*) rowShift.get(), (juce::Component*) rowFormant.get(),
                                (juce::Component*) rowSinger.get(), (juce::Component*) rowSingerSize.get() })
        addChildComponent (*c);
    for (auto& c : typeChips) addChildComponent (*c);
    expandBtn.setTooltip ("Page 2: the shape of the patch, the listening options and the finishing controls. Press again to come back.");
}

juce::Rectangle<int> LiturgyMap::expandSpot() const
{
    // the plate's right corner. Blown up, the map is 20 px wider (it starts 10 px left of the plate and ends 10 px right of it), so the
    // button stands 10 px further in from the right edge and so sits at the same spot on the screen as when it opens the page.
    return expanded ? juce::Rectangle<int> (getWidth() - 38, 6, 22, 22) : juce::Rectangle<int> (getWidth() - 28, 6, 22, 22);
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
    if (expanded)
    {   // page 2 (1.15.0): a bead is a handle: drag it in or out to turn its setting. Its name takes hold of it too, and the middle gear is Awakening.
        dragGear = overGear (e.position);
        if (dragGear) { dragStart = e.position; dragBegin (pAwakening, -1); return; }
        dragBead = beadAt (e.position);
        if (dragBead >= 0)
        {
            hoverBead = dragBead;
            const float r = (e.position - sigilCentre()).getDistanceFromOrigin();
            const float at = kB0 + (kR1 - kB0) * beadNorm (beads[(size_t) dragBead].param);
            // held by the bead or by its name it moves with the hand; pressed elsewhere on the spoke it comes to the pointer
            const bool held = std::abs (r - at) < 11.0f || r > kR1 + 11.0f;
            dragOff = held ? at - r : 0.0f;
            if (auto* p = proc.state->getParameter (proc.info (beads[(size_t) dragBead].param).id)) p->beginChangeGesture();
            if (! held) setBeadFrom (e.position);
            repaint();
        }
        return;
    }
    dragStart = e.position;
    dragBegin (pAwakening, -1);
}

void LiturgyMap::setBeadFrom (juce::Point<float> pos)
{
    if (dragBead < 0) return;
    const float r = (pos - sigilCentre()).getDistanceFromOrigin() + dragOff;
    if (auto* p = proc.state->getParameter (proc.info (beads[(size_t) dragBead].param).id))
        p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (r - kB0) / (kR1 - kB0)));
}

void LiturgyMap::mouseDrag (const juce::MouseEvent& e)
{
    if (expanded && ! dragGear) { if (e.mouseWasDraggedSinceMouseDown()) setBeadFrom (e.position); return; }
    dragSet (pAwakening, dragV0 + (dragStart.y - e.position.y) / 2.2f);
}

void LiturgyMap::mouseUp (const juce::MouseEvent& e)
{
    if (expanded && ! dragGear)
    {
        if (dragBead >= 0) if (auto* p = proc.state->getParameter (proc.info (beads[(size_t) dragBead].param).id)) p->endChangeGesture();
        dragBead = -1;
        mouseMove (e);
        return;
    }
    dragGear = false;
    dragEnd();
}

void LiturgyMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (expanded && ! overGear (e.position))
    {   // a double click puts the bead back to its default
        const int b = beadAt (e.position);
        if (b >= 0) resetParams ({ beads[(size_t) b].param });
        return;
    }
    resetParams ({ pAwakening });
}

void LiturgyMap::mouseMove (const juce::MouseEvent& e)
{
    const bool gear = ! expanded || overGear (e.position);
    const int b = gear ? -1 : beadAt (e.position);
    setMouseCursor (gear ? juce::MouseCursor::UpDownResizeCursor : (b >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor));
    if (expanded && b != hoverBead) { hoverBead = b; repaint(); }
}

void LiturgyMap::mouseExit (const juce::MouseEvent&) { if (hoverBead != -1 && dragBead < 0) { hoverBead = -1; repaint(); } }

void LiturgyMap::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (expanded && ! overGear (e.position))
    {   // 1.20: the wheel turns the bead under the pointer
        const int b = beadAt (e.position);
        if (b < 0 || dragBead >= 0) return;
        if (b != wheelBead) { wheelBead = b; wheelAcc = 0.0f; }
        wheelAcc += w.deltaY * (w.isReversed ? -0.25f : 0.25f);
        if (auto* p = proc.state->getParameter (proc.info (beads[(size_t) b].param).id))
        {
            const auto& nr = p->getNormalisableRange();
            const float step = juce::jmax (0.01f, nr.interval / juce::jmax (1.0e-6f, nr.end - nr.start));   // (Octave and Unison move one whole step at a time)
            if (std::abs (wheelAcc) < juce::jmin (step, 0.045f)) return;
            const float d = std::abs (wheelAcc) >= step ? wheelAcc : (wheelAcc > 0.0f ? step : -step);
            wheelAcc = 0.0f;
            p->beginChangeGesture();
            p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, p->getValue() + d));
            p->endChangeGesture();
        }
        return;
    }
    dragBegin (pAwakening, -1);
    dragSet (pAwakening, param (pAwakening) + w.deltaY * 25.0f);
    dragEnd();
}

//==============================================================================
// 1.9 page 2: THE SIGIL
juce::Point<float> LiturgyMap::sigilCentre() const
{
    return { 288.0f, 28.0f + ((float) getHeight() - 28.0f - 62.0f) * 0.5f };
}

float LiturgyMap::beadNorm (int param) const
{
    if (auto* p = proc.state->getParameter (proc.info (param).id)) return p->getValue();
    return 0.0f;
}

bool LiturgyMap::overGear (juce::Point<float> p) const { return p.getDistanceFrom (sigilCentre()) < kR0 + 4.0f; }

// where a bead's name is written round the rim, as wide as the word
juce::Rectangle<float> LiturgyMap::beadLabel (size_t i) const
{
    const float a = beads[i].angle * kPi / 180.0f, sx = std::sin (a), cy = std::cos (a);
    const auto q = polar (sigilCentre(), kR1 + 24.0f, a);
    const float w = juce::jmin (90.0f, juce::GlyphArrangement::getStringWidth (skc::sans (9.0f), proc.info (beads[i].param).name) + 6.0f);
    if (sx > 0.12f)  return { q.x, q.y - 7.0f, w, 14.0f };
    if (sx < -0.12f) return { q.x - w, q.y - 7.0f, w, 14.0f };
    return { q.x - w * 0.5f, q.y - (cy > 0.0f ? 13.0f : 1.0f), w, 14.0f };
}

int LiturgyMap::beadAt (juce::Point<float> p) const
{
    for (size_t i = 0; i < beads.size(); ++i) if (beadLabel (i).contains (p)) return (int) i;   // (1.20: its name is part of it)
    const auto d = p - sigilCentre();
    const float r = d.getDistanceFromOrigin();
    if (r < kR0 + 4.0f || r > kR1 + 16.0f) return -1;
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

void LiturgyMap::layoutPage2()
{
    const int px = 566, pw = juce::jmax (100, getWidth() - px - 10), H = getHeight();
    rFlow   = { px, 30, pw, 166 };
    rTears  = { px, 200, pw, 64 };
    rRites  = { px, 268, pw, 120 };
    rFinish = { px, 394, pw, juce::jmax (100, H - 394 - 8) };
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
        const int cw = (rTears.getWidth() - 24 - 4 * 4) / 5;
        for (int t = 0; t < 5; ++t) place (*typeChips[(size_t) t], { rTears.getX() + 12 + t * (cw + 4), rTears.getY() + 22, cw, 36 });
    }
    {
        const int x = rFinish.getX() + 12, w = rFinish.getWidth() - 24, y = rFinish.getY() + 26;
        place (*rowSpread, { x, y, w, 22 });
        place (*rowPre, { x, y + 24, w, 22 });
        place (*rowTone, { x, y + 48, w, 22 });
        place (*rowShift, { x, y + 72, w, 22 });
        place (*rowFormant, { x, y + 96, w, 22 });
    }
    // 1.20: the singer of the generated voice, side by side under the sigil and above the help line
    place (*rowSinger, { 18, H - 80, 256, 22 });
    place (*rowSingerSize, { 292, H - 80, 256, 22 });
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
    g.drawText ("the shape of the patch, live: a bead is how far a setting is turned", 120, 6, 400, 18, juce::Justification::centredLeft, false);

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
        pts.push_back (polar (c, kB0 + (kR1 - kB0) * nrm, a));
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
        const bool on = (int) i == hoverBead;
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
        const auto q = polar (c, kR1 + 24.0f, a);
        const float sx = std::sin (a), cy = std::cos (a);
        const bool lit = (int) i == hoverBead;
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
            arc.addCentredArc (c.x, c.y, kR1 + 19.0f, kR1 + 19.0f, 0.0f, (a + 1.0f) * kPi / 180.0f, (a + span - 1.0f) * kPi / 180.0f, true);
            g.setColour (gld.withAlpha (0.5f));
            g.strokePath (arc, juce::PathStrokeType (1.0f));
            // the name stands outside the rim labels: further out at the sides (where the labels run sideways), nearer at the top and bottom
            const float mid = (a + span * 0.5f) * kPi / 180.0f;
            const float rn = kR1 + 30.0f + std::abs (std::sin (mid)) * 76.0f + std::abs (std::cos (mid)) * 14.0f;
            auto q = polar (c, rn, mid);
            g.setFont (capFont.withHeight (grimoire::on() ? 12.0f : 9.5f));
            const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), sd.name) + 10.0f;
            q.x = juce::jlimit (tw * 0.5f + 6.0f, 556.0f - tw * 0.5f, q.x);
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
        const int hb = hoverBead;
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
            g.drawFittedText ("Drag a bead or its name in or out to turn a setting, or use the wheel; double-click puts it back. The middle gear is Awakening.", info, juce::Justification::topLeft, 2, 0.9f);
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
            grimoire::fillBox (g, r, 3.0f);
            g.setColour (skc::line);
            grimoire::drawBox (g, r, 3.0f, 1.0f);
            g.setColour (skc::text);
            g.setFont (skc::sans (9.0f, true).withExtraKerningFactor (0.05f));
            g.drawText (b.name, r.withTrimmedLeft (6.0f).withHeight (17.0f), juce::Justification::centredLeft, false);
            const juce::Rectangle<float> bar (r.getX() + 6.0f, r.getBottom() - 11.0f, r.getWidth() - 12.0f - 34.0f, 4.0f);
            g.setColour (skc::dim);
            g.setFont (skc::sans (9.5f));
            g.drawText (juce::String (juce::roundToInt (v * 100.0f)) + " %", juce::Rectangle<float> (bar.getRight() + 2.0f, r.getBottom() - 16.0f, 30.0f, 13.0f), juce::Justification::centredRight, false);
            g.setColour (skc::line);
            g.fillRect (bar);
            g.setColour (b.col.interpolatedWith (skc::text, 0.5f * juce::jlimit (0.0f, 1.0f, b.act)));
            g.fillRect (bar.withWidth (bar.getWidth() * v));
        };
        // until the engine has reported (no sound has played yet) the paths come from the settings, by the engine's own rules
        const float aw = param (pAwakening) * 0.01f;
        auto smooth = [] (float a0, float a1, float x) { const float t = juce::jlimit (0.0f, 1.0f, (x - a0) / (a1 - a0)); return t * t * (3.0f - 2.0f * t); };
        const float wGenV = haveView ? view.wGen : param (pSource) * 0.01f;
        const float wOwnV = haveView ? view.wOwn : 1.0f - wGenV;
        const float wLeadV = haveView ? view.wLead : smooth (0.0f, 0.5f, aw) * param (pLead) * 0.01f;
        const float wChoirV = haveView ? view.wChoirIn : smooth (0.25f, 0.9f, aw) * param (pChoir) * 0.01f;
        box (0, 0, { "YOUR VOICE", wOwnV, 0.0f, hi });
        box (0, 1, { "GENERATED", wGenV, 0.0f, gld });
        box (0, 2, { "TUNED LEAD", wLeadV, 0.0f, hi });
        box (1, 0, { "VOCODER", param (pVocoder) * 0.01f, view.vocoder, hi });
        box (1, 1, { "CANT", param (pCant) * 0.01f, cantSm, hi });
        box (1, 2, { "RITE CHOIR", wChoirV, choirSm, hi });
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
                              + juce::String (juce::roundToInt (wLeadV * 100.0f)) + " % in, the choir copies " + juce::String (juce::roundToInt (wChoirV * 100.0f)) + " %",
                          rFlow.getX() + 12, rFlow.getBottom() - 19, rFlow.getWidth() - 24, 14, juce::Justification::centredLeft, 1, 0.75f);
    }

    // THE TEARS: the glitches the window has seen, by type; each cell is also the switch that allows or mutes that type
    panel (rTears, "THE TEARS");
    g.setColour (skc::dim);
    g.setFont (grimoire::on() ? grimoire::italic (10.5f) : skc::sans (9.0f));
    g.drawText ("press a type to allow or mute it", rTears.getX() + 110, rTears.getY() + 4, rTears.getWidth() - 122, 18, juce::Justification::centredRight, false);

    panel (rRites, "THE RITES");
    panel (rFinish, "THE FINISHING");
    endClip (g);
}

//==============================================================================
void LiturgyCaption::paint (juce::Graphics& g)
{
    g.setColour (skc::brass);
    g.setFont ((grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.18f));
    g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false);
}

LiturgyChip::LiturgyChip (sk::SkProcessorBase& p, int param, const juce::String& label, const int* count, const float* hot)
    : juce::Button (label), counter (count), heat (hot)
{
    setClickingTogglesState (true);
    setTooltip (p.paramHelp (param));
    attachment = std::make_unique<juce::ButtonParameterAttachment> (*p.state->getParameter (p.info (param).id), *this, nullptr);
}

void LiturgyChip::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();
    const float hot = on ? juce::jlimit (0.0f, 1.0f, *heat) : 0.0f;
    g.setColour (juce::Colour (skc::bg).interpolatedWith (ember(), 0.18f * hot));
    g.fillRect (r);
    g.setColour (on ? juce::Colour (skc::line).interpolatedWith (ember(), hot) : juce::Colour (skc::border));
    g.drawRect (r, over ? 1.6f : 1.0f);
    g.setColour (juce::Colour (on ? skc::dim : skc::border).interpolatedWith (skc::text, hot));
    g.setFont (skc::sans (8.5f, true).withExtraKerningFactor (0.05f));
    g.drawText (getButtonText(), r.withHeight (16.0f).translated (0.0f, 3.0f), juce::Justification::centred, false);
    g.setColour (on ? juce::Colour (skc::text).interpolatedWith (ember(), hot) : juce::Colour (skc::border));
    g.setFont (grimoire::on() ? grimoire::display (16.0f) : skc::title (13.0f));
    g.drawText (on ? juce::String (*counter) : juce::String ("off"), r.withTrimmedTop (16.0f), juce::Justification::centred, false);
}

//==============================================================================
LiturgyKeys::LiturgyKeys (sk::SkProcessorBase& p) : proc (p)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip ("The notes your voice is tuned to. Press a key to make your own set.");
    startTimerHz (15);
}

unsigned LiturgyKeys::lit() const
{
    const int mode = juce::jlimit (0, kTuneN - 1, juce::roundToInt (proc.getParam (pTune)));
    const int root = juce::jlimit (0, 11, juce::roundToInt (proc.getParam (pRoot)));
    unsigned m = 0;
    if (mode == kTuneOwn) { for (int i = 0; i < 12; ++i) if (proc.getParam (pNote + i) > 0.5f) m |= 1u << i; }
    else if (mode == 0)
    {
        const int scale = juce::jlimit (0, 4, juce::roundToInt (proc.getParam (pScale)));
        for (int k = 0; k < kScaleN[scale]; ++k) m |= 1u << ((root + kScaleInt[scale][k]) % 12);
    }
    else for (int i = 0; i < 12; ++i) if (kTuneMask[mode] & (1u << i)) m |= 1u << ((root + i) % 12);
    return m;
}

// a little keyboard: seven white keys below, five black ones above
juce::Rectangle<float> LiturgyKeys::key (int note) const
{
    static constexpr float at[12] = { 0.0f, 0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 3.5f, 4.0f, 4.5f, 5.0f, 5.5f, 6.0f };
    const bool black = note == 1 || note == 3 || note == 6 || note == 8 || note == 10;
    const float w = (float) getWidth() / 7.0f, h = (float) getHeight() * 0.5f;
    return juce::Rectangle<float> (at[note] * w, black ? 0.0f : h, w, h).reduced (1.5f);
}

void LiturgyKeys::paint (juce::Graphics& g)
{
    const unsigned m = lit();
    shown = m;
    for (int i = 0; i < 12; ++i)
    {
        const auto r = key (i);
        const bool on = (m >> i) & 1u;
        g.setColour (on ? juce::Colour (skc::brass) : juce::Colour (skc::bg));
        grimoire::fillBox (g, r, 2.0f);
        g.setColour (on ? juce::Colour (skc::brass) : juce::Colour (skc::line));
        grimoire::drawBox (g, r, 2.0f, 1.0f);
        g.setColour (on ? juce::Colour (skc::bg) : juce::Colour (skc::dim));
        g.setFont (skc::sans (8.5f, true));
        g.drawText (kRoots[i], r, juce::Justification::centred, false);
    }
}

void LiturgyKeys::set (int param, float value)
{
    if (auto* p = proc.state->getParameter (proc.info (param).id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

void LiturgyKeys::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < 12; ++i)
    {
        if (! key (i).expanded (1.5f).contains (e.position)) continue;
        const unsigned m = lit() ^ (1u << i);
        for (int k = 0; k < 12; ++k) set (pNote + k, (m >> k) & 1u ? 1.0f : 0.0f);
        set (pTune, (float) kTuneOwn);
        repaint();
        return;
    }
}

void LiturgyKeys::timerCallback() { if (lit() != shown) repaint(); }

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
            case 6:   // the wave: one cycle of the chosen table at the chosen position, as the engine builds it (flat vowel)
            {
                const float wv = nrm (p, pWave);
                const int table = juce::jlimit (0, kWaveTables - 1, juce::roundToInt (p.getParam (pTable)));
                const double pos = nrm (p, pWavePos), fm = nrm (p, pWaveFm);
                std::array<float, 131> y {};
                float pk = 1.0e-6f;
                for (int i = 0; i < (int) y.size(); ++i)
                {
                    const double ph0 = (double) i / 65.0;
                    const double ph = ph0 + fm * 0.12 * std::sin (juce::MathConstants<double>::twoPi * 1.414 * ph0);
                    double s = 0.0;
                    for (int h = 1; h <= 40; ++h) { double phase = 0.0; const double a = ltg::WaveVoice::weight (table, h, pos, phase) / h; s += a * std::sin (juce::MathConstants<double>::twoPi * h * ph + phase); }
                    y[(size_t) i] = (float) s;
                    pk = juce::jmax (pk, std::abs (y[(size_t) i]));
                }
                juce::Path w;
                for (int i = 0; i < (int) y.size(); ++i)
                {
                    const float x = 10.0f + (float) i, yy = 23.0f - 19.0f * y[(size_t) i] / pk;
                    if (i == 0) w.startNewSubPath (x, yy); else w.lineTo (x, yy);
                }
                g.setColour (skc::spark.withAlpha (0.3f + 0.7f * wv));
                g.strokePath (w, juce::PathStrokeType (1.0f + 0.8f * wv));
                break;
            }
            case 7:   // the motion: Vibrato bends the line, Vibrato Rate packs the bends, Widen splits it in two
            {
                const float vd = nrm (p, pVibrato), vr = nrm (p, pVibRate), wd = nrm (p, pWiden);
                for (int side = -1; side <= 1; side += 2)
                {
                    juce::Path w;
                    for (float x = 10.0f; x <= 140.0f; x += 2.0f)
                    {
                        const float y = 23.0f + (float) side * 11.0f * wd + 9.0f * vd * std::sin ((x - 10.0f) * (0.08f + 0.4f * vr) + (float) side * wd);
                        if (x == 10.0f) w.startNewSubPath (x, y); else w.lineTo (x, y);
                    }
                    g.setColour (side < 0 ? gld : skc::spark.withAlpha (0.7f));
                    g.strokePath (w, juce::PathStrokeType (1.2f));
                }
                break;
            }
            case 8:   // the finish: Low Cut and High Cut close the band, De-ess dips its top, Clean Gate is the line under it
            {
                const float lo = nrm (p, pLowCut), hi = nrm (p, pHighCut), ds = nrm (p, pDeEss), cl = nrm (p, pClean);
                const float x0 = 12.0f + 56.0f * std::sqrt (lo), x1 = 92.0f + 46.0f * std::sqrt (hi);
                juce::Path w;
                w.startNewSubPath (x0 - 8.0f, 42.0f);
                w.lineTo (x0, 10.0f);
                w.lineTo (x1 - 22.0f, 10.0f);
                w.quadraticTo (x1 - 11.0f, 10.0f + 22.0f * ds, x1, 10.0f);
                w.lineTo (x1 + 6.0f, 42.0f);
                g.setColour (gld.withAlpha (0.14f));
                g.fillPath (w);
                g.setColour (gld);
                g.strokePath (w, juce::PathStrokeType (1.3f));
                const float dashes[] = { 3.0f, 3.0f };
                g.setColour (skc::rust.withAlpha (cl > 0.01f ? 0.85f : 0.3f));
                g.drawDashedLine (juce::Line<float> (8.0f, 42.0f - 28.0f * cl, 142.0f, 42.0f - 28.0f * cl), dashes, 2, 1.0f);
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
}

//==============================================================================
LiturgyEditor::LiturgyEditor (LiturgyProcessor& p)
    : Editor (p, { "Litur", "gy", "a cold machine voice, intoned on one note",
                   "LITURGY", "MACHINE CHOIR", { "CHANT", "TUNE" }, sk::ui::Emblem::eye, 3, "BOOK IV", 4, 6 }),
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
    // the bottom line of the plate: Robot, Awakening (the main control, widest), Generated, Tuned Voice. Stacked (the name and the value on one
    // line, the slider under them) like the sliders in the cards, so the track has the whole width (in one line it was left with about 40 px).
    auto strip = [this] (int param, const char* label, juce::Rectangle<int> r)
    {
        auto* row = plate (std::make_unique<sk::ui::Row> (proc, param, label), r);
        row->setStacked (true);
    };
    strip (pRobot,     "Robot",       { 14, 176, 172, 32 });
    strip (pAwakening, "Awakening",   { 204, 176, 280, 32 });
    strip (pSource,    "Generated",   { 502, 176, 172, 32 });
    strip (pLead,      "Tuned Voice", { 692, 176, 154, 32 });
    // 1.22: the second row of cards (tuning, the wavetable voice, motion, finishing) has its own key on the plate
    hideTabStrip();
    auto flip = std::make_unique<sk::ui::TextButton> ("TUNE & WAVE");
    flip->setTooltip ("Swap the cards: the note scales, the wavetable voice, vibrato and the finishing tools.");
    flip->onClick = [this]
    {
        tunePage = ! tunePage;
        selectTab (tunePage ? 1 : 0);
        pageKey->setButtonText (tunePage ? "THE CHANT" : "TUNE & WAVE");
    };
    pageKey = plate (std::move (flip), { 228, 4, 70, 20 });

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

    // ---- 1.22: the second row
    wideCard (1, "THE TUNE", "which notes", {}, 2);
    row (1, pTune, "Tune To");
    row (1, pRoot);
    row (1, pScale);
    custom (1, std::make_unique<LiturgyKeys> (proc), 60);
    row (1, pIntone);

    wideCard (1, "THE WAVE", "your voice rebuilt", art (6), 2);
    dial (1, pWave, "Wave", 46);
    row (1, pTable, "Table");
    row (1, pWavePos, "Position");
    row (1, pWaveFm, "FM");

    wideCard (1, "THE MOTION", "and width", art (7));
    dial (1, pVibrato, "Vibrato", 46);
    row (1, pVibRate, "Rate");
    row (1, pWiden);

    wideCard (1, "THE FINISH", "clean it up", art (8));
    skipRoom (1, 3);
    row (1, pLowCut);
    row (1, pHighCut);
    row (1, pDeEss);
    row (1, pClean);

    enableLightMode();   // the light mode key (SkLight.h)
    finish();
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
