#include "CastboundEditor.h"

using namespace cbd;

namespace
{
    void castPalette()
    {
        // Classic: night-sky indigo, spell blue, candle gold
        skc::classic() = { juce::Colour (0xff0f1018), juce::Colour (0xff171a26), juce::Colour (0xff131624), juce::Colour (0xff2c3247),
                           juce::Colour (0xff3d4560), juce::Colour (0xffe4e8f5), juce::Colour (0xff8e96ad), juce::Colour (0xff6f9bff),
                           juce::Colour (0xffffc66b), juce::Colour (0xffff6b6b), juce::Colour (0xff222a40), juce::Colour (0xfff6f8ff),
                           juce::Colour (0xff9fc0ff), juce::Colour (0xff171a26), juce::Colour (0xff2a3a66) };
    }

    // The window follows the Element: accent, bright accent, a second (complementary) colour and the dark glow.
    // The kit widgets read these through skc::applyStyle(), so a change re-tints knobs, buttons, tab, ribbon and map.
    struct ElementLook { juce::Colour accent, hi, second, glow; };

    ElementLook elementLook (int e)
    {
        static const ElementLook l[6] = {
            { juce::Colour (0xffa98aff), juce::Colour (0xffcfbcff), juce::Colour (0xff4fd3ff), juce::Colour (0xff1a1433) },   // Arcane: violet and cyan
            { juce::Colour (0xffff7a2e), juce::Colour (0xffffb26b), juce::Colour (0xffffd45c), juce::Colour (0xff331408) },   // Fire: ember and gold
            { juce::Colour (0xff6fd8ff), juce::Colour (0xffbaf0ff), juce::Colour (0xffc7a4ff), juce::Colour (0xff0e2433) },   // Frost: ice and lilac
            { juce::Colour (0xff8f7bff), juce::Colour (0xffc3a6ff), juce::Colour (0xffff62b8), juce::Colour (0xff1c1236) },   // Shadow: indigo and magenta
            { juce::Colour (0xfff2e45c), juce::Colour (0xfffff5ae), juce::Colour (0xffa57cff), juce::Colour (0xff2a2808) },   // Storm: yellow-white and violet
            { juce::Colour (0xffffd98a), juce::Colour (0xfffff0c9), juce::Colour (0xfff2a9c9), juce::Colour (0xff332a10) } }; // Holy: pale gold and rose
        return l[juce::jlimit (0, 5, e)];
    }

    juce::Colour elementColour (int e) { return elementLook (e).accent; }

    int elementIndex (float v) { return juce::jlimit (0, 5, (int) std::lround (v)); }

    // the shared colour globals: set for this element (several open editors just take turns)
    int& appliedEl() { static int e = -1; return e; }

    void applyElement (int e)
    {
        appliedEl() = e;
        const auto l = elementLook (e);
        skc::grimoireAccent() = { l.accent, l.hi, l.second, l.glow };
        skc::applyStyle();
    }

    void repaintAll (juce::Component& c)
    {
        c.repaint();
        for (auto* k : c.getChildren()) repaintAll (*k);
    }

    // a thin red-ish and cyan-ish ghost either side of a stroke: a cheap chromatic aberration
    const juce::Colour kWarmGhost (0xffff4d66), kCoolGhost (0xff35d2ff);
    constexpr float kGhostA = 0.2f;

    constexpr float kMaxM = 80.0f;
}

juce::AudioProcessorEditor* CastboundTraits::createEditor (sk::SkProcessorBase& p)
{
    castPalette();
    applyElement (elementIndex (static_cast<CastboundProcessor&> (p).getParam (pElement)));
    return sk::ui::makeEditor<CastboundEditor> (static_cast<CastboundProcessor&> (p));
}

//==============================================================================
CastMap::CastMap (CastboundProcessor& p)
    : MapBase (p), typed (p),
      shot (p, "Castbound", cmdCast, Dsp::kMaxSeconds, [] (std::vector<float>& v) { v[(size_t) pDry] = 0.0f; v[(size_t) pTrigger] = 0.0f; })
{
    castButton.onClick = [this] { typed.sendCommand (cmdCast); };
    castButton.setTooltip ("Cast the spell now. (ARM: RECORD FROM THE TRACK is on the SPELL page.)");
    addAndMakeVisible (castButton);
    shot.chip.readyText = "DRAG SPELL TO DAW";
    shot.chip.busyText = "BINDING SPELL...";
    addAndMakeVisible (shot.chip);
}

void CastMap::resized()
{
    // one tidy row along the top: the sound card (left), the scroll to drag out, and CAST in the corner
    const int cx = getWidth() - 12 - 96;
    castButton.setBounds (cx, 10, 96, 54);
    shot.chip.setBounds (cx - 8 - 154, 10, 154, 54);
}

juce::Rectangle<float> CastMap::arenaRect() const { return { 12.0f, 72.0f, (float) getWidth() - 24.0f, (float) getHeight() - 72.0f - 60.0f }; }
juce::Rectangle<float> CastMap::timelineRect() const { return { 12.0f, (float) getHeight() - 52.0f, (float) getWidth() - 24.0f, 40.0f }; }
float CastMap::radius() const { const auto a = arenaRect(); return juce::jmin (a.getWidth() * 0.5f, a.getHeight() * 0.5f) - 10.0f; }

juce::Point<float> CastMap::toScreen (double xm, double ym) const
{
    const auto c = arenaRect().getCentre();
    const double d = std::hypot (xm, ym);
    const double az = std::atan2 (xm, ym);
    const float r = radius() * (float) (std::log1p (d / 3.0) / std::log1p (kMaxM / 3.0));
    return { c.x + r * (float) std::sin (az), c.y - r * (float) std::cos (az) };
}

juce::String CastMap::soundLabel() const { return shot.hasSound() ? shot.soundName() : juce::String ("Built-in spark"); }

void CastMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    shot.poll (view.memVersion);
    if (haveView) shot.pollCaptures (view.captures);
    errorAge += 1.0f / 30.0f;

    // the orb's trail
    if (view.active && view.stage >= 1 && view.stage <= 2)
    {
        for (int k = (int) orbTrail.size() - 1; k > 0; --k) orbTrail[(size_t) k] = orbTrail[(size_t) (k - 1)];
        orbTrail[0] = toScreen (view.srcX, view.srcY);
        orbN = juce::jmin ((int) orbTrail.size(), orbN + 1);
    }
    else orbN = juce::jmax (0, orbN - 2);

    // the impact flash
    if (view.active && view.stage >= 3 && lastStage < 3) { impactAge = 0.0f; impactAt = toScreen (view.srcX, view.srcY); }
    lastStage = view.active ? view.stage : -1;
    impactAge += 1.0f / 30.0f;

    // motes gathering while it charges
    for (auto& m : motes)
    {
        if (m.life > 0.0f)
        {
            m.r *= 0.965f;
            m.a += m.spin;
            m.life -= 0.02f;
            continue;
        }
        if (view.active && view.stage == 0 && rnd.nextFloat() < 0.5f)
        {
            m.a = rnd.nextFloat() * juce::MathConstants<float>::twoPi;
            m.r = 40.0f + rnd.nextFloat() * 70.0f;
            m.spin = 0.04f + rnd.nextFloat() * 0.06f;
            m.life = 1.0f;
        }
    }
}

void CastMap::paint (juce::Graphics& g)
{
    beginClip (g);
    grid (g, 30.0f, 0.03f);
    const auto a = arenaRect();
    const auto c = a.getCentre();
    const float R = radius();
    const int el = elementIndex (param (pElement));
    const auto ec = elementColour (el);
    const bool incoming = param (pDirection) > 0.5f;

    // distance rings
    for (float m : { 5.0f, 20.0f, 80.0f })
    {
        const float r = R * (float) (std::log1p (m / 3.0) / std::log1p (kMaxM / 3.0));
        dashedRing (g, c, r, 0.18f);
        ringLabel (g, { c.x + r * 0.71f + 3.0f, c.y - r * 0.71f }, juce::String ((int) m) + " m");
    }

    // the path
    const double dist = param (pDistance), ang = param (pAngle), curve = param (pCurve) / 100.0;
    {
        juce::Path path, dashed;
        for (int i = 0; i <= 40; ++i)
        {
            double x, y;
            Dsp::pathAt (i / 40.0, dist, ang, curve, incoming, x, y);
            const auto p = toScreen (x, y);
            if (i == 0) path.startNewSubPath (p); else path.lineTo (p);
        }
        const float dashes[] = { 5.0f, 5.0f };
        juce::PathStrokeType (1.4f).createDashedStroke (dashed, path, dashes, 2);
        g.setColour (kWarmGhost.withAlpha (kGhostA));
        g.fillPath (dashed, juce::AffineTransform::translation (-1.0f, 0.0f));
        g.setColour (kCoolGhost.withAlpha (kGhostA));
        g.fillPath (dashed, juce::AffineTransform::translation (1.0f, 0.0f));
        g.setColour (ec.withAlpha (0.45f));
        g.fillPath (dashed);
        // an arrow head at the far end of the flight
        double x0, y0, x1, y1;
        Dsp::pathAt (0.94, dist, ang, curve, incoming, x0, y0);
        Dsp::pathAt (1.0, dist, ang, curve, incoming, x1, y1);
        const juce::Line<float> arrow (toScreen (x0, y0), toScreen (x1, y1));
        g.setColour (kWarmGhost.withAlpha (kGhostA));
        g.drawArrow (juce::Line<float> (arrow.getStart().translated (-1.0f, 0.0f), arrow.getEnd().translated (-1.0f, 0.0f)), 1.4f, 10.0f, 9.0f);
        g.setColour (kCoolGhost.withAlpha (kGhostA));
        g.drawArrow (juce::Line<float> (arrow.getStart().translated (1.0f, 0.0f), arrow.getEnd().translated (1.0f, 0.0f)), 1.4f, 10.0f, 9.0f);
        g.setColour (ec.withAlpha (0.45f));
        g.drawArrow (arrow, 1.4f, 10.0f, 9.0f);
    }

    // the target
    {
        const auto t = toScreen (dist * std::sin (ang * sk::pi / 180.0), dist * std::cos (ang * sk::pi / 180.0));
        for (int sgn : { -1, 1 })
        {
            const float o = (float) sgn;
            g.setColour ((sgn < 0 ? kWarmGhost : kCoolGhost).withAlpha (0.28f));
            g.drawEllipse (t.x - 11.0f + o, t.y - 11.0f, 22.0f, 22.0f, 1.5f);
            g.drawLine (t.x - 16.0f + o, t.y, t.x + 16.0f + o, t.y, 1.0f);
            g.drawLine (t.x + o, t.y - 16.0f, t.x + o, t.y + 16.0f, 1.0f);
        }
        g.setColour (skc::steel.withAlpha (0.9f));
        g.drawEllipse (t.x - 11.0f, t.y - 11.0f, 22.0f, 22.0f, 1.5f);
        g.drawEllipse (t.x - 5.0f, t.y - 5.0f, 10.0f, 10.0f, 1.0f);
        g.drawLine (t.x - 16.0f, t.y, t.x + 16.0f, t.y, 1.0f);
        g.drawLine (t.x, t.y - 16.0f, t.x, t.y + 16.0f, 1.0f);
        g.setFont (skc::sans (11.5f, true));
        g.drawText (incoming ? "THE CASTER" : "TARGET", juce::Rectangle<float> (t.x - 55.0f, t.y + 14.0f, 110.0f, 15.0f), juce::Justification::centred, false);
    }

    // charge motes gathering round you
    for (auto& m : motes)
        if (m.life > 0.0f)
        {
            const juce::Point<float> p (c.x + std::cos (m.a) * m.r, c.y + std::sin (m.a) * m.r);
            g.setColour (ec.withAlpha (0.8f * m.life));
            g.fillEllipse (p.x - 1.5f, p.y - 1.5f, 3.0f, 3.0f);
        }
    if (view.active && view.stage == 0)
        glow (g, c, 30.0f + 30.0f * view.stageLevel[0], ec, 0.25f + 0.5f * view.stageLevel[0]);

    drawListener (g, c, 0.0f, "YOU");

    // the orb in flight, with its trail
    if (orbN > 1)
    {
        for (int k = orbN - 1; k > 0; --k)
        {
            const float u = 1.0f - (float) k / (float) orbTrail.size();
            g.setColour (ec.withAlpha (0.5f * u));
            g.drawLine (juce::Line<float> (orbTrail[(size_t) k], orbTrail[(size_t) (k - 1)]), 1.0f + 6.0f * u);
        }
        glow (g, orbTrail[0], 22.0f, ec, 0.6f);
        g.setColour (kWarmGhost.withAlpha (0.4f));
        g.fillEllipse (orbTrail[0].x - 6.0f, orbTrail[0].y - 5.0f, 10.0f, 10.0f);
        g.setColour (kCoolGhost.withAlpha (0.4f));
        g.fillEllipse (orbTrail[0].x - 4.0f, orbTrail[0].y - 5.0f, 10.0f, 10.0f);
        g.setColour (skc::spark);
        g.fillEllipse (orbTrail[0].x - 5.0f, orbTrail[0].y - 5.0f, 10.0f, 10.0f);
    }

    // impact and aura
    if (impactAge < 3.0f)
    {
        const float k = juce::jlimit (0.0f, 1.0f, 1.0f - impactAge / 0.6f);
        for (int i = 0; i < 3; ++i)
        {
            const float r = 8.0f + (impactAge * 90.0f) * (1.0f + 0.4f * (float) i);
            g.setColour (kWarmGhost.withAlpha (0.3f * k));
            g.drawEllipse (impactAt.x - r - 1.0f, impactAt.y - r, r * 2.0f, r * 2.0f, 2.0f);
            g.setColour (kCoolGhost.withAlpha (0.3f * k));
            g.drawEllipse (impactAt.x - r + 1.0f, impactAt.y - r, r * 2.0f, r * 2.0f, 2.0f);
            g.setColour (ec.withAlpha (0.5f * k));
            g.drawEllipse (impactAt.x - r, impactAt.y - r, r * 2.0f, r * 2.0f, 2.0f);
        }
        if (view.active) glow (g, impactAt, 30.0f + 40.0f * view.stageLevel[4], ec, 0.15f + 0.45f * juce::jmax (view.stageLevel[3], view.stageLevel[4]));
    }

    // the sound card
    sk::render::drawSoundCard (g, cardRect(), shot.wave(), shot.soundName(), shot.soundSeconds(), shot.hasSound(), cardHover, dropping, "Built-in spark");
    if (shot.hasSound())
    {
        const auto x = cardRect().removeFromRight (18.0f).removeFromTop (18.0f).reduced (4.0f);
        g.setColour (cardHover ? skc::text : skc::dim);
        g.drawLine (x.getX(), x.getY(), x.getRight(), x.getBottom(), 1.3f);
        g.drawLine (x.getRight(), x.getY(), x.getX(), x.getBottom(), 1.3f);
    }
    if (view.armed || view.recording)
    {
        // the card's label line turns into the recording status
        const float a = 0.5f + 0.5f * std::sin ((float) time * 6.0f);
        const auto cr = cardRect();
        const auto lr = cr.reduced (2.0f).removeFromBottom (18.0f);
        g.setColour (skc::bg);
        g.fillRect (lr);
        g.setColour (skc::rust.withAlpha (0.4f + 0.6f * a));
        g.fillEllipse (lr.getX() + 6.0f, lr.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (skc::text);
        g.setFont (skc::sans (11.5f, true));
        g.drawText (view.recording ? "RECORDING" : "ARMED: PLAY SOMETHING ON THE TRACK", lr.withTrimmedLeft (20.0f), juce::Justification::centredLeft, false);
        if (view.recording)
        {
            g.setColour (skc::rust.withAlpha (0.8f));
            g.fillRect (cr.getX(), cr.getBottom() + 2.0f, cr.getWidth() * view.recProgress, 2.0f);
        }
    }

    // the timeline: charge, cast, flight, impact, aura
    {
        const auto tl = timelineRect();
        const float tc = param (pCharge) > 0.5f ? param (pChargeTime) : 0.0f;
        const float tf = param (pFlightTime), ta = param (pAuraTime);
        const float total = juce::jmax (0.1f, tc + tf + ta);
        auto xAt = [&] (float t) { return tl.getX() + tl.getWidth() * juce::jlimit (0.0f, 1.0f, t / total); };
        struct Seg { float t0, t1; const char* name; int stage; };
        const Seg segs[5] = { { 0.0f, tc, "CHARGE", 0 }, { tc, tc + juce::jmin (0.15f, tf), "CAST", 1 }, { tc, tc + tf, "FLIGHT", 2 },
                              { tc + tf, tc + tf + juce::jmin (0.4f, ta), "IMPACT", 3 }, { tc + tf, tc + tf + ta, "AURA", 4 } };
        g.setColour (skc::bg.withAlpha (0.8f));
        g.fillRoundedRectangle (tl, 3.0f);
        for (int i : { 0, 2, 4, 1, 3 })
        {
            const auto& s = segs[i];
            if (s.t1 - s.t0 <= 0.0001f) continue;
            const bool thin = i == 1 || i == 3;
            const juce::Rectangle<float> r (xAt (s.t0), tl.getY() + (thin ? 4.0f : 10.0f), juce::jmax (3.0f, xAt (s.t1) - xAt (s.t0)), thin ? 8.0f : 12.0f);
            const float lv = view.active ? view.stageLevel[(size_t) s.stage] : 0.0f;
            const float lvlParam = param (i == 0 ? pCharge : (i == 1 ? pCast : (i == 2 ? pFlight : (i == 3 ? pImpact : pAura)))) / 100.0f;
            const juce::Colour tint = thin ? skc::steel : (i == 0 ? ec.darker (0.5f) : (i == 2 ? ec : ec.brighter (0.5f).withMultipliedSaturation (0.6f)));
            g.setColour (kWarmGhost.withAlpha (0.14f));
            g.fillRoundedRectangle (r.translated (-1.0f, 0.0f), 2.0f);
            g.setColour (kCoolGhost.withAlpha (0.14f));
            g.fillRoundedRectangle (r.translated (1.0f, 0.0f), 2.0f);
            g.setColour (tint.withAlpha (0.2f + 0.5f * lvlParam + 0.3f * lv));
            g.fillRoundedRectangle (r, 2.0f);
            if (! thin)
            {
                g.setColour (skc::dim);
                g.setFont (skc::sans (11.0f, true));
                g.drawText (s.name, juce::Rectangle<float> (r.getX(), tl.getY() + 22.0f, juce::jmax (40.0f, r.getWidth()), 15.0f), juce::Justification::centredLeft, false);
            }
        }
        if (view.active)
        {
            const float x = xAt (view.t);
            g.setColour (skc::spark);
            g.fillRect (x - 1.0f, tl.getY() + 2.0f, 2.0f, tl.getHeight() - 4.0f);
        }
        g.setColour (skc::dim);
        g.setFont (skc::sans (11.0f, true));
        g.drawText (juce::String (total, 1) + " s", tl.reduced (6.0f, 0.0f).withTrimmedTop (22.0f), juce::Justification::centredRight, false);
    }

    if (errorAge < 4.0f)
        infoBox (g, { cardRect().getX(), cardRect().getBottom() + 6.0f, 300.0f, 22.0f }, error, false);
    else if (! shot.hasSound() && ! view.active)
        infoBox (g, { a.getX() + 6.0f, a.getBottom() - 28.0f, 230.0f, 22.0f }, "Drag on the field to move the target", false);
    endClip (g);

    if (dropping)
    {
        g.setColour (skc::alert.withAlpha (0.08f));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.0f);
    }
}

//==============================================================================
void CastMap::browse()
{
    shot.browse ([safe = juce::Component::SafePointer<CastMap> (this)] (const juce::String& err)
    {
        if (safe != nullptr && err.isNotEmpty()) safe->showError (err);
    });
}

void CastMap::forget() { shot.forget(); repaint(); }

bool CastMap::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void CastMap::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f))
        {
            juce::String err;
            if (! shot.load (juce::File (f), err)) showError (err);
            break;
        }
    repaint();
}

void CastMap::mouseDown (const juce::MouseEvent& e)
{
    if (cardRect().contains (e.position))
    {
        const auto x = cardRect().removeFromRight (18.0f).removeFromTop (18.0f);
        if (shot.hasSound() && x.contains (e.position)) forget();
        else browse();
        return;
    }
    if (arenaRect().contains (e.position))
    {
        draggingTarget = true;
        dragBegin (pDistance, pAngle);
        mouseDrag (e);
    }
}

void CastMap::mouseDrag (const juce::MouseEvent& e)
{
    if (! draggingTarget) return;
    const auto c = arenaRect().getCentre();
    const float dx = e.position.x - c.x, dy = c.y - e.position.y;
    const float r = juce::jlimit (0.0f, radius(), std::hypot (dx, dy));
    const double m = 3.0 * (std::exp ((double) r / radius() * std::log1p (kMaxM / 3.0)) - 1.0);
    dragSet (pDistance, (float) m);
    dragSet (pAngle, juce::radiansToDegrees (std::atan2 (dx, dy)));
}

void CastMap::mouseUp (const juce::MouseEvent&) { if (draggingTarget) dragEnd(); draggingTarget = false; }

void CastMap::mouseMove (const juce::MouseEvent& e)
{
    const bool h = cardRect().contains (e.position);
    if (h != cardHover) { cardHover = h; repaint(); }
    setMouseCursor (h ? juce::MouseCursor::PointingHandCursor
                      : (arenaRect().contains (e.position) ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor));
}

void CastMap::mouseExit (const juce::MouseEvent&) { cardHover = false; repaint(); }

void CastMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (arenaRect().contains (e.position) && ! cardRect().contains (e.position)) resetParams ({ pDistance, pAngle });
}

//==============================================================================
CastboundEditor::CastboundEditor (CastboundProcessor& p)
    : Editor (p, { "Cast", "bound", "one sound becomes a whole spell",
                   "CASTBOUND", "SPELL BUILDER", { "SPELL", "STAGES", "PATH", "OUTPUT" }, sk::ui::Emblem::comet, 2, "BOOK II", 2 }),
      typed (p), map (p)
{
    setMap (map);

    knob (pPower);
    knob (pChargeTime, "Charge");
    knob (pFlightTime, "Flight");
    knob (pImpactSize, "Impact");
    knob (pAuraTime, "Aura");

    heading (0, "ELEMENT");
    choices (0, pElement, 3);
    heading (0, "YOUR SOUND");
    row (0, pPitch);   // (Power lives on its big knob only)
    button (0, "LOAD SOUND...", [this] { map.browse(); });
    armPageButton = button (0, "ARM: RECORD FROM THE TRACK", [this] { typed.sendCommand (cmdArm); });
    armPageButton->setTooltip ("Arm, then play something on the track: it is recorded as your sound and cast. Click again to cancel.");
    button (0, "USE THE BUILT-IN SPARK", [this] { map.forget(); });
    heading (0, "CASTING");
    choices (0, pTrigger, 2);
    button (0, "CAST", [this] { typed.sendCommand (cmdCast); });

    heading (1, "CHARGE");
    row (1, pCharge, "Level");
    row (1, pChargeTime, "Time");
    heading (1, "CAST");
    row (1, pCast, "Level");
    heading (1, "PROJECTILE");
    row (1, pFlight, "Level");
    row (1, pFlightTime, "Flight Time");
    heading (1, "IMPACT");
    row (1, pImpact, "Level");
    row (1, pImpactSize, "Size");
    heading (1, "AURA");
    row (1, pAura, "Level");
    row (1, pAuraTime, "Time");

    heading (2, "DIRECTION");
    choices (2, pDirection, 2);
    heading (2, "TARGET");
    row (2, pDistance, "Distance");
    row (2, pAngle, "Angle");
    row (2, pCurve);

    heading (3, "OUTPUT");
    row (3, pDry);
    row (3, pOutput);
    row (3, pCeiling);
    outputSection (3);
    button (3, "RESEED", [this] { typed.reroll(); });

    finish();
    lastEl = elementIndex (typed.getParam (pElement));
    applyElement (lastEl);
    repaintAll (*this);
}

void CastboundEditor::tick()
{
    // the window follows the Element
    const int el = elementIndex (typed.getParam (pElement));
    if (el != lastEl || el != appliedEl())
    {
        lastEl = el;
        applyElement (el);
        repaintAll (*this);
    }
    const int st = map.armState();
    if (st != lastArm)
    {
        lastArm = st;
        armPageButton->setButtonText (st == 2 ? "RECORDING..." : (st == 1 ? "ARMED... CLICK TO CANCEL" : "ARM: RECORD FROM THE TRACK"));
        armPageButton->setToggleState (st != 0, juce::dontSendNotification);
    }
}

void CastboundEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("ELEMENT"); values.add (fmt (pElement));
    labels.add ("SOUND");   values.add (map.soundLabel().substring (0, 18));
    Dsp::View v;
    const bool have = typed.copyView (v);
    rightLabel = "SPELL";
    static const char* stages[5] = { "charging", "cast!", "in flight", "impact!", "aura" };
    rightValue = have && v.active ? juce::String (stages[juce::jlimit (0, 4, v.stage)]) : juce::String ("ready");
}
